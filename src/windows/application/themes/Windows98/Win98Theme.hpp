#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <objbase.h>
#include <windows.h>
#include <gdiplus.h>

#include "../../core/TextUtils.hpp"
#include "../../config/MonixConfig.hpp"
#include "../../logging/LogEntry.hpp"
#include "../../settings/MonixConfigTypes.hpp"
#include "../../telemetry/Snapshot.hpp"
#include "../../ui/AppState.hpp"
#include "../CoreMonitor/CoreMonitorTheme.hpp"
#include "../Shared/ThemeManifest.hpp"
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

  #include "components/Win98Canvas.inl"
  #include "components/Win98Primitives.inl"
  #include "components/Win98Format.inl"
  #include "components/Win98Widgets.inl"
  #include "components/Win98Assets.inl"
  #include "components/Win98Chrome.inl"
  #include "components/Win98LogPanels.inl"
  #include "components/Win98TaskPanel.inl"
  #include "components/Win98SystemPanels.inl"
  #include "components/Win98AiScramPanels.inl"
  #include "components/Win98Dashboard.inl"
  #include "components/Win98Fonts.inl"
  #include "components/Win98HitTests.inl"
  #include "components/Win98SettingsPanel.inl"
  #include "components/Win98UpdateDialog.inl"
  #include "components/Win98Render.inl"
};

}  // namespace monix::ui
