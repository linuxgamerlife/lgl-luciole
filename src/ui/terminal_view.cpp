#include "ui/terminal_view.h"

#include "core/input/key_modifiers.h"
#include "platform/terminal_keys.h"
#include "platform/terminal_layout.h"
#include "render/core/render_styles.h"
#include "render/core/renderer.h"
#include "render/scene/rect_node.h"
#include "render/scene/text_node.h"
#include "ui/palette.h"
#include "ui/style.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <linux/input-event-codes.h>
#include <memory>
#include <string>
#include <string_view>
#include <wayland-client-protocol.h>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace {
  constexpr float kTextPadding = Style::spaceSm;
  constexpr int kWheelScrollLines = 3;

  Color cursorColor() { return resolveColorSpec(colorSpecFromRole(ColorRole::OnSurface, 0.35F)); }

  void appendEscaped(std::string& out, std::string_view text) {
    for (const char c : text) {
      switch (c) {
      case '&':
        out += "&amp;";
        break;
      case '<':
        out += "&lt;";
        break;
      case '>':
        out += "&gt;";
        break;
      default:
        out.push_back(c);
        break;
      }
    }
  }

  void appendSpan(
      std::string& out, std::string_view text, const Color& foreground, const Color& background, bool hasBackground,
      bool bold, const Color& defaultForeground
  ) {
    const bool hasForeground = foreground != defaultForeground;
    if (!hasForeground && !hasBackground && !bold) {
      appendEscaped(out, text);
      return;
    }
    out += "<span";
    if (hasForeground) {
      out += " foreground=\"";
      out += formatRgbHex(foreground);
      out += '"';
    }
    if (hasBackground) {
      out += " background=\"";
      out += formatRgbHex(background);
      out += '"';
    }
    if (bold) {
      out += " weight=\"bold\"";
    }
    out += '>';
    appendEscaped(out, text);
    out += "</span>";
  }
} // namespace

