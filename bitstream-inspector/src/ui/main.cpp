#include <windows.h>

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwctype>
#include <deque>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/conformance.h"
#include "core/quality.h"
#include "core/reference_yuv.h"
#include "core/stream.h"
#include "ui/chart_view.h"
#include "ui/compare_window.h"
#include "ui/deps_view.h"
#include "ui/frame_list.h"
#include "ui/hex_view.h"
#include "ui/image_export.h"
#include "ui/lang.h"
#include "ui/refs_view.h"
#include "ui/syntax_tree.h"
#include "ui/thumbnail_strip.h"
#include "ui/timeline_view.h"
#include "ui/ui_util.h"
#include "ui/video_view.h"
#include "ui/yuv_viewer.h"
#ifdef BS_HAVE_FFMPEG
#include "media/media_file.h"
#include "media/yuv_convert.h"
#endif

using namespace bs;
using namespace ui;

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace {

enum : int {
  IDC_BTN_OPEN = 1001,
  IDC_BTN_PREV = 1002,
  IDC_BTN_NEXT = 1003,
  IDC_INFO = 1004,
  IDC_BTN_PREV_KEY = 1005,
  IDC_BTN_NEXT_KEY = 1006,
  IDC_BTN_PLAY = 1007,
  IDC_FRAME_LIST = 1010,
  IDC_SYNTAX_TREE = 1011,
  IDC_HEX_VIEW = 1012,
  IDC_CHART = 1013,
  IDC_TAB = 1014,
  IDC_VIDEO_VIEW = 1015,
  IDC_THUMBNAILS = 1016,
  IDC_REFS_VIEW = 1017,
  IDC_TIMELINE = 1018,
  IDC_FIND_LABEL = 1019,
  IDC_FILTER_EDIT = 1020,
  IDC_FILTER_APPLY = 1021,
  IDC_FILTER_CLEAR = 1022,
  IDC_JUMP_LABEL = 1023,
  IDC_JUMP_EDIT = 1024,
  IDC_JUMP_GO = 1025,
  IDC_FILTER_TYPE_I = 1030,
  IDC_FILTER_TYPE_P = 1031,
  IDC_FILTER_TYPE_B = 1032,
  IDC_FILTER_TYPE_IDR = 1033,
  IDC_FILTER_TYPE_IRAP = 1034,
  IDC_FILTER_NAL = 1035,
  IDC_FILTER_QP_MIN = 1036,
  IDC_FILTER_QP_MAX = 1037,
  IDC_FILTER_SIZE_MIN = 1038,
  IDC_FILTER_BOOKMARKED = 1039,
  IDC_FILTER_NAL_LABEL = 1041,
  IDC_TIMELINE_CANVAS = 1040,
  IDC_DEPS_VIEW = 1026,

  IDM_FILE_OPEN = 2001,
  IDM_FILE_EXIT = 2002,
  IDM_FILE_EXPORT_FRAMES = 2003,
  IDM_FILE_EXPORT_NALS = 2004,
  IDM_FILE_EXPORT_CPB = 2005,
  IDM_FILE_EXPORT_IMAGE = 2006,
  IDM_FILE_EXPORT_YUV = 2007,  // native layout
  IDM_FILE_EXPORT_YUV_I420 = 2129,
  IDM_FILE_EXPORT_YUV_I422 = 2130,
  IDM_FILE_EXPORT_YUV_I444 = 2131,
  IDM_FILE_EXPORT_YUV_P010 = 2132,
  IDM_FILE_EXPORT_YUV_P210 = 2133,
  IDM_FILE_COMPARE = 2010,
  IDM_FILE_REFERENCE = 2011,
  IDM_FILE_EXPORT_QUALITY = 2012,
  IDM_FILE_YUV_VIEWER = 2013,
  IDM_FILE_EXPORT_BOOKMARKS = 2014,
  IDM_VIEW_PREV = 2101,
  IDM_VIEW_NEXT = 2102,
  IDM_VIEW_RELOAD = 2103,
  IDM_VIEW_PREV_KEY = 2104,
  IDM_VIEW_NEXT_KEY = 2105,
  IDM_VIEW_CHART_SIZE = 2106,
  IDM_VIEW_CHART_CPB = 2107,
  IDM_VIEW_CHART_BITS = 2117,
  IDM_VIEW_CHART_QUALITY = 2121,
  IDM_VIEW_OVERLAY = 2118,
  IDM_VIEW_CONFORMANCE = 2119,
  IDM_VIEW_DIFF = 2120,
  IDM_VIEW_BITWIN_1 = 2122,
  IDM_VIEW_BITWIN_2 = 2123,
  IDM_VIEW_BITWIN_5 = 2124,
  IDM_VIEW_COMP_COLOUR = 2125,
  IDM_VIEW_COMP_Y = 2126,
  IDM_VIEW_COMP_CB = 2127,
  IDM_VIEW_COMP_CR = 2128,
  IDM_VIEW_PLAY = 2134,
  IDM_VIEW_SPEED_025 = 2140,
  IDM_VIEW_SPEED_050 = 2141,
  IDM_VIEW_SPEED_100 = 2142,
  IDM_VIEW_SPEED_150 = 2143,
  IDM_VIEW_SPEED_200 = 2144,
  IDM_VIEW_SPEED_400 = 2145,
  IDM_VIEW_LOOP = 2146,
  IDM_VIEW_ZOOM_IN = 2150,
  IDM_VIEW_ZOOM_OUT = 2151,
  IDM_VIEW_ZOOM_FIT = 2152,
  IDM_VIEW_ZOOM_ACTUAL = 2153,
  IDM_VIEW_CROSSHAIR = 2154,
  IDM_VIEW_MAGNIFIER = 2155,
  IDM_VIEW_FULLSCREEN = 2156,
  IDM_VIEW_CHART_RESET_ZOOM = 2157,
  IDM_VIEW_BOOKMARK = 2160,
  IDM_VIEW_PREV_BOOKMARK = 2161,
  IDM_VIEW_NEXT_BOOKMARK = 2162,
  IDM_VIEW_CLEAR_BOOKMARKS = 2163,
  IDM_VIEW_FREEZE = 2164,
  IDM_VIEW_AB_START = 2165,
  IDM_VIEW_AB_END = 2166,
  IDM_VIEW_AB_CLEAR = 2167,
  IDM_VIEW_JUMP = 2168,
  IDM_VIEW_FROZEN_OVERLAY = 2169,
  IDM_VIEW_CLEAR_FROZEN = 2170,
  IDM_VIEW_SNAP_BLOCKS = 2171,
  IDM_VIEW_CLEAR_MARKERS = 2172,
  IDM_VIEW_COPY_PROBE = 2173,
  IDM_VIEW_FILTER = 2174,
  IDM_VIEW_BOOKMARK_NOTE = 2175,
  IDM_VIEW_QP_HEATMAP = 2176,
  IDM_VIEW_CHART_ANOMALIES = 2177,
  IDM_VIEW_MATRIX_AUTO = 2108,
  IDM_VIEW_MATRIX_601 = 2109,
  IDM_VIEW_MATRIX_709 = 2110,
  IDM_VIEW_MATRIX_2020 = 2111,
  IDM_VIEW_RANGE_AUTO = 2112,
  IDM_VIEW_RANGE_LIMITED = 2113,
  IDM_VIEW_RANGE_FULL = 2114,
  IDM_VIEW_PREV_GOP = 2115,
  IDM_VIEW_NEXT_GOP = 2116,
  IDM_HELP_ABOUT = 2201,
  IDM_LANG_EN = 2301,
  IDM_LANG_ZH = 2302,
  IDM_VIEW_WORKSPACE_SAVE = 2210,
  IDM_VIEW_WORKSPACE_RESET = 2211,
  IDM_VIEW_WORKSPACE_ADD = 2212,
  IDM_VIEW_DARK_THEME = 2213,
  IDM_VIEW_FONT_DEFAULT = 2214,
  IDM_VIEW_FONT_DEC = 2215,
  IDM_VIEW_FONT_INC = 2216,
  IDM_VIEW_FIND = 2220,
  IDM_VIEW_FIND_NEXT = 2221,
  IDM_VIEW_FIND_PREV = 2222,
  IDM_VIEW_GOTO_POC = 2223,
  IDM_VIEW_GOTO_DISPLAY = 2224,
  IDM_FILE_RECENT_BASE = 2500,
  IDM_FILE_RECENT_CLEAR = 2520,
  IDM_FILE_SESSION_RESTORE = 2521,
};

const wchar_t kWindowClass[] = L"BsInspectorMain";
const wchar_t kTitle[] = L"Bitstream Inspector";
const wchar_t kFilterEn[] =
    L"Media streams (*.mp4;*.mov;*.m4v;*.ts;*.m2ts;*.mts;*.mkv;*.webm;"
    L"*.h264;*.264;*.avc;*.h265;*.265;*.hevc)\0"
    L"*.mp4;*.mov;*.m4v;*.ts;*.m2ts;*.mts;*.mkv;*.webm;"
    L"*.h264;*.264;*.avc;*.h265;*.265;*.hevc\0"
    L"Annex B elementary streams\0*.h264;*.264;*.avc;*.h265;*.265;*.hevc\0"
    L"All files (*.*)\0*.*\0";
const wchar_t kFilterZh[] =
    L"媒体文件 (*.mp4;*.mov;*.m4v;*.ts;*.m2ts;*.mts;*.mkv;*.webm;"
    L"*.h264;*.264;*.avc;*.h265;*.265;*.hevc)\0"
    L"*.mp4;*.mov;*.m4v;*.ts;*.m2ts;*.mts;*.mkv;*.webm;"
    L"*.h264;*.264;*.avc;*.h265;*.265;*.hevc\0"
    L"裸流 (*.h264;*.264;*.avc;*.h265;*.265;*.hevc)\0"
    L"*.h264;*.264;*.avc;*.h265;*.265;*.hevc\0"
    L"所有文件 (*.*)\0*.*\0";

const wchar_t* filterForLanguage() {
  return language() == Lang::Zh ? kFilterZh : kFilterEn;
}

struct App {
  HINSTANCE inst = nullptr;
  HWND hwnd = nullptr;
  HWND btn_open = nullptr;
  HWND btn_prev = nullptr;
  HWND btn_next = nullptr;
  HWND btn_play = nullptr;
  HWND btn_prev_key = nullptr;
  HWND btn_next_key = nullptr;
  HWND info = nullptr;
  HWND status = nullptr;
  TimelineView timeline;
  std::vector<std::wstring> recent_files;
  std::wstring session_path;
  int session_frame = -1;
  FrameList frame_list;
  SyntaxTree syntax_tree;
  HexView hex_view;
  VideoView video_view;
  RefsView refs_view;
  DepsView deps_view;
  ChartView chart;
  ThumbnailStrip thumbnails;
  HWND tabs = nullptr;
  int active_tab = 1;  // 0 = Hex, 1 = Video, 2 = Refs, 3 = Graph
  int video_frame = -1;
  // Background decode worker.
  HANDLE video_thread = nullptr;
  HANDLE video_event = nullptr;
  HANDLE video_stop_event = nullptr;
  CRITICAL_SECTION video_lock = {};
  bool video_lock_ready = false;
  int video_request = -1;
  int video_request_gen = 0;
  std::atomic<int> video_generation{0};
  std::atomic<int> preview_epoch{0};
  // Background thumbnail worker.
  HANDLE thumb_thread = nullptr;
  HANDLE thumb_event = nullptr;
  HANDLE thumb_stop_event = nullptr;
  CRITICAL_SECTION thumb_lock = {};
  bool thumb_lock_ready = false;
  std::deque<std::pair<int, int>> thumb_queue;  // frame, generation
  std::vector<int> thumb_inflight;
  std::atomic<int> thumb_generation{0};
#ifdef BS_HAVE_FFMPEG
  std::unique_ptr<MediaFile> media;
  std::unique_ptr<MediaFile> thumb_media;
  ContainerInfo container;
#endif
  Stream stream;
  std::wstring path;
  int current_frame = -1;
  bool loaded = false;
  // Layout ratios and splitter drag state.
  float left_ratio = 0.43f;
  float tree_ratio = 0.55f;
  int preview_matrix = -1;  // -1 = VUI/auto
  int preview_range = -1;   // -1 = VUI, 0 = limited, 1 = full
  bool show_overlay = false;
  bool show_qp = false;
  std::wstring slice_summary;
  int bit_window_sec = 1;
  std::atomic<bool> show_diff{false};
  std::wstring reference_path;
  int reference_frame = -1;
  std::vector<bs::QualitySample> quality;
  bool quality_ready = false;
  HANDLE quality_thread = nullptr;
  HANDLE quality_stop = nullptr;
  std::atomic<int> quality_generation{0};
  int drag = 0;
  int drag_offset = 0;
  RECT split_left = {};
  RECT split_mid = {};
  int content_top = 0;
  int list_height = 0;
  // Playback worker: decodes in display order and paces frames.
  bool playing = false;
  HANDLE play_thread = nullptr;
  HANDLE play_stop = nullptr;
  HANDLE play_run = nullptr;
  std::atomic<int> play_generation{0};
  std::atomic<bool> play_loop{false};
  std::atomic<int> play_speed_percent{100};
  ULONGLONG play_aux_tick = 0;
  std::vector<int> display_to_frame;
  // Video fullscreen state.
  bool fullscreen = false;
  WINDOWPLACEMENT fullscreen_placement = {};
  LONG_PTR fullscreen_style = 0;
  LONG_PTR fullscreen_exstyle = 0;
  HMENU fullscreen_menu = nullptr;
  // Filter bar, bookmarks, A-B loop, freeze and probe markers.
  HWND filter_label = nullptr;
  HWND filter_apply = nullptr;
  HWND filter_clear = nullptr;
  HWND filter_i = nullptr;
  HWND filter_p = nullptr;
  HWND filter_b = nullptr;
  HWND filter_idr = nullptr;
  HWND filter_irap = nullptr;
  HWND filter_nal = nullptr;
  HWND filter_qp_min = nullptr;
  HWND filter_qp_max = nullptr;
  HWND filter_size_min = nullptr;
  HWND filter_bookmarked = nullptr;
  HWND find_label = nullptr;
  HWND find_edit = nullptr;
  HWND jump_label = nullptr;
  HWND jump_edit = nullptr;
  HWND jump_go = nullptr;
  int ab_start = -1;
  int ab_end = -1;
  bool frozen = false;
  ImageData frozen_image;
  bool overlay_frozen = false;
  std::map<int, std::vector<VideoView::Marker>> frame_markers;
  std::map<int, std::wstring> bookmark_notes;
  // Workspace layout presets and appearance.
  std::wstring workspace = L"Default";
  std::vector<std::wstring> workspace_names;
  bool dark_theme = false;
  int font_scale = 100;
};

App g_app;

constexpr UINT WM_APP_VIDEO_READY = WM_APP + 20;
constexpr UINT WM_APP_THUMB_READY = WM_APP + 22;
constexpr UINT WM_APP_QUALITY_READY = WM_APP + 24;
constexpr UINT WM_APP_QUALITY_PROGRESS = WM_APP + 25;
constexpr UINT WM_APP_PLAY_FRAME = WM_APP + 26;
constexpr UINT WM_APP_PLAY_ENDED = WM_APP + 27;

struct VideoResult {
  ImageData image;
  int frame = -1;
  int generation = -1;
  bool keyframe_only = false;
  bool ok = false;
  std::string error;
};

struct QualityResult {
  int generation = -1;
  bool ok = false;
  std::string error;
  std::vector<bs::QualitySample> samples;
  double avg_psnr = 0.0;
  double avg_ssim = 0.0;
};

struct ThumbResult {
  std::vector<uint8_t> bgra;
  int width = 0;
  int height = 0;
  int frame = -1;
  int generation = -1;
  bool ok = false;
  std::string error;
};

struct PlayContext {
  int start_frame = 0;
  int generation = 0;
};

struct PlayFrameResult {
  ImageData image;
  int frame = -1;
  int generation = -1;
};

struct PlayEnded {
  int generation = -1;
  std::string error;
};

void requestThumbnail(int frame);
void startThumbWorker();
void stopThumbWorker();

void requestVideo(int frame);
void startVideoWorker();
void stopVideoWorker();
void selectFrame(int index);
void onFrameSelected(int index);
void updateFrozenUi();
void syncProbeMarker();
void updateQpHeatmap();
void updateSliceSummary();
void findNext(int direction);
void gotoField(const wchar_t* field);
void resetFilterPanel();
void openFileAt(const std::wstring& path, int start_frame);
void rememberRecent(const std::wstring& path);

void togglePlayback();
void stopPlayback(bool sync_ui);
void pausePlayback();
void resumePlayback();
void startPlaySession(int start_frame, bool run_now);
void schedulePlayPrefetch();
void updatePlayButton();
void syncTimelineRange();
void syncTimelinePosition();
void navigateFrame(int direction);
void toggleFullscreen(HWND hwnd);

std::wstring baseName(const std::wstring& path) {
  size_t pos = path.find_last_of(L"\\/");
  return pos == std::wstring::npos ? path : path.substr(pos + 1);
}

bool isKeyframe(const FrameInfo& frame) { return frame.idr || frame.irap; }

int findKeyframe(const std::vector<FrameInfo>& frames, int from,
                 int direction) {
  for (int i = from + direction; i >= 0 && i < static_cast<int>(frames.size());
       i += direction) {
    if (isKeyframe(frames[static_cast<size_t>(i)])) return i;
  }
  return -1;
}

std::wstring shortNalName(const Stream& stream, const NalEntry& e) {
  int type = e.unit.nal_type;
  if (stream.codec() == Codec::H264) {
    if (type >= 1 && type <= 5) return L"Slice";
    switch (type) {
      case 6:
        return L"SEI";
      case 7:
        return L"SPS";
      case 8:
        return L"PPS";
      case 9:
        return L"AUD";
      case 10:
        return L"EOS";
      case 11:
        return L"EOB";
      case 12:
        return L"Filler";
      default:
        break;
    }
  } else {
    if (type <= 31) return L"Slice";
    switch (type) {
      case 32:
        return L"VPS";
      case 33:
        return L"SPS";
      case 34:
        return L"PPS";
      case 35:
        return L"AUD";
      case 36:
        return L"EOS";
      case 37:
        return L"EOB";
      case 38:
        return L"Filler";
      case 39:
        return L"Prefix SEI";
      case 40:
        return L"Suffix SEI";
      default:
        break;
    }
  }
  return wide(e.unit.type_name);
}

#ifdef BS_HAVE_FFMPEG
std::wstring containerLabel(const ContainerInfo& info) {
  std::wstring format = wide(info.format);
  if (format.find(L"mp4") != std::wstring::npos ||
      format.find(L"mov") != std::wstring::npos)
    format = L"MP4";
  else if (format.find(L"matroska") != std::wstring::npos ||
           format.find(L"webm") != std::wstring::npos)
    format = L"MKV";
  else if (format.find(L"mpegts") != std::wstring::npos)
    format = L"MPEG-TS";
  else if (format == L"h264")
    format = L"H.264 ES";
  else if (format == L"hevc")
    format = L"HEVC ES";
  if (format.empty()) format = tr(L"file", L"文件");
  if (info.duration_ms > 0)
    format += L"  " + std::to_wstring((info.duration_ms + 500) / 1000) +
              tr(L"s", L"秒");
  return format;
}
#endif

std::wstring streamSummaryText() {
  const Stream& stream = g_app.stream;
  std::wstring text = wide(codecName(stream.codec()));
  if (stream.codec() == Codec::H264 && stream.haveH264Params()) {
    const H264Sps& sps = stream.h264Sps();
    if (sps.width() > 0 && sps.height() > 0) {
      text += L" | " + std::to_wstring(sps.width()) + L"x" +
              std::to_wstring(sps.height());
      text += L" | " + wide(h264ProfileName(sps.profile_idc)) + L"@" +
              wide(h264LevelName(sps.level_idc));
      double fps = sps.fps();
      if (fps > 0.0) {
        wchar_t buf[32];
        swprintf(buf, 32, L" | %.3f fps", fps);
        text += buf;
      }
    }
  } else if (stream.codec() == Codec::H265 && stream.haveH265Params()) {
    const H265Sps& sps = stream.h265Sps();
    if (sps.display_width() > 0 && sps.display_height() > 0) {
      text += L" | " + std::to_wstring(sps.display_width()) + L"x" +
              std::to_wstring(sps.display_height());
      text += L" | " + wide(h265ProfileName(sps.ptl.profile_idc)) + L"@" +
              wide(h265LevelName(sps.ptl.level_idc));
      double fps = sps.fps();
      if (fps > 0.0) {
        wchar_t buf[32];
        swprintf(buf, 32, L" | %.3f fps", fps);
        text += buf;
      }
    }
  }
  std::string hdr = stream.hdrSummary();
  if (!hdr.empty()) text += L" | " + wide(hdr);
  text += L" | " + std::to_wstring(stream.nals().size()) +
          tr(L" NAL, ", L" NAL，") + std::to_wstring(stream.frames().size()) +
          tr(L" frames", L" 帧");
  return text;
}

std::wstring streamInfoText() {
  std::wstring summary = streamSummaryText();
#ifdef BS_HAVE_FFMPEG
  if (g_app.media)
    summary = containerLabel(g_app.media->info()) + L"  |  " + summary;
#endif
  return summary;
}

void showConformance() {
  if (!g_app.loaded) return;
  std::vector<ConformanceIssue> issues;
  const double rate = g_app.stream.windowBitrate(
      0, static_cast<int>(g_app.stream.frames().size()));
  if (g_app.stream.codec() == Codec::H264)
    issues = checkH264Conformance(g_app.stream.h264Sps(), g_app.stream.fps(),
                                  static_cast<uint64_t>(rate));
  else if (g_app.stream.codec() == Codec::H265)
    issues = checkH265Conformance(g_app.stream.h265Sps(), g_app.stream.fps(),
                                  static_cast<uint64_t>(rate));
  std::wstring text;
  if (issues.empty()) {
    text = tr(L"No Annex A violations detected.", L"未发现 Annex A 限制违规。");
  } else {
    for (const auto& issue : issues)
      text += wide(issue.code) + L": " + wide(issue.message) + L"\n";
  }
  std::vector<std::string> hdr_notes;
  const bool hdr_ok = g_app.stream.hdrConsistency(hdr_notes);
  text += L"\n";
  if (hdr_ok) {
    text += tr(L"HDR metadata is consistent.", L"HDR 元数据一致。");
  } else {
    text += tr(L"HDR metadata issues:", L"HDR 元数据问题：");
    for (const auto& note : hdr_notes) text += L"\n  " + wide(note);
  }
  MessageBoxW(g_app.hwnd, text.c_str(), tr(L"Conformance Report", L"合规检查"),
              MB_OK | (issues.empty() ? MB_ICONINFORMATION : MB_ICONWARNING));
}

DWORD WINAPI qualityWorkerProc(LPVOID param) {
  const int generation = static_cast<int>(reinterpret_cast<INT_PTR>(param));
  auto* result = new QualityResult();
  result->generation = generation;
#ifdef BS_HAVE_FFMPEG
  bs::YuvLayout layout = bs::YuvLayout::None;
  int width = 0;
  int height = 0;
  std::string error;
  const Stream& stream = g_app.stream;
  int chroma = 1;
  int depth = 8;
  if (stream.codec() == Codec::H264) {
    chroma = stream.h264Sps().chroma_format_idc;
    depth = 8 + stream.h264Sps().bit_depth_luma_minus8;
    width = stream.h264Sps().width();
    height = stream.h264Sps().height();
  } else if (stream.codec() == Codec::H265) {
    chroma = stream.h265Sps().chroma_format_idc;
    depth = 8 + stream.h265Sps().bit_depth_luma_minus8;
    width = stream.h265Sps().display_width();
    height = stream.h265Sps().display_height();
  } else {
    error = "unsupported codec";
  }
  if (error.empty()) {
    if (chroma == 1 && depth == 8)
      layout = bs::YuvLayout::I420;
    else if (chroma == 2 && depth == 8)
      layout = bs::YuvLayout::I422;
    else if (chroma == 3 && depth == 8)
      layout = bs::YuvLayout::I444;
    else if (chroma == 1 && depth == 10)
      layout = bs::YuvLayout::P010;
    else if (chroma == 2 && depth == 10)
      layout = bs::YuvLayout::P210;
    else if (chroma == 1 && depth == 12)
      layout = bs::YuvLayout::P012;
    else if (chroma == 2 && depth == 12)
      layout = bs::YuvLayout::P212;
    else
      error = "unsupported reference layout";
  }
  bs::ReferenceYuv reference;
  if (error.empty() && !reference.open(utf8(g_app.reference_path), layout,
                                       width, height, error)) {
  }
  std::unique_ptr<MediaFile> media;
  std::vector<uint8_t> es;
  if (error.empty()) {
    media = std::make_unique<MediaFile>();
    if (!media->open(utf8(g_app.path), error) ||
        !media->extractAnnexB(es, error)) {
      media.reset();
    }
  }
  if (error.empty() && media) {
    result->samples.resize(stream.frames().size());
    std::vector<uint8_t> storage;
    double psnr_sum = 0.0;
    double ssim_sum = 0.0;
    int measured = 0;
    const bool decoded = media->decodeFrames(
        stream, 0, static_cast<int>(stream.frames().size()), false,
        [&](int frame_index, DecodedFrame& decoded_frame) {
          if (WaitForSingleObject(g_app.quality_stop, 0) == WAIT_OBJECT_0)
            return false;
          const FrameInfo& frame =
              stream.frames()[static_cast<size_t>(frame_index)];
          if (frame.display_index < 0 ||
              frame.display_index >= reference.frameCount())
            return true;
          if (decoded_frame.bit_depth != depth ||
              decoded_frame.chroma_format != chroma ||
              decoded_frame.width != width || decoded_frame.height != height)
            return true;
          bs::YuvFrameView view;
          if (!reference.readFrame(frame.display_index, storage, view, error))
            return true;
          YuvFrameView test;
          test.bit_depth = decoded_frame.bit_depth;
          test.chroma_format = decoded_frame.chroma_format;
          const size_t bytes = decoded_frame.bit_depth > 8 ? 2 : 1;
          for (int p = 0; p < 3; p++) {
            const int pw = p == 0
                               ? decoded_frame.width
                               : (chroma == 3 ? decoded_frame.width
                                              : (decoded_frame.width + 1) / 2);
            const int ph = p == 0
                               ? decoded_frame.height
                               : (chroma == 1 ? (decoded_frame.height + 1) / 2
                                              : decoded_frame.height);
            test.planes[p] = {
                decoded_frame.planes[static_cast<size_t>(p)].data(),
                pw * static_cast<int>(bytes), pw, ph};
          }
          bs::QualityMetrics metrics;
          std::string quality_error;
          if (!bs::computeQuality(test, view, metrics, quality_error))
            return true;
          bs::QualitySample& sample =
              result->samples[static_cast<size_t>(frame_index)];
          sample.valid = true;
          sample.psnr_y = metrics.psnr_y;
          sample.psnr_avg = metrics.psnr_avg;
          sample.ssim = metrics.ssim;
          sample.mse_avg = metrics.mse_avg;
          sample.msad_avg = metrics.msad_avg;
          psnr_sum += metrics.psnr_avg;
          ssim_sum += metrics.ssim;
          measured++;
          return true;
        },
        error);
    result->ok = decoded && measured > 0;
    if (measured > 0) {
      result->avg_psnr = psnr_sum / measured;
      result->avg_ssim = ssim_sum / measured;
    } else if (decoded) {
      result->error = "no frames matched the reference";
    }
  }
  if (!result->ok && result->error.empty()) result->error = error;
#endif
  PostMessageW(g_app.hwnd, WM_APP_QUALITY_READY, 0,
               reinterpret_cast<LPARAM>(result));
  return 0;
}

void startQualityWorker() {
  if (g_app.quality_thread || !g_app.quality_stop) return;
  ResetEvent(g_app.quality_stop);
  const int generation = g_app.quality_generation.fetch_add(1) + 1;
  g_app.quality_thread = CreateThread(
      nullptr, 0, qualityWorkerProc,
      reinterpret_cast<LPVOID>(static_cast<INT_PTR>(generation)), 0, nullptr);
}

void stopQualityWorker() {
  if (g_app.quality_thread) {
    SetEvent(g_app.quality_stop);
    WaitForSingleObject(g_app.quality_thread, INFINITE);
    CloseHandle(g_app.quality_thread);
    g_app.quality_thread = nullptr;
  }
  g_app.quality_generation.fetch_add(1);
  if (g_app.quality_stop) ResetEvent(g_app.quality_stop);
}

void computeQualityAsync() {
#ifdef BS_HAVE_FFMPEG
  if (!g_app.media || g_app.reference_path.empty() || !g_app.loaded) {
    g_app.quality.clear();
    g_app.quality_ready = false;
    g_app.chart.setQuality(nullptr);
    return;
  }
  stopQualityWorker();
  g_app.quality.clear();
  g_app.quality_ready = false;
  startQualityWorker();
#endif
}

#ifdef BS_HAVE_FFMPEG
void fillImage(DecodedFrame&& decoded, ImageData& image) {
  image.bgra = std::move(decoded.bgra);
  image.width = decoded.width;
  image.height = decoded.height;
  image.bit_depth = decoded.bit_depth;
  image.chroma_format = decoded.chroma_format;
  image.matrix = decoded.matrix;
  image.full_range = decoded.full_range;
  image.layout = decoded.layout;
  image.planes = std::move(decoded.planes);
  image.strides = std::move(decoded.strides);
}

void applyReferenceDiff(int frame, ImageData& image, std::string& error) {
  if (!g_app.show_diff || g_app.reference_path.empty()) return;
  const size_t index = static_cast<size_t>(frame);
  if (index >= g_app.stream.frames().size()) return;
  const FrameInfo& info = g_app.stream.frames()[index];
  if (info.display_index < 0) return;
  bs::YuvLayout layout = image.layout;
  int chroma = image.chroma_format;
  int depth = image.bit_depth;
  bs::ReferenceYuv reference;
  if (!reference.open(utf8(g_app.reference_path), layout, image.width,
                      image.height, error))
    return;
  std::vector<uint8_t> storage;
  bs::YuvFrameView view;
  if (!reference.readFrame(info.display_index, storage, view, error)) return;
  if (view.bit_depth != depth || view.chroma_format != chroma) return;
  YuvFrameView test;
  test.bit_depth = depth;
  test.chroma_format = chroma;
  const size_t bytes = depth > 8 ? 2 : 1;
  for (int p = 0; p < 3; p++) {
    const int pw = p == 0 ? image.width
                          : (chroma == 3 ? image.width : (image.width + 1) / 2);
    const int ph = p == 0
                       ? image.height
                       : (chroma == 1 ? (image.height + 1) / 2 : image.height);
    test.planes[p] = {image.planes[static_cast<size_t>(p)].data(),
                      pw * static_cast<int>(bytes), pw, ph};
  }
  bs::makeDiffImage(test, view, image.bgra);
  image.planes.clear();
  image.strides.clear();
}

#endif

void applyPreviewColour() {
#ifdef BS_HAVE_FFMPEG
  if (g_app.playing) stopPlayback(false);
  if (!g_app.media) return;
  int matrix = g_app.preview_matrix;
  if (matrix < 0) {
    matrix = g_app.stream.colourDescription().present
                 ? g_app.stream.colourDescription().matrix
                 : 1;
  }
  bool full_range = g_app.preview_range < 0 ? g_app.stream.videoFullRange()
                                            : g_app.preview_range == 1;
  if (g_app.preview_matrix < 0 && g_app.preview_range < 0)
    g_app.media->clearPreviewColour();
  else
    g_app.media->setPreviewColour(matrix, full_range);
  g_app.preview_epoch.fetch_add(1);
  g_app.video_frame = -1;
  if (g_app.current_frame >= 0) requestVideo(g_app.current_frame);
#endif
}

void createMenu(HWND hwnd) {
  HMENU menu = CreateMenu();
  HMENU file = CreatePopupMenu();
  AppendMenuW(file, MF_STRING, IDM_FILE_OPEN,
              tr(L"&Open...\tCtrl+O", L"打开(&O)...\tCtrl+O"));
  AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(file, MF_STRING, IDM_FILE_EXPORT_FRAMES,
              tr(L"Export &Frame List (CSV)...\tCtrl+E",
                 L"导出帧列表 CSV(&F)...\tCtrl+E"));
  AppendMenuW(file, MF_STRING, IDM_FILE_EXPORT_NALS,
              tr(L"Export &NAL List (CSV)...", L"导出 NAL 列表 CSV(&N)..."));
  AppendMenuW(file, MF_STRING, IDM_FILE_EXPORT_CPB,
              tr(L"Export &CPB Model (CSV)...", L"导出 CPB 模型 CSV(&C)..."));
  AppendMenuW(
      file, MF_STRING, IDM_FILE_EXPORT_QUALITY,
      tr(L"Export &Quality Metrics (CSV)...", L"导出质量指标 CSV(&M)..."));
  AppendMenuW(
      file, MF_STRING, IDM_FILE_EXPORT_BOOKMARKS,
      tr(L"Export &Bookmarked Frames (CSV)...", L"导出书签帧 CSV(&B)..."));
  AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(
      file, MF_STRING, IDM_FILE_EXPORT_IMAGE,
      tr(L"Export Frame &Image (PNG/BMP)...", L"导出当前画面 PNG/BMP(&I)..."));
  AppendMenuW(file, MF_STRING, IDM_FILE_EXPORT_YUV,
              tr(L"Export Frame &YUV...", L"导出当前帧 YUV(&Y)..."));
  AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(file, MF_STRING, IDM_FILE_COMPARE,
              tr(L"&Compare Streams...", L"码流对比(&C)..."));
  AppendMenuW(file, MF_STRING, IDM_FILE_REFERENCE,
              tr(L"Load Reference &YUV...", L"加载参考 YUV(&Y)..."));
  AppendMenuW(file, MF_STRING, IDM_FILE_YUV_VIEWER,
              tr(L"YUV &Viewer...", L"YUV 查看器(&V)..."));
  HMENU recent = CreatePopupMenu();
  const int max_recent = 10;
  for (size_t i = 0;
       i < g_app.recent_files.size() && static_cast<int>(i) < max_recent; i++) {
    const size_t cut = g_app.recent_files[i].find_last_of(L"\\/");
    const std::wstring name = cut == std::wstring::npos
                                  ? g_app.recent_files[i]
                                  : g_app.recent_files[i].substr(cut + 1);
    wchar_t label[600];
    swprintf(label, 600, L"%d  %s    %s", static_cast<int>(i) + 1, name.c_str(),
             g_app.recent_files[i].c_str());
    AppendMenuW(recent, MF_STRING, static_cast<UINT>(IDM_FILE_RECENT_BASE + i),
                label);
  }
  if (g_app.recent_files.empty())
    AppendMenuW(recent, MF_STRING | MF_GRAYED, 0, tr(L"(none)", L"（无）"));
  else
    AppendMenuW(recent, MF_SEPARATOR, 0, nullptr);
  if (!g_app.recent_files.empty())
    AppendMenuW(recent, MF_STRING, IDM_FILE_RECENT_CLEAR,
                tr(L"&Clear List", L"清除列表(&C)"));
  AppendMenuW(file, MF_POPUP, reinterpret_cast<UINT_PTR>(recent),
              tr(L"&Recent Files", L"最近文件(&R)"));
  const bool can_resume =
      !g_app.session_path.empty() && g_app.session_path != g_app.path;
  AppendMenuW(file, MF_STRING | (can_resume ? 0 : MF_GRAYED),
              IDM_FILE_SESSION_RESTORE,
              tr(L"&Resume Last Session", L"恢复上次会话(&U)"));
  AppendMenuW(file, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(file, MF_STRING, IDM_FILE_EXIT, tr(L"E&xit", L"退出(&X)"));
  AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(file),
              tr(L"&File", L"文件(&F)"));

  HMENU view = CreatePopupMenu();
  AppendMenuW(view, MF_STRING, IDM_VIEW_PREV,
              tr(L"&Previous Frame\tAlt+Left", L"上一帧(&P)\tAlt+Left"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_NEXT,
              tr(L"&Next Frame\tAlt+Right", L"下一帧(&N)\tAlt+Right"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_PLAY,
              tr(L"&Play / Pause\tF8", L"播放 / 暂停(&P)\tF8"));
  HMENU speed = CreatePopupMenu();
  AppendMenuW(speed, MF_STRING, IDM_VIEW_SPEED_025, L"0.25x");
  AppendMenuW(speed, MF_STRING, IDM_VIEW_SPEED_050, L"0.5x");
  AppendMenuW(speed, MF_STRING, IDM_VIEW_SPEED_100, L"1x");
  AppendMenuW(speed, MF_STRING, IDM_VIEW_SPEED_150, L"1.5x");
  AppendMenuW(speed, MF_STRING, IDM_VIEW_SPEED_200, L"2x");
  AppendMenuW(speed, MF_STRING, IDM_VIEW_SPEED_400, L"4x");
  const int speed_percent = g_app.play_speed_percent.load();
  const int speed_id = speed_percent <= 25    ? IDM_VIEW_SPEED_025
                       : speed_percent <= 50  ? IDM_VIEW_SPEED_050
                       : speed_percent <= 100 ? IDM_VIEW_SPEED_100
                       : speed_percent <= 150 ? IDM_VIEW_SPEED_150
                       : speed_percent <= 200 ? IDM_VIEW_SPEED_200
                                              : IDM_VIEW_SPEED_400;
  CheckMenuRadioItem(speed, IDM_VIEW_SPEED_025, IDM_VIEW_SPEED_400, speed_id,
                     MF_BYCOMMAND);
  AppendMenuW(view, MF_POPUP, reinterpret_cast<UINT_PTR>(speed),
              tr(L"Playback &Speed", L"播放速度(&S)"));
  AppendMenuW(view, MF_STRING | (g_app.play_loop.load() ? MF_CHECKED : 0),
              IDM_VIEW_LOOP, tr(L"&Loop Playback", L"循环播放(&L)"));
  AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(view, MF_STRING, IDM_VIEW_AB_START,
              tr(L"Set Loop &A\tF6", L"设置 A 点(&A)\tF6"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_AB_END,
              tr(L"Set Loop &B\tF7", L"设置 B 点(&B)\tF7"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_AB_CLEAR,
              tr(L"Clear A-&B Loop", L"清除 A-B 循环(&B)"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_BOOKMARK,
              tr(L"&Bookmark Frame\tCtrl+M", L"标记当前帧(&B)\tCtrl+M"));
  AppendMenuW(
      view, MF_STRING, IDM_VIEW_BOOKMARK_NOTE,
      tr(L"Bookmark &Note...\tCtrl+Shift+M", L"书签备注(&N)...\tCtrl+Shift+M"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_PREV_BOOKMARK,
              tr(L"Previous Bookmark\tShift+F2", L"上一个书签\tShift+F2"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_NEXT_BOOKMARK,
              tr(L"Next Bookmark\tF2", L"下一个书签\tF2"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_CLEAR_BOOKMARKS,
              tr(L"Clear &Bookmarks", L"清除书签(&B)"));
  AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(view, MF_STRING | (g_app.frozen ? MF_CHECKED : MF_UNCHECKED),
              IDM_VIEW_FREEZE, tr(L"&Freeze Frame\tF4", L"冻结画面(&F)\tF4"));
  AppendMenuW(view,
              MF_STRING | (g_app.overlay_frozen ? MF_CHECKED : MF_UNCHECKED),
              IDM_VIEW_FROZEN_OVERLAY,
              tr(L"Overlay Frozen Frame 50%", L"叠加冻结帧 50%"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_CLEAR_FROZEN,
              tr(L"Clear Frozen Frame", L"清除冻结帧"));
  AppendMenuW(
      view,
      MF_STRING | (g_app.video_view.snapping() ? MF_CHECKED : MF_UNCHECKED),
      IDM_VIEW_SNAP_BLOCKS, tr(L"Snap Probe to MB/CTU", L"探针吸附到宏块/CTU"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_CLEAR_MARKERS,
              tr(L"Clear Probe Markers", L"清除探针标记"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_COPY_PROBE,
              tr(L"Copy Probe Values\tCtrl+C", L"复制探针数值\tCtrl+C"));
  AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(view, MF_STRING, IDM_VIEW_FILTER,
              tr(L"&Find...\tCtrl+F", L"搜索(&F)...\tCtrl+F"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_FIND_NEXT,
              tr(L"Find &Next\tF3", L"查找下一个(&N)\tF3"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_FIND_PREV,
              tr(L"Find &Previous\tShift+F3", L"查找上一个(&P)\tShift+F3"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_JUMP,
              tr(L"&Go to...\tCtrl+G", L"跳转(&G)...\tCtrl+G"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_GOTO_POC,
              tr(L"Go to &POC...", L"跳转到 POC(&P)..."));
  AppendMenuW(view, MF_STRING, IDM_VIEW_GOTO_DISPLAY,
              tr(L"Go to &Display Index...", L"跳转到显示序号(&D)..."));
  AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(
      view, MF_STRING, IDM_VIEW_PREV_KEY,
      tr(L"Previous &Keyframe\tShift+Left", L"上一个关键帧(&K)\tShift+Left"));
  AppendMenuW(
      view, MF_STRING, IDM_VIEW_NEXT_KEY,
      tr(L"Next K&eyframe\tShift+Right", L"下一个关键帧(&E)\tShift+Right"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_PREV_GOP,
              tr(L"Previous &GOP", L"上一个 GOP(&G)"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_NEXT_GOP,
              tr(L"Next G&OP", L"下一个 GOP(&O)"));
  AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(view, MF_STRING, IDM_VIEW_CHART_SIZE,
              tr(L"Chart: &Frame Size", L"图表：帧大小(&F)"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_CHART_CPB,
              tr(L"Chart: &CPB Occupancy", L"图表：CPB 占用(&C)"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_CHART_BITS,
              tr(L"Chart: &Bit Allocation", L"图表：比特分配(&B)"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_CHART_QUALITY,
              tr(L"Chart: &Quality Metrics", L"图表：质量指标(&Q)"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_CHART_RESET_ZOOM,
              tr(L"Chart: &Reset Zoom", L"图表：重置缩放(&R)"));
  AppendMenuW(
      view,
      MF_STRING | (g_app.chart.anomalyMarkers() ? MF_CHECKED : MF_UNCHECKED),
      IDM_VIEW_CHART_ANOMALIES,
      tr(L"Chart: &Anomaly Markers", L"图表：异常标记(&A)"));
  HMENU bitwin = CreatePopupMenu();
  AppendMenuW(bitwin, MF_STRING, IDM_VIEW_BITWIN_1, L"1 s");
  AppendMenuW(bitwin, MF_STRING, IDM_VIEW_BITWIN_2, L"2 s");
  AppendMenuW(bitwin, MF_STRING, IDM_VIEW_BITWIN_5, L"5 s");
  CheckMenuRadioItem(bitwin, IDM_VIEW_BITWIN_1, IDM_VIEW_BITWIN_5,
                     IDM_VIEW_BITWIN_1, MF_BYCOMMAND);
  AppendMenuW(view, MF_POPUP, reinterpret_cast<UINT_PTR>(bitwin),
              tr(L"Bitrate &Window", L"码率窗口(&W)"));
  HMENU component = CreatePopupMenu();
  AppendMenuW(component, MF_STRING, IDM_VIEW_COMP_COLOUR,
              tr(L"Colour (YUV)", L"彩色（YUV）"));
  AppendMenuW(component, MF_STRING, IDM_VIEW_COMP_Y, L"Y");
  AppendMenuW(component, MF_STRING, IDM_VIEW_COMP_CB, L"Cb");
  AppendMenuW(component, MF_STRING, IDM_VIEW_COMP_CR, L"Cr");
  CheckMenuRadioItem(component, IDM_VIEW_COMP_COLOUR, IDM_VIEW_COMP_CR,
                     IDM_VIEW_COMP_COLOUR, MF_BYCOMMAND);
  AppendMenuW(view, MF_POPUP, reinterpret_cast<UINT_PTR>(component),
              tr(L"Video &Component", L"视频分量(&C)"));
  AppendMenuW(view, MF_STRING | (g_app.show_overlay ? MF_CHECKED : 0),
              IDM_VIEW_OVERLAY,
              tr(L"Slice/&Tile Overlay", L"Slice/Tile 叠加(&T)"));
  AppendMenuW(view, MF_STRING | (g_app.show_qp ? MF_CHECKED : 0),
              IDM_VIEW_QP_HEATMAP, tr(L"&QP Heatmap", L"QP 热力图(&Q)"));
  AppendMenuW(view, MF_STRING | (g_app.show_diff ? MF_CHECKED : 0),
              IDM_VIEW_DIFF, tr(L"&Difference View", L"差异视图(&D)"));
  AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(view, MF_STRING, IDM_VIEW_ZOOM_IN,
              tr(L"Zoom &In\tCtrl++", L"放大(&I)\tCtrl++"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_ZOOM_OUT,
              tr(L"Zoom &Out\tCtrl+-", L"缩小(&O)\tCtrl+-"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_ZOOM_FIT,
              tr(L"&Fit to Window\tCtrl+0", L"适应窗口(&F)\tCtrl+0"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_ZOOM_ACTUAL,
              tr(L"&Actual Size\tCtrl+1", L"实际大小(&A)\tCtrl+1"));
  AppendMenuW(
      view,
      MF_STRING | (g_app.video_view.crosshair() ? MF_CHECKED : MF_UNCHECKED),
      IDM_VIEW_CROSSHAIR, tr(L"Probe &Crosshair", L"探针十字线(&C)"));
  AppendMenuW(
      view,
      MF_STRING | (g_app.video_view.magnifier() ? MF_CHECKED : MF_UNCHECKED),
      IDM_VIEW_MAGNIFIER, tr(L"Probe &Magnifier", L"探针放大镜(&M)"));
  AppendMenuW(view, MF_STRING | (g_app.fullscreen ? MF_CHECKED : MF_UNCHECKED),
              IDM_VIEW_FULLSCREEN, tr(L"&Fullscreen\tF11", L"全屏(&F)\tF11"));
  AppendMenuW(view, MF_STRING, IDM_VIEW_CONFORMANCE,
              tr(L"&Conformance Report...", L"合规检查(&C)..."));
  CheckMenuRadioItem(view, IDM_VIEW_CHART_SIZE, IDM_VIEW_CHART_CPB,
                     IDM_VIEW_CHART_SIZE, MF_BYCOMMAND);

  HMENU matrix = CreatePopupMenu();
  AppendMenuW(matrix, MF_STRING, IDM_VIEW_MATRIX_AUTO,
              tr(L"Auto (VUI)", L"自动（VUI）"));
  AppendMenuW(matrix, MF_STRING, IDM_VIEW_MATRIX_601, L"BT.601");
  AppendMenuW(matrix, MF_STRING, IDM_VIEW_MATRIX_709, L"BT.709");
  AppendMenuW(matrix, MF_STRING, IDM_VIEW_MATRIX_2020, L"BT.2020");
  AppendMenuW(view, MF_POPUP, reinterpret_cast<UINT_PTR>(matrix),
              tr(L"Colour &Matrix", L"色彩矩阵(&M)"));

  HMENU range = CreatePopupMenu();
  AppendMenuW(range, MF_STRING, IDM_VIEW_RANGE_AUTO,
              tr(L"Auto (VUI)", L"自动（VUI）"));
  AppendMenuW(range, MF_STRING, IDM_VIEW_RANGE_LIMITED,
              tr(L"Limited", L"Limited"));
  AppendMenuW(range, MF_STRING, IDM_VIEW_RANGE_FULL, tr(L"Full", L"Full"));
  AppendMenuW(view, MF_POPUP, reinterpret_cast<UINT_PTR>(range),
              tr(L"Colour &Range", L"色彩范围(&R)"));
  AppendMenuW(view, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(view, MF_STRING, IDM_VIEW_RELOAD,
              tr(L"&Reload\tF5", L"重新加载(&R)\tF5"));
  AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(view),
              tr(L"&View", L"视图(&V)"));

  // Workspace presets: switch, save over the active one, reset defaults or
  // create a new named preset from the current layout.
  HMENU workspaces = CreatePopupMenu();
  for (size_t i = 0; i < g_app.workspace_names.size(); i++) {
    const std::wstring& name = g_app.workspace_names[i];
    UINT flags = MF_STRING;
    if (name == g_app.workspace) flags |= MF_CHECKED;
    AppendMenuW(workspaces, flags, 2400 + static_cast<UINT>(i), name.c_str());
  }
  AppendMenuW(workspaces, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(workspaces, MF_STRING, IDM_VIEW_WORKSPACE_SAVE,
              tr(L"&Save Layout\tCtrl+Shift+S", L"保存布局(&S)\tCtrl+Shift+S"));
  AppendMenuW(workspaces, MF_STRING, IDM_VIEW_WORKSPACE_ADD,
              tr(L"&New Workspace...", L"新建工作区(&N)..."));
  AppendMenuW(workspaces, MF_STRING, IDM_VIEW_WORKSPACE_RESET,
              tr(L"&Reset Defaults", L"恢复默认(&R)"));
  AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(workspaces),
              tr(L"&Workspace", L"工作区(&W)"));

  HMENU appearance = CreatePopupMenu();
  AppendMenuW(
      appearance, MF_STRING | (g_app.dark_theme ? MF_CHECKED : MF_UNCHECKED),
      IDM_VIEW_DARK_THEME, tr(L"&Dark Theme\tCtrl+D", L"暗色主题(&D)\tCtrl+D"));
  AppendMenuW(appearance, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(appearance, MF_STRING, IDM_VIEW_FONT_INC,
              tr(L"Font Size &Up\tCtrl+=", L"增大字体(&U)\tCtrl+="));
  AppendMenuW(appearance, MF_STRING, IDM_VIEW_FONT_DEC,
              tr(L"Font Size &Down\tCtrl+-", L"减小字体(&D)\tCtrl+-"));
  AppendMenuW(appearance, MF_STRING, IDM_VIEW_FONT_DEFAULT,
              tr(L"&Default Font Size\tCtrl+9", L"默认字体(&F)\tCtrl+9"));
  wchar_t font_label[64];
  swprintf(font_label, 64, tr(L"Font: %d%%", L"字体：%d%%"), g_app.font_scale);
  AppendMenuW(appearance, MF_SEPARATOR | MF_GRAYED, 0, nullptr);
  AppendMenuW(appearance, MF_STRING | MF_GRAYED, 0, font_label);
  AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(appearance),
              tr(L"Appearance", L"外观(&A)"));

  HMENU lang = CreatePopupMenu();
  AppendMenuW(lang, MF_STRING | (language() == Lang::En ? MF_CHECKED : 0),
              IDM_LANG_EN, L"&English");
  AppendMenuW(lang, MF_STRING | (language() == Lang::Zh ? MF_CHECKED : 0),
              IDM_LANG_ZH, L"简体中文(&C)");
  AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(lang),
              tr(L"&Language", L"语言(&L)"));

  HMENU help = CreatePopupMenu();
  AppendMenuW(help, MF_STRING, IDM_HELP_ABOUT, tr(L"&About", L"关于(&A)"));
  AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(help),
              tr(L"&Help", L"帮助(&H)"));

  SetMenu(hwnd, menu);
}

HWND makeButton(HWND parent, const wchar_t* text, int id) {
  HWND h = CreateWindowExW(
      0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 0, 0, 0, 0,
      parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_app.inst,
      nullptr);
  SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()), TRUE);
  return h;
}

HWND makeLabel(HWND parent, const wchar_t* text, int id) {
  HWND h = CreateWindowExW(
      0, L"STATIC", text,
      WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS, 0, 0,
      0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
      g_app.inst, nullptr);
  SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()), TRUE);
  return h;
}

HWND makeCheck(HWND parent, const wchar_t* text, int id) {
  HWND h = CreateWindowExW(
      0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX | WS_TABSTOP,
      0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
      g_app.inst, nullptr);
  SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()), TRUE);
  return h;
}

HWND makeEdit(HWND parent, int id, const wchar_t* cue) {
  HWND h = CreateWindowExW(
      WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0,
      0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
      g_app.inst, nullptr);
  SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()), TRUE);
  SendMessageW(h, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(cue));
  return h;
}

bool readFileW(const std::wstring& path, std::vector<uint8_t>& out,
               std::string& error) {
  HANDLE file =
      CreateFileW(path.c_str(), GENERIC_READ,
                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    error = "cannot open file";
    return false;
  }
  LARGE_INTEGER size = {};
  if (!GetFileSizeEx(file, &size) || size.QuadPart < 0) {
    CloseHandle(file);
    error = "cannot determine file size";
    return false;
  }
  if (size.QuadPart > 512LL * 1024 * 1024) {
    CloseHandle(file);
    error = "file too large (limit 512 MiB for in-memory analysis)";
    return false;
  }
  out.resize(static_cast<size_t>(size.QuadPart));
  size_t total = 0;
  while (total < out.size()) {
    DWORD chunk =
        static_cast<DWORD>(std::min<size_t>(out.size() - total, 1u << 20));
    DWORD got = 0;
    if (!ReadFile(file, out.data() + total, chunk, &got, nullptr) || got == 0)
      break;
    total += got;
  }
  CloseHandle(file);
  if (total != out.size()) {
    error = "short read";
    return false;
  }
  return true;
}

bool writeFileW(const std::wstring& path, const std::string& data) {
  HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  size_t offset = 0;
  while (offset < data.size()) {
    DWORD chunk =
        static_cast<DWORD>(std::min<size_t>(data.size() - offset, 1u << 20));
    DWORD written = 0;
    if (!WriteFile(file, data.data() + offset, chunk, &written, nullptr) ||
        written == 0)
      break;
    offset += written;
  }
  CloseHandle(file);
  return offset == data.size();
}

std::wstring settingsPath() {
  wchar_t appdata[MAX_PATH] = {};
  DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
  if (n == 0 || n >= MAX_PATH) return std::wstring();
  std::wstring dir = std::wstring(appdata) + L"\\BitstreamInspector";
  CreateDirectoryW(dir.c_str(), nullptr);
  return dir + L"\\settings.ini";
}

static int readLanguageSetting(const std::wstring& path);

std::wstring workspaceSection(const std::wstring& name) {
  return L"workspace." + name;
}

int workspaceValue(const std::wstring& path, const std::wstring& name,
                   const wchar_t* key, int fallback) {
  wchar_t buffer[32] = {};
  GetPrivateProfileStringW(workspaceSection(name).c_str(), key, L"", buffer, 32,
                           path.c_str());
  if (buffer[0] == 0) return fallback;
  return _wtoi(buffer);
}

void loadWorkspaceNames(const std::wstring& path) {
  g_app.workspace_names.clear();
  wchar_t names[1024] = {};
  GetPrivateProfileStringW(L"workspaces", L"names", L"Default", names, 1024,
                           path.c_str());
  std::wstring text = names;
  size_t pos = 0;
  while (pos <= text.size()) {
    const size_t sep = text.find(L';', pos);
    const std::wstring name =
        text.substr(pos, sep == std::wstring::npos ? sep : sep - pos);
    if (!name.empty() &&
        std::find(g_app.workspace_names.begin(), g_app.workspace_names.end(),
                  name) == g_app.workspace_names.end())
      g_app.workspace_names.push_back(name);
    if (sep == std::wstring::npos) break;
    pos = sep + 1;
  }
  if (g_app.workspace_names.empty())
    g_app.workspace_names.push_back(L"Default");
  wchar_t active[128] = {};
  GetPrivateProfileStringW(L"workspaces", L"active", L"Default", active, 128,
                           path.c_str());
  g_app.workspace = active;
  if (std::find(g_app.workspace_names.begin(), g_app.workspace_names.end(),
                g_app.workspace) == g_app.workspace_names.end())
    g_app.workspace_names.push_back(g_app.workspace);
}

void loadSettings() {
  std::wstring path = settingsPath();
  if (path.empty()) return;

  int lang = readLanguageSetting(path);
  setLanguage(lang == 2 ? Lang::Zh : Lang::En);

  g_app.dark_theme =
      GetPrivateProfileIntW(L"ui", L"dark_theme", 0, path.c_str()) != 0;
  setDarkTheme(g_app.dark_theme);
  int scale = GetPrivateProfileIntW(L"ui", L"font_scale", 100, path.c_str());
  if (scale < 75 || scale > 200) scale = 100;
  g_app.font_scale = scale;
  setUiFontScale(scale);

  loadWorkspaceNames(path);

  g_app.recent_files.clear();
  wchar_t recent[4096] = {};
  GetPrivateProfileStringW(L"history", L"recent", L"", recent, 4096,
                           path.c_str());
  std::wstring text = recent;
  size_t pos = 0;
  while (pos < text.size() && g_app.recent_files.size() < 10) {
    const size_t sep = text.find(L'|', pos);
    const std::wstring item =
        text.substr(pos, sep == std::wstring::npos ? sep : sep - pos);
    if (!item.empty()) g_app.recent_files.push_back(item);
    if (sep == std::wstring::npos) break;
    pos = sep + 1;
  }
  wchar_t session[4096] = {};
  GetPrivateProfileStringW(L"history", L"session", L"", session, 4096,
                           path.c_str());
  g_app.session_path = session;
  g_app.session_frame =
      GetPrivateProfileIntW(L"history", L"session_frame", -1, path.c_str());
  int left = workspaceValue(
      path, g_app.workspace, L"left_percent",
      GetPrivateProfileIntW(L"layout", L"left_percent", 43, path.c_str()));
  int tree = workspaceValue(
      path, g_app.workspace, L"tree_percent",
      GetPrivateProfileIntW(L"layout", L"tree_percent", 55, path.c_str()));
  if (left < 25 || left > 70) left = 43;
  if (tree < 20 || tree > 85) tree = 55;
  g_app.left_ratio = static_cast<float>(left) / 100.0f;
  g_app.tree_ratio = static_cast<float>(tree) / 100.0f;
  g_app.bit_window_sec =
      workspaceValue(path, g_app.workspace, L"bit_window", 1);
  if (g_app.bit_window_sec != 1 && g_app.bit_window_sec != 2 &&
      g_app.bit_window_sec != 5)
    g_app.bit_window_sec = 1;
}

static int readLanguageSetting(const std::wstring& path) {
  return GetPrivateProfileIntW(L"ui", L"language", 1, path.c_str());
}

void saveWorkspace(const std::wstring& path, const std::wstring& name) {
  const std::wstring section = workspaceSection(name);
  int left = 43;
  int tree = 55;
  int bit = 1;
  if (name == g_app.workspace) {
    left = static_cast<int>(g_app.left_ratio * 100.0f + 0.5f);
    tree = static_cast<int>(g_app.tree_ratio * 100.0f + 0.5f);
    bit = g_app.bit_window_sec;
  } else {
    left = workspaceValue(path, name, L"left_percent", 43);
    tree = workspaceValue(path, name, L"tree_percent", 55);
    bit = workspaceValue(path, name, L"bit_window", 1);
  }
  WritePrivateProfileStringW(section.c_str(), L"left_percent",
                             std::to_wstring(left).c_str(), path.c_str());
  WritePrivateProfileStringW(section.c_str(), L"tree_percent",
                             std::to_wstring(tree).c_str(), path.c_str());
  WritePrivateProfileStringW(section.c_str(), L"bit_window",
                             std::to_wstring(bit).c_str(), path.c_str());
}

void saveSettings() {
  std::wstring path = settingsPath();
  if (path.empty()) return;
  std::wstring left =
      std::to_wstring(static_cast<int>(g_app.left_ratio * 100.0f + 0.5f));
  std::wstring tree =
      std::to_wstring(static_cast<int>(g_app.tree_ratio * 100.0f + 0.5f));
  WritePrivateProfileStringW(L"layout", L"left_percent", left.c_str(),
                             path.c_str());
  WritePrivateProfileStringW(L"layout", L"tree_percent", tree.c_str(),
                             path.c_str());
  std::wstring lang = std::to_wstring(language() == Lang::Zh ? 2 : 1);
  WritePrivateProfileStringW(L"ui", L"language", lang.c_str(), path.c_str());
  WritePrivateProfileStringW(L"ui", L"dark_theme",
                             g_app.dark_theme ? L"1" : L"0", path.c_str());
  WritePrivateProfileStringW(L"ui", L"font_scale",
                             std::to_wstring(g_app.font_scale).c_str(),
                             path.c_str());
  std::wstring names;
  for (const std::wstring& name : g_app.workspace_names)
    names += (names.empty() ? L"" : L";") + name;
  WritePrivateProfileStringW(L"workspaces", L"names", names.c_str(),
                             path.c_str());
  WritePrivateProfileStringW(L"workspaces", L"active", g_app.workspace.c_str(),
                             path.c_str());
  for (const std::wstring& name : g_app.workspace_names)
    saveWorkspace(path, name);
  std::wstring recent;
  for (const std::wstring& item : g_app.recent_files)
    recent += (recent.empty() ? L"" : L"|") + item;
  WritePrivateProfileStringW(L"history", L"recent", recent.c_str(),
                             path.c_str());
  WritePrivateProfileStringW(L"history", L"session", g_app.session_path.c_str(),
                             path.c_str());
  const int session_frame = g_app.loaded && g_app.current_frame >= 0
                                ? g_app.current_frame
                                : g_app.session_frame;
  WritePrivateProfileStringW(L"history", L"session_frame",
                             std::to_wstring(session_frame).c_str(),
                             path.c_str());
}

void updateStatus() {
  if (!g_app.status) return;
  std::wstring left;
  if (!g_app.loaded) {
    left = tr(L"No file loaded", L"未打开文件");
  } else {
    left = baseName(g_app.path) + L"  |  " + wide(g_app.stream.streamSummary());
  }
  if (g_app.loaded && g_app.frame_list.filter().active) {
    left += L"  |  " + std::to_wstring(g_app.frame_list.visibleCount()) + L"/" +
            std::to_wstring(g_app.stream.frames().size());
  }
  if (g_app.loaded && g_app.current_frame >= 0) {
    auto note = g_app.bookmark_notes.find(g_app.current_frame);
    if (note != g_app.bookmark_notes.end() && !note->second.empty())
      left += L"  |  ★ " + note->second;
  }
  SendMessageW(g_app.status, SB_SETTEXTW, 0,
               reinterpret_cast<LPARAM>(left.c_str()));

  std::wstring mid;
  std::wstring right;
  if (g_app.loaded && g_app.current_frame >= 0 &&
      g_app.current_frame < static_cast<int>(g_app.stream.frames().size())) {
    const FrameInfo& f =
        g_app.stream.frames()[static_cast<size_t>(g_app.current_frame)];
    mid = std::wstring(tr(L"frame ", L"帧 ")) +
          std::to_wstring(g_app.current_frame + 1) + L"/" +
          std::to_wstring(g_app.stream.frames().size()) + L"   " +
          wide(g_app.stream.frameTypeName(f)) + L"   POC " +
          std::to_wstring(f.poc) + L"   QP " + std::to_wstring(f.qp) + L"   " +
          std::to_wstring(f.byte_size) + tr(L" B", L" 字节");
    if (f.hdr10plus.present) {
      wchar_t hdr[96];
      const int maxscl = std::max({f.hdr10plus.maxscl[0], f.hdr10plus.maxscl[1],
                                   f.hdr10plus.maxscl[2]});
      swprintf(
          hdr, 96, L" | HDR10+ ITM %.0f nits  maxscl %.3f",
          static_cast<double>(f.hdr10plus.targeted_max_luminance_raw) / 10000.0,
          static_cast<double>(maxscl) / 100000.0);
      mid += hdr;
    }
    if (f.refs.computed) {
      mid += tr(L"   |   L0 ", L"   |   L0 ");
      for (size_t i = 0; i < f.refs.l0_pocs.size(); i++)
        mid += (i ? L"," : L"") + std::to_wstring(f.refs.l0_pocs[i]);
      if (!f.refs.l1_pocs.empty()) {
        mid += L"   L1 ";
        for (size_t i = 0; i < f.refs.l1_pocs.size(); i++)
          mid += (i ? L"," : L"") + std::to_wstring(f.refs.l1_pocs[i]);
      }
      mid += tr(L"   DPB ", L"   DPB ") + std::to_wstring(f.refs.dpb_count);
      if (!f.refs.missing_pocs.empty())
        mid += tr(L"   missing ", L"   缺失 ") +
               std::to_wstring(f.refs.missing_pocs.size());
    }
    if (!g_app.slice_summary.empty()) mid += L"   |   " + g_app.slice_summary;

    SyntaxTree::Selection sel = g_app.syntax_tree.selection();
    if (sel.nal < g_app.stream.nals().size()) {
      const NalEntry& nal = g_app.stream.nals()[sel.nal];
      right += tr(L"NAL ", L"NAL ") + std::to_wstring(sel.nal) + L" " +
               shortNalName(g_app.stream, nal);
      if (sel.bit_len)
        right += tr(L"  bits ", L"  位 ") + std::to_wstring(sel.bit_pos) +
                 L".." + std::to_wstring(sel.bit_pos + sel.bit_len - 1);
      right += L"   ";
    }
    if (g_app.frame_list.hasBookmark(g_app.current_frame)) right += L"★ ";
    if (g_app.ab_start >= 0 && g_app.ab_end >= 0) {
      right += tr(L"A-B ", L"A-B ") + std::to_wstring(g_app.ab_start + 1) +
               L"-" + std::to_wstring(g_app.ab_end + 1) + L"   ";
    }
    if (g_app.frozen)
      right += tr(L"FROZEN", L"已冻结");
    else if (g_app.overlay_frozen)
      right += tr(L"overlay 50%", L"叠加 50%");
    auto marker_it = g_app.frame_markers.find(g_app.current_frame);
    if (marker_it != g_app.frame_markers.end() && !marker_it->second.empty()) {
      if (!right.empty()) right += L"   ";
      right +=
          tr(L"marks ", L"标记 ") + std::to_wstring(marker_it->second.size());
    }
  }
  SendMessageW(g_app.status, SB_SETTEXTW, 1,
               reinterpret_cast<LPARAM>(mid.c_str()));
  SendMessageW(g_app.status, SB_SETTEXTW, 2,
               reinterpret_cast<LPARAM>(right.c_str()));
}

void layout(HWND hwnd) {
  if (!g_app.hwnd || !g_app.status) return;
  if (g_app.fullscreen) {
    RECT client;
    GetClientRect(hwnd, &client);
    if (g_app.video_view.hwnd())
      MoveWindow(g_app.video_view.hwnd(), 0, 0, client.right, client.bottom,
                 TRUE);
    return;
  }
  SendMessageW(g_app.status, WM_SIZE, 0, 0);
  RECT rc;
  GetClientRect(hwnd, &rc);
  RECT sr;
  GetWindowRect(g_app.status, &sr);
  int status_h = sr.bottom - sr.top;

  const int pad = px(6);
  const int btn_h = px(28);
  int x = pad;
  int y = pad;
  MoveWindow(g_app.btn_open, x, y, px(88), btn_h, TRUE);
  x += px(88) + pad;
  MoveWindow(g_app.btn_prev, x, y, px(68), btn_h, TRUE);
  x += px(68) + pad;
  MoveWindow(g_app.btn_next, x, y, px(68), btn_h, TRUE);
  x += px(68) + pad;
  MoveWindow(g_app.btn_play, x, y, px(68), btn_h, TRUE);
  x += px(68) + pad;
  MoveWindow(g_app.btn_prev_key, x, y, px(70), btn_h, TRUE);
  x += px(70) + pad;
  MoveWindow(g_app.btn_next_key, x, y, px(70), btn_h, TRUE);
  x += px(70) + pad;
  int info_w = std::max(0, static_cast<int>(rc.right) - x - pad);
  MoveWindow(g_app.info, x, y, info_w, btn_h, TRUE);

  int top = y + btn_h + pad;
  const int bar_h = px(26);
  const int right = static_cast<int>(rc.right) - pad;
  const int go_x = right - px(44);
  const int jump_edit_x = go_x - px(4) - px(150);
  const int jump_label_x = jump_edit_x - px(28);
  // Row 1: global search on the left, go-to box on the right.
  const int find_x = pad + px(42);
  const int find_w = std::max(px(80), jump_label_x - px(8) - find_x);
  MoveWindow(g_app.find_label, pad, top, px(38), bar_h, TRUE);
  MoveWindow(g_app.find_edit, find_x, top, find_w, bar_h, TRUE);
  MoveWindow(g_app.jump_label, jump_label_x, top, px(26), bar_h, TRUE);
  MoveWindow(g_app.jump_edit, jump_edit_x, top, px(150), bar_h, TRUE);
  MoveWindow(g_app.jump_go, go_x, top, px(44), bar_h, TRUE);
  top += bar_h + pad;
  // Row 2: structured filter panel.
  int fx = pad;
  auto placeCheck = [&](HWND control, int width) {
    MoveWindow(control, fx, top, px(width), bar_h, TRUE);
    fx += px(width) + px(2);
  };
  placeCheck(g_app.filter_i, 40);
  placeCheck(g_app.filter_p, 40);
  placeCheck(g_app.filter_b, 40);
  placeCheck(g_app.filter_idr, 54);
  placeCheck(g_app.filter_irap, 62);
  placeCheck(g_app.filter_bookmarked, 70);
  MoveWindow(g_app.filter_label, fx, top, px(30), bar_h, TRUE);
  fx += px(30);
  MoveWindow(g_app.filter_nal, fx, top, px(72), bar_h, TRUE);
  fx += px(72) + px(4);
  MoveWindow(g_app.filter_qp_min, fx, top, px(54), bar_h, TRUE);
  fx += px(54) + px(2);
  MoveWindow(g_app.filter_qp_max, fx, top, px(54), bar_h, TRUE);
  fx += px(54) + px(11);
  MoveWindow(g_app.filter_size_min, fx, top, px(96), bar_h, TRUE);
  fx += px(96) + px(4);
  MoveWindow(g_app.filter_apply, fx, top, px(52), bar_h, TRUE);
  fx += px(52) + px(4);
  MoveWindow(g_app.filter_clear, fx, top, px(52), bar_h, TRUE);
  top += bar_h + pad;
  int timeline_h = px(24);
  if (g_app.timeline.hwnd())
    MoveWindow(g_app.timeline.hwnd(), pad, top,
               std::max(0, static_cast<int>(rc.right) - 2 * pad), timeline_h,
               TRUE);
  top += timeline_h + pad;
  int chart_h = px(150);
  int thumb_h = px(68);
  int bottom_limit = static_cast<int>(rc.bottom) - status_h;
  int chart_top = bottom_limit - pad - chart_h;
  int thumb_top = chart_top - pad - thumb_h;
  int list_h = thumb_top - pad - top;
  if (list_h < px(140)) {
    list_h = px(140);
    thumb_top = top + list_h + pad;
    chart_top = thumb_top + thumb_h + pad;
  }

  int content_w = static_cast<int>(rc.right) - 3 * pad;
  if (content_w < 1) content_w = 1;
  int left_w = static_cast<int>(content_w * g_app.left_ratio);
  int min_left = std::min(px(240), content_w / 3);
  int max_left = std::max(min_left, content_w - px(240));
  left_w = std::min(std::max(left_w, min_left), max_left);
  int right_x = pad + left_w + pad;
  int right_w = std::max(px(200), static_cast<int>(rc.right) - right_x - pad);

  int avail = std::max(1, list_h - pad);
  int tree_h = static_cast<int>(avail * g_app.tree_ratio);
  int min_tree = std::min(px(100), avail / 3);
  tree_h =
      std::min(std::max(tree_h, min_tree), std::max(min_tree, avail - px(80)));
  int hex_h = std::max(0, list_h - tree_h - pad);

  MoveWindow(g_app.frame_list.hwnd(), pad, top, left_w, list_h, TRUE);
  MoveWindow(g_app.syntax_tree.hwnd(), right_x, top, right_w, tree_h, TRUE);

  int panel_y = top + tree_h + pad;
  if (g_app.tabs) {
    MoveWindow(g_app.tabs, right_x, panel_y, right_w, hex_h, TRUE);
    RECT display = {0, 0, right_w, hex_h};
    TabCtrl_AdjustRect(g_app.tabs, FALSE, &display);
    int vx = right_x + display.left;
    int vy = panel_y + display.top;
    int vw = std::max(0, static_cast<int>(display.right - display.left));
    int vh = std::max(0, static_cast<int>(display.bottom - display.top));
    MoveWindow(g_app.hex_view.hwnd(), vx, vy, vw, vh, TRUE);
    MoveWindow(g_app.video_view.hwnd(), vx, vy, vw, vh, TRUE);
    MoveWindow(g_app.refs_view.hwnd(), vx, vy, vw, vh, TRUE);
    MoveWindow(g_app.deps_view.hwnd(), vx, vy, vw, vh, TRUE);
    ShowWindow(g_app.hex_view.hwnd(),
               g_app.active_tab == 0 ? SW_SHOW : SW_HIDE);
    ShowWindow(g_app.video_view.hwnd(),
               g_app.active_tab == 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(g_app.refs_view.hwnd(),
               g_app.active_tab == 2 ? SW_SHOW : SW_HIDE);
    ShowWindow(g_app.deps_view.hwnd(),
               g_app.active_tab == 3 ? SW_SHOW : SW_HIDE);
  }
  MoveWindow(g_app.thumbnails.hwnd(), pad, thumb_top,
             std::max(0, static_cast<int>(rc.right) - 2 * pad), thumb_h, TRUE);
  MoveWindow(g_app.chart.hwnd(), pad, chart_top,
             std::max(0, static_cast<int>(rc.right) - 2 * pad), chart_h, TRUE);

  g_app.content_top = top;
  g_app.list_height = list_h;
  g_app.split_left = {pad + left_w, top, pad + left_w + pad, top + list_h};
  g_app.split_mid = {right_x, top + tree_h, right_x + right_w,
                     top + tree_h + pad};

  int parts[3] = {static_cast<int>(rc.right) * 34 / 100,
                  static_cast<int>(rc.right) * 64 / 100, -1};
  SendMessageW(g_app.status, SB_SETPARTS, 3, reinterpret_cast<LPARAM>(parts));
  InvalidateRect(hwnd, nullptr, FALSE);
}

void applyThemeToControls(HWND hwnd);
void applyFontToControls(HWND hwnd);
bool promptText(HWND parent, const std::wstring& title,
                const std::wstring& label, const std::wstring& initial,
                std::wstring& out);

void applyThemeToControls(HWND hwnd) {
  const UiTheme& t = theme();
  HWND buttons[] = {g_app.btn_open,     g_app.btn_prev,     g_app.btn_next,
                    g_app.btn_play,     g_app.btn_prev_key, g_app.btn_next_key,
                    g_app.filter_apply, g_app.filter_clear, g_app.jump_go};
  for (HWND control : buttons) {
    if (!control) continue;
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()), TRUE);
    InvalidateRect(control, nullptr, TRUE);
  }
  HWND edits[] = {g_app.find_edit,       g_app.filter_nal,
                  g_app.filter_qp_min,   g_app.filter_qp_max,
                  g_app.filter_size_min, g_app.jump_edit};
  for (HWND control : edits) {
    if (!control) continue;
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()), TRUE);
    InvalidateRect(control, nullptr, TRUE);
  }
  HWND checks[] = {g_app.filter_i,    g_app.filter_p,
                   g_app.filter_b,    g_app.filter_idr,
                   g_app.filter_irap, g_app.filter_bookmarked};
  for (HWND control : checks) {
    if (!control) continue;
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()), TRUE);
    InvalidateRect(control, nullptr, TRUE);
  }
  HWND labels[] = {g_app.info, g_app.filter_label, g_app.jump_label,
                   g_app.find_label};
  for (HWND control : labels) {
    if (!control) continue;
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()), TRUE);
    InvalidateRect(control, nullptr, TRUE);
  }
  if (g_app.tabs)
    SendMessageW(g_app.tabs, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()),
                 TRUE);
  if (g_app.status)
    SendMessageW(g_app.status, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()),
                 TRUE);
  if (g_app.frame_list.hwnd())
    SendMessageW(g_app.frame_list.hwnd(), WM_SETFONT,
                 reinterpret_cast<WPARAM>(uiFont()), TRUE);
  if (g_app.frame_list.hwnd())
    ListView_SetBkColor(g_app.frame_list.hwnd(), t.window);
  if (g_app.frame_list.hwnd())
    ListView_SetTextBkColor(g_app.frame_list.hwnd(), t.window);
  if (g_app.frame_list.hwnd())
    ListView_SetTextColor(g_app.frame_list.hwnd(), t.text);
  if (g_app.syntax_tree.hwnd())
    TreeView_SetBkColor(g_app.syntax_tree.hwnd(), t.window);
  if (g_app.syntax_tree.hwnd())
    TreeView_SetTextColor(g_app.syntax_tree.hwnd(), t.text);
  if (g_app.refs_view.hwnd())
    SendMessageW(g_app.refs_view.hwnd(), WM_SETFONT,
                 reinterpret_cast<WPARAM>(uiFont()), TRUE);
  RedrawWindow(hwnd, nullptr, nullptr,
               RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void applyFontToControls(HWND hwnd) {
  (void)hwnd;
  if (g_app.frame_list.hwnd())
    SendMessageW(g_app.frame_list.hwnd(), WM_SETFONT,
                 reinterpret_cast<WPARAM>(uiFont()), TRUE);
  if (g_app.syntax_tree.hwnd())
    SendMessageW(g_app.syntax_tree.hwnd(), WM_SETFONT,
                 reinterpret_cast<WPARAM>(monoFont()), TRUE);
}

void refreshTheme() {
  setDarkTheme(g_app.dark_theme);
  if (!g_app.hwnd) return;
  applyThemeToControls(g_app.hwnd);
  applyFontToControls(g_app.hwnd);
  InvalidateRect(g_app.hwnd, nullptr, TRUE);
  HWND views[] = {g_app.hex_view.hwnd(),   g_app.chart.hwnd(),
                  g_app.deps_view.hwnd(),  g_app.syntax_tree.hwnd(),
                  g_app.frame_list.hwnd(), g_app.refs_view.hwnd(),
                  g_app.thumbnails.hwnd(), g_app.video_view.hwnd()};
  for (HWND view : views)
    if (view) InvalidateRect(view, nullptr, TRUE);
  updateStatus();
}

void setFontScale(int percent) {
  percent = std::min(std::max(percent, 75), 200);
  if (percent == g_app.font_scale) return;
  g_app.font_scale = percent;
  setUiFontScale(percent);
  refreshTheme();
}

void setDarkMode(bool dark) {
  if (g_app.dark_theme == dark) return;
  g_app.dark_theme = dark;
  refreshTheme();
}

void switchWorkspace(const std::wstring& name) {
  if (name == g_app.workspace) return;
  std::wstring path = settingsPath();
  if (!path.empty()) saveWorkspace(path, g_app.workspace);
  g_app.workspace = name;
  int left = 43, tree = 55;
  if (!path.empty()) {
    left = workspaceValue(path, name, L"left_percent", 43);
    tree = workspaceValue(path, name, L"tree_percent", 55);
    g_app.bit_window_sec = workspaceValue(path, name, L"bit_window", 1);
    if (g_app.bit_window_sec != 1 && g_app.bit_window_sec != 2 &&
        g_app.bit_window_sec != 5)
      g_app.bit_window_sec = 1;
  }
  if (left < 25 || left > 70) left = 43;
  if (tree < 20 || tree > 85) tree = 55;
  g_app.left_ratio = static_cast<float>(left) / 100.0f;
  g_app.tree_ratio = static_cast<float>(tree) / 100.0f;
  g_app.chart.setBitWindow(g_app.bit_window_sec);
  if (g_app.hwnd) layout(g_app.hwnd);
  saveSettings();
}

void resetWorkspaceDefaults() {
  g_app.left_ratio = 0.43f;
  g_app.tree_ratio = 0.55f;
  g_app.bit_window_sec = 1;
  g_app.chart.setBitWindow(g_app.bit_window_sec);
  if (g_app.hwnd) layout(g_app.hwnd);
  saveSettings();
}

void addWorkspaceDialog() {
  std::wstring name;
  if (!promptText(g_app.hwnd, tr(L"New Workspace", L"新建工作区"),
                  tr(L"Workspace name:", L"工作区名称："), g_app.workspace,
                  name))
    return;
  if (name.empty()) return;
  if (std::find(g_app.workspace_names.begin(), g_app.workspace_names.end(),
                name) == g_app.workspace_names.end())
    g_app.workspace_names.push_back(name);
  std::wstring path = settingsPath();
  if (!path.empty()) saveWorkspace(path, g_app.workspace);
  g_app.workspace = name;
  saveSettings();
  if (g_app.hwnd) createMenu(g_app.hwnd);
}

void toggleFullscreen(HWND hwnd) {
  if (!g_app.fullscreen) {
    g_app.fullscreen_menu = GetMenu(hwnd);
    g_app.fullscreen_placement.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(hwnd, &g_app.fullscreen_placement);
    g_app.fullscreen_style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    g_app.fullscreen_exstyle =
        GetWindowLongPtrW(g_app.video_view.hwnd(), GWL_EXSTYLE);
    g_app.active_tab = 1;
    if (g_app.tabs) {
      TabCtrl_SetCurSel(g_app.tabs, 1);
      ShowWindow(g_app.hex_view.hwnd(), SW_HIDE);
      ShowWindow(g_app.refs_view.hwnd(), SW_HIDE);
      ShowWindow(g_app.video_view.hwnd(), SW_SHOW);
    }
    HWND hidden[] = {g_app.btn_open,
                     g_app.btn_prev,
                     g_app.btn_next,
                     g_app.btn_play,
                     g_app.btn_prev_key,
                     g_app.btn_next_key,
                     g_app.info,
                     g_app.timeline.hwnd(),
                     g_app.find_label,
                     g_app.find_edit,
                     g_app.filter_label,
                     g_app.filter_i,
                     g_app.filter_p,
                     g_app.filter_b,
                     g_app.filter_idr,
                     g_app.filter_irap,
                     g_app.filter_bookmarked,
                     g_app.filter_nal,
                     g_app.filter_qp_min,
                     g_app.filter_qp_max,
                     g_app.filter_size_min,
                     g_app.filter_apply,
                     g_app.filter_clear,
                     g_app.jump_label,
                     g_app.jump_edit,
                     g_app.jump_go,
                     g_app.frame_list.hwnd(),
                     g_app.syntax_tree.hwnd(),
                     g_app.hex_view.hwnd(),
                     g_app.refs_view.hwnd(),
                     g_app.deps_view.hwnd(),
                     g_app.chart.hwnd(),
                     g_app.thumbnails.hwnd(),
                     g_app.tabs,
                     g_app.status};
    for (HWND control : hidden) {
      if (control) ShowWindow(control, SW_HIDE);
    }
    SetMenu(hwnd, nullptr);
    DrawMenuBar(hwnd);
    SetWindowLongPtrW(hwnd, GWL_STYLE,
                      (g_app.fullscreen_style & ~WS_OVERLAPPEDWINDOW) |
                          WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN);
    SetWindowLongPtrW(g_app.video_view.hwnd(), GWL_EXSTYLE,
                      g_app.fullscreen_exstyle & ~WS_EX_CLIENTEDGE);
    HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info = {};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info)) {
      SetWindowPos(hwnd, HWND_TOP, info.rcMonitor.left, info.rcMonitor.top,
                   info.rcMonitor.right - info.rcMonitor.left,
                   info.rcMonitor.bottom - info.rcMonitor.top,
                   SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
      SetWindowPos(hwnd, HWND_TOP, 0, 0, GetSystemMetrics(SM_CXSCREEN),
                   GetSystemMetrics(SM_CYSCREEN),
                   SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
    g_app.fullscreen = true;
    layout(hwnd);
    SetFocus(g_app.video_view.hwnd());
  } else {
    g_app.fullscreen = false;
    SetMenu(hwnd, g_app.fullscreen_menu);
    g_app.fullscreen_menu = nullptr;
    DrawMenuBar(hwnd);
    SetWindowLongPtrW(hwnd, GWL_STYLE, g_app.fullscreen_style);
    SetWindowLongPtrW(g_app.video_view.hwnd(), GWL_EXSTYLE,
                      g_app.fullscreen_exstyle);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    if (g_app.fullscreen_placement.length)
      SetWindowPlacement(hwnd, &g_app.fullscreen_placement);
    HWND shown[] = {g_app.btn_open,
                    g_app.btn_prev,
                    g_app.btn_next,
                    g_app.btn_play,
                    g_app.btn_prev_key,
                    g_app.btn_next_key,
                    g_app.info,
                    g_app.timeline.hwnd(),
                    g_app.find_label,
                    g_app.find_edit,
                    g_app.filter_label,
                    g_app.filter_i,
                    g_app.filter_p,
                    g_app.filter_b,
                    g_app.filter_idr,
                    g_app.filter_irap,
                    g_app.filter_bookmarked,
                    g_app.filter_nal,
                    g_app.filter_qp_min,
                    g_app.filter_qp_max,
                    g_app.filter_size_min,
                    g_app.filter_apply,
                    g_app.filter_clear,
                    g_app.jump_label,
                    g_app.jump_edit,
                    g_app.jump_go,
                    g_app.frame_list.hwnd(),
                    g_app.syntax_tree.hwnd(),
                    g_app.chart.hwnd(),
                    g_app.thumbnails.hwnd(),
                    g_app.tabs,
                    g_app.status,
                    g_app.video_view.hwnd()};
    for (HWND control : shown) {
      if (control) ShowWindow(control, SW_SHOW);
    }
    ShowWindow(g_app.hex_view.hwnd(),
               g_app.active_tab == 0 ? SW_SHOW : SW_HIDE);
    ShowWindow(g_app.refs_view.hwnd(),
               g_app.active_tab == 2 ? SW_SHOW : SW_HIDE);
    if (HMENU menu = GetMenu(hwnd))
      CheckMenuItem(menu, IDM_VIEW_FULLSCREEN, MF_BYCOMMAND | MF_UNCHECKED);
    layout(hwnd);
    InvalidateRect(hwnd, nullptr, TRUE);
  }
}

int hitSplitter(int x, int y) {
  const int slop = px(2);
  auto inside = [&](const RECT& r) {
    return x >= r.left - slop && x < r.right + slop && y >= r.top - slop &&
           y < r.bottom + slop;
  };
  if (inside(g_app.split_left)) return 1;
  if (inside(g_app.split_mid)) return 2;
  return 0;
}

void resetUi() {
  stopPlayback(false);
  g_app.loaded = false;
  g_app.current_frame = -1;
  g_app.path.clear();
  SetWindowTextW(g_app.hwnd, kTitle);
  resetFilterPanel();
  SetWindowTextW(g_app.find_edit, L"");
  SetWindowTextW(g_app.jump_edit, L"");
  g_app.frame_list.setFilter(FrameFilter());
  g_app.frame_markers.clear();
  g_app.bookmark_notes.clear();
  g_app.ab_start = -1;
  g_app.ab_end = -1;
  g_app.frozen = false;
  g_app.overlay_frozen = false;
  g_app.frozen_image = ImageData();
  g_app.video_view.clearGhost();
  g_app.video_view.setAnnotation(L"");
  g_app.video_view.setMarkers({});
  g_app.video_view.setQpHeatmap({}, 0, 0, 0, 0, false);
  g_app.show_qp = false;
  g_app.slice_summary.clear();
  SetWindowTextW(g_app.info, tr(L"Open a media file (Ctrl+O, or drag and drop)",
                                L"打开媒体文件（Ctrl+O，或拖放文件）"));
  EnableWindow(g_app.btn_prev, FALSE);
  EnableWindow(g_app.btn_next, FALSE);
  EnableWindow(g_app.btn_play, FALSE);
  g_app.display_to_frame.clear();
  EnableWindow(g_app.btn_prev_key, FALSE);
  EnableWindow(g_app.btn_next_key, FALSE);
  g_app.frame_list.setStream(nullptr);
  g_app.chart.setStream(nullptr);
  g_app.deps_view.setStream(nullptr);
  g_app.thumbnails.setStream(nullptr);
  g_app.refs_view.clear();
  g_app.syntax_tree.clear();
  g_app.hex_view.clear();
#ifdef BS_HAVE_FFMPEG
  g_app.media.reset();
  g_app.container = ContainerInfo();
#endif
  g_app.video_frame = -1;
  g_app.video_view.clear(
      tr(L"Open a media file to decode", L"打开媒体文件后可解码"));
  updateStatus();
}

void onSyntaxSelected() {
  SyntaxTree::Selection sel = g_app.syntax_tree.selection();
  if (!g_app.loaded || sel.nal >= g_app.stream.nals().size()) {
    g_app.hex_view.clear();
    return;
  }
  g_app.hex_view.setNal(&g_app.stream, sel.nal);
  if (sel.header) {
    size_t header_bytes = g_app.stream.codec() == Codec::H265 ? 2 : 1;
    g_app.hex_view.highlightBytes(0, header_bytes);
  } else if (sel.bit_len > 0) {
    g_app.hex_view.highlight(sel.nal, sel.bit_pos, sel.bit_len);
  }
  updateStatus();
}

DWORD WINAPI videoWorkerProc(LPVOID) {
  // Decoded preview frames around recent requests. Stepping through the frame
  // list hits this cache instead of decoding the GOP again.
  std::map<int, ImageData> cache;
  size_t cache_bytes = 0;
  int cache_epoch = -1;
  constexpr size_t kCacheBudget = 128u * 1024u * 1024u;
  constexpr int kLookback = 4;
  constexpr int kLookahead = 8;
  auto imageBytes = [](const ImageData& image) {
    size_t total = image.bgra.size();
    for (const auto& plane : image.planes) total += plane.size();
    return total;
  };
  auto evict = [&](int center) {
    while (cache_bytes > kCacheBudget && cache.size() > 1) {
      auto victim = cache.end();
      int best = -1;
      for (auto it = cache.begin(); it != cache.end(); ++it) {
        if (it->first == center) continue;
        const int distance = std::abs(it->first - center);
        if (victim == cache.end() || distance > best) {
          victim = it;
          best = distance;
        }
      }
      if (victim == cache.end()) break;
      cache_bytes -= imageBytes(victim->second);
      cache.erase(victim);
    }
  };
  for (;;) {
    HANDLE handles[2] = {g_app.video_stop_event, g_app.video_event};
    DWORD wait = WaitForMultipleObjects(2, handles, FALSE, INFINITE);
    if (wait == WAIT_OBJECT_0) break;
    if (wait != WAIT_OBJECT_0 + 1) continue;
    int frame = -1;
    int generation = -1;
    EnterCriticalSection(&g_app.video_lock);
    frame = g_app.video_request;
    generation = g_app.video_request_gen;
    g_app.video_request = -1;
    LeaveCriticalSection(&g_app.video_lock);
    if (frame < 0) continue;

    auto* result = new VideoResult();
    result->frame = frame;
    result->generation = generation;
#ifdef BS_HAVE_FFMPEG
    if (g_app.media) {
      const int epoch = g_app.preview_epoch.load();
      if (epoch != cache_epoch) {
        cache.clear();
        cache_bytes = 0;
        cache_epoch = epoch;
      }
      auto it = cache.find(frame);
      if (it == cache.end()) {
        const auto& frames = g_app.stream.frames();
        const int count = static_cast<int>(frames.size());
        if (frame >= 0 && frame < count) {
          int first = frame - kLookback;
          const int gop = frames[static_cast<size_t>(frame)].gop_start;
          if (gop >= 0 && first < gop) first = gop;
          if (first < 0) first = 0;
          const int last = std::min(count, frame + kLookahead + 1);
          std::string decode_error;
          int lookahead_limit = kLookahead;
          bool sized = false;
          int after = 0;
          g_app.media->decodeFrames(
              g_app.stream, first, last, true,
              [&](int index, DecodedFrame& decoded) {
                ImageData image;
                fillImage(std::move(decoded), image);
                const size_t bytes = imageBytes(image);
                if (!sized) {
                  sized = true;
                  const size_t fit = kCacheBudget / std::max<size_t>(1, bytes);
                  lookahead_limit = std::min(
                      kLookahead, std::max(1, static_cast<int>(fit) - 1));
                }
                cache_bytes += bytes;
                auto existing = cache.find(index);
                if (existing != cache.end()) {
                  cache_bytes -= imageBytes(existing->second);
                  existing->second = std::move(image);
                } else {
                  cache.emplace(index, std::move(image));
                }
                evict(frame);
                if (index > frame && ++after >= lookahead_limit) return false;
                return true;
              },
              decode_error,
              DecodeOptions{false, 0, false, [] {
                              return WaitForSingleObject(g_app.video_stop_event,
                                                         0) == WAIT_OBJECT_0;
                            }});
          if (!decode_error.empty()) result->error = decode_error;
        }
        it = cache.find(frame);
      }
      if (it != cache.end()) {
        result->image = it->second;
        applyReferenceDiff(frame, result->image, result->error);
        result->ok = true;
      } else if (result->error.empty()) {
        result->error = "no decoded image";
      }
    } else {
      result->error = "no media";
    }
#else
    result->error = "FFmpeg media layer not built";
#endif
    PostMessageW(g_app.hwnd, WM_APP_VIDEO_READY, 0,
                 reinterpret_cast<LPARAM>(result));
  }
  return 0;
}

void startVideoWorker() {
  if (g_app.video_thread || !g_app.video_event || !g_app.video_stop_event)
    return;
  ResetEvent(g_app.video_stop_event);
  g_app.video_thread =
      CreateThread(nullptr, 0, videoWorkerProc, nullptr, 0, nullptr);
}

void stopVideoWorker() {
  if (g_app.video_thread) {
    SetEvent(g_app.video_stop_event);
    WaitForSingleObject(g_app.video_thread, INFINITE);
    CloseHandle(g_app.video_thread);
    g_app.video_thread = nullptr;
  }
  g_app.video_generation.fetch_add(1);
  if (g_app.video_lock_ready) {
    EnterCriticalSection(&g_app.video_lock);
    g_app.video_request = -1;
    LeaveCriticalSection(&g_app.video_lock);
  }
  if (g_app.video_event) ResetEvent(g_app.video_event);
  if (g_app.video_stop_event) ResetEvent(g_app.video_stop_event);
}

void requestVideo(int frame) {
#ifdef BS_HAVE_FFMPEG
  if (!g_app.video_view.hwnd()) return;
  if (g_app.frozen) return;
  if (!g_app.media || frame < 0) {
    g_app.video_frame = -1;
    g_app.video_view.clear(
        tr(L"Open a media file to decode", L"打开媒体文件后可解码"));
    return;
  }
  if (g_app.video_frame == frame) return;
  EnterCriticalSection(&g_app.video_lock);
  g_app.video_request = frame;
  g_app.video_request_gen = g_app.video_generation.fetch_add(1) + 1;
  LeaveCriticalSection(&g_app.video_lock);
  SetEvent(g_app.video_event);
#else
  (void)frame;
  g_app.video_view.clear(
      tr(L"FFmpeg media layer not built", L"未构建 FFmpeg 媒体层"));
#endif
}

constexpr UINT_PTR kPlayPrefetchTimer = 1;

int playbackIntervalMs() {
  double fps = g_app.stream.fps();
  if (fps <= 0.0 || fps > 240.0) fps = 25.0;
  int speed = g_app.play_speed_percent.load();
  if (speed < 25) speed = 25;
  if (speed > 800) speed = 800;
  int interval = static_cast<int>(1000.0 * 100.0 / (fps * speed) + 0.5);
  return std::min(std::max(interval, 4), 1000);
}

void updatePlayButton() {
  if (!g_app.btn_play) return;
  SetWindowTextW(g_app.btn_play,
                 g_app.playing ? tr(L"Pause", L"暂停") : tr(L"Play", L"播放"));
}

DWORD WINAPI playWorkerProc(LPVOID param) {
  auto* context = static_cast<PlayContext*>(param);
  const int generation = context->generation;
  const int start_frame = context->start_frame;
  delete context;
  auto* ended = new PlayEnded();
  ended->generation = generation;
  bool stop_requested = false;
  HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr,
                                        CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                        TIMER_ALL_ACCESS);
  if (!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
  auto waitMicros = [&](long long us) {
    if (us <= 0) return false;
    const DWORD ms = static_cast<DWORD>((us + 999) / 1000);
    if (!timer)
      return WaitForSingleObject(g_app.play_stop, ms) == WAIT_OBJECT_0;
    LARGE_INTEGER due = {};
    due.QuadPart = -us * 10;  // 100 ns units, relative
    if (!SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
      return WaitForSingleObject(g_app.play_stop, ms) == WAIT_OBJECT_0;
    HANDLE events[2] = {g_app.play_stop, timer};
    return WaitForMultipleObjects(2, events, FALSE, INFINITE) == WAIT_OBJECT_0;
  };
  using PlayClock = std::chrono::steady_clock;
  PlayClock::time_point next_deadline = PlayClock::now();
  auto pace = [&](int interval) {
    const PlayClock::time_point now = PlayClock::now();
    next_deadline += std::chrono::milliseconds(interval);
    if (next_deadline <= now)
      next_deadline = now + std::chrono::milliseconds(interval);
    const auto remaining = next_deadline - now;
    if (remaining <= PlayClock::duration::zero()) return false;
    const long long us =
        std::chrono::duration_cast<std::chrono::microseconds>(remaining)
            .count();
    return waitMicros(us);
  };
#ifdef BS_HAVE_FFMPEG
  const Stream& stream = g_app.stream;
  const auto& frames = stream.frames();
  const int frame_count = static_cast<int>(frames.size());
  int decode_start = 0;
  int start_display = 0;
  if (start_frame >= 0 && start_frame < frame_count) {
    decode_start = frames[static_cast<size_t>(start_frame)].gop_start >= 0
                       ? frames[static_cast<size_t>(start_frame)].gop_start
                       : start_frame;
    start_display = frames[static_cast<size_t>(start_frame)].display_index;
  }
  if (start_display < 0) start_display = 0;

  MediaFile media;
  std::vector<uint8_t> es;
  bool ready = media.open(utf8(g_app.path), ended->error) &&
               media.extractAnnexB(es, ended->error);
  if (ready) {
    int matrix = g_app.preview_matrix;
    if (matrix < 0)
      matrix = stream.colourDescription().present
                   ? stream.colourDescription().matrix
                   : 1;
    const bool preview_full = g_app.preview_range < 0
                                  ? stream.videoFullRange()
                                  : g_app.preview_range == 1;
    if (g_app.preview_matrix >= 0 || g_app.preview_range >= 0)
      media.setPreviewColour(matrix, preview_full);
    const ColourDescription colour = stream.colourDescription();
    const bool full_range = stream.videoFullRange();
    bool first_pass = true;
    for (;;) {
      const bool ab_active = g_app.ab_start >= 0 && g_app.ab_end >= 0 &&
                             g_app.ab_end >= g_app.ab_start;
      int pass_start = first_pass ? decode_start : 0;
      int pass_display = first_pass ? start_display : 0;
      if (ab_active) {
        const int a = std::min(g_app.ab_start, frame_count - 1);
        pass_start = frames[static_cast<size_t>(a)].gop_start >= 0
                         ? frames[static_cast<size_t>(a)].gop_start
                         : a;
        pass_display = frames[static_cast<size_t>(a)].display_index;
        if (pass_display < 0) pass_display = 0;
      }
      const bool pass_threaded = pass_start == 0;
      std::string pass_error;
      const bool ok = media.decodeFrames(
          stream, pass_start, frame_count, true,
          [&](int frame_index, DecodedFrame& decoded) {
            // Keep the decoder positioned at this frame while paused so
            // resuming never decodes the GOP again.
            HANDLE run_events[2] = {g_app.play_stop, g_app.play_run};
            if (WaitForMultipleObjects(2, run_events, FALSE, INFINITE) ==
                WAIT_OBJECT_0) {
              stop_requested = true;
              return false;
            }
            auto* result = new PlayFrameResult();
            result->generation = generation;
            result->frame = frame_index;
            result->image.bgra = std::move(decoded.bgra);
            result->image.width = decoded.width;
            result->image.height = decoded.height;
            result->image.bit_depth = decoded.bit_depth;
            result->image.chroma_format = decoded.chroma_format;
            result->image.matrix = colour.matrix;
            result->image.full_range = full_range;
            result->image.layout = decoded.layout;
            result->image.planes = std::move(decoded.planes);
            result->image.strides = std::move(decoded.strides);
            if (!PostMessageW(g_app.hwnd, WM_APP_PLAY_FRAME, 0,
                              reinterpret_cast<LPARAM>(result)))
              delete result;
            if (pace(playbackIntervalMs())) {
              stop_requested = true;
              return false;
            }
            if (g_app.ab_start >= 0 && g_app.ab_end >= 0 &&
                g_app.ab_end >= g_app.ab_start) {
              const int b = std::min(g_app.ab_end, frame_count - 1);
              const int b_display =
                  frames[static_cast<size_t>(b)].display_index;
              if (b_display >= 0 &&
                  frames[static_cast<size_t>(frame_index)].display_index >=
                      b_display)
                return false;
            }
            return true;
          },
          pass_error,
          DecodeOptions{true, pass_display, pass_threaded, [] {
                          return WaitForSingleObject(g_app.play_stop, 0) ==
                                 WAIT_OBJECT_0;
                        }});
      if (stop_requested) break;
      if (WaitForSingleObject(g_app.play_stop, 0) == WAIT_OBJECT_0) break;
      if (!ok) {
        ended->error =
            pass_error.empty() ? "playback decode failed" : pass_error;
        break;
      }
      const bool ab_loop = g_app.ab_start >= 0 && g_app.ab_end >= 0 &&
                           g_app.ab_end >= g_app.ab_start;
      if (!g_app.play_loop.load() && !ab_loop) break;
      first_pass = false;
    }
  }
#else
  ended->error = "FFmpeg media layer not built";
#endif
  if (timer) CloseHandle(timer);
  if (!PostMessageW(g_app.hwnd, WM_APP_PLAY_ENDED, 0,
                    reinterpret_cast<LPARAM>(ended)))
    delete ended;
  return 0;
}

void startPlaySession(int start_frame, bool run_now) {
#ifdef BS_HAVE_FFMPEG
  if (!g_app.loaded || !g_app.media || g_app.stream.frames().empty()) return;
#else
  return;
#endif
  if (g_app.play_thread) return;
  const auto& frames = g_app.stream.frames();
  if (start_frame < 0 || start_frame >= static_cast<int>(frames.size()))
    start_frame = 0;
  if (frames[static_cast<size_t>(start_frame)].display_index >=
      static_cast<int>(frames.size()) - 1) {
    if (!run_now) return;
    start_frame = 0;
  }
  KillTimer(g_app.hwnd, kPlayPrefetchTimer);
  if (!g_app.play_stop)
    g_app.play_stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!g_app.play_run)
    g_app.play_run = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!g_app.play_stop || !g_app.play_run) return;
  ResetEvent(g_app.play_stop);
  if (run_now)
    SetEvent(g_app.play_run);
  else
    ResetEvent(g_app.play_run);
  const int generation = g_app.play_generation.fetch_add(1) + 1;
  auto* context = new PlayContext();
  context->start_frame = start_frame;
  context->generation = generation;
  g_app.playing = run_now;
  g_app.play_thread =
      CreateThread(nullptr, 0, playWorkerProc, context, 0, nullptr);
  if (!g_app.play_thread) {
    g_app.playing = false;
    delete context;
  }
  updatePlayButton();
}

void pausePlayback() {
  if (!g_app.play_thread || !g_app.playing) return;
  ResetEvent(g_app.play_run);
  g_app.playing = false;
  updatePlayButton();
  if (g_app.loaded && g_app.current_frame >= 0)
    onFrameSelected(g_app.current_frame);
}

void resumePlayback() {
  if (!g_app.play_thread) return;
  SetEvent(g_app.play_run);
  g_app.playing = true;
  updatePlayButton();
}

void togglePlayback() {
  if (!g_app.loaded || g_app.stream.frames().empty()) return;
  if (g_app.playing) {
    pausePlayback();
    return;
  }
  if (g_app.play_thread) {
    resumePlayback();
    return;
  }
  if (g_app.show_diff) {
    MessageBoxW(g_app.hwnd,
                tr(L"Turn off Difference View before playback.",
                   L"播放前请先关闭差异视图。"),
                kTitle, MB_OK | MB_ICONINFORMATION);
    return;
  }
  if (g_app.frozen) {
    g_app.frozen = false;
    updateFrozenUi();
    if (g_app.hwnd)
      CheckMenuItem(GetMenu(g_app.hwnd), IDM_VIEW_FREEZE,
                    MF_BYCOMMAND | MF_UNCHECKED);
  }
  startPlaySession(g_app.current_frame >= 0 ? g_app.current_frame : 0, true);
}

void stopPlayback(bool sync_ui) {
  KillTimer(g_app.hwnd, kPlayPrefetchTimer);
  if (g_app.play_stop) SetEvent(g_app.play_stop);
  if (g_app.play_thread) {
    WaitForSingleObject(g_app.play_thread, INFINITE);
    CloseHandle(g_app.play_thread);
    g_app.play_thread = nullptr;
  }
  g_app.play_generation.fetch_add(1);
  g_app.playing = false;
  updatePlayButton();
  if (sync_ui && g_app.loaded && g_app.current_frame >= 0)
    onFrameSelected(g_app.current_frame);
}

void schedulePlayPrefetch() {
  if (!g_app.hwnd) return;
  KillTimer(g_app.hwnd, kPlayPrefetchTimer);
#ifdef BS_HAVE_FFMPEG
  if (!g_app.loaded || !g_app.media || g_app.stream.frames().size() < 2 ||
      g_app.current_frame < 0 || g_app.playing || g_app.play_thread)
    return;
  SetTimer(g_app.hwnd, kPlayPrefetchTimer, 400, nullptr);
#endif
}

int frameForDisplay(int display) {
  if (display < 0 || display >= static_cast<int>(g_app.display_to_frame.size()))
    return -1;
  return g_app.display_to_frame[static_cast<size_t>(display)];
}

void syncTimelineRange() {
  if (!g_app.timeline.hwnd()) return;
  g_app.timeline.setStream(g_app.loaded ? &g_app.stream : nullptr);
  EnableWindow(g_app.timeline.hwnd(), g_app.loaded);
}

void syncTimelinePosition() {
  if (!g_app.timeline.hwnd() || !g_app.loaded) return;
  g_app.timeline.setSelected(g_app.current_frame);
  g_app.timeline.setRange(g_app.ab_start, g_app.ab_end);
}

void navigateFrame(int direction) {
  if (!g_app.loaded || g_app.stream.frames().empty()) return;
  if (g_app.playing) {
    const int count = static_cast<int>(g_app.stream.frames().size());
    int display = 0;
    if (g_app.current_frame >= 0)
      display = g_app.stream.frames()[static_cast<size_t>(g_app.current_frame)]
                    .display_index;
    if (display < 0) display = 0;
    display = std::min(std::max(display + direction, 0), count - 1);
    stopPlayback(false);
    const int frame = frameForDisplay(display);
    selectFrame(frame >= 0 ? frame : display);
    return;
  }
  selectFrame(g_app.current_frame + direction);
}

DWORD WINAPI thumbWorkerProc(LPVOID) {
  for (;;) {
    HANDLE handles[2] = {g_app.thumb_stop_event, g_app.thumb_event};
    DWORD wait = WaitForMultipleObjects(2, handles, FALSE, INFINITE);
    if (wait == WAIT_OBJECT_0) break;
    if (wait != WAIT_OBJECT_0 + 1) continue;

    std::vector<std::pair<int, int>> batch;
    EnterCriticalSection(&g_app.thumb_lock);
    while (!g_app.thumb_queue.empty() && batch.size() < 64) {
      batch.push_back(g_app.thumb_queue.front());
      g_app.thumb_queue.pop_front();
    }
    for (const auto& item : batch) g_app.thumb_inflight.push_back(item.first);
    LeaveCriticalSection(&g_app.thumb_lock);
    if (batch.empty()) continue;

#ifdef BS_HAVE_FFMPEG
    const auto& stream_frames = g_app.stream.frames();
    std::map<int, std::vector<int>> groups;  // GOP head -> requested frames
    for (const auto& item : batch) {
      const int frame = item.first;
      if (frame < 0 || frame >= static_cast<int>(stream_frames.size()))
        continue;
      int gop = stream_frames[static_cast<size_t>(frame)].gop_start;
      if (gop < 0) gop = frame;
      groups[gop].push_back(frame);
    }
    for (auto& group : groups) {
      if (WaitForSingleObject(g_app.thumb_stop_event, 0) == WAIT_OBJECT_0)
        break;
      std::vector<int>& wanted = group.second;
      std::sort(wanted.begin(), wanted.end());
      wanted.erase(std::unique(wanted.begin(), wanted.end()), wanted.end());
      if (!g_app.thumb_media) continue;
      const int first = wanted.front();
      const int last = wanted.back() + 1;
      std::string decode_error;
      g_app.thumb_media->decodeFrames(
          g_app.stream, first, last, false,
          [&](int frame_index, DecodedFrame& decoded) {
            if (!std::binary_search(wanted.begin(), wanted.end(), frame_index))
              return true;
            std::vector<uint8_t> bgra;
            std::string thumb_error;
            if (!MediaFile::makeThumbnail(decoded, 96, 54, bgra, thumb_error))
              return true;
            auto* result = new ThumbResult();
            result->frame = frame_index;
            result->generation = g_app.thumb_generation.load();
            result->bgra = std::move(bgra);
            result->width = 96;
            result->height = 54;
            result->ok = true;
            if (!PostMessageW(g_app.hwnd, WM_APP_THUMB_READY, 0,
                              reinterpret_cast<LPARAM>(result)))
              delete result;
            return true;
          },
          decode_error,
          DecodeOptions{false, 0, false, [] {
                          return WaitForSingleObject(g_app.thumb_stop_event,
                                                     0) == WAIT_OBJECT_0;
                        }});
    }
#endif

    EnterCriticalSection(&g_app.thumb_lock);
    for (const auto& item : batch) {
      auto it = std::find(g_app.thumb_inflight.begin(),
                          g_app.thumb_inflight.end(), item.first);
      if (it != g_app.thumb_inflight.end()) g_app.thumb_inflight.erase(it);
    }
    const bool more = !g_app.thumb_queue.empty();
    LeaveCriticalSection(&g_app.thumb_lock);
    if (more) SetEvent(g_app.thumb_event);
  }
  return 0;
}

void startThumbWorker() {
  if (g_app.thumb_thread || !g_app.thumb_event || !g_app.thumb_stop_event)
    return;
  ResetEvent(g_app.thumb_stop_event);
  g_app.thumb_thread =
      CreateThread(nullptr, 0, thumbWorkerProc, nullptr, 0, nullptr);
}

void stopThumbWorker() {
  if (g_app.thumb_thread) {
    SetEvent(g_app.thumb_stop_event);
    WaitForSingleObject(g_app.thumb_thread, INFINITE);
    CloseHandle(g_app.thumb_thread);
    g_app.thumb_thread = nullptr;
  }
  g_app.thumb_generation.fetch_add(1);
  if (g_app.thumb_lock_ready) {
    EnterCriticalSection(&g_app.thumb_lock);
    g_app.thumb_queue.clear();
    g_app.thumb_inflight.clear();
    LeaveCriticalSection(&g_app.thumb_lock);
  }
  if (g_app.thumb_event) ResetEvent(g_app.thumb_event);
  if (g_app.thumb_stop_event) ResetEvent(g_app.thumb_stop_event);
}

void requestThumbnail(int frame) {
#ifdef BS_HAVE_FFMPEG
  if (!g_app.thumb_media || frame < 0) return;
  if (g_app.thumb_thread) {
    EnterCriticalSection(&g_app.thumb_lock);
    if (std::find(g_app.thumb_inflight.begin(), g_app.thumb_inflight.end(),
                  frame) != g_app.thumb_inflight.end()) {
      LeaveCriticalSection(&g_app.thumb_lock);
      return;
    }
    for (const auto& queued : g_app.thumb_queue) {
      if (queued.first == frame) {
        LeaveCriticalSection(&g_app.thumb_lock);
        return;
      }
    }
    g_app.thumb_queue.emplace_back(frame, g_app.thumb_generation.load());
    LeaveCriticalSection(&g_app.thumb_lock);
    SetEvent(g_app.thumb_event);
  }
#else
  (void)frame;
#endif
}

void applyLanguage(HWND hwnd) {
  HMENU old_menu = GetMenu(hwnd);
  createMenu(hwnd);
  if (old_menu) DestroyMenu(old_menu);
  DrawMenuBar(hwnd);

  SetWindowTextW(g_app.btn_open, tr(L"Open...", L"打开..."));
  SetWindowTextW(g_app.btn_prev, tr(L"< Prev", L"< 上一帧"));
  SetWindowTextW(g_app.btn_next, tr(L"Next >", L"下一帧 >"));
  updatePlayButton();
  SetWindowTextW(g_app.btn_prev_key, tr(L"Prev Key", L"上个关键帧"));
  SetWindowTextW(g_app.btn_next_key, tr(L"Next Key", L"下个关键帧"));
  SetWindowTextW(g_app.filter_label, tr(L"NAL", L"NAL"));
  SetWindowTextW(g_app.filter_apply, tr(L"Apply", L"应用"));
  SetWindowTextW(g_app.filter_clear, tr(L"Clear", L"清除"));
  SetWindowTextW(g_app.find_label, tr(L"Find", L"搜索"));
  SetWindowTextW(g_app.jump_label, tr(L"Go", L"跳转"));
  SetWindowTextW(g_app.jump_go, tr(L"Go", L"跳转"));
  SendMessageW(g_app.filter_nal, EM_SETCUEBANNER, TRUE,
               reinterpret_cast<LPARAM>(tr(L"type", L"类型")));
  SendMessageW(g_app.filter_qp_min, EM_SETCUEBANNER, TRUE,
               reinterpret_cast<LPARAM>(tr(L"QP min", L"QP 下限")));
  SendMessageW(g_app.filter_qp_max, EM_SETCUEBANNER, TRUE,
               reinterpret_cast<LPARAM>(tr(L"QP max", L"QP 上限")));
  SendMessageW(g_app.filter_size_min, EM_SETCUEBANNER, TRUE,
               reinterpret_cast<LPARAM>(tr(L"size >= B", L"大小 ≥ B")));
  SendMessageW(g_app.find_edit, EM_SETCUEBANNER, TRUE,
               reinterpret_cast<LPARAM>(
                   tr(L"field=value or text (poc=, qp=, sei, hdr10plus)",
                      L"字段=值 或 文本（poc=、qp=、sei、hdr10plus）")));
  SendMessageW(
      g_app.jump_edit, EM_SETCUEBANNER, TRUE,
      reinterpret_cast<LPARAM>(tr(L"frame, off:0x1234, t:12.5, pts:12345",
                                  L"帧号, off:0x1234, t:12.5, pts:12345")));

  if (g_app.tabs) {
    TCITEMW item = {};
    item.mask = TCIF_TEXT;
    item.pszText = const_cast<wchar_t*>(tr(L"Hex", L"十六进制"));
    TabCtrl_SetItem(g_app.tabs, 0, &item);
    item.pszText = const_cast<wchar_t*>(tr(L"Video", L"画面"));
    TabCtrl_SetItem(g_app.tabs, 1, &item);
    item.pszText = const_cast<wchar_t*>(tr(L"Refs", L"参考帧"));
    TabCtrl_SetItem(g_app.tabs, 2, &item);
    item.pszText = const_cast<wchar_t*>(tr(L"Graph", L"依赖图"));
    TabCtrl_SetItem(g_app.tabs, 3, &item);
  }
  g_app.frame_list.updateHeaders();
  g_app.refs_view.updateHeaders();

  if (g_app.loaded)
    SetWindowTextW(g_app.info, streamInfoText().c_str());
  else
    SetWindowTextW(g_app.info,
                   tr(L"Open a media file (Ctrl+O, or drag and drop)",
                      L"打开媒体文件（Ctrl+O，或拖放文件）"));

  g_app.chart.invalidate();
  InvalidateRect(g_app.hex_view.hwnd(), nullptr, FALSE);
  g_app.video_frame = -1;
  g_app.video_view.clear(tr(L"Select a frame to decode", L"选择一帧进行解码"));
  if (g_app.loaded && g_app.current_frame >= 0)
    requestVideo(g_app.current_frame);
  applyThemeToControls(hwnd);
  updateStatus();
  saveSettings();
}

void updateNavButtons();

void onFrameSelected(int index) {
  if (!g_app.loaded || index < 0 ||
      index >= static_cast<int>(g_app.stream.frames().size()))
    return;
  g_app.current_frame = index;
  g_app.hex_view.clear();
  g_app.syntax_tree.setFrame(&g_app.stream, index);
  g_app.chart.setSelected(index);
  g_app.thumbnails.setSelected(index);
  g_app.refs_view.setFrame(&g_app.stream, index);
  g_app.deps_view.setSelected(index);
  EnableWindow(g_app.btn_prev, index > 0);
  EnableWindow(g_app.btn_next,
               index < static_cast<int>(g_app.stream.frames().size()) - 1);
  updateNavButtons();
  auto marker_it = g_app.frame_markers.find(index);
  g_app.video_view.setMarkers(marker_it != g_app.frame_markers.end()
                                  ? marker_it->second
                                  : std::vector<VideoView::Marker>());
  syncProbeMarker();
  if (g_app.show_overlay)
    g_app.video_view.setOverlay(g_app.stream.sliceOverlay(index));
  else
    g_app.video_view.setOverlay({});
  updateQpHeatmap();
  updateSliceSummary();
  if (g_app.active_tab == 1) requestVideo(index);
  syncTimelinePosition();
  updateStatus();
}

void selectFrame(int index) {
  if (!g_app.loaded || g_app.stream.frames().empty()) return;
  if (g_app.playing || g_app.play_thread) stopPlayback(false);
  g_app.session_frame = index;
  int last = static_cast<int>(g_app.stream.frames().size()) - 1;
  index = std::min(std::max(index, 0), last);
  EnableWindow(g_app.btn_prev, index > 0);
  EnableWindow(g_app.btn_next, index < last);
  g_app.frame_list.select(index, true);
  if (g_app.current_frame != index) onFrameSelected(index);
  updateNavButtons();
  syncTimelinePosition();
  schedulePlayPrefetch();
}

void updateNavButtons() {
  bool prev_key = false;
  bool next_key = false;
  if (g_app.loaded && g_app.current_frame >= 0) {
    prev_key =
        findKeyframe(g_app.stream.frames(), g_app.current_frame, -1) >= 0;
    next_key = findKeyframe(g_app.stream.frames(), g_app.current_frame, 1) >= 0;
  }
  EnableWindow(g_app.btn_prev_key, prev_key);
  EnableWindow(g_app.btn_next_key, next_key);
}

void selectKeyframe(int direction) {
  if (!g_app.loaded || g_app.current_frame < 0) return;
  int target =
      findKeyframe(g_app.stream.frames(), g_app.current_frame, direction);
  if (target >= 0) selectFrame(target);
}

void selectGop(int direction) {
  if (!g_app.loaded || g_app.current_frame < 0) return;
  const auto& frames = g_app.stream.frames();
  const int current = g_app.current_frame;
  const int gop = frames[static_cast<size_t>(current)].gop_start;
  if (gop < 0) return;
  if (direction < 0) {
    if (gop == 0) return;
    selectFrame(frames[static_cast<size_t>(gop - 1)].gop_start);
    return;
  }
  size_t end = static_cast<size_t>(gop);
  while (end < frames.size() && frames[end].gop_start == gop) end++;
  if (end < frames.size()) selectFrame(frames[end].gop_start);
}

std::wstring controlText(HWND control) {
  if (!control) return std::wstring();
  wchar_t buffer[64] = {};
  GetWindowTextW(control, buffer, 64);
  return buffer;
}

bool checkState(HWND control) {
  return control && SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void setCheck(HWND control, bool on) {
  if (control)
    SendMessageW(control, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
}

void resetFilterPanel() {
  for (HWND check :
       {g_app.filter_i, g_app.filter_p, g_app.filter_b, g_app.filter_idr,
        g_app.filter_irap, g_app.filter_bookmarked})
    setCheck(check, false);
  for (HWND edit : {g_app.filter_nal, g_app.filter_qp_min, g_app.filter_qp_max,
                    g_app.filter_size_min})
    SetWindowTextW(edit, L"");
}

FrameFilter currentFilter() {
  FrameFilter filter;
  filter.idr = checkState(g_app.filter_idr);
  filter.irap = checkState(g_app.filter_irap);
  filter.i = checkState(g_app.filter_i);
  filter.p = checkState(g_app.filter_p);
  filter.b = checkState(g_app.filter_b);
  filter.bookmarked_only = checkState(g_app.filter_bookmarked);
  const std::wstring nal = controlText(g_app.filter_nal);
  const std::wstring qp_min = controlText(g_app.filter_qp_min);
  const std::wstring qp_max = controlText(g_app.filter_qp_max);
  const std::wstring size_min = controlText(g_app.filter_size_min);
  if (!nal.empty()) filter.nal_type = _wtoi(nal.c_str());
  if (!qp_min.empty()) filter.qp_min = _wtoi(qp_min.c_str());
  if (!qp_max.empty()) filter.qp_max = _wtoi(qp_max.c_str());
  if (!size_min.empty())
    filter.min_size = wcstoll(size_min.c_str(), nullptr, 10);
  if (filter.min_size < 0) filter.min_size = 0;
  filter.active = filter.idr || filter.irap || filter.i || filter.p ||
                  filter.b || filter.bookmarked_only || filter.nal_type >= 0 ||
                  filter.qp_min >= 0 || filter.qp_max >= 0 ||
                  filter.min_size > 0;
  return filter;
}

void applyFrameFilter() {
  if (!g_app.loaded) return;
  const FrameFilter filter = currentFilter();
  g_app.frame_list.setFilter(filter);
  // Keep the current frame visible when the filter still matches it.
  if (g_app.current_frame >= 0 &&
      g_app.frame_list.rowForFrame(g_app.current_frame) < 0) {
    const int first = g_app.frame_list.frameAtRow(0);
    if (first >= 0) selectFrame(first);
  }
  SetWindowTextW(g_app.info, streamInfoText().c_str());
  updateStatus();
}

void parseJumpTarget(const std::wstring& text, const Stream& stream,
                     int& frame) {
  frame = -1;
  if (text.empty()) return;
  std::wstring lower = text;
  for (wchar_t& ch : lower) ch = static_cast<wchar_t>(towlower(ch));
  std::wstring value = lower;
  enum class Kind { Frame, Offset, Time, Pts };
  Kind kind = Kind::Frame;
  if (lower.compare(0, 4, L"off:") == 0) {
    kind = Kind::Offset;
    value = lower.substr(4);
  } else if (lower.compare(0, 7, L"offset:") == 0) {
    kind = Kind::Offset;
    value = lower.substr(7);
  } else if (lower.compare(0, 2, L"t:") == 0) {
    kind = Kind::Time;
    value = lower.substr(2);
  } else if (lower.compare(0, 4, L"pts:") == 0) {
    kind = Kind::Pts;
    value = lower.substr(4);
  } else if (!lower.empty() && lower[0] == L'#') {
    kind = Kind::Offset;
    value = lower.substr(1);
  } else if (!lower.empty() && lower[0] == L'@') {
    kind = Kind::Time;
    value = lower.substr(1);
  }
  const auto& frames = stream.frames();
  if (kind == Kind::Time) {
    double seconds = 0.0;
    const wchar_t* colon = wcschr(value.c_str(), L':');
    if (colon) {
      seconds = _wtof(value.c_str()) * 60.0 + _wtof(colon + 1);
    } else {
      seconds = _wtof(value.c_str());
    }
    double closest = 1e300;
    for (size_t i = 0; i < frames.size(); i++) {
      const double time = stream.frameTimeMs(frames[i]) / 1000.0;
      if (time < 0.0) continue;
      const double distance = std::fabs(time - seconds);
      if (distance < closest) {
        closest = distance;
        frame = static_cast<int>(i);
      }
    }
    return;
  }
  int64_t value_i = 0;
  if (value.size() > 1 && value[0] == L'0' &&
      (value[1] == L'x' || value[1] == L'X'))
    value_i = wcstoll(value.c_str() + 2, nullptr, 16);
  else
    value_i = wcstoll(value.c_str(), nullptr, 10);
  if (kind == Kind::Offset) {
    for (size_t i = 0; i < frames.size(); i++) {
      const int64_t start = static_cast<int64_t>(frames[i].byte_offset);
      const int64_t end = start + static_cast<int64_t>(frames[i].byte_size);
      if (value_i >= start && value_i < end) {
        frame = static_cast<int>(i);
        return;
      }
    }
    return;
  }
  if (kind == Kind::Pts) {
    int64_t closest = INT64_MAX;
    for (size_t i = 0; i < frames.size(); i++) {
      if (frames[i].packet_index < 0) continue;
      const int64_t distance = frames[i].pts > value_i
                                   ? frames[i].pts - value_i
                                   : value_i - frames[i].pts;
      if (distance < closest) {
        closest = distance;
        frame = static_cast<int>(i);
      }
    }
    return;
  }
  if (value_i >= 1 && value_i <= static_cast<int64_t>(frames.size()))
    frame = static_cast<int>(value_i - 1);
}

void runJump() {
  if (!g_app.loaded || !g_app.jump_edit) return;
  wchar_t text[128] = {};
  GetWindowTextW(g_app.jump_edit, text, 128);
  int frame = -1;
  parseJumpTarget(text, g_app.stream, frame);
  if (frame < 0) {
    MessageBeep(MB_ICONWARNING);
    return;
  }
  selectFrame(frame);
}

std::wstring lowerText(std::wstring text) {
  for (wchar_t& ch : text) ch = static_cast<wchar_t>(towlower(ch));
  return text;
}

std::wstring joinPocs(const std::vector<int>& pocs) {
  std::wstring text;
  for (size_t i = 0; i < pocs.size(); i++)
    text += (i ? L"," : L"") + std::to_wstring(pocs[i]);
  return text;
}

// Field=value matches on the current frame and its NAL summaries; plain text
// matches anywhere in the frame fields, NAL summaries or SEI/HDR fields.
bool frameMatchesQuery(const Stream& stream, int frame_index,
                       const std::wstring& query) {
  const auto& frames = stream.frames();
  if (frame_index < 0 || frame_index >= static_cast<int>(frames.size()))
    return false;
  const FrameInfo& f = frames[static_cast<size_t>(frame_index)];
  const std::wstring type = lowerText(wide(stream.frameTypeName(f)));
  const bool hdr10plus = f.hdr10plus.present;
  std::wstring nals;
  for (const auto& n : stream.nals()) {
    if (n.frame_index != static_cast<size_t>(frame_index)) continue;
    nals += lowerText(wide(n.unit.type_name)) + L" " +
            lowerText(wide(n.summary)) + L" ";
    if (n.sei.hdr.mastering_display.present) nals += L"mdcv mastering ";
    if (n.sei.hdr.content_light_level.present) nals += L"cll maxcll ";
    if (n.sei.hdr.alternative_transfer.present) nals += L"atc ";
    if (n.sei.hdr.hdr10plus.present) nals += L"hdr10plus ";
    if (n.sei.hdr.hdr10_plus) nals += L"hdr10 ";
    if (!n.sei.messages.empty())
      nals += lowerText(wide(seiSummary(n.sei))) + L" ";
  }
  std::vector<std::pair<std::wstring, std::wstring>> fields;
  fields.emplace_back(L"frame",
                      std::to_wstring(static_cast<long long>(frame_index)));
  fields.emplace_back(L"index", std::to_wstring(f.index));
  fields.emplace_back(L"type", type);
  fields.emplace_back(L"poc", std::to_wstring(f.poc));
  fields.emplace_back(L"qp", std::to_wstring(f.qp));
  fields.emplace_back(L"size", std::to_wstring(f.byte_size));
  fields.emplace_back(L"frame_num", std::to_wstring(f.frame_num));
  fields.emplace_back(
      L"disp",
      std::to_wstring(f.display_index >= 0 ? f.display_index : frame_index));
  fields.emplace_back(
      L"offset",
      std::to_wstring(static_cast<unsigned long long>(f.byte_offset)));
  fields.emplace_back(L"nal_type", std::to_wstring(f.nal_type));
  fields.emplace_back(L"t", std::to_wstring(stream.frameTimeMs(f) / 1000.0));
  fields.emplace_back(L"idr", f.idr ? L"1" : L"0");
  fields.emplace_back(L"irap", f.irap ? L"1" : L"0");
  fields.emplace_back(L"hdr10plus", hdr10plus ? L"1" : L"0");
  fields.emplace_back(L"refs", f.refs.computed ? L"1" : L"0");
  fields.emplace_back(L"l0", joinPocs(f.refs.l0_pocs));
  fields.emplace_back(L"l1", joinPocs(f.refs.l1_pocs));
  fields.emplace_back(L"missing", std::to_wstring(f.refs.missing_pocs.size()));
  fields.emplace_back(L"dpb", std::to_wstring(f.refs.dpb_count));
  fields.emplace_back(L"slices", std::to_wstring(f.slice_count));
  fields.emplace_back(L"nals", std::to_wstring(f.nal_count));
  fields.emplace_back(L"bookmarked",
                      g_app.frame_list.hasBookmark(frame_index) ? L"1" : L"0");

  size_t eq = query.find(L'=');
  if (eq != std::wstring::npos && eq > 0) {
    const std::wstring key = query.substr(0, eq);
    const std::wstring value = query.substr(eq + 1);
    bool known = false;
    for (const auto& field : fields) {
      if (field.first != key) continue;
      known = true;
      if (field.second == value) return true;
      // Numeric fields accept a leading ">"/"<" comparison.
      if (!value.empty() && (value[0] == L'>' || value[0] == L'<')) {
        const double limit = _wtof(value.c_str() + 1);
        const double actual = _wtof(field.second.c_str());
        if (value[0] == L'>' && actual > limit) return true;
        if (value[0] == L'<' && actual < limit) return true;
      }
    }
    return known ? false : nals.find(query) != std::wstring::npos;
  }
  for (const auto& field : fields) {
    if (field.second.find(query) != std::wstring::npos) return true;
  }
  if (nals.find(query) != std::wstring::npos) return true;
  return false;
}

int findFrameFrom(const Stream& stream, int start, int direction,
                  const std::wstring& query) {
  const int count = static_cast<int>(stream.frames().size());
  if (count <= 0 || query.empty()) return -1;
  for (int step = 1; step <= count; step++) {
    int index = start + direction * step;
    index %= count;
    if (index < 0) index += count;
    if (frameMatchesQuery(stream, index, query)) return index;
  }
  return -1;
}

void findNext(int direction) {
  if (!g_app.loaded) return;
  std::wstring query = controlText(g_app.find_edit);
  query = lowerText(query);
  while (!query.empty() && iswspace(query.front())) query.erase(query.begin());
  while (!query.empty() && iswspace(query.back())) query.pop_back();
  if (query.empty()) return;
  const int start = g_app.current_frame >= 0 ? g_app.current_frame : 0;
  const int found = findFrameFrom(g_app.stream, start, direction, query);
  if (found < 0) {
    MessageBeep(MB_ICONWARNING);
    SetWindowTextW(g_app.status, tr(L"No match", L"无匹配"));
    return;
  }
  if (found == g_app.current_frame && direction > 0) {
    const int next = findFrameFrom(g_app.stream, found, 1, query);
    if (next >= 0 && next != found)
      selectFrame(next);
    else
      selectFrame(found);
    return;
  }
  selectFrame(found);
}

void gotoField(const wchar_t* field) {
  if (!g_app.loaded) return;
  std::wstring value;
  if (!promptText(g_app.hwnd, tr(L"Go to", L"跳转到"),
                  field[0] == L'p'
                      ? tr(L"POC value (or ; first/last):", L"POC 值：")
                      : tr(L"Display index (0-based):", L"显示序号："),
                  L"", value))
    return;
  const std::wstring lower = lowerText(value);
  const auto& frames = g_app.stream.frames();
  if (lower == L"first" || lower == L"last") {
    const bool last = lower == L"last";
    const int count = static_cast<int>(frames.size());
    int target = -1;
    for (int i = 0; i < count; i++) {
      const int display = frames[static_cast<size_t>(i)].display_index >= 0
                              ? frames[static_cast<size_t>(i)].display_index
                              : i;
      if (!last &&
          (target < 0 ||
           display < (frames[static_cast<size_t>(target)].display_index >= 0
                          ? frames[static_cast<size_t>(target)].display_index
                          : target)))
        target = i;
      if (last &&
          (target < 0 ||
           display > (frames[static_cast<size_t>(target)].display_index >= 0
                          ? frames[static_cast<size_t>(target)].display_index
                          : target)))
        target = i;
    }
    if (target >= 0) selectFrame(target);
    return;
  }
  if (field[0] == L'd') {
    const int display = _wtoi(value.c_str());
    int target = -1;
    for (int i = 0; i < static_cast<int>(frames.size()); i++) {
      const int idx = frames[static_cast<size_t>(i)].display_index >= 0
                          ? frames[static_cast<size_t>(i)].display_index
                          : i;
      if (idx == display) {
        target = i;
        break;
      }
    }
    if (target >= 0)
      selectFrame(target);
    else
      MessageBeep(MB_ICONWARNING);
    return;
  }
  const int poc = _wtoi(value.c_str());
  int target = -1;
  int closest = INT_MAX;
  for (int i = 0; i < static_cast<int>(frames.size()); i++) {
    const int delta = std::abs(frames[static_cast<size_t>(i)].poc - poc);
    if (delta < closest) {
      closest = delta;
      target = i;
    }
  }
  if (target >= 0)
    selectFrame(target);
  else
    MessageBeep(MB_ICONWARNING);
}

void toggleBookmark() {
  if (!g_app.loaded || g_app.current_frame < 0) return;
  if (g_app.frame_list.hasBookmark(g_app.current_frame))
    g_app.bookmark_notes.erase(g_app.current_frame);
  g_app.frame_list.toggleBookmark(g_app.current_frame);
  updateStatus();
}

void jumpBookmark(int direction) {
  if (!g_app.loaded) return;
  const auto& bookmarks = g_app.frame_list.bookmarks();
  if (bookmarks.empty()) return;
  int target = -1;
  if (direction > 0) {
    auto it = bookmarks.upper_bound(g_app.current_frame);
    target = it != bookmarks.end() ? *it : *bookmarks.begin();
  } else {
    auto it = bookmarks.lower_bound(g_app.current_frame);
    target = it != bookmarks.begin() ? *std::prev(it) : *bookmarks.rbegin();
  }
  selectFrame(target);
}

void setAbStart() {
  if (!g_app.loaded || g_app.current_frame < 0) return;
  g_app.ab_start = g_app.current_frame;
  if (g_app.ab_end >= 0 && g_app.ab_end < g_app.ab_start) g_app.ab_end = -1;
  updateStatus();
}

void setAbEnd() {
  if (!g_app.loaded || g_app.current_frame < 0) return;
  g_app.ab_end = g_app.current_frame;
  if (g_app.ab_start < 0) g_app.ab_start = 0;
  if (g_app.ab_end < g_app.ab_start) std::swap(g_app.ab_start, g_app.ab_end);
  updateStatus();
}

void clearAb() {
  g_app.ab_start = -1;
  g_app.ab_end = -1;
  updateStatus();
}

void toggleFreeze() {
  if (!g_app.loaded) return;
  if (g_app.frozen) {
    g_app.frozen = false;
    updateFrozenUi();
    if (g_app.current_frame >= 0) requestVideo(g_app.current_frame);
    updateStatus();
    return;
  }
  const ImageData& current = g_app.video_view.image();
  if (current.bgra.empty()) return;
  if (g_app.playing || g_app.play_thread) stopPlayback(false);
  g_app.frozen_image = current;
  g_app.frozen = true;
  g_app.overlay_frozen = false;
  g_app.video_view.setGhostImage(g_app.frozen_image);
  g_app.video_view.setGhostEnabled(false);
  updateFrozenUi();
  updateStatus();
}

void toggleOverlayFrozen() {
  if (!g_app.loaded) return;
  if (g_app.overlay_frozen) {
    g_app.overlay_frozen = false;
    g_app.video_view.setGhostEnabled(false);
    updateFrozenUi();
    updateStatus();
    return;
  }
  if (g_app.frozen_image.bgra.empty()) {
    const ImageData& current = g_app.video_view.image();
    if (current.bgra.empty()) return;
    g_app.frozen_image = current;
  }
  g_app.frozen = false;
  g_app.overlay_frozen = true;
  g_app.video_view.setGhostImage(g_app.frozen_image);
  g_app.video_view.setGhostEnabled(true);
  updateFrozenUi();
  if (g_app.current_frame >= 0) requestVideo(g_app.current_frame);
  updateStatus();
}

void clearFrozen() {
  g_app.frozen = false;
  g_app.overlay_frozen = false;
  g_app.frozen_image = ImageData();
  g_app.video_view.clearGhost();
  updateFrozenUi();
  if (g_app.current_frame >= 0) requestVideo(g_app.current_frame);
  updateStatus();
}

void updateFrozenUi() {
  if (g_app.frozen)
    g_app.video_view.setAnnotation(tr(L"FROZEN", L"已冻结"));
  else if (g_app.overlay_frozen)
    g_app.video_view.setAnnotation(
        tr(L"Overlay frozen frame 50%", L"叠加冻结帧 50%"));
  else
    g_app.video_view.setAnnotation(L"");
}

void syncProbeMarker() {
  if (!g_app.loaded || g_app.current_frame < 0) return;
  const FrameInfo& frame =
      g_app.stream.frames()[static_cast<size_t>(g_app.current_frame)];
  const int grid = g_app.stream.codec() == Codec::H264
                       ? 16
                       : (g_app.stream.h265Sps().ctb_size() > 0
                              ? g_app.stream.h265Sps().ctb_size()
                              : 64);
  g_app.video_view.setSnapGrid(grid, grid);
}

void addProbeMarker() {
  if (g_app.current_frame < 0) return;
  const std::wstring text = g_app.video_view.probeText();
  int x = 0;
  int y = 0;
  int y_value = 0;
  int cb = 0;
  int cr = 0;
  if (swscanf(text.c_str(), L"X %d Y %d Y %d Cb %d Cr %d", &x, &y, &y_value,
              &cb, &cr) != 5)
    return;
  VideoView::Marker marker;
  marker.x = x;
  marker.y = y;
  marker.label = L"Y " + std::to_wstring(y_value) + L" Cb " +
                 std::to_wstring(cb) + L" Cr " + std::to_wstring(cr);
  g_app.frame_markers[g_app.current_frame].push_back(std::move(marker));
  g_app.video_view.setMarkers(g_app.frame_markers[g_app.current_frame]);
  updateStatus();
}

void clearMarkers() {
  if (g_app.current_frame >= 0) g_app.frame_markers.erase(g_app.current_frame);
  g_app.video_view.setMarkers({});
  updateStatus();
}

struct PromptState {
  std::wstring label;
  std::wstring value;
  bool ok = false;
  HWND edit = nullptr;
};

LRESULT CALLBACK promptProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
  auto* state =
      reinterpret_cast<PromptState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_NCCREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
      SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                        reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
      return TRUE;
    }
    case WM_CREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
      state = reinterpret_cast<PromptState*>(cs->lpCreateParams);
      HWND label = CreateWindowExW(
          0, L"STATIC", state->label.c_str(), WS_CHILD | WS_VISIBLE | SS_LEFT,
          px(12), px(12), px(396), px(20), hwnd, nullptr, g_app.inst, nullptr);
      state->edit =
          CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", state->value.c_str(),
                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                          px(12), px(38), px(396), px(24), hwnd,
                          reinterpret_cast<HMENU>(static_cast<INT_PTR>(100)),
                          g_app.inst, nullptr);
      HWND ok =
          CreateWindowExW(0, L"BUTTON", tr(L"OK", L"确定"),
                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                          px(240), px(76), px(80), px(28), hwnd,
                          reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)),
                          g_app.inst, nullptr);
      HWND cancel = CreateWindowExW(
          0, L"BUTTON", tr(L"Cancel", L"取消"),
          WS_CHILD | WS_VISIBLE | WS_TABSTOP, px(328), px(76), px(80), px(28),
          hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)),
          g_app.inst, nullptr);
      for (HWND control : {label, state->edit, ok, cancel})
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()),
                     TRUE);
      SetFocus(state->edit);
      SendMessageW(state->edit, EM_SETSEL, 0, -1);
      return 0;
    }
    case WM_COMMAND:
      if (LOWORD(wparam) == IDOK && state) {
        wchar_t text[1024] = {};
        GetWindowTextW(state->edit, text, 1024);
        state->value = text;
        state->ok = true;
        DestroyWindow(hwnd);
        return 0;
      }
      if (LOWORD(wparam) == IDCANCEL) {
        DestroyWindow(hwnd);
        return 0;
      }
      break;
    case WM_CLOSE:
      DestroyWindow(hwnd);
      return 0;
    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

bool promptText(HWND parent, const std::wstring& title,
                const std::wstring& label, const std::wstring& initial,
                std::wstring& out) {
  static bool registered = false;
  if (!registered) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = promptProc;
    wc.hInstance = g_app.inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"BsTextPrompt";
    RegisterClassExW(&wc);
    registered = true;
  }
  PromptState state;
  state.label = label;
  state.value = initial;
  RECT parent_rect = {};
  GetWindowRect(parent, &parent_rect);
  const int width = px(420);
  const int height = px(150);
  const int x =
      parent_rect.left + (parent_rect.right - parent_rect.left - width) / 2;
  const int y =
      parent_rect.top + (parent_rect.bottom - parent_rect.top - height) / 2;
  HWND hwnd =
      CreateWindowExW(WS_EX_DLGMODALFRAME, L"BsTextPrompt", title.c_str(),
                      WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, width, height,
                      parent, nullptr, g_app.inst, &state);
  if (!hwnd) return false;
  EnableWindow(parent, FALSE);
  ShowWindow(hwnd, SW_SHOW);
  SetForegroundWindow(hwnd);
  MSG msg;
  while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
    if (state.edit && msg.hwnd == state.edit && msg.message == WM_KEYDOWN) {
      if (msg.wParam == VK_RETURN) {
        SendMessageW(hwnd, WM_COMMAND, IDOK, 0);
        continue;
      }
      if (msg.wParam == VK_ESCAPE) {
        SendMessageW(hwnd, WM_COMMAND, IDCANCEL, 0);
        continue;
      }
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  EnableWindow(parent, TRUE);
  SetForegroundWindow(parent);
  if (state.ok) out = state.value;
  return state.ok;
}

void editBookmarkNote() {
  if (!g_app.loaded || g_app.current_frame < 0) return;
  std::wstring initial;
  auto it = g_app.bookmark_notes.find(g_app.current_frame);
  if (it != g_app.bookmark_notes.end()) initial = it->second;
  std::wstring value;
  if (!promptText(g_app.hwnd, tr(L"Bookmark Note", L"书签备注"),
                  tr(L"Note:", L"备注："), initial, value))
    return;
  if (value.empty())
    g_app.bookmark_notes.erase(g_app.current_frame);
  else
    g_app.bookmark_notes[g_app.current_frame] = value;
  if (!g_app.frame_list.hasBookmark(g_app.current_frame))
    g_app.frame_list.toggleBookmark(g_app.current_frame);
  updateStatus();
}

void updateSliceSummary() {
  g_app.slice_summary.clear();
  if (!g_app.loaded || g_app.current_frame < 0 ||
      (!g_app.show_overlay && !g_app.show_qp))
    return;
  const SliceCoverage coverage =
      g_app.stream.sliceCoverage(g_app.current_frame);
  if (!coverage.valid) return;
  wchar_t text[160];
  swprintf(
      text, 160,
      tr(L"slices %d  rows %d/%d  holes %d", L"切片 %d  行 %d/%d  空洞 %d"),
      coverage.slices, coverage.covered_rows, coverage.rows, coverage.holes);
  g_app.slice_summary = text;
}

void updateQpHeatmap() {
  if (!g_app.loaded || g_app.current_frame < 0 || !g_app.show_qp) {
    g_app.video_view.setQpHeatmap({}, 0, 0, 0, 0, false);
    return;
  }
  const SliceCoverage coverage =
      g_app.stream.sliceCoverage(g_app.current_frame);
  if (!coverage.valid) {
    g_app.video_view.setQpHeatmap({}, 0, 0, 0, 0, false);
    return;
  }
  int qp_min = 0;
  int qp_max = 0;
  bool first = true;
  for (int qp : coverage.block_qp) {
    if (qp < 0) continue;
    if (first) {
      qp_min = qp;
      qp_max = qp;
      first = false;
    } else {
      qp_min = std::min(qp_min, qp);
      qp_max = std::max(qp_max, qp);
    }
  }
  if (first) {
    g_app.video_view.setQpHeatmap({}, 0, 0, 0, 0, false);
    return;
  }
  g_app.video_view.setQpHeatmap(coverage.block_qp, coverage.columns,
                                coverage.rows, qp_min, qp_max, true);
  updateSliceSummary();
}

void rememberRecent(const std::wstring& path) {
  g_app.recent_files.erase(
      std::remove(g_app.recent_files.begin(), g_app.recent_files.end(), path),
      g_app.recent_files.end());
  g_app.recent_files.insert(g_app.recent_files.begin(), path);
  if (g_app.recent_files.size() > 10) g_app.recent_files.resize(10);
  g_app.session_path = path;
  g_app.session_frame = -1;
  if (g_app.hwnd) createMenu(g_app.hwnd);
}

void openFile(const std::wstring& path) { openFileAt(path, -1); }

void openFileAt(const std::wstring& path, int start_frame) {
  stopPlayback(false);
  resetFilterPanel();
  SetWindowTextW(g_app.find_edit, L"");
  SetWindowTextW(g_app.jump_edit, L"");
  g_app.frame_list.setFilter(FrameFilter());
  g_app.frame_markers.clear();
  g_app.bookmark_notes.clear();
  g_app.ab_start = -1;
  g_app.ab_end = -1;
  g_app.frozen = false;
  g_app.overlay_frozen = false;
  g_app.frozen_image = ImageData();
  g_app.video_view.clearGhost();
  g_app.video_view.setAnnotation(L"");
  g_app.video_view.setMarkers({});
  g_app.video_view.setQpHeatmap({}, 0, 0, 0, 0, false);
  g_app.slice_summary.clear();
  SetCursor(LoadCursorW(nullptr, IDC_WAIT));
  Stream loaded;
  std::string error;
  std::string media_error;
#ifdef BS_HAVE_FFMPEG
  std::unique_ptr<MediaFile> media;
#endif
  bool ok = false;
#ifdef BS_HAVE_FFMPEG
  auto candidate = std::make_unique<MediaFile>();
  std::vector<uint8_t> es;
  if (candidate->open(utf8(path), media_error)) {
    if (candidate->extractAnnexB(es, media_error)) {
      if (loaded.loadBuffer(std::move(es), error)) {
        candidate->applyTiming(loaded);
        media = std::move(candidate);
        ok = true;
      }
    }
  }
#endif
  if (!ok) {
    std::vector<uint8_t> buffer;
    std::string read_error;
    loaded = Stream();
    if (readFileW(path, buffer, read_error) &&
        loaded.loadBuffer(std::move(buffer), error)) {
      ok = true;
    } else if (error.empty()) {
      error = media_error.empty() ? read_error : media_error;
    }
  }
  SetCursor(LoadCursorW(nullptr, IDC_ARROW));
  if (!ok) {
    if (error.empty()) error = "cannot open file";
    MessageBoxW(g_app.hwnd, wide(error).c_str(),
                tr(L"Open failed", L"打开失败"), MB_OK | MB_ICONERROR);
    return;  // keep the previously loaded stream
  }
  if (loaded.frames().empty()) {
    std::wstring message =
        error.empty()
            ? tr(L"No access units could be identified. The file may not be "
                 L"a supported H.264/H.265 stream.",
                 L"无法识别任何图像单元。该文件可能不是受支持的 H.264/H.265 "
                 L"码流。")
            : wide(error);
    MessageBoxW(g_app.hwnd, message.c_str(), tr(L"Open failed", L"打开失败"),
                MB_OK | MB_ICONWARNING);
    return;  // keep the previously loaded stream
  }
  stopVideoWorker();
  stopThumbWorker();
  stopQualityWorker();
  g_app.quality.clear();
  g_app.quality_ready = false;
  g_app.chart.setQuality(nullptr);
  g_app.reference_path.clear();
  g_app.stream = std::move(loaded);
  g_app.loaded = true;
  g_app.path = path;
  syncProbeMarker();
  {
    const auto& frames = g_app.stream.frames();
    std::vector<size_t> order(frames.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
      const int da = frames[a].display_index;
      const int db = frames[b].display_index;
      if (da != db) return da < db;
      return a < b;
    });
    g_app.display_to_frame.resize(order.size());
    for (size_t position = 0; position < order.size(); position++)
      g_app.display_to_frame[position] = static_cast<int>(order[position]);
  }
  syncTimelineRange();
  g_app.current_frame = -1;
  g_app.video_frame = -1;
#ifdef BS_HAVE_FFMPEG
  g_app.media = std::move(media);
  g_app.container = g_app.media ? g_app.media->info() : ContainerInfo();
  g_app.thumb_media.reset();
  {
    auto thumb = std::make_unique<MediaFile>();
    std::vector<uint8_t> thumb_es;
    std::string thumb_error;
    if (thumb->open(utf8(path), thumb_error) &&
        thumb->extractAnnexB(thumb_es, thumb_error)) {
      g_app.thumb_media = std::move(thumb);
    }
  }
  applyPreviewColour();
#endif
  SetWindowTextW(g_app.hwnd,
                 (std::wstring(kTitle) + L" - " + baseName(path)).c_str());
  SetWindowTextW(g_app.info, streamInfoText().c_str());
  EnableWindow(g_app.btn_prev, FALSE);
  EnableWindow(g_app.btn_next, g_app.stream.frames().size() > 1);
#ifdef BS_HAVE_FFMPEG
  EnableWindow(g_app.btn_play, g_app.media && g_app.stream.frames().size() > 1);
#else
  EnableWindow(g_app.btn_play, FALSE);
#endif
  EnableWindow(g_app.btn_prev_key, FALSE);
  EnableWindow(g_app.btn_next_key, FALSE);
  g_app.frame_list.setStream(&g_app.stream);
  g_app.frame_list.refresh();
  g_app.chart.setStream(&g_app.stream);
  g_app.deps_view.setStream(&g_app.stream);
  g_app.thumbnails.setStream(&g_app.stream);
  g_app.refs_view.clear();
  g_app.syntax_tree.clear();
  g_app.hex_view.clear();
  g_app.video_view.clear(tr(L"Select a frame to decode", L"选择一帧进行解码"));

  startVideoWorker();
  startThumbWorker();
  rememberRecent(path);
  const int start =
      start_frame >= 0 &&
              start_frame < static_cast<int>(g_app.stream.frames().size())
          ? start_frame
          : 0;
  selectFrame(start);
  updateStatus();
  saveSettings();
}

