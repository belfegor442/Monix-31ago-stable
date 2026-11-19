#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "../../core/TextUtils.hpp"
#include "../Shared/ThemeCatalog.hpp"
#include "../../logging/LogEntry.hpp"
#include "../../settings/MonixConfigTypes.hpp"
#include "../../telemetry/Snapshot.hpp"
#include "../../updater/Version.hpp"
#include "../../ui/AppState.hpp"
#include "../../ui/AppStateGroups.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cwchar>
#include <cwctype>
#include <filesystem>
#include <objbase.h>
#include <gdiplus.h>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace monix::ui {

struct ThemePalette {
  COLORREF black;
  COLORREF panel;
  COLORREF panelSoft;
  COLORREF panelDeep;
  COLORREF green;
  COLORREF greenBright;
  COLORREF green2;
  COLORREF green3;
  COLORREF green4;
  COLORREF green5;
  COLORREF glow;
  COLORREF glowSoft;
  COLORREF bezel;
  COLORREF bezelEdge;
  COLORREF bezelInner;
  COLORREF warn;
  COLORREF error;
  COLORREF accent;
  COLORREF textPrimary;
  COLORREF textSecondary;
  COLORREF textDim;
  COLORREF headerBg;
  COLORREF headerText;
  COLORREF sidebarBg;
  COLORREF sidebarText;
  COLORREF sidebarHighlight;
  COLORREF statusBarBg;
  COLORREF statusBarText;
  COLORREF chartBg;
  COLORREF chartGrid;
  COLORREF panelGlow;
  COLORREF activeRowGlow;
  COLORREF activeText;
  COLORREF healthOk;
  COLORREF healthWarn;
  COLORREF healthCrit;
  bool useGlow;
  bool useScanlines;
  bool useVignette;
  bool useBezel;
  bool useRoundedPanels;
};

static constexpr ThemePalette kGreenCRTPalette {
  RGB(0, 2, 0),       // black
  RGB(0, 5, 1),       // panel
  RGB(0, 10, 2),      // panelSoft
  RGB(0, 3, 1),       // panelDeep
  RGB(64, 230, 84),   // green
  RGB(112, 255, 132), // greenBright
  RGB(54, 178, 69),   // green2
  RGB(17, 90, 34),    // green3
  RGB(8, 45, 18),     // green4
  RGB(4, 26, 9),      // green5
  RGB(8, 64, 18),     // glow
  RGB(4, 36, 10),     // glowSoft
  RGB(3, 9, 4),       // bezel
  RGB(9, 24, 11),     // bezelEdge
  RGB(1, 5, 2),       // bezelInner
  RGB(255, 196, 68), // warn
  RGB(255, 62, 54),   // error
  RGB(80, 240, 102),  // accent
  RGB(104, 255, 120), // textPrimary
  RGB(65, 188, 82),   // textSecondary
  RGB(44, 112, 55),   // textDim
  RGB(0, 5, 1),       // headerBg
  RGB(104, 255, 120), // headerText
  RGB(0, 3, 1),       // sidebarBg
  RGB(65, 188, 82),   // sidebarText
  RGB(104, 255, 120), // sidebarHighlight
  RGB(0, 5, 1),       // statusBarBg
  RGB(44, 112, 55),   // statusBarText
  RGB(1, 8, 2),       // chartBg
  RGB(14, 48, 16),    // chartGrid
  RGB(0, 18, 4),      // panelGlow
  RGB(0, 40, 8),      // activeRowGlow
  RGB(1, 12, 2),      // activeText
  RGB(4, 18, 6),      // healthOk
  RGB(24, 22, 4),     // healthWarn
  RGB(24, 6, 4),      // healthCrit
  false,               // useGlow
  false,               // useScanlines
  false,               // useVignette
  false,               // useBezel
  false,               // useRoundedPanels
};

