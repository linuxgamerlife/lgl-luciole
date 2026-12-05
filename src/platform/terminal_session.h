#pragma once

#include "render/core/color.h"

#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

#include <vterm.h>

namespace luciole {
  // Wraps libvterm's parser and screen so the view only reads rendered cells.
  class TerminalSession {
  public:
    struct Cell {
      std::string text;
      Color foreground;
      Color background;
      bool drawBackground = false;
      bool bold = false;
      int width = 1;
    };

    // A maximal run of cells on one row with the same colors and weight.
    struct Run {
      int column = 0;
      int columns = 0;
      std::string text;
      Color foreground;
      Color background;
      bool drawBackground = false;
      bool bold = false;
    };

    explicit TerminalSession(int columns = 80, int rows = 24);
    ~TerminalSession();
    TerminalSession(const TerminalSession&) = delete;
    TerminalSession& operator=(const TerminalSession&) = delete;

    void feed(std::string_view bytes);
    void resize(int columns, int rows);
    void reset();

    int columns() const noexcept { return m_columns; }
    int rows() const noexcept { return m_rows; }
    int cursorColumn() const noexcept { return m_cursorColumn; }
    int cursorRow() const noexcept { return m_cursorRow; }
    bool cursorVisible() const noexcept { return m_cursorVisible; }

    Cell cellAt(int row, int column) const;
    std::vector<Run> runs(int row) const;

    // Lines scrolled off the top, oldest first.
    int scrollbackCount() const noexcept { return static_cast<int>(m_scrollback.size()); }
    // Increments when the oldest scrollback line is evicted at the cap.
    std::uint64_t scrollbackGeneration() const noexcept { return m_scrollbackGeneration; }
    Cell scrollbackCellAt(int line, int column) const;
    std::vector<Run> scrollbackRuns(int line) const;

    // Re-derives the ANSI table from the current palette.
    void refreshColors();

    // True once per changed row until the view consumes it.
    bool takeDirty(int row);
    void markAllDirty();
    void markRowDirty(int row);

    Color defaultForeground() const;
    Color defaultBackground() const;

  private:
    static const VTermScreenCallbacks kCallbacks;
    static int onDamage(VTermRect rect, void* user);
    static int onMoveCursor(VTermPos pos, VTermPos oldPos, int visible, void* user);
    static int onSetTermProp(VTermProp prop, VTermValue* value, void* user);
    static int onResize(int rows, int columns, void* user);
    static int onPushLine(int columns, const VTermScreenCell* cells, void* user);

    Color toColor(const VTermColor& color, bool foreground) const;
    Cell decodeCell(const VTermScreenCell& cell) const;
    std::vector<Run> buildRuns(int columns, const std::vector<Cell>& cells) const;
    void rebuildColors();
    static void appendUtf8(std::string& out, std::uint32_t codepoint);

    VTerm* m_vterm = nullptr;
    VTermScreen* m_screen = nullptr;
    int m_columns = 80;
    int m_rows = 24;
    int m_cursorColumn = 0;
    int m_cursorRow = 0;
    bool m_cursorVisible = true;
    std::array<Color, 16> m_ansiColors{};
    std::vector<bool> m_dirty;
    std::deque<std::vector<VTermScreenCell>> m_scrollback;
    std::uint64_t m_scrollbackGeneration = 0;
  };
} // namespace luciole
