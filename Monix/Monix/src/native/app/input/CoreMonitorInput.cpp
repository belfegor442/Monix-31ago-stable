#include "MonixApp.hpp"
#include "settings/AdjustSetting.hpp"
#include "ui/CoreMonitorTheme.hpp"
#include "ui/Win98Theme.hpp"

#include <windowsx.h>

#include <algorithm>

using namespace monix;

namespace {

SettingId ToggleSettingForCategory(int category, int index, bool& found) {
  found = false;
  switch (category) {
    case 0: {
      static constexpr SettingId kToggles[] = {
        SettingId::AlwaysOnTop, SettingId::MinimizeToTray, SettingId::StartWithWindows,
        SettingId::StartMaximized, SettingId::SaveWindowPosition, SettingId::ShowFps,
        SettingId::VSyncEnabled
      };
      if (index < 7) { found = true; return kToggles[index]; }
      break;
    }
    case 1: {
      static constexpr SettingId kCrtToggles[] = {
        SettingId::CrtEnabled, SettingId::CrtBurnInEnabled, SettingId::BorderEnabled
      };
      static constexpr int kCrtRows[] = { 0, 13, 15 };
      for (int i = 0; i < 3; ++i) {
        if (index == kCrtRows[i]) { found = true; return kCrtToggles[i]; }
      }
      break;
    }
    case 2: {
      static constexpr SettingId kToggles[] = { SettingId::AnalyticsHistoryEnabled };
      if (index < 1) { found = true; return kToggles[index]; }
      break;
    }
    case 3: {
      static constexpr SettingId kToggles[] = {
        SettingId::LogMilliseconds, SettingId::LogJsonEnabled, SettingId::LogPlainEnabled,
        SettingId::LogDeduplicate, SettingId::PauseLiveLogs
      };
      if (index >= 1 && index <= 5) { found = true; return kToggles[index - 1]; }
      break;
    }
    case 4: {
      static constexpr SettingId kToggles[] = {
        SettingId::NotificationsEnabled, SettingId::SoundEnabled
      };
      static constexpr int kSecurityRows[] = { 4, 5 };
      for (int i = 0; i < 2; ++i) {
        if (index == kSecurityRows[i]) { found = true; return kToggles[i]; }
      }
      break;
    }
  }
  return SettingId::TelemetryIntervalMs;
}

SettingId AdjustSettingForCategory(int category, int row, bool& found) {
  found = false;
  switch (category) {
    case 0:
      if (row >= 7 && row <= 10) {
        static constexpr SettingId kAdjust[] = {
          SettingId::ThemeMode, SettingId::ProcessPriority,
          SettingId::FontScale, SettingId::WindowOpacity
        };
        found = true;
        return kAdjust[row - 7];
      }
      break;
    case 1:
      if (row >= 1 && row <= 12) {
        static constexpr SettingId kAdjust[] = {
          SettingId::CrtBrightness, SettingId::CrtContrast, SettingId::CrtSaturation,
          SettingId::CrtGamma, SettingId::CrtCurvatureStrength, SettingId::CrtScanlineIntensity,
          SettingId::CrtChromaticAberration, SettingId::CrtPhosphorGlow, SettingId::CrtVignetteStrength,
          SettingId::CrtSharpness, SettingId::CrtFlickerAmount, SettingId::CrtNoiseAmount,
        };
        if (row - 1 < 12) { found = true; return kAdjust[row - 1]; }
      } else if (row == 14) {
        found = true;
        return SettingId::CrtBurnInIntensity;
      }
      break;
    case 2:
      if (row >= 1 && row <= 4) {
        static constexpr SettingId kAdjust[] = {
          SettingId::HistoryCapacity, SettingId::TelemetryIntervalMs,
          SettingId::FrameIntervalMs, SettingId::FrameTargetFps
        };
        found = true;
        return kAdjust[row - 1];
      }
      break;
    case 3:
      if (row == 0) {
        found = true;
        return SettingId::LogLevel;
      }
      if (row >= 6 && row <= 8) {
        static constexpr SettingId kAdjust[] = {
          SettingId::LogVisibleLines, SettingId::LogFlushIntervalMs,
          SettingId::LogRetentionDays
        };
        found = true;
        return kAdjust[row - 6];
      }
      break;
  }
  return SettingId::TelemetryIntervalMs;
}

}  // namespace

