#pragma once

#include <windows.h>

#include <vector>

#include "core/stream.h"

namespace ui {

using bs::FrameInfo;
using bs::Stream;

constexpr UINT WM_APP_FRAME_FROM_GRAPH = WM_APP + 13;

// Draws the current GOP as a row of frames in display order with arrows from
// each picture to its L0/L1 references. Clicking a node selects that frame.
class DepsView {
 public:
  void create(HWND parent, HINSTANCE inst, int id);
  HWND hwnd() const { return hwnd_; }
  void setStream(const Stream* stream);
  void setSelected(int frame_index);
  void invalidate();

 private:
  struct Node {
    int frame = -1;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
  };

  static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                  LPARAM lparam);
  LRESULT handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
  void paintTo(HDC dc, const RECT& client);
  void onClick(int x, int y);
  void buildNodes(const RECT& client, std::vector<Node>& nodes,
                  std::vector<int>& order) const;

  HWND hwnd_ = nullptr;
  const Stream* stream_ = nullptr;
  int selected_ = -1;
  std::vector<Node> hit_nodes_;
};

}  // namespace ui
