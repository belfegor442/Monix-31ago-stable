#include "MonixApp.hpp"

#include "../../app/bootstrap/AppConstants.hpp"
#include "../../themes/CoreMonitor/CoreMonitorTheme.hpp"

#include <filesystem>

using namespace monix;

bool MonixApp::CreateMainWindow(HINSTANCE instance, int showCommand) {
  const wchar_t* className = L"MonixNativeWindow";
  WNDCLASSEXW wc {};
  wc.cbSize = sizeof(WNDCLASSEXW);
  wc.lpfnWndProc = StaticWndProc;
  wc.style = CS_OWNDC;
  wc.hInstance = instance;
  wc.lpszClassName = className;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));

  largeIcon_ = reinterpret_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(kMainIconResourceId), IMAGE_ICON, 256, 256, LR_DEFAULTCOLOR));
  smallIcon_ = reinterpret_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(kMainIconResourceId), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
  if (std::filesystem::exists(paths_.iconFile)) {
    if (!largeIcon_) {
      largeIcon_ = reinterpret_cast<HICON>(LoadImageW(nullptr, paths_.iconFile.c_str(), IMAGE_ICON, 256, 256, LR_LOADFROMFILE));
    }
    if (!smallIcon_) {
      smallIcon_ = reinterpret_cast<HICON>(LoadImageW(nullptr, paths_.iconFile.c_str(), IMAGE_ICON, 48, 48, LR_LOADFROMFILE));
    }
  }
  wc.hIcon = largeIcon_;
  wc.hIconSm = smallIcon_;

  if (!RegisterClassExW(&wc)) {
    return false;
  }

  DWORD windowStyle = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
  if (config_.themeMode == monix::ui::kCoreMonitorThemeMode ||
      config_.themeMode == monix::ui::kWin98ThemeMode ||
      config_.themeMode == monix::ui::kAmberCrtThemeMode) {
    windowStyle &= ~WS_CAPTION;
  }

  hwnd_ = CreateWindowExW(
    0,
    className,
    L"MONIX v1.0 - Monitorización y Diagnóstico del Sistema",
    windowStyle,
    CW_USEDEFAULT,
    CW_USEDEFAULT,
    1680,
    980,
    nullptr,
    nullptr,
    instance,
    this
  );

  if (!hwnd_) {
    return false;
  }

  {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
      using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
      auto pGetDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
        GetProcAddress(user32, "GetDpiForWindow"));
      if (pGetDpiForWindow) {
        dpiScale_ = static_cast<int>(pGetDpiForWindow(hwnd_));
      } else {
        HDC screen = GetDC(nullptr);
        if (screen) {
          dpiScale_ = GetDeviceCaps(screen, LOGPIXELSX);
          ReleaseDC(nullptr, screen);
        }
      }
    }
  }

  // Apply the themed client-area frame once the HWND and current settings are
  // available; the CRT dashboard draws its own window controls.
  ApplyThemeWindowFrame();
  CreateUiFonts();
  ShowWindow(hwnd_, showCommand == SW_SHOWMINIMIZED ? SW_SHOWMINIMIZED : SW_MAXIMIZE);
  UpdateWindow(hwnd_);
  return true;
}

void MonixApp::ApplyThemeWindowFrame() {
  if (!hwnd_) return;
  LONG_PTR style = GetWindowLongPtrW(hwnd_, GWL_STYLE);
  if (config_.themeMode == monix::ui::kCoreMonitorThemeMode ||
      config_.themeMode == monix::ui::kWin98ThemeMode ||
      config_.themeMode == monix::ui::kAmberCrtThemeMode) {
    style &= ~static_cast<LONG_PTR>(WS_CAPTION);
  } else {
    style |= WS_CAPTION;
  }
  SetWindowLongPtrW(hwnd_, GWL_STYLE, style);
  SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
    SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  InvalidateRect(hwnd_, nullptr, FALSE);
}
