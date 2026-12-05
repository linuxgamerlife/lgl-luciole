#pragma once

#include "wayland/wayland_seat.h"

#include <string>

namespace luciole::terminal_keys {
  // Bytes a VT expects for `event`; empty for releases, preedit and unhandled keys.
  std::string encode(const KeyboardEvent& event);
} // namespace luciole::terminal_keys
