#pragma once

#include <windows.h>

#include <functional>

#include "core/stream.h"

namespace ui {

using bs::Stream;

constexpr UINT WM_APP_FRAME_FROM_TIMELINE = WM_APP + 14;

// Compact frame timeline: keyframe ticks, A-B range, hover tooltip with an
// optional thumbnail, and drag-to-seek preview. Addresses frames in display
// order.
class TimelineView {
 public:
  struct ThumbView {
    const uint8_t* bgra = nullptr;
    int width = 0;
    int height = 0;
  };

  void create(HWND parent, HINSTANCE inst, int id);
  HWND hwnd() const { return hwnd_; }
  void setStream(const Stream* stream);
  void setSelected(int frame_index);
  void setRange(int start_frame, int end_frame);
  void setThumbProvider(std::function<ThumbView(int frame)> provider);
  void invalidate();

 private:
  static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                  LPARAM lparam);
  LRESULT handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
  void paintTo(HDC dc, const RECT& rc);
  int frameAtX(int x, int width) const;
  int xForFrame(int frame, int width) const;
  int displayIndex(const bs::FrameInfo& frame) const;
  int frameForDisplay(int display) const;
  int positionForFrame(int frame) const;

  void showPopup(int frame, int screen_x, int screen_y);
  void hidePopup();
  static LRESULT CALLBACK popupProc(HWND hwnd, UINT msg, WPARAM wparam,
                                    LPARAM lparam);
  void paintPopup(HDC dc, const RECT& rc, int frame);

  HWND hwnd_ = nullptr;
  HWND popup_ = nullptr;
  int popup_frame_ = -1;
  const Stream* stream_ = nullptr;
  int selected_ = -1;
  int ab_start_ = -1;
  int ab_end_ = -1;
  int hover_frame_ = -1;
  int hover_x_ = 0;
  int hover_y_ = 0;
  bool dragging_ = false;
  bool tracking_ = false;
  int drag_frame_ = -1;
  std::function<ThumbView(int)> thumb_provider_;
};

}  // namespace ui
