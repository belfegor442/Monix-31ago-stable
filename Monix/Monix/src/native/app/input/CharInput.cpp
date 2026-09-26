#include "MonixApp.hpp"

using namespace monix;

void MonixApp::AppendShaderSearchChar(wchar_t ch) {
  if (ch >= 32 && ch != 127) {
    state_.shaderUi.searchText += ch;
  }
}

void MonixApp::SyncShaderSearchQuery() {
  if (shaderBrowserPanel_) {
    shaderBrowserPanel_->setSearchQuery(WideToUtf8(state_.shaderUi.searchText));
  }
}

bool MonixApp::HandleShaderSearchChar(HWND hwnd, WPARAM wParam) {
  if (state_.activeTab != Tab::Settings ||
      state_.shaderUi.panel.subTab != monix::renderer_vk::SettingsSubTab::Shaders ||
      !state_.shaderUi.searchFocused) {
    return false;
  }
  if (wParam == VK_BACK) {
    if (!state_.shaderUi.searchText.empty()) {
      state_.shaderUi.searchText.pop_back();
    }
  } else {
    AppendShaderSearchChar(static_cast<wchar_t>(wParam));
  }
  SyncShaderSearchQuery();
  InvalidateRect(hwnd, nullptr, FALSE);
  return true;
}

void MonixApp::HandleImeCharMessage(HWND hwnd, WPARAM wParam, LPARAM lParam) {
  PostMessageW(hwnd, WM_CHAR, wParam, lParam);
}

void MonixApp::HandleCharMessage(HWND hwnd, WPARAM wParam) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  if (!state_.loggedIn) {
    kernel_.HandleChar(wParam);
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (HandleDevShellChar(hwnd, wParam)) {
    return;
  }
  if (!state_.intro.active && IsCoreMonitorThemeActive()) {
    return;
  }
  if (HandleShaderSearchChar(hwnd, wParam)) {
    return;
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return;
}
