#include "platform/terminal_keys.h"
#include "platform/terminal_pty.h"
#include "test_check.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace {
  KeyboardEvent key(std::uint32_t sym, std::uint32_t utf32 = 0, std::uint32_t modifiers = 0) {
    KeyboardEvent event;
    event.sym = sym;
    event.utf32 = utf32;
    event.modifiers = modifiers;
    event.pressed = true;
    return event;
  }

  void testPrintable() {
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_a, 'a')) == "a");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_A, 'A', KeyMod::Shift)) == "A");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_eacute, 0x00E9)) == "\xC3\xA9");
  }

  void testCtrl() {
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_a, 'a', KeyMod::Ctrl)) == std::string("\x01", 1));
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_c, 'c', KeyMod::Ctrl)) == std::string("\x03", 1));
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_d, 'd', KeyMod::Ctrl)) == std::string("\x04", 1));
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_z, 'z', KeyMod::Ctrl)) == std::string("\x1a", 1));
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_space, ' ', KeyMod::Ctrl)) == std::string("\0", 1));
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_bracketleft, '[', KeyMod::Ctrl)) == std::string("\x1B", 1));
  }

  void testAlt() {
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_x, 'x', KeyMod::Alt)) == "\x1Bx");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_a, 'a', KeyMod::Ctrl | KeyMod::Alt)) == "\x1B\x01");
  }

  void testSpecialKeys() {
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Return)) == "\r");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_KP_Enter)) == "\r");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_BackSpace)) == "\x7F");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Tab)) == "\t");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_ISO_Left_Tab)) == "\x1B[Z");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Tab, '\t', KeyMod::Shift)) == "\x1B[Z");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Escape)) == "\x1B");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Up)) == "\x1B[A");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Down)) == "\x1B[B");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Right)) == "\x1B[C");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Left)) == "\x1B[D");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Home)) == "\x1B[H");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_End)) == "\x1B[F");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Prior)) == "\x1B[5~");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Next)) == "\x1B[6~");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Insert)) == "\x1B[2~");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Delete)) == "\x1B[3~");
  }

  void testFunctionKeys() {
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_F1)) == "\x1BOP");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_F5)) == "\x1B[15~");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_F12)) == "\x1B[24~");
  }

  void testModifiedSpecialKeys() {
    struct Case {
      std::uint32_t sym;
      std::uint32_t modifiers;
      const char* expected;
    };
    const Case cases[] = {
        {XKB_KEY_Left, KeyMod::Ctrl, "\x1B[1;5D"},
        {XKB_KEY_Up, KeyMod::Shift, "\x1B[1;2A"},
        {XKB_KEY_Right, KeyMod::Alt, "\x1B[1;3C"},
        {XKB_KEY_Home, KeyMod::Ctrl | KeyMod::Shift, "\x1B[1;6H"},
        {XKB_KEY_End, KeyMod::Alt | KeyMod::Shift, "\x1B[1;4F"},
        {XKB_KEY_Delete, KeyMod::Ctrl, "\x1B[3;5~"},
        {XKB_KEY_Insert, KeyMod::Shift, "\x1B[2;2~"},
        {XKB_KEY_Prior, KeyMod::Ctrl, "\x1B[5;5~"},
        {XKB_KEY_Next, KeyMod::Alt, "\x1B[6;3~"},
        {XKB_KEY_F1, KeyMod::Shift, "\x1B[1;2P"},
        {XKB_KEY_F5, KeyMod::Ctrl, "\x1B[15;5~"},
        {XKB_KEY_F12, KeyMod::Alt, "\x1B[24;3~"},
    };
    for (const Case& item : cases) {
      TEST_CHECK(luciole::terminal_keys::encode(key(item.sym, 0, item.modifiers)) == item.expected);
    }
  }

  void testModifiedTabAndBackspace() {
    using luciole::terminal_keys::KeyboardProtocol;
    const KeyboardProtocol kitty{.kittyFlags = 5};
    const KeyboardProtocol otherKeys{.modifyOtherKeys = 2};
    const auto encode = [](std::uint32_t sym, std::uint32_t modifiers, const KeyboardProtocol& protocol = {}) {
      return luciole::terminal_keys::encode(key(sym, 0, modifiers), protocol);
    };

    TEST_CHECK(encode(XKB_KEY_BackSpace, KeyMod::Ctrl) == std::string("\x08", 1));
    TEST_CHECK(encode(XKB_KEY_BackSpace, KeyMod::Alt) == "\x1B\x7F");
    TEST_CHECK(encode(XKB_KEY_BackSpace, KeyMod::Shift) == "\x7F");
    TEST_CHECK(encode(XKB_KEY_BackSpace, KeyMod::Ctrl | KeyMod::Shift) == std::string("\x08", 1));
    TEST_CHECK(encode(XKB_KEY_BackSpace, KeyMod::Ctrl, kitty) == "\x1B[127;5u");
    TEST_CHECK(encode(XKB_KEY_BackSpace, KeyMod::Ctrl, otherKeys) == "\x1B[27;5;127~");

    TEST_CHECK(encode(XKB_KEY_Tab, KeyMod::Ctrl) == "\t");
    TEST_CHECK(encode(XKB_KEY_Tab, KeyMod::Alt) == "\x1B\t");
    TEST_CHECK(encode(XKB_KEY_Tab, KeyMod::Ctrl, kitty) == "\x1B[9;5u");
    TEST_CHECK(encode(XKB_KEY_Tab, KeyMod::Ctrl, otherKeys) == "\x1B[27;5;9~");
    TEST_CHECK(encode(XKB_KEY_Tab, KeyMod::Shift) == "\x1B[Z");
    TEST_CHECK(encode(XKB_KEY_ISO_Left_Tab, KeyMod::Shift) == "\x1B[Z");
  }

  void testIgnored() {
    KeyboardEvent released = key(XKB_KEY_a, 'a');
    released.pressed = false;
    TEST_CHECK(luciole::terminal_keys::encode(released).empty());
    KeyboardEvent preedit = key(XKB_KEY_a, 'a');
    preedit.preedit = true;
    TEST_CHECK(luciole::terminal_keys::encode(preedit).empty());
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Shift_L)).empty());
  }

  void testModifiedEnter() {
    using luciole::terminal_keys::KeyboardProtocol;
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Return)) == "\r");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Return), KeyboardProtocol{.kittyFlags = 5}) == "\r");
    TEST_CHECK(
        luciole::terminal_keys::encode(key(XKB_KEY_Return, 0, KeyMod::Shift), KeyboardProtocol{.kittyFlags = 5})
        == "\x1b[13;2u"
    );
    TEST_CHECK(
        luciole::terminal_keys::encode(key(XKB_KEY_Return, 0, KeyMod::Alt), KeyboardProtocol{.kittyFlags = 5})
        == "\x1b[13;3u"
    );
    TEST_CHECK(
        luciole::terminal_keys::encode(key(XKB_KEY_Return, 0, KeyMod::Ctrl), KeyboardProtocol{.kittyFlags = 5})
        == "\x1b[13;5u"
    );
    TEST_CHECK(
        luciole::terminal_keys::encode(key(XKB_KEY_Return, 0, KeyMod::Shift), KeyboardProtocol{.modifyOtherKeys = 2})
        == "\x1b[27;2;13~"
    );
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Return, 0, KeyMod::Shift)) == "\r");
    TEST_CHECK(luciole::terminal_keys::encode(key(XKB_KEY_Return, 0, KeyMod::Alt)) == "\x1B\r");
  }

  void testMayLeavePartialLine() {
    const auto pends = [](std::uint32_t sym, std::uint32_t utf32 = 0, std::uint32_t modifiers = 0) {
      return luciole::terminal_keys::mayLeavePartialLine(sym, utf32, modifiers);
    };
    TEST_CHECK(pends(XKB_KEY_a, 'a'));
    TEST_CHECK(pends(XKB_KEY_space, ' '));
    TEST_CHECK(pends(XKB_KEY_eacute, 0x00E9));
    TEST_CHECK(pends(XKB_KEY_Tab, '\t'));
    TEST_CHECK(pends(XKB_KEY_ISO_Left_Tab, 0, KeyMod::Shift));
    TEST_CHECK(pends(XKB_KEY_Up));
    TEST_CHECK(pends(XKB_KEY_Down));
    TEST_CHECK(pends(XKB_KEY_r, 'r', KeyMod::Ctrl));
    TEST_CHECK(pends(XKB_KEY_p, 'p', KeyMod::Ctrl));
    TEST_CHECK(pends(XKB_KEY_n, 'n', KeyMod::Ctrl));
    TEST_CHECK(!pends(XKB_KEY_Return));
    TEST_CHECK(!pends(XKB_KEY_KP_Enter));
    TEST_CHECK(!pends(XKB_KEY_c, 'c', KeyMod::Ctrl));
    TEST_CHECK(!pends(XKB_KEY_Left));
    TEST_CHECK(!pends(XKB_KEY_Right));
    TEST_CHECK(!pends(XKB_KEY_Home));
    TEST_CHECK(!pends(XKB_KEY_End));
    TEST_CHECK(!pends(XKB_KEY_BackSpace));
    TEST_CHECK(!pends(XKB_KEY_Delete));
    TEST_CHECK(!pends(XKB_KEY_a, 'a', KeyMod::Alt));
    TEST_CHECK(!pends(XKB_KEY_a, 'a', KeyMod::Super));
  }

  void testShellResolution() {
    const auto available = [](std::string_view name) { return name == "bash"; };
    const auto found = luciole::resolveShell("bash", "/bin/zsh", available);
    TEST_CHECK(found.command == "bash");
    TEST_CHECK(!found.explicitChoiceMissing);
    const auto missing = luciole::resolveShell("fish", "/bin/zsh", available);
    TEST_CHECK(missing.command == "/bin/zsh");
    TEST_CHECK(missing.explicitChoiceMissing);
    const auto automatic = luciole::resolveShell("auto", "/bin/zsh", available);
    TEST_CHECK(automatic.command == "/bin/zsh");
    TEST_CHECK(!automatic.explicitChoiceMissing);
    const auto fallback = luciole::resolveShell("auto", "", available);
    TEST_CHECK(fallback.command == "/bin/sh");
  }
} // namespace

int main() {
  testPrintable();
  testCtrl();
  testAlt();
  testSpecialKeys();
  testFunctionKeys();
  testModifiedSpecialKeys();
  testModifiedTabAndBackspace();
  testIgnored();
  testModifiedEnter();
  testMayLeavePartialLine();
  testShellResolution();
  return 0;
}
