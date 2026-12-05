#pragma once

#include "fs/posix_fd.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <sys/types.h>

namespace luciole {
  // Which shell a new terminal runs. "auto" follows $SHELL.
  struct ShellChoice {
    std::string command;
    // The explicit choice was missing from PATH and the fallback is used.
    bool explicitChoiceMissing = false;
  };

  using ShellAvailable = std::function<bool(std::string_view)>;
  // Picks a shell command: an explicit choice found in PATH, otherwise $SHELL, otherwise /bin/sh.
  ShellChoice resolveShell(std::string_view choice, std::string_view shellEnv, const ShellAvailable& available);

  // A shell command changing to `path`, single-quoted with no expansion.
  std::string cdCommand(std::string_view path);

  // A shell running on a pseudo-terminal. The child gets its own session and the
  // slave as controlling terminal; the parent keeps only the non-blocking master.
  class TerminalPty {
  public:
    TerminalPty() = default;
    ~TerminalPty();
    TerminalPty(const TerminalPty&) = delete;
    TerminalPty& operator=(const TerminalPty&) = delete;

    // Starts the shell chosen by `choice` in `cwd`, inheriting the environment.
    // Throws FileErrorException when no terminal can be created.
    void start(const std::optional<std::string>& cwd, std::string_view choice = "auto");
    void write(std::string_view bytes);
    void resize(unsigned short columns, unsigned short rows);
    // True while the child has not been reaped.
    bool running() const { return m_pid > 0; }
    // Reaps an exited child without blocking; true when it is gone.
    bool reap();
    // Sends SIGHUP to the session and closes the master.
    void kill();
    void close() { kill(); }

    int fd() const { return m_master.get(); }
    pid_t pid() const { return m_pid; }
    // True when the shell is the terminal's foreground process group.
    bool foregroundIsShell() const;

  private:
    Fd m_master;
    pid_t m_pid = -1;
  };
} // namespace luciole