TerminalView::TerminalView(float fontSize)
    : m_fontSize(fontSize), m_cellWidth(fontSize * 0.6F), m_lineHeight(fontSize * 1.35F) {
  setFocusable(true);
  setRetainsFocusOnPointerRelease(true);
  setClipChildren(true);
  setAcceptedButtons(InputArea::buttonMask({BTN_LEFT, BTN_MIDDLE, BTN_RIGHT}));

  m_paletteConnection = paletteChanged().connect([this] { applyPalette(); });
  m_session.setOutputCallback([this](std::string_view bytes) {
    if (m_terminalOutput) {
      m_terminalOutput(bytes);
    }
  });

  m_text = static_cast<TextNode*>(addChild(std::make_unique<TextNode>()));
  m_text->setFontFamily("monospace");
  m_text->setFontSize(m_fontSize);
  m_text->setUseMarkup(true);
  m_text->setMaxLines(0);
  m_text->setMaxWidth(0);
  m_text->setParticipatesInLayout(false);
  m_text->setHitTestVisible(false);

  m_scrollbar = static_cast<RectNode*>(addChild(std::make_unique<RectNode>()));
  m_scrollbar->setZIndex(2);
  m_scrollbar->setParticipatesInLayout(false);
  m_scrollbar->setHitTestVisible(false);
  m_scrollbar->setVisible(false);
  applyPalette();

  setOnAxisHandler([this](const InputArea::PointerData& data) {
    if (data.axis != WL_POINTER_AXIS_VERTICAL_SCROLL
        && data.axis != WL_POINTER_AXIS_HORIZONTAL_SCROLL) {
      return false;
    }
    const float steps = data.scrollSteps();
    if (steps == 0.0F) {
      return false;
    }
    const bool shift = (liveModifiers() & KeyMod::Shift) != 0;
    if (m_session.mouseMode() != VTERM_PROP_MOUSE_NONE && !shift) {
      if (!focused() && m_focusRequest) {
        m_focusRequest();
      }
      forwardWheel(data, steps);
      return true;
    }
    if (data.axis != WL_POINTER_AXIS_VERTICAL_SCROLL) {
      return false;
    }
    if (!focused() && m_focusRequest) {
      m_focusRequest();
    }
    scrollBy(static_cast<int>(std::lround(-steps * static_cast<float>(kWheelScrollLines))));
    return true;
  });

  setOnPress([this](const PointerData& data) {
    if (data.pressed && !focused() && m_focusRequest) {
      m_focusRequest();
    }
    if (!data.pressed) {
      if (m_gesture == Gesture::Local && m_gestureButton == data.button) {
        m_draggingSelection = false;
        cancelPointerGesture();
        return;
      }
      if (m_gesture == Gesture::Forwarded && m_gestureButton == data.button) {
        forwardMouseButton(data, false);
        cancelPointerGesture();
        return;
      }
      if (data.button == BTN_LEFT) {
        m_draggingSelection = false;
      }
      return;
    }
    const bool tracking = m_session.mouseMode() != VTERM_PROP_MOUSE_NONE;
    const bool shift = (liveModifiers() & KeyMod::Shift) != 0;

    if (tracking) {
      if (data.button == BTN_LEFT && shift) {
        beginSelection(data);
        m_gesture = Gesture::Local;
        m_gestureButton = data.button;
        return;
      }
      if (data.button == BTN_RIGHT && !shift) {
        if (m_contextMenu) {
          m_contextMenu(data.sceneX, data.sceneY);
        }
        return;
      }
      if (data.button == BTN_LEFT || data.button == BTN_MIDDLE || data.button == BTN_RIGHT) {
        if (m_gesture != Gesture::None) {
          return;
        }
        forwardMouseButton(data, true);
        m_gesture = Gesture::Forwarded;
        m_gestureButton = data.button;
        return;
      }
      return;
    }

    if (data.button == BTN_RIGHT) {
      if (m_contextMenu) {
        m_contextMenu(data.sceneX, data.sceneY);
      }
      return;
    }
    if (data.button == BTN_LEFT) {
      beginSelection(data);
    }
  });

  setOnMotion([this](const PointerData& data) {
    if (m_draggingSelection) {
      extendSelection(data);
      return;
    }
    if (m_session.mouseMode() != VTERM_PROP_MOUSE_NONE && m_gesture != Gesture::Local) {
      forwardMouseMove(data);
    }
  });

  setOnCancel([this] {
    cancelPointerGesture();
    resetClickSequence();
  });

  setOnFocusGain([this] { m_session.focusIn(); });
  setOnFocusLoss([this] { m_session.focusOut(); });

  setOnKeyDown([this](const KeyData& data) {
    if (data.pressed && !data.preedit) {
      const bool shiftOnly =
          (data.modifiers & (KeyMod::Shift | KeyMod::Ctrl | KeyMod::Alt | KeyMod::Super)) == KeyMod::Shift;
      if (shiftOnly) {
        if (data.sym == XKB_KEY_Prior) {
          scrollBy(m_session.rows() - 1);
          return;
        }
        if (data.sym == XKB_KEY_Next) {
          scrollBy(-(m_session.rows() - 1));
          return;
        }
        if (data.sym == XKB_KEY_Home) {
          setScrollOffset(maxScrollOffset());
          return;
        }
        if (data.sym == XKB_KEY_End) {
          setScrollOffset(0);
          return;
        }
      }
      if (m_scrollOffset != 0) {
        setScrollOffset(0);
      }
    }
    if (!m_output) {
      return;
    }
    KeyboardEvent event;
    event.sym = data.sym;
    event.utf32 = data.utf32;
    event.modifiers = data.modifiers;
    event.pressed = data.pressed;
    event.preedit = data.preedit;
    const std::string bytes = luciole::terminal_keys::encode(
        event,
        luciole::terminal_keys::KeyboardProtocol{
            .kittyFlags = m_session.kittyKeyboardFlags(),
            .modifyOtherKeys = m_session.modifyOtherKeys(),
        }
    );
    if (!bytes.empty()) {
      m_output(bytes);
    }
  });
}

void TerminalView::setFontSize(float fontSize) {
  if (m_fontSize == fontSize) {
    return;
  }
  m_fontSize = fontSize;
  m_metricsFontSize = -1.0F;
  if (m_text != nullptr) {
    m_text->setFontSize(fontSize);
  }
  markLayoutDirty();
}

