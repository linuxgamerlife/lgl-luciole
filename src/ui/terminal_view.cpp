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

  m_paletteConnection = paletteChanged().connect([this] { applyPalette(); });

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
    if (data.axis != WL_POINTER_AXIS_VERTICAL_SCROLL) {
      return false;
    }
    const float steps = data.scrollSteps();
    if (steps == 0.0F) {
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
  });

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
    const std::string bytes = luciole::terminal_keys::encode(event);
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

void TerminalView::setSizeCallback(SizeCallback callback) {
  m_sizeChanged = std::move(callback);
  if (m_sizeChanged) {
    m_sizeChanged(m_session.columns(), m_session.rows());
  }
}

void TerminalView::setFocusRequestCallback(FocusRequestCallback callback) {
  m_focusRequest = std::move(callback);
}

void TerminalView::feed(std::string_view bytes) {
  m_session.feed(bytes);
  markLayoutDirty();
}

void TerminalView::clear() {
  m_session.reset();
  m_scrollOffset = 0;
  m_lastScrollback = m_session.scrollbackCount();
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
  const bool showCursor = m_scrollOffset == 0 && m_session.cursorVisible();
  const int columns = std::max(1, m_session.columns());
  const int rows = std::max(1, m_session.rows());
  const int cursorRow = std::clamp(m_session.cursorRow(), 0, rows - 1);
  const int cursorColumn = std::clamp(m_session.cursorColumn(), 0, columns - 1);
  std::string markup;
  for (int row = 0; row < rows; ++row) {
    if (row > 0) {
      markup.push_back('\n');
    }
    const int liveRow = row - m_scrollOffset;
    if (showCursor && row == cursorRow) {
      for (int column = 0; column < columns; ++column) {
        const auto cell = m_session.cellAt(liveRow, column);
        if (cell.width == 0) {
          continue;
        }
        if (column == cursorColumn) {
          const std::string_view text = cell.text.empty() ? std::string_view(" ") : std::string_view(cell.text);
          appendSpan(markup, text, defaultBackground, cursorBackground, true, cell.bold, defaultForeground);
        } else {
          appendSpan(
              markup, cell.text, cell.foreground, cell.background, cell.drawBackground, cell.bold, defaultForeground
          );
        }
      }
      continue;
    }
    std::vector<luciole::TerminalSession::Run> runs;
    if (liveRow >= 0) {
      runs = m_session.runs(liveRow);
    } else {
      const int savedLine = m_session.scrollbackCount() + liveRow;
      if (savedLine >= 0) {
        runs = m_session.scrollbackRuns(savedLine);
      }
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
