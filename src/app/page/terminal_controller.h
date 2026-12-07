#pragma once

#include "core/poll_source.h"
#include "core/timer_manager.h"
#include "platform/terminal_pty.h"
#include "platform/terminal_start.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class Box;
class Button;
class Flex;
class InputArea;
class PageContext;
class Renderer;
class TerminalView;
struct KeyboardEvent;

namespace luciole {
  class Location;
  class ViewPreferenceWriter;
  struct BrowserSettings;
} // namespace luciole

// Polls every open terminal master fd on the main loop.
class TerminalPollRegistry final : public PollSource {
public:
  static TerminalPollRegistry& instance();

  void attach(PollSource& source);
  void detach(PollSource& source);

  void dispatch(const std::vector<pollfd>& fds, std::size_t startIdx) override;

protected:
  void doAddPollFds(std::vector<pollfd>& fds) override;

private:
  std::vector<PollSource*> m_sources;
  std::vector<std::size_t> m_starts;
};

class TerminalController {
public:
  static constexpr float kHandleHeight = 6.0F;
  static constexpr int kMinimumHeight = 120;
  static constexpr int kMaximumHeight = 1200;

  TerminalController(PageContext& page, luciole::ViewPreferenceWriter& preferences);
  ~TerminalController();
  TerminalController(const TerminalController&) = delete;
  TerminalController& operator=(const TerminalController&) = delete;

  std::unique_ptr<Flex> build();
  void applySettings(const luciole::BrowserSettings& before, const luciole::BrowserSettings& after);

  bool isOpen() const noexcept { return m_open; }
  // Height the open panel takes from the bottom of the page body.
  int occupiedHeight() const noexcept { return m_open ? m_panelHeight : 0; }
  bool focused() const;
  // Routes a key straight to the view, bypassing the dispatcher's Tab traversal.
  void key(const KeyboardEvent& event);
  void toggle();
  void open(bool focus);
  void close();
  // Keeps the header label on the page's current folder.
  void syncLocation(const luciole::Location& location);
  // Layout hooks: re-clamp to the current page height and place the resize rule.
  void layoutFrame();
  void layoutResizeLine(Renderer& renderer);
  void onFrame();

private:
  class MasterPollSource final : public PollSource {
  public:
    void watch(int fd, std::function<void()> callback, std::function<bool()> wantsWrite);
    void clear();
    int fd() const noexcept { return m_fd; }
    void dispatch(const std::vector<pollfd>& fds, std::size_t startIdx) override;

  protected:
    void doAddPollFds(std::vector<pollfd>& fds) override;

  private:
    int m_fd = -1;
    std::function<void()> m_callback;
    std::function<bool()> m_wantsWrite;
  };

  int maximumHeight() const;
  int clampHeight(int height) const;
  void resize(int height, bool persist);
  void pushPtySize(int columns, int rows);
  void writeKeyInput(std::string_view bytes);
  void writeTerminalOutput(std::string_view bytes);
  void writePaste(std::string_view bytes);
  void restoreFocus();
  void confirmPaste(std::string bytes);
  void pasteFromClipboard();
  void copySelection();
  void openTerminalMenu(float x, float y);
  void pump();
  void restartSession(std::optional<std::string> cwd, bool showStarting = false);
  void scheduleStart(std::optional<std::string> cwd);
  void cancelPendingStart();
  void startPendingSession();
  void flushEarlyInput();
  void stopSession();
  bool followDirectoryEnabled() const;
  void startDirectoryPoll();
  void stopDirectoryPoll();
  void pollDirectory();

  PageContext& m_page;
  luciole::ViewPreferenceWriter& m_preferences;
  Flex* m_panel = nullptr;
  Flex* m_header = nullptr;
  Button* m_closeButton = nullptr;
  InputArea* m_resizeHandle = nullptr;
  Box* m_resizeLine = nullptr;
  TerminalView* m_view = nullptr;
  MasterPollSource m_poll;
  luciole::TerminalPty m_pty;
  bool m_open = false;
  bool m_pollAttached = false;
  bool m_resizingPanel = false;
  float m_panelPressY = 0;
  int m_panelStartHeight = 240;
  float m_fontSize = 12.0F;
  int m_panelHeight = 240;
  int m_ptyColumns = 80;
  int m_ptyRows = 24;
  std::string m_lastSyncedPath;  std::string m_sentPath;
  std::string m_shellPath;
  bool m_inputPending = false;
  bool m_keyMayLeavePartialLine = false;
  luciole::TerminalStartGate m_startGate;
  luciole::TerminalEarlyInput m_earlyInput;
  TimerManager::TimerId m_startTimer = 0;
  std::string m_startCwd;
  bool m_startCwdSet = false;
  bool m_startingLine = false;
  bool m_terminalMenuOpen = false;
  TimerManager::TimerId m_directoryTimer = 0;
  bool m_syncingFromTerminal = false;
};