void MonixApp::HandleScramButtonClick(HWND hwnd, int scramBtn) {
  if (scramBtn >= 0) {
    state_.pressedButton = 200 + scramBtn;
    SetCapture(hwnd);
    InvalidateRect(hwnd, nullptr, FALSE);
  }
  if (scramBtn == 0) {
    state_.scramState.headline = L"SCRAM TEST PASSED";
    state_.scramState.insight = L"Emergency mechanism tested successfully";
    PushLog(L"SCRAM", L"INFO", L"SCRAM TEST executed \u2014 all systems nominal.", ColorRole::Scram, L"scram", L"test", L"action=test");
    SetToast(L"SCRAM TEST: All systems nominal");
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  } else if (scramBtn == 1) {
    state_.scramState.headline = L"SCRAM REAL ACTIVATED";
    state_.scramState.insight = L"Emergency mechanism armed for real execution";
    PushLog(L"SCRAM", L"WARNING", L"SCRAM REAL armed \u2014 emergency triage active.", ColorRole::Scram, L"scram", L"real", L"action=real");
    SetToast(L"SCRAM REAL: Emergency triage activated");
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
}

bool MonixApp::HandleWin98TaskClick(HWND hwnd, const RECT& client, POINT wndPt) {
  auto taskHit = monix::ui::Win98Theme::HitTestTaskRow(client, wndPt);
  if (taskHit.hit) {
    std::vector<ProcessInfo> procs = state_.snapshot.processes;
    std::sort(procs.begin(), procs.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
      if (a.cpuPct != b.cpuPct) return a.cpuPct > b.cpuPct;
      return a.ramBytes > b.ramBytes;
    });
    int rowIdx = state_.taskScroll + taskHit.index;
    if (rowIdx >= 0 && rowIdx < static_cast<int>(procs.size())) {
      state_.selectedTaskPid = procs[rowIdx].pid;
      state_.selectedTaskIndex = rowIdx;
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }

  int toolbarBtn = monix::ui::Win98Theme::HitTestTaskToolbar(client, wndPt, win98Fonts_.smallFont);
  if (toolbarBtn >= 0) {
    state_.pressedButton = 100 + toolbarBtn;
    SetCapture(hwnd);
    InvalidateRect(hwnd, nullptr, FALSE);
    auto findSelected = [&]() -> const ProcessInfo* {
      if (state_.selectedTaskPid != 0) {
        for (const auto& p : state_.snapshot.processes) {
          if (p.pid == state_.selectedTaskPid) return &p;
        }
      }
      return nullptr;
    };
    if (toolbarBtn == 0 || toolbarBtn == 1) {
      const ProcessInfo* proc = findSelected();
      if (proc) {
        TerminateProcessById(proc->pid);
        SetToast(L"Ended: " + proc->name + L" (PID: " + std::to_wstring(proc->pid) + L")");
      } else {
        SetToast(L"No task selected");
      }
    } else if (toolbarBtn == 2) {
      SetToast(L"Priority: Use +/- keys on selected process");
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }

  int taskScrollDir = monix::ui::Win98Theme::HitTestTaskScrollbar(client, wndPt);
  if (taskScrollDir != 0) {
    const int maxScroll = (std::max)(0, static_cast<int>(state_.snapshot.processes.size()) - 49);
    state_.taskScroll = std::clamp(state_.taskScroll + taskScrollDir, 0, maxScroll);
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  return false;
}

bool MonixApp::HandleWin98SettingsClick(HWND hwnd, const RECT& client, POINT wndPt) {
  int settingsCat = 0;
  if (monix::ui::Win98Theme::HitTestSettingsCategories(client, wndPt, settingsCat)) {
    state_.settingsCategory = settingsCat;
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  int adjRow = -1, adjDir = 0;
  if (monix::ui::Win98Theme::HitTestSettingsAdjust(client, wndPt, adjRow, adjDir) && adjRow >= 0 && adjDir != 0) {
    bool found = false;
    const SettingId sid = AdjustSettingForCategory(state_.settingsCategory, adjRow, found);
    if (found) {
      CommitSettingMutation(AdjustSetting(sid, adjDir));
      SetToast(L"Setting adjusted");
      InvalidateRect(hwnd, nullptr, FALSE);
      return true;
    }
  }
  int toggleIdx = -1;
  if (monix::ui::Win98Theme::HitTestSettingsToggle(client, wndPt, toggleIdx) && toggleIdx >= 0) {
    bool found = false;
    const SettingId sid = ToggleSettingForCategory(state_.settingsCategory, toggleIdx, found);
    if (found) {
      CommitSettingMutation(AdjustSetting(sid, 1));
      SetToast(L"Setting toggled");
      InvalidateRect(hwnd, nullptr, FALSE);
      return true;
    }
  }
  return false;
}

bool MonixApp::HandleWin98ThemeClick(HWND hwnd, const RECT& client, POINT wndPt) {
  const int titleBtn = monix::ui::Win98Theme::HitTestTitleButtons(client, wndPt);
  if (titleBtn >= 0) {
    state_.pressedButton = 300 + titleBtn;
    SetCapture(hwnd);
    if (titleBtn == 0) {
      ShowWindow(hwnd, SW_MINIMIZE);
    } else if (titleBtn == 1) {
      ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
    } else {
      PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  int tabIndex = 0;
  if (monix::ui::Win98Theme::HitTestTabs(client, wndPt, tabIndex)) {
    state_.coreMonitorMenuIndex = tabIndex;
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  {
    const auto canvas = monix::ui::Win98Theme::MakeCanvas(client, win98Fonts_, win98Assets_);
    int menuIndex = -1;
    if (monix::ui::Win98Theme::HitTestMenuBar(canvas, wndPt, menuIndex) && menuIndex == 3) {
      BeginUpdateCheck(true);
      InvalidateRect(hwnd, nullptr, FALSE);
      return true;
    }
  }
  if (state_.coreMonitorMenuIndex == 1) {
    if (HandleWin98TaskClick(hwnd, client, wndPt)) {
      return true;
    }
  }
  if (state_.coreMonitorMenuIndex == 2) {
    const int scramBtn = monix::ui::Win98Theme::HitTestScramButton(client, wndPt);
    if (scramBtn >= 0) {
      HandleScramButtonClick(hwnd, scramBtn);
      if (scramBtn <= 1) {
        return true;
      }
    }
  }
  if (state_.coreMonitorMenuIndex == 0) {
    const int logTool = monix::ui::Win98Theme::HitTestLogToolbar(client, wndPt, win98Fonts_.smallFont);
    if (logTool >= 0) {
      state_.pressedButton = logTool;
      SetCapture(hwnd);
      ApplyLogToolbarAction(logTool <= 5 ? logTool : 1);
      InvalidateRect(hwnd, nullptr, FALSE);
      return true;
    }
    const int logFilter = monix::ui::Win98Theme::HitTestLogFilters(client, wndPt, win98Fonts_.smallFont);
    if (logFilter >= 0) {
      static constexpr LogFilter kWin98LogFilterMap[5] = {
        LogFilter::All, LogFilter::Info, LogFilter::Warn, LogFilter::Err, LogFilter::Crit
      };
      state_.logState.activeFilter = kWin98LogFilterMap[logFilter];
      state_.logState.scroll = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
      return true;
    }
    const int scrollDir = monix::ui::Win98Theme::HitTestLogScrollbar(client, wndPt);
    if (scrollDir != 0) {
      state_.logState.scroll = std::clamp(state_.logState.scroll + scrollDir, 0, (std::max)(0, CountFilteredLogs() - 43));
      InvalidateRect(hwnd, nullptr, FALSE);
      return true;
    }
  }
  if (state_.coreMonitorMenuIndex == 4) {
    if (HandleWin98SettingsClick(hwnd, client, wndPt)) {
      return true;
    }
  }
  return false;
}

void MonixApp::HandleCoreMonitorClick(HWND hwnd, const RECT& client, POINT wndPt) {
  if (config_.themeMode == monix::ui::kWin98ThemeMode) {
    HandleWin98ThemeClick(hwnd, client, wndPt);
    return;
  }

  if (config_.themeMode != monix::ui::kWin98ThemeMode) {
    int direction = 0;
    if (monix::ui::CoreMonitorTheme::HitTestThemeControl(client, wndPt, direction)) {
      CommitSettingMutation(AdjustSetting(SettingId::ThemeMode, direction));
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }

    int menuIndex = 0;
    if (monix::ui::CoreMonitorTheme::HitTestMenu(client, wndPt, menuIndex)) {
      state_.coreMonitorMenuIndex = menuIndex;
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }
  }

  InvalidateRect(hwnd, nullptr, FALSE);
  return;
}

void MonixApp::HandleCoreMonitorWheel(HWND hwnd, WPARAM wParam) {
  const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
  const int step = delta > 0 ? -3 : 3;
  const bool win98 = config_.themeMode == monix::ui::kWin98ThemeMode;
  const int logIndex = win98 ? 0 : 1;
  const int taskIndex = win98 ? 1 : 2;
  if (state_.coreMonitorMenuIndex == logIndex) {
    const int visibleLines = win98 ? 43 : 24;
    const int maxLogScroll = (std::max)(0, CountFilteredLogs() - visibleLines);
    state_.logState.scroll = std::clamp(state_.logState.scroll + step, 0, maxLogScroll);
  } else if (state_.coreMonitorMenuIndex == taskIndex) {
    const int visibleRows = win98 ? 49 : 18;
    const int maxScroll = (std::max)(0, static_cast<int>(state_.snapshot.processes.size()) - visibleRows);
    state_.taskScroll = std::clamp(state_.taskScroll + step, 0, maxScroll);
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return;
}
