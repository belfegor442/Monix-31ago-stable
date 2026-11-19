#include "MonixApp.hpp"
#include "telemetry/collectors/thermal/LhmClient.hpp"
#include "../../themes/CoreMonitor/CoreMonitorTheme.hpp"

using namespace monix;

void MonixApp::HandleGetMinMaxInfo(HWND /*hwnd*/, LPARAM lParam) {
  auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
  info->ptMinTrackSize.x = kWindowMinWidth;
  info->ptMinTrackSize.y = kWindowMinHeight;
  return;
}

void MonixApp::HandleDpiChanged(HWND hwnd, WPARAM wParam, LPARAM lParam) {
  const int newDpi = HIWORD(wParam);
  if (newDpi > 0 && newDpi != dpiScale_) {
    dpiScale_ = newDpi;
    CreateUiFonts();
  }
  const RECT* suggested = reinterpret_cast<RECT*>(lParam);
  if (suggested) {
    SetWindowPos(hwnd, nullptr,
      suggested->left, suggested->top,
      suggested->right - suggested->left, suggested->bottom - suggested->top,
      SWP_NOZORDER | SWP_NOACTIVATE);
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return;
}

void MonixApp::HandleTimerTick(HWND hwnd) {
  RECT client {};
  GetClientRect(hwnd, &client);
  ComputeViewport(client);
  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    TickAnimations(state_.viewport_);
    MaybeStartAutoUpdate();
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return;
}

void MonixApp::HandleDestroy(HWND hwnd) {
  KillTimer(hwnd, kFrameTimerId);
  LhmShutdown();
  PostQuitMessage(0);
}

void MonixApp::HandleSize(HWND hwnd, WPARAM /*wParam*/, LPARAM /*lParam*/) {
  if (monix::ui::IsCrtTheme(config_.themeMode)) {
    RECT client {};
    if (GetClientRect(hwnd, &client)) {
      const float fit = static_cast<float>(
        monix::ui::CoreMonitorTheme::GetCanvasScale(client, config_.themeMode));
      const float quantizedFit = std::clamp(std::round(fit * 16.0f) / 16.0f, 0.25f, 4.0f);
      if (coreFontCanvasScale_ <= 0.0f ||
          std::abs(quantizedFit - coreFontCanvasScale_) >= 0.001f) {
        CreateUiFonts();
      }
    }
  }
  InvalidateRect(hwnd, nullptr, FALSE);
}
