#include "app/page/terminal_controller.h"

#include "app/page/active_popup.h"
#include "app/page/page_context.h"
#include "browser/browser_controller.h"
#include "browser/directory_model.h"
#include "clipboard/text_clipboard.h"
#include "config/settings.h"
#include "config/view_preference_writer.h"
#include "core/input/key_modifiers.h"
#include "core/input/key_symbols.h"
#include "cursor-shape-v1-client-protocol.h"
#include "fs/file_error.h"
#include "fs/location.h"
#include "i18n/i18n.h"
#include "platform/desktop_integration.h"
#include "platform/terminal_keys.h"
#include "render/scene/input_dispatcher.h"
#include "ui/browser/action_shortcuts.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/label.h"
#include "ui/dialogs/dialog_chrome.h"
#include "ui/palette.h"
#include "ui/terminal_menu.h"
#include "ui/terminal_view.h"
#include "wayland/wayland_seat.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <optional>
#include <string_view>
#include <unistd.h>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace {
  // Matches the text clipboard limit.
  constexpr std::size_t kTerminalPasteLimit = 1024 * 1024;

  std::string_view shellChoice(luciole::TerminalShell shell) {
    switch (shell) {
    case luciole::TerminalShell::Bash:
      return "bash";
    case luciole::TerminalShell::Zsh:
      return "zsh";
    case luciole::TerminalShell::Fish:
      return "fish";
    case luciole::TerminalShell::Auto:
      break;
    }
    return "auto";
  }
} // namespace

TerminalPollRegistry& TerminalPollRegistry::instance() {
  static TerminalPollRegistry registry;
  return registry;
}

void TerminalPollRegistry::attach(PollSource& source) {
  if (std::ranges::find(m_sources, &source) == m_sources.end()) {
    m_sources.push_back(&source);
  }
}

void TerminalPollRegistry::detach(PollSource& source) {
  std::erase(m_sources, &source);
}

void TerminalPollRegistry::doAddPollFds(std::vector<pollfd>& fds) {
  m_starts.clear();
  for (PollSource* source : m_sources) {
    m_starts.push_back(source->addPollFds(fds));
  }
}

void TerminalPollRegistry::dispatch(const std::vector<pollfd>& fds, std::size_t /*startIdx*/) {
  const std::vector<PollSource*> sources = m_sources;
  for (std::size_t index = 0; index < sources.size() && index < m_starts.size(); ++index) {
    sources[index]->dispatch(fds, m_starts[index]);
  }
}

void TerminalController::MasterPollSource::watch(
    int fd, std::function<void()> callback, std::function<bool()> wantsWrite
) {
  m_fd = fd;
  m_callback = std::move(callback);
  m_wantsWrite = std::move(wantsWrite);
}

void TerminalController::MasterPollSource::clear() {
  m_fd = -1;
  m_callback = {};
  m_wantsWrite = {};
}

void TerminalController::MasterPollSource::doAddPollFds(std::vector<pollfd>& fds) {
  if (m_fd >= 0) {
    short events = POLLIN;
    if (m_wantsWrite && m_wantsWrite()) {
      events |= POLLOUT;
    }
    fds.push_back({.fd = m_fd, .events = events, .revents = 0});
  }
}

void TerminalController::MasterPollSource::dispatch(const std::vector<pollfd>& fds, std::size_t startIdx) {
  if (m_fd < 0 || m_callback == nullptr || startIdx >= fds.size()) {
    return;
  }
  if ((fds[startIdx].revents & (POLLIN | POLLOUT | POLLHUP | POLLERR)) != 0) {
    const std::function<void()> callback = m_callback;
    if (callback) {
      callback();
    }
  }
}

TerminalController::TerminalController(PageContext& page, luciole::ViewPreferenceWriter& preferences)
    : m_page(page), m_preferences(preferences) {}

TerminalController::~TerminalController() {
  cancelPendingStart();
  stopSession();
}

int TerminalController::maximumHeight() const {
  const int pageHeight = static_cast<int>(m_page.surface().height());
  return std::max(kMinimumHeight, std::min(kMaximumHeight, pageHeight - 200));
}

