#include "MonixApp.hpp"
#include "settings/AdjustSetting.hpp"
#include "ui/CoreMonitorTheme.hpp"

using namespace monix;

void MonixApp::HandleCoreMonitorKeyDown(HWND hwnd, WPARAM wParam) {
  const int maxIndex = config_.themeMode == monix::ui::kWin98ThemeMode
    ? 4
    : monix::ui::CoreMonitorTheme::kMenuCount - 1;
  state_.coreMonitorMenuIndex = (std::clamp)(state_.coreMonitorMenuIndex, 0, maxIndex);
  if (wParam >= '1' && wParam <= '9') {
    state_.coreMonitorMenuIndex = (std::min)(static_cast<int>(wParam - '1'), maxIndex);
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (wParam == VK_UP) {
    state_.coreMonitorMenuIndex = (state_.coreMonitorMenuIndex + maxIndex) % (maxIndex + 1);
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (wParam == VK_DOWN) {
    state_.coreMonitorMenuIndex = (state_.coreMonitorMenuIndex + 1) % (maxIndex + 1);
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if ((wParam == VK_LEFT || wParam == VK_RIGHT) &&
      state_.coreMonitorMenuIndex == monix::ui::CoreMonitorTheme::kMenuCount - 1) {
    CommitSettingMutation(AdjustSetting(SettingId::ThemeMode, wParam == VK_LEFT ? -1 : 1));
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (wParam == VK_F5 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
    if (logManager_) {
      logManager_->Clear();
      state_.logState.entries = logManager_->Entries();
      state_.logState.counters = logManager_->Counters();
      state_.logState.nextEventId = logManager_->NextEventId();
      state_.logState.warnHistory = logManager_->WarnHistory();
      state_.logState.errHistory = logManager_->ErrHistory();
      state_.logState.critHistory = logManager_->CritHistory();
      state_.logState.kernelHistory = logManager_->KernelHistory();
      state_.logState.netHistory = logManager_->NetHistory();
    } else {
      state_.logState.entries.clear();
      state_.logState.counters = SessionCounters{};
    }
    state_.logState.scroll = 0;
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (wParam == VK_ESCAPE) {
    state_.taskMenu.visible = false;
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  HandleFunctionHotkeys(hwnd, wParam);
}

bool MonixApp::HandleShaderSearchKeys(HWND hwnd, WPARAM wParam, bool ctrlHeld) {
  if (ctrlHeld && wParam == 'F' && state_.activeTab == Tab::Settings) {
    state_.shaderUi.panel.subTab = monix::renderer_vk::SettingsSubTab::Shaders;
    state_.shaderUi.searchFocused = true;
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (ctrlHeld && wParam == 'V' &&
      state_.activeTab == Tab::Settings &&
      state_.shaderUi.panel.subTab == monix::renderer_vk::SettingsSubTab::Shaders &&
      state_.shaderUi.searchFocused) {
    const std::wstring pasted = PasteFromClipboard();
    for (const wchar_t ch : pasted) {
      AppendShaderSearchChar(ch);
    }
    SyncShaderSearchQuery();
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (wParam == VK_F5 && !(GetKeyState(VK_SHIFT) & 0x8000) &&
      state_.activeTab == Tab::Settings &&
      state_.shaderUi.panel.subTab == monix::renderer_vk::SettingsSubTab::Shaders) {
    if (shaderLibrary_) shaderLibrary_->rescan();
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  return false;
}

void MonixApp::HandleKeyDownMessage(HWND hwnd, WPARAM wParam) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  const bool ctrlHeld = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
  const bool shiftHeld = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  const bool altHeld = (GetKeyState(VK_MENU) & 0x8000) != 0;
  if (HandleDevShellKey(hwnd, wParam, ctrlHeld, shiftHeld, altHeld)) {
    return;
  }
  if (HandleDevHotkeys(hwnd, wParam, ctrlHeld, shiftHeld)) {
    return;
  }
  if (!state_.loggedIn) {
    bool loggedIn = false, shutdown = false;
    kernel_.HandleKeyDown(wParam, loggedIn, shutdown);
    if (shutdown) {
      PostMessage(hwnd, WM_CLOSE, 0, 0);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (state_.intro.active) {
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (HandleUpdateDialogKey(hwnd, wParam)) {
    return;
  }
  if (IsCoreMonitorThemeActive()) {
    HandleCoreMonitorKeyDown(hwnd, wParam);
    return;
  }
  if (wParam >= '1' && wParam <= '6') {
    Tab newTab = static_cast<Tab>(wParam - '1');
    if (newTab != state_.activeTab) {
      state_.activeTab = newTab;
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }

  if (wParam == VK_ESCAPE) {
    state_.taskMenu.visible = false;
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }

  if (state_.activeTab == Tab::Settings && HandleSettingsKey(wParam)) {
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }

  if (HandleShaderSearchKeys(hwnd, wParam, ctrlHeld)) {
    return;
  }

  if (HandleFunctionHotkeys(hwnd, wParam)) {
    return;
  }
}
