#include "MonixApp.hpp"
#include "app/bootstrap/AppConstants.hpp"
#include "themes/CoreMonitor/CoreMonitorTheme.hpp"
#include "themes/Windows98/Win98Theme.hpp"

#include <windowsx.h>

using namespace monix;

LRESULT MonixApp::WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  // AppState is shared with the telemetry worker. Serialize UI event handling
  // with telemetry state mutation so input/render code cannot observe a
  // partially-updated snapshot or mutate the same containers concurrently.
  // WM_DESTROY is handled outside the lock because it stops the worker and waits
  // for it to terminate.
  if (message == WM_DESTROY) {
    HandleDestroy(hwnd);
    return 0;
  }

  std::lock_guard<std::recursive_mutex> stateLock(stateMutex_);

  switch (message) {
    case WM_NCHITTEST: {
      const LRESULT nativeHit = DefWindowProcW(hwnd, message, wParam, lParam);
      const bool coreMonitor = config_.themeMode == monix::ui::kCoreMonitorThemeMode;
      const bool win98 = config_.themeMode == monix::ui::kWin98ThemeMode;
      if ((!coreMonitor && !win98) || nativeHit != HTCLIENT) {
        return nativeHit;
      }
      POINT point { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
      ScreenToClient(hwnd, &point);
      RECT client {};
      GetClientRect(hwnd, &client);
      if (coreMonitor && monix::ui::CoreMonitorTheme::HitTestWindowDrag(client, point)) {
        return HTCAPTION;
      }
      if (win98) {
        const auto canvas = monix::ui::Win98Theme::MakeCanvas(client, win98Fonts_, win98Assets_);
        const double x = (point.x - canvas.rect.left) / canvas.scale;
        const double y = (point.y - canvas.rect.top) / canvas.scale;
        if (y >= 0.0 && y < 28.0 && x < 1468.0) return HTCAPTION;
      }
      return HTCLIENT;
    }
    case WM_GETMINMAXINFO: {
      HandleGetMinMaxInfo(hwnd, lParam);
      return 0;
    }
    case WM_DPICHANGED: {
      HandleDpiChanged(hwnd, wParam, lParam);
      return 0;
    }
    case WM_ERASEBKGND:
      return HandleEraseBkgnd(hwnd, wParam, lParam) ? 1 : 0;
    case WM_SIZE: {
      HandleSize(hwnd, wParam, lParam);
      return 0;
    }
    case WM_LBUTTONDOWN: {
      HandleLeftClick(hwnd, lParam);
      return 0;
    }
    case WM_RBUTTONDOWN: {
      HandleRightClick(hwnd, lParam);
      return 0;
    }
    case WM_LBUTTONUP: {
      HandleLeftButtonUp(hwnd);
      return 0;
    }
    case WM_MOUSEMOVE: {
      HandleMouseMove(hwnd, lParam);
      return 0;
    }
    case WM_MOUSEWHEEL: {
      HandleMouseWheel(hwnd, wParam);
      return 0;
    }
    case WM_IME_CHAR: {
      HandleImeCharMessage(hwnd, wParam, lParam);
      return 0;
    }
    case WM_CHAR: {
      HandleCharMessage(hwnd, wParam);
      return 0;
    }
    case WM_KEYDOWN: {
      HandleKeyDownMessage(hwnd, wParam, lParam);
      return 0;
    }
    case WM_USER + 77:
      HandleUpdateInfoMessage(hwnd);
      return 0;

    case WM_MONIX_INSTALL_RESULT:
      HandleUpdateInstallResult(hwnd);
      return 0;

    case WM_TIMER: {
      HandleTimerTick(hwnd);
      return 0;
    }
    case WM_MONIX_UPDATE:
      HandleUpdateRequestMessage(hwnd);
      return 0;
    case WM_PAINT: {
      HandlePaint(hwnd);
      return 0;
    }
  }

  return DefWindowProcW(hwnd, message, wParam, lParam);
}