int TerminalController::clampHeight(int height) const { return std::clamp(height, kMinimumHeight, maximumHeight()); }

void TerminalController::layoutFrame() {
  if (!m_open || m_panel == nullptr) {
    return;
  }
  // A shrunk window lowers the visible height only; the saved preference is written on an actual resize.
  const int maximum = maximumHeight();
  if (m_panelHeight > maximum) {
    m_panelHeight = maximum;
    m_panel->setSize(0.0F, static_cast<float>(m_panelHeight));
  }
}

void TerminalController::layoutResizeLine(Renderer& renderer) {
  if (m_resizeHandle == nullptr || m_resizeLine == nullptr) {
    return;
  }
  const float inset = Style::spaceSm;
  m_resizeLine->arrange(
      renderer,
      {inset, kHandleHeight - 1.0F, std::max(0.0F, m_resizeHandle->width() - 2.0F * inset), 1.0F}
  );
}

void TerminalController::onFrame() {
  if (m_resizeHandle == nullptr || m_resizeLine == nullptr) {
    return;
  }
  m_resizeLine->setFill(colorSpecFromRole(
      m_resizingPanel || m_resizeHandle->focused() ? ColorRole::Primary
          : m_resizeHandle->hovered()                ? ColorRole::OnSurfaceVariant
                                                     : ColorRole::OutlineVariant
  ));
}

std::unique_ptr<Flex> TerminalController::build() {
  const auto& settings = m_page.settings();
  m_fontSize = static_cast<float>(std::clamp(settings.terminalFontSize, 8, 32));
  m_panelHeight = clampHeight(settings.terminalPanelHeight);

  auto view = std::make_unique<TerminalView>(m_fontSize);
  m_view = view.get();
  m_view->setFlexGrow(1.0F);
  m_view->setOutputCallback([this](std::string_view bytes) { writeKeyInput(bytes); });
  m_view->setTerminalOutputCallback([this](std::string_view bytes) { writeTerminalOutput(bytes); });
  m_view->setModifiersCallback([this] { return m_page.keyboardModifiers(); });
  m_view->setSizeCallback([this](int columns, int rows) { pushPtySize(columns, rows); });
  m_view->setFocusRequestCallback([this] {
    if (m_view != nullptr) {
      m_page.dispatcher().setFocus(m_view);
    }
  });
  m_view->setContextMenuCallback([this](float x, float y) { openTerminalMenu(x, y); });

  auto panel = ui::column(
      {.out = &m_panel,
       .align = FlexAlign::Stretch,
       .fill = colorSpecFromRole(ColorRole::SurfaceContainerLow),
       .clipChildren = true,
       .height = static_cast<float>(m_panelHeight),
       .visible = false,
       .participatesInLayout = false},
      ui::inputArea(
          {.out = &m_resizeHandle,
           .acceptedButtons = InputArea::buttonMask(BTN_LEFT),
           .cursorShape = WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ROW_RESIZE,
           .focusable = true,
           .tabStop = true,
           .tooltip = i18n::tr("terminal.panel.resize"),
           .height = kHandleHeight,
           .onEnter = [this](const auto&) { m_page.surface().requestUpdate(); },
           .onLeave = [this] { m_page.surface().requestUpdate(); },
           .onMotion =
               [this](const InputArea::PointerData& pointer) {
                 if (!m_resizingPanel) {
                   return;
                 }
                 float x = 0, y = 0;
                 Node::absolutePosition(m_resizeHandle, x, y);
                 const float delta = m_panelPressY - (y + pointer.localY);
                 resize(m_panelStartHeight + static_cast<int>(std::lround(delta)), false);
               },
           .onPress =
               [this](const InputArea::PointerData& pointer) {
                 if (pointer.pressed) {
                   m_panelStartHeight = m_panelHeight;
                   m_panelPressY = pointer.sceneY;
                   m_resizingPanel = true;
                 } else if (std::exchange(m_resizingPanel, false) && m_panelHeight != m_panelStartHeight) {
                   m_preferences.saveTerminalPanelHeight(m_panelHeight);
                 }
                 m_page.surface().requestUpdate();
               },
           .onKeyDown =
               [this](const InputArea::KeyData& key) {
                 if (!key.pressed || key.preedit || (key.modifiers != 0 && key.modifiers != KeyMod::Shift)) {
                   return;
                 }
                 const int step = key.modifiers == KeyMod::Shift ? 24 : 8;
                 if (KeySymbol::isUp(key.sym)) {
                   resize(m_panelHeight + step, true);
                 } else if (KeySymbol::isDown(key.sym)) {
                   resize(m_panelHeight - step, true);
                 } else if (KeySymbol::isHome(key.sym) && key.modifiers == 0) {
                   resize(240, true);
                 }
               },
           .onFocusGain = [this] { m_page.surface().requestUpdate(); },
           .onFocusLoss = [this] { m_page.surface().requestUpdate(); },
           .configure =
               [this](InputArea& handle) {
                 handle.setTabFocusKey("terminal-panel-height");
                 handle.setOnCancel([this] {
                   if (std::exchange(m_resizingPanel, false)) {
                     resize(m_panelStartHeight, false);
                   }
                 });
                 handle.addChild(ui::box({.out = &m_resizeLine}));
               }}
      ),
      ui::row(
          {.out = &m_header, .align = FlexAlign::Center, .justify = FlexJustify::End,
           .paddingH = Style::spaceSm, .height = 24.0F},
          ui::button(
              {.out = &m_closeButton,
               .glyph = "x",
               .glyphSize = Style::baseGlyphSize,
               .controlHeight = 24.0F,
               .variant = ButtonVariant::Ghost,
               .tooltip =
                   luciole::shortcutTooltip(i18n::tr("terminal.panel.close"), luciole::KeybindCommand::TerminalPanel),
               .followsCloseButtons = true,
               .padding = Style::spaceXs,
               .width = 24.0F,
               .onClick = [this] { close(); }}
          )
      ),
      std::move(view)
  );
  if (const auto& location = m_page.browser().model().snapshot().location; location) {
    syncLocation(*location);
  }
  if (settings.terminalPanel) {
    open(false);
  }
  return panel;
}

