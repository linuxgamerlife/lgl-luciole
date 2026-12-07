#include "platform/terminal_session.h"

#include "ui/palette.h"

#include <algorithm>
#include <array>
#include <utility>

namespace {
  constexpr std::size_t kScrollbackLines = 2000;
  constexpr float kBrightBlend = 0.25F;
  constexpr std::size_t kMaxProtocolSequence = 64;
  constexpr long kMaxCsiArgument = static_cast<long>(CSI_ARG_MASK);

  int csiArgument(const long args[], int argcount, int index, int fallback) {
    if (args == nullptr || index >= argcount || CSI_ARG_IS_MISSING(args[index])) {
      return fallback;
    }
    return static_cast<int>(CSI_ARG(args[index]));
  }

  bool isKeyboardCsiParameters(std::string_view parameters) {
    for (const char c : parameters) {
      if ((c < '0' || c > '9') && c != ';' && c != ':') {
        return false;
      }
    }
    return true;
  }

  std::vector<long> parseCsiArguments(std::string_view parameters) {
    std::vector<long> args;
    long value = CSI_ARG_MISSING;
    bool digits = false;
    for (const char c : parameters) {
      if (c >= '0' && c <= '9') {
        if (!digits) {
          value = c - '0';
          digits = true;
        } else {
          value = value > (kMaxCsiArgument - 9) / 10 ? kMaxCsiArgument : value * 10 + (c - '0');
        }
      } else if (c == ';' || c == ':') {
        args.push_back(digits ? value : CSI_ARG_MISSING);
        value = CSI_ARG_MISSING;
        digits = false;
      }
    }
    args.push_back(digits ? value : CSI_ARG_MISSING);
    return args;
  }
} // namespace

const VTermScreenCallbacks luciole::TerminalSession::kCallbacks = {
    .damage = &TerminalSession::onDamage,
    .moverect = nullptr,
    .movecursor = &TerminalSession::onMoveCursor,
    .settermprop = &TerminalSession::onSetTermProp,
    .bell = nullptr,
    .resize = &TerminalSession::onResize,
    .sb_pushline = &TerminalSession::onPushLine,
    .sb_popline = nullptr,
    .sb_clear = nullptr,
};

const VTermStateFallbacks luciole::TerminalSession::kCsiFallbacks = {
    .control = nullptr,
    .csi = &TerminalSession::onUnrecognisedCsi,
    .osc = nullptr,
    .dcs = nullptr,
    .apc = nullptr,
    .pm = nullptr,
    .sos = nullptr,
};

void luciole::TerminalSession::rebuildColors() {
  auto role = [](ColorRole color) { return resolveColorSpec(colorSpecFromRole(color)); };
  m_ansiColors[0] = role(ColorRole::Surface);
  m_ansiColors[1] = role(ColorRole::Error);
  m_ansiColors[2] = role(ColorRole::Tertiary);
  m_ansiColors[3] = role(ColorRole::Primary);
  m_ansiColors[4] = role(ColorRole::Secondary);
  m_ansiColors[5] = role(ColorRole::Tertiary);
  m_ansiColors[6] = role(ColorRole::Secondary);
  m_ansiColors[7] = role(ColorRole::OnSurface);
  m_ansiColors[8] = role(ColorRole::OnSurfaceVariant);
  m_ansiColors[15] = role(ColorRole::OnSurface);
  const Color toward = isLightPalette() ? Color{0.0F, 0.0F, 0.0F, 1.0F} : Color{1.0F, 1.0F, 1.0F, 1.0F};
  auto bright = [&toward](const Color& base) { return lerpColor(base, toward, kBrightBlend); };
  m_ansiColors[9] = bright(m_ansiColors[1]);
  m_ansiColors[10] = bright(m_ansiColors[2]);
  m_ansiColors[11] = bright(m_ansiColors[3]);
  m_ansiColors[12] = bright(m_ansiColors[4]);
  m_ansiColors[13] = bright(m_ansiColors[5]);
  m_ansiColors[14] = bright(m_ansiColors[6]);
}

void luciole::TerminalSession::refreshColors() {
  rebuildColors();
  markAllDirty();
}

