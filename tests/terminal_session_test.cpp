#include "platform/terminal_session.h"
#include "test_check.h"
#include "ui/palette.h"

#include <string>

namespace {
  std::string rowText(const luciole::TerminalSession& session, int row) {
    std::string text;
    for (int column = 0; column < session.columns(); ++column) {
      const auto cell = session.cellAt(row, column);
      if (cell.width > 0) {
        text += cell.text.empty() ? " " : cell.text;
      }
    }
    while (!text.empty() && text.back() == ' ') {
      text.pop_back();
    }
    return text;
  }

  void testLines() {
    luciole::TerminalSession session;
    session.feed("hello\r\nworld");
    TEST_CHECK(rowText(session, 0) == "hello");
    TEST_CHECK(rowText(session, 1) == "world");
  }

  void testColors() {
    Palette known = palette;
    known.error = rgbHex(0xcc0000);
    known.onSurface = rgbHex(0xeeeeee);
    setPalette(known);
    luciole::TerminalSession session;
    session.feed("\x1b[31mred\x1b[0mplain");
    const auto runs = session.runs(0);
    TEST_CHECK(runs.size() >= 2);
    TEST_CHECK(runs.front().text == "red");
    TEST_CHECK(runs.front().foreground == resolveColorSpec(colorSpecFromRole(ColorRole::Error)));
    TEST_CHECK(!runs.front().drawBackground);
    TEST_CHECK(runs.back().text == "plain");
    TEST_CHECK(runs.back().foreground == session.defaultForeground());
  }

  void testPaletteAnsi() {
    Palette known = palette;
    known.error = rgbHex(0x123456);
    setPalette(known);
    luciole::TerminalSession session;
    session.feed("\x1b[31mX");
    const auto runs = session.runs(0);
    TEST_CHECK(!runs.empty());
    TEST_CHECK(runs.front().foreground == known.error);
  }

  void testScrollback() {
    luciole::TerminalSession session(10, 3);
    session.feed("line0\r\nline1\r\nline2\r\nline3\r\nline4\r\nline5");
    TEST_CHECK(session.scrollbackCount() >= 3);
    const int oldest = 0;
    const auto runs = session.scrollbackRuns(oldest);
    TEST_CHECK(!runs.empty());
    TEST_CHECK(runs.front().text == "line0");
  }

  void testEraseToEnd() {
    luciole::TerminalSession session;
    session.feed("abc\r\x1b[Kxy");
    TEST_CHECK(rowText(session, 0) == "xy");
    TEST_CHECK(session.cellAt(0, 2).text == " ");
    TEST_CHECK(session.cellAt(0, 3).text == " ");
  }

  void testCursorAddressing() {
    luciole::TerminalSession session;
    session.feed("\x1b[2;3HZ");
    TEST_CHECK(session.cellAt(1, 2).text == "Z");
    TEST_CHECK(session.cursorRow() == 1);
    TEST_CHECK(session.cursorColumn() == 3);
  }

  void testWrapping() {
    luciole::TerminalSession session(5, 3);
    session.feed("abcdef");
    TEST_CHECK(rowText(session, 0) == "abcde");
    TEST_CHECK(rowText(session, 1) == "f");
  }

  void testResize() {
    luciole::TerminalSession session(5, 3);
    session.feed("abc");
    session.resize(10, 4);
    TEST_CHECK(session.columns() == 10);
    TEST_CHECK(session.rows() == 4);
    TEST_CHECK(rowText(session, 0) == "abc");
  }
} // namespace

int main() {
  testLines();
  testColors();
  testPaletteAnsi();
  testScrollback();
  testEraseToEnd();
  testCursorAddressing();
  testWrapping();
  testResize();
  return 0;
}