void TerminalView::setOutputCallback(OutputCallback callback) { m_output = std::move(callback); }

void TerminalView::setTerminalOutputCallback(OutputCallback callback) {
  m_terminalOutput = std::move(callback);
}

void TerminalView::setModifiersCallback(ModifiersCallback callback) { m_modifiers = std::move(callback); }

void TerminalView::setSizeCallback(SizeCallback callback) {
  m_sizeChanged = std::move(callback);
  if (m_sizeChanged) {
    m_sizeChanged(m_session.columns(), m_session.rows());
  }
}

void TerminalView::setFocusRequestCallback(FocusRequestCallback callback) {
  m_focusRequest = std::move(callback);
}

void TerminalView::setContextMenuCallback(ContextMenuCallback callback) {
  m_contextMenu = std::move(callback);
}

void TerminalView::startPaste() { m_session.startPaste(); }

void TerminalView::endPaste() { m_session.endPaste(); }

void TerminalView::feed(std::string_view bytes) {
  const int previousMouseMode = m_mouseMode;
  const bool previousAltScreen = m_altScreen;
  m_session.feed(bytes);
  m_mouseMode = m_session.mouseMode();
  m_altScreen = m_session.altScreen();
  if (m_mouseMode != previousMouseMode) {
    cancelPointerGesture();
    resetClickSequence();
  }
  if ((m_mouseMode != VTERM_PROP_MOUSE_NONE && previousMouseMode == VTERM_PROP_MOUSE_NONE)
      || (m_altScreen && !previousAltScreen)) {
    setScrollOffset(0);
  }
  const std::uint64_t generation = m_session.scrollbackGeneration();
  const std::uint64_t evicted = generation - m_lastScrollbackGeneration;
  m_lastScrollbackGeneration = generation;
  if (m_selection) {
    if (selectionTouchesLive()) {
      m_selection.reset();
    } else if (evicted > 0) {
      const int lines = static_cast<int>(
          std::min<std::uint64_t>(evicted, static_cast<std::uint64_t>(std::numeric_limits<int>::max()))
      );
      const auto [start, end] = normalizedSelection();
      (void)end;
      if (start.line < lines) {
        m_selection.reset();
      } else {
        m_selection->anchor.line -= lines;
        m_selection->cursor.line -= lines;
      }
    }
  }
  markLayoutDirty();
}

void TerminalView::clear() {
  m_session.reset();
  m_scrollOffset = 0;
  m_lastScrollback = m_session.scrollbackCount();
  m_lastScrollbackGeneration = m_session.scrollbackGeneration();
  m_selection.reset();
  cancelPointerGesture();
  resetClickSequence();
  m_mouseMode = m_session.mouseMode();
  m_altScreen = m_session.altScreen();
  markLayoutDirty();
}

int TerminalView::maxScrollOffset() const { return m_session.scrollbackCount(); }

void TerminalView::setScrollOffset(int offset) {
  const int bounded = std::clamp(offset, 0, maxScrollOffset());
  if (bounded == m_scrollOffset) {
    return;
  }
  m_scrollOffset = bounded;
  markLayoutDirty();
}

void TerminalView::scrollBy(int lines) { setScrollOffset(m_scrollOffset + lines); }

std::optional<TerminalView::CellPosition> TerminalView::cellAtPointer(float localX, float localY) const {
  const auto mapped = luciole::terminalCellAtPoint(
      localX, localY, kTextPadding, m_cellWidth, m_lineHeight, m_session.columns(), m_session.rows(),
      m_scrollOffset, m_session.scrollbackCount()
  );
  return CellPosition{.line = mapped.line, .column = mapped.column};
}

bool TerminalView::liveCellAtPointer(float localX, float localY, int& row, int& column) const {
  if (m_cellWidth <= 0.0F || m_lineHeight <= 0.0F) {
    return false;
  }
  const auto mapped = luciole::terminalCellAtPoint(
      localX, localY, kTextPadding, m_cellWidth, m_lineHeight, m_session.columns(), m_session.rows(),
      m_scrollOffset, m_session.scrollbackCount()
  );
  row = std::clamp(mapped.line - m_session.scrollbackCount(), 0, std::max(1, m_session.rows()) - 1);
  column = std::clamp(mapped.column, 0, std::max(1, m_session.columns()) - 1);
  return true;
}