luciole::TerminalSession::TerminalSession(int columns, int rows) : m_columns(columns), m_rows(rows) {
  rebuildColors();
  m_vterm = vterm_new(rows, columns);
  vterm_set_utf8(m_vterm, 1);
  vterm_output_set_callback(m_vterm, &TerminalSession::onOutput, this);
  m_screen = vterm_obtain_screen(m_vterm);
  vterm_screen_set_callbacks(m_screen, &kCallbacks, this);
  vterm_screen_enable_altscreen(m_screen, 1);
  vterm_screen_set_damage_merge(m_screen, VTERM_DAMAGE_ROW);
  vterm_screen_reset(m_screen, 1);
  vterm_screen_set_unrecognised_fallbacks(m_screen, &kCsiFallbacks, this);
  markAllDirty();
}

luciole::TerminalSession::~TerminalSession() { vterm_free(m_vterm); }

void luciole::TerminalSession::feed(std::string_view bytes) {
  if (m_pendingInput.empty() && bytes.find('\x1b') == std::string_view::npos) {
    vterm_input_write(m_vterm, bytes.data(), bytes.size());
    vterm_screen_flush_damage(m_screen);
    return;
  }

  std::string input;
  if (!m_pendingInput.empty()) {
    input = std::move(m_pendingInput);
    m_pendingInput.clear();
    input.append(bytes);
  } else {
    input.assign(bytes);
  }

  // libvterm's state layer drops unrecognised CSIs with a '<' or '=' leader before
  // consulting fallbacks, so those keyboard protocol sequences are handled here.
  std::string forwarded;
  forwarded.reserve(input.size());
  const auto holdPending = [this, &input, &forwarded](std::size_t escape) {
    if (input.size() - escape <= kMaxProtocolSequence) {
      m_pendingInput.assign(input, escape, std::string::npos);
    } else {
      forwarded.append(input, escape, std::string::npos);
    }
  };
  std::size_t position = 0;
  while (position < input.size()) {
    const std::size_t escape = input.find('\x1b', position);
    if (escape == std::string::npos) {
      forwarded.append(input, position, std::string::npos);
      break;
    }
    forwarded.append(input, position, escape - position);
    if (escape + 1 >= input.size()) {
      holdPending(escape);
      break;
    }
    if (input[escape + 1] != '[') {
      forwarded.push_back(input[escape]);
      position = escape + 1;
      continue;
    }
    if (escape + 2 >= input.size()) {
      holdPending(escape);
      break;
    }
    const char leader = input[escape + 2];
    if (leader != '<' && leader != '=') {
      forwarded.push_back(input[escape]);
      position = escape + 1;
      continue;
    }
    std::size_t end = escape + 3;
    while (end < input.size()
           && (static_cast<unsigned char>(input[end]) < 0x40U || static_cast<unsigned char>(input[end]) > 0x7EU)) {
      ++end;
    }
    if (end == input.size()) {
      holdPending(escape);
      break;
    }
    const std::string_view parameters(input.data() + escape + 3, end - escape - 3);
    if (input[end] != 'u' || !isKeyboardCsiParameters(parameters)) {
      forwarded.append(input, escape, end + 1 - escape);
      position = end + 1;
      continue;
    }
    const std::vector<long> args = parseCsiArguments(parameters);
    if (!forwarded.empty()) {
      vterm_input_write(m_vterm, forwarded.data(), forwarded.size());
      forwarded.clear();
    }
    const char leaderText[2] = {leader, '\0'};
    handleCsi(leaderText, args.data(), static_cast<int>(args.size()), 'u');
    position = end + 1;
  }
  if (!forwarded.empty()) {
    vterm_input_write(m_vterm, forwarded.data(), forwarded.size());
  }
  vterm_screen_flush_damage(m_screen);
}

void luciole::TerminalSession::setOutputCallback(OutputCallback callback) { m_output = std::move(callback); }

void luciole::TerminalSession::focusIn() { vterm_state_focus_in(vterm_obtain_state(m_vterm)); }

void luciole::TerminalSession::focusOut() { vterm_state_focus_out(vterm_obtain_state(m_vterm)); }

void luciole::TerminalSession::startPaste() { vterm_keyboard_start_paste(m_vterm); }

void luciole::TerminalSession::endPaste() { vterm_keyboard_end_paste(m_vterm); }

void luciole::TerminalSession::mouseMove(int row, int column, VTermModifier modifiers) {
  vterm_mouse_move(m_vterm, row, column, modifiers);
}

