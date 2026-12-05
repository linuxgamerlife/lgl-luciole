#include "platform/terminal_start.h"
#include "test_check.h"

#include <string>

namespace {
  void testStartGate() {
    luciole::TerminalStartGate gate;
    gate.request();
    gate.request();
    TEST_CHECK(gate.pending());
    TEST_CHECK(gate.take());
    TEST_CHECK(!gate.take());
    TEST_CHECK(gate.starts() == 1);
    gate.request();
    gate.cancel();
    TEST_CHECK(!gate.take());
    TEST_CHECK(gate.starts() == 1);
  }

  void testEarlyInput() {
    luciole::TerminalEarlyInput input;
    TEST_CHECK(input.append("abc", true, 64));
    TEST_CHECK(input.pending());
    TEST_CHECK(input.take() == "abc");
    TEST_CHECK(input.pending());
    input.clear();
    TEST_CHECK(!input.pending());
    TEST_CHECK(input.append("\r", false, 64));
    TEST_CHECK(!input.pending());
    input.clear();
    TEST_CHECK(input.append("\x1b[A", true, 64));
    TEST_CHECK(input.pending());
    input.clear();
    TEST_CHECK(input.append("\x03", true, 64));
    TEST_CHECK(!input.pending());
    input.clear();
    TEST_CHECK(!input.append(std::string(10, 'x'), true, 4));
    TEST_CHECK(input.take() == "xxxx");
    TEST_CHECK(input.pending());
  }
} // namespace

int main() {
  testStartGate();
  testEarlyInput();
  return 0;
}
