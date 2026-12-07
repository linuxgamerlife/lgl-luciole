#include "platform/terminal_session.h"
#include "test_check.h"
#include "ui/palette.h"

#include <string>
#include <string_view>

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

  void testDeviceAttributes() {
    luciole::TerminalSession session;
    std::string output;
    session.setOutputCallback([&output](std::string_view bytes) { output.append(bytes); });
    session.feed("\x1b[c");
    TEST_CHECK(output == "\x1b[?1;2c");
  }

  void testMouseReporting() {
    luciole::TerminalSession session;
    std::string output;
    session.setOutputCallback([&output](std::string_view bytes) { output.append(bytes); });
    session.feed("\x1b[?1000h\x1b[?1006h");
    TEST_CHECK(session.mouseMode() == VTERM_PROP_MOUSE_CLICK);
    session.mouseMove(1, 2);
    session.mouseButton(1, true);
    session.mouseButton(1, false);
    TEST_CHECK(output == "\x1b[<0;3;2M\x1b[<0;3;2m");
    output.clear();
    session.mouseButton(4, true);
    TEST_CHECK(output == "\x1b[<64;3;2M");
    session.feed("\x1b[?1000l");
    TEST_CHECK(session.mouseMode() == VTERM_PROP_MOUSE_NONE);
  }

  void testFocusReporting() {
    luciole::TerminalSession session;
    std::string output;
    session.setOutputCallback([&output](std::string_view bytes) { output.append(bytes); });
    session.focusIn();
    TEST_CHECK(output.empty());
    session.feed("\x1b[?1004h");
    session.focusIn();
    session.focusOut();
    TEST_CHECK(output == "\x1b[I\x1b[O");
  }

  void testBracketedPaste() {
    luciole::TerminalSession session;
    std::string output;
    session.setOutputCallback([&output](std::string_view bytes) { output.append(bytes); });
    session.startPaste();
    session.endPaste();
    TEST_CHECK(output.empty());
    session.feed("\x1b[?2004h");
    session.startPaste();
    session.endPaste();
    TEST_CHECK(output == "\x1b[200~\x1b[201~");
  }

  void testAltScreenTracking() {
    luciole::TerminalSession session;
    TEST_CHECK(!session.altScreen());
    session.feed("\x1b[?1049h");
    TEST_CHECK(session.altScreen());
    session.feed("\x1b[?1049l");
    TEST_CHECK(!session.altScreen());
  }

  void testResetLeavesAltScreen() {
    luciole::TerminalSession session;
    session.feed("\x1b[?1049h");
    session.feed("ALT");
    session.reset();
    TEST_CHECK(!session.altScreen());
    session.feed("P");
    session.feed("\x1b[?1049l");
    TEST_CHECK(rowText(session, 0) == "P");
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
  testDeviceAttributes();
  testMouseReporting();
  testFocusReporting();
  testBracketedPaste();
  testAltScreenTracking();
  testResetLeavesAltScreen();
  return 0;
}
