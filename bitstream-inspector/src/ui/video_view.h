#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "core/stream.h"
#include "core/yuv.h"

namespace ui {

constexpr UINT WM_APP_VIDEO_TOGGLE_FULLSCREEN = WM_APP + 30;
constexpr UINT WM_APP_VIDEO_ESCAPE = WM_APP + 31;

struct ImageData {
  std::vector<uint8_t> bgra;
  int width = 0;
  int height = 0;
  int bit_depth = 8;
  int chroma_format = 1;  // 1 = 4:2:0, 2 = 4:2:2, 3 = 4:4:4
  int matrix = 2;
  bool full_range = false;
  bs::YuvLayout layout = bs::YuvLayout::None;
  std::vector<std::vector<uint8_t>> planes;  // Y, Cb, Cr
  std::vector<int> strides;
};

// Displays one decoded frame (BGRA, top-down) with letterboxing and a pixel
// probe over the native YUV planes.
class VideoView {
 public:
  VideoView() = default;
  ~VideoView();
  void create(HWND parent, HINSTANCE inst, int id);
  HWND hwnd() const { return hwnd_; }
  void setImage(ImageData image, const std::wstring& note);
  void setOverlay(std::vector<bs::OverlayLine> lines);
  // 0 = colour, 1 = luma, 2 = Cb, 3 = Cr.
  void setComponent(int component);
  int component() const { return component_; }
  void clear(const std::wstring& message = L"");
  void paintNow();
  const ImageData& image() const { return image_; }
  void zoomIn();
  void zoomOut();
  void zoomFit();
  void zoomActual();
  void setCrosshair(bool on);
  bool crosshair() const { return crosshair_; }
  void setMagnifier(bool on);
  bool magnifier() const { return magnifier_; }

 private:
  struct Probe {
    bool valid = false;
    int x = 0;
    int y = 0;
    int y_value = 0;
    int cb = 0;
    int cr = 0;
    int r = 0;
    int g = 0;
    int b = 0;
  };

  static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wparam,
                                  LPARAM lparam);
  LRESULT handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
  void paintTo(HDC target, const RECT& paint);
  bool ensureBuffer(int width, int height);
  void renderBase(HDC dc, const RECT& client);
  RECT probeRect() const;
  RECT magnifierRect(const RECT& client) const;
  double fitScale(const RECT& client) const;
  RECT displayRect(const RECT& client) const;
  void clampPan(const RECT& client);
  void refreshProbe();
  void zoomAt(double factor, int client_x, int client_y);
  void zoomStep(double factor);
  void drawProbeOverlay(HDC target);
  void drawMagnifier(HDC target, const RECT& client);
  void drawZoomLabel(HDC target, const RECT& client);
  POINT probeAnchor(const Probe& probe) const;
  void releaseBuffer();
  bool updateProbe(int client_x, int client_y);
  int samplePlane(int plane, int x, int y) const;

  HWND hwnd_ = nullptr;
  ImageData image_;
  RECT image_rect_ = {};
  Probe probe_;
  bool tracking_ = false;
  int component_ = 0;
  std::vector<bs::OverlayLine> overlay_;
  std::wstring note_;
  std::wstring message_;
  // View state: zoom_scale_ 0 means fit to the window. Pan is relative to the
  // centred image position, in client pixels.
  double zoom_scale_ = 0.0;
  double pan_x_ = 0.0;
  double pan_y_ = 0.0;
  bool dragging_ = false;
  int drag_x_ = 0;
  int drag_y_ = 0;
  int last_mouse_x_ = -1;
  int last_mouse_y_ = -1;
  bool crosshair_ = true;
  bool magnifier_ = true;
  // Off-screen copy of the frame; the probe overlay is drawn on top when
  // blitting so moving the cursor never repaints the whole image.
  HDC buffer_dc_ = nullptr;
  HBITMAP buffer_bitmap_ = nullptr;
  HGDIOBJ buffer_old_ = nullptr;
  int buffer_w_ = 0;
  int buffer_h_ = 0;
  bool buffer_valid_ = false;
};

}  // namespace ui
