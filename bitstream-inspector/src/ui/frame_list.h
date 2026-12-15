#pragma once

#include <windows.h>

#include <commctrl.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "core/stream.h"

namespace ui {

using bs::Stream;

constexpr UINT WM_APP_FRAME_CHANGED = WM_APP + 10;
constexpr UINT WM_APP_FRAME_FROM_CHART = WM_APP + 11;

// Row filter over the parsed frame list. Every condition must match; -1 or 0
// disables one. The list shows only matching rows but keeps addressing frames
// by their stream index.
struct FrameFilter {
  bool active = false;
  bool idr = false;
  bool i = false;
  bool p = false;
  bool b = false;
  bool irap = false;
  int nal_type = -1;
  int qp_min = -1;
  int qp_max = -1;
  int64_t min_size = 0;
  bool bookmarked_only = false;
};

class FrameList {
 public:
  void create(HWND parent, HINSTANCE inst, int id);
  HWND hwnd() const { return hwnd_; }
  void setStream(const Stream* stream);
  void refresh();
  void updateHeaders();
  void select(int index, bool ensure_visible);
  // Selects without sending WM_APP_FRAME_CHANGED (used while playing so the
  // heavy per-frame pane updates stay off the playback path).
  void selectQuiet(int index, bool ensure_visible);
  int selected() const;
  LRESULT handleNotify(NMHDR* hdr);

  // Filtering: rows are the visible subset, frames are stream indices.
  void setFilter(const FrameFilter& filter);
  const FrameFilter& filter() const { return filter_; }
  int visibleCount() const { return static_cast<int>(rows_.size()); }
  int frameAtRow(int row) const;
  int rowForFrame(int frame) const;

  // Bookmarks are kept per frame index.
  void toggleBookmark(int frame);
  void clearBookmarks();
  bool hasBookmark(int frame) const { return bookmarks_.count(frame) != 0; }
  const std::set<int>& bookmarks() const { return bookmarks_; }

 private:
  void rebuildRows();
  void applySelection(int index, bool ensure_visible);
  void onGetDispInfo(NMLVDISPINFOW* di);
  LRESULT onCustomDraw(NMLVCUSTOMDRAW* cd);

  HWND hwnd_ = nullptr;
  HWND parent_ = nullptr;
  const Stream* stream_ = nullptr;
  std::wstring text_;
  int last_selected_ = -1;
  bool suppress_notify_ = false;
  FrameFilter filter_;
  std::vector<int> rows_;    // visible row -> frame index
  std::vector<int> row_of_;  // frame index -> visible row, -1 when hidden
  std::set<int> bookmarks_;
};

}  // namespace ui
