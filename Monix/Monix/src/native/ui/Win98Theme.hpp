#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <objbase.h>
#include <windows.h>
#include <gdiplus.h>

#include "../core/TextUtils.hpp"
#include "../config/MonixConfig.hpp"
#include "../logging/LogEntry.hpp"
#include "../settings/MonixConfigTypes.hpp"
#include "../telemetry/Snapshot.hpp"
#include "AppState.hpp"
#include "CoreMonitorTheme.hpp"
#include "ThemeManifest.hpp"
#include "Win98AssetLoader.hpp"
#include "Win98Types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#pragma comment(lib, "gdiplus.lib")

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

namespace monix::ui {

class Win98Theme {
public:
  static constexpr COLORREF kWin98Gray = RGB(192, 192, 192);
  static constexpr COLORREF kWin98DarkGray = RGB(128, 128, 128);
  static constexpr COLORREF kWin98LightGray = RGB(223, 223, 223);
  static constexpr COLORREF kWin98White = RGB(255, 255, 255);
  static constexpr COLORREF kWin98Black = RGB(0, 0, 0);
  static constexpr COLORREF kWin98Navy = RGB(0, 0, 128);
  static constexpr COLORREF kWin98TitleBlue = RGB(10, 36, 106);
  static constexpr COLORREF kWin98Red = RGB(255, 0, 0);
  static constexpr COLORREF kWin98Yellow = RGB(255, 255, 0);
  static constexpr COLORREF kWin98Green = RGB(0, 168, 0);
  static constexpr COLORREF kWin98BrightGreen = RGB(0, 255, 0);
  static constexpr COLORREF kWin98Highlight = RGB(0, 0, 128);
  static constexpr COLORREF kWin98HighlightText = RGB(255, 255, 255);
  static constexpr COLORREF kWin98ButtonFace = RGB(192, 192, 192);
  static constexpr COLORREF kWin98ButtonHighlight = RGB(255, 255, 255);
  static constexpr COLORREF kWin98ButtonShadow = RGB(128, 128, 128);
  static constexpr COLORREF kWin98ButtonDkShadow = RGB(0, 0, 0);
  static constexpr COLORREF kWin98ConsoleBg = RGB(0, 0, 0);

  static constexpr int kDesignWidth = 1536;
  static constexpr int kDesignHeight = 1024;

  #include "win98/Win98Canvas.inl"
  #include "win98/Win98Primitives.inl"
  #include "win98/Win98Format.inl"
  #include "win98/Win98Widgets.inl"
  #include "win98/Win98Assets.inl"
  #include "win98/Win98Chrome.inl"
  #include "win98/Win98LogPanels.inl"
  #include "win98/Win98TaskPanel.inl"
  #include "win98/Win98SystemPanels.inl"
  #include "win98/Win98AiScramPanels.inl"
  #include "win98/Win98Fonts.inl"
  #include "win98/Win98HitTests.inl"
  #include "win98/Win98SettingsPanel.inl"
  #include "win98/Win98UpdateDialog.inl"
  #include "win98/Win98Render.inl"
};

}  // namespace monix::ui
