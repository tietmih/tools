#include <windows.h>

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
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
#include "ui/frame_list.h"
#include "ui/hex_view.h"
#include "ui/image_export.h"
#include "ui/lang.h"
#include "ui/refs_view.h"
#include "ui/syntax_tree.h"
#include "ui/thumbnail_strip.h"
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
  HWND timeline = nullptr;
  FrameList frame_list;
  SyntaxTree syntax_tree;
  HexView hex_view;
  VideoView video_view;
  RefsView refs_view;
  ChartView chart;
  ThumbnailStrip thumbnails;
  HWND tabs = nullptr;
  int active_tab = 1;  // 0 = Hex, 1 = Video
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
void loadSettings() {
  std::wstring path = settingsPath();
  if (path.empty()) return;
  int left =
      GetPrivateProfileIntW(L"layout", L"left_percent", 43, path.c_str());
  int tree =
      GetPrivateProfileIntW(L"layout", L"tree_percent", 55, path.c_str());
  if (left < 25 || left > 70) left = 43;
  if (tree < 20 || tree > 85) tree = 55;
  g_app.left_ratio = static_cast<float>(left) / 100.0f;
  g_app.tree_ratio = static_cast<float>(tree) / 100.0f;

  int lang = readLanguageSetting(path);
  setLanguage(lang == 2 ? Lang::Zh : Lang::En);
}

static int readLanguageSetting(const std::wstring& path) {
  return GetPrivateProfileIntW(L"ui", L"language", 1, path.c_str());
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
}

