#include "platform/terminal_keys.h"

#include "core/input/key_modifiers.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace {
  void appendUtf8(std::string& out, std::uint32_t codepoint) {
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

  std::string_view specialKey(std::uint32_t sym, bool shift) {
    switch (sym) {
    case XKB_KEY_Return:
    case XKB_KEY_KP_Enter:
      return "\r";
    case XKB_KEY_BackSpace:
      return std::string_view("\x7F", 1);
    case XKB_KEY_Tab:
      return shift ? "\x1B[Z" : "\t";
    case XKB_KEY_ISO_Left_Tab:
      return "\x1B[Z";
    case XKB_KEY_Escape:
      return std::string_view("\x1B", 1);
    case XKB_KEY_Left:
      return "\x1B[D";
    case XKB_KEY_Right:
      return "\x1B[C";
    case XKB_KEY_Up:
      return "\x1B[A";
    case XKB_KEY_Down:
      return "\x1B[B";
    case XKB_KEY_Home:
      return "\x1B[H";
    case XKB_KEY_End:
      return "\x1B[F";
    case XKB_KEY_Prior:
      return "\x1B[5~";
    case XKB_KEY_Next:
      return "\x1B[6~";
    case XKB_KEY_Insert:
      return "\x1B[2~";
    case XKB_KEY_Delete:
      return "\x1B[3~";
    case XKB_KEY_F1:
      return "\x1BOP";
    case XKB_KEY_F2:
      return "\x1BOQ";
    case XKB_KEY_F3:
      return "\x1BOR";
    case XKB_KEY_F4:
      return "\x1BOS";
    case XKB_KEY_F5:
      return "\x1B[15~";
    case XKB_KEY_F6:
      return "\x1B[17~";
    case XKB_KEY_F7:
      return "\x1B[18~";
    case XKB_KEY_F8:
      return "\x1B[19~";
    case XKB_KEY_F9:
      return "\x1B[20~";
    case XKB_KEY_F10:
      return "\x1B[21~";
    case XKB_KEY_F11:
      return "\x1B[23~";
    case XKB_KEY_F12:
      return "\x1B[24~";
    default:
      return {};
    }
  }

  std::uint32_t controlCode(std::uint32_t sym) {
    std::uint32_t lower = sym;
    if (lower >= XKB_KEY_A && lower <= XKB_KEY_Z) {
      lower += XKB_KEY_a - XKB_KEY_A;
    }
    if (lower >= XKB_KEY_a && lower <= XKB_KEY_z) {
      return lower - XKB_KEY_a + 1U;
    }
    switch (lower) {
    case XKB_KEY_space:
    case XKB_KEY_at:
      return 0U;
    case XKB_KEY_bracketleft:
      return 0x1BU;
    case XKB_KEY_backslash:
      return 0x1CU;
    case XKB_KEY_bracketright:
      return 0x1DU;
    case XKB_KEY_asciicircum:
      return 0x1EU;
    case XKB_KEY_underscore:
      return 0x1FU;
    default:
      return 0U;
    }
  }

  std::string modifiedCsi(char command, std::uint32_t mods) { return "\x1B[1;" + std::to_string(mods) + command; }

  std::string modifiedTilde(std::uint32_t number, std::uint32_t mods) {
    return "\x1B[" + std::to_string(number) + ";" + std::to_string(mods) + "~";
  }

  std::string modifiedSpecialKey(std::uint32_t sym, std::uint32_t mods) {
    switch (sym) {
    case XKB_KEY_Up:
      return modifiedCsi('A', mods);
    case XKB_KEY_Down:
      return modifiedCsi('B', mods);
    case XKB_KEY_Right:
      return modifiedCsi('C', mods);
    case XKB_KEY_Left:
      return modifiedCsi('D', mods);
    case XKB_KEY_Home:
      return modifiedCsi('H', mods);
    case XKB_KEY_End:
      return modifiedCsi('F', mods);
    case XKB_KEY_Insert:
      return modifiedTilde(2, mods);
    case XKB_KEY_Delete:
      return modifiedTilde(3, mods);
    case XKB_KEY_Prior:
      return modifiedTilde(5, mods);
    case XKB_KEY_Next:
      return modifiedTilde(6, mods);
    case XKB_KEY_F1:
      return modifiedCsi('P', mods);
    case XKB_KEY_F2:
      return modifiedCsi('Q', mods);
    case XKB_KEY_F3:
      return modifiedCsi('R', mods);
    case XKB_KEY_F4:
      return modifiedCsi('S', mods);
    case XKB_KEY_F5:
      return modifiedTilde(15, mods);
    case XKB_KEY_F6:
      return modifiedTilde(17, mods);
    case XKB_KEY_F7:
      return modifiedTilde(18, mods);
    case XKB_KEY_F8:
      return modifiedTilde(19, mods);
    case XKB_KEY_F9:
      return modifiedTilde(20, mods);
    case XKB_KEY_F10:
      return modifiedTilde(21, mods);
    case XKB_KEY_F11:
      return modifiedTilde(23, mods);
    case XKB_KEY_F12:
      return modifiedTilde(24, mods);
    default:
      return {};
    }
  }
} // namespace

