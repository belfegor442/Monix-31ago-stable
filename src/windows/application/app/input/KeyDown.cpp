#include "MonixApp.hpp"
#include "settings/AdjustSetting.hpp"
#include "themes/CoreMonitor/CoreMonitorTheme.hpp"

using namespace monix;

void MonixApp::HandleCoreMonitorKeyDown(HWND hwnd, WPARAM wParam) {
  const bool ctrlHeld = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
  const bool onLogPage = config_.themeMode != monix::ui::kWin98ThemeMode &&
    state_.coreMonitorMenuIndex == 4;

  if (ctrlHeld && wParam == 'F') {
    state_.coreMonitorMenuIndex = 4;
    state_.logState.searchFocused = true;
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }

  if (onLogPage && state_.logState.searchFocused) {
    if (ctrlHeld && wParam == 'V') {
      const std::wstring pasted = PasteFromClipboard();
      for (wchar_t ch : pasted) {
        if (ch >= 32 && ch != 127 && state_.logState.searchQuery.size() < 240)
          state_.logState.searchQuery.push_back(ch);
      }
      state_.logState.scroll = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }
    if (ctrlHeld && wParam == 'C') {
      ApplyLogToolbarAction(5);
      return;
    }
    if (wParam == VK_ESCAPE) {
      state_.logState.searchFocused = false;
      state_.logState.searchQuery.clear();
      state_.logState.scroll = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }
    if (wParam == VK_RETURN) {
      state_.logState.searchFocused = false;
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }
    if (wParam == VK_DELETE) {
      state_.logState.searchQuery.clear();
      state_.logState.scroll = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }
    if (wParam == VK_BACK || (wParam >= 0x20 && wParam <= 0x7e)) return;
  }

  if (onLogPage && wParam == VK_RETURN) {
    ShowSelectedLogDetails(hwnd);
    return;
  }
  if (onLogPage && (wParam == 'P' || wParam == 'p') && state_.logState.selectedEventId != 0) {
    auto& pinned = state_.logState.pinnedEventIds;
    const auto found = std::find(pinned.begin(), pinned.end(), state_.logState.selectedEventId);
    if (found == pinned.end()) {
      pinned.push_back(state_.logState.selectedEventId);
      SetToast(L"Event pinned");
    } else {
      pinned.erase(found);
      SetToast(L"Event unpinned");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (onLogPage && (wParam == 'O' || wParam == 'o')) {
    state_.logState.newestFirst = !state_.logState.newestFirst;
    state_.logState.scroll = 0;
    SetToast(state_.logState.newestFirst ? L"Order: newest first" : L"Order: oldest first");
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }

  const int maxIndex = config_.themeMode == monix::ui::kWin98ThemeMode
    ? 4
    : monix::ui::CoreMonitorTheme::kMenuCount - 1;
  state_.coreMonitorMenuIndex = (std::clamp)(state_.coreMonitorMenuIndex, 0, maxIndex);
  if (wParam >= '1' && wParam <= '8') {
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
  if (wParam == VK_F1) {
    SetToast(L"MONIX HELP: 1-8 select a section; click a panel or use Enter on VIEW ALL; F5 clears logs after confirmation.");
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (wParam == VK_RETURN && monix::ui::IsReferenceDashboardTheme(config_.themeMode) &&
      state_.coreMonitorMenuIndex == 0 && state_.dashboardActionFocus >= 0) {
    const int destination = monix::ui::CoreMonitorTheme::DashboardPageForFocus(
      state_.dashboardActionFocus);
    if (destination >= 0 && destination < monix::ui::CoreMonitorTheme::kMenuCount) {
      state_.coreMonitorMenuIndex = destination;
      state_.dashboardActionFocus = -1;
      state_.logState.scroll = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    return;
  }
  if (wParam == VK_F5 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
    const ULONGLONG now = GetTickCount64();
    if (state_.logClearConfirmationUntilMs < now) {
      state_.logClearConfirmationUntilMs = now + 5000;
      SetToast(L"Confirm clearing the log history: press F5 again within 5 seconds.");
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }
    state_.logClearConfirmationUntilMs = 0;
    if (state_.logState.demoMode) {
      state_.logState.demoEntries.clear();
    } else if (logManager_) {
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
    state_.logState.ClearPausedView();
    state_.logState.selectedEventId = 0;
    state_.logState.selectedEventIds.clear();
    state_.logState.pinnedEventIds.clear();
    state_.logState.scroll = 0;
    SetToast(L"Current session log cleared.");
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

void MonixApp::HandleKeyDownMessage(HWND hwnd, WPARAM wParam, LPARAM lParam) {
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
    if (wParam == VK_F5 && (lParam & (1LL << 30)) != 0) return;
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