void TerminalController::applySettings(
    const luciole::BrowserSettings& before, const luciole::BrowserSettings& after
) {
  if (before.terminalFontSize != after.terminalFontSize) {
    m_fontSize = static_cast<float>(std::clamp(after.terminalFontSize, 8, 32));
    if (m_view != nullptr) {
      m_view->setFontSize(m_fontSize);
    }
  }
  if (before.terminalPanelHeight != after.terminalPanelHeight) {
    resize(after.terminalPanelHeight, false);
  }
  if (before.terminalFollowDirectory != after.terminalFollowDirectory) {
    if (after.terminalFollowDirectory) {
      startDirectoryPoll();
    }
  }
  if (before.terminalShell != after.terminalShell && m_open) {
    const bool wasFocused = focused();
    std::optional<std::string> cwd;
    if (const auto& location = m_page.browser().model().snapshot().location; location) {
      cwd = location->nativePath();
    }
    if (!cwd && !m_shellPath.empty()) {
      cwd = m_shellPath;
    }
    restartSession(cwd);
    if (wasFocused && m_view != nullptr) {
      m_page.dispatcher().setFocus(m_view);
    }
    m_page.surface().requestLayout();
  }
  if (!before.terminalPanel && after.terminalPanel && !m_open) {
    open(false);
  } else if (before.terminalPanel && !after.terminalPanel && m_open) {
    close();
  }
}

void TerminalController::syncLocation(const luciole::Location& location) {
  const std::optional<std::string> native = location.nativePath();
  if (!native || *native == m_lastSyncedPath) {
    return;
  }
  if (m_syncingFromTerminal || !m_open || m_inputPending || !followDirectoryEnabled() || !m_pty.running()
      || m_pty.hasPendingWrites() || !m_pty.foregroundIsShell() || *native == m_sentPath) {
    return;
  }
  const std::string command = luciole::cdCommand(*native);
  if (m_pty.write(command) == command.size()) {
    m_sentPath = *native;
    m_lastSyncedPath = *native;
  }
}