void loadReferenceDialog(HWND hwnd) {
  if (!g_app.loaded) {
    MessageBoxW(hwnd, tr(L"Open a stream first.", L"请先打开码流。"), kTitle,
                MB_OK | MB_ICONINFORMATION);
    return;
  }
  wchar_t file[32768] = {};
  OPENFILENAMEW ofn = {};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = hwnd;
  ofn.lpstrFilter = tr(L"Raw YUV (*.yuv)\0*.yuv\0All files (*.*)\0*.*\0",
                       L"原始 YUV (*.yuv)\0*.yuv\0所有文件 (*.*)\0*.*\0");
  ofn.lpstrFile = file;
  ofn.nMaxFile = 32768;
  ofn.lpstrTitle = tr(L"Load reference YUV", L"加载参考 YUV");
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;
  if (!GetOpenFileNameW(&ofn)) return;
  stopQualityWorker();
  stopVideoWorker();
  g_app.reference_path = file;
  computeQualityAsync();
  g_app.chart.setMode(ChartView::ChartMode::Quality);
  g_app.video_frame = -1;
  startVideoWorker();
  if (g_app.current_frame >= 0) requestVideo(g_app.current_frame);
}

void openCompare(HWND hwnd) {
  auto pick = [&](const wchar_t* title, std::wstring& path) {
    wchar_t file[32768] = {};
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = filterForLanguage();
    ofn.lpstrFile = file;
    ofn.nMaxFile = 32768;
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;
    if (!GetOpenFileNameW(&ofn)) return false;
    path = file;
    return true;
  };
  std::wstring first;
  std::wstring second;
  if (!pick(tr(L"Select the first stream", L"选择第一条码流"), first)) return;
  if (!pick(tr(L"Select the second stream", L"选择第二条码流"), second)) return;
  CompareWindow::open(hwnd, g_app.inst, first, second);
}