luciole::TerminalSession::Cell TerminalView::cellAtVirtual(int line, int column) const {
  const int scrollback = m_session.scrollbackCount();
  if (line < scrollback) {
    return m_session.scrollbackCellAt(line, column);
  }
  return m_session.cellAt(line - scrollback, column);
}

std::pair<TerminalView::CellPosition, TerminalView::CellPosition> TerminalView::normalizedSelection() const {
  if (!m_selection) {
    return {};
  }
  CellPosition start = m_selection->anchor;
  CellPosition end = m_selection->cursor;
  if (end.line < start.line || (end.line == start.line && end.column < start.column)) {
    std::swap(start, end);
  }
  return {start, end};
}

bool TerminalView::isSelected(int line, int column) const {
  if (!m_selection) {
    return false;
  }
  const auto [start, end] = normalizedSelection();
  if (line < start.line || line > end.line) {
    return false;
  }
  if (line == start.line && column < start.column) {
    return false;
  }
  if (line == end.line && column > end.column) {
    return false;
  }
  return true;
}

bool TerminalView::selectionTouchesLive() const {
  if (!m_selection) {
    return false;
  }
  const auto [start, end] = normalizedSelection();
  (void)start;
  return end.line >= m_session.scrollbackCount();
}

void TerminalView::beginSelection(const PointerData& data) {
  const auto cell = cellAtPointer(data.localX, data.localY);
  if (!cell) {
    return;
  }
  const bool sameCell = m_lastClickCell.line == cell->line && m_lastClickCell.column == cell->column;
  if (data.time != 0 && m_lastClickTime != 0 && data.time >= m_lastClickTime
      && data.time - m_lastClickTime <= 400 && sameCell) {
    ++m_clickCount;
  } else {
    m_clickCount = 1;
  }
  m_lastClickTime = data.time;
  m_lastClickCell = *cell;
  if (m_clickCount >= 3) {
    selectLine(*cell);
    m_clickCount = 0;
    m_draggingSelection = false;
  } else if (m_clickCount == 2) {
    selectWord(*cell);
    m_draggingSelection = false;
  } else {
    m_selection = Selection{.anchor = *cell, .cursor = *cell};
    m_draggingSelection = true;
  }
  markLayoutDirty();
}

void TerminalView::extendSelection(const PointerData& data) {
  if (!m_selection) {
    return;
  }
  int lines = 0;
  if (data.localY < kTextPadding) {
    lines = static_cast<int>(std::ceil((kTextPadding - data.localY) / std::max(1.0F, m_lineHeight)));
  } else if (data.localY > height() - kTextPadding) {
    lines = -static_cast<int>(std::ceil((data.localY - (height() - kTextPadding)) / std::max(1.0F, m_lineHeight)));
  }
  if (lines != 0) {
    scrollBy(std::clamp(lines, -10, 10));
  }
  if (const auto cell = cellAtPointer(data.localX, data.localY); cell) {
    m_selection->cursor = *cell;
    markLayoutDirty();
  }
}

std::uint32_t TerminalView::liveModifiers() const { return m_modifiers ? m_modifiers() : 0; }

VTermModifier TerminalView::vtermModifiers() const {
  const std::uint32_t modifiers = liveModifiers();
  int result = VTERM_MOD_NONE;
  if ((modifiers & KeyMod::Shift) != 0) {
    result |= VTERM_MOD_SHIFT;
  }
  if ((modifiers & KeyMod::Alt) != 0) {
    result |= VTERM_MOD_ALT;
  }
  if ((modifiers & KeyMod::Ctrl) != 0) {
    result |= VTERM_MOD_CTRL;
  }
  return static_cast<VTermModifier>(result);
}