void TerminalController::pushPtySize(int columns, int rows) {
  columns = std::max(columns, TerminalView::kMinimumColumns);
  rows = std::max(rows, TerminalView::kMinimumRows);
  if (columns == m_ptyColumns && rows == m_ptyRows) {
    return;
  }
  if (m_pty.fd() < 0) {
    return;
  }
  m_pty.resize(static_cast<unsigned short>(columns), static_cast<unsigned short>(rows));
  m_ptyColumns = columns;
  m_ptyRows = rows;
}

void TerminalController::resize(int height, bool persist) {
  const int bounded = clampHeight(height);
  if (bounded == m_panelHeight) {
    return;
  }
  m_panelHeight = bounded;
  if (m_panel != nullptr) {
    m_panel->setSize(0.0F, static_cast<float>(m_panelHeight));
  }
  if (persist) {
    m_preferences.saveTerminalPanelHeight(m_panelHeight);
  }
  m_page.surface().requestLayout();
}

bool TerminalController::focused() const {
  return m_open && m_view != nullptr && m_page.dispatcher().focusedArea() == m_view;
}

void TerminalController::key(const KeyboardEvent& event) {
  const bool copyChord = event.pressed && !event.preedit
      && (event.modifiers & (KeyMod::Ctrl | KeyMod::Shift)) == (KeyMod::Ctrl | KeyMod::Shift)
      && (event.sym == XKB_KEY_c || event.sym == XKB_KEY_C);
  if (copyChord) {
    copySelection();
    return;
  }
  const bool pasteChord = event.pressed && !event.preedit
      && (event.modifiers & (KeyMod::Ctrl | KeyMod::Shift)) == (KeyMod::Ctrl | KeyMod::Shift)
      && (event.sym == XKB_KEY_v || event.sym == XKB_KEY_V);
  if (pasteChord) {
    pasteFromClipboard();
    return;
  }
  if (m_view != nullptr) {
    m_keyMayLeavePartialLine =
        luciole::terminal_keys::mayLeavePartialLine(event.sym, event.utf32, event.modifiers);
    m_view->dispatchKey(event.sym, event.utf32, event.modifiers, event.pressed, event.preedit);
    m_keyMayLeavePartialLine = false;
  }
}

void TerminalController::pasteFromClipboard() {
  if (!m_open) {
    return;
  }
  if (const auto text = m_page.clipboard().clipboardText(); text.has_value() && !text->empty()) {
    if (text->size() > kTerminalPasteLimit) {
      m_page.actionError(i18n::tr("terminal.panel.paste.too-large"));
      return;
    }
    std::string bytes = luciole::pasteBytes(*text);
    if (luciole::pasteNeedsConfirmation(*text)) {
      confirmPaste(std::move(bytes));
    } else {
      writePaste(bytes);
    }
  }
}

void TerminalController::copySelection() {
  if (m_view == nullptr) {
    return;
  }
  const std::string text = m_view->selectionText();
  if (!text.empty()) {
    m_page.clipboard().setClipboardText(text);
  }
}

void TerminalController::openTerminalMenu(float x, float y) {
  if (m_view == nullptr) {
    return;
  }
  const bool hasSelection = !m_view->selectionText().empty();
  m_page.showContextMenu(
      luciole::terminalMenuEntries(hasSelection),
      [this](int action) {
        if (action == static_cast<int>(luciole::TerminalMenuAction::Copy)) {
          copySelection();
        } else if (action == static_cast<int>(luciole::TerminalMenuAction::Paste)) {
          pasteFromClipboard();
        } else if (action == static_cast<int>(luciole::TerminalMenuAction::SelectAll)) {
          if (m_open && m_view != nullptr) {
            m_view->selectAllVisible();
          }
        }
      },
      {x, y, 1, 1}
  );
  if (m_page.popupSurface() != nullptr) {
    m_terminalMenuOpen = true;
    m_page.activePopup().bind(ActivePopup::Kind::Menu, [this] {
      m_terminalMenuOpen = false;
      restoreFocus();
    });
  }
}