static constexpr ThemePalette kWin98Palette {
  RGB(0, 0, 0),       // black
  RGB(192, 192, 192), // panel
  RGB(212, 212, 212), // panelSoft
  RGB(128, 128, 128), // panelDeep
  RGB(0, 0, 0),       // green (text primary for Win98)
  RGB(0, 0, 128),     // greenBright (title bar blue)
  RGB(128, 128, 128), // green2
  RGB(192, 192, 192), // green3
  RGB(128, 128, 128), // green4
  RGB(192, 192, 192), // green5
  RGB(0, 0, 0),       // glow
  RGB(0, 0, 0),       // glowSoft
  RGB(192, 192, 192), // bezel
  RGB(255, 255, 255), // bezelEdge
  RGB(128, 128, 128), // bezelInner
  RGB(255, 255, 0),   // warn
  RGB(255, 0, 0),     // error
  RGB(0, 0, 255),     // accent
  RGB(0, 0, 0),       // textPrimary
  RGB(0, 0, 0),       // textSecondary
  RGB(128, 128, 128), // textDim
  RGB(0, 0, 128),     // headerBg
  RGB(255, 255, 255), // headerText
  RGB(192, 192, 192), // sidebarBg
  RGB(0, 0, 0),       // sidebarText
  RGB(0, 0, 128),     // sidebarHighlight
  RGB(192, 192, 192), // statusBarBg
  RGB(0, 0, 0),       // statusBarText
  RGB(255, 255, 255), // chartBg
  RGB(192, 192, 192), // chartGrid
  RGB(0, 0, 0),       // panelGlow
  RGB(0, 0, 128),     // activeRowGlow
  RGB(255, 255, 255), // activeText
  RGB(0, 128, 0),     // healthOk
  RGB(255, 165, 0),   // healthWarn
  RGB(255, 0, 0),     // healthCrit
  false,               // useGlow
  false,               // useScanlines
  false,               // useVignette
  true,                // useBezel
  false,               // useRoundedPanels
};

static constexpr ThemePalette kModernPalette {
  RGB(18, 18, 24),    // black
  RGB(28, 28, 36),    // panel
  RGB(38, 38, 48),    // panelSoft
  RGB(12, 12, 16),    // panelDeep
  RGB(99, 179, 237),  // green (blue accent)
  RGB(129, 199, 245), // greenBright
  RGB(74, 144, 217),  // green2
  RGB(54, 109, 167),  // green3
  RGB(34, 74, 117),   // green4
  RGB(20, 48, 74),    // green5
  RGB(99, 179, 237),  // glow
  RGB(54, 109, 167),  // glowSoft
  RGB(44, 44, 56),    // bezel
  RGB(64, 64, 80),    // bezelEdge
  RGB(24, 24, 32),    // bezelInner
  RGB(255, 193, 7),   // warn
  RGB(244, 67, 54),   // error
  RGB(156, 39, 176),  // accent
  RGB(224, 224, 232), // textPrimary
  RGB(158, 158, 172), // textSecondary
  RGB(96, 96, 112),   // textDim
  RGB(28, 28, 36),    // headerBg
  RGB(224, 224, 232), // headerText
  RGB(18, 18, 24),    // sidebarBg
  RGB(158, 158, 172), // sidebarText
  RGB(99, 179, 237),  // sidebarHighlight
  RGB(28, 28, 36),    // statusBarBg
  RGB(96, 96, 112),   // statusBarText
  RGB(12, 12, 16),    // chartBg
  RGB(38, 38, 48),    // chartGrid
  RGB(99, 179, 237),  // panelGlow
  RGB(54, 109, 167),  // activeRowGlow
  RGB(18, 18, 24),    // activeText
  RGB(76, 175, 80),   // healthOk
  RGB(255, 193, 7),   // healthWarn
  RGB(244, 67, 54),   // healthCrit
  true,                // useGlow
  false,               // useScanlines
  false,               // useVignette
  true,                // useBezel
  true,                // useRoundedPanels
};

static constexpr ThemePalette kAmberCRTPalette {
  RGB(5, 3, 0),        // black
  RGB(18, 10, 2),      // panel
  RGB(26, 14, 3),      // panelSoft
  RGB(8, 5, 1),        // panelDeep
  RGB(255, 184, 74),   // green / amber primary
  RGB(255, 221, 150),  // greenBright
  RGB(210, 145, 48),   // green2
  RGB(145, 92, 24),    // green3
  RGB(80, 48, 12),     // green4
  RGB(42, 26, 8),      // green5
  RGB(96, 48, 8),      // glow
  RGB(48, 24, 4),      // glowSoft
  RGB(12, 8, 3),       // bezel
  RGB(40, 26, 9),      // bezelEdge
  RGB(5, 4, 2),        // bezelInner
  RGB(255, 210, 72),   // warn
  RGB(255, 88, 64),    // error
  RGB(255, 174, 55),   // accent
  RGB(255, 184, 74),   // textPrimary
  RGB(210, 145, 48),   // textSecondary
  RGB(145, 92, 24),    // textDim
  RGB(18, 10, 2),      // headerBg
  RGB(255, 221, 150),  // headerText
  RGB(8, 5, 1),        // sidebarBg
  RGB(210, 145, 48),   // sidebarText
  RGB(255, 184, 74),   // sidebarHighlight
  RGB(18, 10, 2),      // statusBarBg
  RGB(145, 92, 24),    // statusBarText
  RGB(5, 3, 0),        // chartBg
  RGB(42, 26, 8),      // chartGrid
  RGB(48, 24, 4),      // panelGlow
  RGB(64, 34, 5),      // activeRowGlow
  RGB(5, 3, 0),        // activeText
  RGB(18, 12, 3),      // healthOk
  RGB(38, 26, 3),      // healthWarn
  RGB(38, 8, 3),       // healthCrit
  true,                // useGlow
  true,                // useScanlines
  true,                // useVignette
  true,                // useBezel
  false,               // useRoundedPanels
};

