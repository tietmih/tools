#include "ui/chart_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwchar>

#include "ui/frame_list.h"
#include "ui/lang.h"
#include "ui/ui_util.h"

namespace ui {

using namespace bs;

namespace {
const wchar_t kClassName[] = L"BsChartView";

struct Plot {
  int left;
  int right;
  int top;
  int bottom;
};
}  // namespace

void ChartView::create(HWND parent, HINSTANCE inst, int id) {
  parent_ = parent;
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
  wc.lpfnWndProc = &ChartView::wndProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(
      GetStockObject(WHITE_BRUSH));  // repainted in WM_PAINT
  wc.lpszClassName = kClassName;
  RegisterClassExW(&wc);
  hwnd_ = CreateWindowExW(
      WS_EX_CLIENTEDGE, kClassName, L"", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0,
      parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, this);
}

LRESULT CALLBACK ChartView::wndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                    LPARAM lparam) {
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                      reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    return TRUE;
  }
  auto* self =
      reinterpret_cast<ChartView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (self) return self->handle(hwnd, msg, wparam, lparam);
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

void ChartView::setStream(const Stream* stream) {
  stream_ = stream;
  selected_ = -1;
  anomaly_cache_ = AnomalyStats();
  anomaly_mode_ = -1;
  view_first_ = 0;
  view_span_ = 0;
  hover_frame_ = -1;
  dragging_ = false;
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void ChartView::setSelected(int frame_index) {
  selected_ = frame_index;
  ensureSelectedVisible();
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void ChartView::resetZoom() {
  view_first_ = 0;
  view_span_ = 0;
  hover_frame_ = -1;
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void ChartView::setAnomalyMarkers(bool on) {
  if (anomalies_ == on) return;
  anomalies_ = on;
  anomaly_mode_ = -1;
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void ChartView::ensureAnomalies() const {
  const int mode_id = static_cast<int>(mode_);
  if (anomaly_cache_.valid && anomaly_mode_ == mode_id) return;
  anomaly_cache_ = AnomalyStats();
  anomaly_mode_ = mode_id;
  if (!stream_ || stream_->frames().empty()) return;
  const auto& frames = stream_->frames();
  const bool bits = mode_ == ChartMode::Bits;
  std::vector<double> values(frames.size());
  double sum = 0.0;
  for (size_t i = 0; i < frames.size(); i++) {
    values[i] = bits ? static_cast<double>(frames[i].bits.total)
                     : static_cast<double>(frames[i].byte_size);
    sum += values[i];
  }
  const double mean = sum / static_cast<double>(frames.size());
  double variance = 0.0;
  for (double value : values) {
    const double delta = value - mean;
    variance += delta * delta;
  }
  const double sigma = std::sqrt(variance / static_cast<double>(frames.size()));
  anomaly_cache_.mean = mean;
  anomaly_cache_.sigma = sigma;
  anomaly_cache_.flags.assign(frames.size(), 0);
  for (size_t i = 0; i < frames.size(); i++) {
    uint8_t flags = 0;
    if (sigma > 0.0 && values[i] > mean + 2.0 * sigma) flags |= 1;
    if (sigma > 0.0 && mean - 2.0 * sigma > 0.0 &&
        values[i] < mean - 2.0 * sigma)
      flags |= 2;
    const FrameInfo& frame = frames[i];
    if ((frame.idr || frame.irap || frame.picture_type == 'I') &&
        values[i] > mean * 2.0)
      flags |= 4;
    anomaly_cache_.flags[i] = flags;
    if (flags & 1) anomaly_cache_.spikes++;
    if (flags & 2) anomaly_cache_.dips++;
    if (flags & 4) anomaly_cache_.large_i++;
  }
  anomaly_cache_.valid = true;
}

int ChartView::viewFirst() const {
  if (!stream_ || stream_->frames().empty()) return 0;
  const int count = static_cast<int>(stream_->frames().size());
  if (view_span_ <= 0) return 0;
  return std::min(std::max(view_first_, 0), count - 1);
}

int ChartView::viewSpan() const {
  const int count = stream_ ? static_cast<int>(stream_->frames().size()) : 0;
  if (count <= 0 || view_span_ <= 0) return count;
  return std::min(view_span_, count - viewFirst());
}

void ChartView::setView(int first, int span) {
  const int count = stream_ ? static_cast<int>(stream_->frames().size()) : 0;
  if (count <= 0 || span <= 0 || span >= count) {
    view_first_ = 0;
    view_span_ = 0;
    return;
  }
  span = std::max(span, std::min(count, 8));
  span = std::min(span, count);
  first = std::min(std::max(first, 0), count - span);
  view_first_ = first;
  view_span_ = span;
}

int ChartView::frameAtX(int x, int left, int width) const {
  if (!stream_ || stream_->frames().empty() || width <= 0) return -1;
  const int rel = std::min(std::max(x - left, 0), width - 1);
  const int span = viewSpan();
  int frame = viewFirst() +
              static_cast<int>(static_cast<long long>(rel) * span / width);
  const int count = static_cast<int>(stream_->frames().size());
  return std::min(std::max(frame, 0), count - 1);
}

int ChartView::xForFrame(int frame, int left, int width) const {
  if (width <= 0) return left;
  const int span = viewSpan();
  if (span <= 0) return left;
  const int rel = static_cast<int>(static_cast<long long>(frame - viewFirst()) *
                                   width / span);
  return left + std::min(std::max(rel, 0), width - 1);
}

void ChartView::ensureSelectedVisible() {
  if (!stream_ || stream_->frames().empty() || selected_ < 0 || view_span_ <= 0)
    return;
  const int first = viewFirst();
  const int span = viewSpan();
  if (selected_ < first) {
    setView(selected_ - span / 4, span);
  } else if (selected_ >= first + span) {
    setView(selected_ - span * 3 / 4, span);
  }
}

void ChartView::drawAnomalyOverlay(HDC dc, const RECT& rc, bool bits,
                                   int max_value, int plot_left, int plot_right,
                                   int plot_top, int plot_bottom) const {
  (void)rc;
  (void)bits;
  if (!anomalies_) return;
  ensureAnomalies();
  if (!anomaly_cache_.valid || max_value <= 0) return;
  const int height = plot_bottom - plot_top;
  if (height <= 0) return;
  HPEN high_pen = CreatePen(PS_DASH, 1, theme().anomaly_high);
  HPEN low_pen = CreatePen(PS_DASH, 1, theme().anomaly_dip);
  HGDIOBJ old_pen = SelectObject(dc, high_pen);
  const double high = anomaly_cache_.mean + 2.0 * anomaly_cache_.sigma;
  const double low = anomaly_cache_.mean - 2.0 * anomaly_cache_.sigma;
  if (high > 0.0 && high <= max_value) {
    const int y = plot_bottom - static_cast<int>(high / max_value * height);
    MoveToEx(dc, plot_left, y, nullptr);
    LineTo(dc, plot_right, y);
  }
  if (low > 0.0 && low <= max_value) {
    SelectObject(dc, low_pen);
    const int y = plot_bottom - static_cast<int>(low / max_value * height);
    MoveToEx(dc, plot_left, y, nullptr);
    LineTo(dc, plot_right, y);
  }
  SelectObject(dc, old_pen);
  DeleteObject(high_pen);
  DeleteObject(low_pen);
  const int first = viewFirst();
  const int span = viewSpan();
  const int width = plot_right - plot_left;
  for (int i = first;
       i < first + span && i < static_cast<int>(anomaly_cache_.flags.size());
       i++) {
    const uint8_t flags = anomaly_cache_.flags[static_cast<size_t>(i)];
    if (flags == 0) continue;
    const int x = xForFrame(i, plot_left, width);
    COLORREF color = (flags & 1)   ? theme().anomaly_high
                     : (flags & 4) ? theme().anomaly_i
                                   : theme().anomaly_dip;
    HBRUSH brush = CreateSolidBrush(color);
    RECT mark = {x - 1, plot_top, x + 2, plot_top + px(4)};
    FillRect(dc, &mark, brush);
    DeleteObject(brush);
  }
}

void ChartView::zoomAt(int x, int notches, const RECT& rc) {
  if (!stream_ || stream_->frames().empty() || notches == 0) return;
  const int count = static_cast<int>(stream_->frames().size());
  const Plot plot = {px(10), rc.right - px(10), px(34), rc.bottom - px(22)};
  const int width = plot.right - plot.left;
  if (width <= 0) return;
  const int old_span = viewSpan();
  const double factor = std::pow(1.25, notches);
  int new_span = static_cast<int>(std::lround(old_span / factor));
  new_span = std::max(new_span, std::min(count, 8));
  new_span = std::min(new_span, count);
  if (new_span >= count) {
    view_first_ = 0;
    view_span_ = 0;
  } else {
    const int anchor_x = std::min(std::max(x - plot.left, 0), width - 1);
    const double fraction = static_cast<double>(anchor_x) / width;
    const double anchor_frame = viewFirst() + fraction * old_span;
    const int new_first =
        static_cast<int>(std::lround(anchor_frame - fraction * new_span));
    setView(new_first, new_span);
  }
  hover_frame_ = frameAtX(x, plot.left, width);
  hover_x_ = x;
  hover_y_ = plot.bottom;
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void ChartView::setQuality(const std::vector<bs::QualitySample>* samples) {
  quality_ = samples;
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void ChartView::setBitWindow(int seconds) {
  bit_window_sec_ = std::max(1, seconds);
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void ChartView::setMode(ChartMode mode) {
  mode_ = mode;
  anomaly_mode_ = -1;
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void ChartView::invalidate() {
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void ChartView::onClick(HWND hwnd, int x, int y) {
  if (!stream_ || stream_->frames().empty()) return;
  RECT rc;
  GetClientRect(hwnd, &rc);
  Plot plot = {px(10), rc.right - px(10), px(30), rc.bottom - px(22)};
  const int width = plot.right - plot.left;
  if (width <= 0 || x < plot.left || x >= plot.right) return;
  const int frame = frameAtX(x, plot.left, width);
  if (frame < 0) return;
  hover_frame_ = frame;
  hover_x_ = x;
  hover_y_ = y;
  InvalidateRect(hwnd, nullptr, FALSE);
  SendMessageW(parent_, WM_APP_FRAME_FROM_CHART, static_cast<WPARAM>(frame), 0);
}

void ChartView::paintTo(HDC target, const RECT& rc) {
  // PrintWindow/WM_PRINTCLIENT may hand us a DC without a usable bitmap
  // (BITSPIXEL == 0). Fall back to drawing directly on the target DC.
  HDC memdc = CreateCompatibleDC(target);
  HBITMAP bitmap =
      memdc ? CreateCompatibleBitmap(target, std::max(1, (int)rc.right),
                                     std::max(1, (int)rc.bottom))
            : nullptr;
  bool buffered = memdc && bitmap;
  HDC dc = buffered ? memdc : target;
  HGDIOBJ old_bmp = buffered ? SelectObject(dc, bitmap) : nullptr;
  if (memdc && !buffered) DeleteDC(memdc);
  auto finish = [&]() {
    if (!buffered) return;
    BitBlt(target, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_bmp);
    DeleteObject(bitmap);
    DeleteDC(dc);
  };
  {
    HBRUSH bg_brush = CreateSolidBrush(theme().window);
    FillRect(dc, &rc, bg_brush);
    DeleteObject(bg_brush);
  }
  SetBkMode(dc, TRANSPARENT);

  if (!stream_ || stream_->frames().empty()) {
    SelectObject(dc, uiFont());
    SetTextColor(dc, theme().text_faint);
    RECT text_rc = rc;
    DrawTextW(dc,
              tr(L"Open an H.264/H.265 Annex B elementary stream",
                 L"打开 H.264/H.265 码流"),
              -1, &text_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    finish();
    return;
  }
  const auto& frames = stream_->frames();

  Plot plot = {px(10), rc.right - px(10), px(34), rc.bottom - px(22)};
  if (mode_ == ChartMode::Bits) {
    paintBits(dc, rc);
    drawHoverOverlay(dc, rc);
    drawTooltip(dc, rc);
    finish();
    return;
  }
  if (mode_ == ChartMode::Cpb) {
    paintCpb(dc, rc);
    drawHoverOverlay(dc, rc);
    drawTooltip(dc, rc);
    finish();
    return;
  }
  if (mode_ == ChartMode::Quality) {
    paintQuality(dc, rc);
    drawHoverOverlay(dc, rc);
    drawTooltip(dc, rc);
    finish();
    return;
  }
  int width = plot.right - plot.left;
  int height = plot.bottom - plot.top;
  if (width <= 4 || height <= 4) {
    finish();
    return;
  }

  size_t count = frames.size();
  const int visible_first = viewFirst();
  const int visible_span = viewSpan();
  size_t max_size = 1;
  for (int i = visible_first; i < visible_first + visible_span; i++)
    max_size = std::max(max_size, frames[static_cast<size_t>(i)].byte_size);

  // Grid.
  HPEN grid_pen = CreatePen(PS_SOLID, 1, theme().grid);
  HGDIOBJ old_pen = SelectObject(dc, grid_pen);
  for (int i = 1; i < 4; i++) {
    int y = plot.bottom - height * i / 4;
    MoveToEx(dc, plot.left, y, nullptr);
    LineTo(dc, plot.right, y);
  }
  SelectObject(dc, old_pen);
  DeleteObject(grid_pen);

  HBRUSH brushes[7] = {
      CreateSolidBrush(theme().bar_idr),     // IDR
      CreateSolidBrush(theme().bar_i),       // I
      CreateSolidBrush(theme().bar_p),       // P
      CreateSolidBrush(theme().bar_b),       // B
      CreateSolidBrush(theme().text_faint),  // other
      CreateSolidBrush(theme().bar_cra),     // CRA
      CreateSolidBrush(theme().bar_bla),     // BLA
  };
  auto brush_index = [&](const FrameInfo& f) {
    if (f.idr) return 0;
    if (stream_->codec() == Codec::H265 && f.irap)
      return f.nal_type == 21 ? 5 : 6;
    switch (f.picture_type) {
      case 'I':
        return 1;
      case 'P':
        return 2;
      case 'B':
        return 3;
      default:
        return 4;
    }
  };

  const int strip_top = px(18);
  const int strip_h = px(10);

  const size_t visible_limit =
      static_cast<size_t>(visible_first + visible_span);
  for (int x = plot.left; x < plot.right; x++) {
    size_t first = static_cast<size_t>(visible_first) +
                   static_cast<size_t>(x - plot.left) * visible_span / width;
    size_t last = static_cast<size_t>(visible_first) +
                  static_cast<size_t>(x - plot.left + 1) * visible_span / width;
    if (last <= first) last = first + 1;
    if (last > visible_limit) last = visible_limit;
    if (last > count) last = count;
    if (first >= count) first = count - 1;

    // Aggregate very wide ranges so painting stays linear in pixels.
    size_t step = std::max<size_t>(1, (last - first) / 64);
    size_t peak = 0;
    int brush = brush_index(frames[first]);
    for (size_t i = first; i < last; i += step) {
      peak = std::max(peak, frames[i].byte_size);
      if (frames[i].idr) brush = 0;
    }
    int bar_h = static_cast<int>(static_cast<double>(peak) /
                                 static_cast<double>(max_size) * height);
    if (bar_h < 1 && peak > 0) bar_h = 1;
    RECT bar = {x, plot.bottom - bar_h, x + 1, plot.bottom};
    FillRect(dc, &bar, brushes[brush]);

    RECT strip = {x, strip_top, x + 1, strip_top + strip_h};
    FillRect(dc, &strip, brushes[brush]);
  }
  for (auto& brush : brushes) DeleteObject(brush);

  if (anomalies_)
    drawAnomalyOverlay(dc, rc, false, static_cast<int>(max_size), plot.left,
                       plot.right, plot.top, plot.bottom);

  // Selected frame marker.
  if (selected_ >= visible_first && selected_ < visible_first + visible_span) {
    int x = xForFrame(selected_, plot.left, width);
    HPEN marker = CreatePen(PS_SOLID, 2, theme().marker);
    HGDIOBJ old = SelectObject(dc, marker);
    MoveToEx(dc, x, strip_top, nullptr);
    LineTo(dc, x, plot.bottom);
    SelectObject(dc, old);
    DeleteObject(marker);
  }

  // Labels.
  SelectObject(dc, uiFont());
  SetTextColor(dc, theme().text_dim);
  std::wstring left_label =
      tr(L"frame size (bytes)    max ", L"帧大小（字节）    最大 ") +
      std::to_wstring(max_size) + tr(L" B", L" 字节");
  TextOutW(dc, plot.left, px(2), left_label.c_str(),
           static_cast<int>(left_label.size()));
  std::wstring count_label;
  if (visible_span < static_cast<int>(count)) {
    count_label = std::to_wstring(visible_first) + L"–" +
                  std::to_wstring(visible_first + visible_span - 1) + L" / " +
                  std::to_wstring(count);
  } else {
    count_label = std::to_wstring(count) + tr(L" frames", L" 帧");
  }
  SIZE sz = {};
  GetTextExtentPoint32W(dc, count_label.c_str(),
                        static_cast<int>(count_label.size()), &sz);
  TextOutW(dc, plot.right - sz.cx, px(2), count_label.c_str(),
           static_cast<int>(count_label.size()));

  double fps = stream_->fps();
  if (fps > 0.0) {
    wchar_t fps_label[64];
    swprintf(fps_label, 64, L"%.2f fps", fps);
    TextOutW(dc, plot.right - sz.cx, plot.bottom + px(4), fps_label,
             static_cast<int>(wcslen(fps_label)));
  }
  if (anomalies_) {
    ensureAnomalies();
    wchar_t footer[128];
    swprintf(
        footer, 128,
        tr(L"spikes %d  dips %d  large I %d", L"尖峰 %d  骤降 %d  I 帧过大 %d"),
        anomaly_cache_.spikes, anomaly_cache_.dips, anomaly_cache_.large_i);
    SetTextColor(dc, theme().bookmark_text);
    TextOutW(dc, plot.left, plot.bottom + px(4), footer,
             static_cast<int>(wcslen(footer)));
  }

  drawHoverOverlay(dc, rc);
  drawTooltip(dc, rc);
  finish();
}

void ChartView::paintBits(HDC dc, const RECT& rc) {
  SelectObject(dc, uiFont());
  SetBkMode(dc, TRANSPARENT);
  if (!stream_ || stream_->frames().empty()) return;
  Plot plot = {px(10), rc.right - px(10), px(34), rc.bottom - px(22)};
  int width = plot.right - plot.left;
  int height = plot.bottom - plot.top;
  if (width <= 4 || height <= 4) return;
  const auto& frames = stream_->frames();
  const int visible_first = viewFirst();
  const int visible_span = viewSpan();
  const size_t visible_limit =
      static_cast<size_t>(visible_first + visible_span);
  uint64_t max_total = 1;
  for (int i = visible_first; i < visible_first + visible_span; i++)
    max_total = std::max(max_total, frames[static_cast<size_t>(i)].bits.total);
  const size_t count = frames.size();
  const COLORREF colors[6] = {RGB(110, 150, 210), RGB(210, 130, 60),
                              RGB(90, 170, 110),  RGB(150, 100, 190),
                              RGB(150, 150, 150), RGB(200, 80, 80)};
  for (int x = plot.left; x < plot.right; x++) {
    size_t first = static_cast<size_t>(visible_first) +
                   static_cast<size_t>(x - plot.left) * visible_span / width;
    size_t last = static_cast<size_t>(visible_first) +
                  static_cast<size_t>(x - plot.left + 1) * visible_span / width;
    if (last <= first) last = first + 1;
    if (last > visible_limit) last = visible_limit;
    if (last > count) last = count;
    if (first >= count) first = count - 1;
    uint64_t values[6] = {};
    for (size_t i = first; i < last; i++) {
      values[0] += frames[i].bits.parameter_sets;
      values[1] += frames[i].bits.sei;
      values[2] += frames[i].bits.slice_headers;
      values[3] += frames[i].bits.slice_payload;
      values[4] += frames[i].bits.filler;
      values[5] += frames[i].bits.other;
    }
    int bottom = plot.bottom;
    for (int c = 0; c < 6; c++) {
      if (values[c] == 0) continue;
      int h =
          static_cast<int>(static_cast<double>(values[c]) / max_total * height);
      if (h < 1) h = 1;
      RECT bar = {x, std::max(plot.top, bottom - h), x + 1, bottom};
      HBRUSH brush = CreateSolidBrush(colors[c]);
      FillRect(dc, &bar, brush);
      DeleteObject(brush);
      bottom = bar.top;
    }
  }
  if (anomalies_)
    drawAnomalyOverlay(dc, rc, true, static_cast<int>(max_total), plot.left,
                       plot.right, plot.top, plot.bottom);

  SetTextColor(dc, theme().text_dim);
  std::wstring title = tr(L"bit allocation (bits)", L"比特分配（bit）");
  TextOutW(dc, plot.left, px(2), title.c_str(), static_cast<int>(title.size()));
  double fps = stream_->fps();
  if (!(fps > 0.0)) fps = 25.0;
  int window = std::max(1, static_cast<int>(fps * bit_window_sec_ + 0.5));
  int end = std::min(static_cast<int>(count), std::max(0, selected_) + 1);
  int start = std::max(0, end - window);
  double rate = stream_->windowBitrate(start, end);
  wchar_t footer[256];
  swprintf(footer, 256, L"window %.2f s  %.0f b/s",
           static_cast<double>(end - start) / fps, rate);
  if (anomalies_) {
    ensureAnomalies();
    const size_t used = wcslen(footer);
    swprintf(footer + used, 256 - used,
             tr(L"   spikes %d  dips %d  large I %d",
                L"   尖峰 %d  骤降 %d  I 帧过大 %d"),
             anomaly_cache_.spikes, anomaly_cache_.dips,
             anomaly_cache_.large_i);
  }
  TextOutW(dc, plot.left, plot.bottom + px(4), footer,
           static_cast<int>(wcslen(footer)));
}

void ChartView::paintQuality(HDC dc, const RECT& rc) {
  SelectObject(dc, uiFont());
  SetBkMode(dc, TRANSPARENT);
  Plot plot = {px(10), rc.right - px(10), px(34), rc.bottom - px(22)};
  int width = plot.right - plot.left;
  int height = plot.bottom - plot.top;
  if (width <= 4 || height <= 4) return;
  if (!quality_) {
    SetTextColor(dc, theme().text_faint);
    RECT text_rc = rc;
    DrawTextW(dc, tr(L"No reference YUV loaded", L"未加载参考 YUV"), -1,
              &text_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    return;
  }
  const auto& samples = *quality_;
  if (samples.empty()) return;
  const double kFloor = 20.0;
  const double kCeiling = 60.0;
  HPEN grid_pen = CreatePen(PS_SOLID, 1, theme().grid);
  HGDIOBJ old_pen = SelectObject(dc, grid_pen);
  for (double level = kFloor; level <= kCeiling; level += 10.0) {
    const int y = plot.bottom - static_cast<int>((level - kFloor) /
                                                 (kCeiling - kFloor) * height);
    MoveToEx(dc, plot.left, y, nullptr);
    LineTo(dc, plot.right, y);
    wchar_t label[16];
    swprintf(label, 16, L"%.0f", level);
    SetTextColor(dc, theme().text_faint);
    TextOutW(dc, plot.left, y - px(7), label, static_cast<int>(wcslen(label)));
  }
  SelectObject(dc, old_pen);
  DeleteObject(grid_pen);

  const size_t count = samples.size();
  const int total = static_cast<int>(count);
  const int visible_first = std::min(viewFirst(), total - 1);
  const int visible_span = std::min(viewSpan(), total - visible_first);
  const size_t visible_limit =
      static_cast<size_t>(visible_first + visible_span);
  HBRUSH bar_brush = CreateSolidBrush(theme().bar_p);
  HBRUSH ssim_brush = CreateSolidBrush(RGB(90, 170, 110));
  HPEN ssim_pen = CreatePen(PS_SOLID, 1, RGB(46, 148, 88));
  HGDIOBJ old = SelectObject(dc, ssim_pen);
  bool started = false;
  for (int x = plot.left; x < plot.right; x++) {
    size_t first = static_cast<size_t>(visible_first) +
                   static_cast<size_t>(x - plot.left) * visible_span / width;
    size_t last = static_cast<size_t>(visible_first) +
                  static_cast<size_t>(x - plot.left + 1) * visible_span / width;
    if (last <= first) last = first + 1;
    if (last > visible_limit) last = visible_limit;
    if (last > count) last = count;
    if (first >= count) first = count - 1;
    if (!samples[first].valid) continue;
    const double psnr = samples[first].psnr_avg;
    const double clamped = std::max(kFloor, std::min(kCeiling, psnr));
    const int top =
        plot.bottom -
        static_cast<int>((clamped - kFloor) / (kCeiling - kFloor) * height);
    RECT bar = {x, top, x + 1, plot.bottom};
    FillRect(dc, &bar, bar_brush);
    const int ssim_y =
        plot.bottom -
        static_cast<int>(std::max(0.0, std::min(1.0, samples[first].ssim)) *
                         height);
    if (!started) {
      MoveToEx(dc, x, ssim_y, nullptr);
      started = true;
    } else {
      LineTo(dc, x, ssim_y);
    }
  }
  SelectObject(dc, old);
  DeleteObject(ssim_pen);
  DeleteObject(bar_brush);
  DeleteObject(ssim_brush);

  if (selected_ >= visible_first && selected_ < visible_first + visible_span) {
    int x = xForFrame(selected_, plot.left, width);
    HPEN marker = CreatePen(PS_SOLID, 2, theme().marker);
    HGDIOBJ previous = SelectObject(dc, marker);
    MoveToEx(dc, x, plot.top, nullptr);
    LineTo(dc, x, plot.bottom);
    SelectObject(dc, previous);
    DeleteObject(marker);
  }

  SetTextColor(dc, theme().text_dim);
  std::wstring title = tr(L"PSNR (dB) / SSIM", L"PSNR (dB) / SSIM");
  TextOutW(dc, plot.left, px(2), title.c_str(), static_cast<int>(title.size()));
  std::wstring right =
      tr(L"blue: PSNR avg   green: SSIM", L"蓝：PSNR 平均  绿：SSIM");
  SIZE sz = {};
  GetTextExtentPoint32W(dc, right.c_str(), static_cast<int>(right.size()), &sz);
  TextOutW(dc, plot.right - sz.cx, px(2), right.c_str(),
           static_cast<int>(right.size()));
}

void ChartView::paintCpb(HDC dc, const RECT& rc) {
  SelectObject(dc, uiFont());
  SetBkMode(dc, TRANSPARENT);
  const CpbModelResult& model = stream_->cpbModel();
  Plot plot = {px(10), rc.right - px(10), px(34), rc.bottom - px(22)};
  int width = plot.right - plot.left;
  int height = plot.bottom - plot.top;
  if (width <= 4 || height <= 4) return;

  if (!model.valid || model.samples.empty()) {
    SetTextColor(dc, theme().text_faint);
    std::wstring message =
        model.error.empty()
            ? tr(L"No HRD parameters in the active SPS",
                 L"当前 SPS 没有 HRD 参数")
            : std::wstring(model.error.begin(), model.error.end());
    RECT text_rc = rc;
    DrawTextW(dc, message.c_str(), -1, &text_rc,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    return;
  }

  HPEN grid_pen = CreatePen(PS_SOLID, 1, theme().grid);
  HGDIOBJ old_pen = SelectObject(dc, grid_pen);
  for (int i = 0; i <= 4; i++) {
    int y = plot.bottom - height * i / 4;
    MoveToEx(dc, plot.left, y, nullptr);
    LineTo(dc, plot.right, y);
  }
  HPEN full_pen = CreatePen(PS_DASH, 1, theme().text_faint);
  SelectObject(dc, full_pen);
  MoveToEx(dc, plot.left, plot.top, nullptr);
  LineTo(dc, plot.right, plot.top);
  SelectObject(dc, old_pen);
  DeleteObject(full_pen);
  DeleteObject(grid_pen);

  HBRUSH bar_brush = CreateSolidBrush(theme().bar_p);
  HBRUSH under_brush = CreateSolidBrush(theme().bar_idr);
  const size_t count = model.samples.size();
  const int total = static_cast<int>(count);
  const int visible_first = std::min(viewFirst(), total - 1);
  const int visible_span = std::min(viewSpan(), total - visible_first);
  const size_t visible_limit =
      static_cast<size_t>(visible_first + visible_span);
  for (int x = plot.left; x < plot.right; x++) {
    size_t first = static_cast<size_t>(visible_first) +
                   static_cast<size_t>(x - plot.left) * visible_span / width;
    size_t last = static_cast<size_t>(visible_first) +
                  static_cast<size_t>(x - plot.left + 1) * visible_span / width;
    if (last <= first) last = first + 1;
    if (last > visible_limit) last = visible_limit;
    if (last > count) last = count;
    if (first >= count) first = count - 1;
    double ratio = model.samples[first].occupancy_ratio;
    bool underflow = model.samples[first].underflow;
    bool overflow = model.samples[first].overflow;
    for (size_t i = first; i < last; i++) {
      ratio = std::min(ratio, model.samples[i].occupancy_ratio);
      underflow = underflow || model.samples[i].underflow;
      overflow = overflow || model.samples[i].overflow;
    }
    ratio = std::max(-0.05, std::min(1.0, ratio));
    int top = plot.bottom - static_cast<int>(ratio * height);
    if (top > plot.bottom) top = plot.bottom;
    RECT bar = {x, top, x + 1, plot.bottom};
    FillRect(dc, &bar, underflow ? under_brush : bar_brush);
    if (underflow) {
      RECT mark = {x, plot.bottom - 2, x + 1, plot.bottom};
      FillRect(dc, &mark, under_brush);
    }
    if (overflow) {
      RECT mark = {x, plot.top, x + 1, plot.top + 2};
      FillRect(dc, &mark, under_brush);
    }
  }
  DeleteObject(bar_brush);
  DeleteObject(under_brush);

  if (selected_ >= visible_first && selected_ < visible_first + visible_span) {
    int x = xForFrame(selected_, plot.left, width);
    HPEN marker = CreatePen(PS_SOLID, 2, theme().marker);
    HGDIOBJ old = SelectObject(dc, marker);
    MoveToEx(dc, x, plot.top, nullptr);
    LineTo(dc, x, plot.bottom);
    SelectObject(dc, old);
    DeleteObject(marker);
  }

  SetTextColor(dc, theme().text_dim);
  std::wstring title = tr(L"CPB occupancy (%)", L"CPB 占用率（%）");
  TextOutW(dc, plot.left, px(2), title.c_str(), static_cast<int>(title.size()));
  wchar_t params[128];
  swprintf(params, 128, L"%llu b/s  %llu bits",
           static_cast<unsigned long long>(model.params.bit_rate),
           static_cast<unsigned long long>(model.params.cpb_size));
  std::wstring source(model.params.source.begin(), model.params.source.end());
  std::wstring right = source + params;
  SIZE sz = {};
  GetTextExtentPoint32W(dc, right.c_str(), static_cast<int>(right.size()), &sz);
  TextOutW(dc, plot.right - sz.cx, px(2), right.c_str(),
           static_cast<int>(right.size()));
  std::wstring footer = tr(L"underflows: ", L"下溢：") +
                        std::to_wstring(model.underflow_count) + L"    " +
                        tr(L"overflows: ", L"溢出：") +
                        std::to_wstring(model.full_events);
  if (model.params.source == "estimated")
    footer += tr(L"  (estimated)", L"（估算）");
  TextOutW(dc, plot.left, plot.bottom + px(4), footer.c_str(),
           static_cast<int>(footer.size()));
}

std::vector<std::wstring> ChartView::tooltipLines(int frame) const {
  std::vector<std::wstring> lines;
  if (!stream_ || frame < 0 ||
      frame >= static_cast<int>(stream_->frames().size()))
    return lines;
  const FrameInfo& f = stream_->frames()[static_cast<size_t>(frame)];
  wchar_t text[256];
  const std::wstring type = wide(stream_->frameTypeName(f));
  swprintf(text, 256, tr(L"Frame %d  %s  POC %d", L"帧 %d  %s  POC %d"), frame,
           type.c_str(), f.poc);
  lines.emplace_back(text);
  if (f.idr)
    lines.emplace_back(L"IDR");
  else if (f.irap)
    lines.emplace_back(L"IRAP");
  if (mode_ == ChartMode::FrameSize) {
    swprintf(text, 256, tr(L"size %llu B   QP %d", L"大小 %llu B   QP %d"),
             static_cast<unsigned long long>(f.byte_size), f.qp);
    lines.emplace_back(text);
  } else if (mode_ == ChartMode::Bits) {
    swprintf(text, 256, tr(L"total %llu bits", L"总计 %llu bit"),
             static_cast<unsigned long long>(f.bits.total));
    lines.emplace_back(text);
    swprintf(text, 256, L"PS %llu  SEI %llu  hdr %llu",
             static_cast<unsigned long long>(f.bits.parameter_sets),
             static_cast<unsigned long long>(f.bits.sei),
             static_cast<unsigned long long>(f.bits.slice_headers));
    lines.emplace_back(text);
    swprintf(text, 256, L"payload %llu  filler %llu  other %llu",
             static_cast<unsigned long long>(f.bits.slice_payload),
             static_cast<unsigned long long>(f.bits.filler),
             static_cast<unsigned long long>(f.bits.other));
    lines.emplace_back(text);
  } else if (mode_ == ChartMode::Cpb) {
    const CpbModelResult& model = stream_->cpbModel();
    if (model.valid && frame < static_cast<int>(model.samples.size())) {
      const CpbSample& sample = model.samples[static_cast<size_t>(frame)];
      swprintf(text, 256, L"CPB %.1f%%", sample.occupancy_ratio * 100.0);
      lines.emplace_back(text);
      std::wstring flags;
      if (sample.underflow) flags += tr(L"underflow", L"下溢");
      if (sample.overflow)
        flags += flags.empty() ? tr(L"overflow", L"溢出")
                               : tr(L" overflow", L" 溢出");
      if (!flags.empty()) lines.emplace_back(flags);
    }
  } else if (mode_ == ChartMode::Quality) {
    if (quality_ && frame < static_cast<int>(quality_->size()) &&
        (*quality_)[static_cast<size_t>(frame)].valid) {
      const QualitySample& sample = (*quality_)[static_cast<size_t>(frame)];
      swprintf(text, 256, L"PSNR %.2f dB   SSIM %.6f", sample.psnr_avg,
               sample.ssim);
      lines.emplace_back(text);
      swprintf(text, 256, L"MSE %.2f   MSAD %.2f", sample.mse_avg,
               sample.msad_avg);
      lines.emplace_back(text);
    }
  }
  if (anomalies_ &&
      (mode_ == ChartMode::FrameSize || mode_ == ChartMode::Bits)) {
    ensureAnomalies();
    if (frame < static_cast<int>(anomaly_cache_.flags.size())) {
      const uint8_t flags = anomaly_cache_.flags[static_cast<size_t>(frame)];
      if (flags != 0) {
        std::wstring line = tr(L"anomaly:", L"异常：");
        if (flags & 1) line += L" spike";
        if (flags & 2) line += L" dip";
        if (flags & 4) line += L" large I";
        lines.push_back(line);
      }
    }
  }
  if (f.has_timing && f.time_sec >= 0.0) {
    swprintf(text, 256, tr(L"time %.3f s", L"时间 %.3f s"), f.time_sec);
    lines.emplace_back(text);
  } else if (stream_->fps() > 0.0) {
    swprintf(text, 256, tr(L"time %.3f s", L"时间 %.3f s"),
             frame / stream_->fps());
    lines.emplace_back(text);
  }
  return lines;
}

void ChartView::drawHoverOverlay(HDC dc, const RECT& rc) {
  if (!stream_ || hover_frame_ < 0 || stream_->frames().empty()) return;
  const Plot plot = {px(10), rc.right - px(10), px(34), rc.bottom - px(22)};
  const int width = plot.right - plot.left;
  if (width <= 0) return;
  const int x = xForFrame(hover_frame_, plot.left, width);
  HPEN pen = CreatePen(PS_DOT, 1, theme().text_dim);
  HGDIOBJ old = SelectObject(dc, pen);
  MoveToEx(dc, x, px(18), nullptr);
  LineTo(dc, x, plot.bottom);
  SelectObject(dc, old);
  DeleteObject(pen);
}

void ChartView::drawTooltip(HDC dc, const RECT& rc) {
  const std::vector<std::wstring> lines = tooltipLines(hover_frame_);
  if (lines.empty()) return;
  SelectObject(dc, uiFont());
  TEXTMETRICW metrics = {};
  GetTextMetricsW(dc, &metrics);
  const int pad = px(6);
  int text_w = 0;
  for (const std::wstring& line : lines) {
    SIZE size = {};
    GetTextExtentPoint32W(dc, line.c_str(), static_cast<int>(line.size()),
                          &size);
    text_w = std::max(text_w, static_cast<int>(size.cx));
  }
  const int line_h = metrics.tmHeight + px(2);
  const int client_w = static_cast<int>(rc.right - rc.left);
  const int client_h = static_cast<int>(rc.bottom - rc.top);
  const int box_w = std::min(text_w + 2 * pad, client_w - 2 * px(4));
  const int box_h = static_cast<int>(lines.size()) * line_h + 2 * pad;
  int x = hover_x_ + px(12);
  int y = hover_y_ + px(12);
  if (x + box_w > rc.right - px(4)) x = hover_x_ - box_w - px(12);
  if (y + box_h > rc.bottom - px(4)) y = hover_y_ - box_h - px(12);
  x = std::max(static_cast<int>(rc.left) + px(4),
               std::min(x, static_cast<int>(rc.right) - box_w - px(4)));
  y = std::max(static_cast<int>(rc.top) + px(4),
               std::min(y, static_cast<int>(rc.bottom) - box_h - px(4)));
  RECT box = {x, y, x + box_w, y + box_h};
  HBRUSH fill = CreateSolidBrush(theme().tooltip_bg);
  FillRect(dc, &box, fill);
  DeleteObject(fill);
  HPEN border = CreatePen(PS_SOLID, 1, theme().tooltip_border);
  HGDIOBJ old = SelectObject(dc, border);
  HGDIOBJ brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
  Rectangle(dc, box.left, box.top, box.right, box.bottom);
  SelectObject(dc, brush);
  SelectObject(dc, old);
  DeleteObject(border);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, theme().text);
  int line_y = box.top + pad;
  for (const std::wstring& line : lines) {
    RECT line_rc = {box.left + pad, line_y, box.right - pad, line_y + line_h};
    DrawTextW(dc, line.c_str(), -1, &line_rc,
              DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
    line_y += line_h;
  }
}

LRESULT ChartView::handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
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
      const int x = static_cast<short>(LOWORD(lparam));
      const int y = static_cast<short>(HIWORD(lparam));
      RECT rc;
      GetClientRect(hwnd, &rc);
      const Plot plot = {px(10), rc.right - px(10), px(34), rc.bottom - px(22)};
      const int width = plot.right - plot.left;
      if (width <= 0) return 0;
      if ((wparam & MK_LBUTTON) && view_span_ > 0 &&
          std::abs(x - drag_start_x_) >= px(3))
        dragging_ = true;
      if (dragging_) {
        const int first =
            drag_view_first_ -
            static_cast<int>(static_cast<long long>(x - drag_start_x_) *
                             drag_view_span_ / width);
        setView(first, drag_view_span_);
        hover_frame_ = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (x < plot.left || x >= plot.right) {
        if (hover_frame_ >= 0) {
          hover_frame_ = -1;
          InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
      }
      const int frame = frameAtX(x, plot.left, width);
      const bool changed = frame != hover_frame_ ||
                           std::abs(x - hover_x_) > px(3) ||
                           std::abs(y - hover_y_) > px(3);
      hover_frame_ = frame;
      hover_x_ = x;
      hover_y_ = y;
      if (changed) InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_MOUSELEAVE:
      tracking_ = false;
      if (hover_frame_ >= 0) {
        hover_frame_ = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_LBUTTONDOWN:
      SetFocus(hwnd);
      drag_start_x_ = static_cast<short>(LOWORD(lparam));
      drag_view_first_ = viewFirst();
      drag_view_span_ = viewSpan();
      dragging_ = false;
      SetCapture(hwnd);
      return 0;
    case WM_LBUTTONUP: {
      const bool was_dragging = dragging_;
      dragging_ = false;
      if (GetCapture() == hwnd) ReleaseCapture();
      if (!was_dragging)
        onClick(hwnd, static_cast<short>(LOWORD(lparam)),
                static_cast<short>(HIWORD(lparam)));
      return 0;
    }
    case WM_CAPTURECHANGED:
      dragging_ = false;
      return 0;
    case WM_LBUTTONDBLCLK:
      resetZoom();
      return 0;
    case WM_MOUSEWHEEL: {
      RECT rc;
      GetClientRect(hwnd, &rc);
      POINTS screen = MAKEPOINTS(lparam);
      POINT point = {screen.x, screen.y};
      ScreenToClient(hwnd, &point);
      const int notches = GET_WHEEL_DELTA_WPARAM(wparam) / WHEEL_DELTA;
      if (notches != 0) zoomAt(point.x, notches, rc);
      return 0;
    }
    case WM_SETCURSOR:
      if (LOWORD(lparam) == HTCLIENT) {
        SetCursor(LoadCursorW(nullptr, dragging_ ? IDC_SIZEWE : IDC_ARROW));
        return TRUE;
      }
      break;
    case WM_SIZE:
      setView(view_first_, view_span_);
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

}  // namespace ui
