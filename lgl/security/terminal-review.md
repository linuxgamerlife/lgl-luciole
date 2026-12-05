# Terminal security review

Read-only review of the embedded terminal panel on `lgl`, 2026-12-05.
No Critical or High findings.

## Findings

### F1 Medium: paste executes control data

`terminal_controller.cpp:341-351` writes clipboard text after only `\n` to `\r`
conversion. There is no bracketed paste and no C0 filtering. Copying a block
such as `echo safe⏎rm -rf ~/x` from a page and pasting with Ctrl+Shift+V runs
the second line without confirmation. Local, requires a user paste.

Fix: wrap pasted text in bracketed paste sequences when the shell has enabled
them, and strip C0 except TAB and CR, or confirm multi-line pastes.

### F2 Medium: directory-follow `cd` can execute a pending line

`terminal_controller.cpp:300-305`, `:496`, `terminal_pty.cpp:79-90` guard only
on the shell being the foreground process group. A builtin such as `read`, a
REPL, a shell with job control disabled, or a half-typed or multi-line input
line can own the tty. The injected `cd -- '<path>'\r` is then typed into that
line, and its CR executes the user's partial input. Automatic navigation can
trigger it, for example when the current directory is deleted.

Quoting itself is sound, so the path cannot inject. The problem is timing.

Fix: require a prompt state, for example OSC 133 or 1337 markers from shell
integration, and no pending input line, before writing `cd`. Otherwise defer.

### F3 Medium: fork from a multithreaded process

`terminal_pty.cpp:126-142` forks and then calls `std::println`, `setenv` and
allocates a `std::vector` in the child. If a thumbnail or transfer thread holds
the malloc or stdio lock at fork time, the child can deadlock before `execvp`
and the panel never gets a prompt. Nondeterministic; more likely while a large
thumbnail or transfer job is running.

Fix: build argv and env before the fork, call `execve`, keep only
async-signal-safe calls in the child, or use `posix_spawn`.

### F4 Low: PTY master is not close-on-exec

`terminal_pty.cpp:118,144`. The `Fd` wrapper never sets `FD_CLOEXEC`, so every
shell and command inherits the master. Background jobs keep a closed panel's
PTY alive. Repro: `ls -l /proc/self/fd` inside the shell shows the ptmx.

Fix: `fcntl(master, F_SETFD, FD_CLOEXEC)` before fork.

### F5 Low: no SIGCHLD handling, `reap()` is dead code

`terminal_pty.cpp:184-195`. Exit is detected only through PTY EOF
(`terminal_controller.cpp:441-464`). If a grandchild holds the slave open, as
with `sleep 300 & exit`, the shell remains a zombie and follow polling and
`running()` keep reporting it alive until the panel is closed.

Fix: `waitpid(WNOHANG)` from the poll or timer and treat a reaped pid as
exited.

### F6 Low: nonblocking write drops data on EAGAIN

`terminal_pty.cpp:159-165` discards bytes when the master returns `EAGAIN`.
The slave input queue is about 4 KiB, so large pastes, and near-`PATH_MAX`
`cd` commands, can be truncated mid-quote.

Fix: buffer pending bytes and flush on `POLLOUT`.

## Positive checks

- `cd` quoting is sound: single quotes are escaped as `'\''`, `--` blocks
  option injection, and only native paths are used (`location.cpp:71-77`).
  Tests cover spaces and a quote.
- Terminal output cannot write the clipboard or spoof the header: no selection
  or OSC 52 handlers, Pango markup is escaped (`terminal_view.cpp:28-45`), and
  the header holds only the close button (`terminal_controller.cpp:225-241`).
- Shell choice is a validated enum (`settings.cpp:74-79`). `$SHELL` is only an
  exec path. `terminal_command` goes through `g_shell_parse_argv` and
  `g_find_program_in_path`, never `sh -c`.
- Scrollback is capped at 2000 lines (`terminal_session.cpp:10`). Cell and
  damage access are bounds-checked. Keys and paste are routed only while the
  panel has focus.

## Tested

Meson debug build in `fedora-dev1` (`/tmp/opencode/mrrobot-build`).
`terminal-keys`, `terminal-session`, `terminal-pty` and `terminal-layout`
pass.

Not tested: live Wayland clipboard, real bash/zsh/fish/dash sessions,
newline, backslash, trailing `-` and near-`PATH_MAX` paths, external-terminal
`terminal_command` newline handling, multi-page fd interaction, sanitizers or
fuzzing.