static const ThemePalette& GetPalette(int themeMode) {
  switch (themeMode) {
    case kWin98ThemeMode: return kWin98Palette;
    case kModernThemeMode: return kModernPalette;
    case kAmberCrtThemeMode: return kAmberCRTPalette;
    default: return kGreenCRTPalette;
  }
}

struct CoreMonitorThemeFonts {
  HFONT title = nullptr;
  HFONT body = nullptr;
  HFONT smallText = nullptr;
  HFONT logText = nullptr;
  HFONT headingText = nullptr;
  int bodyLineHeight = 28;
  int smallLineHeight = 20;
  int logLineHeight = 20;
};

struct CoreMonitorThemeContext {
  const Snapshot* snapshot = nullptr;
  const std::vector<LogEntry>* logs = nullptr;
  const SessionCounters* counters = nullptr;
  const std::vector<double>* cpuHistory = nullptr;
  const std::vector<double>* ramHistory = nullptr;
  const std::vector<double>* gpuHistory = nullptr;
  const std::vector<double>* netHistory = nullptr;
  const std::vector<double>* netUploadHistory = nullptr;
  Config config;
  std::filesystem::path rootDir;
  const std::vector<double>* frameTimeHistory = nullptr;
  const std::vector<double>* gpuFrameTimeHistory = nullptr;
  const std::vector<DashboardTelemetrySample>* dashboardHistory = nullptr;
  const std::vector<DashboardTelemetrySample>* dashboardMiniHistory = nullptr;
  const std::vector<LogEntry>* dashboardEvents = nullptr;
  std::uint64_t appUptimeSeconds = 0;
  double gpuFrameTimeMs = 0.0;
  bool gpuFrameTimeValid = false;
  bool visualReferenceMode = false;
  bool crtShaderRequested = false;
  int dashboardActionFocus = -1;
  CoreMonitorThemeFonts fonts;
  std::wstring rendererName;
  std::wstring shaderName;
  std::wstring fontName;
  int menuIndex = 0;
  int settingsCategory = 0;
  int selectedTaskIndex = -1;
  int selectedTaskPid = 0;
  int taskScroll = 0;
  int logScroll = 0;
  int windowsEventsScroll = 0;
  int windowsEventChannelFilter = 0;
  int windowsEventSeverityFilter = 0;
  std::uint64_t selectedWindowsEventId = 0;
  bool livePaused = false;
  std::size_t pausedAtCount = 0;
  std::uint64_t frameCount = 0;
  const UpdateState* updateState = nullptr;
  const ScramState* scram = nullptr;
  int activeFilter = 0;
  std::wstring logSearchQuery;
  std::uint64_t selectedLogEventId = 0;
  bool logNewestFirst = true;
  bool logDemoMode = false;
  bool logSearchFocused = false;
  const std::vector<std::uint64_t>* pinnedEventIds = nullptr;
  int pressedButton = -1;
  int hoveredMenuIndex = -1;
};

class CoreMonitorTheme {
 public:
  static constexpr int kMenuCount = 8;

  static void SetDpiScale(int dpiScale) noexcept {
    s_dpiScale = std::clamp(dpiScale, 96, 768);
  }

  static int CurrentDpiScale() noexcept {
    return s_dpiScale;
  }

  static double GetCanvasScale(const RECT& clientRect, int themeMode = kCoreMonitorThemeMode) {
    const Canvas canvas = themeMode == kCoreMonitorThemeMode
      ? MakeMatrixCanvas(clientRect, themeMode)
      : MakeCanvas(clientRect, themeMode);
    return canvas.scale / canvas.dpiFactor;
  }

