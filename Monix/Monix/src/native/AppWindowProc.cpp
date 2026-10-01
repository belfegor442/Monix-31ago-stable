#include "MonixApp.hpp"
#include "app/bootstrap/AppConstants.hpp"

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
      HandleKeyDownMessage(hwnd, wParam);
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
