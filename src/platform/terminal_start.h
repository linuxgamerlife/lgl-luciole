#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace luciole {
  // One-shot gate for a shell start deferred past the first frame.
  class TerminalStartGate {
  public:
    void request() noexcept { m_pending = true; }
    void cancel() noexcept { m_pending = false; }
    bool pending() const noexcept { return m_pending; }
    // True once for a pending request; repeated calls do nothing.
    bool take() noexcept {
      if (!m_pending) {
        return false;
      }
      m_pending = false;
      ++m_starts;
      return true;
    }
    int starts() const noexcept { return m_starts; }

  private:
    bool m_pending = false;
    int m_starts = 0;
  };

  // Input typed before the deferred shell exists, flushed once it starts.
  class TerminalEarlyInput {
  public:
    // Records `bytes` up to `limit`. Returns false when the cap dropped part of them.
    bool append(std::string_view bytes, bool mayLeavePartialLine, std::size_t limit) {
      if (bytes.find('\x03') != std::string_view::npos) {
        m_pending = false;
      } else if (bytes.find_first_of("\r\n") != std::string_view::npos) {
        m_pending = bytes.find_last_of("\r\n") + 1 < bytes.size();
      } else if (mayLeavePartialLine) {
        m_pending = true;
      }
      const std::size_t room = limit > m_bytes.size() ? limit - m_bytes.size() : 0;
      const std::size_t take = std::min(room, bytes.size());
      m_bytes.append(bytes.substr(0, take));
      if (take < bytes.size()) {
        m_pending = true;
        return false;
      }
      return true;
    }
    std::string take() { return std::exchange(m_bytes, {}); }
    void clear() {
      m_bytes.clear();
      m_pending = false;
    }
    bool pending() const noexcept { return m_pending; }
    bool empty() const noexcept { return m_bytes.empty(); }

  private:
    std::string m_bytes;
    bool m_pending = false;
  };
} // namespace luciole
