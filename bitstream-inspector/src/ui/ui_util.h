#pragma once

#include <windows.h>

#include <string>

namespace ui {

void initCommonControls();
void initDpi();
int px(int value);
HFONT uiFont();
HFONT uiFontBold();
HFONT monoFont();

// Font size scaling: percent of the default 9 pt font (75-200).
int uiFontScale();
void setUiFontScale(int percent);
void releaseFonts();

std::wstring wide(const std::string& utf8);
std::string utf8(const std::wstring& wide);

COLORREF frameColor(int picture_type, bool idr, bool irap, bool hevc,
                    int nal_type);

// Colour theme shared by every view. Dark mode keeps the video surface
// unchanged and swaps the document surfaces, gridlines and text.
struct UiTheme {
  bool dark = false;
  COLORREF window = RGB(255, 255, 255);
  COLORREF alt_window = RGB(246, 247, 249);
  COLORREF panel = RGB(244, 244, 244);
  COLORREF border = RGB(205, 205, 205);
  COLORREF grid = RGB(228, 228, 228);
  COLORREF text = RGB(30, 30, 30);
  COLORREF text_dim = RGB(110, 110, 110);
  COLORREF text_faint = RGB(140, 140, 140);
  COLORREF selection = RGB(196, 222, 255);
  COLORREF selection_alt = RGB(255, 233, 128);
  COLORREF tooltip_bg = RGB(255, 255, 230);
  COLORREF tooltip_border = RGB(110, 110, 110);
  COLORREF bar_p = RGB(52, 108, 200);
  COLORREF bar_b = RGB(46, 148, 88);
  COLORREF bar_i = RGB(216, 128, 32);
  COLORREF bar_idr = RGB(196, 48, 48);
  COLORREF bar_cra = RGB(150, 80, 170);
  COLORREF bar_bla = RGB(210, 90, 60);
  COLORREF marker = RGB(30, 30, 30);
  COLORREF error_text = RGB(200, 30, 30);
  COLORREF bookmark_text = RGB(160, 90, 0);
  COLORREF anomaly_high = RGB(220, 60, 60);
  COLORREF anomaly_dip = RGB(70, 120, 220);
  COLORREF anomaly_i = RGB(230, 150, 40);
  COLORREF star_bg = RGB(0, 0, 0);
};

const UiTheme& theme();
void setDarkTheme(bool dark);
bool darkTheme();

}  // namespace ui
