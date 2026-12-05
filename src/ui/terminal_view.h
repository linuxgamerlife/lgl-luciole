#pragma once

#include "platform/terminal_session.h"
#include "render/scene/input_area.h"
#include "ui/signal.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

class RectNode;
class Renderer;
class TextNode;

// A focusable terminal grid backed by libvterm.
class TerminalView final : public InputArea {
public:
  static constexpr int kDefaultColumns = 80;
  static constexpr int kDefaultRows = 24;
  static constexpr int kMinimumColumns = 20;
  static constexpr int kMinimumRows = 5;

  using OutputCallback = std::function<void(std::string_view)>;
  using SizeCallback = std::function<void(int columns, int rows)>;
  using FocusRequestCallback = std::function<void()>;
  using ContextMenuCallback = std::function<void(float x, float y)>;

  struct CellPosition {
    int line = 0;
    int column = 0;
  };

  explicit TerminalView(float fontSize = 12.0F);

  void setFontSize(float fontSize);
  void setOutputCallback(OutputCallback callback);
  void setSizeCallback(SizeCallback callback);
  void setFocusRequestCallback(FocusRequestCallback callback);
  void setContextMenuCallback(ContextMenuCallback callback);
  void feed(std::string_view bytes);
  void clear();

  // Lines scrolled back from the live screen; 0 is the bottom.
  void setScrollOffset(int offset);
  void scrollBy(int lines);
  int scrollOffset() const noexcept { return m_scrollOffset; }

  // Selected text, trailing spaces trimmed per line and lines joined with newline.
  // Selections use virtual lines (scrollback + live screen). New output clears a selection that touches the live
  // screen; one entirely in scrollback stays stable, so copy never picks up different live text.
  std::string selectionText() const;
  bool hasSelection() const noexcept { return m_selection.has_value(); }
  void clearSelection();
  // Selects the visible screen only, not the scrollback.
  void selectAllVisible();

  float fontSize() const noexcept { return m_fontSize; }
  float cellWidth() const noexcept { return m_cellWidth; }
  float lineHeight() const noexcept { return m_lineHeight; }
  int columns() const noexcept { return m_session.columns(); }
  int rows() const noexcept { return m_session.rows(); }

protected:
  LayoutSize doMeasure(Renderer& renderer, const LayoutConstraints& constraints) override;
  void doLayout(Renderer& renderer) override;

private:
  struct Selection {
    CellPosition anchor;
    CellPosition cursor;
  };

  void updateMetrics(Renderer& renderer);
  void applyPalette();
  void rebuildMarkup();
  void positionScrollbar();
  int maxScrollOffset() const;
  std::optional<CellPosition> cellAtPointer(float localX, float localY) const;
  luciole::TerminalSession::Cell cellAtVirtual(int line, int column) const;
  void beginSelection(const PointerData& data);
  void extendSelection(const PointerData& data);
  void selectWord(CellPosition cell);
  void selectLine(CellPosition cell);
  bool isSelected(int line, int column) const;
  std::pair<CellPosition, CellPosition> normalizedSelection() const;
  bool selectionTouchesLive() const;

  float m_fontSize;
  float m_cellWidth;
  float m_lineHeight;
  float m_firstBaseline = 0.0F;
  float m_descent = 0.0F;
  float m_metricsFontSize = -1.0F;
  float m_metricsScale = -1.0F;
  luciole::TerminalSession m_session;
  TextNode* m_text = nullptr;
  RectNode* m_scrollbar = nullptr;
  int m_scrollOffset = 0;
  int m_lastScrollback = 0;
  std::uint64_t m_lastScrollbackGeneration = 0;
  OutputCallback m_output;
  SizeCallback m_sizeChanged;
  FocusRequestCallback m_focusRequest;
  ContextMenuCallback m_contextMenu;
  std::optional<Selection> m_selection;
  bool m_draggingSelection = false;
  std::uint32_t m_lastClickTime = 0;
  CellPosition m_lastClickCell;
  int m_clickCount = 0;
  Signal<>::ScopedConnection m_paletteConnection;
};
