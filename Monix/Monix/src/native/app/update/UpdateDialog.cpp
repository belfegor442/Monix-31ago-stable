#include "MonixApp.hpp"
#include "ui/Win98Theme.hpp"

#include <shellapi.h>

using namespace monix;

namespace {

struct UpdateDialogRects {
  RECT dialog;
  RECT close;
  RECT ok;
  RECT cancel;
};

UpdateDialogRects ComputeUpdateDialogRects(const RECT& client, bool updateAvailable) {
  const int cw2 = client.right - client.left;
  const int ch2 = client.bottom - client.top;
  const float sc = monix::ui::Win98Theme::ComputeScale(cw2, ch2);
  const int dlgW = 420;
  const int dlgH = 280;
  int dlgX = client.left + static_cast<int>((cw2 - dlgW * sc) / 2);
  int dlgY = client.top + static_cast<int>((ch2 - dlgH * sc) / 2);
  RECT dlg = { dlgX, dlgY, dlgX + static_cast<int>(dlgW * sc), dlgY + static_cast<int>(dlgH * sc) };
  RECT closeBtn = { dlg.right - static_cast<int>(20 * sc), dlg.top + static_cast<int>(2 * sc),
                    dlg.right - static_cast<int>(4 * sc), dlg.top + static_cast<int>(20 * sc) };
  const int btnW = 90, btnH = 24;
  int btnY = dlg.bottom - static_cast<int>(38 * sc);
  RECT okBtn {};
  RECT cancelBtn {};
  if (updateAvailable) {
    int okX = dlg.left + static_cast<int>((dlgW / 2 - btnW - 10) * sc);
    okBtn = { okX, btnY, okX + static_cast<int>(btnW * sc), btnY + static_cast<int>(btnH * sc) };
    int cxBtn = okX + static_cast<int>((btnW + 20) * sc);
    cancelBtn = { cxBtn, btnY, cxBtn + static_cast<int>(btnW * sc), btnY + static_cast<int>(btnH * sc) };
  } else {
    int okX = dlg.left + static_cast<int>((dlgW / 2 - btnW / 2) * sc);
    okBtn = { okX, btnY, okX + static_cast<int>(btnW * sc), btnY + static_cast<int>(btnH * sc) };
  }
  return { dlg, closeBtn, okBtn, cancelBtn };
}

}  // namespace

bool MonixApp::HandleUpdateDialogClick(HWND hwnd, const RECT& client, POINT wndPt) {
  if (!state_.updateState.dialogVisible) {
    return false;
  }
  const UpdateDialogRects rects = ComputeUpdateDialogRects(client, state_.updateState.updateAvailable);
  if (PtInRect(&rects.dialog, wndPt)) {
    if (PtInRect(&rects.close, wndPt)) {
      state_.updateState.dialogVisible = false;
    } else if (state_.updateState.updateAvailable) {
      if (PtInRect(&rects.ok, wndPt)) {
        if (!state_.updateState.downloadUrl.empty()) {
          ShellExecuteW(hwnd, L"open", state_.updateState.downloadUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        }
        state_.updateState.dialogVisible = false;
      } else if (PtInRect(&rects.cancel, wndPt)) {
        state_.updateState.dialogVisible = false;
      }
    } else {
      if (PtInRect(&rects.ok, wndPt)) {
        state_.updateState.dialogVisible = false;
      }
    }
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return true;
}

bool MonixApp::HandleUpdateDialogKey(HWND hwnd, WPARAM wParam) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  if (!state_.updateState.dialogVisible) {
    return false;
  }
  if (wParam == VK_ESCAPE) {
    state_.updateState.dialogVisible = false;
  } else if (wParam == VK_RETURN) {
    if (state_.updateState.updateAvailable && !state_.updateState.downloadUrl.empty()) {
      ShellExecuteW(hwnd, L"open", state_.updateState.downloadUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
    state_.updateState.dialogVisible = false;
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return true;
}

void MonixApp::HandleUpdateRequestMessage(HWND hwnd) {
  InvalidateRect(hwnd, nullptr, FALSE);
}
