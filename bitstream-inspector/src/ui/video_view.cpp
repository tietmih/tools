#include "ui/video_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "ui/lang.h"
#include "ui/ui_util.h"

namespace ui {

namespace {
const wchar_t kClassName[] = L"BsVideoView";
}

void VideoView::create(HWND parent, HINSTANCE inst, int id) {
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
  wc.lpfnWndProc = &VideoView::wndProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
  wc.lpszClassName = kClassName;
  RegisterClassExW(&wc);
  hwnd_ = CreateWindowExW(
      WS_EX_CLIENTEDGE, kClassName, L"", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0,
      parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, this);
  message_ = tr(L"Select a frame to decode", L"选择一帧进行解码");
}

LRESULT CALLBACK VideoView::wndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                    LPARAM lparam) {
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                      reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    return TRUE;
  }
  auto* self =
      reinterpret_cast<VideoView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (self) return self->handle(hwnd, msg, wparam, lparam);
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

void VideoView::setImage(ImageData image, const std::wstring& note) {
  image_ = std::move(image);
  image_rect_ = {};
  note_ = note;
  message_.clear();
  probe_ = Probe();
  RECT client;
  GetClientRect(hwnd_, &client);
  clampPan(client);
  buffer_valid_ = false;
  refreshProbe();
  paintNow();
}

void VideoView::setComponent(int component) {
  component_ = std::max(0, std::min(3, component));
  buffer_valid_ = false;
  paintNow();
}

void VideoView::setOverlay(std::vector<bs::OverlayLine> lines) {
  overlay_ = std::move(lines);
  buffer_valid_ = false;
  paintNow();
}

void VideoView::clear(const std::wstring& message) {
  image_ = ImageData();
  image_rect_ = {};
  probe_ = Probe();
  note_.clear();
  message_ = message;
  zoom_scale_ = 0.0;
  pan_x_ = 0.0;
  pan_y_ = 0.0;
  dragging_ = false;
  last_mouse_x_ = -1;
  last_mouse_y_ = -1;
  buffer_valid_ = false;
  paintNow();
}

void VideoView::setMarkers(std::vector<Marker> markers) {
  markers_ = std::move(markers);
  buffer_valid_ = false;
  paintNow();
}

void VideoView::setAnnotation(const std::wstring& text) {
  if (annotation_ == text) return;
  annotation_ = text;
  buffer_valid_ = false;
  paintNow();
}

void VideoView::setSnapGrid(int grid_w, int grid_h) {
  snap_w_ = std::max(1, grid_w);
  snap_h_ = std::max(1, grid_h);
  refreshProbe();
  paintNow();
}

void VideoView::setSnapping(bool on) {
  if (snapping_ == on) return;
  snapping_ = on;
  refreshProbe();
  paintNow();
}

void VideoView::setGhostImage(const ImageData& image) {
  ghost_ = image;
  buffer_valid_ = false;
  paintNow();
}

void VideoView::setGhostEnabled(bool on) {
  if (ghost_enabled_ == on) return;
  ghost_enabled_ = on;
  buffer_valid_ = false;
  paintNow();
}

void VideoView::clearGhost() {
  ghost_ = ImageData();
  ghost_enabled_ = false;
  buffer_valid_ = false;
  paintNow();
}

void VideoView::setQpHeatmap(std::vector<int> block_qp, int columns, int rows,
                             int qp_min, int qp_max, bool enabled) {
  qp_map_ = std::move(block_qp);
  qp_columns_ = columns;
  qp_rows_ = rows;
  qp_min_ = qp_min;
  qp_max_ = qp_max;
  qp_enabled_ = enabled;
  buffer_valid_ = false;
  paintNow();
}

std::wstring VideoView::probeText() const {
  if (!probe_.valid) return std::wstring();
  wchar_t text[256];
  swprintf(text, 256, L"X %d  Y %d    Y %d  Cb %d  Cr %d    R %d  G %d  B %d",
           probe_.x, probe_.y, probe_.y_value, probe_.cb, probe_.cr, probe_.r,
           probe_.g, probe_.b);
  return text;
}

std::wstring VideoView::markerText() const {
  std::wstring text;
  for (const Marker& marker : markers_) {
    wchar_t line[128];
    swprintf(line, 128, L"(%d, %d) %s\r\n", marker.x, marker.y,
             marker.label.c_str());
    text += line;
  }
  return text;
}

void VideoView::zoomIn() { zoomStep(1.25); }
void VideoView::zoomOut() { zoomStep(1.0 / 1.25); }

void VideoView::zoomFit() {
  zoom_scale_ = 0.0;
  pan_x_ = 0.0;
  pan_y_ = 0.0;
  buffer_valid_ = false;
  refreshProbe();
  paintNow();
}

void VideoView::zoomActual() {
  zoom_scale_ = 1.0;
  pan_x_ = 0.0;
  pan_y_ = 0.0;
  buffer_valid_ = false;
  refreshProbe();
  paintNow();
}

void VideoView::setCrosshair(bool on) {
  if (crosshair_ == on) return;
  crosshair_ = on;
  paintNow();
}

void VideoView::setMagnifier(bool on) {
  if (magnifier_ == on) return;
  magnifier_ = on;
  paintNow();
}

