#include "platform/terminal_pty.h"
#include "test_check.h"

namespace {
  void testCdCommand() {
    TEST_CHECK(luciole::cdCommand("/home/user/files") == "cd -- '/home/user/files'\r");
    TEST_CHECK(luciole::cdCommand("/home/user/my files") == "cd -- '/home/user/my files'\r");
    TEST_CHECK(luciole::cdCommand("/home/user/it's here") == "cd -- '/home/user/it'\\''s here'\r");
  }
} // namespace

int main() {
  testCdCommand();
  return 0;
}
