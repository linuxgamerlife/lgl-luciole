#include "platform/terminal_layout.h"
#include "test_check.h"

namespace {
  void testRowFormula() {
    TEST_CHECK(luciole::terminalRowsForHeight(100.0F, 12.0F, 4.0F, 16.0F) == 6);
    TEST_CHECK(luciole::terminalRowsForHeight(100.0F, 0.0F, 0.0F, 16.0F) == 7);
    TEST_CHECK(luciole::terminalRowsForHeight(20.0F, 12.0F, 4.0F, 16.0F) == 5);
    TEST_CHECK(luciole::terminalRowsForHeight(100.0F, 12.0F, 4.0F, 0.0F) == 5);
  }

  void testContentHeight() {
    TEST_CHECK(luciole::terminalContentHeight(600.0F, 0.0F, false) == 600.0F);
    TEST_CHECK(luciole::terminalContentHeight(600.0F, 240.0F, true) == 600.0F);
    TEST_CHECK(luciole::terminalContentHeight(600.0F, 240.0F, false) == 360.0F);
    TEST_CHECK(luciole::terminalContentHeight(100.0F, 240.0F, false) == 1.0F);
    TEST_CHECK(luciole::terminalContentHeight(0.0F, 0.0F, true) == 1.0F);
  }

  void testCellMapping() {
    const auto plain = luciole::terminalCellAtPoint(9.0F, 25.0F, 8.0F, 10.0F, 20.0F, 80, 24, 0, 100);
    TEST_CHECK(plain.line == 100);
    TEST_CHECK(plain.column == 0);
    const auto scrolled = luciole::terminalCellAtPoint(19.0F, 45.0F, 8.0F, 10.0F, 20.0F, 80, 24, 2, 100);
    TEST_CHECK(scrolled.line == 99);
    TEST_CHECK(scrolled.column == 1);
    const auto clamped = luciole::terminalCellAtPoint(-50.0F, 10'000.0F, 8.0F, 10.0F, 20.0F, 80, 24, 0, 100);
    TEST_CHECK(clamped.line == 123);
    TEST_CHECK(clamped.column == 0);
    const auto pastStart = luciole::terminalCellAtPoint(9.0F, 9.0F, 8.0F, 10.0F, 20.0F, 80, 24, 500, 100);
    TEST_CHECK(pastStart.line == 0);
    TEST_CHECK(pastStart.column == 0);
  }
} // namespace

int main() {
  testRowFormula();
  testContentHeight();
  testCellMapping();
  return 0;
}
