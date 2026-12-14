#pragma once

#include <windows.h>

#include "core/quality.h"
#include "core/stream.h"

namespace ui {

using bs::Stream;

// Frame-size bar chart with a picture-type strip. Clicking selects a frame.
class ChartView {
 public:
  enum class ChartMode { FrameSize, Bits, Cpb, Quality };

  void create(HWND parent, HINSTANCE inst, int id);
  HWND hwnd() const { return hwnd_; }
  void setStream(const Stream* stream);
  void setSelected(int frame_index);
  void setMode(ChartMode mode);
  ChartMode mode() const { return mode_; }
  void setQuality(const std::vector<bs::QualitySample>* samples);
  void setBitWindow(int seconds);
  void invalidate();
  // Restores the full stream range (mouse double-click also does this).
  void resetZoom();

 private:
  static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                  LPARAM lparam);
  LRESULT handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
  void paintTo(HDC target, const RECT& rc);
  void paintBits(HDC dc, const RECT& rc);
  void paintCpb(HDC dc, const RECT& rc);
  void paintQuality(HDC dc, const RECT& rc);
  void onClick(HWND hwnd, int x, int y);
  void drawHoverOverlay(HDC dc, const RECT& rc);
  void drawTooltip(HDC dc, const RECT& rc);
  std::vector<std::wstring> tooltipLines(int frame) const;
  int viewFirst() const;
  int viewSpan() const;
  void setView(int first, int span);
  int frameAtX(int x, int left, int width) const;
  int xForFrame(int frame, int left, int width) const;
  void zoomAt(int x, int notches, const RECT& rc);
  void ensureSelectedVisible();

  HWND hwnd_ = nullptr;
  HWND parent_ = nullptr;
  const Stream* stream_ = nullptr;
  int selected_ = -1;
  ChartMode mode_ = ChartMode::FrameSize;
  const std::vector<bs::QualitySample>* quality_ = nullptr;
  int bit_window_sec_ = 1;
  // Horizontal view: view_span_ 0 means the whole stream.
  int view_first_ = 0;
  int view_span_ = 0;
  int hover_frame_ = -1;
  int hover_x_ = 0;
  int hover_y_ = 0;
  bool tracking_ = false;
  bool dragging_ = false;
  int drag_start_x_ = 0;
  int drag_view_first_ = 0;
  int drag_view_span_ = 0;
};

}  // namespace ui
