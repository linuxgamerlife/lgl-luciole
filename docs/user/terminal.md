# Terminal panel

Press `F4` to open the terminal panel when it is closed. While the panel has focus, `F4` closes it; from anywhere else, `F4` focuses the open panel. The panel starts in the active pane's folder, in either pane of a split view. Drag the handle above the panel to resize it; Luciole remembers the height.

**Settings → General → Terminal** controls the panel. **Terminal Shell** selects Automatic, Bash, Zsh or Fish; Automatic follows `$SHELL`. **Keep Folder in Sync** changes the shell's folder when you browse and the browser's folder when you `cd` in the shell. Syncing runs a normal `cd` command: simple paths appear unquoted in shell history, while paths with spaces or shell characters are quoted.

## Mouse

Dragging selects text locally, and right-clicking opens a menu with copy, paste and select all. When a full-screen program enables mouse reporting, left-click, middle-click and the wheel go to the program, and right-click still opens the terminal menu. Hold `Shift` to keep a gesture local: `Shift`+click or drag selects text, `Shift`+wheel scrolls the panel's scrollback, and `Shift`+right-click forwards the click to the program.

## Keyboard

Plain `Enter` sends Enter. When an application requests the Kitty keyboard protocol or xterm `modifyOtherKeys`, `Shift+Enter`, `Ctrl+Enter` and `Alt+Enter` send modified Enter, so terminal applications such as opencode can insert a newline instead of submitting.

`Shift+PageUp` and `Shift+PageDown` scroll the panel's local scrollback. All other modified navigation and editing keys go to the terminal application, including `Shift+Home`, `Shift+End`, modified arrows and `F1`-`F12`.

`Ctrl+Shift+C` copies the selection and `Ctrl+Shift+V` pastes. A paste that contains a line break or another control character asks for confirmation first. When the application requests bracketed paste, the panel marks pasted text so the application can distinguish it from typing.

## Colors

The panel follows Noctalia's built-in Luciole template at `$XDG_CONFIG_HOME/luciole/colors.toml`, normally `~/.config/luciole/colors.toml`. Luciole's settings stay under `$XDG_CONFIG_HOME/lgl-luciole`. See [Theming](theming.md).

## Current limits

This release covers modified navigation, editing and `F1`-`F12` keys. Advanced Kitty features such as key release, key event types and alternate-key reporting remain out of scope.
