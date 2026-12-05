#include "ui/terminal_menu.h"

#include "i18n/i18n.h"

std::vector<ContextMenuControlEntry> luciole::terminalMenuEntries(bool hasSelection) {
  return {
      {.id = static_cast<std::int32_t>(TerminalMenuAction::Copy),
       .label = i18n::tr("actions.clipboard.copy"),
       .enabled = hasSelection,
       .glyph = "copy"},
      {.id = static_cast<std::int32_t>(TerminalMenuAction::Paste),
       .label = i18n::tr("actions.clipboard.paste"),
       .glyph = "clipboard"},
      {.id = static_cast<std::int32_t>(TerminalMenuAction::SelectAll),
       .label = i18n::tr("shortcuts.command.select-all")},
  };
}