  static void Render(HDC dc, const RECT& clientRect, const CoreMonitorThemeContext& ctx) {
    if (ctx.config.themeMode == kCoreMonitorThemeMode &&
        std::clamp(ctx.menuIndex, 0, kMenuCount - 1) == 0) {
      DrawMatrixDashboard(dc, clientRect, ctx);
      return;
    }
    const Canvas canvas = MakeCanvas(clientRect, ctx.config.themeMode);
    s_pal = canvas.pal;
    Fill(dc, clientRect, RGB(0, 0, 0));
    Fill(dc, canvas.rect, s_pal->black);

    DrawOuterFrame(dc, canvas);
    if (IsReferenceDashboardTheme(ctx.config.themeMode) &&
        std::clamp(ctx.menuIndex, 0, kMenuCount - 1) == 0) {
      DrawReferenceDashboard(dc, canvas, ctx);
    } else {
      DrawHeader(dc, canvas, ctx);
      DrawSidebar(dc, canvas, ctx);
      DrawRightRail(dc, canvas, ctx);

      if (std::clamp(ctx.menuIndex, 0, kMenuCount - 1) == 0) {
        DrawOverview(dc, canvas, ctx);
      } else {
        DrawSectionPage(dc, canvas, ctx);
      }

      DrawLogPanel(dc, canvas, ctx);
      DrawFooter(dc, canvas, ctx);
    }
    if (!ctx.crtShaderRequested) DrawCrtScreenEffects(dc, canvas);
  }

  static bool SaveVisualReference(const std::filesystem::path& rootDir,
                                  const std::filesystem::path& outputFile);

  static void ReleaseAssets() {
    ReleaseReferenceFont();
    ModernIconCache().clear();
  }

  static bool HitTestMenu(const RECT& clientRect, POINT point, int& menuIndex,
                          int themeMode = kCoreMonitorThemeMode) {
    const Canvas canvas = MakeCanvas(clientRect, themeMode);
    if (!PtInRect(&canvas.rect, point)) {
      return false;
    }
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;
    const bool modern = themeMode == kModernThemeMode;
    const double top = modern ? 122.0 : 136.0;
    const double rowPitch = modern ? 54.0 : 26.0;
    const double rowHeight = modern ? 46.0 : 25.0;
    const double left = modern ? 44.0 : 46.0;
    const double right = modern ? 258.0 : 264.0;
    if (x < left || x > right || y < top) return false;
    const int index = static_cast<int>((y - top) / rowPitch);
    if (index < 0 || index >= kMenuCount) {
      return false;
    }
    if (y >= top + index * rowPitch + rowHeight) {
      return false;
    }
    menuIndex = index;
    return true;
  }

  static int HitTestMatrixTileInput(const RECT& clientRect, POINT point) {
    return HitTestMatrixTile(clientRect, point);
  }

  static bool HitTestMatrixBackInput(const RECT& clientRect, POINT point) {
    return HitTestMatrixBack(clientRect, point);
  }

  static int HitTestMatrixLogActionInput(const RECT& clientRect, POINT point) {
    return HitTestMatrixLogAction(clientRect, point);
  }

  static int HitTestMatrixSettingToggleInput(const RECT& clientRect, POINT point) {
    return HitTestMatrixSettingToggle(clientRect, point);
  }

  static bool HitTestMatrixPauseToggleInput(const RECT& clientRect, POINT point) {
    return HitTestMatrixPauseToggle(clientRect, point);
  }

  static bool HitTestMatrixWindowControlInput(const RECT& clientRect, POINT point, int& control) {
    return HitTestMatrixWindowControl(clientRect, point, control);
  }