void luciole::TerminalSession::mouseButton(int button, bool pressed, VTermModifier modifiers) {
  vterm_mouse_button(m_vterm, button, pressed, modifiers);
}

void luciole::TerminalSession::onOutput(const char* bytes, std::size_t length, void* user) {
  auto& session = *static_cast<TerminalSession*>(user);
  if (session.m_output && bytes != nullptr && length > 0) {
    session.m_output(std::string_view(bytes, length));
  }
}

int luciole::TerminalSession::onUnrecognisedCsi(
    const char* leader, const long args[], int argcount, const char* intermed, char command, void* user
) {
  if (intermed != nullptr && intermed[0] != '\0') {
    return 0;
  }
  auto& session = *static_cast<TerminalSession*>(user);
  return session.handleCsi(leader, args, argcount, command) ? 1 : 0;
}

bool luciole::TerminalSession::handleCsi(const char* leader, const long args[], int argcount, char command) {
  const char lead = leader != nullptr ? leader[0] : '\0';
  if (command == 'u') {
    switch (lead) {
    case '?':
      reply("\x1b[?" + std::to_string(m_kittyFlags) + "u");
      return true;
    case '>':
      m_kittyFlagStack.push_back(m_kittyFlags);
      m_kittyFlags = csiArgument(args, argcount, 0, 0);
      return true;
    case '<':
      popKittyFlags(csiArgument(args, argcount, 0, 1));
      return true;
    case '=':
      setKittyFlags(csiArgument(args, argcount, 0, 0), csiArgument(args, argcount, 1, 1));
      return true;
    default:
      return false;
    }
  }
  if (command == 'm' && lead == '>') {
    if (csiArgument(args, argcount, 0, -1) != 4) {
      return false;
    }
    m_modifyOtherKeys = csiArgument(args, argcount, 1, 0);
    return true;
  }
  return false;
}

void luciole::TerminalSession::setKittyFlags(int flags, int mode) {
  switch (mode) {
  case 2:
    m_kittyFlags |= flags;
    break;
  case 3:
    m_kittyFlags &= ~flags;
    break;
  default:
    m_kittyFlags = flags;
    break;
  }
}

void luciole::TerminalSession::popKittyFlags(int count) {
  for (int i = 0; i < count; ++i) {
    if (m_kittyFlagStack.empty()) {
      m_kittyFlags = 0;
      return;
    }
    m_kittyFlags = m_kittyFlagStack.back();
    m_kittyFlagStack.pop_back();
  }
}

void luciole::TerminalSession::reply(std::string_view bytes) {
  if (m_output) {
    m_output(bytes);
  }
}

void luciole::TerminalSession::resize(int columns, int rows) {
  columns = std::max(1, columns);
  rows = std::max(1, rows);
  if (columns == m_columns && rows == m_rows) {
    return;
  }
  m_columns = columns;
  m_rows = rows;
  vterm_set_size(m_vterm, rows, columns);
  m_cursorColumn = std::clamp(m_cursorColumn, 0, columns - 1);
  m_cursorRow = std::clamp(m_cursorRow, 0, rows - 1);
  markAllDirty();
}

void luciole::TerminalSession::reset() {
  VTermValue altScreen{.boolean = 0};
  vterm_state_set_termprop(vterm_obtain_state(m_vterm), VTERM_PROP_ALTSCREEN, &altScreen);
  vterm_screen_reset(m_screen, 1);
  vterm_screen_flush_damage(m_screen);
  m_cursorColumn = 0;
  m_cursorRow = 0;
  m_cursorVisible = true;
  m_mouseMode = VTERM_PROP_MOUSE_NONE;
  m_altScreen = false;
  m_kittyFlags = 0;
  m_kittyFlagStack.clear();
  m_modifyOtherKeys = 0;
  m_pendingInput.clear();
  markAllDirty();
}

void luciole::TerminalSession::markAllDirty() { m_dirty.assign(static_cast<std::size_t>(m_rows), true); }

void luciole::TerminalSession::markRowDirty(int row) {
  if (row >= 0 && row < m_rows) {
    if (static_cast<std::size_t>(m_rows) != m_dirty.size()) {
      m_dirty.assign(static_cast<std::size_t>(m_rows), true);
    } else {
      m_dirty[static_cast<std::size_t>(row)] = true;
    }
  }
}