void TerminalView::forwardMouseMove(const PointerData& data) {
  if (m_scrollOffset != 0) {
    setScrollOffset(0);
  }
  int row = 0;
  int column = 0;
  if (!liveCellAtPointer(data.localX, data.localY, row, column)) {
    return;
  }
  m_session.mouseMove(row, column, vtermModifiers());
}

void TerminalView::forwardMouseButton(const PointerData& data, bool pressed) {
  if (m_scrollOffset != 0) {
    setScrollOffset(0);
  }
  int number = 0;
  if (data.button == BTN_LEFT) {
    number = 1;
  } else if (data.button == BTN_MIDDLE) {
    number = 2;
  } else if (data.button == BTN_RIGHT) {
    number = 3;
  }
  int row = 0;
  int column = 0;
  if (number == 0 || !liveCellAtPointer(data.localX, data.localY, row, column)) {
    return;
  }
  const VTermModifier modifiers = vtermModifiers();
  m_session.mouseMove(row, column, modifiers);
  m_session.mouseButton(number, pressed, modifiers);
}

void TerminalView::forwardWheel(const PointerData& data, float steps) {
  if (m_scrollOffset != 0) {
    setScrollOffset(0);
  }
  int row = 0;
  int column = 0;
  if (!liveCellAtPointer(data.localX, data.localY, row, column)) {
    return;
  }
  const VTermModifier modifiers = vtermModifiers();
  m_session.mouseMove(row, column, modifiers);
  int button = 0;
  if (data.axis == WL_POINTER_AXIS_VERTICAL_SCROLL) {
    button = steps < 0.0F ? 4 : 5;
  } else {
    button = steps < 0.0F ? 6 : 7;
  }
  const int count = std::max(1, static_cast<int>(std::lround(std::abs(steps))));
  for (int index = 0; index < count; ++index) {
    m_session.mouseButton(button, true, modifiers);
  }
}

void TerminalView::cancelPointerGesture() {
  m_gesture = Gesture::None;
  m_gestureButton = 0;
  m_draggingSelection = false;
}

void TerminalView::resetClickSequence() {
  m_clickCount = 0;
  m_lastClickTime = 0;
  m_lastClickCell = {};
}

void TerminalView::selectWord(CellPosition cell) {
  const int columns = std::max(1, m_session.columns());
  const auto wordCell = [this, line = cell.line](int column) {
    const auto value = cellAtVirtual(line, column);
    return value.width > 0 && !value.text.empty() && value.text != " ";
  };
  int from = std::clamp(cell.column, 0, columns - 1);
  int to = from;
  if (wordCell(from)) {
    while (from > 0 && wordCell(from - 1)) {
      --from;
    }
    while (to + 1 < columns && wordCell(to + 1)) {
      ++to;
    }
  }
  m_selection = Selection{.anchor = CellPosition{cell.line, from}, .cursor = CellPosition{cell.line, to}};
}

void TerminalView::selectLine(CellPosition cell) {
  const int columns = std::max(1, m_session.columns());
  m_selection = Selection{
      .anchor = CellPosition{cell.line, 0}, .cursor = CellPosition{cell.line, columns - 1}};
}

void TerminalView::selectAllVisible() {
  const int columns = std::max(1, m_session.columns());
  const int rows = std::max(1, m_session.rows());
  const int first = m_session.scrollbackCount();
  m_selection = Selection{
      .anchor = CellPosition{first, 0}, .cursor = CellPosition{first + rows - 1, columns - 1}};
  markLayoutDirty();
}

void TerminalView::clearSelection() {
  if (!m_selection) {
    return;
  }
  m_selection.reset();
  markLayoutDirty();
}

std::string TerminalView::selectionText() const {
  if (!m_selection) {
    return {};
  }
  const auto [start, end] = normalizedSelection();
  const int columns = std::max(1, m_session.columns());
  std::string text;
  for (int line = start.line; line <= end.line; ++line) {
    const int from = std::clamp(line == start.line ? start.column : 0, 0, columns - 1);
    const int to = std::clamp(line == end.line ? end.column : columns - 1, 0, columns - 1);
    std::string row;
    for (int column = from; column <= to; ++column) {
      const auto cell = cellAtVirtual(line, column);
      if (cell.width == 0) {
        continue;
      }
      row += cell.text.empty() ? " " : cell.text;
    }
    while (!row.empty() && row.back() == ' ') {
      row.pop_back();
    }
    if (line > start.line) {
      text.push_back('\n');
    }
    text += row;
  }
  return text;
}

