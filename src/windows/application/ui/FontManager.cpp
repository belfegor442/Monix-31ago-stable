#include "MonixApp.hpp"

#include "../themes/CoreMonitor/CoreMonitorTheme.hpp"
#include "../themes/Shared/ThemeManifest.hpp"
#include "../core/TextUtils.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace monix;

void MonixApp::LoadRuntimeAssets() {
  if (!ui::IsCrtTheme(config_.themeMode)) return;

  fontFace_ = L"Terminal";
  if (!paths_.fontList.empty()) {
    const ui::ThemeManifest manifest =
        ui::LoadThemeManifest(paths_.rootDir, L"CoreMonitor", L"coremon.theme");
    std::vector<std::wstring> markers = manifest.fontMarkers;
    if (markers.empty()) {
      markers = { L"OLDSCHOOL", L"VGA", L"437", L"DOS" };
    }
    bool found = false;
    for (size_t i = 0; i < paths_.fontList.size() && !found; ++i) {
      const auto& candidate = paths_.fontList[i];
      const std::wstring marker = ToUpper(
        candidate.displayName + L" " + candidate.faceName + L" " + candidate.filePath
      );
      for (const std::wstring& wanted : markers) {
        if (marker.find(ToUpper(wanted)) != std::wstring::npos) {
          state_.currentFontIndex = static_cast<int>(i);
          found = true;
          break;
        }
      }
    }
  }

  bool mainFontLoaded = false;
  if (!paths_.fontList.empty() && state_.currentFontIndex < static_cast<int>(paths_.fontList.size())) {
    const auto& font = paths_.fontList[state_.currentFontIndex];
    if (!font.filePath.empty() && std::filesystem::exists(font.filePath)) {
      if (AddFontResourceExW(font.filePath.c_str(), FR_PRIVATE, nullptr) > 0) {
        privateFontLoaded_ = true;
        fontFace_ = font.faceName;
        mainFontLoaded = true;
      }
    }
  }
  if (!mainFontLoaded && std::filesystem::exists(paths_.fontFile)) {
    if (AddFontResourceExW(paths_.fontFile.c_str(), FR_PRIVATE, nullptr) > 0) {
      privateFontLoaded_ = true;
      fontFace_ = L"VHS Gothic";
    }
  }

  headingFontFace_ = L"Fake Receipt";
  if (!headingPrivateFontLoaded_) {
    for (const auto& candidate : paths_.fontList) {
      const std::wstring identity = ToUpper(candidate.displayName + L" " + candidate.faceName + L" " + candidate.filePath);
      if (identity.find(L"FAKE RECEIPT") == std::wstring::npos || candidate.filePath.empty()) continue;
      const std::filesystem::path file(candidate.filePath);
      if (std::filesystem::exists(file) && AddFontResourceExW(file.c_str(), FR_PRIVATE, nullptr) > 0) {
        headingFontFile_ = file;
        headingFontFace_ = candidate.faceName;
        headingPrivateFontLoaded_ = true;
      }
      break;
    }
  }
}

void MonixApp::SwitchFont(int direction) {
  if (paths_.fontList.size() <= 1) return;
  state_.currentFontIndex = state_.currentFontIndex % static_cast<int>(paths_.fontList.size());
  if (state_.currentFontIndex < 0) state_.currentFontIndex = 0;
  if (privateFontLoaded_) {
    const auto& old = paths_.fontList[state_.currentFontIndex];
    if (!old.filePath.empty()) {
      RemoveFontResourceExW(old.filePath.c_str(), FR_PRIVATE, nullptr);
    }
    privateFontLoaded_ = false;
  }
  state_.currentFontIndex = (state_.currentFontIndex + direction + static_cast<int>(paths_.fontList.size())) % static_cast<int>(paths_.fontList.size());
  LoadRuntimeAssets();
  CreateUiFonts();
}

void MonixApp::DestroyUiFonts() {
  if (tabFont_) DeleteObject(tabFont_);
  if (bodyFont_) DeleteObject(bodyFont_);
  if (smallFont_) DeleteObject(smallFont_);
  if (titleFont_) DeleteObject(titleFont_);
  if (logFont_) DeleteObject(logFont_);
  if (headingFont_) DeleteObject(headingFont_);
  if (logoFont_) DeleteObject(logoFont_);
  tabFont_ = nullptr;
  bodyFont_ = nullptr;
  smallFont_ = nullptr;
  titleFont_ = nullptr;
  logFont_ = nullptr;
  headingFont_ = nullptr;
  logoFont_ = nullptr;
}