void TerminalController::writeKeyInput(std::string_view bytes) {
  if (bytes.empty()) {
    return;
  }
  if (m_startGate.pending()) {
    if (!m_earlyInput.append(bytes, m_keyMayLeavePartialLine, luciole::TerminalPty::kMaximumPendingBytes)) {
      m_page.actionError(i18n::tr("terminal.panel.write-dropped"));
    }
    return;
  }
  const std::size_t accepted = m_pty.write(bytes);
  if (accepted < bytes.size()) {
    m_inputPending = true;
    if (m_pty.fd() >= 0) {
      m_page.actionError(i18n::tr("terminal.panel.write-dropped"));
    }
    return;
  }
  if (bytes.find('\x03') != std::string_view::npos || bytes.find_first_of("\r\n") != std::string_view::npos) {
    m_inputPending = false;
  } else if (m_keyMayLeavePartialLine) {
    m_inputPending = true;
  }
}

void TerminalController::writeTerminalOutput(std::string_view bytes) {
  if (bytes.empty() || m_view == nullptr) {
    return;
  }
  const std::size_t accepted = m_pty.write(bytes);
  if (accepted < bytes.size() && m_pty.fd() >= 0) {
    m_page.actionError(i18n::tr("terminal.panel.write-dropped"));
  }
}

void TerminalController::writePaste(std::string_view bytes) {
  if (bytes.empty()) {
    return;
  }
  if (m_view != nullptr) {
    m_view->startPaste();
  }
  if (m_startGate.pending()) {
    if (!m_earlyInput.append(bytes, true, luciole::TerminalPty::kMaximumPendingBytes)) {
      m_page.actionError(i18n::tr("terminal.panel.write-dropped"));
    }
  } else {
    const std::size_t accepted = m_pty.write(bytes);
    if (accepted < bytes.size()) {
      m_inputPending = true;
      if (m_pty.fd() >= 0) {
        m_page.actionError(i18n::tr("terminal.panel.write-dropped"));
      }
    } else {
      const auto lastBreak = bytes.find_last_of("\r\n");
      m_inputPending = lastBreak == std::string_view::npos || lastBreak + 1 < bytes.size();
    }
  }
  if (m_view != nullptr) {
    m_view->endPaste();
  }
}

void TerminalController::restoreFocus() {
  if (!m_page.active()) {
    return;
  }
  if (m_open && m_view != nullptr) {
    m_page.dispatcher().setFocus(m_view);
  } else {
    m_page.focusFileList();
  }
}

void TerminalController::confirmPaste(std::string bytes) {
  auto root = ui::column({.align = FlexAlign::Stretch});
  luciole::applyDialogStyle(*root);
  root->addChild(luciole::dialogHeader(
      i18n::tr("terminal.panel.paste.title"), "clipboard", [this] { m_page.dismissPopup(); }
  ));
  root->addChild(ui::label(
      {.text = i18n::tr("terminal.panel.paste.message"),
       .maxLines = 4,
       .configure = [](Label& label) { label.setUseMarkup(false); }}
  ));
  auto buttons = ui::row({.justify = FlexJustify::End, .gap = Style::spaceSm});
  auto cancel = ui::button(
      {.text = i18n::tr("common.cancel"), .variant = ButtonVariant::Default, .onClick = [this] { m_page.dismissPopup(); }}
  );
  auto* focus = cancel.get();
  buttons->addChild(std::move(cancel));
  buttons->addChild(ui::button(
      {.text = i18n::tr("terminal.panel.paste.confirm"),
       .variant = ButtonVariant::Primary,
       .onClick = [this, bytes = std::move(bytes)]() mutable {
         m_page.dismissPopup();
         if (m_open) {
           writePaste(bytes);
         }
       }}
  ));
  root->addChild(std::move(buttons));
  m_page.showDialog(std::move(root), DialogWidth::Small);
  if (m_page.popupSurface()) {
    m_page.activePopup().bind(ActivePopup::Kind::TerminalPaste, [this] { restoreFocus(); });
    m_page.popupDispatcher().setFocus(focus->inputArea());
  }
}

