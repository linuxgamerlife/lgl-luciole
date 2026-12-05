# Terminal defect diagnosis

Read-only diagnosis on `lgl`, 2026-12-05. Headless probe only; no GUI run.

## F1: typing dies after scrolling

The view-level path is correct. `TerminalView::onKeyDown` resets
`m_scrollOffset` and forwards the byte (`src/ui/terminal_view.cpp:112-151`).
A headless probe against `build-spike/libluciole-ui.a` produced
`scrollBy(10) offset=10`, then `typed 'a'` gave `out=[a] offset=0`.

The loss is above the view. Keyboard routing is gated on
`m_terminalPanel.focused()` (`src/app/page/browser_page.cpp:1243`), which is
`m_open && focusedArea() == m_view`
(`src/app/page/terminal_controller.cpp:337-339`). The panel is opened with
`focus=false` at startup (`:247-249`) and from settings (`:287-289`).
`toggle()` closes an already-open panel instead of focusing it (`:357-363`).
`InputDispatcher::pointerAxis` never takes focus
(`lib/render/scene/input_dispatcher.cpp:333-350`).

Net effect: a visible, wheel-scrolled panel can have focus on the file list.
It looks alive and swallows no keys.

Fix:
- Every open path must focus the view, or `toggle()` must focus an open but
  unfocused panel instead of closing it.
- Focus the view on the first wheel or axis step.
- Test: scene with `InputDispatcher` and `TerminalView`, axis-scroll while
  unfocused, dispatch `a`, assert `focusedArea() == &view` and output `a`.
  The existing probe becomes a scroll-offset plus byte-forwarding unit test.

## F2: `exit` leaves a dead panel

`pump()` sees EOF or `POLLHUP`, calls `stopSession()` and prints
`terminal.panel.exited`, but never changes `m_open`, visibility or the saved
preference (`terminal_controller.cpp:459-462` vs `:416-432`). The panel stays
on screen with a dead PTY; `m_pty.write()` no-ops
(`terminal_pty.cpp:152-156`), so later keystrokes are dropped.

Fix: on exit, call `close()` so the panel hides, focus returns to the file
list, and `saveTerminalPanel(false)` persists. Optionally offer a restart that
calls `restartSession(cwd)` and focuses the view.

Test: PTY test writes `exit\r\n`, pumps until EOF, asserts
`sessionExited` or `running() == false`, plus a controller seam mapping
"exited while open" to `close()`.

## F3: F4 does not put the cursor in the terminal

Same focus gate as F1. `open(true)` does call `setFocus(m_view)`
(`:387-389`), so a closed panel takes focus. Panels opened by `build()` or
`applySettings()` (`focus=false`), or left open after a `toggle()`, cannot be
reached by F4 because "already open" means `close()` (`:357-363`).

Adjacent defect: the terminal-focused F4 close case lacks `!event.repeat`
(`browser_page.cpp:1244-1247`), so a held F4 closes the panel it just opened.
That will also break an "F4 focuses" fix.

## Uncertainty

The Shift+PageUp-only variant of F1 is not confirmed. The view path is proven
correct, so Shift+PageUp should recover while focused. Confirming needs one
log line of `focused()` and `focusedArea()` at key entry, or a reproduction
with the pointer kept still.

A saved `keybinds.toml` mapping `terminal = F4` (pre-fork default) could
suppress `TerminalPanel` through the fallback-conflict rule
(`keybinds.cpp:625-639`). The current settings have no keybind overrides, and
F4 does open the panel, so this is not active today.

Scratch artifacts: `/tmp/opencode/termprobe/` only. No repo file touched, no
staging, no GUI run.