void TerminalView::updateMetrics(Renderer& renderer) {
  const float scale = renderer.renderScale();
  if (m_metricsFontSize == m_fontSize && m_metricsScale == scale) {
    return;
  }
  TextFont font;
  font.family = "monospace";
  const TextMetrics advance = renderer.measureText(std::string(100, 'M'), m_fontSize, font, 0.0F, 1);
  const TextMetrics one = renderer.measureText("Mg", m_fontSize, font, 0.0F, 1);
  const TextMetrics two = renderer.measureText("Mg\nMg", m_fontSize, font, 0.0F, 2);
  const float cell = advance.width > 0.0F ? advance.width / 100.0F : m_fontSize * 0.6F;
  const float lineSpan = (two.bottom - two.top) - (one.bottom - one.top);
  const float line = lineSpan > 0.0F ? lineSpan : m_fontSize * 1.4F;
  const float baseline = std::max(0.0F, -one.top);
  const float descent = std::max(0.0F, one.bottom);
  if (cell != m_cellWidth || line != m_lineHeight || baseline != m_firstBaseline || descent != m_descent) {
    m_cellWidth = cell;
    m_lineHeight = line;
    m_firstBaseline = baseline;
    m_descent = descent;
    markLayoutDirty();
  }
  m_metricsFontSize = m_fontSize;
  m_metricsScale = scale;
}

void TerminalView::applyPalette() {
  m_session.refreshColors();
  if (m_text != nullptr) {
    m_text->setColor(m_session.defaultForeground());
  }
  if (m_scrollbar != nullptr) {
    RoundedRectStyle style;
    style.fill = resolveColorSpec(scrollbarThumbColor());
    style.border = Color{};
    style.fillMode = FillMode::Solid;
    style.radius = 0.0F;
    style.softness = 0.0F;
    style.borderWidth = 0.0F;
    m_scrollbar->setStyle(style);
  }
  markLayoutDirty();
}

void TerminalView::rebuildMarkup() {
  if (m_text == nullptr) {
    return;
  }
  const Color defaultForeground = m_session.defaultForeground();
  const Color defaultBackground = m_session.defaultBackground();
  const Color cursorBackground = cursorColor();
  const Color selectionTint = resolveColorSpec(colorSpecFromRole(ColorRole::Primary));
  const bool showCursor = m_scrollOffset == 0 && m_session.cursorVisible();
  const int columns = std::max(1, m_session.columns());
  const int rows = std::max(1, m_session.rows());
  const int scrollback = m_session.scrollbackCount();
  const int cursorRow = std::clamp(m_session.cursorRow(), 0, rows - 1);
  const int cursorColumn = std::clamp(m_session.cursorColumn(), 0, columns - 1);
  const auto selectionRows = m_selection ? std::optional(normalizedSelection()) : std::nullopt;
  std::string markup;
  for (int row = 0; row < rows; ++row) {
    if (row > 0) {
      markup.push_back('\n');
    }
    const int liveRow = row - m_scrollOffset;
    const int virtualLine = scrollback + liveRow;
    const bool cursorLine = showCursor && row == cursorRow;
    const bool selectedLine =
        selectionRows && virtualLine >= selectionRows->first.line && virtualLine <= selectionRows->second.line;
    if (cursorLine || selectedLine) {
      for (int column = 0; column < columns; ++column) {
        const auto cell = cellAtVirtual(virtualLine, column);
        if (cell.width == 0) {
          continue;
        }
        const std::string_view text = cell.text.empty() ? std::string_view(" ") : std::string_view(cell.text);
        if (cursorLine && column == cursorColumn) {
          appendSpan(markup, text, defaultBackground, cursorBackground, true, cell.bold, defaultForeground);
        } else if (isSelected(virtualLine, column)) {
          const Color base = cell.drawBackground ? cell.background : defaultBackground;
          appendSpan(
              markup, text, cell.foreground, lerpColor(base, selectionTint, 0.35F), true, cell.bold, defaultForeground
          );
        } else {
          appendSpan(
              markup, cell.text, cell.foreground, cell.background, cell.drawBackground, cell.bold, defaultForeground
          );
        }
      }
      continue;
    }
    std::vector<luciole::TerminalSession::Run> runs;
    if (virtualLine >= scrollback) {
      runs = m_session.runs(virtualLine - scrollback);
    } else if (virtualLine >= 0) {
      runs = m_session.scrollbackRuns(virtualLine);
    }
    for (const auto& run : runs) {
      appendSpan(markup, run.text, run.foreground, run.background, run.drawBackground, run.bold, defaultForeground);
    }
  }
  if (markup.empty()) {
    m_text->setVisible(false);
    return;
  }
  m_text->setText(std::move(markup));
  m_text->setColor(defaultForeground);
  m_text->setVisible(true);
}

