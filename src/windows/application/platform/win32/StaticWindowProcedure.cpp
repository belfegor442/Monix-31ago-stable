#include "MonixApp.hpp"

using namespace monix;

LRESULT CALLBACK MonixApp::StaticWndProc(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam) {
  if (message == WM_NCCREATE) {
    if (lParam == 0) {
      return FALSE;
    }

    const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
    auto* self = static_cast<MonixApp*>(create->lpCreateParams);
    if (!self) {
      return FALSE;
    }

    SetLastError(ERROR_SUCCESS);
    const LONG_PTR previous = SetWindowLongPtrW(
        hwnd,
        GWLP_USERDATA,
        reinterpret_cast<LONG_PTR>(self));
    if (previous == 0 && GetLastError() != ERROR_SUCCESS) {
      return FALSE;
    }

    self->hwnd_ = hwnd;
  }

  auto* self = reinterpret_cast<MonixApp*>(
      GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (self) {
    return self->WndProc(hwnd, message, wParam, lParam);
  }

  return DefWindowProcW(hwnd, message, wParam, lParam);
}