void TerminalController::toggle() {
  if (!m_open) {
    open(true);
    return;
  }
  if (!focused()) {
    if (m_view != nullptr) {
      m_page.dispatcher().setFocus(m_view);
    }
    return;
  }
  close();
}

void TerminalController::open(bool focus) {
  if (m_panel == nullptr || m_open) {
    if (focus && m_view != nullptr) {
      m_page.dispatcher().setFocus(m_view);
    }
    return;
  }
  m_open = true;
  m_panel->setVisible(true);
  m_panel->setParticipatesInLayout(true);
  m_shellPath.clear();
  m_sentPath.clear();
  m_lastSyncedPath.clear();
  m_inputPending = false;
  m_startingLine = true;
  m_earlyInput.clear();
  if (m_view != nullptr) {
    m_view->clear();
    m_view->feed(i18n::tr("terminal.panel.starting") + "\n");
  }
  std::optional<std::string> cwd;
  if (const auto& location = m_page.browser().model().snapshot().location; location) {
    cwd = location->nativePath();
    m_lastSyncedPath = cwd.value_or(std::string{});
    m_sentPath = m_lastSyncedPath;
    syncLocation(*location);
  }
  m_preferences.saveTerminalPanel(true);
  if (focus && m_view != nullptr) {
    m_page.dispatcher().setFocus(m_view);
  }
  m_page.surface().requestLayout();
  scheduleStart(std::move(cwd));
}

void TerminalController::scheduleStart(std::optional<std::string> cwd) {
  cancelPendingStart();
  m_startCwd.clear();
  m_startCwdSet = false;
  if (cwd) {
    m_startCwd = *cwd;
    m_startCwdSet = true;
  }
  m_startGate.request();
  m_startTimer = TimerManager::instance().start(
      0, std::chrono::milliseconds(0), [this] { startPendingSession(); }, false
  );
}

void TerminalController::cancelPendingStart() {
  if (m_startTimer != 0) {
    TimerManager::instance().cancel(m_startTimer);
    m_startTimer = 0;
  }
  m_startGate.cancel();
  m_startCwd.clear();
  m_startCwdSet = false;
}

void TerminalController::startPendingSession() {
  m_startTimer = 0;
  if (!m_open || !m_startGate.take()) {
    return;
  }
  const std::optional<std::string> cwd =
      m_startCwdSet ? std::optional<std::string>(m_startCwd) : std::nullopt;
  m_startCwd.clear();
  m_startCwdSet = false;
  restartSession(cwd, true);
}

void TerminalController::restartSession(std::optional<std::string> cwd, bool showStarting) {
  cancelPendingStart();
  stopSession();
  m_inputPending = false;
  m_startingLine = showStarting;
  if (m_view != nullptr) {
    m_view->clear();
    if (showStarting) {
      m_view->feed(i18n::tr("terminal.panel.starting") + "\n");
    }
  }
  try {
    m_pty.start(cwd, shellChoice(m_page.settings().terminalShell));
    m_ptyColumns = 80;
    m_ptyRows = 24;
    pushPtySize(m_view != nullptr ? m_view->columns() : 80, m_view != nullptr ? m_view->rows() : 24);
  } catch (const luciole::FileErrorException& failure) {
    m_startingLine = false;
    if (m_view != nullptr) {
      m_view->feed(i18n::tr("terminal.panel.failed", "message", failure.error().message) + "\n");
    }
  }
  if (m_pty.fd() >= 0) {
    m_poll.watch(
        m_pty.fd(), [this] { pump(); }, [this] { return m_pty.hasPendingWrites(); }
    );
    TerminalPollRegistry::instance().attach(m_poll);
    m_pollAttached = true;
    flushEarlyInput();
  }
  startDirectoryPoll();
}

void TerminalController::flushEarlyInput() {
  const bool pending = m_earlyInput.pending();
  std::string bytes = m_earlyInput.take();
  m_earlyInput.clear();
  m_inputPending = pending;
  if (bytes.empty()) {
    return;
  }
  const std::size_t accepted = m_pty.write(bytes);
  if (accepted < bytes.size()) {
    m_inputPending = true;
    if (m_pty.fd() >= 0) {
      m_page.actionError(i18n::tr("terminal.panel.write-dropped"));
    }
  }
}