void TerminalView::positionScrollbar() {
  if (m_scrollbar == nullptr) {
    return;
  }
  const int maximum = maxScrollOffset();
  if (m_scrollOffset <= 0 || maximum <= 0) {
    m_scrollbar->setVisible(false);
    return;
  }
  const float contentHeight = std::max(0.0F, height() - 2.0F * kTextPadding);
  const int rows = std::max(1, m_session.rows());
  const int total = rows + maximum;
  const float thumb =
      std::min(contentHeight, std::max(20.0F, contentHeight * static_cast<float>(rows) / static_cast<float>(total)));
  const float travel = std::max(0.0F, contentHeight - thumb);
  const float fraction = static_cast<float>(m_scrollOffset) / static_cast<float>(maximum);
  m_scrollbar->setVisible(true);
  m_scrollbar->setPosition(width() - kTextPadding - 2.0F, kTextPadding + travel * (1.0F - fraction));
  m_scrollbar->setFrameSize(2.0F, thumb);
}

LayoutSize TerminalView::doMeasure(Renderer& renderer, const LayoutConstraints& constraints) {
  updateMetrics(renderer);
  const float width = constraints.hasExactWidth()
      ? constraints.maxWidth
      : cellWidth() * static_cast<float>(m_session.columns()) + 2.0F * kTextPadding;
  const float height = constraints.hasExactHeight()
      ? constraints.maxHeight
      : lineHeight() * static_cast<float>(m_session.rows()) + 2.0F * kTextPadding;
  return constraints.constrain(LayoutSize{width, height});
}

void TerminalView::doLayout(Renderer& renderer) {
  updateMetrics(renderer);
  const float cell = cellWidth();
  const float line = lineHeight();
  const float contentWidth = std::max(0.0F, width() - 2.0F * kTextPadding);
  const float contentHeight = std::max(0.0F, height() - 2.0F * kTextPadding);
  const bool usable = contentWidth >= static_cast<float>(kMinimumColumns) * cell
      && contentHeight >= static_cast<float>(kMinimumRows) * line;
  if (usable) {
    const int columns = std::max(kMinimumColumns, static_cast<int>(std::floor(contentWidth / cell)));
    const int rows = luciole::terminalRowsForHeight(contentHeight, m_firstBaseline, m_descent, line, kMinimumRows);
    if (columns != m_session.columns() || rows != m_session.rows()) {
      m_session.resize(columns, rows);
      if (m_sizeChanged) {
        m_sizeChanged(columns, rows);
      }
    }
  }
  const int scrollback = m_session.scrollbackCount();
  if (m_scrollOffset > 0 && scrollback > m_lastScrollback) {
    m_scrollOffset += scrollback - m_lastScrollback;
  }
  m_lastScrollback = scrollback;
  m_scrollOffset = std::clamp(m_scrollOffset, 0, scrollback);
  rebuildMarkup();
  if (m_text != nullptr) {
    m_text->setPosition(kTextPadding, kTextPadding + m_firstBaseline);
    const float frameHeight = m_firstBaseline + static_cast<float>(m_session.rows()) * line + m_descent;
    m_text->setFrameSize(contentWidth, frameHeight);
  }
  positionScrollbar();
}
