#include "MonixApp.hpp"

#include <mmsystem.h>

#include <algorithm>
#include <filesystem>

using namespace monix;

void MonixApp::ComputeViewport(const RECT& client) {
  state_.viewport_ = client;
}

POINT MonixApp::MapToViewport(POINT windowPt) const {
  const RECT& vp = state_.viewport_;
  const int vw = vp.right - vp.left;
  const int vh = vp.bottom - vp.top;
  if (vw <= 0 || vh <= 0) return windowPt;
  const double scale = 4.0 * vh / (3.0 * vw);
  const double centerX = vp.left + vw * 0.5;
  POINT out;
  out.x = static_cast<long>(centerX + (windowPt.x - centerX) / scale);
  out.y = windowPt.y;
  out.x = std::clamp(out.x, vp.left, vp.right - 1);
  out.y = std::clamp(out.y, vp.top, vp.bottom - 1);
  return out;
}

void MonixApp::TickAnimations(const RECT& clientRect) {
  // NOTE: config_ fields (introStepPx, introCreditDelayMs, introHoldMs) are read below
  // without configMutex_. This is accepted risk: config values are POD scalars that are
  // only written on user-initiated settings changes (rare), and a torn read of a POD int
  // is benign (may skip or repeat one animation step).
  if (state_.notifState.toastUntilMs > 0 && GetTickCount64() > state_.notifState.toastUntilMs) {
    state_.notifState.toastMessage.clear();
    state_.notifState.toastUntilMs = 0;
  }

  state_.notifState.items.erase(
    std::remove_if(state_.notifState.items.begin(), state_.notifState.items.end(), [](const NotificationItem& item) {
      return GetTickCount64() > item.expiresAtMs;
    }),
    state_.notifState.items.end()
  );

  // Log capture is memory-only; no periodic disk flush is performed.

  if (!state_.intro.active) {
    return;
  }

  if (!state_.intro.soundPlayed && std::filesystem::exists(paths_.introWave)) {
    PlaySoundW(paths_.introWave.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    state_.intro.soundPlayed = true;
  }

  int cellW = 0;
  int cellH = 0;
  int logoWidth = 0;
  int logoHeight = 0;
  int maxColumns = 0;
  ComputeIntroLogoMetrics(clientRect, cellW, cellH, logoWidth, logoHeight, maxColumns);
  const int targetY = clientRect.top + ((clientRect.bottom - clientRect.top) - logoHeight) / 2 - 12;
  if (state_.intro.logoY == -9999) {
    state_.intro.logoY = -logoHeight;
  }

  if (state_.intro.logoY < targetY) {
    state_.intro.logoY = std::min(targetY, state_.intro.logoY + config_.introStepPx);
    return;
  }

  if (state_.intro.settledAtMs == 0) {
    state_.intro.settledAtMs = GetTickCount64();
  }

  const ULONGLONG elapsed = GetTickCount64() - state_.intro.settledAtMs;
  if (elapsed >= config_.introCreditDelayMs && state_.intro.creditOffset > 0) {
    state_.intro.creditOffset = std::max(0, state_.intro.creditOffset - std::max(3, config_.introStepPx / 3));
  }

  if (elapsed >= config_.introHoldMs) {
    state_.intro.active = false;
    SetToast(L"Telemetry viewport ready");
  }
}

void MonixApp::ComputeIntroLogoMetrics(const RECT& clientRect, int& cellW, int& cellH, int& logoWidth, int& logoHeight, int& maxColumns) const {
  const auto logo = IntroLogo();
  maxColumns = 0;
  for (const auto& line : logo) {
    maxColumns = std::max(maxColumns, static_cast<int>(line.size()));
  }

  const int maxWidth = std::max(540, static_cast<int>((clientRect.right - clientRect.left) * 0.78));
  cellW = std::clamp(maxWidth / std::max(1, maxColumns), 7, 16);
  cellH = cellW;
  logoWidth = maxColumns * cellW;
  logoHeight = static_cast<int>(logo.size()) * cellH;
}