#include "MonixApp.hpp"
#include "settings/AdjustSetting.hpp"

#include <algorithm>

using namespace monix;

bool MonixApp::HandleDevHotkeys(HWND hwnd, WPARAM wParam, bool ctrlHeld, bool shiftHeld) {
  if (!state_.loggedIn && ctrlHeld && shiftHeld && wParam == 'K') {
    kernel_.SkipTests();
    SetToast(L"TESTS SKIPPED (DEV MODE) \u2014 Ctrl+Shift+K");
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (ctrlHeld && shiftHeld && wParam == 'L') {
    state_.clickDebug.mode = !state_.clickDebug.mode;
    SetToast(state_.clickDebug.mode ? L"CLICK DEBUG: ON" : L"CLICK DEBUG: OFF");
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (ctrlHeld && wParam == 'T') {
    CommitSettingMutation(AdjustSetting(SettingId::CrtEnabled, 1));
    SetToast(config_.crtEnabled ? L"CRT SHADER: ON" : L"CRT SHADER: OFF");
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  return false;
}

bool MonixApp::HandleFunctionHotkeys(HWND hwnd, WPARAM wParam) {
  struct DebugViewBinding {
    WPARAM key;
    int mode;
    bool shiftSensitive;
    const wchar_t* label;
    const wchar_t* metadata;
  };
  static const DebugViewBinding kDebugViews[] = {
    { VK_F1, 1, false, L"Debug: Pass output (F1=off, Up/Down=pass)", L"mode=pass" },
    { VK_F2, 2, false, L"Debug: InfoCache geometry", L"mode=infocache" },
    { VK_F3, 3, false, L"Debug: Feedback history", L"mode=feedback" },
    { VK_F4, 4, true,  L"Debug: External textures", L"mode=external" },
    { VK_F5, 5, true,  L"Debug: HSM Parameters", L"mode=hsm" },
  };
  for (const auto& view : kDebugViews) {
    if (wParam != view.key) continue;
    if (view.shiftSensitive && (GetKeyState(VK_SHIFT) & 0x8000)) continue;
    openGl_.debugViewMode = (openGl_.debugViewMode == view.mode) ? 0 : view.mode;
    if (view.mode == 1) {
      openGl_.debugPassIndex = 0;
    }
    const std::wstring msg = (openGl_.debugViewMode == view.mode) ? view.label : L"Debug: OFF";
    SetToast(msg);
    PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", view.metadata);
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }

  if (wParam == VK_F5 && (GetKeyState(VK_SHIFT) & 0x8000)) {
    LoadConfig(true);
    CreateUiFonts();
    SetFrameTimer();
    RequestRefresh();
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }

  if (wParam == VK_F6 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
    if (state_.logState.demoMode) {
      SetToast(L"Export blocked: DEMO records are synthetic and isolated");
      InvalidateRect(hwnd, nullptr, FALSE);
      return true;
    }
    ExportLogsJson();
    SetToast(L"Logs exported to JSON");
    PushLog(L"LOG", L"INFO", L"Structured log export generated in exports folder.", ColorRole::UserInput, L"log", L"export", L"format=json");
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }

  if (wParam == VK_F7 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
    if (state_.logState.demoMode) {
      SetToast(L"Export blocked: DEMO records are synthetic and isolated");
      InvalidateRect(hwnd, nullptr, FALSE);
      return true;
    }
    ExportLogsCsv();
    SetToast(L"Logs exported to CSV");
    PushLog(L"LOG", L"INFO", L"CSV log export generated in exports folder.", ColorRole::UserInput, L"log", L"export", L"format=csv");
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }

  if (wParam == VK_F8 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
    const auto candidate = std::max_element(state_.snapshot.processes.begin(), state_.snapshot.processes.end(), [](const ProcessInfo& left, const ProcessInfo& right) {
      const double leftScore = left.cpuPct * 2.0 + (left.ramBytes / 1048576.0) * 0.02 + left.gpuPct * 1.5;
      const double rightScore = right.cpuPct * 2.0 + (right.ramBytes / 1048576.0) * 0.02 + right.gpuPct * 1.5;
      return leftScore < rightScore;
    });
    if (candidate != state_.snapshot.processes.end()) {
      state_.scramState.trackedPid = candidate->pid;
      state_.activeTab = Tab::Scram;
      PushLog(L"SCRAM", L"INFO", L"Realtime triage pinned " + candidate->name + L" as the current risk focus.", ColorRole::Scram, L"scram", L"triage", L"action=autotrack pid=" + std::to_wstring(candidate->pid));
      SetToast(L"S.C.R.A.M triage pinned task");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }

  if (wParam == VK_F9 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
    SwitchFont(1);
    if (!paths_.fontList.empty() && state_.currentFontIndex >= 0 && state_.currentFontIndex < static_cast<int>(paths_.fontList.size())) {
      const auto& font = paths_.fontList[state_.currentFontIndex];
      PushLog(L"ENGINE", L"INFO", L"Font switched to " + font.displayName + L" (" + font.faceName + L").", ColorRole::UserInput, L"engine", L"font", L"name=" + font.displayName);
      SetToast(L"Font: " + font.displayName);
    } else {
      SetToast(L"No fonts available");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (wParam == VK_F10 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
    if (openGl_.vkAvailable && openGl_.vk.isInitialized()) {
      openGl_.screenshotRequested = true;
      RECT cr;
      GetClientRect(hwnd, &cr);
      openGl_.screenshotWidth = cr.right - cr.left;
      openGl_.screenshotHeight = cr.bottom - cr.top;
      SetToast(L"Screenshot requested (" + std::to_wstring(openGl_.screenshotWidth) + L"x" + std::to_wstring(openGl_.screenshotHeight) + L")");
      PushLog(L"OPENGL", L"INFO", L"Screenshot capture scheduled.", ColorRole::UserInput, L"opengl", L"screenshot", L"action=request");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (wParam == 'B' && (GetKeyState(VK_CONTROL) & 0x8000)) {
    if (!paths_.borderFiles.empty()) {
      currentBorderIndex_ = (currentBorderIndex_ + 1) % static_cast<int>(paths_.borderFiles.size());
      {
        std::unique_lock<std::shared_mutex> cfgLock(configMutex_);
        config_.borderImage = paths_.borderFiles[currentBorderIndex_].wstring();
      }
      std::wstring borderName = paths_.borderFiles[currentBorderIndex_].stem().wstring();
      PushLog(L"OPENGL", L"INFO", L"Border switched to " + borderName + L".", ColorRole::UserInput, L"opengl", L"border", L"name=" + borderName);
      SetToast(L"Border: " + borderName);
    } else {
      SetToast(L"No border images found");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (wParam == VK_F11) {
    SpawnDemoLogs();
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  return false;
}
