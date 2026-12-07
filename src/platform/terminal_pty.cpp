#include "platform/terminal_pty.h"

#include "fs/file_error.h"

#include <array>
#include <cerrno>
#include <climits>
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

extern char** environ;

namespace {
  std::optional<std::string> executablePath(std::string_view name) {
    if (name.empty()) {
      return std::nullopt;
    }
    if (name.contains('/')) {
      std::string path(name);
      if (::access(path.c_str(), X_OK) == 0) {
        return path;
      }
      return std::nullopt;
    }
    const char* path = ::getenv("PATH");
    if (path == nullptr) {
      return std::nullopt;
    }
    std::string_view entries(path);
    while (true) {
      const auto separator = entries.find(':');
      const std::string_view directory = entries.substr(0, separator);
      std::string candidate = directory.empty() ? "." : std::string(directory);
      candidate += '/';
      candidate += name;
      if (::access(candidate.c_str(), X_OK) == 0) {
        return candidate;
      }
      if (separator == std::string_view::npos) {
        return std::nullopt;
      }
      entries.remove_prefix(separator + 1);
    }
  }

  bool executableInPath(std::string_view name) { return executablePath(name).has_value(); }

  std::string absolutePath(std::string path) {
    if (path.empty() || path.front() == '/') {
      return path;
    }
    std::array<char, PATH_MAX> buffer{};
    if (::getcwd(buffer.data(), buffer.size()) == nullptr) {
      return path;
    }
    std::string result(buffer.data());
    result += '/';
    result += path;
    return result;
  }

  std::vector<std::string> childEnvironment() {
    std::vector<std::string> values;
    for (char** item = ::environ; item != nullptr && *item != nullptr; ++item) {
      const std::string_view entry(*item);
      if (entry.starts_with("TERM=") || entry.starts_with("COLORTERM=")) {
        continue;
      }
      values.emplace_back(entry);
    }
    values.emplace_back("TERM=xterm-256color");
    values.emplace_back("COLORTERM=truecolor");
    return values;
  }

  void setChildTerminal(int slave) {
    if (::setsid() < 0) {
      ::_exit(127);
    }
    if (::ioctl(slave, TIOCSCTTY, 0) < 0) {
      ::_exit(127);
    }
  }

  bool cdNeedsQuoting(std::string_view path) {
    if (path.empty() || path.front() == '-') {
      return true;
    }
    for (const char c : path) {
      const bool safe = (c >= 'A' && c <= 'Z')
          || (c >= 'a' && c <= 'z')
          || (c >= '0' && c <= '9')
          || c == '/'
          || c == '.'
          || c == '_'
          || c == '-';
      if (!safe) {
        return true;
      }
    }
    return false;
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
  if (!cdNeedsQuoting(path)) {
    std::string command = "cd ";
    command += path;
    command += '\r';
    return command;
  }
  std::string command = (!path.empty() && path.front() == '-') ? "cd -- '" : "cd '";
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

std::string luciole::pasteBytes(std::string_view text) {
  std::string bytes;
  bytes.reserve(text.size());
  for (std::size_t index = 0; index < text.size(); ++index) {
    const char c = text[index];
    const auto value = static_cast<unsigned char>(c);
    if (c == '\r') {
      bytes.push_back('\r');
      if (index + 1 < text.size() && text[index + 1] == '\n') {
        ++index;
      }
      continue;
    }
    if (value == '\n') {
      bytes.push_back('\r');
      continue;
    }
    if (value < 0x20 && value != '\t') {
      continue;
    }
    bytes.push_back(c);
  }
  return bytes;
}

bool luciole::pasteNeedsConfirmation(std::string_view text) {
  for (const char c : text) {
    const auto value = static_cast<unsigned char>(c);
    if (value < 0x20 && value != '\t') {
      return true;
    }
  }
  return false;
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
  std::string executable = executablePath(shell.command).value_or(std::string{});
  executable = absolutePath(std::move(executable));
  if (executable.empty() || ::access(executable.c_str(), X_OK) != 0) {
    executable = "/bin/sh";
  }
  std::vector<char> argument0(shell.command.begin(), shell.command.end());
  argument0.push_back('\0');
  char* arguments[] = {argument0.data(), nullptr};
  std::vector<std::string> environment = childEnvironment();
  std::vector<char*> environmentPointers;
  environmentPointers.reserve(environment.size() + 1);
  for (auto& entry : environment) {
    environmentPointers.push_back(entry.data());
  }
  environmentPointers.push_back(nullptr);
  std::string cwdWarning;
  if (cwd) {
    cwdWarning = "lgl-luciole: warning: cannot change directory to '" + *cwd + "'\n";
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
  (void)::fcntl(master, F_SETFD, FD_CLOEXEC);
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
    if (cwd && ::chdir(cwd->c_str()) != 0 && !cwdWarning.empty()) {
      const auto written = ::write(STDERR_FILENO, cwdWarning.data(), cwdWarning.size());
      (void)written;
    }
    ::execve(executable.c_str(), arguments, environmentPointers.data());
    ::_exit(127);
  }
  ::close(slave);
  const int flags = ::fcntl(m_master.get(), F_GETFL, 0);
  if (flags >= 0) {
    (void)::fcntl(m_master.get(), F_SETFL, flags | O_NONBLOCK);
  }
  m_pid = pid;
}

std::size_t luciole::TerminalPty::write(std::string_view bytes) {
  if (m_master.get() < 0) {
    return 0;
  }
  if (m_pendingOffset > 0) {
    m_pending.erase(0, m_pendingOffset);
    m_pendingOffset = 0;
  }
  std::size_t accepted = 0;
  while (accepted < bytes.size()) {
    flush();
    if (m_pending.size() >= kMaximumPendingBytes) {
      break;
    }
    const std::size_t room = kMaximumPendingBytes - m_pending.size();
    const std::size_t remaining = bytes.size() - accepted;
    const std::size_t chunk = remaining < room ? remaining : room;
    m_pending.append(bytes.data() + accepted, chunk);
    accepted += chunk;
  }
  flush();
  return accepted;
}

void luciole::TerminalPty::flush() {
  const int fd = m_master.get();
  if (fd < 0) {
    return;
  }
  while (m_pendingOffset < m_pending.size()) {
    const auto count =
        ::write(fd, m_pending.data() + m_pendingOffset, m_pending.size() - m_pendingOffset);
    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        return;
      }
      m_pending.clear();
      m_pendingOffset = 0;
      return;
    }
    if (count == 0) {
      return;
    }
    m_pendingOffset += static_cast<std::size_t>(count);
  }
  m_pending.clear();
  m_pendingOffset = 0;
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
  m_pending.clear();
  m_pendingOffset = 0;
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