void TerminalController::close() {
  if (!m_open) {
    return;
  }
  cancelPendingStart();
  m_earlyInput.clear();
  m_startingLine = false;
  if (m_terminalMenuOpen) {
    m_terminalMenuOpen = false;
    m_page.closePopup();
  }
  if (m_page.activePopup().kind() == ActivePopup::Kind::TerminalPaste) {
    m_page.closePopup();
  }
  stopSession();
  m_open = false;
  m_preferences.saveTerminalPanel(false);
  if (m_view != nullptr) {
    m_view->clear();
  }
  if (m_panel != nullptr) {
    m_panel->setVisible(false);
    m_panel->setParticipatesInLayout(false);
  }
  m_page.focusFileList();
  m_page.surface().requestLayout();
}

void TerminalController::pump() {
  const int fd = m_pty.fd();
  if (fd < 0 || m_view == nullptr) {
    return;
  }
  m_pty.flush();
  std::array<char, 4096> buffer{};
  bool exited = false;
  while (true) {
    const auto count = ::read(fd, buffer.data(), buffer.size());
    if (count > 0) {
      if (m_startingLine) {
        m_view->clear();
        m_startingLine = false;
      }
      m_view->feed(std::string_view(buffer.data(), static_cast<std::size_t>(count)));
      continue;
    }
    if (count == 0) {
      exited = true;
      break;
    }
    if (errno == EINTR) {
      continue;
    }
    if (errno != EAGAIN && errno != EWOULDBLOCK) {
      exited = true;
    }
    break;
  }
  if (exited || m_pty.reap()) {
    close();
    return;
  }
  m_page.surface().requestUpdate();
}

void TerminalController::stopSession() {
  stopDirectoryPoll();
  m_shellPath.clear();
  if (m_pollAttached) {
    TerminalPollRegistry::instance().detach(m_poll);
    m_pollAttached = false;
  }
  m_poll.clear();
  m_pty.kill();
}

bool TerminalController::followDirectoryEnabled() const { return m_page.settings().terminalFollowDirectory; }

void TerminalController::startDirectoryPoll() {
  if (m_directoryTimer != 0 || !m_open || !m_pty.running()) {
    return;
  }
  m_directoryTimer =
      TimerManager::instance().start(0, std::chrono::milliseconds(500), [this] { pollDirectory(); }, true);
}

void TerminalController::stopDirectoryPoll() {
  if (m_directoryTimer == 0) {
    return;
  }
  TimerManager::instance().cancel(m_directoryTimer);
  m_directoryTimer = 0;
}

void TerminalController::pollDirectory() {
  if (!m_open) {
    return;
  }
  if (m_pty.reap()) {
    close();
    return;
  }
  if (!followDirectoryEnabled() || !m_pty.running() || !m_pty.foregroundIsShell()) {
    return;
  }
  const pid_t pid = m_pty.pid();
  if (pid <= 0) {
    return;
  }
  const std::string link = "/proc/" + std::to_string(pid) + "/cwd";
  std::array<char, 4096> buffer{};
  const auto length = ::readlink(link.c_str(), buffer.data(), buffer.size() - 1);
  if (length <= 0) {
    return;
  }
  std::string path(buffer.data(), static_cast<std::size_t>(length));
  if (path.empty() || path.ends_with(" (deleted)")) {
    return;
  }
  if (path == m_shellPath) {
    return;
  }
  m_shellPath = path;
  if (path == m_sentPath) {
    return;
  }
  const auto& location = m_page.browser().model().snapshot().location;
  if (!location) {
    return;
  }
  const std::optional<std::string> current = location->nativePath();
  if (!current || path == *current) {
    return;
  }
  m_sentPath = path;
  m_lastSyncedPath = path;
  m_syncingFromTerminal = true;
  m_page.browser().open(luciole::Location::fromPath(path));
  m_syncingFromTerminal = false;
}
