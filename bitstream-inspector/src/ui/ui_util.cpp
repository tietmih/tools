#include "ui/ui_util.h"

#include <commctrl.h>

#include <algorithm>

namespace ui {

namespace {
int g_dpi = 96;
int g_font_scale = 100;
HFONT g_ui = nullptr;
HFONT g_ui_bold = nullptr;
HFONT g_mono = nullptr;
UiTheme g_theme;

HFONT makeFont(int pt, bool bold, const wchar_t* face) {
  LOGFONTW lf = {};
  const int scaled_pt = std::max(5, MulDiv(pt, g_font_scale, 100));
  lf.lfHeight = -MulDiv(scaled_pt, g_dpi, 72);
  lf.lfWeight = bold ? FW_SEMIBOLD : FW_NORMAL;
  lf.lfCharSet = DEFAULT_CHARSET;
  lf.lfQuality = CLEARTYPE_QUALITY;
  lstrcpynW(lf.lfFaceName, face, LF_FACESIZE);
  return CreateFontIndirectW(&lf);
}
}  // namespace

void initDpi() {
  HDC dc = GetDC(nullptr);
  if (dc) {
    g_dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(nullptr, dc);
  }
  if (g_dpi <= 0) g_dpi = 96;
}

int px(int value) { return MulDiv(value, g_dpi, 96); }

HFONT uiFont() {
  if (!g_ui) g_ui = makeFont(9, false, L"Segoe UI");
  return g_ui;
}

HFONT uiFontBold() {
  if (!g_ui_bold) g_ui_bold = makeFont(9, true, L"Segoe UI");
  return g_ui_bold;
}

HFONT monoFont() {
  if (!g_mono) g_mono = makeFont(9, false, L"Consolas");
  return g_mono;
}

int uiFontScale() { return g_font_scale; }

void setUiFontScale(int percent) {
  percent = std::min(std::max(percent, 75), 200);
  if (percent == g_font_scale) return;
  g_font_scale = percent;
  releaseFonts();
}

void releaseFonts() {
  if (g_ui) DeleteObject(g_ui);
  if (g_ui_bold) DeleteObject(g_ui_bold);
  if (g_mono) DeleteObject(g_mono);
  g_ui = nullptr;
  g_ui_bold = nullptr;
  g_mono = nullptr;
}

const UiTheme& theme() { return g_theme; }

void setDarkTheme(bool dark) {
  g_theme = UiTheme();
  g_theme.dark = dark;
  if (!dark) return;
  g_theme.window = RGB(32, 34, 38);
  g_theme.alt_window = RGB(40, 42, 48);
  g_theme.panel = RGB(46, 48, 54);
  g_theme.border = RGB(74, 77, 86);
  g_theme.grid = RGB(62, 65, 74);
  g_theme.text = RGB(226, 228, 232);
  g_theme.text_dim = RGB(160, 164, 172);
  g_theme.text_faint = RGB(128, 132, 140);
  g_theme.selection = RGB(62, 96, 150);
  g_theme.selection_alt = RGB(112, 92, 44);
  g_theme.tooltip_bg = RGB(52, 55, 62);
  g_theme.tooltip_border = RGB(110, 114, 124);
  g_theme.bar_p = RGB(72, 128, 218);
  g_theme.bar_b = RGB(66, 168, 108);
  g_theme.bar_i = RGB(226, 150, 54);
  g_theme.bar_idr = RGB(206, 68, 68);
  g_theme.bar_cra = RGB(160, 96, 186);
  g_theme.bar_bla = RGB(220, 108, 78);
  g_theme.marker = RGB(230, 230, 230);
  g_theme.error_text = RGB(240, 100, 100);
  g_theme.bookmark_text = RGB(242, 176, 84);
  g_theme.anomaly_high = RGB(240, 96, 96);
  g_theme.anomaly_dip = RGB(110, 156, 242);
  g_theme.anomaly_i = RGB(244, 176, 74);
}

bool darkTheme() { return g_theme.dark; }

void initCommonControls() {
  INITCOMMONCONTROLSEX icc = {};
  icc.dwSize = sizeof(icc);
  icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_TREEVIEW_CLASSES | ICC_BAR_CLASSES |
              ICC_STANDARD_CLASSES;
  InitCommonControlsEx(&icc);
}

std::wstring wide(const std::string& s) {
  if (s.empty()) return std::wstring();
  int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                              nullptr, 0);
  std::wstring out(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                      &out[0], n);
  return out;
}

std::string utf8(const std::wstring& s) {
  if (s.empty()) return std::string();
  int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                              nullptr, 0, nullptr, nullptr);
  std::string out(static_cast<size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                      &out[0], n, nullptr, nullptr);
  return out;
}

COLORREF frameColor(int picture_type, bool idr, bool irap, bool hevc,
                    int nal_type) {
  if (idr) return g_theme.bar_idr;
  if (hevc && irap) return nal_type == 21 ? g_theme.bar_cra : g_theme.bar_bla;
  switch (picture_type) {
    case 'I':
      return g_theme.bar_i;
    case 'P':
      return g_theme.bar_p;
    case 'B':
      return g_theme.bar_b;
    default:
      return g_theme.text_faint;
  }
}

}  // namespace ui
