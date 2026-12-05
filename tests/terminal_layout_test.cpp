#include "platform/terminal_layout.h"
#include "test_check.h"

namespace {
  void testRowFormula() {
    TEST_CHECK(luciole::terminalRowsForHeight(100.0F, 12.0F, 4.0F, 16.0F) == 6);
    TEST_CHECK(luciole::terminalRowsForHeight(100.0F, 0.0F, 0.0F, 16.0F) == 7);
    TEST_CHECK(luciole::terminalRowsForHeight(20.0F, 12.0F, 4.0F, 16.0F) == 5);
    TEST_CHECK(luciole::terminalRowsForHeight(100.0F, 12.0F, 4.0F, 0.0F) == 5);
  }
} // namespace

int main() {
  testRowFormula();
  return 0;
}