void openDialog(HWND hwnd) {
  wchar_t file[32768] = {};
  OPENFILENAMEW ofn = {};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = hwnd;
  ofn.lpstrFilter = filterForLanguage();
  ofn.lpstrFile = file;
  ofn.nMaxFile = 32768;
  ofn.lpstrTitle = tr(L"Open media file", L"打开媒体文件");
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;
  if (GetOpenFileNameW(&ofn)) openFile(file);
}

std::wstring defaultExportName(const wchar_t* suffix) {
  std::wstring name = baseName(g_app.path);
  size_t dot = name.find_last_of(L'.');
  if (dot != std::wstring::npos && dot > 0) name.resize(dot);
  return name + suffix;
}

std::wstring frameExportName(const wchar_t* extension) {
  std::wstring name = defaultExportName(L"");
  return name + L"_frame" + std::to_wstring(g_app.current_frame) + extension;
}

void exportImage() {
  const ImageData& image = g_app.video_view.image();
  if (image.bgra.empty()) {
    MessageBoxW(g_app.hwnd,
                tr(L"Select a decoded frame before exporting.",
                   L"请先选择一帧并等待解码完成。"),
                kTitle, MB_OK | MB_ICONINFORMATION);
    return;
  }
  std::wstring default_name = frameExportName(L".png");
  wchar_t file[32768] = {};
  lstrcpynW(file, default_name.c_str(), 32768);
  OPENFILENAMEW ofn = {};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = g_app.hwnd;
  ofn.lpstrFilter =
      tr(L"PNG image (*.png)\0*.png\0BMP image (*.bmp)\0*.bmp\0All files "
         L"(*.*)\0*.*\0",
         L"PNG 图像 (*.png)\0*.png\0BMP 图像 (*.bmp)\0*.bmp\0所有文件 "
         L"(*.*)\0*.*\0");
  ofn.lpstrFile = file;
  ofn.nMaxFile = 32768;
  ofn.lpstrDefExt = L"png";
  ofn.lpstrTitle = tr(L"Export frame image", L"导出当前画面");
  ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER;
  if (!GetSaveFileNameW(&ofn)) return;
  std::string error;
  if (!writeImageFile(file, image, error)) {
    MessageBoxW(g_app.hwnd, wide(error).c_str(),
                tr(L"Export failed", L"导出失败"), MB_OK | MB_ICONERROR);
    return;
  }
  MessageBoxW(g_app.hwnd, tr(L"Image exported.", L"画面已导出。"),
              tr(L"Export complete", L"导出完成"), MB_OK | MB_ICONINFORMATION);
}

