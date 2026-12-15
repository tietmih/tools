#include "ui/deps_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <unordered_map>

#include "ui/lang.h"
#include "ui/ui_util.h"

namespace ui {

namespace {
const wchar_t kClassName[] = L"BsDepsView";
constexpr int kMaxNodes = 32;

void arrowHead(HDC dc, int x1, int y1, int x2, int y2) {
  const double dx = static_cast<double>(x2 - x1);
  const double dy = static_cast<double>(y2 - y1);
  const double length = std::max(1.0, std::sqrt(dx * dx + dy * dy));
  const double ux = dx / length;
  const double uy = dy / length;
  const double size = 4.0;
  const double px = -uy * size;
  const double py = ux * size;
  MoveToEx(dc, x2, y2, nullptr);
  LineTo(dc, static_cast<int>(x2 - ux * size * 1.5 + px),
         static_cast<int>(y2 - uy * size * 1.5 + py));
  MoveToEx(dc, x2, y2, nullptr);
  LineTo(dc, static_cast<int>(x2 - ux * size * 1.5 - px),
         static_cast<int>(y2 - uy * size * 1.5 - py));
}
}  // namespace

void DepsView::create(HWND parent, HINSTANCE inst, int id) {
  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = &DepsView::wndProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
  wc.lpszClassName = kClassName;
  RegisterClassExW(&wc);
  hwnd_ = CreateWindowExW(
      WS_EX_CLIENTEDGE, kClassName, L"", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0,
      parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, this);
}

LRESULT CALLBACK DepsView::wndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                   LPARAM lparam) {
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                      reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    return TRUE;
  }
  auto* self =
      reinterpret_cast<DepsView*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (self) return self->handle(hwnd, msg, wparam, lparam);
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

