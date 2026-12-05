#pragma once

#include "ui/controls/context_menu.h"

#include <vector>

namespace luciole {
  enum class TerminalMenuAction : int {
    Copy = 1,
    Paste = 2,
    SelectAll = 3,
  };

  // Copy is disabled without a selection; the ids match TerminalMenuAction.
  std::vector<ContextMenuControlEntry> terminalMenuEntries(bool hasSelection);
} // namespace luciole