void updateStatus() {
  if (!g_app.status) return;
  std::wstring left;
  if (!g_app.loaded) {
    left = tr(L"No file loaded", L"未打开文件");
  } else {
    left = baseName(g_app.path) + L"  |  " + wide(g_app.stream.streamSummary());
  }
  SendMessageW(g_app.status, SB_SETTEXTW, 0,
               reinterpret_cast<LPARAM>(left.c_str()));

  std::wstring right;
  if (g_app.loaded && g_app.current_frame >= 0 &&
      g_app.current_frame < static_cast<int>(g_app.stream.frames().size())) {
    const FrameInfo& f =
        g_app.stream.frames()[static_cast<size_t>(g_app.current_frame)];
    right = std::wstring(tr(L"frame ", L"帧 ")) +
            std::to_wstring(g_app.current_frame + 1) + L"/" +
            std::to_wstring(g_app.stream.frames().size()) + L"   " +
            wide(g_app.stream.frameTypeName(f)) + L"   POC " +
            std::to_wstring(f.poc) + L"   QP " + std::to_wstring(f.qp) +
            L"   " + std::to_wstring(f.byte_size) + tr(L" B", L" 字节");
    if (f.hdr10plus.present) {
      wchar_t hdr[96];
      const int maxscl = std::max({f.hdr10plus.maxscl[0], f.hdr10plus.maxscl[1],
                                   f.hdr10plus.maxscl[2]});
      swprintf(
          hdr, 96, L"   |   HDR10+ ITM %.0f nits  maxscl %.3f",
          static_cast<double>(f.hdr10plus.targeted_max_luminance_raw) / 10000.0,
          static_cast<double>(maxscl) / 100000.0);
      right += hdr;
    }
    if (f.refs.computed) {
      right += tr(L"   |   L0 ", L"   |   L0 ");
      for (size_t i = 0; i < f.refs.l0_pocs.size(); i++)
        right += (i ? L"," : L"") + std::to_wstring(f.refs.l0_pocs[i]);
      if (!f.refs.l1_pocs.empty()) {
        right += L"   L1 ";
        for (size_t i = 0; i < f.refs.l1_pocs.size(); i++)
          right += (i ? L"," : L"") + std::to_wstring(f.refs.l1_pocs[i]);
      }
      right += tr(L"   DPB ", L"   DPB ") + std::to_wstring(f.refs.dpb_count);
      if (!f.refs.missing_pocs.empty())
        right += tr(L"   missing ", L"   缺失 ") +
                 std::to_wstring(f.refs.missing_pocs.size());
    }
    SyntaxTree::Selection sel = g_app.syntax_tree.selection();
    if (sel.nal < g_app.stream.nals().size()) {
      const NalEntry& nal = g_app.stream.nals()[sel.nal];
      right += tr(L"   |   NAL ", L"   |   NAL ") + std::to_wstring(sel.nal) +
               L" " + shortNalName(g_app.stream, nal) +
               tr(L"  off 0x", L"  偏移 0x");
      wchar_t hex[16];
      swprintf(hex, 16, L"%X", static_cast<unsigned>(nal.unit.payload_off));
      right += hex;
      if (sel.bit_len)
        right += tr(L"  bits ", L"  位 ") + std::to_wstring(sel.bit_pos) +
                 L".." + std::to_wstring(sel.bit_pos + sel.bit_len - 1);
    }
  }
  SendMessageW(g_app.status, SB_SETTEXTW, 1,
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
  int timeline_h = px(24);
  MoveWindow(g_app.timeline, pad, top,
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
    ShowWindow(g_app.hex_view.hwnd(),
               g_app.active_tab == 0 ? SW_SHOW : SW_HIDE);
    ShowWindow(g_app.video_view.hwnd(),
               g_app.active_tab == 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(g_app.refs_view.hwnd(),
               g_app.active_tab == 2 ? SW_SHOW : SW_HIDE);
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

  int parts[2] = {static_cast<int>(rc.right) * 60 / 100, -1};
  SendMessageW(g_app.status, SB_SETPARTS, 2, reinterpret_cast<LPARAM>(parts));
  InvalidateRect(hwnd, nullptr, FALSE);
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
                     g_app.timeline,
                     g_app.frame_list.hwnd(),
                     g_app.syntax_tree.hwnd(),
                     g_app.hex_view.hwnd(),
                     g_app.refs_view.hwnd(),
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
                    g_app.timeline,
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
  SetWindowTextW(g_app.info, tr(L"Open a media file (Ctrl+O, or drag and drop)",
                                L"打开媒体文件（Ctrl+O，或拖放文件）"));
  EnableWindow(g_app.btn_prev, FALSE);
  EnableWindow(g_app.btn_next, FALSE);
  EnableWindow(g_app.btn_play, FALSE);
  if (g_app.timeline) {
    SendMessageW(g_app.timeline, TBM_SETRANGE, TRUE, MAKELPARAM(0, 0));
    SendMessageW(g_app.timeline, TBM_SETPOS, TRUE, 0);
    EnableWindow(g_app.timeline, FALSE);
  }
  g_app.display_to_frame.clear();
  EnableWindow(g_app.btn_prev_key, FALSE);
  EnableWindow(g_app.btn_next_key, FALSE);
  g_app.frame_list.setStream(nullptr);
  g_app.chart.setStream(nullptr);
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
      const int pass_start = first_pass ? decode_start : 0;
      const int pass_display = first_pass ? start_display : 0;
      const bool pass_threaded = first_pass ? decode_start == 0 : true;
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
      if (!g_app.play_loop.load()) break;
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
  if (!g_app.timeline) return;
  const int count = static_cast<int>(g_app.stream.frames().size());
  SendMessageW(g_app.timeline, TBM_SETRANGE, TRUE,
               MAKELPARAM(0, std::max(0, count - 1)));
  SendMessageW(g_app.timeline, TBM_SETPAGESIZE, 0, std::max(1, count / 20));
  EnableWindow(g_app.timeline, g_app.loaded && count > 0);
}

void syncTimelinePosition() {
  if (!g_app.timeline || !g_app.loaded) return;
  int position = 0;
  if (g_app.current_frame >= 0 &&
      g_app.current_frame < static_cast<int>(g_app.stream.frames().size())) {
    position = g_app.stream.frames()[static_cast<size_t>(g_app.current_frame)]
                   .display_index;
    if (position < 0) position = g_app.current_frame;
  }
  SendMessageW(g_app.timeline, TBM_SETPOS, TRUE, position);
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

  if (g_app.tabs) {
    TCITEMW item = {};
    item.mask = TCIF_TEXT;
    item.pszText = const_cast<wchar_t*>(tr(L"Hex", L"十六进制"));
    TabCtrl_SetItem(g_app.tabs, 0, &item);
    item.pszText = const_cast<wchar_t*>(tr(L"Video", L"画面"));
    TabCtrl_SetItem(g_app.tabs, 1, &item);
    item.pszText = const_cast<wchar_t*>(tr(L"Refs", L"参考帧"));
    TabCtrl_SetItem(g_app.tabs, 2, &item);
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
  EnableWindow(g_app.btn_prev, index > 0);
  EnableWindow(g_app.btn_next,
               index < static_cast<int>(g_app.stream.frames().size()) - 1);
  updateNavButtons();
  if (g_app.active_tab == 1) requestVideo(index);
  syncTimelinePosition();
  updateStatus();
}

void selectFrame(int index) {
  if (!g_app.loaded || g_app.stream.frames().empty()) return;
  if (g_app.playing || g_app.play_thread) stopPlayback(false);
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

void openFile(const std::wstring& path) {
  stopPlayback(false);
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
  g_app.thumbnails.setStream(&g_app.stream);
  g_app.refs_view.clear();
  g_app.syntax_tree.clear();
  g_app.hex_view.clear();
  g_app.video_view.clear(tr(L"Select a frame to decode", L"选择一帧进行解码"));

  startVideoWorker();
  startThumbWorker();
  selectFrame(0);
  updateStatus();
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
      g_app.timeline = CreateWindowExW(
          0, TRACKBAR_CLASSW, L"",
          WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS, 0, 0, 0, 0, hwnd,
          reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_TIMELINE)),
          g_app.inst, nullptr);
      SendMessageW(g_app.timeline, WM_SETFONT,
                   reinterpret_cast<WPARAM>(uiFont()), TRUE);
      SendMessageW(g_app.timeline, TBM_SETRANGE, TRUE, MAKELPARAM(0, 0));
      EnableWindow(g_app.timeline, FALSE);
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
      g_app.active_tab = 1;
      TabCtrl_SetCurSel(g_app.tabs, g_app.active_tab);
      g_app.video_view.create(hwnd, g_app.inst, IDC_VIDEO_VIEW);
      g_app.refs_view.create(hwnd, g_app.inst, IDC_REFS_VIEW);
      g_app.chart.create(hwnd, g_app.inst, IDC_CHART);
      g_app.thumbnails.create(hwnd, g_app.inst, IDC_THUMBNAILS);
      g_app.thumbnails.setRequestHandler(requestThumbnail);
      layout(hwnd);
      resetUi();
      startVideoWorker();
      return 0;
    }

    case WM_SIZE:
      layout(hwnd);
      return 0;

    case WM_HSCROLL: {
      if (reinterpret_cast<HWND>(lparam) != g_app.timeline || !g_app.loaded)
        break;
      const int code = LOWORD(wparam);
      if (code == TB_THUMBTRACK) {
        stopPlayback(false);
        return 0;
      }
      if (code == TB_THUMBPOSITION || code == TB_LINEUP ||
          code == TB_LINEDOWN || code == TB_PAGEUP || code == TB_PAGEDOWN ||
          code == TB_TOP || code == TB_BOTTOM) {
        const int position =
            static_cast<int>(SendMessageW(g_app.timeline, TBM_GETPOS, 0, 0));
        const int frame = frameForDisplay(position);
        if (frame >= 0) selectFrame(frame);
        return 0;
      }
      break;
    }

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

    case WM_CTLCOLORSTATIC: {
      HDC dc = reinterpret_cast<HDC>(wparam);
      SetTextColor(dc, RGB(70, 70, 70));
      SetBkMode(dc, TRANSPARENT);
      return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
    }

    case WM_COMMAND:
      switch (LOWORD(wparam)) {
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
              tr(L"Bitstream Inspector 0.5.1\n\n"
                 L"Annex B and container H.264/H.265 analyzer.\n"
                 L"Independent implementation based on the published "
                 L"ITU-T H.264 and H.265 syntax specifications.\n\n"
                 L"Not affiliated with Elecard or any commercial product.",
                 L"码流分析器 0.5.1\n\n"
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

    case WM_NOTIFY: {
      auto* hdr = reinterpret_cast<NMHDR*>(lparam);
      if (hdr->hwndFrom == g_app.tabs && hdr->code == TCN_SELCHANGE) {
        g_app.active_tab = TabCtrl_GetCurSel(g_app.tabs);
        layout(hwnd);
        if (g_app.active_tab == 1) requestVideo(g_app.current_frame);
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

    case WM_APP_SYNTAX_SELECTED:
      onSyntaxSelected();
      return 0;

    case WM_APP_VIDEO_READY: {
      auto* result = reinterpret_cast<VideoResult*>(lparam);
      if (result) {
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
        if (g_app.playing &&
            result->generation == g_app.play_generation.load()) {
          g_app.current_frame = result->frame;
          g_app.video_frame = result->frame;
          g_app.frame_list.selectQuiet(result->frame, false);
          syncTimelinePosition();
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

    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(hwnd, &ps);
      FillRect(dc, &ps.rcPaint,
               reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
      HPEN pen = CreatePen(PS_SOLID, 1, RGB(205, 205, 205));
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
