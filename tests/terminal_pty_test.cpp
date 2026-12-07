#include "platform/terminal_pty.h"
#include "test_check.h"

#include <array>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <optional>
#include <poll.h>
#include <string>
#include <unistd.h>

namespace {
  void testCdCommand() {
    TEST_CHECK(luciole::cdCommand("/home/user/files") == "cd /home/user/files\r");
    TEST_CHECK(luciole::cdCommand("/home/user/my files") == "cd '/home/user/my files'\r");
    TEST_CHECK(luciole::cdCommand("/home/user/it's here") == "cd '/home/user/it'\\''s here'\r");
    TEST_CHECK(luciole::cdCommand("-rf") == "cd -- '-rf'\r");
    TEST_CHECK(luciole::cdCommand("/") == "cd /\r");
    TEST_CHECK(luciole::cdCommand("/home/user/$dir") == "cd '/home/user/$dir'\r");
  }

  void testPasteSanitising() {
    TEST_CHECK(luciole::pasteBytes("echo safe\nrm -rf ~/x") == "echo safe\rrm -rf ~/x");
    TEST_CHECK(luciole::pasteBytes("a\tb\r\nc") == "a\tb\rc");
    TEST_CHECK(luciole::pasteBytes("a\r\nb\nc\r\nd") == "a\rb\rc\rd");
    TEST_CHECK(luciole::pasteBytes("a\x01\x1b[31mb") == "a[31mb");
    TEST_CHECK(!luciole::pasteNeedsConfirmation("echo safe"));
    TEST_CHECK(!luciole::pasteNeedsConfirmation("echo\tsafe"));
    TEST_CHECK(luciole::pasteNeedsConfirmation("echo safe\nrm -rf ~/x"));
    TEST_CHECK(luciole::pasteNeedsConfirmation("a\rb"));
    TEST_CHECK(luciole::pasteNeedsConfirmation(std::string("a\0b", 3)));
  }

  void testWriteQueueCap() {
    luciole::TerminalPty pty;
    pty.start(std::nullopt, "/bin/cat");
    TEST_CHECK(pty.running());
    TEST_CHECK(::kill(pty.pid(), SIGSTOP) == 0);
    const std::string bytes(luciole::TerminalPty::kMaximumPendingBytes * 4, 'x');
    const std::size_t accepted = pty.write(bytes);
    TEST_CHECK(accepted < bytes.size());
    TEST_CHECK(accepted > 0);
    TEST_CHECK(pty.hasPendingWrites());
    TEST_CHECK(pty.pendingWriteBytes() <= luciole::TerminalPty::kMaximumPendingBytes);
    pty.kill();
  }

  void testStartReturns() {
    luciole::TerminalPty pty;
    const auto begin = std::chrono::steady_clock::now();
    pty.start(std::nullopt, "/bin/cat");
    const auto elapsed = std::chrono::steady_clock::now() - begin;
    TEST_CHECK(pty.running());
    TEST_CHECK(pty.fd() >= 0);
    TEST_CHECK(elapsed < std::chrono::seconds(2));
    pty.kill();
  }

  void testExit() {
    luciole::TerminalPty pty;
    pty.start(std::optional<std::string>("/tmp"), "/bin/sh");
    TEST_CHECK(pty.running());
    pty.write("exit\r");
    bool eof = false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    std::array<char, 512> buffer{};
    while (std::chrono::steady_clock::now() < deadline) {
      pollfd entry{.fd = pty.fd(), .events = POLLIN, .revents = 0};
      if (::poll(&entry, 1, 50) <= 0) {
        continue;
      }
      const auto count = ::read(pty.fd(), buffer.data(), buffer.size());
      if (count == 0) {
        eof = true;
        break;
      }
      if (count < 0 && errno != EAGAIN && errno != EINTR) {
        eof = true;
        break;
      }
    }
    TEST_CHECK(eof);
    bool reaped = false;
    while (std::chrono::steady_clock::now() < deadline) {
      if (pty.reap()) {
        reaped = true;
        break;
      }
      ::usleep(10000);
    }
    TEST_CHECK(reaped);
    TEST_CHECK(!pty.running());
  }
} // namespace

int main() {
  testCdCommand();
  testPasteSanitising();
  testWriteQueueCap();
  testStartReturns();
  testExit();
  return 0;
}