void exportYuv(bs::YuvLayout target = bs::YuvLayout::None) {
  const ImageData& image = g_app.video_view.image();
  if (image.planes.empty()) {
    MessageBoxW(g_app.hwnd,
                tr(L"Select a decoded frame before exporting.",
                   L"请先选择一帧并等待解码完成。"),
                kTitle, MB_OK | MB_ICONINFORMATION);
    return;
  }
  std::wstring default_name = frameExportName(L".yuv");
  wchar_t file[32768] = {};
  lstrcpynW(file, default_name.c_str(), 32768);
  OPENFILENAMEW ofn = {};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = g_app.hwnd;
  ofn.lpstrFilter = tr(L"Raw YUV (*.yuv)\0*.yuv\0All files (*.*)\0*.*\0",
                       L"原始 YUV (*.yuv)\0*.yuv\0所有文件 (*.*)\0*.*\0");
  ofn.lpstrFile = file;
  ofn.nMaxFile = 32768;
  ofn.lpstrDefExt = L"yuv";
  ofn.lpstrTitle = tr(L"Export raw YUV frame", L"导出当前帧 YUV");
  ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER;
  if (!GetSaveFileNameW(&ofn)) return;
  std::string error;
#ifdef BS_HAVE_FFMPEG
  if (target != bs::YuvLayout::None) {
    bs::YuvFrameView view;
    view.bit_depth = image.bit_depth;
    view.chroma_format = image.chroma_format;
    for (int p = 0; p < 3; p++) {
      const int pw = p == 0
                         ? image.width
                         : (image.chroma_format == 3 ? image.width
                                                     : (image.width + 1) / 2);
      const int ph = p == 0 ? image.height
                            : (image.chroma_format == 1 ? (image.height + 1) / 2
                                                        : image.height);
      view.planes[p] = {image.planes[static_cast<size_t>(p)].data(),
                        image.strides[static_cast<size_t>(p)], pw, ph};
    }
    std::vector<uint8_t> converted;
    if (!bs::yuvToYuv(view, target, converted, error)) {
      MessageBoxW(g_app.hwnd, wide(error).c_str(),
                  tr(L"Export failed", L"导出失败"), MB_OK | MB_ICONERROR);
      return;
    }
    if (!writeBinaryFile(file, converted, error)) {
      MessageBoxW(g_app.hwnd, wide(error).c_str(),
                  tr(L"Export failed", L"导出失败"), MB_OK | MB_ICONERROR);
      return;
    }
  } else
#endif
      if (!writeRawYuv(file, image, error)) {
    MessageBoxW(g_app.hwnd, wide(error).c_str(),
                tr(L"Export failed", L"导出失败"), MB_OK | MB_ICONERROR);
    return;
  }
  MessageBoxW(g_app.hwnd, tr(L"YUV frame exported.", L"YUV 已导出。"),
              tr(L"Export complete", L"导出完成"), MB_OK | MB_ICONINFORMATION);
}