void MonixApp::MeasureFontMetrics() {
  HDC screen = GetDC(nullptr);
  if (!screen) return;
  const auto measure = [&](HFONT font) {
    TEXTMETRICW metrics {};
    HGDIOBJ old = SelectObject(screen, font);
    GetTextMetricsW(screen, &metrics);
    SelectObject(screen, old);
    return metrics.tmHeight + metrics.tmExternalLeading;
  };

  if (bodyFont_) bodyLineHeight_ = measure(bodyFont_);
  if (smallFont_) smallLineHeight_ = measure(smallFont_);
  if (logFont_) logLineHeight_ = measure(logFont_);
  if (logoFont_) logoLineHeight_ = measure(logoFont_);
  ReleaseDC(nullptr, screen);
}

void MonixApp::CreateUiFonts() {
  const bool crtTheme = ui::IsCrtTheme(config_.themeMode);
  const bool modernTheme = config_.themeMode == ui::kModernThemeMode;
  if (crtTheme && !privateFontLoaded_) {
    LoadRuntimeAssets();
  } else if (modernTheme) {
    fontFace_ = L"Segoe UI";
  }
  DestroyUiFonts();

  const float dpiFactor = (dpiScale_ > 0) ? (static_cast<float>(dpiScale_) / 96.0f) : 1.0f;
  float fontScale = dpiFactor;
  if (crtTheme && hwnd_) {
    ui::CoreMonitorTheme::SetDpiScale(dpiScale_);
    RECT client {};
    if (GetClientRect(hwnd_, &client)) {
      const float canvasScale = static_cast<float>(
        ui::CoreMonitorTheme::GetCanvasScale(client, config_.themeMode));
      if (std::isfinite(canvasScale) && canvasScale > 0.0f) {
        // The fit is measured in the window's physical client coordinates, so
        // use the same scale for glyphs as the canvas geometry.
        fontScale = canvasScale;
      }
    }
    fontScale = std::clamp(std::round(fontScale * 16.0f) / 16.0f, 0.25f, 4.0f);
    coreFontCanvasScale_ = fontScale;
  }
  const auto scale = [&](int base) {
    return std::max(8, static_cast<int>(std::lround(base * config_.fontScale * fontScale)));
  };

  const LONG fontCharset = DEFAULT_CHARSET;
  const DWORD quality = crtTheme ? NONANTIALIASED_QUALITY : ANTIALIASED_QUALITY;
  const DWORD pitchAndFamily = modernTheme ? DEFAULT_PITCH | FF_SWISS : FIXED_PITCH | FF_MODERN;
  const int bodySize = crtTheme ? 20 : 22;
  const int smallSize = 17;
  const int titleSize = 34;
  const int logSize = 18;
  const int uiWeight = crtTheme ? FW_BOLD : FW_NORMAL;
  const std::wstring& logFace = fontFace_;
  tabFont_ = CreateFontW(-scale(30), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, pitchAndFamily, fontFace_.c_str());
  bodyFont_ = CreateFontW(-scale(bodySize), 0, 0, 0, uiWeight, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, pitchAndFamily, fontFace_.c_str());
  smallFont_ = CreateFontW(-scale(smallSize), 0, 0, 0, uiWeight, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, pitchAndFamily, fontFace_.c_str());
  titleFont_ = CreateFontW(-scale(titleSize), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, pitchAndFamily, fontFace_.c_str());
  logFont_ = CreateFontW(-scale(logSize), 0, 0, 0, uiWeight, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, pitchAndFamily, logFace.c_str());
  if (crtTheme && !headingFontFace_.empty())
    headingFont_ = CreateFontW(-scale(smallSize), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, quality, pitchAndFamily, headingFontFace_.c_str());
  logoFont_ = modernTheme
    ? CreateFontW(-scale(20), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, fontCharset, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, fontFace_.c_str())
    : CreateFontW(-scale(20), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, OEM_CHARSET, OUT_RASTER_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, L"Terminal");

  MeasureFontMetrics();
}