void VideoView::paintNow() {
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

double VideoView::fitScale(const RECT& client) const {
  const int client_w = client.right - client.left;
  const int client_h = client.bottom - client.top;
  if (client_w <= 0 || client_h <= 0 || image_.width <= 0 || image_.height <= 0)
    return 0.0;
  const int margin = px(4);
  const double sx = static_cast<double>(client_w - 2 * margin) / image_.width;
  const double sy = static_cast<double>(client_h - 2 * margin) / image_.height;
  return std::min(sx, sy);
}

RECT VideoView::displayRect(const RECT& client) const {
  RECT rect = {};
  if (image_.width <= 0 || image_.height <= 0) return rect;
  const double fit = fitScale(client);
  double scale = zoom_scale_ > 0.0 ? zoom_scale_ : fit;
  if (scale <= 0.0) return rect;
  const int client_w = client.right - client.left;
  const int client_h = client.bottom - client.top;
  const int draw_w = std::max(1, static_cast<int>(image_.width * scale + 0.5));
  const int draw_h = std::max(1, static_cast<int>(image_.height * scale + 0.5));
  double x = (client_w - draw_w) / 2.0 + pan_x_;
  double y = (client_h - draw_h) / 2.0 + pan_y_;
  if (draw_w <= client_w)
    x = (client_w - draw_w) / 2.0;
  else
    x = std::min(std::max(x, static_cast<double>(client_w - draw_w)), 0.0);
  if (draw_h <= client_h)
    y = (client_h - draw_h) / 2.0;
  else
    y = std::min(std::max(y, static_cast<double>(client_h - draw_h)), 0.0);
  const long left = std::lround(x);
  const long top = std::lround(y);
  rect = {left, top, left + draw_w, top + draw_h};
  return rect;
}

void VideoView::clampPan(const RECT& client) {
  if (image_.width <= 0 || image_.height <= 0) {
    pan_x_ = 0.0;
    pan_y_ = 0.0;
    return;
  }
  const double scale = zoom_scale_ > 0.0 ? zoom_scale_ : fitScale(client);
  if (scale <= 0.0) return;
  const int client_w = client.right - client.left;
  const int client_h = client.bottom - client.top;
  const double draw_w = image_.width * scale;
  const double draw_h = image_.height * scale;
  if (draw_w <= client_w) {
    pan_x_ = 0.0;
  } else {
    const double limit = (draw_w - client_w) / 2.0;
    pan_x_ = std::min(std::max(pan_x_, -limit), limit);
  }
  if (draw_h <= client_h) {
    pan_y_ = 0.0;
  } else {
    const double limit = (draw_h - client_h) / 2.0;
    pan_y_ = std::min(std::max(pan_y_, -limit), limit);
  }
}

void VideoView::refreshProbe() {
  if (last_mouse_x_ >= 0 && last_mouse_y_ >= 0)
    updateProbe(last_mouse_x_, last_mouse_y_);
  else
    probe_ = Probe();
}

void VideoView::zoomStep(double factor) {
  RECT client;
  GetClientRect(hwnd_, &client);
  int x = (client.right - client.left) / 2;
  int y = (client.bottom - client.top) / 2;
  if (last_mouse_x_ >= 0 && last_mouse_y_ >= 0) {
    x = last_mouse_x_;
    y = last_mouse_y_;
  }
  zoomAt(factor, x, y);
}

void VideoView::zoomAt(double factor, int client_x, int client_y) {
  if (image_.width <= 0 || image_.height <= 0) return;
  RECT client;
  GetClientRect(hwnd_, &client);
  const double fit = fitScale(client);
  if (fit <= 0.0) return;
  const double current = zoom_scale_ > 0.0 ? zoom_scale_ : fit;
  const double next = std::min(std::max(current * factor, fit), 32.0);
  if (std::fabs(next - fit) < 1e-6) {
    zoom_scale_ = 0.0;
    pan_x_ = 0.0;
    pan_y_ = 0.0;
  } else {
    const RECT rect = displayRect(client);
    double u = (client_x - rect.left) / current;
    double v = (client_y - rect.top) / current;
    if (client_x < rect.left || client_x >= rect.right) u = image_.width / 2.0;
    if (client_y < rect.top || client_y >= rect.bottom) v = image_.height / 2.0;
    zoom_scale_ = next;
    const double base_x =
        (client.right - client.left - image_.width * next) / 2.0;
    const double base_y =
        (client.bottom - client.top - image_.height * next) / 2.0;
    pan_x_ = client_x - u * next - base_x;
    pan_y_ = client_y - v * next - base_y;
    clampPan(client);
  }
  buffer_valid_ = false;
  refreshProbe();
  paintNow();
}

int VideoView::samplePlane(int plane, int x, int y) const {
  if (plane < 0 || plane >= static_cast<int>(image_.planes.size())) return 0;
  if (x < 0 || y < 0) return 0;
  const int bytes = image_.bit_depth > 8 ? 2 : 1;
  const int stride = image_.strides[static_cast<size_t>(plane)];
  const auto& data = image_.planes[static_cast<size_t>(plane)];
  if (static_cast<size_t>(y) * stride + static_cast<size_t>(x + 1) * bytes >
      data.size())
    return 0;
  const uint8_t* p = data.data() + static_cast<size_t>(y) * stride +
                     static_cast<size_t>(x) * bytes;
  if (bytes == 2) return p[0] | (p[1] << 8);
  return p[0];
}

bool VideoView::updateProbe(int client_x, int client_y) {
  probe_ = Probe();
  RECT client;
  GetClientRect(hwnd_, &client);
  image_rect_ = displayRect(client);
  if (image_.bgra.empty() || image_rect_.right <= image_rect_.left ||
      image_rect_.bottom <= image_rect_.top)
    return false;
  if (client_x < image_rect_.left || client_x >= image_rect_.right ||
      client_y < image_rect_.top || client_y >= image_rect_.bottom)
    return false;
  const int draw_w = image_rect_.right - image_rect_.left;
  const int draw_h = image_rect_.bottom - image_rect_.top;
  int x = (client_x - image_rect_.left) * image_.width / draw_w;
  int y = (client_y - image_rect_.top) * image_.height / draw_h;
  if (x < 0 || x >= image_.width || y < 0 || y >= image_.height) return false;
  if (snapping_ && snap_w_ > 0 && snap_h_ > 0) {
    x = std::min(image_.width - 1, x / snap_w_ * snap_w_);
    y = std::min(image_.height - 1, y / snap_h_ * snap_h_);
  }
  probe_.x = x;
  probe_.y = y;
  probe_.y_value = samplePlane(0, x, y);
  if (image_.planes.size() >= 3) {
    const int cx =
        image_.chroma_format == 1 || image_.chroma_format == 2 ? x / 2 : x;
    const int cy = image_.chroma_format == 1 ? y / 2 : y;
    probe_.cb = samplePlane(1, cx, cy);
    probe_.cr = samplePlane(2, cx, cy);
  }
  const size_t offset =
      (static_cast<size_t>(y) * image_.width + static_cast<size_t>(x)) * 4;
  if (offset + 3 < image_.bgra.size()) {
    probe_.b = image_.bgra[offset + 0];
    probe_.g = image_.bgra[offset + 1];
    probe_.r = image_.bgra[offset + 2];
  }
  probe_.valid = true;
  return true;
}

VideoView::~VideoView() { releaseBuffer(); }

void VideoView::releaseBuffer() {
  if (buffer_dc_) {
    if (buffer_bitmap_) {
      SelectObject(buffer_dc_, buffer_old_);
      DeleteObject(buffer_bitmap_);
    }
    DeleteDC(buffer_dc_);
  }
  buffer_dc_ = nullptr;
  buffer_bitmap_ = nullptr;
  buffer_old_ = nullptr;
  buffer_w_ = 0;
  buffer_h_ = 0;
  buffer_valid_ = false;
}

bool VideoView::ensureBuffer(int width, int height) {
  if (buffer_dc_ && buffer_w_ == width && buffer_h_ == height) return true;
  releaseBuffer();
  if (!hwnd_) return false;
  HDC screen = GetDC(hwnd_);
  if (!screen) return false;
  buffer_dc_ = CreateCompatibleDC(screen);
  buffer_bitmap_ = CreateCompatibleBitmap(screen, width, height);
  ReleaseDC(hwnd_, screen);
  if (!buffer_dc_ || !buffer_bitmap_) {
    releaseBuffer();
    return false;
  }
  buffer_old_ = SelectObject(buffer_dc_, buffer_bitmap_);
  buffer_w_ = width;
  buffer_h_ = height;
  buffer_valid_ = false;
  return true;
}

RECT VideoView::probeRect() const {
  RECT rect = {};
  if (image_rect_.right <= image_rect_.left ||
      image_rect_.bottom <= image_rect_.top)
    return rect;
  rect.left = image_rect_.left + px(4);
  rect.top = image_rect_.bottom - px(24);
  rect.right = image_rect_.right - px(4);
  rect.bottom = image_rect_.bottom;
  return rect;
}

void VideoView::renderBase(HDC target, const RECT& rc) {
  HBRUSH background = CreateSolidBrush(RGB(32, 32, 32));
  FillRect(target, &rc, background);
  DeleteObject(background);

  if (image_.bgra.empty() || image_.width <= 0 || image_.height <= 0) {
    SetBkMode(target, TRANSPARENT);
    SetTextColor(target, RGB(190, 190, 190));
    SelectObject(target, uiFont());
    RECT text_rc = rc;
    DrawTextW(target,
              message_.empty() ? tr(L"No decoded frame", L"无解码画面")
                               : message_.c_str(),
              -1, &text_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    return;
  }

  const RECT display = displayRect(rc);
  image_rect_ = display;
  if (display.right <= display.left || display.bottom <= display.top) return;
  const int draw_w = display.right - display.left;
  const int draw_h = display.bottom - display.top;
  const int x = display.left;
  const int y = display.top;

  BITMAPINFO info = {};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = image_.width;
  info.bmiHeader.biHeight = -image_.height;  // top-down
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;

  std::vector<uint8_t> component;
  const uint8_t* pixels = image_.bgra.data();
  if (component_ != 0 && !image_.planes.empty()) {
    component.resize(static_cast<size_t>(image_.width) * image_.height * 4);
    const int plane = component_ - 1;
    const int chroma = image_.chroma_format;
    const int shift = image_.bit_depth > 8 ? image_.bit_depth - 8 : 0;
    const int pw = plane == 0
                       ? image_.width
                       : (chroma == 3 ? image_.width : (image_.width + 1) / 2);
    const int ph =
        plane == 0 ? image_.height
                   : (chroma == 1 ? (image_.height + 1) / 2 : image_.height);
    const auto& data = image_.planes[static_cast<size_t>(plane)];
    const int stride = image_.strides[static_cast<size_t>(plane)];
    for (int py = 0; py < image_.height; py++) {
      int cy = plane == 0 ? py : (chroma == 1 ? py / 2 : py);
      if (cy >= ph) cy = ph - 1;
      for (int px = 0; px < image_.width; px++) {
        int cx = plane == 0 ? px : (chroma == 3 ? px : px / 2);
        if (cx >= pw) cx = pw - 1;
        uint8_t value = 0;
        if (image_.bit_depth > 8) {
          const size_t at =
              static_cast<size_t>(cy) * stride + static_cast<size_t>(cx) * 2;
          if (at + 1 < data.size())
            value =
                static_cast<uint8_t>((data[at] | (data[at + 1] << 8)) >> shift);
        } else {
          const size_t at =
              static_cast<size_t>(cy) * stride + static_cast<size_t>(cx);
          if (at < data.size()) value = data[at];
        }
        const size_t at = (static_cast<size_t>(py) * image_.width + px) * 4;
        component[at + 0] = value;
        component[at + 1] = value;
        component[at + 2] = value;
        component[at + 3] = 255;
      }
    }
    pixels = component.data();
  }

  std::vector<uint8_t> blended;
  if (ghost_enabled_ && component_ == 0 && !ghost_.bgra.empty() &&
      ghost_.width == image_.width && ghost_.height == image_.height &&
      ghost_.bgra.size() == image_.bgra.size()) {
    blended = image_.bgra;
    for (size_t i = 0; i + 3 < blended.size(); i += 4) {
      for (size_t c = 0; c < 3; c++) {
        blended[i + c] =
            static_cast<uint8_t>((blended[i + c] + ghost_.bgra[i + c] + 1) / 2);
      }
    }
    pixels = blended.data();
  }

  std::vector<uint8_t> qp_pixels;
  if (qp_enabled_ && qp_columns_ > 0 && qp_rows_ > 0 &&
      qp_map_.size() ==
          static_cast<size_t>(qp_columns_) * static_cast<size_t>(qp_rows_) &&
      image_.width > 0 && image_.height > 0) {
    const size_t bytes = static_cast<size_t>(image_.width) * image_.height * 4;
    qp_pixels.assign(pixels, pixels + bytes);
    const int range = std::max(1, qp_max_ - qp_min_);
    const int alpha = 115;
    for (int py = 0; py < image_.height; py++) {
      const int row = py * qp_rows_ / image_.height;
      for (int px = 0; px < image_.width; px++) {
        const int col = px * qp_columns_ / image_.width;
        const int qp = qp_map_[static_cast<size_t>(row) * qp_columns_ + col];
        if (qp < 0) continue;
        double t = static_cast<double>(qp - qp_min_) / range;
        t = std::min(std::max(t, 0.0), 1.0);
        uint8_t r = 0, g = 0, b = 0;
        if (t < 0.5) {
          g = static_cast<uint8_t>(255 * (2 * t));
          b = static_cast<uint8_t>(255 * (1 - 2 * t));
        } else {
          r = static_cast<uint8_t>(255 * (2 * t - 1));
          g = static_cast<uint8_t>(255 * (2 - 2 * t));
        }
        const size_t at = (static_cast<size_t>(py) * image_.width + px) * 4;
        qp_pixels[at + 0] = static_cast<uint8_t>(
            (qp_pixels[at + 0] * (255 - alpha) + b * alpha) / 255);
        qp_pixels[at + 1] = static_cast<uint8_t>(
            (qp_pixels[at + 1] * (255 - alpha) + g * alpha) / 255);
        qp_pixels[at + 2] = static_cast<uint8_t>(
            (qp_pixels[at + 2] * (255 - alpha) + r * alpha) / 255);
      }
    }
    pixels = qp_pixels.data();
  }

  SetStretchBltMode(target, HALFTONE);
  SetBrushOrgEx(target, 0, 0, nullptr);
  StretchDIBits(target, x, y, draw_w, draw_h, 0, 0, image_.width, image_.height,
                pixels, &info, DIB_RGB_COLORS, SRCCOPY);

  if (!note_.empty()) {
    SelectObject(target, uiFont());
    SetBkMode(target, OPAQUE);
    SetBkColor(target, RGB(0, 0, 0));
    SetTextColor(target, RGB(255, 220, 120));
    RECT note_rc = {x + px(4), y + px(4), x + draw_w - px(4), y + px(24)};
    DrawTextW(target, note_.c_str(), -1, &note_rc,
              DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
  }

  if (!overlay_.empty() && image_.width > 0 && image_.height > 0) {
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(255, 80, 60));
    HGDIOBJ old = SelectObject(target, pen);
    for (const auto& line : overlay_) {
      int x1 = x + line.x1 * draw_w / image_.width;
      int y1 = y + line.y1 * draw_h / image_.height;
      int x2 = x + line.x2 * draw_w / image_.width;
      int y2 = y + line.y2 * draw_h / image_.height;
      MoveToEx(target, x1, y1, nullptr);
      LineTo(target, x2, y2);
    }
    SelectObject(target, old);
    DeleteObject(pen);
  }
  if (qp_enabled_) {
    wchar_t qp_text[64];
    swprintf(qp_text, 64, L"QP %d-%d", qp_min_, qp_max_);
    SelectObject(target, uiFont());
    SetBkMode(target, OPAQUE);
    SetBkColor(target, RGB(0, 0, 0));
    SetTextColor(target, RGB(255, 255, 255));
    RECT qp_rc = {x + px(4), y + draw_h - px(44), x + draw_w - px(4),
                  y + draw_h - px(24)};
    DrawTextW(target, qp_text, -1, &qp_rc,
              DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
  }
  drawMarkers(target);
  if (!annotation_.empty()) {
    SelectObject(target, uiFont());
    SetBkMode(target, OPAQUE);
    SetBkColor(target, RGB(0, 0, 0));
    SetTextColor(target, RGB(120, 220, 255));
    RECT annotation_rc = {x + px(4), y + px(24), x + draw_w - px(4),
                          y + px(46)};
    DrawTextW(target, annotation_.c_str(), -1, &annotation_rc,
              DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
  }
}

void VideoView::drawMarkers(HDC target) {
  if (markers_.empty() || image_.width <= 0 || image_.height <= 0) return;
  const int draw_w = image_rect_.right - image_rect_.left;
  const int draw_h = image_rect_.bottom - image_rect_.top;
  if (draw_w <= 0 || draw_h <= 0) return;
  SaveDC(target);
  IntersectClipRect(target, image_rect_.left, image_rect_.top,
                    image_rect_.right, image_rect_.bottom);
  HPEN pen = CreatePen(PS_SOLID, 1, RGB(90, 230, 255));
  HGDIOBJ old_pen = SelectObject(target, pen);
  HGDIOBJ old_brush = SelectObject(target, GetStockObject(NULL_BRUSH));
  const int radius = px(6);
  SelectObject(target, uiFont());
  SetBkMode(target, OPAQUE);
  SetBkColor(target, RGB(0, 60, 80));
  SetTextColor(target, RGB(200, 255, 255));
  for (const Marker& marker : markers_) {
    const int cx = image_rect_.left + marker.x * draw_w / image_.width;
    const int cy = image_rect_.top + marker.y * draw_h / image_.height;
    Ellipse(target, cx - radius, cy - radius, cx + radius, cy + radius);
    if (!marker.label.empty()) {
      RECT label_rc = {cx + radius + px(2), cy - px(8), cx + px(160),
                       cy + px(10)};
      DrawTextW(target, marker.label.c_str(), -1, &label_rc,
                DT_LEFT | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
  }
  SelectObject(target, old_brush);
  SelectObject(target, old_pen);
  DeleteObject(pen);
  RestoreDC(target, -1);
}

void VideoView::paintTo(HDC target, const RECT& paint) {
  RECT client;
  GetClientRect(hwnd_, &client);
  const int width = client.right - client.left;
  const int height = client.bottom - client.top;
  if (width <= 0 || height <= 0) return;
  if (paint.right <= paint.left || paint.bottom <= paint.top) return;
  if (!ensureBuffer(width, height)) return;
  if (!buffer_valid_) {
    renderBase(buffer_dc_, client);
    buffer_valid_ = true;
  }
  BitBlt(target, paint.left, paint.top, paint.right - paint.left,
         paint.bottom - paint.top, buffer_dc_, paint.left, paint.top, SRCCOPY);
  drawProbeOverlay(target);
  drawZoomLabel(target, client);
}

void VideoView::drawZoomLabel(HDC target, const RECT& client) {
  if (image_.width <= 0 || image_.height <= 0) return;
  if (client.right - client.left < px(160) ||
      client.bottom - client.top < px(40))
    return;
  const double fit = fitScale(client);
  const double scale = zoom_scale_ > 0.0 ? zoom_scale_ : fit;
  if (scale <= 0.0) return;
  wchar_t text[32];
  swprintf(text, 32, L"%d%%", static_cast<int>(scale * 100.0 + 0.5));
  SelectObject(target, uiFont());
  SetBkMode(target, OPAQUE);
  SetBkColor(target, RGB(0, 0, 0));
  SetTextColor(target, RGB(210, 210, 210));
  RECT rc = {client.right - px(80), client.bottom - px(22),
             client.right - px(4), client.bottom - px(2)};
  DrawTextW(target, text, -1, &rc, DT_RIGHT | DT_SINGLELINE | DT_NOPREFIX);
}

POINT VideoView::probeAnchor(const Probe& probe) const {
  POINT point = {};
  if (!probe.valid || image_.width <= 0 || image_.height <= 0) return point;
  const int draw_w = image_rect_.right - image_rect_.left;
  const int draw_h = image_rect_.bottom - image_rect_.top;
  if (draw_w <= 0 || draw_h <= 0) return point;
  const int x0 = image_rect_.left + probe.x * draw_w / image_.width;
  const int x1 = image_rect_.left + (probe.x + 1) * draw_w / image_.width;
  const int y0 = image_rect_.top + probe.y * draw_h / image_.height;
  const int y1 = image_rect_.top + (probe.y + 1) * draw_h / image_.height;
  point.x = (x0 + std::max(x0 + 1, x1)) / 2;
  point.y = (y0 + std::max(y0 + 1, y1)) / 2;
  return point;
}

RECT VideoView::magnifierRect(const RECT& client) const {
  RECT rect = {};
  if (!magnifier_ || !probe_.valid || image_.bgra.empty()) return rect;
  const int width = px(144);
  const int height = px(96);
  const int margin = px(8);
  if (client.right - client.left < width + 2 * margin ||
      client.bottom - client.top < height + 2 * margin)
    return rect;
  rect.right = client.right - margin;
  rect.left = rect.right - width;
  rect.top = client.top + margin;
  rect.bottom = rect.top + height;
  return rect;
}

void VideoView::drawMagnifier(HDC target, const RECT& client) {
  const RECT rect = magnifierRect(client);
  if (rect.right <= rect.left) return;
  const int patch_w = 24;
  const int patch_h = 16;
  const int half_w = patch_w / 2;
  const int half_h = patch_h / 2;
  std::vector<uint8_t> patch(static_cast<size_t>(patch_w) * patch_h * 4);
  const int shift = image_.bit_depth > 8 ? image_.bit_depth - 8 : 0;
  for (int py = 0; py < patch_h; py++) {
    const int sy =
        std::min(std::max(probe_.y - half_h + py, 0), image_.height - 1);
    for (int px = 0; px < patch_w; px++) {
      const int sx =
          std::min(std::max(probe_.x - half_w + px, 0), image_.width - 1);
      uint8_t v0 = 0, v1 = 0, v2 = 0;
      if (component_ == 0) {
        const size_t at = (static_cast<size_t>(sy) * image_.width + sx) * 4;
        if (at + 3 < image_.bgra.size()) {
          v0 = image_.bgra[at + 0];
          v1 = image_.bgra[at + 1];
          v2 = image_.bgra[at + 2];
        }
      } else {
        const int plane = component_ - 1;
        const int cx =
            plane == 0 ? sx : (image_.chroma_format == 3 ? sx : sx / 2);
        const int cy =
            plane == 0 ? sy : (image_.chroma_format == 1 ? sy / 2 : sy);
        int value = samplePlane(plane, cx, cy) >> shift;
        value = std::min(std::max(value, 0), 255);
        v0 = v1 = v2 = static_cast<uint8_t>(value);
      }
      const size_t at = (static_cast<size_t>(py) * patch_w + px) * 4;
      patch[at + 0] = v0;
      patch[at + 1] = v1;
      patch[at + 2] = v2;
      patch[at + 3] = 255;
    }
  }
  BITMAPINFO info = {};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = patch_w;
  info.bmiHeader.biHeight = -patch_h;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  SetStretchBltMode(target, COLORONCOLOR);
  StretchDIBits(target, rect.left, rect.top, rect.right - rect.left,
                rect.bottom - rect.top, 0, 0, patch_w, patch_h, patch.data(),
                &info, DIB_RGB_COLORS, SRCCOPY);

  HPEN border = CreatePen(PS_SOLID, 1, RGB(230, 230, 230));
  HGDIOBJ old = SelectObject(target, border);
  HGDIOBJ brush = SelectObject(target, GetStockObject(NULL_BRUSH));
  Rectangle(target, rect.left - 1, rect.top - 1, rect.right + 1,
            rect.bottom + 1);
  SelectObject(target, brush);
  const int cell_w = (rect.right - rect.left) / patch_w;
  const int cell_h = (rect.bottom - rect.top) / patch_h;
  const int mx = rect.left + half_w * cell_w;
  const int my = rect.top + half_h * cell_h;
  HPEN marker = CreatePen(PS_SOLID, 1, RGB(255, 255, 0));
  SelectObject(target, marker);
  Rectangle(target, mx, my, mx + cell_w + 1, my + cell_h + 1);
  SelectObject(target, old);
  DeleteObject(marker);
  DeleteObject(border);

  wchar_t caption[32];
  swprintf(caption, 32, L"%dx", cell_w);
  SelectObject(target, uiFont());
  SetBkMode(target, OPAQUE);
  SetBkColor(target, RGB(0, 0, 0));
  SetTextColor(target, RGB(220, 220, 220));
  RECT cap = {rect.left + px(4), rect.bottom - px(20), rect.right - px(4),
              rect.bottom};
  DrawTextW(target, caption, -1, &cap, DT_RIGHT | DT_SINGLELINE | DT_NOPREFIX);
}

void VideoView::drawProbeOverlay(HDC target) {
  if (!probe_.valid || image_.bgra.empty()) return;
  RECT client;
  GetClientRect(hwnd_, &client);
  if (crosshair_) {
    const POINT anchor = probeAnchor(probe_);
    SaveDC(target);
    IntersectClipRect(target, image_rect_.left, image_rect_.top,
                      image_rect_.right, image_rect_.bottom);
    HPEN shadow = CreatePen(PS_SOLID, 1, RGB(0, 0, 0));
    HPEN light = CreatePen(PS_SOLID, 1, RGB(255, 255, 0));
    HGDIOBJ old = SelectObject(target, shadow);
    MoveToEx(target, image_rect_.left, anchor.y + 1, nullptr);
    LineTo(target, image_rect_.right, anchor.y + 1);
    MoveToEx(target, anchor.x + 1, image_rect_.top, nullptr);
    LineTo(target, anchor.x + 1, image_rect_.bottom);
    SelectObject(target, light);
    MoveToEx(target, image_rect_.left, anchor.y, nullptr);
    LineTo(target, image_rect_.right, anchor.y);
    MoveToEx(target, anchor.x, image_rect_.top, nullptr);
    LineTo(target, anchor.x, image_rect_.bottom);
    const int draw_w = image_rect_.right - image_rect_.left;
    const int draw_h = image_rect_.bottom - image_rect_.top;
    int x0 = image_rect_.left + probe_.x * draw_w / image_.width;
    int x1 = image_rect_.left + (probe_.x + 1) * draw_w / image_.width;
    int y0 = image_rect_.top + probe_.y * draw_h / image_.height;
    int y1 = image_rect_.top + (probe_.y + 1) * draw_h / image_.height;
    x1 = std::max(x1, x0 + 1);
    y1 = std::max(y1, y0 + 1);
    HGDIOBJ brush = SelectObject(target, GetStockObject(NULL_BRUSH));
    Rectangle(target, x0, y0, x1 + 1, y1 + 1);
    if (snapping_) {
      const int bx0 = image_rect_.left + probe_.x * draw_w / image_.width;
      const int bx1 =
          image_rect_.left +
          std::min(probe_.x + snap_w_, image_.width) * draw_w / image_.width;
      const int by0 = image_rect_.top + probe_.y * draw_h / image_.height;
      const int by1 =
          image_rect_.top +
          std::min(probe_.y + snap_h_, image_.height) * draw_h / image_.height;
      HPEN block_pen = CreatePen(PS_DOT, 1, RGB(90, 230, 255));
      SelectObject(target, block_pen);
      Rectangle(target, bx0, by0, bx1 + 1, by1 + 1);
      DeleteObject(block_pen);
    }
    SelectObject(target, brush);
    SelectObject(target, old);
    DeleteObject(shadow);
    DeleteObject(light);
    RestoreDC(target, -1);
  }
  drawMagnifier(target, client);
  const RECT probe = probeRect();
  if (probe.right <= probe.left) return;
  wchar_t text[256];
  swprintf(text, 256, L"X %d  Y %d    Y %d  Cb %d  Cr %d    R %d  G %d  B %d",
           probe_.x, probe_.y, probe_.y_value, probe_.cb, probe_.cr, probe_.r,
           probe_.g, probe_.b);
  SelectObject(target, uiFont());
  SetBkMode(target, OPAQUE);
  SetBkColor(target, RGB(0, 0, 0));
  SetTextColor(target, RGB(255, 255, 0));
  RECT text_rc = probe;
  DrawTextW(target, text, -1, &text_rc, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
}

LRESULT VideoView::handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
  switch (msg) {
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(hwnd, &ps);
      paintTo(dc, ps.rcPaint);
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
      const int mx = static_cast<short>(LOWORD(lparam));
      const int my = static_cast<short>(HIWORD(lparam));
      last_mouse_x_ = mx;
      last_mouse_y_ = my;
      RECT client;
      GetClientRect(hwnd, &client);
      if (dragging_) {
        pan_x_ += mx - drag_x_;
        pan_y_ += my - drag_y_;
        drag_x_ = mx;
        drag_y_ = my;
        clampPan(client);
        buffer_valid_ = false;
        updateProbe(mx, my);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      const Probe before = probe_;
      const POINT before_anchor = probeAnchor(before);
      const RECT before_loupe = magnifierRect(client);
      updateProbe(mx, my);
      const POINT after_anchor = probeAnchor(probe_);
      const RECT after_loupe = magnifierRect(client);
      const bool same =
          before.valid == probe_.valid &&
          (!probe_.valid ||
           (before.x == probe_.x && before.y == probe_.y &&
            before.y_value == probe_.y_value && before.cb == probe_.cb &&
            before.cr == probe_.cr && before.r == probe_.r &&
            before.g == probe_.g && before.b == probe_.b));
      if (!same) {
        if (crosshair_) {
          auto invalidate_bands = [&](const POINT& point) {
            RECT horizontal = {image_rect_.left, point.y - px(2),
                               image_rect_.right, point.y + px(3)};
            RECT vertical = {point.x - px(2), image_rect_.top, point.x + px(3),
                             image_rect_.bottom};
            if (horizontal.right > horizontal.left &&
                horizontal.bottom > horizontal.top)
              InvalidateRect(hwnd, &horizontal, FALSE);
            if (vertical.right > vertical.left &&
                vertical.bottom > vertical.top)
              InvalidateRect(hwnd, &vertical, FALSE);
          };
          if (before.valid) invalidate_bands(before_anchor);
          if (probe_.valid) invalidate_bands(after_anchor);
        }
        RECT strip = probeRect();
        if (strip.right > strip.left) InvalidateRect(hwnd, &strip, FALSE);
        if (before_loupe.right > before_loupe.left)
          InvalidateRect(hwnd, &before_loupe, FALSE);
        if (after_loupe.right > after_loupe.left &&
            !EqualRect(&before_loupe, &after_loupe))
          InvalidateRect(hwnd, &after_loupe, FALSE);
      }
      return 0;
    }
    case WM_MOUSELEAVE: {
      tracking_ = false;
      RECT client;
      GetClientRect(hwnd, &client);
      const Probe old = probe_;
      const POINT anchor = probeAnchor(old);
      const RECT loupe = magnifierRect(client);
      const RECT strip = probeRect();
      probe_ = Probe();
      last_mouse_x_ = -1;
      last_mouse_y_ = -1;
      if (old.valid && crosshair_) {
        RECT horizontal = {image_rect_.left, anchor.y - px(2),
                           image_rect_.right, anchor.y + px(3)};
        RECT vertical = {anchor.x - px(2), image_rect_.top, anchor.x + px(3),
                         image_rect_.bottom};
        if (horizontal.right > horizontal.left)
          InvalidateRect(hwnd, &horizontal, FALSE);
        if (vertical.bottom > vertical.top)
          InvalidateRect(hwnd, &vertical, FALSE);
      }
      if (strip.right > strip.left) InvalidateRect(hwnd, &strip, FALSE);
      if (loupe.right > loupe.left) InvalidateRect(hwnd, &loupe, FALSE);
      return 0;
    }
    case WM_LBUTTONDOWN:
      SetFocus(hwnd);
      if (!image_.bgra.empty() && zoom_scale_ > 0.0) {
        dragging_ = true;
        drag_x_ = static_cast<short>(LOWORD(lparam));
        drag_y_ = static_cast<short>(HIWORD(lparam));
        SetCapture(hwnd);
        SetCursor(LoadCursorW(nullptr, IDC_SIZEALL));
      }
      return 0;
    case WM_LBUTTONUP:
      if (dragging_) {
        dragging_ = false;
        ReleaseCapture();
        refreshProbe();
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_LBUTTONDBLCLK:
      PostMessageW(GetParent(hwnd), WM_APP_VIDEO_TOGGLE_FULLSCREEN, 0, 0);
      return 0;
    case WM_RBUTTONUP: {
      const int x = static_cast<short>(LOWORD(lparam));
      const int y = static_cast<short>(HIWORD(lparam));
      SetFocus(hwnd);
      if (updateProbe(x, y))
        PostMessageW(GetParent(hwnd), WM_APP_VIDEO_ADD_MARKER, 0, 0);
      return 0;
    }
    case WM_CHAR:
      if (wparam == 3) {  // Ctrl+C (WM_CHAR delivers the control code)
        std::wstring text = probeText();
        const std::wstring marks = markerText();
        if (!marks.empty()) text += L"\r\n" + marks;
        if (!text.empty() && OpenClipboard(hwnd)) {
          EmptyClipboard();
          const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
          HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, bytes);
          if (data) {
            void* target = GlobalLock(data);
            if (target) {
              memcpy(target, text.c_str(), bytes);
              GlobalUnlock(data);
              SetClipboardData(CF_UNICODETEXT, data);
            }
          }
          CloseClipboard();
        }
        return 0;
      }
      break;
    case WM_CAPTURECHANGED:
      dragging_ = false;
      return 0;
    case WM_MOUSEWHEEL: {
      POINTS screen = MAKEPOINTS(lparam);
      POINT point = {screen.x, screen.y};
      ScreenToClient(hwnd, &point);
      const int notches = GET_WHEEL_DELTA_WPARAM(wparam) / WHEEL_DELTA;
      if (notches != 0) zoomAt(std::pow(1.25, notches), point.x, point.y);
      return 0;
    }
    case WM_KEYDOWN:
      if (wparam == VK_ESCAPE) {
        PostMessageW(GetParent(hwnd), WM_APP_VIDEO_ESCAPE, 0, 0);
        return 0;
      }
      if (wparam == VK_ADD || wparam == VK_OEM_PLUS) {
        zoomIn();
        return 0;
      }
      if (wparam == VK_SUBTRACT || wparam == VK_OEM_MINUS) {
        zoomOut();
        return 0;
      }
      if (wparam == '0') {
        zoomFit();
        return 0;
      }
      if (wparam == '1') {
        zoomActual();
        return 0;
      }
      break;
    case WM_SETCURSOR:
      if (LOWORD(lparam) == HTCLIENT) {
        SetCursor(LoadCursorW(nullptr, dragging_ ? IDC_SIZEALL : IDC_ARROW));
        return TRUE;
      }
      break;
    case WM_SIZE: {
      RECT client;
      GetClientRect(hwnd, &client);
      clampPan(client);
      buffer_valid_ = false;
      refreshProbe();
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_NCDESTROY:
      releaseBuffer();
      break;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

}  // namespace ui
