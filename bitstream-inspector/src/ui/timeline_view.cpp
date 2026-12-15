#include "ui/timeline_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "ui/lang.h"
#include "ui/ui_util.h"

namespace ui {

namespace {
const wchar_t kClassName[] = L"BsTimelineView";
constexpr int kMargin = 6;
}  // namespace

void TimelineView::create(HWND parent, HINSTANCE inst, int id) {
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = &TimelineView::wndProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
  wc.lpszClassName = kClassName;
  RegisterClassExW(&wc);
  hwnd_ = CreateWindowExW(
      WS_EX_CLIENTEDGE, kClassName, L"", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0,
      parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, this);
}

LRESULT CALLBACK TimelineView::wndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                       LPARAM lparam) {
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                      reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    return TRUE;
  }
  auto* self =
      reinterpret_cast<TimelineView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (self) return self->handle(hwnd, msg, wparam, lparam);
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

int TimelineView::displayIndex(const bs::FrameInfo& frame) const {
  return frame.display_index >= 0 ? frame.display_index : frame.index;
}

int TimelineView::frameForDisplay(int display) const {
  if (!stream_ || display < 0) return -1;
  const auto& frames = stream_->frames();
  for (size_t i = 0; i < frames.size(); i++) {
    if (displayIndex(frames[i]) == display) return static_cast<int>(i);
  }
  return -1;
}

int TimelineView::positionForFrame(int frame) const {
  if (!stream_ || frame < 0 ||
      frame >= static_cast<int>(stream_->frames().size()))
    return 0;
  return displayIndex(stream_->frames()[static_cast<size_t>(frame)]);
}

int TimelineView::xForFrame(int frame, int width) const {
  if (!stream_ || stream_->frames().empty()) return kMargin;
  const int count = static_cast<int>(stream_->frames().size());
  const int position = positionForFrame(frame);
  const int usable = std::max(1, width - 2 * kMargin);
  return kMargin + static_cast<int>(static_cast<long long>(position) * usable /
                                    std::max(1, count - 1));
}

int TimelineView::frameAtX(int x, int width) const {
  if (!stream_ || stream_->frames().empty()) return -1;
  const int count = static_cast<int>(stream_->frames().size());
  const int usable = std::max(1, width - 2 * kMargin);
  const int rel = std::min(std::max(x - kMargin, 0), usable);
  const int position = static_cast<int>(static_cast<long long>(rel) *
                                        std::max(0, count - 1) / usable);
  const int frame = frameForDisplay(position);
  return frame >= 0 ? frame : 0;
}

void TimelineView::setStream(const Stream* stream) {
  stream_ = stream;
  selected_ = -1;
  ab_start_ = -1;
  ab_end_ = -1;
  hover_frame_ = -1;
  dragging_ = false;
  invalidate();
}

void TimelineView::setSelected(int frame_index) {
  if (selected_ == frame_index) return;
  selected_ = frame_index;
  invalidate();
}

void TimelineView::setRange(int start_frame, int end_frame) {
  if (ab_start_ == start_frame && ab_end_ == end_frame) return;
  ab_start_ = start_frame;
  ab_end_ = end_frame;
  invalidate();
}

void TimelineView::setThumbProvider(
    std::function<ThumbView(int frame)> provider) {
  thumb_provider_ = std::move(provider);
}