std::string luciole::terminal_keys::encode(const KeyboardEvent& event, const KeyboardProtocol& protocol) {
  if (!event.pressed || event.preedit || (event.modifiers & KeyMod::Super) != 0) {
    return {};
  }
  const bool alt = (event.modifiers & KeyMod::Alt) != 0;
  const bool ctrl = (event.modifiers & KeyMod::Ctrl) != 0;
  const bool shift = (event.modifiers & KeyMod::Shift) != 0;
  const bool modified = alt || ctrl || shift;
  const std::uint32_t mods = 1U + (shift ? 1U : 0U) + (alt ? 2U : 0U) + (ctrl ? 4U : 0U);
  if ((event.sym == XKB_KEY_Return || event.sym == XKB_KEY_KP_Enter) && modified) {
    if ((protocol.kittyFlags & (1 | 8)) != 0) {
      return "\x1b[13;" + std::to_string(mods) + "u";
    }
    if (protocol.modifyOtherKeys >= 1) {
      return "\x1b[27;" + std::to_string(mods) + ";13~";
    }
  }
  if (event.sym == XKB_KEY_Tab || event.sym == XKB_KEY_ISO_Left_Tab) {
    if (shift || event.sym == XKB_KEY_ISO_Left_Tab) {
      return "\x1B[Z";
    }
    if (ctrl || alt) {
      if ((protocol.kittyFlags & (1 | 8)) != 0) {
        return "\x1B[9;" + std::to_string(mods) + "u";
      }
      if (protocol.modifyOtherKeys == 2) {
        return "\x1B[27;" + std::to_string(mods) + ";9~";
      }
      if (alt) {
        return "\x1B\t";
      }
    }
    return "\t";
  }
  if (event.sym == XKB_KEY_BackSpace) {
    if (!modified) {
      return "\x7F";
    }
    if ((protocol.kittyFlags & (1 | 8)) != 0) {
      return "\x1B[127;" + std::to_string(mods) + "u";
    }
    if (protocol.modifyOtherKeys == 2) {
      return "\x1B[27;" + std::to_string(mods) + ";127~";
    }
    if (alt) {
      std::string out = "\x1B";
      out.push_back(ctrl ? '\x08' : '\x7F');
      return out;
    }
    return ctrl ? "\x08" : "\x7F";
  }
  if (modified) {
    if (const std::string special = modifiedSpecialKey(event.sym, mods); !special.empty()) {
      return special;
    }
  }
  std::string out;
  if (alt) {
    out.push_back('\x1B');
  }
  if (const std::string_view special = specialKey(event.sym, shift); !special.empty()) {
    out.append(special);
    return out;
  }
  if (ctrl) {
    if (const std::uint32_t code = controlCode(event.sym);
        code != 0U || event.sym == XKB_KEY_space || event.sym == XKB_KEY_at) {
      out.push_back(static_cast<char>(code));
      return out;
    }
  }
  std::uint32_t codepoint = event.utf32;
  if (codepoint == 0U && event.sym >= 0x20U && event.sym < 0x7FU) {
    codepoint = event.sym;
  }
  if (codepoint >= 0x20U && codepoint != 0x7FU) {
    appendUtf8(out, codepoint);
  }
  return out;
}

bool luciole::terminal_keys::mayLeavePartialLine(
    std::uint32_t sym, std::uint32_t utf32, std::uint32_t modifiers
) {
  const bool ctrl = (modifiers & KeyMod::Ctrl) != 0;
  const bool alt = (modifiers & KeyMod::Alt) != 0;
  const bool super = (modifiers & KeyMod::Super) != 0;
  if (alt || super) {
    return false;
  }
  if (ctrl) {
    return sym == XKB_KEY_r || sym == XKB_KEY_R || sym == XKB_KEY_p || sym == XKB_KEY_P || sym == XKB_KEY_n
        || sym == XKB_KEY_N;
  }
  if (sym == XKB_KEY_Tab || sym == XKB_KEY_ISO_Left_Tab || sym == XKB_KEY_Up || sym == XKB_KEY_Down) {
    return true;
  }
  return utf32 >= 0x20U && utf32 != 0x7FU;
}
