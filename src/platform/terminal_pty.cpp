#include "platform/terminal_pty.h"

#include "fs/file_error.h"

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <print>
#include <pty.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace {
  bool executableInPath(std::string_view name) {
    if (name.empty()) {
      return false;
    }
    if (name.contains('/')) {
      return ::access(std::string(name).c_str(), X_OK) == 0;
    }
    const char* path = ::getenv("PATH");
    if (path == nullptr) {
      return false;
    }
    std::string_view entries(path);
    while (true) {
      const auto separator = entries.find(':');
      const std::string_view directory = entries.substr(0, separator);
      std::string candidate = directory.empty() ? "." : std::string(directory);
      candidate += '/';
      candidate += name;
      if (::access(candidate.c_str(), X_OK) == 0) {
        return true;
      }
      if (separator == std::string_view::npos) {
        return false;
      }
      entries.remove_prefix(separator + 1);
    }
  }

  void setChildTerminal(int slave) {
    if (::setsid() < 0) {
      ::_exit(127);
    }
    if (::ioctl(slave, TIOCSCTTY, 0) < 0) {
      ::_exit(127);
    }
  }
} // namespace

luciole::ShellChoice
luciole::resolveShell(std::string_view choice, std::string_view shellEnv, const ShellAvailable& available) {
  ShellChoice result;
  if (choice != "auto") {
    if (available(choice)) {
      result.command = std::string(choice);
      return result;
    }
    result.explicitChoiceMissing = true;
  }
  if (!shellEnv.empty()) {
    result.command = std::string(shellEnv);
    return result;
  }
  result.command = "/bin/sh";
  return result;
}

luciole::TerminalPty::~TerminalPty() { kill(); }

std::string luciole::cdCommand(std::string_view path) {
  std::string command = "cd -- '";
  for (const char c : path) {
    if (c == '\'') {
      command += "'\\''";
    } else {
      command.push_back(c);
    }
  }
  command += "'\r";
  return command;
}

bool luciole::TerminalPty::foregroundIsShell() const {
  if (m_pid <= 0 || m_master.get() < 0) {
    return false;
  }
  const pid_t foreground = ::tcgetpgrp(m_master.get());
  if (foreground < 0) {
    return false;
  }
  return foreground == m_pid;
}

void luciole::TerminalPty::start(const std::optional<std::string>& cwd, std::string_view choice) {
  kill();
  const char* shellEnv = ::getenv("SHELL");
  const ShellChoice shell = resolveShell(choice, shellEnv != nullptr ? shellEnv : "", executableInPath);
  if (shell.explicitChoiceMissing) {
    std::println(stderr, "lgl-luciole: warning: shell '{}' is not available; using {}", choice, shell.command);
  }
  struct winsize size{};
  size.ws_col = 80;
  size.ws_row = 24;
  int master = -1;
  int slave = -1;
  if (::openpty(&master, &slave, nullptr, nullptr, &size) < 0) {
    throwErrno(errno);
  }
  m_master = Fd(master);
  const pid_t pid = ::fork();
  if (pid < 0) {
    const int error = errno;
    ::close(slave);
    (void)m_master.close();
    throwErrno(error);
  }
  if (pid == 0) {
    setChildTerminal(slave);
    if (::dup2(slave, STDIN_FILENO) < 0 || ::dup2(slave, STDOUT_FILENO) < 0
        || ::dup2(slave, STDERR_FILENO) < 0) {
      ::_exit(127);
    }
    ::close(slave);
    if (cwd && ::chdir(cwd->c_str()) != 0) {
      std::println(stderr, "lgl-luciole: warning: cannot change directory to '{}': {}", *cwd, std::strerror(errno));
    }
    (void)::setenv("TERM", "xterm-256color", 1);
    (void)::setenv("COLORTERM", "truecolor", 1);
    std::vector<char> name(shell.command.begin(), shell.command.end());
    name.push_back('\0');
    char* arguments[] = {name.data(), nullptr};
    ::execvp(shell.command.c_str(), arguments);
    ::_exit(127);
  }
  ::close(slave);
  const int flags = ::fcntl(m_master.get(), F_GETFL, 0);
  if (flags >= 0) {
    (void)::fcntl(m_master.get(), F_SETFL, flags | O_NONBLOCK);
  }
  m_pid = pid;
}

void luciole::TerminalPty::write(std::string_view bytes) {
  const int fd = m_master.get();
  if (fd < 0) {
    return;
  }
  std::size_t offset = 0;
  while (offset < bytes.size()) {
    const auto count = ::write(fd, bytes.data() + offset, bytes.size() - offset);
    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      return;
    }
    if (count == 0) {
      return;
    }
    offset += static_cast<std::size_t>(count);
  }
}

void luciole::TerminalPty::resize(unsigned short columns, unsigned short rows) {
  const int fd = m_master.get();
  if (fd < 0 || columns == 0 || rows == 0) {
    return;
  }
  struct winsize size{};
  size.ws_col = columns;
  size.ws_row = rows;
  (void)::ioctl(fd, TIOCSWINSZ, &size);
}

bool luciole::TerminalPty::reap() {
  if (m_pid <= 0) {
    return true;
  }
  int status = 0;
  const pid_t result = ::waitpid(m_pid, &status, WNOHANG);
  if (result == m_pid || (result < 0 && errno == ECHILD)) {
    m_pid = -1;
    return true;
  }
  return false;
}

void luciole::TerminalPty::kill() {
  const pid_t pid = std::exchange(m_pid, -1);
  (void)m_master.close();
  if (pid <= 0) {
    return;
  }
  (void)::kill(-pid, SIGHUP);
  (void)::kill(pid, SIGHUP);
  int status = 0;
  if (::waitpid(pid, &status, WNOHANG) == 0) {
    (void)::kill(pid, SIGKILL);
    (void)::kill(-pid, SIGKILL);
    (void)::waitpid(pid, &status, WNOHANG);
  }
}