bool luciole::TerminalSession::takeDirty(int row) {
  if (row < 0 || row >= m_rows || static_cast<std::size_t>(row) >= m_dirty.size()) {
    return false;
  }
  const bool dirty = m_dirty[static_cast<std::size_t>(row)];
  m_dirty[static_cast<std::size_t>(row)] = false;
  return dirty;
}

Color luciole::TerminalSession::defaultForeground() const {
  return resolveColorSpec(colorSpecFromRole(ColorRole::OnSurface));
}

Color luciole::TerminalSession::defaultBackground() const {
  return resolveColorSpec(colorSpecFromRole(ColorRole::SurfaceContainerLow));
}

Color luciole::TerminalSession::toColor(const VTermColor& color, bool foreground) const {
  if (foreground ? VTERM_COLOR_IS_DEFAULT_FG(&color) : VTERM_COLOR_IS_DEFAULT_BG(&color)) {
    return foreground ? defaultForeground() : defaultBackground();
  }
  if (VTERM_COLOR_IS_INDEXED(&color)) {
    const std::uint8_t index = color.indexed.idx;
    if (index < m_ansiColors.size()) {
      return m_ansiColors[index];
    }
    VTermColor rgb = color;
    vterm_screen_convert_color_to_rgb(m_screen, &rgb);
    return Color{colorByte(rgb.rgb.red), colorByte(rgb.rgb.green), colorByte(rgb.rgb.blue), 1.0F};
  }
  return Color{colorByte(color.rgb.red), colorByte(color.rgb.green), colorByte(color.rgb.blue), 1.0F};
}

void luciole::TerminalSession::appendUtf8(std::string& out, std::uint32_t codepoint) {
  if (codepoint < 0x80U) {
    out.push_back(static_cast<char>(codepoint));
  } else if (codepoint < 0x800U) {
    out.push_back(static_cast<char>(0xC0U | (codepoint >> 6U)));
    out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
  } else if (codepoint < 0x10000U) {
    out.push_back(static_cast<char>(0xE0U | (codepoint >> 12U)));
    out.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
    out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
  } else {
    out.push_back(static_cast<char>(0xF0U | (codepoint >> 18U)));
    out.push_back(static_cast<char>(0x80U | ((codepoint >> 12U) & 0x3FU)));
    out.push_back(static_cast<char>(0x80U | ((codepoint >> 6U) & 0x3FU)));
    out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
  }
}

luciole::TerminalSession::Cell luciole::TerminalSession::decodeCell(const VTermScreenCell& cell) const {
  Cell out;
  out.width = cell.width;
  for (const std::uint32_t codepoint : cell.chars) {
    if (codepoint == 0) {
      break;
    }
    appendUtf8(out.text, codepoint);
  }
  if (out.text.empty() && cell.width > 0) {
    out.text = " ";
  }
  const bool defaultBg = VTERM_COLOR_IS_DEFAULT_BG(&cell.bg);
  Color foreground = toColor(cell.fg, true);
  Color background = toColor(cell.bg, false);
  out.bold = cell.attrs.bold;
  out.drawBackground = !defaultBg;
  if (cell.attrs.reverse) {
    std::swap(foreground, background);
    out.drawBackground = true;
  }
  out.foreground = foreground;
  out.background = background;
  return out;
}

luciole::TerminalSession::Cell luciole::TerminalSession::cellAt(int row, int column) const {
  Cell out;
  if (row < 0 || row >= m_rows || column < 0 || column >= m_columns) {
    return out;
  }
  VTermScreenCell cell{};
  if (vterm_screen_get_cell(m_screen, VTermPos{.row = row, .col = column}, &cell) == 0) {
    return out;
  }
  return decodeCell(cell);
}

