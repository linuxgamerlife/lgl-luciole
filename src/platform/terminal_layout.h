#pragma once

#include <algorithm>
#include <cmath>

namespace luciole {
  struct TerminalCellPosition {
    int line = 0;
    int column = 0;
  };

  // Maps a view-local pointer position to a virtual line (scrollback + live screen) and column.
  constexpr TerminalCellPosition terminalCellAtPoint(
      float x, float y, float padding, float cellWidth, float lineHeight, int columns, int rows, int scrollOffset,
      int scrollbackCount
  ) {
    if (cellWidth <= 0.0F || lineHeight <= 0.0F) {
      return {};
    }
    columns = std::max(1, columns);
    rows = std::max(1, rows);
    const int row = std::clamp(static_cast<int>(std::floor((y - padding) / lineHeight)), 0, rows - 1);
    const int column = std::clamp(static_cast<int>(std::floor((x - padding) / cellWidth)), 0, columns - 1);
    const int line = scrollbackCount + row - scrollOffset;
    return {.line = std::clamp(line, 0, scrollbackCount + rows - 1), .column = column};
  }

  // Height the sidebar, preview divider and preview pane get after a single pane's terminal panel takes its share.
  // A split view has no terminal panel, so it keeps the full body height.
  constexpr float terminalContentHeight(float bodyHeight, float panelHeight, bool split) {
    return std::max(1.0F, split ? bodyHeight : bodyHeight - panelHeight);
  }

  // Whole rows that fit when the first baseline is `baseline` below the top and the
  // last row's descent must stay inside `height`.
  constexpr int terminalRowsForHeight(
      float height, float baseline, float descent, float lineHeight, int minimumRows = 5
  ) {
    if (lineHeight <= 0.0F) {
      return minimumRows;
    }
    const int fit = static_cast<int>(std::floor((height - baseline - descent) / lineHeight)) + 1;
    return std::max(minimumRows, fit);
  }
} // namespace luciole