void DepsView::setStream(const Stream* stream) {
  stream_ = stream;
  selected_ = -1;
  hit_nodes_.clear();
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void DepsView::setSelected(int frame_index) {
  selected_ = frame_index;
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void DepsView::invalidate() {
  if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
}

void DepsView::buildNodes(const RECT& client, std::vector<Node>& nodes,
                          std::vector<int>& order) const {
  nodes.clear();
  order.clear();
  if (!stream_ || stream_->frames().empty()) return;
  const auto& frames = stream_->frames();
  const int count = static_cast<int>(frames.size());
  int center = selected_ >= 0 ? selected_ : 0;
  if (center < 0 || center >= count) center = 0;
  int gop = frames[static_cast<size_t>(center)].gop_start;
  if (gop < 0 || gop >= count) gop = 0;
  int gop_end = gop;
  while (gop_end < count &&
         frames[static_cast<size_t>(gop_end)].gop_start == gop)
    gop_end++;
  if (gop_end <= gop) gop_end = std::min(count, gop + 1);

  int first = gop;
  int last = gop_end;
  if (last - first > kMaxNodes) {
    first =
        std::max(gop, std::min(center - kMaxNodes / 2, gop_end - kMaxNodes));
    last = std::min(gop_end, first + kMaxNodes);
  }
  for (int i = first; i < last; i++) order.push_back(i);
  std::sort(order.begin(), order.end(), [&](int a, int b) {
    const int da = frames[static_cast<size_t>(a)].display_index;
    const int db = frames[static_cast<size_t>(b)].display_index;
    if (da != db) return da < db;
    return a < b;
  });

  const int node_count = static_cast<int>(order.size());
  const int margin = px(10);
  const int available =
      std::max(px(40), static_cast<int>(client.right) - margin * 2);
  const int slot =
      std::min(px(120), std::max(px(24), available / std::max(1, node_count)));
  const int node_w = std::max(px(14), slot - px(6));
  const int node_h =
      std::max(px(18), std::min(px(30), static_cast<int>(client.bottom) / 8));
  const int top = px(36);
  const int bottom = static_cast<int>(client.bottom) - px(28);
  const int y = top + std::max(0, (bottom - top - node_h) / 3);
  for (size_t i = 0; i < order.size(); i++) {
    Node node;
    node.frame = order[i];
    node.x = margin + static_cast<int>(i) * slot;
    node.y = y;
    node.w = node_w;
    node.h = node_h;
    nodes.push_back(node);
  }
}

void DepsView::paintTo(HDC target, const RECT& client) {
  HDC memdc = CreateCompatibleDC(target);
  HBITMAP bitmap =
      memdc ? CreateCompatibleBitmap(target, std::max(1, (int)client.right),
                                     std::max(1, (int)client.bottom))
            : nullptr;
  const bool buffered = memdc && bitmap;
  HDC dc = buffered ? memdc : target;
  HGDIOBJ old_bitmap = buffered ? SelectObject(dc, bitmap) : nullptr;
  {
    HBRUSH bg_brush = CreateSolidBrush(theme().window);
    FillRect(dc, &client, bg_brush);
    DeleteObject(bg_brush);
  }
  SetBkMode(dc, TRANSPARENT);
  SelectObject(dc, uiFont());

  if (!stream_ || stream_->frames().empty()) {
    SetTextColor(dc, theme().text_faint);
    RECT text = client;
    DrawTextW(
        dc, tr(L"Open a stream to show references", L"打开码流后显示参考关系"),
        -1, &text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (buffered) {
      BitBlt(target, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);
      SelectObject(dc, old_bitmap);
      DeleteObject(bitmap);
      DeleteDC(dc);
    }
    return;
  }

  std::vector<Node> nodes;
  std::vector<int> order;
  buildNodes(client, nodes, order);
  hit_nodes_ = nodes;
  if (nodes.empty()) {
    if (buffered) {
      BitBlt(target, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);
      SelectObject(dc, old_bitmap);
      DeleteObject(bitmap);
      DeleteDC(dc);
    }
    return;
  }
  const auto& frames = stream_->frames();
  const int center = selected_ >= 0 ? selected_ : nodes.front().frame;
  const FrameInfo& selected = frames[static_cast<size_t>(center)];
  std::unordered_map<int, size_t> by_poc;
  for (size_t i = 0; i < nodes.size(); i++)
    by_poc[frames[static_cast<size_t>(nodes[i].frame)].poc] = i;

  const int route_y = nodes.front().y + nodes.front().h + px(8);
  const int step = px(4);
  HPEN l0_pen = CreatePen(PS_SOLID, 1, theme().text_dim);
  HPEN l1_pen = CreatePen(PS_DASH, 1, theme().bar_i);
  HPEN missing_pen = CreatePen(PS_DASH, 1, theme().error_text);
  HGDIOBJ old_pen = SelectObject(dc, l0_pen);
  auto ref_lane = [&](size_t index, bool l1) {
    return route_y + static_cast<int>(index % 3) * step + (l1 ? step : 0);
  };
  for (size_t ni = 0; ni < nodes.size(); ni++) {
    const Node& node = nodes[ni];
    const FrameInfo& frame = frames[static_cast<size_t>(node.frame)];
    if (!frame.refs.computed) continue;
    const int sx = node.x + node.w / 2;
    auto draw_ref = [&](int poc, HPEN pen, bool l1) {
      auto it = by_poc.find(poc);
      if (it == by_poc.end()) return;
      const Node& ref = nodes[it->second];
      if (ref.frame == node.frame) return;
      const int tx = ref.x + ref.w / 2;
      const int lane = ref_lane(it->second, l1);
      SelectObject(dc, pen);
      MoveToEx(dc, sx, node.y + node.h, nullptr);
      LineTo(dc, sx, lane);
      LineTo(dc, tx, lane);
      LineTo(dc, tx, ref.y + ref.h);
      arrowHead(dc, tx, lane, tx, ref.y + ref.h);
    };
    for (int poc : frame.refs.l0_pocs) draw_ref(poc, l0_pen, false);
    for (int poc : frame.refs.l1_pocs) draw_ref(poc, l1_pen, true);
    if (!frame.refs.missing_pocs.empty()) {
      SelectObject(dc, missing_pen);
      MoveToEx(dc, sx, node.y + node.h, nullptr);
      LineTo(dc, sx, node.y + node.h + px(6));
    }
  }
  SelectObject(dc, old_pen);
  DeleteObject(l0_pen);
  DeleteObject(l1_pen);
  DeleteObject(missing_pen);

  for (const Node& node : nodes) {
    const FrameInfo& frame = frames[static_cast<size_t>(node.frame)];
    COLORREF fill = theme().text_faint;
    if (frame.idr)
      fill = theme().bar_idr;
    else if (frame.irap)
      fill = theme().bar_cra;
    else if (frame.picture_type == 'I')
      fill = theme().bar_i;
    else if (frame.picture_type == 'P')
      fill = theme().bar_p;
    else if (frame.picture_type == 'B')
      fill = theme().bar_b;
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN no_pen = CreatePen(PS_NULL, 1, fill);
    HGDIOBJ old_b = SelectObject(dc, brush);
    HGDIOBJ old_p = SelectObject(dc, no_pen);
    Rectangle(dc, node.x, node.y, node.x + node.w, node.y + node.h);
    SelectObject(dc, old_b);
    SelectObject(dc, old_p);
    DeleteObject(brush);
    DeleteObject(no_pen);
    const bool is_selected = frame.index == center;
    if (is_selected || !frame.refs.missing_pocs.empty()) {
      HPEN pen = CreatePen(PS_SOLID, is_selected ? 2 : 1,
                           is_selected ? theme().marker : theme().error_text);
      HGDIOBJ old = SelectObject(dc, pen);
      HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
      Rectangle(dc, node.x, node.y, node.x + node.w, node.y + node.h);
      SelectObject(dc, old_brush);
      SelectObject(dc, old);
      DeleteObject(pen);
    }
    wchar_t label[32];
    swprintf(label, 32, L"%d", frame.poc);
    SetTextColor(dc, RGB(255, 255, 255));
    RECT text = {node.x, node.y, node.x + node.w, node.y + node.h};
    DrawTextW(dc, label, -1, &text,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  SelectObject(dc, uiFont());
  SetTextColor(dc, theme().text_dim);
  wchar_t title[256];
  const int gop = frames[static_cast<size_t>(center)].gop_start >= 0
                      ? frames[static_cast<size_t>(center)].gop_start
                      : 0;
  swprintf(title, 256,
           tr(L"GOP %d  frames %zu  DPB %d  L0 %zu  L1 %zu  missing %zu",
              L"GOP %d  帧 %zu  DPB %d  L0 %zu  L1 %zu  缺失 %zu"),
           gop + 1, nodes.size(), selected.refs.dpb_count,
           selected.refs.l0_pocs.size(), selected.refs.l1_pocs.size(),
           selected.refs.missing_pocs.size());
  TextOutW(dc, px(8), px(8), title, static_cast<int>(wcslen(title)));
  const wchar_t* legend = tr(L"L0 solid   L1 dashed   red: missing",
                             L"L0 实线   L1 虚线   红色：缺失");
  TEXTMETRICW metrics = {};
  GetTextMetricsW(dc, &metrics);
  SIZE size = {};
  GetTextExtentPoint32W(dc, legend, static_cast<int>(wcslen(legend)), &size);
  TextOutW(dc, client.right - px(8) - size.cx, px(8), legend,
           static_cast<int>(wcslen(legend)));
  (void)metrics;

  if (buffered) {
    BitBlt(target, 0, 0, client.right, client.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old_bitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
  }
}

void DepsView::onClick(int x, int y) {
  for (const Node& node : hit_nodes_) {
    if (x < node.x || x >= node.x + node.w || y < node.y ||
        y >= node.y + node.h)
      continue;
    PostMessageW(GetParent(hwnd_), WM_APP_FRAME_FROM_GRAPH,
                 static_cast<WPARAM>(node.frame), 0);
    return;
  }
}

LRESULT DepsView::handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
  switch (msg) {
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(hwnd, &ps);
      RECT client;
      GetClientRect(hwnd, &client);
      paintTo(dc, client);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_PRINTCLIENT: {
      RECT client;
      GetClientRect(hwnd, &client);
      paintTo(reinterpret_cast<HDC>(wparam), client);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_LBUTTONDOWN:
      onClick(static_cast<short>(LOWORD(lparam)),
              static_cast<short>(HIWORD(lparam)));
      return 0;
    case WM_SIZE:
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

}  // namespace ui
