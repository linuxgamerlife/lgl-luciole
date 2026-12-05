#pragma once

#include "wayland/wayland_seat.h"

#include <string>

namespace luciole::terminal_keys {
  // Bytes a VT expects for `event`; empty for releases, preedit and unhandled keys.
  std::string encode(const KeyboardEvent& event);
  // True for a key that inserts or recalls line content, so automatic cd must wait for Enter.
  bool mayLeavePartialLine(std::uint32_t sym, std::uint32_t utf32, std::uint32_t modifiers);
} // namespace luciole::terminal_keys
