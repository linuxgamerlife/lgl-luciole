#include "render/scene/input_dispatcher.h"
#include "render/scene/node.h"
#include "test_check.h"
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
} // namespace

int main() {
  scrollAndKey();
  axisFocusesView();
  return 0;
}