enum class ExportKind { Frames, Nals, Cpb, Quality };

std::string csvEscape(const std::wstring& value) {
  const std::string text = utf8(value);
  const bool quote = text.find_first_of(",\"\r\n") != std::string::npos;
  std::string escaped;
  for (char ch : text) {
    if (ch == '"') escaped += '"';
    escaped += ch;
  }
  return quote ? "\"" + escaped + "\"" : escaped;
}

void exportBookmarks() {
  if (!g_app.loaded) {
    MessageBoxW(g_app.hwnd,
                tr(L"Open a stream before exporting.", L"请先打开码流再导出。"),
                kTitle, MB_OK | MB_ICONINFORMATION);
    return;
  }
  const auto& frames = g_app.stream.frames();
  std::string data("\xEF\xBB\xBF", 3);
  data += "frame,index,type,poc,qp,size,offset_ms,offset_hex,note\r\n";
  int count = 0;
  for (int frame : g_app.frame_list.bookmarks()) {
    if (frame < 0 || frame >= static_cast<int>(frames.size())) continue;
    const FrameInfo& f = frames[static_cast<size_t>(frame)];
    std::wstring note;
    auto it = g_app.bookmark_notes.find(frame);
    if (it != g_app.bookmark_notes.end()) note = it->second;
    const double time_ms = g_app.stream.frameTimeMs(f);
    char row[1024];
    snprintf(row, sizeof(row), "%d,%d,%s,%d,%d,%u,%.0f,0x%08X,%s\r\n",
             frame + 1, f.index, g_app.stream.frameTypeName(f).c_str(), f.poc,
             f.qp, static_cast<unsigned>(f.byte_size), time_ms,
             static_cast<unsigned>(f.byte_offset), csvEscape(note).c_str());
    data += row;
    count++;
  }
  if (count == 0) {
    MessageBoxW(g_app.hwnd, tr(L"No bookmarked frames.", L"没有书签帧。"),
                kTitle, MB_OK | MB_ICONINFORMATION);
    return;
  }
  std::wstring default_name = defaultExportName(L"_bookmarks.csv");
  wchar_t file[32768] = {};
  lstrcpynW(file, default_name.c_str(), 32768);
  OPENFILENAMEW ofn = {};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = g_app.hwnd;
  ofn.lpstrFilter = tr(L"CSV files (*.csv)\0*.csv\0All files (*.*)\0*.*\0",
                       L"CSV 文件 (*.csv)\0*.csv\0所有文件 (*.*)\0*.*\0");
  ofn.lpstrFile = file;
  ofn.nMaxFile = 32768;
  ofn.lpstrDefExt = L"csv";
  ofn.lpstrTitle = tr(L"Export bookmarked frames", L"导出书签帧");
  ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER;
  if (!GetSaveFileNameW(&ofn)) return;
  if (!writeFileW(file, data)) {
    MessageBoxW(g_app.hwnd,
                tr(L"Cannot write the CSV file.", L"无法写入 CSV 文件。"),
                tr(L"Export failed", L"导出失败"), MB_OK | MB_ICONERROR);
    return;
  }
  std::wstring message = tr(L"Exported ", L"已导出 ") + std::to_wstring(count) +
                         tr(L" bookmarked frames.", L" 个书签帧。");
  MessageBoxW(g_app.hwnd, message.c_str(), tr(L"Export complete", L"导出完成"),
              MB_OK | MB_ICONINFORMATION);
}

