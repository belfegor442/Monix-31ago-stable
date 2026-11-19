#include "MonixApp.hpp"
#include "ui/render/GdiRenderer.hpp"

#include <cmath>

using namespace monix;

bool MonixApp::HandleEraseBkgnd(HWND /*hwnd*/, WPARAM /*wParam*/, LPARAM /*lParam*/) {
  return true;
}

void MonixApp::RenderViaGdiFallback(HDC hdc, const RECT& client) {
  if (!gdiRenderer_) {
    gdiRenderer_ = std::make_unique<monix::ui::GdiRenderer>(
      [this](HDC dc, const RECT& rc) { Render(dc, rc); });
    gdiRenderer_->initialize(hwnd_.load());
  }
  const int cw = client.right - client.left;
  const int ch = client.bottom - client.top;
  gdiRenderer_->resize(cw, ch);
  gdiRenderer_->renderFrame(hdc, client);
}

void MonixApp::RecordFrameTiming(const LARGE_INTEGER& frameStart, const LARGE_INTEGER& frameMid, const LARGE_INTEGER& frameEnd) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  const double denom = static_cast<double>(qpcFrequency_.QuadPart);
  const double totalMs = static_cast<double>(frameEnd.QuadPart - frameStart.QuadPart) * 1000.0 / denom;
  const double renderMs = static_cast<double>(frameMid.QuadPart - frameStart.QuadPart) * 1000.0 / denom;
  const double presentMs = static_cast<double>(frameEnd.QuadPart - frameMid.QuadPart) * 1000.0 / denom;
  state_.snapshot.frameTimeMs = totalMs;
  state_.snapshot.frameRenderMs = renderMs;
  state_.snapshot.framePresentMs = presentMs;
  const ULONGLONG now = GetTickCount64();
  if (std::isfinite(totalMs) && totalMs >= 0.0 && totalMs <= 1000.0 &&
      (state_.history.frameTime.empty() || now - state_.history.frameTimeLastSampleMs >= 1000)) {
    state_.history.frameTime.push_back(totalMs);
    if (state_.history.frameTime.size() > 60) {
      state_.history.frameTime.erase(state_.history.frameTime.begin());
    }
    state_.history.frameTimeLastSampleMs = now;
  }
}

void MonixApp::HandlePaint(HWND hwnd) {
  PAINTSTRUCT ps {};
  HDC hdc = BeginPaint(hwnd, &ps);
  RECT client {};
  GetClientRect(hwnd, &client);
  LARGE_INTEGER frameStart, frameMid, frameEnd;
  QueryPerformanceCounter(&frameStart);
  const bool rendered = RenderOpenGlFrame(client);
  QueryPerformanceCounter(&frameMid);
  if (!rendered) {
    RenderViaGdiFallback(hdc, client);
  }
  QueryPerformanceCounter(&frameEnd);
  RecordFrameTiming(frameStart, frameMid, frameEnd);
  EndPaint(hwnd, &ps);
}