  static bool HitTestWindowControl(const RECT& clientRect, POINT point, int& control) {
    const Canvas canvas = MakeCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&canvas.rect, point)) return false;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;
    if (y < 34.0 || y >= 68.0 || x < 1398.0 || x >= 1490.0) return false;
    control = std::clamp(static_cast<int>((x - 1398.0) / (92.0 / 3.0)), 0, 2);
    return true;
  }

  static bool HitTestWindowDrag(const RECT& clientRect, POINT point) {
    const Canvas canvas = MakeCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&canvas.rect, point)) return false;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;
    return y >= 10.0 && y < 74.0 && x >= 32.0 && x < 1390.0;
  }

  static int DashboardPageForFocus(int focusId) noexcept {
    switch (focusId) {
      case 1: return 4; // Logs
      case 2: return 2; // Processes
      case 3: return 1; // Storage / Hardware
      case 4: return 4; // Event stream / Logs
      case 7: return 6; // Network
      default: return -1;
    }
  }

  static bool HitTestDashboardFocus(const RECT& clientRect, POINT point, int& focusId) {
    const Canvas canvas = MakeCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&canvas.rect, point)) return false;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;

    // Focus ids belong to the dashboard composition, not to sidebar page ids.
    if (x >= 278.0 && x < 806.0 && y >= 546.0 && y < 754.0) focusId = 2; // Processes
    else if (x >= 816.0 && x < 1062.0 && y >= 136.0 && y < 296.0) focusId = 7; // Network
    else if (x >= 1070.0 && x < 1487.0 && y >= 84.0 && y < 419.0) focusId = 4; // Event stream
    else if (x >= 1070.0 && x < 1487.0 && y >= 609.0 && y < 752.0) focusId = 3; // Disks
    else if (x >= 278.0 && x < 1498.0 && y >= 762.0 && y < 936.0) focusId = 1; // Logs
    else return false;
    return true;
  }

  static bool HitTestDashboardAction(const RECT& clientRect, POINT point, int& menuIndex) {
    const Canvas canvas = MakeCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&canvas.rect, point)) return false;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;

    // Interactive dashboard regions follow the data shown in each panel.
    if (x >= 278.0 && x < 806.0 && y >= 546.0 && y < 754.0) menuIndex = 2;       // Processes
    else if (x >= 298.0 && x < 866.0 && y >= 136.0 && y < 296.0) menuIndex = 1; // Hardware
    else if (x >= 866.0 && x < 1062.0 && y >= 136.0 && y < 296.0) menuIndex = 6; // Network
    else if (x >= 278.0 && x < 1062.0 && y >= 310.0 && y < 536.0) menuIndex = 3; // Performance graph
    else if (x >= 816.0 && x < 1062.0 && y >= 546.0 && y < 674.0) menuIndex = 3; // GPU frame time
    else if (x >= 816.0 && x < 1062.0 && y >= 680.0 && y < 754.0) menuIndex = 1; // Memory status
    else if (x >= 1070.0 && x < 1487.0 && y >= 84.0 && y < 419.0) menuIndex = 4; // Monix event stream
    else if (x >= 1070.0 && x < 1487.0 && y >= 430.0 && y < 603.0) menuIndex = 1; // System health
    else if (x >= 1070.0 && x < 1487.0 && y >= 609.0 && y < 752.0) menuIndex = 1; // Storage
    else if (x >= 278.0 && x < 1498.0 && y >= 762.0 && y < 936.0) menuIndex = 4; // Monix logs
    else return false;
    return true;
  }

  static bool HitTestLogFilter(const RECT& clientRect, POINT point) {
    const Canvas canvas = MakeCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&canvas.rect, point)) return false;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;
    return x >= 290.0 && x <= 550.0 && y >= 762.0 && y <= 793.0;
  }

  static bool HitTestLogPageFilter(const RECT& clientRect, POINT point) {
    const Canvas canvas = MakeCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&canvas.rect, point)) return false;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;
    return x >= 306.0 && x < 396.0 && y >= 144.0 && y < 165.0;
  }

  static bool HitTestLogPageSearch(const RECT& clientRect, POINT point) {
    const Canvas canvas = MakeCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&canvas.rect, point)) return false;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;
    return x >= 402.0 && x < 685.0 && y >= 144.0 && y < 165.0;
  }

  static bool HitTestLogPageAction(const RECT& clientRect, POINT point, int& action) {
    const Canvas canvas = MakeCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&canvas.rect, point)) return false;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;
    if (y < 144.0 || y >= 165.0) return false;
    struct Button { double left; double right; int action; };
    static constexpr Button buttons[] = {
      { 692.0, 746.0, 1 }, { 749.0, 797.0, 0 }, { 800.0, 838.0, 6 },
      { 841.0, 883.0, 3 }, { 886.0, 924.0, 4 }, { 927.0, 965.0, 7 },
      { 968.0, 1012.0, 5 }
    };
    for (const auto& button : buttons) {
      if (x >= button.left && x < button.right) {
        action = button.action;
        return true;
      }
    }
    return false;
  }

  static std::uint64_t HitTestLogPageRow(
      const RECT& clientRect, POINT point, const std::vector<LogEntry>& logs,
      LogFilter filter, bool paused, std::size_t pausedAtCount, int scroll,
      const std::wstring& searchQuery, bool newestFirst) {
    const Canvas canvas = MakeCanvas(clientRect, kCoreMonitorThemeMode);
    if (!PtInRect(&canvas.rect, point)) return 0;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;
    if (x < 302.0 || x >= 790.0 || y < 219.0 || y >= 549.0) return 0;
    CoreMonitorThemeContext ctx;
    ctx.logs = &logs;
    ctx.activeFilter = static_cast<int>(filter);
    ctx.livePaused = paused;
    ctx.pausedAtCount = pausedAtCount;
    ctx.logSearchQuery = searchQuery;
    auto entries = FilteredLogEntries(ctx);
    if (newestFirst) std::reverse(entries.begin(), entries.end());
    const int visibleRows = 15;
    const int maxScroll = (std::max)(0, static_cast<int>(entries.size()) - visibleRows);
    const int safeScroll = std::clamp(scroll, 0, maxScroll);
    const int row = static_cast<int>((y - 219.0) / 22.0);
    const int index = safeScroll + row;
    if (index < 0 || index >= static_cast<int>(entries.size())) return 0;
    return entries[static_cast<std::size_t>(index)]->eventId;
  }

  static bool HitTestWindowsEventFilters(const RECT& clientRect, POINT point, int& filterControl,
                                         int themeMode = kCoreMonitorThemeMode) {
    const Canvas canvas = MakeCanvas(clientRect, themeMode);
    if (!PtInRect(&canvas.rect, point)) return false;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;
    if (y < 140.0 || y >= 166.0) return false;
    if (x >= 448.0 && x < 606.0) {
      filterControl = 0;
      return true;
    }
    if (x >= 614.0 && x < 748.0) {
      filterControl = 1;
      return true;
    }
    return false;
  }

  static std::uint64_t HitTestWindowsEventRow(
      const RECT& clientRect, POINT point, const CoreMonitorThemeContext& ctx,
      int themeMode = kCoreMonitorThemeMode) {
    const Canvas canvas = MakeCanvas(clientRect, themeMode);
    if (!PtInRect(&canvas.rect, point)) return 0;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;
    if (x < 302.0 || x >= 762.0 || y < 198.0 || y >= 678.0) return 0;

    constexpr int kVisibleRows = 20;
    constexpr double kRowTop = 198.0;
    constexpr double kRowPitch = 24.0;
    const int row = static_cast<int>((y - kRowTop) / kRowPitch);
    if (row < 0 || row >= kVisibleRows) return 0;

    const auto entries = FilteredWindowsEventEntries(ctx);
    const int total = static_cast<int>(entries.size());
    const int maxScroll = (std::max)(0, total - kVisibleRows);
    const int scroll = std::clamp(ctx.windowsEventsScroll, 0, maxScroll);
    const int end = total - scroll;
    const int begin = (std::max)(0, end - kVisibleRows);
    const int index = begin + row;
    if (index < begin || index >= end) return 0;
    return entries[static_cast<std::size_t>(index)]->eventId;
  }

  static std::size_t WindowsEventCountForContext(const CoreMonitorThemeContext& ctx) {
    return FilteredWindowsEventEntries(ctx).size();
  }

  static bool HitTestSettingsAction(
      const RECT& clientRect, POINT point, SettingId& settingId, int& direction,
      int themeMode = kCoreMonitorThemeMode) {
    const Canvas canvas = MakeCanvas(clientRect, themeMode);
    if (!PtInRect(&canvas.rect, point)) return false;
    const double x = (point.x - canvas.rect.left) / canvas.scaleX;
    const double y = (point.y - canvas.rect.top) / canvas.scaleY;

    static constexpr SettingId kSettings[] = {
      SettingId::ThemeMode, SettingId::CrtEnabled, SettingId::NotificationsEnabled,
      SettingId::SoundEnabled, SettingId::PauseLiveLogs, SettingId::ShowFps,
      SettingId::TelemetryIntervalMs, SettingId::FrameTargetFps, SettingId::VSyncEnabled,
      SettingId::HistoryCapacity, SettingId::FontScale, SettingId::AlwaysOnTop
    };
    const double leftEdges[] = { 312.0, 688.0 };
    const double rightEdges[] = { 654.0, 1036.0 };
    for (int column = 0; column < 2; ++column) {
      if (x < leftEdges[column] || x >= rightEdges[column]) continue;
      for (int row = 0; row < 6; ++row) {
        const double top = 180.0 + row * 78.0;
        if (y < top || y >= top + 66.0) continue;
        const int index = column * 6 + row;
        settingId = kSettings[index];
        const bool adjustable = settingId == SettingId::ThemeMode ||
          settingId == SettingId::TelemetryIntervalMs || settingId == SettingId::FrameTargetFps ||
          settingId == SettingId::HistoryCapacity || settingId == SettingId::FontScale;
        direction = adjustable && x < (leftEdges[column] + rightEdges[column]) * 0.5 ? -1 : 1;
        return true;
      }
    }
    return false;
  }

 private:
  static constexpr int kDesignWidth = 1536;
  static constexpr int kDesignHeight = 1024;
  static inline thread_local int s_dpiScale = 96;
  static inline thread_local const ThemePalette* s_pal = &kGreenCRTPalette;

  #include "components/CoreMonCanvas.inl"
  #include "components/CoreMonPrimitives.inl"
  #include "components/CoreMonFormat.inl"
  #include "components/CoreMonText.inl"
  #include "components/CoreMonChrome.inl"
  #include "components/CoreMonOverview.inl"
  #include "components/CoreMonGraphs.inl"
  #include "components/CoreMonPanelsA.inl"
  #include "components/CoreMonPanelsB.inl"
  #include "components/CoreMonPixelMonix.inl"
  #include "components/CoreMonPagesA.inl"
  #include "components/CoreMonLogPage.inl"
  #include "components/CoreMonWindowsEventsPage.inl"
  #include "components/CoreMonPagesB.inl"
  #include "components/CoreMonSettingsPage.inl"
  #include "components/CoreMonReferenceDashboard.inl"
  #include "components/CoreMonReferencePrimitives.inl"
  #include "components/CoreMonReferenceWidgets.inl"
  #include "components/CoreMonReferencePanels.inl"
  #include "components/CoreMonMatrixDashboard.inl"
};

