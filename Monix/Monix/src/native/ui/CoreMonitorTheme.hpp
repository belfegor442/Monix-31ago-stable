#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "../core/TextUtils.hpp"
#include "../logging/LogEntry.hpp"
#include "../settings/MonixConfigTypes.hpp"
#include "../telemetry/Snapshot.hpp"
#include "AppState.hpp"
#include "AppStateGroups.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cwchar>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace monix::ui {

constexpr int kCoreMonitorThemeMode = 3;
constexpr int kWin98ThemeMode = 4;
constexpr int kModernThemeMode = 5;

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
  RGB(1, 6, 2),       // black
  RGB(2, 14, 4),      // panel
  RGB(4, 20, 6),      // panelSoft
  RGB(1, 10, 2),      // panelDeep
  RGB(140, 255, 112), // green
  RGB(180, 255, 150), // greenBright
  RGB(84, 184, 74),   // green2
  RGB(48, 119, 43),   // green3
  RGB(24, 74, 25),    // green4
  RGB(14, 48, 16),    // green5
  RGB(8, 64, 18),     // glow
  RGB(4, 36, 10),     // glowSoft
  RGB(18, 18, 20),    // bezel
  RGB(30, 30, 34),    // bezelEdge
  RGB(8, 8, 10),      // bezelInner
  RGB(230, 210, 76),  // warn
  RGB(255, 92, 74),   // error
  RGB(116, 248, 93),  // accent
  RGB(140, 255, 112), // textPrimary
  RGB(84, 184, 74),   // textSecondary
  RGB(48, 119, 43),   // textDim
  RGB(2, 14, 4),      // headerBg
  RGB(140, 255, 112), // headerText
  RGB(1, 10, 2),      // sidebarBg
  RGB(84, 184, 74),   // sidebarText
  RGB(140, 255, 112), // sidebarHighlight
  RGB(2, 14, 4),      // statusBarBg
  RGB(48, 119, 43),   // statusBarText
  RGB(1, 8, 2),       // chartBg
  RGB(14, 48, 16),    // chartGrid
  RGB(0, 18, 4),      // panelGlow
  RGB(0, 40, 8),      // activeRowGlow
  RGB(1, 12, 2),      // activeText
  RGB(4, 18, 6),      // healthOk
  RGB(24, 22, 4),     // healthWarn
  RGB(24, 6, 4),      // healthCrit
  true,                // useGlow
  true,                // useScanlines
  true,                // useVignette
  true,                // useBezel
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

static const ThemePalette& GetPalette(int themeMode) {
  switch (themeMode) {
    case kWin98ThemeMode: return kWin98Palette;
    case kModernThemeMode: return kModernPalette;
    default: return kGreenCRTPalette;
  }
}

struct CoreMonitorThemeFonts {
  HFONT title = nullptr;
  HFONT body = nullptr;
  HFONT smallText = nullptr;
  HFONT logText = nullptr;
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
  bool livePaused = false;
  std::size_t pausedAtCount = 0;
  std::uint64_t frameCount = 0;
  const UpdateState* updateState = nullptr;
  const ScramState* scram = nullptr;
  int activeFilter = 0;
  int pressedButton = -1;
  int hoveredMenuIndex = -1;
};

class CoreMonitorTheme {
 public:
  static constexpr int kMenuCount = 9;

  static void Render(HDC dc, const RECT& clientRect, const CoreMonitorThemeContext& ctx) {
    const Canvas canvas = MakeCanvas(clientRect, ctx.config.themeMode);
    s_pal = canvas.pal;
    Fill(dc, clientRect, RGB(0, 0, 0));
    Fill(dc, canvas.rect, s_pal->black);

    DrawAmbientBands(dc, canvas);
    DrawOuterFrame(dc, canvas);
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

  static bool HitTestMenu(const RECT& clientRect, POINT point, int& menuIndex) {
    const Canvas canvas = MakeCanvas(clientRect, 3);
    if (!PtInRect(&canvas.rect, point)) {
      return false;
    }
    const double x = (point.x - canvas.rect.left) / canvas.scale;
    const double y = (point.y - canvas.rect.top) / canvas.scale;
    if (x < 46.0 || x > 250.0 || y < 136.0) {
      return false;
    }
    const int index = static_cast<int>((y - 136.0) / 26.0);
    if (index < 0 || index >= kMenuCount) {
      return false;
    }
    if (y >= 136.0 + index * 26.0 + 25.0) {
      return false;
    }
    menuIndex = index;
    return true;
  }

  static bool HitTestThemeControl(const RECT& clientRect, POINT point, int& direction) {
    const Canvas canvas = MakeCanvas(clientRect);
    if (!PtInRect(&canvas.rect, point)) {
      return false;
    }
    const double x = (point.x - canvas.rect.left) / canvas.scale;
    const double y = (point.y - canvas.rect.top) / canvas.scale;
    if (y < 197.0 || y > 230.0) {
      return false;
    }
    if (x >= 930.0 && x <= 966.0) {
      direction = -1;
      return true;
    }
    if (x >= 974.0 && x <= 1010.0) {
      direction = 1;
      return true;
    }
    return false;
  }

 private:
  static constexpr int kDesignWidth = 1536;
  static constexpr int kDesignHeight = 1024;
  static inline thread_local const ThemePalette* s_pal = &kGreenCRTPalette;

  #include "coremon/CoreMonCanvas.inl"
  #include "coremon/CoreMonPrimitives.inl"
  #include "coremon/CoreMonFormat.inl"
  #include "coremon/CoreMonText.inl"
  #include "coremon/CoreMonChrome.inl"
  #include "coremon/CoreMonOverview.inl"
  #include "coremon/CoreMonGraphs.inl"
  #include "coremon/CoreMonPanelsA.inl"
  #include "coremon/CoreMonPanelsB.inl"
  #include "coremon/CoreMonPixelMonix.inl"
  #include "coremon/CoreMonPagesA.inl"
  #include "coremon/CoreMonPagesB.inl"
  #include "coremon/CoreMonSettingsPage.inl"
};

}  // namespace monix::ui