std::vector<luciole::TerminalSession::Run>
luciole::TerminalSession::buildRuns(int columns, const std::vector<Cell>& cells) const {
  std::vector<Run> result;
  int column = 0;
  while (column < columns) {
    const Cell& cell = cells[static_cast<std::size_t>(column)];
    if (cell.width == 0) {
      ++column;
      continue;
    }
    Run run{
        .column = column,
        .columns = cell.width,
        .text = cell.text,
        .foreground = cell.foreground,
        .background = cell.background,
        .drawBackground = cell.drawBackground,
        .bold = cell.bold,
    };
    int next = column + cell.width;
    while (next < columns) {
      const Cell& following = cells[static_cast<std::size_t>(next)];
      if (following.width == 0) {
        ++next;
        continue;
      }
      if (following.foreground != run.foreground || following.background != run.background
          || following.drawBackground != run.drawBackground || following.bold != run.bold) {
        break;
      }
      run.text += following.text;
      run.columns += following.width;
      next += following.width;
    }
    result.push_back(std::move(run));
    column = next;
  }
  // Trailing blank cells merged into the last run are invisible; strip them so
  // rows do not carry spaces. Any run with a non-default background stays.
  while (!result.empty() && !result.back().drawBackground) {
    Run& last = result.back();
    while (!last.text.empty() && last.text.back() == ' ') {
      last.text.pop_back();
    }
    if (!last.text.empty()) {
      break;
    }
    result.pop_back();
  }
  return result;
}

std::vector<luciole::TerminalSession::Run> luciole::TerminalSession::runs(int row) const {
  if (row < 0 || row >= m_rows) {
    return {};
  }
  std::vector<Cell> cells;
  cells.reserve(static_cast<std::size_t>(m_columns));
  for (int column = 0; column < m_columns; ++column) {
    cells.push_back(cellAt(row, column));
  }
  return buildRuns(m_columns, cells);
}

luciole::TerminalSession::Cell luciole::TerminalSession::scrollbackCellAt(int line, int column) const {
  if (line < 0 || static_cast<std::size_t>(line) >= m_scrollback.size()) {
    return {};
  }
  const std::vector<VTermScreenCell>& saved = m_scrollback[static_cast<std::size_t>(line)];
  if (column < 0 || static_cast<std::size_t>(column) >= saved.size()) {
    return {};
  }
  return decodeCell(saved[static_cast<std::size_t>(column)]);
}

std::vector<luciole::TerminalSession::Run> luciole::TerminalSession::scrollbackRuns(int line) const {
  if (line < 0 || static_cast<std::size_t>(line) >= m_scrollback.size()) {
    return {};
  }
  const std::vector<VTermScreenCell>& saved = m_scrollback[static_cast<std::size_t>(line)];
  std::vector<Cell> cells;
  cells.reserve(saved.size());
  for (const VTermScreenCell& cell : saved) {
    cells.push_back(decodeCell(cell));
  }
  return buildRuns(static_cast<int>(saved.size()), cells);
}

int luciole::TerminalSession::onDamage(VTermRect rect, void* user) {
  auto& session = *static_cast<TerminalSession*>(user);
  for (int row = rect.start_row; row < rect.end_row; ++row) {
    session.markRowDirty(row);
  }
  return 1;
}

int luciole::TerminalSession::onMoveCursor(VTermPos pos, VTermPos /*oldPos*/, int visible, void* user) {
  auto& session = *static_cast<TerminalSession*>(user);
  session.m_cursorColumn = pos.col;
  session.m_cursorRow = pos.row;
  session.m_cursorVisible = visible != 0;
  return 1;
}

int luciole::TerminalSession::onSetTermProp(VTermProp prop, VTermValue* value, void* user) {
  auto& session = *static_cast<TerminalSession*>(user);
  if (value == nullptr) {
    return 1;
  }
  if (prop == VTERM_PROP_CURSORVISIBLE) {
    session.m_cursorVisible = value->boolean != 0;
  } else if (prop == VTERM_PROP_MOUSE) {
    session.m_mouseMode =
        std::clamp(value->number, static_cast<int>(VTERM_PROP_MOUSE_NONE), static_cast<int>(VTERM_PROP_MOUSE_MOVE));
  } else if (prop == VTERM_PROP_ALTSCREEN) {
    session.m_altScreen = value->boolean != 0;
  }
  return 1;
}

int luciole::TerminalSession::onResize(int rows, int columns, void* user) {
  auto& session = *static_cast<TerminalSession*>(user);
  session.m_rows = rows;
  session.m_columns = columns;
  session.markAllDirty();
  return 1;
}

int luciole::TerminalSession::onPushLine(int columns, const VTermScreenCell* cells, void* user) {
  auto& session = *static_cast<TerminalSession*>(user);
  session.m_scrollback.emplace_back(cells, cells + columns);
  while (session.m_scrollback.size() > kScrollbackLines) {
    session.m_scrollback.pop_front();
    ++session.m_scrollbackGeneration;
  }
  return 1;
}