inline bool CoreMonitorTheme::SaveVisualReference(const std::filesystem::path& rootDir,
                                                  const std::filesystem::path& outputFile) {
  Gdiplus::GdiplusStartupInput startupInput;
  ULONG_PTR gdiplusToken = 0;
  if (Gdiplus::GdiplusStartup(&gdiplusToken, &startupInput, nullptr) != Gdiplus::Ok) return false;

  const std::filesystem::path fontPath = rootDir / L"fonts" / L"Perfect DOS VGA 437 Win.ttf";
  const bool privateFontLoaded = std::filesystem::exists(fontPath) &&
    AddFontResourceExW(fontPath.c_str(), FR_PRIVATE, nullptr) > 0;
  const wchar_t* fontFace = privateFontLoaded ? L"Perfect DOS VGA 437 Win" : L"Terminal";
  const auto createFont = [fontFace](int height, int weight = FW_NORMAL) {
    return CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
      OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN,
      fontFace);
  };
  CoreMonitorThemeContext ctx = MakeReferenceContext(rootDir);
  ctx.fonts.title = createFont(34, FW_BOLD);
  ctx.fonts.body = createFont(20);
  ctx.fonts.smallText = createFont(17);
  ctx.fonts.logText = createFont(18);
  const std::filesystem::path headingFontPath = rootDir / L"fonts" / L"Fake Receipt.otf";
  const bool headingFontLoaded = std::filesystem::exists(headingFontPath) &&
    AddFontResourceExW(headingFontPath.c_str(), FR_PRIVATE, nullptr) > 0;
  const wchar_t* headingFace = headingFontLoaded ? L"Fake Receipt" : fontFace;
  ctx.fonts.headingText = CreateFontW(-17, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
    DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY,
    FIXED_PITCH | FF_MODERN, headingFace);
  ctx.fonts.bodyLineHeight = 20;
  ctx.fonts.smallLineHeight = 17;
  ctx.fonts.logLineHeight = 18;

  constexpr int width = 1536;
  constexpr int height = 1024;
  HDC dc = CreateCompatibleDC(nullptr);
  if (!dc) {
    if (ctx.fonts.title) DeleteObject(ctx.fonts.title);
    if (ctx.fonts.body) DeleteObject(ctx.fonts.body);
    if (ctx.fonts.smallText) DeleteObject(ctx.fonts.smallText);
    if (ctx.fonts.logText) DeleteObject(ctx.fonts.logText);
    if (ctx.fonts.headingText) DeleteObject(ctx.fonts.headingText);
    if (headingFontLoaded) RemoveFontResourceExW(headingFontPath.c_str(), FR_PRIVATE, nullptr);
    if (privateFontLoaded) RemoveFontResourceExW(fontPath.c_str(), FR_PRIVATE, nullptr);
    Gdiplus::GdiplusShutdown(gdiplusToken);
    return false;
  }

  BITMAPINFO bitmapInfo {};
  bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bitmapInfo.bmiHeader.biWidth = width;
  bitmapInfo.bmiHeader.biHeight = -height;
  bitmapInfo.bmiHeader.biPlanes = 1;
  bitmapInfo.bmiHeader.biBitCount = 32;
  bitmapInfo.bmiHeader.biCompression = BI_RGB;
  void* bits = nullptr;
  HBITMAP bitmapHandle = CreateDIBSection(dc, &bitmapInfo, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!bitmapHandle || !bits) {
    if (bitmapHandle) DeleteObject(bitmapHandle);
    DeleteDC(dc);
    if (ctx.fonts.title) DeleteObject(ctx.fonts.title);
    if (ctx.fonts.body) DeleteObject(ctx.fonts.body);
    if (ctx.fonts.smallText) DeleteObject(ctx.fonts.smallText);
    if (ctx.fonts.logText) DeleteObject(ctx.fonts.logText);
    if (ctx.fonts.headingText) DeleteObject(ctx.fonts.headingText);
    if (headingFontLoaded) RemoveFontResourceExW(headingFontPath.c_str(), FR_PRIVATE, nullptr);
    if (privateFontLoaded) RemoveFontResourceExW(fontPath.c_str(), FR_PRIVATE, nullptr);
    Gdiplus::GdiplusShutdown(gdiplusToken);
    return false;
  }

  std::memset(bits, 0, static_cast<std::size_t>(width) * height * 4);
  HGDIOBJ oldBitmap = SelectObject(dc, bitmapHandle);
  const RECT client { 0, 0, width, height };
  Render(dc, client, ctx);
  SelectObject(dc, oldBitmap);

  std::error_code directoryError;
  if (!outputFile.parent_path().empty())
    std::filesystem::create_directories(outputFile.parent_path(), directoryError);
  bool saved = false;
  if (!directoryError) {
    Gdiplus::Bitmap image(bitmapHandle, nullptr);
    UINT encoderCount = 0;
    UINT encoderBytes = 0;
    if (Gdiplus::GetImageEncodersSize(&encoderCount, &encoderBytes) == Gdiplus::Ok && encoderBytes > 0) {
      std::vector<BYTE> encoderData(encoderBytes);
      auto* encoders = reinterpret_cast<Gdiplus::ImageCodecInfo*>(encoderData.data());
      if (Gdiplus::GetImageEncoders(encoderCount, encoderBytes, encoders) == Gdiplus::Ok) {
        CLSID pngEncoder {};
        bool foundPng = false;
        for (UINT i = 0; i < encoderCount; ++i) {
          if (encoders[i].MimeType && std::wcscmp(encoders[i].MimeType, L"image/png") == 0) {
            pngEncoder = encoders[i].Clsid;
            foundPng = true;
            break;
          }
        }
        saved = foundPng && image.Save(outputFile.c_str(), &pngEncoder, nullptr) == Gdiplus::Ok;
      }
    }
  }

  DeleteObject(bitmapHandle);
  DeleteDC(dc);
  if (ctx.fonts.title) DeleteObject(ctx.fonts.title);
  if (ctx.fonts.body) DeleteObject(ctx.fonts.body);
  if (ctx.fonts.smallText) DeleteObject(ctx.fonts.smallText);
  if (ctx.fonts.logText) DeleteObject(ctx.fonts.logText);
  if (ctx.fonts.headingText) DeleteObject(ctx.fonts.headingText);
  if (headingFontLoaded) RemoveFontResourceExW(headingFontPath.c_str(), FR_PRIVATE, nullptr);
  if (privateFontLoaded) RemoveFontResourceExW(fontPath.c_str(), FR_PRIVATE, nullptr);
  Gdiplus::GdiplusShutdown(gdiplusToken);
  return saved;
}

}  // namespace monix::ui
