#include "render/scene/input_dispatcher.h"
#include "render/scene/node.h"
#include "test_check.h"
#include "core/input/key_modifiers.h"
#include "ui/style.h"
#include "ui/terminal_menu.h"
#include "ui/terminal_view.h"

#include <linux/input-event-codes.h>
#include <memory>
#include <string>
#include <string_view>
#include <wayland-client-protocol.h>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace {
  void scrollAndKey() {
    TerminalView view;
    std::string output;
    view.setOutputCallback([&output](std::string_view bytes) { output.append(bytes); });
    for (int line = 0; line < 60; ++line) {
      view.feed("line\n");
    }
    view.scrollBy(10);
    TEST_CHECK(view.scrollOffset() == 10);
    view.dispatchKey(XKB_KEY_a, 'a', 0, true);
    TEST_CHECK(view.scrollOffset() == 0);
    TEST_CHECK(output == "a");
  }

  void axisFocusesView() {
    Node root;
    root.setSize(200, 200);
    auto node = std::make_unique<TerminalView>();
    auto* view = node.get();
    view->setSize(100, 100);
    root.addChild(std::move(node));
    InputDispatcher dispatcher;
    dispatcher.setSceneRoot(&root);
    view->setFocusRequestCallback([&dispatcher, view] { dispatcher.setFocus(view); });
    for (int line = 0; line < 60; ++line) {
      view->feed("line\n");
    }
    const bool consumed = dispatcher.pointerAxis(
        10, 10, WL_POINTER_AXIS_VERTICAL_SCROLL, WL_POINTER_AXIS_SOURCE_WHEEL, -1.0, -1, -120, -1.0F, 1
    );
    TEST_CHECK(consumed);
    TEST_CHECK(dispatcher.focusedArea() == view);
    TEST_CHECK(view->scrollOffset() > 0);
  }

  float cellX(const TerminalView& view, int column) {
    return Style::spaceSm + (static_cast<float>(column) + 0.5F) * view.cellWidth();
  }

  float cellY(const TerminalView& view, int row) {
    return Style::spaceSm + (static_cast<float>(row) + 0.5F) * view.lineHeight();
  }

  void selectionText() {
    TerminalView view;
    view.setSize(200, 200);
    view.feed("ab   \r\ncd   \r\n");
    view.dispatchPress(cellX(view, 0), cellY(view, 0), BTN_LEFT, true);
    view.dispatchMotion(cellX(view, 1), cellY(view, 1));
    view.dispatchPress(cellX(view, 1), cellY(view, 1), BTN_LEFT, false);
    TEST_CHECK(view.hasSelection());
    TEST_CHECK(view.selectionText() == "ab\ncd");
  }

  void wordAndLineSelection() {
    TerminalView view;
    view.setSize(200, 200);
    view.feed("hello world");
    const float x = cellX(view, 7);
    const float y = cellY(view, 0);
    view.dispatchPress(x, y, BTN_LEFT, true, 0, 0, 1, 1000);
    view.dispatchPress(x, y, BTN_LEFT, false, 0, 0, 1, 1000);
    view.dispatchPress(x, y, BTN_LEFT, true, 0, 0, 2, 1100);
    view.dispatchPress(x, y, BTN_LEFT, false, 0, 0, 2, 1100);
    TEST_CHECK(view.selectionText() == "world");
    view.dispatchPress(x, y, BTN_LEFT, true, 0, 0, 3, 1200);
    TEST_CHECK(view.selectionText() == "hello world");
    view.dispatchPress(x, y, BTN_LEFT, false, 0, 0, 3, 1200);
    view.feed("x");
    TEST_CHECK(!view.hasSelection());
  }

  void menuEntries() {
    const auto without = luciole::terminalMenuEntries(false);
    const auto with = luciole::terminalMenuEntries(true);
    TEST_CHECK(without.size() == 3);
    TEST_CHECK(!without[0].enabled);
    TEST_CHECK(with[0].enabled);
    TEST_CHECK(without[1].enabled);
    TEST_CHECK(without[2].enabled);
  }

  void scrollbackEvictionSelection() {
    TerminalView view;
    view.setSize(400, 400);
    for (int line = 0; line < 2100; ++line) {
      view.feed("line" + std::to_string(line) + "\r\n");
    }
    view.scrollBy(5000);
    const float left = cellX(view, 0);
    const float right = cellX(view, 5);
    const float row = cellY(view, 10);
    view.dispatchPress(left, row, BTN_LEFT, true);
    view.dispatchMotion(right, row);
    view.dispatchPress(right, row, BTN_LEFT, false);
    const std::string before = view.selectionText();
    TEST_CHECK(!before.empty());
    view.feed("new\r\n");
    TEST_CHECK(view.hasSelection());
    TEST_CHECK(view.selectionText() == before);

    view.scrollBy(5000);
    const float top = cellY(view, 0);
    view.dispatchPress(left, top, BTN_LEFT, true);
    view.dispatchMotion(right, top);
    view.dispatchPress(right, top, BTN_LEFT, false);
    TEST_CHECK(view.hasSelection());
    view.feed("another\r\n");
    TEST_CHECK(!view.hasSelection());
  }

  void cancelStopsDrag() {
    TerminalView view;
    view.setSize(200, 200);
    view.feed("abc\r\ndef\r\n");
    view.dispatchPress(cellX(view, 0), cellY(view, 0), BTN_LEFT, true);
    view.dispatchMotion(cellX(view, 1), cellY(view, 0));
    const std::string before = view.selectionText();
    view.dispatchCancel();
    view.dispatchMotion(cellX(view, 2), cellY(view, 1));
    TEST_CHECK(view.selectionText() == before);
  }

  void mouseModeForwardsButtons() {
    TerminalView view;
    view.setSize(400, 400);
    std::string generated;
    view.setTerminalOutputCallback([&generated](std::string_view bytes) { generated.append(bytes); });
    view.feed("\x1b[?1000h\x1b[?1006h");
    TEST_CHECK(view.mouseMode() != VTERM_PROP_MOUSE_NONE);
    const float x = cellX(view, 3);
    const float y = cellY(view, 2);
    view.dispatchPress(x, y, BTN_LEFT, true);
    view.dispatchPress(x, y, BTN_LEFT, false);
    view.dispatchPress(x, y, BTN_MIDDLE, true);
    view.dispatchPress(x, y, BTN_MIDDLE, false);
    TEST_CHECK(generated == "\x1b[<0;4;3M\x1b[<0;4;3m\x1b[<1;4;3M\x1b[<1;4;3m");
    TEST_CHECK(!view.hasSelection());
  }

  void shiftMouseModeSelectsLocally() {
    TerminalView view;
    view.setSize(400, 400);
    view.setModifiersCallback([] { return KeyMod::Shift; });
    std::string generated;
    view.setTerminalOutputCallback([&generated](std::string_view bytes) { generated.append(bytes); });
    view.feed("ab   \r\ncd   \r\n");
    view.feed("\x1b[?1000h\x1b[?1006h");
    view.dispatchPress(cellX(view, 0), cellY(view, 0), BTN_LEFT, true);
    view.dispatchMotion(cellX(view, 1), cellY(view, 1));
    view.dispatchPress(cellX(view, 1), cellY(view, 1), BTN_LEFT, false);
    TEST_CHECK(generated.empty());
    TEST_CHECK(view.hasSelection());
    TEST_CHECK(view.selectionText() == "ab\ncd");
  }

  void gestureFollowsItsOwnerAcrossModifierChange() {
    bool shift = true;
    TerminalView local;
    local.setSize(400, 400);
    local.setModifiersCallback([&shift] { return shift ? KeyMod::Shift : 0U; });
    std::string localGenerated;
    local.setTerminalOutputCallback([&localGenerated](std::string_view bytes) { localGenerated.append(bytes); });
    local.feed("ab   \r\ncd   \r\n");
    local.feed("\x1b[?1000h\x1b[?1006h");
    local.dispatchPress(cellX(local, 0), cellY(local, 0), BTN_LEFT, true);
    local.dispatchMotion(cellX(local, 1), cellY(local, 1));
    shift = false;
    local.dispatchPress(cellX(local, 1), cellY(local, 1), BTN_LEFT, false);
    TEST_CHECK(localGenerated.empty());
    TEST_CHECK(local.selectionText() == "ab\ncd");

    shift = false;
    TerminalView forwarded;
    forwarded.setSize(400, 400);
    forwarded.setModifiersCallback([&shift] { return shift ? KeyMod::Shift : 0U; });
    std::string forwardedGenerated;
    forwarded.setTerminalOutputCallback(
        [&forwardedGenerated](std::string_view bytes) { forwardedGenerated.append(bytes); }
    );
    forwarded.feed("\x1b[?1000h\x1b[?1006h");
    const float x = cellX(forwarded, 3);
    const float y = cellY(forwarded, 2);
    forwarded.dispatchPress(x, y, BTN_LEFT, true);
    shift = true;
    forwarded.dispatchPress(x, y, BTN_LEFT, false);
    TEST_CHECK(forwardedGenerated == "\x1b[<0;4;3M\x1b[<4;4;3m");
    TEST_CHECK(!forwarded.hasSelection());
  }

  void mouseModeMenuAndShiftRight() {
    TerminalView view;
    view.setSize(400, 400);
    int menus = 0;
    view.setContextMenuCallback([&menus](float, float) { ++menus; });
    std::string generated;
    view.setTerminalOutputCallback([&generated](std::string_view bytes) { generated.append(bytes); });
    view.feed("\x1b[?1000h\x1b[?1006h");
    const float x = cellX(view, 3);
    const float y = cellY(view, 2);
    view.dispatchPress(x, y, BTN_RIGHT, true);
    view.dispatchPress(x, y, BTN_RIGHT, false);
    TEST_CHECK(menus == 1);
    TEST_CHECK(generated.empty());
    view.setModifiersCallback([] { return KeyMod::Shift; });
    view.dispatchPress(x, y, BTN_RIGHT, true);
    view.dispatchPress(x, y, BTN_RIGHT, false);
    TEST_CHECK(menus == 1);
    TEST_CHECK(generated == "\x1b[<6;4;3M\x1b[<6;4;3m");
  }

  void wheelRouting() {
    TerminalView local;
    local.setSize(400, 400);
    std::string localGenerated;
    local.setTerminalOutputCallback([&localGenerated](std::string_view bytes) { localGenerated.append(bytes); });
    for (int line = 0; line < 60; ++line) {
      local.feed("line\n");
    }
    const bool localConsumed = local.dispatchAxis(
        cellX(local, 3), cellY(local, 2), WL_POINTER_AXIS_VERTICAL_SCROLL, WL_POINTER_AXIS_SOURCE_WHEEL, -1.0,
        -1, -120, -1.0F, 1
    );
    TEST_CHECK(localConsumed);
    TEST_CHECK(local.scrollOffset() == 3);
    TEST_CHECK(localGenerated.empty());

    TerminalView forwarded;
    forwarded.setSize(400, 400);
    std::string forwardedGenerated;
    forwarded.setTerminalOutputCallback(
        [&forwardedGenerated](std::string_view bytes) { forwardedGenerated.append(bytes); }
    );
    for (int line = 0; line < 60; ++line) {
      forwarded.feed("line\n");
    }
    forwarded.feed("\x1b[?1000h\x1b[?1006h");
    forwarded.scrollBy(10);
    TEST_CHECK(forwarded.scrollOffset() == 10);
    const bool forwardedConsumed = forwarded.dispatchAxis(
        cellX(forwarded, 3), cellY(forwarded, 2), WL_POINTER_AXIS_VERTICAL_SCROLL, WL_POINTER_AXIS_SOURCE_WHEEL,
        -1.0, -1, -120, -1.0F, 1
    );
    TEST_CHECK(forwardedConsumed);
    TEST_CHECK(forwarded.scrollOffset() == 0);
    TEST_CHECK(forwardedGenerated == "\x1b[<64;4;3M");
  }

  void forwardedPressResetsScrollback() {
    TerminalView view;
    view.setSize(400, 400);
    std::string generated;
    view.setTerminalOutputCallback([&generated](std::string_view bytes) { generated.append(bytes); });
    for (int line = 0; line < 60; ++line) {
      view.feed("line\n");
    }
    view.feed("\x1b[?1000h\x1b[?1006h");
    view.scrollBy(10);
    TEST_CHECK(view.scrollOffset() == 10);
    const float x = cellX(view, 3);
    const float y = cellY(view, 2);
    view.dispatchPress(x, y, BTN_LEFT, true);
    TEST_CHECK(view.scrollOffset() == 0);
    view.dispatchPress(x, y, BTN_LEFT, false);
    TEST_CHECK(generated == "\x1b[<0;4;3M\x1b[<0;4;3m");
  }

  void shiftWheelScrollsLocallyInMouseMode() {
    TerminalView view;
    view.setSize(400, 400);
    std::string generated;
    view.setTerminalOutputCallback([&generated](std::string_view bytes) { generated.append(bytes); });
    for (int line = 0; line < 60; ++line) {
      view.feed("line\n");
    }
    view.feed("\x1b[?1000h\x1b[?1006h");
    view.setModifiersCallback([] { return KeyMod::Shift; });
    const bool consumed = view.dispatchAxis(
        cellX(view, 3), cellY(view, 2), WL_POINTER_AXIS_VERTICAL_SCROLL, WL_POINTER_AXIS_SOURCE_WHEEL, -1.0,
        -1, -120, -1.0F, 1
    );
    TEST_CHECK(consumed);
    TEST_CHECK(view.scrollOffset() == 3);
    TEST_CHECK(generated.empty());
  }

  void focusReports() {
    TerminalView view;
    std::string generated;
    view.setTerminalOutputCallback([&generated](std::string_view bytes) { generated.append(bytes); });
    view.feed("\x1b[?1004h");
    view.dispatchFocusGain();
    TEST_CHECK(generated == "\x1b[I");
    view.dispatchFocusLoss();
    TEST_CHECK(generated == "\x1b[I\x1b[O");

    TerminalView plain;
    std::string plainGenerated;
    plain.setTerminalOutputCallback([&plainGenerated](std::string_view bytes) { plainGenerated.append(bytes); });
    plain.dispatchFocusGain();
    plain.dispatchFocusLoss();
    TEST_CHECK(plainGenerated.empty());
  }

  void altScreenResetsScroll() {
    TerminalView view;
    view.setSize(400, 400);
    for (int line = 0; line < 60; ++line) {
      view.feed("line\n");
    }
    view.scrollBy(10);
    TEST_CHECK(view.scrollOffset() == 10);
    view.feed("\x1b[?1049h");
    TEST_CHECK(view.altScreen());
    TEST_CHECK(view.scrollOffset() == 0);
    view.feed("\x1b[?1049l");
    TEST_CHECK(!view.altScreen());
  }

  void modifiedEnterFollowsKeyboardProtocol() {
    TerminalView view;
    std::string output;
    view.setOutputCallback([&output](std::string_view bytes) { output.append(bytes); });

    view.feed("\x1b[>5u");
    view.dispatchKey(XKB_KEY_Return, 0, KeyMod::Shift, true);
    TEST_CHECK(output == "\x1b[13;2u");
    output.clear();
    view.feed("\x1b[<u");

    view.feed("\x1b[>4;2m");
    view.dispatchKey(XKB_KEY_Return, 0, KeyMod::Shift, true);
    TEST_CHECK(output == "\x1b[27;2;13~");
  }

  void shiftHomeAndEndReachTerminal() {
    TerminalView view;
    view.setSize(400, 400);
    std::string output;
    view.setOutputCallback([&output](std::string_view bytes) { output.append(bytes); });
    for (int line = 0; line < 60; ++line) {
      view.feed("line\n");
    }

    view.scrollBy(10);
    view.dispatchKey(XKB_KEY_Home, 0, KeyMod::Shift, true);
    TEST_CHECK(output == "\x1B[1;2H");
    TEST_CHECK(view.scrollOffset() == 0);

    output.clear();
    view.scrollBy(10);
    view.dispatchKey(XKB_KEY_End, 0, KeyMod::Shift, true);
    TEST_CHECK(output == "\x1B[1;2F");
    TEST_CHECK(view.scrollOffset() == 0);

    output.clear();
    view.scrollBy(10);
    view.dispatchKey(XKB_KEY_Prior, 0, KeyMod::Shift, true);
    TEST_CHECK(output.empty());
    TEST_CHECK(view.scrollOffset() != 0);
  }

  void modeChangeDropsForwardedRelease() {
    TerminalView view;
    view.setSize(400, 400);
    std::string generated;
    view.setTerminalOutputCallback([&generated](std::string_view bytes) { generated.append(bytes); });
    view.feed("\x1b[?1000h\x1b[?1006h");
    const float x = cellX(view, 3);
    const float y = cellY(view, 2);
    view.dispatchPress(x, y, BTN_LEFT, true);
    generated.clear();
    view.feed("\x1b[?1000l");
    view.dispatchPress(x, y, BTN_LEFT, false);
    TEST_CHECK(generated.empty());
  }
} // namespace

int main() {
  scrollAndKey();
  axisFocusesView();
  selectionText();
  wordAndLineSelection();
  menuEntries();
  scrollbackEvictionSelection();
  cancelStopsDrag();
  mouseModeForwardsButtons();
  shiftMouseModeSelectsLocally();
  gestureFollowsItsOwnerAcrossModifierChange();
  mouseModeMenuAndShiftRight();
  wheelRouting();
  forwardedPressResetsScrollback();
  shiftWheelScrollsLocallyInMouseMode();
  focusReports();
  altScreenResetsScroll();
  modifiedEnterFollowsKeyboardProtocol();
  shiftHomeAndEndReachTerminal();
  modeChangeDropsForwardedRelease();
  return 0;
}
