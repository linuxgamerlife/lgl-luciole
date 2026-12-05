#include "render/scene/input_dispatcher.h"
#include "render/scene/node.h"
#include "test_check.h"
#include "ui/style.h"
#include "ui/terminal_menu.h"
#include "ui/terminal_view.h"

#include <linux/input-event-codes.h>
#include <memory>
#include <string>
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
} // namespace

int main() {
  scrollAndKey();
  axisFocusesView();
  selectionText();
  wordAndLineSelection();
  menuEntries();
  scrollbackEvictionSelection();
  cancelStopsDrag();
  return 0;
}