void TimelineView::invalidate() {
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void TimelineView::paintTo(HDC target, const RECT& rc) {
  HDC memdc = CreateCompatibleDC(target);
  HBITMAP bitmap =
      memdc ? CreateCompatibleBitmap(target, std::max(1, (int)rc.right),
                                     std::max(1, (int)rc.bottom))
            : nullptr;
  const bool buffered = memdc && bitmap;
  HDC dc = buffered ? memdc : target;
  HGDIOBJ old_bitmap = buffered ? SelectObject(dc, bitmap) : nullptr;
  const UiTheme& t = theme();
  const bool surface_dark = true;
  HBRUSH background =
      CreateSolidBrush(surface_dark ? RGB(40, 42, 48) : t.panel);
  FillRect(dc, &rc, background);
  DeleteObject(background);
  SetBkMode(dc, TRANSPARENT);
  SelectObject(dc, uiFont());

  const int width = static_cast<int>(rc.right);
  const int height = static_cast<int>(rc.bottom);
  if (!stream_ || stream_->frames().empty()) {
    SetTextColor(dc, RGB(160, 160, 160));
    RECT text = rc;
    DrawTextW(dc, tr(L"No frames", L"无帧"), -1, &text,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (buffered) {
      BitBlt(target, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
      SelectObject(dc, old_bitmap);
      DeleteObject(bitmap);
      DeleteDC(dc);
    }
    return;
  }
  const auto& frames = stream_->frames();
  const int count = static_cast<int>(frames.size());
  const int usable = std::max(1, width - 2 * kMargin);

  // Track line.
  HPEN track_pen = CreatePen(PS_SOLID, 1, RGB(90, 94, 104));
  HGDIOBJ old_pen = SelectObject(dc, track_pen);
  MoveToEx(dc, kMargin, height - px(18), nullptr);
  LineTo(dc, kMargin + usable, height - px(18));
  SelectObject(dc, old_pen);
  DeleteObject(track_pen);

  // A-B range highlight.
  if (ab_start_ >= 0 && ab_end_ >= 0) {
    const int x1 = xForFrame(std::min(ab_start_, ab_end_), width);
    const int x2 = xForFrame(std::max(ab_start_, ab_end_), width);
    RECT band = {x1, height - px(22), std::max(x1 + 1, x2), height - px(14)};
    HBRUSH brush = CreateSolidBrush(RGB(120, 86, 40));
    FillRect(dc, &band, brush);
    DeleteObject(brush);
  }

  // Keyframe ticks at the top; every frame is too dense when long.
  HPEN tick_pen = CreatePen(PS_SOLID, px(2), RGB(220, 90, 70));
  SelectObject(dc, tick_pen);
  const int step = std::max(1, count / std::max(1, usable));
  for (int i = 0; i < count; i += step) {
    const bs::FrameInfo& frame = frames[static_cast<size_t>(i)];
    if (!(frame.idr || frame.irap)) continue;
    const int x = xForFrame(i, width);
    MoveToEx(dc, x, px(4), nullptr);
    LineTo(dc, x, height - px(22));
  }
  SelectObject(dc, old_pen);
  DeleteObject(tick_pen);

  // Selected / hover marker.
  if (selected_ >= 0 && selected_ < count) {
    const int x = xForFrame(selected_, width);
    HPEN pen = CreatePen(PS_SOLID, px(2), RGB(240, 240, 240));
    SelectObject(dc, pen);
    MoveToEx(dc, x, px(3), nullptr);
    LineTo(dc, x, height - px(8));
    SelectObject(dc, old_pen);
    DeleteObject(pen);
  }
  if (hover_frame_ >= 0 && hover_frame_ < count) {
    const int x = xForFrame(hover_frame_, width);
    HPEN pen = CreatePen(PS_DOT, 1, RGB(120, 200, 255));
    SelectObject(dc, pen);
    MoveToEx(dc, x, px(3), nullptr);
    LineTo(dc, x, height - px(8));
    SelectObject(dc, old_pen);
    DeleteObject(pen);
  }

  if (buffered) {
    BitBlt(target, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
  }
}

LRESULT TimelineView::handle(HWND hwnd, UINT msg, WPARAM wparam,
                             LPARAM lparam) {
  switch (msg) {
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(hwnd, &ps);
      RECT rc;
      GetClientRect(hwnd, &rc);
      paintTo(dc, rc);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_PRINTCLIENT: {
      RECT rc;
      GetClientRect(hwnd, &rc);
      paintTo(reinterpret_cast<HDC>(wparam), rc);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_MOUSEMOVE: {
      if (!tracking_) {
        TRACKMOUSEEVENT tme = {};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = hwnd;
        TrackMouseEvent(&tme);
        tracking_ = true;
      }
      RECT rc;
      GetClientRect(hwnd, &rc);
      const int x = static_cast<short>(LOWORD(lparam));
      const int y = static_cast<short>(HIWORD(lparam));
      hover_x_ = x;
      hover_y_ = y;
      const int frame = frameAtX(x, rc.right);
      if (dragging_) {
        drag_frame_ = frame;
        showPopup(frame, x, y);
        invalidate();
        return 0;
      }
      if (frame != hover_frame_) {
        hover_frame_ = frame;
        showPopup(frame, x, y);
        invalidate();
      }
      return 0;
    }
    case WM_MOUSELEAVE:
      tracking_ = false;
      hover_frame_ = -1;
      hidePopup();
      invalidate();
      return 0;
    case WM_LBUTTONDOWN: {
      SetFocus(hwnd);
      RECT rc;
      GetClientRect(hwnd, &rc);
      const int x = static_cast<short>(LOWORD(lparam));
      hover_x_ = x;
      dragging_ = true;
      SetCapture(hwnd);
      drag_frame_ = frameAtX(x, rc.right);
      showPopup(drag_frame_, x, static_cast<short>(HIWORD(lparam)));
      invalidate();
      return 0;
    }
    case WM_LBUTTONUP: {
      if (!dragging_) return 0;
      dragging_ = false;
      if (GetCapture() == hwnd) ReleaseCapture();
      RECT rc;
      GetClientRect(hwnd, &rc);
      const int x = static_cast<short>(LOWORD(lparam));
      const int frame = drag_frame_ >= 0 ? drag_frame_ : frameAtX(x, rc.right);
      drag_frame_ = -1;
      hidePopup();
      if (frame >= 0) {
        PostMessageW(GetParent(hwnd), WM_APP_FRAME_FROM_TIMELINE,
                     static_cast<WPARAM>(frame), 0);
      }
      invalidate();
      return 0;
    }
    case WM_CAPTURECHANGED:
      dragging_ = false;
      drag_frame_ = -1;
      hidePopup();
      invalidate();
      return 0;
    case WM_SETCURSOR:
      if (LOWORD(lparam) == HTCLIENT) {
        SetCursor(LoadCursorW(nullptr, IDC_HAND));
        return TRUE;
      }
      break;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

void TimelineView::showPopup(int frame, int client_x, int client_y) {
  if (!stream_ || stream_->frames().empty()) return;
  const int count = static_cast<int>(stream_->frames().size());
  if (frame < 0 || frame >= count) {
    hidePopup();
    return;
  }
  const int width = px(260);
  const int height = px(112);
  POINT anchor = {client_x, client_y};
  ClientToScreen(hwnd_, &anchor);
  RECT work = {};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  int x = anchor.x - width / 2;
  int y = anchor.y - height - px(8);
  if (y < work.top) y = anchor.y + px(24);
  x = std::min(std::max(x, static_cast<int>(work.left)),
               static_cast<int>(work.right) - width);
  y = std::min(std::max(y, static_cast<int>(work.top)),
               static_cast<int>(work.bottom) - height);
  if (!popup_) {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = &TimelineView::popupProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = L"BsTimelinePopup";
    RegisterClassExW(&wc);
    popup_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"BsTimelinePopup",
        L"", WS_POPUP, x, y, width, height, hwnd_, nullptr, inst, this);
  }
  if (!popup_) return;
  popup_frame_ = frame;
  SetWindowPos(popup_, HWND_TOPMOST, x, y, width, height,
               SWP_NOACTIVATE | SWP_SHOWWINDOW);
  InvalidateRect(popup_, nullptr, FALSE);
}

void TimelineView::hidePopup() {
  popup_frame_ = -1;
  if (popup_) ShowWindow(popup_, SW_HIDE);
}

LRESULT CALLBACK TimelineView::popupProc(HWND hwnd, UINT msg, WPARAM wparam,
                                         LPARAM lparam) {
  auto* self =
      reinterpret_cast<TimelineView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_NCCREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
      SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                        reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
      return TRUE;
    }
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(hwnd, &ps);
      RECT rc;
      GetClientRect(hwnd, &rc);
      if (self) self->paintPopup(dc, rc, self->popup_frame_);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

void TimelineView::paintPopup(HDC dc, const RECT& rc, int frame) {
  if (!stream_ || frame < 0 ||
      frame >= static_cast<int>(stream_->frames().size()))
    return;
  const bs::FrameInfo& info = stream_->frames()[static_cast<size_t>(frame)];
  HBRUSH bg = CreateSolidBrush(RGB(52, 55, 62));
  FillRect(dc, &rc, bg);
  DeleteObject(bg);
  HPEN border = CreatePen(PS_SOLID, 1, RGB(120, 124, 134));
  HGDIOBJ old_pen = SelectObject(dc, border);
  HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
  Rectangle(dc, rc.left, rc.top, rc.right, rc.bottom);
  SelectObject(dc, old_brush);
  SelectObject(dc, old_pen);
  DeleteObject(border);

  SelectObject(dc, uiFont());
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, RGB(235, 235, 235));
  const int pad = px(6);
  wchar_t line[192];
  swprintf(line, 192, L"#%d  disp %d  %s", frame, displayIndex(info),
           wide(stream_->frameTypeName(info)).c_str());
  RECT line_rc = {rc.left + pad, rc.top + pad, rc.right - pad,
                  rc.top + pad + px(18)};
  DrawTextW(dc, line, -1, &line_rc, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
  const double time = stream_->frameTimeMs(info);
  swprintf(line, 192, L"POC %d  QP %d  %u B  t %.3f s", info.poc, info.qp,
           static_cast<unsigned>(info.byte_size),
           time >= 0.0 ? time / 1000.0 : -1.0);
  RECT detail_rc = {rc.left + pad, rc.top + pad + px(20), rc.right - pad,
                    rc.top + pad + px(38)};
  DrawTextW(dc, line, -1, &detail_rc, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

  ThumbView thumb;
  if (thumb_provider_) thumb = thumb_provider_(frame);
  const int thumb_x = rc.left + pad;
  const int thumb_y = rc.top + pad + px(42);
  const int thumb_w = px(96);
  const int thumb_h =
      std::max(px(16), static_cast<int>(rc.bottom) - thumb_y - pad);
  if (thumb.bgra && thumb.width > 0 && thumb.height > 0) {
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = thumb.width;
    bmi.bmiHeader.biHeight = -thumb.height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(dc, HALFTONE);
    StretchDIBits(dc, thumb_x, thumb_y, thumb_w, thumb_h, 0, 0, thumb.width,
                  thumb.height, thumb.bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
  } else {
    RECT placeholder = {thumb_x, thumb_y, thumb_x + thumb_w, thumb_y + thumb_h};
    HBRUSH ph = CreateSolidBrush(RGB(40, 42, 48));
    FillRect(dc, &placeholder, ph);
    DeleteObject(ph);
  }
  SetTextColor(dc, RGB(170, 174, 180));
  swprintf(line, 192, tr(L"offset 0x%llX", L"偏移 0x%llX"),
           static_cast<unsigned long long>(info.byte_offset));
  RECT tail_rc = {thumb_x + thumb_w + pad, thumb_y, rc.right - pad,
                  rc.bottom - pad};
  DrawTextW(dc, line, -1, &tail_rc,
            DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
}

}  // namespace ui