void exportCsv(ExportKind kind) {
  if (!g_app.loaded) {
    MessageBoxW(g_app.hwnd,
                tr(L"Open a stream before exporting.", L"请先打开码流再导出。"),
                kTitle, MB_OK | MB_ICONINFORMATION);
    return;
  }
  const bool frames = kind == ExportKind::Frames;
  const bool cpb = kind == ExportKind::Cpb;
  const bool quality = kind == ExportKind::Quality;
  const wchar_t* suffix = frames    ? L"_frames.csv"
                          : cpb     ? L"_cpb.csv"
                          : quality ? L"_quality.csv"
                                    : L"_nals.csv";
  std::wstring default_name = defaultExportName(suffix);
  wchar_t file[32768] = {};
  lstrcpynW(file, default_name.c_str(), 32768);

  OPENFILENAMEW ofn = {};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = g_app.hwnd;
  ofn.lpstrFilter = tr(L"CSV files (*.csv)\0*.csv\0All files (*.*)\0*.*\0",
                       L"CSV 文件 (*.csv)\0*.csv\0所有文件 (*.*)\0*.*\0");
  ofn.lpstrFile = file;
  ofn.nMaxFile = 32768;
  ofn.lpstrDefExt = L"csv";
  ofn.lpstrTitle = frames    ? tr(L"Export frame list", L"导出帧列表")
                   : cpb     ? tr(L"Export CPB model", L"导出 CPB 模型")
                   : quality ? tr(L"Export quality metrics", L"导出质量指标")
                             : tr(L"Export NAL list", L"导出 NAL 列表");
  ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_EXPLORER;
  if (!GetSaveFileNameW(&ofn)) return;

  std::string data("\xEF\xBB\xBF", 3);
  if (quality) {
    if (g_app.quality.empty()) {
      MessageBoxW(g_app.hwnd,
                  tr(L"Load a reference YUV first.", L"请先加载参考 YUV。"),
                  kTitle, MB_OK | MB_ICONINFORMATION);
      return;
    }
    data += "index,valid,psnr_y,psnr_avg,ssim,mse_avg,msad_avg\r\n";
    for (size_t i = 0; i < g_app.quality.size(); i++) {
      const auto& sample = g_app.quality[i];
      char row[128];
      std::snprintf(row, sizeof(row), "%zu,%d,%.4f,%.4f,%.6f,%.4f,%.4f\r\n", i,
                    sample.valid ? 1 : 0, sample.psnr_y, sample.psnr_avg,
                    sample.ssim, sample.mse_avg, sample.msad_avg);
      data += row;
    }
  } else {
    data += frames ? g_app.stream.framesCsv()
            : cpb  ? g_app.stream.cpbCsv()
                   : g_app.stream.nalsCsv();
  }
  if (!writeFileW(file, data)) {
    MessageBoxW(g_app.hwnd,
                tr(L"Cannot write the CSV file.", L"无法写入 CSV 文件。"),
                tr(L"Export failed", L"导出失败"), MB_OK | MB_ICONERROR);
    return;
  }
  size_t count = frames    ? g_app.stream.frames().size()
                 : cpb     ? g_app.stream.cpbModel().samples.size()
                 : quality ? g_app.quality.size()
                           : g_app.stream.nals().size();
  std::wstring message = tr(L"Exported ", L"已导出 ") + std::to_wstring(count) +
                         (frames    ? tr(L" frame rows.", L" 行帧记录。")
                          : cpb     ? tr(L" CPB rows.", L" 行 CPB 记录。")
                          : quality ? tr(L" quality rows.", L" 行质量记录。")
                                    : tr(L" NAL rows.", L" 行 NAL 记录。"));
  MessageBoxW(g_app.hwnd, message.c_str(), tr(L"Export complete", L"导出完成"),
              MB_OK | MB_ICONINFORMATION);
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
  switch (msg) {
    case WM_CREATE: {
      g_app.hwnd = hwnd;
      InitializeCriticalSection(&g_app.video_lock);
      g_app.video_lock_ready = true;
      g_app.video_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
      g_app.video_stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
      InitializeCriticalSection(&g_app.thumb_lock);
      g_app.thumb_lock_ready = true;
      g_app.thumb_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
      g_app.thumb_stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
      g_app.quality_stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
      loadSettings();
      DragAcceptFiles(hwnd, TRUE);
      createMenu(hwnd);
      g_app.btn_open =
          makeButton(hwnd, tr(L"Open...", L"打开..."), IDC_BTN_OPEN);
      g_app.btn_prev =
          makeButton(hwnd, tr(L"< Prev", L"< 上一帧"), IDC_BTN_PREV);
      g_app.btn_next =
          makeButton(hwnd, tr(L"Next >", L"下一帧 >"), IDC_BTN_NEXT);
      g_app.btn_play = makeButton(hwnd, tr(L"Play", L"播放"), IDC_BTN_PLAY);
      g_app.btn_prev_key =
          makeButton(hwnd, tr(L"Prev Key", L"上个关键帧"), IDC_BTN_PREV_KEY);
      g_app.btn_next_key =
          makeButton(hwnd, tr(L"Next Key", L"下个关键帧"), IDC_BTN_NEXT_KEY);
      g_app.timeline.create(hwnd, g_app.inst, IDC_TIMELINE);
      g_app.timeline.setThumbProvider([](int frame) {
        TimelineView::ThumbView view;
        if (const ThumbnailStrip::Thumb* thumb =
                g_app.thumbnails.thumbnail(frame)) {
          view.bgra = thumb->bgra.data();
          view.width = thumb->width;
          view.height = thumb->height;
        }
        return view;
      });
      g_app.find_label = makeLabel(hwnd, tr(L"Find", L"搜索"), IDC_FIND_LABEL);
      g_app.find_edit =
          makeEdit(hwnd, IDC_FILTER_EDIT,
                   tr(L"field=value or text (poc=, qp=, sei, hdr10plus)",
                      L"字段=值 或 文本（poc=、qp=、sei、hdr10plus）"));
      g_app.filter_i = makeCheck(hwnd, tr(L"I", L"I"), IDC_FILTER_TYPE_I);
      g_app.filter_p = makeCheck(hwnd, tr(L"P", L"P"), IDC_FILTER_TYPE_P);
      g_app.filter_b = makeCheck(hwnd, tr(L"B", L"B"), IDC_FILTER_TYPE_B);
      g_app.filter_idr =
          makeCheck(hwnd, tr(L"IDR", L"IDR"), IDC_FILTER_TYPE_IDR);
      g_app.filter_irap =
          makeCheck(hwnd, tr(L"IRAP", L"IRAP"), IDC_FILTER_TYPE_IRAP);
      g_app.filter_bookmarked =
          makeCheck(hwnd, tr(L"Marked", L"书签"), IDC_FILTER_BOOKMARKED);
      g_app.filter_label =
          makeLabel(hwnd, tr(L"NAL", L"NAL"), IDC_FILTER_NAL_LABEL);
      g_app.filter_nal = makeEdit(hwnd, IDC_FILTER_NAL, tr(L"type", L"类型"));
      g_app.filter_qp_min =
          makeEdit(hwnd, IDC_FILTER_QP_MIN, tr(L"QP min", L"QP 下限"));
      g_app.filter_qp_max =
          makeEdit(hwnd, IDC_FILTER_QP_MAX, tr(L"QP max", L"QP 上限"));
      g_app.filter_size_min =
          makeEdit(hwnd, IDC_FILTER_SIZE_MIN, tr(L"size >= B", L"大小 ≥ B"));
      g_app.filter_apply =
          makeButton(hwnd, tr(L"Apply", L"应用"), IDC_FILTER_APPLY);
      g_app.filter_clear =
          makeButton(hwnd, tr(L"Clear", L"清除"), IDC_FILTER_CLEAR);
      g_app.jump_label = makeLabel(hwnd, tr(L"Go", L"跳转"), IDC_JUMP_LABEL);
      g_app.jump_edit = makeEdit(hwnd, IDC_JUMP_EDIT,
                                 tr(L"frame, off:0x1234, t:12.5, pts:12345",
                                    L"帧号, off:0x1234, t:12.5, pts:12345"));
      g_app.jump_go = makeButton(hwnd, tr(L"Go", L"跳转"), IDC_JUMP_GO);
      g_app.info = CreateWindowExW(
          0, L"STATIC",
          tr(L"Open a media file (Ctrl+O, or drag and drop)",
             L"打开媒体文件（Ctrl+O，或拖放文件）"),
          WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS, 0,
          0, 0, 0, hwnd,
          reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_INFO)), g_app.inst,
          nullptr);
      SendMessageW(g_app.info, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()),
                   TRUE);
      g_app.status = CreateWindowExW(
          0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, 0,
          0, 0, 0, hwnd,
          reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_INFO + 1)),
          g_app.inst, nullptr);
      SendMessageW(g_app.status, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()),
                   TRUE);
      g_app.frame_list.create(hwnd, g_app.inst, IDC_FRAME_LIST);
      g_app.syntax_tree.create(hwnd, g_app.inst, IDC_SYNTAX_TREE);
      g_app.hex_view.create(hwnd, g_app.inst, IDC_HEX_VIEW);
      g_app.tabs = CreateWindowExW(
          0, WC_TABCONTROLW, L"",
          WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_TABSTOP, 0, 0, 0, 0,
          hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TAB)),
          g_app.inst, nullptr);
      SendMessageW(g_app.tabs, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont()),
                   TRUE);
      TCITEMW tab_item = {};
      tab_item.mask = TCIF_TEXT;
      tab_item.pszText = const_cast<wchar_t*>(tr(L"Hex", L"十六进制"));
      TabCtrl_InsertItem(g_app.tabs, 0, &tab_item);
      tab_item.pszText = const_cast<wchar_t*>(tr(L"Video", L"画面"));
      TabCtrl_InsertItem(g_app.tabs, 1, &tab_item);
      tab_item.pszText = const_cast<wchar_t*>(tr(L"Refs", L"参考帧"));
      TabCtrl_InsertItem(g_app.tabs, 2, &tab_item);
      tab_item.pszText = const_cast<wchar_t*>(tr(L"Graph", L"依赖图"));
      TabCtrl_InsertItem(g_app.tabs, 3, &tab_item);
      g_app.active_tab = 1;
      TabCtrl_SetCurSel(g_app.tabs, g_app.active_tab);
      g_app.video_view.create(hwnd, g_app.inst, IDC_VIDEO_VIEW);
      g_app.refs_view.create(hwnd, g_app.inst, IDC_REFS_VIEW);
      g_app.deps_view.create(hwnd, g_app.inst, IDC_DEPS_VIEW);
      g_app.chart.create(hwnd, g_app.inst, IDC_CHART);
      g_app.thumbnails.create(hwnd, g_app.inst, IDC_THUMBNAILS);
      g_app.thumbnails.setRequestHandler(requestThumbnail);
      layout(hwnd);
      resetUi();
      startVideoWorker();
      applyThemeToControls(hwnd);
      return 0;
    }

    case WM_ERASEBKGND: {
      HDC dc = reinterpret_cast<HDC>(wparam);
      RECT rc;
      GetClientRect(hwnd, &rc);
      HBRUSH bg_brush = CreateSolidBrush(theme().window);
      FillRect(dc, &rc, bg_brush);
      DeleteObject(bg_brush);
      return 1;
    }

    case WM_SIZE:
      layout(hwnd);
      return 0;

    case WM_TIMER:
      if (wparam == kPlayPrefetchTimer) {
        KillTimer(hwnd, kPlayPrefetchTimer);
        if (!g_app.playing && !g_app.play_thread && g_app.loaded &&
            g_app.current_frame >= 0)
          startPlaySession(g_app.current_frame, false);
        return 0;
      }
      break;

    case WM_GETMINMAXINFO: {
      auto* mmi = reinterpret_cast<MINMAXINFO*>(lparam);
      RECT work = {};
      SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
      int w = static_cast<int>(work.right - work.left);
      int h = static_cast<int>(work.bottom - work.top);
      mmi->ptMinTrackSize.x = std::min(px(860), w * 3 / 4);
      mmi->ptMinTrackSize.y = std::min(px(560), h * 3 / 4);
      return 0;
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN: {
      HDC dc = reinterpret_cast<HDC>(wparam);
      const UiTheme& t = theme();
      SetTextColor(dc, t.text);
      SetBkMode(dc, t.dark ? OPAQUE : TRANSPARENT);
      if (t.dark)
        SetBkColor(dc, msg == WM_CTLCOLOREDIT ? t.alt_window : t.panel);
      static HBRUSH dark_brush = nullptr;
      if (t.dark) {
        if (!dark_brush) dark_brush = CreateSolidBrush(t.panel);
        // Keep the brush in sync with the active palette.
        static COLORREF last_color = 0;
        if (last_color != t.panel) {
          DeleteObject(dark_brush);
          dark_brush = CreateSolidBrush(t.panel);
          last_color = t.panel;
        }
        if (msg == WM_CTLCOLOREDIT) {
          static HBRUSH edit_brush = nullptr;
          static COLORREF edit_color = 0;
          if (!edit_brush || edit_color != t.alt_window) {
            if (edit_brush) DeleteObject(edit_brush);
            edit_brush = CreateSolidBrush(t.alt_window);
            edit_color = t.alt_window;
          }
          return reinterpret_cast<LRESULT>(edit_brush);
        }
        return reinterpret_cast<LRESULT>(dark_brush);
      }
      return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
    }

    case WM_COMMAND: {
      const int command = LOWORD(wparam);
      const int notify = HIWORD(wparam);
      (void)notify;
      if (command >= IDC_FILTER_TYPE_I && command <= IDC_FILTER_BOOKMARKED) {
        if (notify == BN_CLICKED) applyFrameFilter();
        return 0;
      }
      if (command >= IDM_FILE_RECENT_BASE &&
          command < IDM_FILE_RECENT_BASE + 10) {
        const size_t index =
            static_cast<size_t>(command - IDM_FILE_RECENT_BASE);
        if (index < g_app.recent_files.size())
          openFile(g_app.recent_files[index]);
        return 0;
      }
      if (command >= 2400 && command < 2400 + 32) {
        const size_t index = static_cast<size_t>(command - 2400);
        if (index < g_app.workspace_names.size())
          switchWorkspace(g_app.workspace_names[index]);
        return 0;
      }
      switch (command) {
        case IDC_BTN_OPEN:
        case IDM_FILE_OPEN:
          openDialog(hwnd);
          return 0;
        case IDC_BTN_PREV:
        case IDM_VIEW_PREV:
          navigateFrame(-1);
          return 0;
        case IDC_BTN_NEXT:
        case IDM_VIEW_NEXT:
          navigateFrame(1);
          return 0;
        case IDC_BTN_PLAY:
        case IDM_VIEW_PLAY:
          togglePlayback();
          return 0;
        case IDM_VIEW_SPEED_025:
        case IDM_VIEW_SPEED_050:
        case IDM_VIEW_SPEED_100:
        case IDM_VIEW_SPEED_150:
        case IDM_VIEW_SPEED_200:
        case IDM_VIEW_SPEED_400: {
          int percent = 100;
          switch (LOWORD(wparam)) {
            case IDM_VIEW_SPEED_025:
              percent = 25;
              break;
            case IDM_VIEW_SPEED_050:
              percent = 50;
              break;
            case IDM_VIEW_SPEED_150:
              percent = 150;
              break;
            case IDM_VIEW_SPEED_200:
              percent = 200;
              break;
            case IDM_VIEW_SPEED_400:
              percent = 400;
              break;
            default:
              percent = 100;
              break;
          }
          g_app.play_speed_percent.store(percent);
          CheckMenuRadioItem(GetMenu(hwnd), IDM_VIEW_SPEED_025,
                             IDM_VIEW_SPEED_400, LOWORD(wparam), MF_BYCOMMAND);
          return 0;
        }
        case IDM_VIEW_LOOP:
          g_app.play_loop.store(!g_app.play_loop.load());
          CheckMenuItem(GetMenu(hwnd), IDM_VIEW_LOOP,
                        MF_BYCOMMAND | (g_app.play_loop.load() ? MF_CHECKED
                                                               : MF_UNCHECKED));
          return 0;
        case IDM_VIEW_AB_START:
          setAbStart();
          return 0;
        case IDM_VIEW_AB_END:
          setAbEnd();
          return 0;
        case IDM_VIEW_AB_CLEAR:
          clearAb();
          return 0;
        case IDM_VIEW_BOOKMARK:
          toggleBookmark();
          return 0;
        case IDM_VIEW_BOOKMARK_NOTE:
          editBookmarkNote();
          return 0;
        case IDM_FILE_EXPORT_BOOKMARKS:
          exportBookmarks();
          return 0;
        case IDM_VIEW_PREV_BOOKMARK:
          jumpBookmark(-1);
          return 0;
        case IDM_VIEW_NEXT_BOOKMARK:
          jumpBookmark(1);
          return 0;
        case IDM_VIEW_CLEAR_BOOKMARKS:
          g_app.frame_list.clearBookmarks();
          g_app.bookmark_notes.clear();
          updateStatus();
          return 0;
        case IDM_VIEW_FREEZE:
          toggleFreeze();
          CheckMenuItem(
              GetMenu(hwnd), IDM_VIEW_FREEZE,
              MF_BYCOMMAND | (g_app.frozen ? MF_CHECKED : MF_UNCHECKED));
          return 0;
        case IDM_VIEW_FROZEN_OVERLAY:
          toggleOverlayFrozen();
          CheckMenuItem(GetMenu(hwnd), IDM_VIEW_FROZEN_OVERLAY,
                        MF_BYCOMMAND |
                            (g_app.overlay_frozen ? MF_CHECKED : MF_UNCHECKED));
          return 0;
        case IDM_VIEW_CLEAR_FROZEN:
          clearFrozen();
          CheckMenuItem(GetMenu(hwnd), IDM_VIEW_FREEZE,
                        MF_BYCOMMAND | MF_UNCHECKED);
          CheckMenuItem(GetMenu(hwnd), IDM_VIEW_FROZEN_OVERLAY,
                        MF_BYCOMMAND | MF_UNCHECKED);
          return 0;
        case IDM_VIEW_SNAP_BLOCKS:
          g_app.video_view.setSnapping(!g_app.video_view.snapping());
          CheckMenuItem(
              GetMenu(hwnd), IDM_VIEW_SNAP_BLOCKS,
              MF_BYCOMMAND |
                  (g_app.video_view.snapping() ? MF_CHECKED : MF_UNCHECKED));
          return 0;
        case IDM_VIEW_CLEAR_MARKERS:
          clearMarkers();
          return 0;
        case IDM_VIEW_COPY_PROBE:
          SetFocus(g_app.video_view.hwnd());
          SendMessageW(g_app.video_view.hwnd(), WM_CHAR, 3, 0);
          return 0;
        case IDC_FILTER_APPLY:
          applyFrameFilter();
          return 0;
        case IDC_FILTER_CLEAR:
          resetFilterPanel();
          g_app.frame_list.setFilter(FrameFilter());
          updateStatus();
          return 0;
        case IDC_JUMP_GO:
          runJump();
          return 0;
        case IDM_VIEW_FILTER:
          SetFocus(g_app.find_edit);
          SendMessageW(g_app.find_edit, EM_SETSEL, 0, -1);
          return 0;
        case IDM_VIEW_FIND_NEXT:
          findNext(1);
          return 0;
        case IDM_VIEW_FIND_PREV:
          findNext(-1);
          return 0;
        case IDM_VIEW_GOTO_POC:
        case IDM_VIEW_GOTO_DISPLAY:
          gotoField(LOWORD(wparam) == IDM_VIEW_GOTO_POC ? L"poc" : L"disp");
          return 0;
        case IDM_FILE_RECENT_CLEAR:
          g_app.recent_files.clear();
          saveSettings();
          if (g_app.hwnd) createMenu(g_app.hwnd);
          return 0;
        case IDM_FILE_SESSION_RESTORE:
          if (!g_app.session_path.empty())
            openFileAt(g_app.session_path, g_app.session_frame);
          return 0;
        case IDM_VIEW_WORKSPACE_SAVE:
          saveSettings();
          updateStatus();
          return 0;
        case IDM_VIEW_WORKSPACE_RESET:
          resetWorkspaceDefaults();
          return 0;
        case IDM_VIEW_WORKSPACE_ADD:
          addWorkspaceDialog();
          return 0;
        case IDM_VIEW_DARK_THEME:
          setDarkMode(!g_app.dark_theme);
          if (g_app.hwnd) createMenu(g_app.hwnd);
          return 0;
        case IDM_VIEW_FONT_DEC:
          setFontScale(g_app.font_scale - 25);
          if (g_app.hwnd) createMenu(g_app.hwnd);
          return 0;
        case IDM_VIEW_FONT_INC:
          setFontScale(g_app.font_scale + 25);
          if (g_app.hwnd) createMenu(g_app.hwnd);
          return 0;
        case IDM_VIEW_FONT_DEFAULT:
          setFontScale(100);
          if (g_app.hwnd) createMenu(g_app.hwnd);
          return 0;
        case IDM_VIEW_JUMP:
          SetFocus(g_app.jump_edit);
          SendMessageW(g_app.jump_edit, EM_SETSEL, 0, -1);
          return 0;
        case IDM_VIEW_ZOOM_IN:
          g_app.video_view.zoomIn();
          return 0;
        case IDM_VIEW_ZOOM_OUT:
          g_app.video_view.zoomOut();
          return 0;
        case IDM_VIEW_ZOOM_FIT:
          g_app.video_view.zoomFit();
          return 0;
        case IDM_VIEW_ZOOM_ACTUAL:
          g_app.video_view.zoomActual();
          return 0;
        case IDM_VIEW_CROSSHAIR: {
          const bool on = !g_app.video_view.crosshair();
          g_app.video_view.setCrosshair(on);
          CheckMenuItem(GetMenu(hwnd), IDM_VIEW_CROSSHAIR,
                        MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED));
          return 0;
        }
        case IDM_VIEW_MAGNIFIER: {
          const bool on = !g_app.video_view.magnifier();
          g_app.video_view.setMagnifier(on);
          CheckMenuItem(GetMenu(hwnd), IDM_VIEW_MAGNIFIER,
                        MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED));
          return 0;
        }
        case IDM_VIEW_FULLSCREEN:
          toggleFullscreen(hwnd);
          return 0;
        case IDC_BTN_PREV_KEY:
        case IDM_VIEW_PREV_KEY:
          selectKeyframe(-1);
          return 0;
        case IDC_BTN_NEXT_KEY:
        case IDM_VIEW_NEXT_KEY:
          selectKeyframe(1);
          return 0;
        case IDM_VIEW_PREV_GOP:
          selectGop(-1);
          return 0;
        case IDM_VIEW_NEXT_GOP:
          selectGop(1);
          return 0;
        case IDM_FILE_EXPORT_FRAMES:
          exportCsv(ExportKind::Frames);
          return 0;
        case IDM_FILE_EXPORT_NALS:
          exportCsv(ExportKind::Nals);
          return 0;
        case IDM_FILE_EXPORT_CPB:
          exportCsv(ExportKind::Cpb);
          return 0;
        case IDM_FILE_EXPORT_QUALITY:
          exportCsv(ExportKind::Quality);
          return 0;
        case IDM_FILE_EXPORT_IMAGE:
          exportImage();
          return 0;
        case IDM_FILE_EXPORT_YUV:
          exportYuv();
          return 0;
        case IDM_FILE_EXPORT_YUV_I420:
          exportYuv(bs::YuvLayout::I420);
          return 0;
        case IDM_FILE_EXPORT_YUV_I422:
          exportYuv(bs::YuvLayout::I422);
          return 0;
        case IDM_FILE_EXPORT_YUV_I444:
          exportYuv(bs::YuvLayout::I444);
          return 0;
        case IDM_FILE_EXPORT_YUV_P010:
          exportYuv(bs::YuvLayout::P010);
          return 0;
        case IDM_FILE_EXPORT_YUV_P210:
          exportYuv(bs::YuvLayout::P210);
          return 0;
        case IDM_FILE_COMPARE:
          openCompare(hwnd);
          return 0;
        case IDM_FILE_REFERENCE:
          loadReferenceDialog(hwnd);
          return 0;
        case IDM_FILE_YUV_VIEWER: {
          int w = 1920;
          int h = 1080;
          if (g_app.loaded) {
            if (g_app.stream.codec() == Codec::H264) {
              w = g_app.stream.h264Sps().width();
              h = g_app.stream.h264Sps().height();
            } else if (g_app.stream.codec() == Codec::H265) {
              w = g_app.stream.h265Sps().display_width();
              h = g_app.stream.h265Sps().display_height();
            }
          }
          YuvViewerWindow::open(hwnd, g_app.inst, w, h);
          return 0;
        }
        case IDM_VIEW_DIFF:
          if (g_app.reference_path.empty()) {
            MessageBoxW(
                g_app.hwnd,
                tr(L"Load a reference YUV first.", L"请先加载参考 YUV。"),
                kTitle, MB_OK | MB_ICONINFORMATION);
            return 0;
          }
          g_app.show_diff = !g_app.show_diff;
          if (g_app.playing) stopPlayback(false);
          CheckMenuItem(
              GetMenu(hwnd), IDM_VIEW_DIFF,
              MF_BYCOMMAND | (g_app.show_diff ? MF_CHECKED : MF_UNCHECKED));
          if (g_app.current_frame >= 0) {
            g_app.video_frame = -1;
            requestVideo(g_app.current_frame);
          }
          return 0;
        case IDM_VIEW_CHART_QUALITY:
          g_app.chart.setMode(ChartView::ChartMode::Quality);
          return 0;
        case IDM_VIEW_CHART_RESET_ZOOM:
          g_app.chart.resetZoom();
          return 0;
        case IDM_VIEW_CHART_ANOMALIES:
          g_app.chart.setAnomalyMarkers(!g_app.chart.anomalyMarkers());
          CheckMenuItem(
              GetMenu(hwnd), IDM_VIEW_CHART_ANOMALIES,
              MF_BYCOMMAND |
                  (g_app.chart.anomalyMarkers() ? MF_CHECKED : MF_UNCHECKED));
          return 0;
        case IDM_VIEW_COMP_COLOUR:
        case IDM_VIEW_COMP_Y:
        case IDM_VIEW_COMP_CB:
        case IDM_VIEW_COMP_CR: {
          const int component = LOWORD(wparam) - IDM_VIEW_COMP_COLOUR;
          g_app.video_view.setComponent(component);
          CheckMenuRadioItem(GetMenu(hwnd), IDM_VIEW_COMP_COLOUR,
                             IDM_VIEW_COMP_CR, LOWORD(wparam), MF_BYCOMMAND);
          return 0;
        }
        case IDM_VIEW_BITWIN_1:
        case IDM_VIEW_BITWIN_2:
        case IDM_VIEW_BITWIN_5:
          g_app.bit_window_sec =
              LOWORD(wparam) == IDM_VIEW_BITWIN_5
                  ? 5
                  : (LOWORD(wparam) == IDM_VIEW_BITWIN_2 ? 2 : 1);
          g_app.chart.setBitWindow(g_app.bit_window_sec);
          return 0;
        case IDM_VIEW_MATRIX_AUTO:
          g_app.preview_matrix = -1;
          applyPreviewColour();
          return 0;
        case IDM_VIEW_MATRIX_601:
          g_app.preview_matrix = 5;
          applyPreviewColour();
          return 0;
        case IDM_VIEW_MATRIX_709:
          g_app.preview_matrix = 1;
          applyPreviewColour();
          return 0;
        case IDM_VIEW_MATRIX_2020:
          g_app.preview_matrix = 9;
          applyPreviewColour();
          return 0;
        case IDM_VIEW_RANGE_AUTO:
          g_app.preview_range = -1;
          applyPreviewColour();
          return 0;
        case IDM_VIEW_RANGE_LIMITED:
          g_app.preview_range = 0;
          applyPreviewColour();
          return 0;
        case IDM_VIEW_RANGE_FULL:
          g_app.preview_range = 1;
          applyPreviewColour();
          return 0;
        case IDM_VIEW_CHART_SIZE:
          g_app.chart.setMode(ChartView::ChartMode::FrameSize);
          CheckMenuRadioItem(GetMenu(hwnd), IDM_VIEW_CHART_SIZE,
                             IDM_VIEW_CHART_CPB, IDM_VIEW_CHART_SIZE,
                             MF_BYCOMMAND);
          return 0;
        case IDM_VIEW_CHART_CPB:
          g_app.chart.setMode(ChartView::ChartMode::Cpb);
          CheckMenuRadioItem(GetMenu(hwnd), IDM_VIEW_CHART_SIZE,
                             IDM_VIEW_CHART_CPB, IDM_VIEW_CHART_CPB,
                             MF_BYCOMMAND);
          return 0;
        case IDM_VIEW_CHART_BITS:
          g_app.chart.setMode(ChartView::ChartMode::Bits);
          return 0;
        case IDM_VIEW_CONFORMANCE:
          showConformance();
          return 0;
        case IDM_VIEW_OVERLAY:
          g_app.show_overlay = !g_app.show_overlay;
          CheckMenuItem(
              GetMenu(hwnd), IDM_VIEW_OVERLAY,
              MF_BYCOMMAND | (g_app.show_overlay ? MF_CHECKED : MF_UNCHECKED));
          if (g_app.loaded && g_app.current_frame >= 0)
            g_app.video_view.setOverlay(
                g_app.show_overlay
                    ? g_app.stream.sliceOverlay(g_app.current_frame)
                    : std::vector<OverlayLine>());
          updateSliceSummary();
          updateStatus();
          return 0;
        case IDM_VIEW_QP_HEATMAP:
          g_app.show_qp = !g_app.show_qp;
          CheckMenuItem(
              GetMenu(hwnd), IDM_VIEW_QP_HEATMAP,
              MF_BYCOMMAND | (g_app.show_qp ? MF_CHECKED : MF_UNCHECKED));
          updateQpHeatmap();
          updateStatus();
          return 0;
        case IDM_VIEW_RELOAD:
          if (!g_app.path.empty()) openFile(g_app.path);
          return 0;
        case IDM_FILE_EXIT:
          SendMessageW(hwnd, WM_CLOSE, 0, 0);
          return 0;
        case IDM_HELP_ABOUT:
          MessageBoxW(
              hwnd,
              tr(L"Bitstream Inspector 0.5.2\n\n"
                 L"Annex B and container H.264/H.265 analyzer.\n"
                 L"Independent implementation based on the published "
                 L"ITU-T H.264 and H.265 syntax specifications.\n\n"
                 L"Not affiliated with Elecard or any commercial product.",
                 L"码流分析器 0.5.2\n\n"
                 L"支持 Annex B 裸流与容器封装的 H.264/H.265 分析。\n"
                 L"基于公开的 ITU-T H.264/H.265 语法规范独立实现。\n\n"
                 L"与 Elecard 或任何商业产品无关联。"),
              kTitle, MB_OK | MB_ICONINFORMATION);
          return 0;
        case IDM_LANG_EN:
        case IDM_LANG_ZH: {
          Lang target = LOWORD(wparam) == IDM_LANG_ZH ? Lang::Zh : Lang::En;
          if (target != language()) {
            setLanguage(target);
            applyLanguage(hwnd);
          }
          return 0;
        }
        default:
          break;
      }
      break;
    }

    case WM_NOTIFY: {
      auto* hdr = reinterpret_cast<NMHDR*>(lparam);
      if (hdr->hwndFrom == g_app.tabs && hdr->code == TCN_SELCHANGE) {
        g_app.active_tab = TabCtrl_GetCurSel(g_app.tabs);
        layout(hwnd);
        if (g_app.active_tab == 1) requestVideo(g_app.current_frame);
        if (g_app.active_tab == 3) {
          g_app.deps_view.setSelected(g_app.current_frame);
          g_app.deps_view.invalidate();
        }
        return 0;
      }
      if (hdr->hwndFrom == g_app.frame_list.hwnd())
        return g_app.frame_list.handleNotify(hdr);
      if (hdr->hwndFrom == g_app.syntax_tree.hwnd())
        return g_app.syntax_tree.handleNotify(hdr);
      break;
    }

    case WM_APP_FRAME_CHANGED:
      selectFrame(static_cast<int>(wparam));
      return 0;

    case WM_APP_FRAME_FROM_CHART:
      selectFrame(static_cast<int>(wparam));
      return 0;

    case WM_APP_FRAME_FROM_GRAPH:
    case WM_APP_FRAME_FROM_TIMELINE:
      selectFrame(static_cast<int>(wparam));
      return 0;

    case WM_APP_SYNTAX_SELECTED:
      onSyntaxSelected();
      return 0;

    case WM_APP_VIDEO_READY: {
      auto* result = reinterpret_cast<VideoResult*>(lparam);
      if (result) {
        if (g_app.frozen) {
          delete result;
          return 0;
        }
        if (result->generation == g_app.video_generation.load() &&
            result->frame == g_app.current_frame) {
          if (!result->ok) {
            g_app.video_frame = -1;
            g_app.video_view.clear(tr(L"Decode failed: ", L"解码失败：") +
                                   wide(result->error));
          } else {
            g_app.video_frame = result->frame;
            std::wstring note;
            if (result->keyframe_only)
              note = tr(L"Keyframe preview (raw stream has no timestamps)",
                        L"关键帧预览（裸流不含时间戳）");
            g_app.video_view.setImage(std::move(result->image), note);
          }
        }
        delete result;
      }
      return 0;
    }

    case WM_APP_THUMB_READY: {
      auto* result = reinterpret_cast<ThumbResult*>(lparam);
      if (result) {
        if (result->ok && result->generation == g_app.thumb_generation.load() &&
            result->frame >= 0 &&
            result->frame < static_cast<int>(g_app.stream.frames().size())) {
          ThumbnailStrip::Thumb thumb;
          thumb.bgra = std::move(result->bgra);
          thumb.width = result->width;
          thumb.height = result->height;
          g_app.thumbnails.setThumbnail(result->frame, std::move(thumb));
        }
        delete result;
      }
      return 0;
    }

    case WM_APP_THUMBNAIL_SELECTED:
    case WM_APP_REF_SELECTED:
      selectFrame(static_cast<int>(wparam));
      return 0;

    case WM_APP_QUALITY_READY: {
      auto* result = reinterpret_cast<QualityResult*>(lparam);
      if (result) {
        if (result->generation == g_app.quality_generation.load() &&
            result->ok) {
          g_app.quality = std::move(result->samples);
          g_app.quality_ready = true;
          g_app.chart.setQuality(&g_app.quality);
          g_app.chart.setMode(ChartView::ChartMode::Quality);
        } else if (!result->ok && !result->error.empty()) {
          g_app.quality_ready = false;
          SetWindowTextW(g_app.status, wide(result->error).c_str());
        }
        delete result;
      }
      return 0;
    }

    case WM_APP_PLAY_FRAME: {
      auto* result = reinterpret_cast<PlayFrameResult*>(lparam);
      if (result) {
        if (g_app.frozen) {
          delete result;
          return 0;
        }
        if (g_app.playing &&
            result->generation == g_app.play_generation.load()) {
          g_app.current_frame = result->frame;
          g_app.video_frame = result->frame;
          updateQpHeatmap();
          g_app.frame_list.selectQuiet(result->frame, false);
          syncTimelinePosition();
          auto marker_it = g_app.frame_markers.find(result->frame);
          g_app.video_view.setMarkers(marker_it != g_app.frame_markers.end()
                                          ? marker_it->second
                                          : std::vector<VideoView::Marker>());
          const ULONGLONG now = GetTickCount64();
          if (now - g_app.play_aux_tick >= 250) {
            g_app.play_aux_tick = now;
            g_app.frame_list.selectQuiet(result->frame, true);
            g_app.chart.setSelected(result->frame);
            g_app.thumbnails.setSelected(result->frame);
          }
          if (g_app.show_overlay)
            g_app.video_view.setOverlay(
                g_app.stream.sliceOverlay(result->frame));
          else
            g_app.video_view.setOverlay({});
          g_app.video_view.setImage(std::move(result->image), L"");
          updateStatus();
        }
        delete result;
      }
      return 0;
    }

    case WM_APP_PLAY_ENDED: {
      auto* result = reinterpret_cast<PlayEnded*>(lparam);
      if (result) {
        if (result->generation == g_app.play_generation.load()) {
          if (!result->error.empty())
            SetWindowTextW(g_app.status, wide(result->error).c_str());
          stopPlayback(true);
        }
        delete result;
      }
      return 0;
    }

    case WM_APP_VIDEO_TOGGLE_FULLSCREEN:
      toggleFullscreen(hwnd);
      return 0;

    case WM_APP_VIDEO_ESCAPE:
      if (g_app.fullscreen) toggleFullscreen(hwnd);
      return 0;

    case WM_APP_VIDEO_ADD_MARKER:
      addProbeMarker();
      return 0;

    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(hwnd, &ps);
      {
        HBRUSH bg_brush = CreateSolidBrush(theme().window);
        FillRect(dc, &ps.rcPaint, bg_brush);
        DeleteObject(bg_brush);
      }
      HPEN pen = CreatePen(PS_SOLID, 1, theme().border);
      HGDIOBJ old = SelectObject(dc, pen);
      int x = g_app.split_left.left +
              (g_app.split_left.right - g_app.split_left.left) / 2;
      MoveToEx(dc, x, g_app.split_left.top, nullptr);
      LineTo(dc, x, g_app.split_left.bottom);
      int y = g_app.split_mid.top +
              (g_app.split_mid.bottom - g_app.split_mid.top) / 2;
      MoveToEx(dc, g_app.split_mid.left, y, nullptr);
      LineTo(dc, g_app.split_mid.right, y);
      SelectObject(dc, old);
      DeleteObject(pen);
      EndPaint(hwnd, &ps);
      return 0;
    }

    case WM_SETCURSOR:
      if (LOWORD(lparam) == HTCLIENT) {
        POINT pt = {};
        GetCursorPos(&pt);
        ScreenToClient(hwnd, &pt);
        int hit = hitSplitter(pt.x, pt.y);
        if (hit) {
          SetCursor(LoadCursorW(nullptr, hit == 1 ? IDC_SIZEWE : IDC_SIZENS));
          return TRUE;
        }
      }
      break;

    case WM_LBUTTONDOWN: {
      int x = static_cast<short>(LOWORD(lparam));
      int y = static_cast<short>(HIWORD(lparam));
      int hit = hitSplitter(x, y);
      if (hit) {
        g_app.drag = hit;
        if (hit == 1) {
          int divider = g_app.split_left.left +
                        (g_app.split_left.right - g_app.split_left.left) / 2;
          g_app.drag_offset = x - divider;
        } else {
          int divider = g_app.split_mid.top +
                        (g_app.split_mid.bottom - g_app.split_mid.top) / 2;
          g_app.drag_offset = y - divider;
        }
        SetCapture(hwnd);
        SetCursor(LoadCursorW(nullptr, hit == 1 ? IDC_SIZEWE : IDC_SIZENS));
        return 0;
      }
      break;
    }

    case WM_MOUSEMOVE: {
      int x = static_cast<short>(LOWORD(lparam));
      int y = static_cast<short>(HIWORD(lparam));
      if (g_app.drag == 1) {
        RECT rc;
        GetClientRect(hwnd, &rc);
        int pad = px(6);
        int content_w = std::max(1, static_cast<int>(rc.right) - 3 * pad);
        int divider = x - g_app.drag_offset;
        int left_w = divider - pad - pad / 2;
        int min_left = std::min(px(240), content_w / 3);
        int max_left = std::max(min_left, content_w - px(240));
        left_w = std::min(std::max(left_w, min_left), max_left);
        g_app.left_ratio = static_cast<float>(left_w) / content_w;
        layout(hwnd);
        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
        return 0;
      }
      if (g_app.drag == 2) {
        int pad = px(6);
        int avail = std::max(1, g_app.list_height - pad);
        int divider = y - g_app.drag_offset;
        int tree_h = divider - g_app.content_top - pad / 2;
        int min_tree = std::min(px(100), avail / 3);
        int max_tree = std::max(min_tree, avail - px(80));
        tree_h = std::min(std::max(tree_h, min_tree), max_tree);
        g_app.tree_ratio = static_cast<float>(tree_h) / avail;
        layout(hwnd);
        SetCursor(LoadCursorW(nullptr, IDC_SIZENS));
        return 0;
      }
      int hit = hitSplitter(x, y);
      SetCursor(
          LoadCursorW(nullptr, hit == 1 ? IDC_SIZEWE
                                        : (hit == 2 ? IDC_SIZENS : IDC_ARROW)));
      break;
    }

    case WM_LBUTTONUP:
      if (g_app.drag) {
        g_app.drag = 0;
        ReleaseCapture();
        return 0;
      }
      break;

    case WM_CAPTURECHANGED:
      g_app.drag = 0;
      return 0;

    case WM_DROPFILES: {
      HDROP drop = reinterpret_cast<HDROP>(wparam);
      wchar_t path[32768] = {};
      UINT len = DragQueryFileW(drop, 0, path, 32767);
      DragFinish(drop);
      if (len > 0) openFile(path);
      return 0;
    }

    case WM_CLOSE:
      if (g_app.loaded && g_app.current_frame >= 0)
        g_app.session_frame = g_app.current_frame;
      saveSettings();
      DestroyWindow(hwnd);
      return 0;

    case WM_DESTROY:
      KillTimer(hwnd, kPlayPrefetchTimer);
      stopPlayback(false);
      stopVideoWorker();
      stopThumbWorker();
      stopQualityWorker();
      if (g_app.quality_stop) {
        CloseHandle(g_app.quality_stop);
        g_app.quality_stop = nullptr;
      }
      if (g_app.thumb_event) {
        CloseHandle(g_app.thumb_event);
        g_app.thumb_event = nullptr;
      }
      if (g_app.thumb_stop_event) {
        CloseHandle(g_app.thumb_stop_event);
        g_app.thumb_stop_event = nullptr;
      }
      if (g_app.thumb_lock_ready) {
        DeleteCriticalSection(&g_app.thumb_lock);
        g_app.thumb_lock_ready = false;
      }
      if (g_app.video_event) {
        CloseHandle(g_app.video_event);
        g_app.video_event = nullptr;
      }
      if (g_app.video_stop_event) {
        CloseHandle(g_app.video_stop_event);
        g_app.video_stop_event = nullptr;
      }
      if (g_app.video_lock_ready) {
        DeleteCriticalSection(&g_app.video_lock);
        g_app.video_lock_ready = false;
      }
      if (g_app.play_stop) {
        CloseHandle(g_app.play_stop);
        g_app.play_stop = nullptr;
      }
      if (g_app.play_run) {
        CloseHandle(g_app.play_run);
        g_app.play_run = nullptr;
      }
      PostQuitMessage(0);
      return 0;

    default:
      break;
  }
  return DefWindowProcW(hwnd, msg, wparam, lparam);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
  SetProcessDPIAware();
  initDpi();
  initCommonControls();

  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = wndProc;
  wc.hInstance = inst;
  HICON app_icon = LoadIconW(inst, MAKEINTRESOURCEW(101));
  if (!app_icon) app_icon = LoadIconW(nullptr, IDI_APPLICATION);
  wc.hIcon = app_icon;
  wc.hIconSm = app_icon;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
  wc.lpszClassName = kWindowClass;
  if (!RegisterClassExW(&wc)) return 1;

  g_app.inst = inst;
  RECT work = {};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  int win_w = px(1280);
  int win_h = px(820);
  int avail_w = static_cast<int>(work.right - work.left) - px(40);
  int avail_h = static_cast<int>(work.bottom - work.top) - px(40);
  if (avail_w > 0 && win_w > avail_w) win_w = avail_w;
  if (avail_h > 0 && win_h > avail_h) win_h = avail_h;
  g_app.hwnd = CreateWindowExW(WS_EX_ACCEPTFILES, kWindowClass, kTitle,
                               WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                               CW_USEDEFAULT, CW_USEDEFAULT, win_w, win_h,
                               nullptr, nullptr, inst, nullptr);
  if (!g_app.hwnd) return 1;

  ShowWindow(g_app.hwnd, show);
  UpdateWindow(g_app.hwnd);

  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  if (argv) {
    if (argc >= 2) openFile(argv[1]);
    LocalFree(argv);
  }

  ACCEL accel[] = {
      {FVIRTKEY | FCONTROL, 'O', IDM_FILE_OPEN},
      {FVIRTKEY | FCONTROL, 'E', IDM_FILE_EXPORT_FRAMES},
      {FVIRTKEY, VK_F5, IDM_VIEW_RELOAD},
      {FVIRTKEY, VK_F11, IDM_VIEW_FULLSCREEN},
      {FVIRTKEY | FCONTROL, VK_OEM_PLUS, IDM_VIEW_ZOOM_IN},
      {FVIRTKEY | FCONTROL, VK_ADD, IDM_VIEW_ZOOM_IN},
      {FVIRTKEY | FCONTROL, VK_OEM_MINUS, IDM_VIEW_ZOOM_OUT},
      {FVIRTKEY | FCONTROL, VK_SUBTRACT, IDM_VIEW_ZOOM_OUT},
      {FVIRTKEY | FCONTROL, '0', IDM_VIEW_ZOOM_FIT},
      {FVIRTKEY | FCONTROL, '1', IDM_VIEW_ZOOM_ACTUAL},
      {FVIRTKEY | FALT, VK_LEFT, IDM_VIEW_PREV},
      {FVIRTKEY | FALT, VK_RIGHT, IDM_VIEW_NEXT},
      {FVIRTKEY, VK_F8, IDM_VIEW_PLAY},
      {FVIRTKEY, VK_F4, IDM_VIEW_FREEZE},
      {FVIRTKEY, VK_F6, IDM_VIEW_AB_START},
      {FVIRTKEY, VK_F7, IDM_VIEW_AB_END},
      {FVIRTKEY | FCONTROL, 'M', IDM_VIEW_BOOKMARK},
      {FVIRTKEY | FCONTROL | FSHIFT, 'M', IDM_VIEW_BOOKMARK_NOTE},
      {FVIRTKEY, VK_F2, IDM_VIEW_NEXT_BOOKMARK},
      {FVIRTKEY | FSHIFT, VK_F2, IDM_VIEW_PREV_BOOKMARK},
      {FVIRTKEY | FCONTROL, 'G', IDM_VIEW_JUMP},
      {FVIRTKEY | FCONTROL, 'F', IDM_VIEW_FILTER},
      {FVIRTKEY, VK_F3, IDM_VIEW_FIND_NEXT},
      {FVIRTKEY | FSHIFT, VK_F3, IDM_VIEW_FIND_PREV},
      {FVIRTKEY | FCONTROL, 'D', IDM_VIEW_DARK_THEME},
      {FVIRTKEY | FCONTROL, '=', IDM_VIEW_FONT_INC},
      {FVIRTKEY | FCONTROL, '9', IDM_VIEW_FONT_DEFAULT},
      {FVIRTKEY | FCONTROL | FSHIFT, 'S', IDM_VIEW_WORKSPACE_SAVE},
      {FVIRTKEY | FSHIFT, VK_LEFT, IDM_VIEW_PREV_KEY},
      {FVIRTKEY | FSHIFT, VK_RIGHT, IDM_VIEW_NEXT_KEY},
  };
  HACCEL table =
      CreateAcceleratorTableW(accel, static_cast<int>(std::size(accel)));

  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    if (!TranslateAcceleratorW(g_app.hwnd, table, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  if (table) DestroyAcceleratorTable(table);
  return static_cast<int>(msg.wParam);
}
