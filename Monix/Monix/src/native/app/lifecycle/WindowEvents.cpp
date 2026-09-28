#include "MonixApp.hpp"
#include "telemetry/collectors/thermal/LhmClient.hpp"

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
  InvalidateRect(hwnd, nullptr, FALSE);
}
