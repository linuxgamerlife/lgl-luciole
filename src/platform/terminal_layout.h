#pragma once

#include <algorithm>
#include <cmath>

namespace luciole {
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
