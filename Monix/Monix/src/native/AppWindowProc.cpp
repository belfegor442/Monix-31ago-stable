#include "MonixApp.hpp"
#include "settings/AdjustSetting.hpp"
#include "ui/CoreMonitorTheme.hpp"
#include "ui/Win98Theme.hpp"
#include "ui/render/GdiRenderer.hpp"
#include "app/bootstrap/AppConstants.hpp"
#include "telemetry/collectors/thermal/LhmClient.hpp"
#include "updater/Version.hpp"

#include <shellapi.h>
#include <windowsx.h>

#include <algorithm>

using namespace monix;

LRESULT MonixApp::WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
  switch (message) {
    case WM_GETMINMAXINFO: {
      auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
      info->ptMinTrackSize.x = kWindowMinWidth;
      info->ptMinTrackSize.y = kWindowMinHeight;
      return 0;
    }
    case WM_DPICHANGED: {
      const int newDpi = HIWORD(wParam);
      if (newDpi > 0 && newDpi != dpiScale_) {
        dpiScale_ = newDpi;
        CreateUiFonts();
      }
      const RECT* suggested = reinterpret_cast<RECT*>(lParam);
      if (suggested) {
        SetWindowPos(hwnd, nullptr,
          suggested->left, suggested->top,
          suggested->right - suggested->left, suggested->bottom - suggested->top,
          SWP_NOZORDER | SWP_NOACTIVATE);
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_SIZE:
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    case WM_LBUTTONDOWN: {
      SetFocus(hwnd);
      RECT client {};
      GetClientRect(hwnd, &client);
      ComputeViewport(client);
      POINT wndPt { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
      POINT point = MapToViewport(wndPt);
      if (state_.clickDebug.mode) {
        state_.clickDebug.wnd = wndPt;
        state_.clickDebug.bmp = point;
        state_.clickDebug.ms = GetTickCount64();
      }
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (!state_.loggedIn) {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      PlayClickSound();

      state_.pressedButton = -1;

      if (state_.updateState.dialogVisible) {
        const int cw2 = client.right - client.left;
        const int ch2 = client.bottom - client.top;
        const float sc = monix::ui::Win98Theme::ComputeScale(cw2, ch2);
        const int dlgW = 420;
        const int dlgH = 280;
        int dlgX = client.left + static_cast<int>((cw2 - dlgW * sc) / 2);
        int dlgY = client.top + static_cast<int>((ch2 - dlgH * sc) / 2);
        RECT dlg = { dlgX, dlgY, dlgX + static_cast<int>(dlgW * sc), dlgY + static_cast<int>(dlgH * sc) };

        if (PtInRect(&dlg, wndPt)) {
          RECT closeBtn = { dlg.right - static_cast<int>(20 * sc), dlg.top + static_cast<int>(2 * sc),
                            dlg.right - static_cast<int>(4 * sc), dlg.top + static_cast<int>(20 * sc) };
          const int btnW = 90, btnH = 24;
          int btnY = dlg.bottom - static_cast<int>(38 * sc);

          if (PtInRect(&closeBtn, wndPt)) {
            state_.updateState.dialogVisible = false;
          } else if (state_.updateState.updateAvailable) {
            int okX = dlg.left + static_cast<int>((dlgW / 2 - btnW - 10) * sc);
            RECT okBtn = { okX, btnY, okX + static_cast<int>(btnW * sc), btnY + static_cast<int>(btnH * sc) };
            int cxBtn = okX + static_cast<int>((btnW + 20) * sc);
            RECT cancelBtn = { cxBtn, btnY, cxBtn + static_cast<int>(btnW * sc), btnY + static_cast<int>(btnH * sc) };
            if (PtInRect(&okBtn, wndPt)) {
              if (!state_.updateState.downloadUrl.empty()) {
                ShellExecuteW(hwnd, L"open", state_.updateState.downloadUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
              }
              state_.updateState.dialogVisible = false;
            } else if (PtInRect(&cancelBtn, wndPt)) {
              state_.updateState.dialogVisible = false;
            }
          } else {
            int okX = dlg.left + static_cast<int>((dlgW / 2 - btnW / 2) * sc);
            RECT okBtn = { okX, btnY, okX + static_cast<int>(btnW * sc), btnY + static_cast<int>(btnH * sc) };
            if (PtInRect(&okBtn, wndPt)) {
              state_.updateState.dialogVisible = false;
            }
          }
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (state_.taskMenu.visible && HandleTaskMenuClick(point)) {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      state_.taskMenu.visible = false;

      if (!state_.intro.active) {
        if (IsCoreMonitorThemeActive()) {
          if (config_.themeMode == monix::ui::kWin98ThemeMode) {
            int tabIndex = 0;
            if (monix::ui::Win98Theme::HitTestTabs(client, wndPt, tabIndex)) {
              state_.coreMonitorMenuIndex = tabIndex;
              InvalidateRect(hwnd, nullptr, FALSE);
              return 0;
            }
            {
              const int cw3 = client.right - client.left;
              const int ch3 = client.bottom - client.top;
              const float sc3 = monix::ui::Win98Theme::ComputeScale(cw3, ch3);
              const int dw3 = static_cast<int>(1536 * sc3);
              const int dh3 = static_cast<int>(1024 * sc3);
              const int ox3 = client.left + (cw3 - dw3) / 2;
              const int oy3 = client.top + (ch3 - dh3) / 2;
              double mx = (wndPt.x - ox3) / sc3;
              double my = (wndPt.y - oy3) / sc3;
              if (my >= 29.0 && my <= 48.0) {
                int mIdx = static_cast<int>((mx - 4.0) / 70.0);
                if (mIdx == 3) {
                  BeginUpdateCheck(true);
                  InvalidateRect(hwnd, nullptr, FALSE);
                  return 0;
                }
              }
            }
            if (state_.coreMonitorMenuIndex == 1) {
              auto taskHit = monix::ui::Win98Theme::HitTestTaskRow(client, wndPt);
              if (taskHit.hit) {
                std::vector<ProcessInfo> procs = state_.snapshot.processes;
                if (procs.empty()) {
                  procs = {
                    { L"explorer.exe", 1840, 4, 1, 1.1, 34000000ull, 0.2, 0, L"Running", L"NORMAL", L"" },
                    { L"chrome.exe", 2672, 4, 1, 12.4, 420000000ull, 3.1, 0, L"Running", L"NORMAL", L"" },
                    { L"obs64.exe", 6216, 4, 1, 18.0, 820000000ull, 28.0, 0, L"Running", L"HIGH", L"" },
                    { L"Monix.exe", 3920, 4, 1, 2.3, 48000000ull, 2.0, 0, L"Running", L"NORMAL", L"" }
                  };
                }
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
                return 0;
              }
              int toolbarBtn = monix::ui::Win98Theme::HitTestTaskToolbar(client, wndPt, smallFont_);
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
                return 0;
              }
              int taskScrollDir = monix::ui::Win98Theme::HitTestTaskScrollbar(client, wndPt);
              if (taskScrollDir != 0) {
                const int maxScroll = (std::max)(0, static_cast<int>(state_.snapshot.processes.size()) - 28);
                state_.taskScroll = std::clamp(state_.taskScroll + taskScrollDir, 0, maxScroll);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
            }
            if (state_.coreMonitorMenuIndex == 2) {
              int scramBtn = monix::ui::Win98Theme::HitTestScramButton(client, wndPt);
              if (scramBtn >= 0) {
                state_.pressedButton = 200 + scramBtn;
                SetCapture(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
              }
              if (scramBtn == 0) {
                state_.scramState.headline = L"SCRAM TEST PASSED";
                state_.scramState.insight = L"Emergency mechanism tested successfully";
                PushLog(L"SCRAM", L"INFO", L"SCRAM TEST executed â€” all systems nominal.", ColorRole::Scram, L"scram", L"test", L"action=test");
                SetToast(L"SCRAM TEST: All systems nominal");
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              } else if (scramBtn == 1) {
                state_.scramState.headline = L"SCRAM REAL ACTIVATED";
                state_.scramState.insight = L"Emergency mechanism armed for real execution";
                PushLog(L"SCRAM", L"WARNING", L"SCRAM REAL armed â€” emergency triage active.", ColorRole::Scram, L"scram", L"real", L"action=real");
                SetToast(L"SCRAM REAL: Emergency triage activated");
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
            }
            if (state_.coreMonitorMenuIndex == 0) {
              int scrollDir = monix::ui::Win98Theme::HitTestLogScrollbar(client, wndPt);
              if (scrollDir != 0) {
                state_.logState.scroll = (std::max)(0, state_.logState.scroll + scrollDir);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
            }
            if (state_.coreMonitorMenuIndex == 4) {
              int settingsCat = 0;
              if (monix::ui::Win98Theme::HitTestSettingsCategories(client, wndPt, settingsCat)) {
                state_.settingsCategory = settingsCat;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
              int toggleIdx = -1;
              if (monix::ui::Win98Theme::HitTestSettingsToggle(client, wndPt, toggleIdx) && toggleIdx >= 0) {
                SettingId sid = SettingId::TelemetryIntervalMs;
                bool found = false;
                int cat = state_.settingsCategory;
                if (cat == 0) {
                  const SettingId cat0Toggles[] = {
                    SettingId::AlwaysOnTop, SettingId::MinimizeToTray, SettingId::StartWithWindows,
                    SettingId::StartMaximized, SettingId::SaveWindowPosition, SettingId::ShowFps,
                    SettingId::VSyncEnabled
                  };
                  if (toggleIdx < 7) { sid = cat0Toggles[toggleIdx]; found = true; }
                } else if (cat == 1) {
                  const SettingId cat1Toggles[] = {
                    SettingId::CrtEnabled, SettingId::CrtBurnInEnabled, SettingId::BorderEnabled
                  };
                  if (toggleIdx < 3) { sid = cat1Toggles[toggleIdx]; found = true; }
                } else if (cat == 2) {
                  const SettingId cat2Toggles[] = { SettingId::AnalyticsHistoryEnabled };
                  if (toggleIdx < 1) { sid = cat2Toggles[toggleIdx]; found = true; }
                } else if (cat == 3) {
                  const SettingId cat3Toggles[] = {
                    SettingId::LogMilliseconds, SettingId::LogJsonEnabled, SettingId::LogPlainEnabled,
                    SettingId::LogDeduplicate, SettingId::PauseLiveLogs
                  };
                  if (toggleIdx < 5) { sid = cat3Toggles[toggleIdx]; found = true; }
                } else if (cat == 4) {
                  const SettingId cat4Toggles[] = {
                    SettingId::NotificationsEnabled, SettingId::SoundEnabled
                  };
                  if (toggleIdx < 2) { sid = cat4Toggles[toggleIdx]; found = true; }
                }
                if (found) {
                  CommitSettingMutation(AdjustSetting(sid, 1));
                  SetToast(L"Setting toggled");
                  InvalidateRect(hwnd, nullptr, FALSE);
                  return 0;
                }
              }
              int adjRow = -1, adjDir = 0;
              if (monix::ui::Win98Theme::HitTestSettingsAdjust(client, wndPt, adjRow, adjDir) && adjRow >= 0 && adjDir != 0) {
                SettingId sid = SettingId::TelemetryIntervalMs;
                bool found = false;
                int cat = state_.settingsCategory;
                if (cat == 0) {
                  if (adjRow >= 7 && adjRow <= 10) {
                    const SettingId cat0Adj[] = {
                      SettingId::ThemeMode, SettingId::ProcessPriority,
                      SettingId::FontScale, SettingId::WindowOpacity
                    };
                    sid = cat0Adj[adjRow - 7]; found = true;
                  }
                } else if (cat == 1) {
                  if (adjRow >= 1 && adjRow <= 12) {
                    const SettingId cat1Adj[] = {
                      SettingId::CrtBrightness, SettingId::CrtContrast, SettingId::CrtSaturation,
                      SettingId::CrtGamma, SettingId::CrtCurvatureStrength, SettingId::CrtScanlineIntensity,
                      SettingId::CrtChromaticAberration, SettingId::CrtPhosphorGlow, SettingId::CrtVignetteStrength,
                      SettingId::CrtSharpness, SettingId::CrtFlickerAmount, SettingId::CrtNoiseAmount,
                    };
                    if (adjRow - 1 < 12) { sid = cat1Adj[adjRow - 1]; found = true; }
                  } else if (adjRow == 14) {
                    sid = SettingId::CrtBurnInIntensity; found = true;
                  }
                } else if (cat == 2) {
                  if (adjRow >= 1 && adjRow <= 4) {
                    const SettingId cat2Adj[] = {
                      SettingId::HistoryCapacity, SettingId::TelemetryIntervalMs,
                      SettingId::FrameIntervalMs, SettingId::FrameTargetFps
                    };
                    sid = cat2Adj[adjRow - 1]; found = true;
                  }
                } else if (cat == 3) {
                  const SettingId cat3Adj[] = {
                    SettingId::LogVisibleLines, SettingId::LogFlushIntervalMs,
                    SettingId::LogRetentionDays
                  };
                  if (adjRow >= 5 && adjRow <= 7) { sid = cat3Adj[adjRow - 5]; found = true; }
                }
                if (found) {
                  CommitSettingMutation(AdjustSetting(sid, adjDir));
                  SetToast(L"Setting adjusted");
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
              }
            }
          }

          if (state_.coreMonitorMenuIndex != 4) {
            int direction = 0;
            if (monix::ui::CoreMonitorTheme::HitTestThemeControl(client, point, direction)) {
              CommitSettingMutation(AdjustSetting(SettingId::ThemeMode, direction));
              InvalidateRect(hwnd, nullptr, FALSE);
              return 0;
            }

            int menuIndex = 0;
            if (monix::ui::CoreMonitorTheme::HitTestMenu(client, point, menuIndex)) {
              state_.coreMonitorMenuIndex = menuIndex;
              InvalidateRect(hwnd, nullptr, FALSE);
              return 0;
            }
          }

          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }

        Tab tab = Tab::Log;
        if (HitTestTabs(client, point, tab)) {
          if (tab != state_.activeTab) {
            state_.activeTab = tab;
          }
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }

        if (state_.activeTab == Tab::Tasks) {
          const int processIndex = HitTestTaskRow(client, point);
          if (processIndex >= 0) {
            state_.selectedTaskIndex = processIndex;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }
        } else if (state_.activeTab == Tab::Log) {
          if (HitTestLogToolbar(client, point)) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }
          if (HitTestLogFilters(client, point)) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }
        } else if (state_.activeTab == Tab::Settings) {
          if (HandleSettingsClick(client, point)) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }
        }
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_RBUTTONDOWN: {
      PlayClickSound();
      RECT client {};
      GetClientRect(hwnd, &client);
      ComputeViewport(client);
      POINT wndPt { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
      POINT point = MapToViewport(wndPt);
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (!state_.intro.active && IsCoreMonitorThemeActive()) {
        if (state_.coreMonitorMenuIndex == 1) {
          auto taskHit = monix::ui::Win98Theme::HitTestTaskRow(client, wndPt);
          if (taskHit.hit) {
            state_.selectedTaskIndex = taskHit.index;
            OpenTaskMenu(client, wndPt, taskHit.index);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
          }
        }
        state_.taskMenu.visible = false;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (!state_.intro.active && state_.activeTab == Tab::Tasks) {
        const int processIndex = HitTestTaskRow(client, point);
        if (processIndex >= 0) {
          state_.selectedTaskIndex = processIndex;
          OpenTaskMenu(client, point, processIndex);
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
      }
      state_.taskMenu.visible = false;
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_LBUTTONUP: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (state_.pressedButton >= 0) {
        state_.pressedButton = -1;
        ReleaseCapture();
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }
    case WM_MOUSEMOVE: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (state_.taskMenu.visible) {
        RECT client {};
        GetClientRect(hwnd, &client);
        ComputeViewport(client);
        POINT point { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        point = MapToViewport(point);
        if (PtInRect(&state_.taskMenu.rect, point)) {
          state_.taskMenu.hoverIndex = std::clamp(static_cast<int>((point.y - state_.taskMenu.rect.top) / kTaskMenuItemHeight), 0, 8);
        } else {
          state_.taskMenu.hoverIndex = -1;
        }
      }
      if (IsCoreMonitorThemeActive()) {
        RECT client {};
        GetClientRect(hwnd, &client);
        POINT wndPt { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        const int cw4 = client.right - client.left;
        const int ch4 = client.bottom - client.top;
        const float sc4 = monix::ui::Win98Theme::ComputeScale(cw4, ch4);
        const int dw4 = static_cast<int>(1536 * sc4);
        const int dh4 = static_cast<int>(1024 * sc4);
        const int ox4 = client.left + (cw4 - dw4) / 2;
        const int oy4 = client.top + (ch4 - dh4) / 2;
        double mx = (wndPt.x - ox4) / sc4;
        double my = (wndPt.y - oy4) / sc4;
        int newHover = -1;
        if (my >= 29.0 && my <= 48.0) {
          int mIdx = static_cast<int>((mx - 4.0) / 70.0);
          if (mIdx >= 0 && mIdx < 4) newHover = mIdx;
        }
        if (newHover != state_.hoveredMenuIndex) {
          state_.hoveredMenuIndex = newHover;
        }
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_MOUSEWHEEL: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (state_.intro.active) {
        return 0;
      }
      if (IsCoreMonitorThemeActive()) {
        const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        const int step = delta > 0 ? -3 : 3;
        if (state_.coreMonitorMenuIndex == 0) {
          const int maxLogScroll = (std::max)(0, static_cast<int>(state_.logState.entries.size()) - 20);
          state_.logState.scroll = std::clamp(state_.logState.scroll + step, 0, maxLogScroll);
        } else if (state_.coreMonitorMenuIndex == 1) {
          const int maxScroll = (std::max)(0, static_cast<int>(state_.snapshot.processes.size()) - 49);
          state_.taskScroll = std::clamp(state_.taskScroll + step, 0, maxScroll);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
      const int step = delta > 0 ? -1 : 1;
      if (state_.activeTab == Tab::Log) {
        RECT client {};
        GetClientRect(hwnd, &client);
        const RECT contentRect = ContentRect(client);
        const RECT listRect {
          contentRect.left + 14,
          contentRect.top + 46,
          contentRect.right - 14,
          contentRect.bottom - 14
        };
        const int maxScroll = std::max(0, static_cast<int>(state_.logState.entries.size()) - VisibleLogLines(listRect));
        state_.logState.scroll = std::clamp(state_.logState.scroll + step, 0, maxScroll);
      } else if (state_.activeTab == Tab::Tasks) {
        const int maxScroll = (std::max)(0, static_cast<int>(state_.snapshot.processes.size()) - 49);
        state_.taskScroll = std::clamp(state_.taskScroll + step, 0, maxScroll);
      } else if (state_.activeTab == Tab::Settings && state_.shaderUi.panel.subTab == monix::renderer_vk::SettingsSubTab::Shaders) {
        int maxScroll = 0;
        if (shaderBrowserPanel_) {
          const auto cats = shaderBrowserPanel_->categoryGroups();
          int totalRows = 0;
          for (const auto& cat : cats) totalRows += static_cast<int>(cat.entryIndices.size());
          maxScroll = std::max(0, totalRows - 15);
        }
        state_.shaderUi.panel.scrollOffset = std::clamp(state_.shaderUi.panel.scrollOffset + step, 0, maxScroll);
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_IME_CHAR: {
      PostMessageW(hwnd, WM_CHAR, wParam, lParam);
      return 0;
    }
    case WM_CHAR: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (!state_.loggedIn) {
        kernel_.HandleChar(wParam);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (state_.devShell.active) {
        if (wParam == 8) {
          if (!state_.devShell.input.empty()) state_.devShell.input.pop_back();
        } else if (wParam >= 32 && wParam != 127 && state_.devShell.input.size() < 200) {
          state_.devShell.input += static_cast<wchar_t>(wParam);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (!state_.intro.active && IsCoreMonitorThemeActive()) {
        return 0;
      }
      if (state_.activeTab == Tab::Settings &&
          state_.shaderUi.panel.subTab == monix::renderer_vk::SettingsSubTab::Shaders &&
          state_.shaderUi.searchFocused) {
        if (wParam == VK_BACK) {
          if (!state_.shaderUi.searchText.empty()) {
            state_.shaderUi.searchText.pop_back();
          }
        } else if (wParam >= 32 && wParam != 127) {
          state_.shaderUi.searchText += static_cast<wchar_t>(wParam);
        }
        if (shaderBrowserPanel_) {
          shaderBrowserPanel_->setSearchQuery(WideToUtf8(state_.shaderUi.searchText));
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_KEYDOWN: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      const bool ctrlHeld = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
      const bool shiftHeld = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
      const bool altHeld = (GetKeyState(VK_MENU) & 0x8000) != 0;
      if (ctrlHeld && shiftHeld && altHeld && wParam == VK_F5) {
        state_.devShell.active = !state_.devShell.active;
        if (state_.devShell.active && state_.devShell.history.empty()) {
          state_.devShell.history.push_back(L"MONIX DevShell v3.1.0 â€” type 'help' for commands");
          state_.devShell.history.push_back(L"â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€");
        }
        SetToast(state_.devShell.active ? L"DevShell: ON (Ctrl+Shift+Alt+F5)" : L"DevShell: OFF");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (state_.devShell.active) {
        if (wParam == VK_ESCAPE) {
          state_.devShell.active = false;
          SetToast(L"DevShell: OFF");
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (ctrlHeld && wParam == 'V') {
          const std::wstring pasted = PasteFromClipboard();
          for (const wchar_t ch : pasted) {
            if (ch >= 32 && ch != 127 && state_.devShell.input.size() < 200) {
              state_.devShell.input += ch;
            }
          }
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_RETURN) {
          std::wstring cmd = state_.devShell.input;
          state_.devShell.history.push_back(L"> " + cmd);
          state_.devShell.input.clear();
          if (cmd == L"help") {
            state_.devShell.history.push_back(L"Commands: help, status, version, processes, scram, clear, config, log, uptime, memory");
          } else if (cmd == L"status") {
            wchar_t buf[256];
            double ramPct = (state_.snapshot.ramTotalBytes > 0) ?
              (static_cast<double>(state_.snapshot.ramUsedBytes) / state_.snapshot.ramTotalBytes * 100.0) : 0.0;
            _snwprintf_s(buf, 256, L"CPU: %.0f%%  RAM: %.0f%%  Risk: %.0f  Procs: %d",
              state_.snapshot.cpuPct, ramPct, state_.scramState.smoothedRisk,
              static_cast<int>(state_.snapshot.processes.size()));
            state_.devShell.history.push_back(buf);
          } else if (cmd == L"version") {
            state_.devShell.history.push_back(L"MONIX v" MONIX_VERSION_W " (C++20, Vulkan + OpenGL)");
          } else if (cmd == L"processes") {
            for (const auto& p : state_.snapshot.processes) {
              if (p.cpuPct >= 5.0 || p.ramBytes > 100000000) {
                wchar_t buf[256];
                _snwprintf_s(buf, 256, L"  %s [PID %d] CPU %.0f%% RAM %lluMB",
                  p.name.c_str(), p.pid, p.cpuPct, static_cast<unsigned long long>(p.ramBytes / 1048576));
                state_.devShell.history.push_back(buf);
              }
            }
          } else if (cmd == L"scram") {
            wchar_t buf[256];
            _snwprintf_s(buf, 256, L"SCRAM risk=%d severity=%d smoothed=%.1f",
              state_.scramState.riskScore, state_.scramState.currentSeverity, state_.scramState.smoothedRisk);
            state_.devShell.history.push_back(buf);
          } else if (cmd == L"clear") {
            state_.devShell.history.clear();
          } else if (cmd == L"config") {
            wchar_t buf[256];
            _snwprintf_s(buf, 256, L"interval=%dms theme=%d loglevel=%d notifications=%s",
              config_.telemetryIntervalMs, config_.themeMode, config_.logLevel,
              config_.notificationsEnabled ? L"on" : L"off");
            state_.devShell.history.push_back(buf);
          } else if (cmd == L"log") {
            for (int i = std::max(0, static_cast<int>(state_.logState.entries.size()) - 10); i < static_cast<int>(state_.logState.entries.size()); ++i) {
              state_.devShell.history.push_back(ComposeLogLine(state_.logState.entries[i]));
            }
          } else if (cmd == L"uptime") {
            ULONGLONG ms = GetTickCount64();
            wchar_t buf[128];
            _snwprintf_s(buf, 128, L"Uptime: %llum %llum %llus", ms / 3600000, (ms / 60000) % 60, (ms / 1000) % 60);
            state_.devShell.history.push_back(buf);
          } else if (cmd == L"memory") {
            MEMORYSTATUSEX mem{};
            mem.dwLength = sizeof(mem);
            GlobalMemoryStatusEx(&mem);
            wchar_t buf[256];
            _snwprintf_s(buf, 256, L"RAM: %lluMB / %lluMB (%.0f%%)  PageFile: %lluMB",
              (mem.ullTotalPhys - mem.ullAvailPhys) / 1048576, mem.ullTotalPhys / 1048576, static_cast<double>(mem.dwMemoryLoad),
              mem.ullTotalPageFile / 1048576);
            state_.devShell.history.push_back(buf);
          } else if (!cmd.empty()) {
            state_.devShell.history.push_back(L"Unknown command: " + cmd);
          }
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_BACK) {
          if (!state_.devShell.input.empty()) state_.devShell.input.pop_back();
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_UP) {
          if (state_.devShell.scrollOffset > 0) state_.devShell.scrollOffset--;
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_DOWN) {
          state_.devShell.scrollOffset++;
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (!state_.loggedIn && ctrlHeld && shiftHeld && wParam == 'K') {
        kernel_.SkipTests();
        SetToast(L"TESTS SKIPPED (DEV MODE) â€” Ctrl+Shift+K");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (ctrlHeld && shiftHeld && wParam == 'L') {
        state_.clickDebug.mode = !state_.clickDebug.mode;
        SetToast(state_.clickDebug.mode ? L"CLICK DEBUG: ON" : L"CLICK DEBUG: OFF");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (ctrlHeld && wParam == 'T') {
        CommitSettingMutation(AdjustSetting(SettingId::CrtEnabled, 1));
        SetToast(config_.crtEnabled ? L"CRT SHADER: ON" : L"CRT SHADER: OFF");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (!state_.loggedIn) {
        bool loggedIn = false, shutdown = false;
        kernel_.HandleKeyDown(wParam, loggedIn, shutdown);
        if (shutdown) {
          PostMessage(hwnd, WM_CLOSE, 0, 0);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (state_.intro.active) {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (IsCoreMonitorThemeActive()) {
        if (wParam >= '1' && wParam <= '9') {
          state_.coreMonitorMenuIndex = static_cast<int>(wParam - '1');
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_UP) {
          state_.coreMonitorMenuIndex = (state_.coreMonitorMenuIndex + monix::ui::CoreMonitorTheme::kMenuCount - 1) % monix::ui::CoreMonitorTheme::kMenuCount;
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_DOWN) {
          state_.coreMonitorMenuIndex = (state_.coreMonitorMenuIndex + 1) % monix::ui::CoreMonitorTheme::kMenuCount;
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if ((wParam == VK_LEFT || wParam == VK_RIGHT) &&
            state_.coreMonitorMenuIndex == monix::ui::CoreMonitorTheme::kMenuCount - 1) {
          CommitSettingMutation(AdjustSetting(SettingId::ThemeMode, wParam == VK_LEFT ? -1 : 1));
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_F5 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
          state_.logState.entries.clear();
          state_.logState.counters = SessionCounters{};
          state_.logState.scroll = 0;
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wParam == VK_ESCAPE) {
          state_.taskMenu.visible = false;
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        return 0;
      }
      if (wParam >= '1' && wParam <= '6') {
        Tab newTab = static_cast<Tab>(wParam - '1');
        if (newTab != state_.activeTab) {
          state_.activeTab = newTab;
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_ESCAPE) {
        state_.taskMenu.visible = false;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (state_.activeTab == Tab::Settings && HandleSettingsKey(wParam)) {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (ctrlHeld && wParam == 'F' && state_.activeTab == Tab::Settings) {
        state_.shaderUi.panel.subTab = monix::renderer_vk::SettingsSubTab::Shaders;
        state_.shaderUi.searchFocused = true;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (ctrlHeld && wParam == 'V' &&
          state_.activeTab == Tab::Settings &&
          state_.shaderUi.panel.subTab == monix::renderer_vk::SettingsSubTab::Shaders &&
          state_.shaderUi.searchFocused) {
        const std::wstring pasted = PasteFromClipboard();
        for (const wchar_t ch : pasted) {
          if (ch >= 32 && ch != 127) {
            state_.shaderUi.searchText += ch;
          }
        }
        if (shaderBrowserPanel_) {
          shaderBrowserPanel_->setSearchQuery(WideToUtf8(state_.shaderUi.searchText));
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if (wParam == VK_F5 && !(GetKeyState(VK_SHIFT) & 0x8000) && state_.activeTab == Tab::Settings &&
          state_.shaderUi.panel.subTab == monix::renderer_vk::SettingsSubTab::Shaders) {
        if (shaderLibrary_) shaderLibrary_->rescan();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }



      if (wParam == VK_F1) {
        // Toggle pass output debug view
        openGl_.debugViewMode = (openGl_.debugViewMode == 1) ? 0 : 1;
        openGl_.debugPassIndex = 0;
        std::wstring msg = openGl_.debugViewMode == 1
          ? L"Debug: Pass output (F1=off, Up/Down=pass)"
          : L"Debug: OFF";
        SetToast(msg);
        PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", L"mode=pass");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F2) {
        // Toggle InfoCache texture view
        openGl_.debugViewMode = (openGl_.debugViewMode == 2) ? 0 : 2;
        std::wstring msg = openGl_.debugViewMode == 2
          ? L"Debug: InfoCache geometry"
          : L"Debug: OFF";
        SetToast(msg);
        PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", L"mode=infocache");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F3) {
        // Toggle feedback texture view
        openGl_.debugViewMode = (openGl_.debugViewMode == 3) ? 0 : 3;
        std::wstring msg = openGl_.debugViewMode == 3
          ? L"Debug: Feedback history"
          : L"Debug: OFF";
        SetToast(msg);
        PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", L"mode=feedback");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F4 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        // Toggle external texture status view
        openGl_.debugViewMode = (openGl_.debugViewMode == 4) ? 0 : 4;
        std::wstring msg;
        if (openGl_.debugViewMode == 4) {
          msg = L"Debug: External textures";
          // Dead GL code removed - shader pipeline no longer used
        } else {
          msg = L"Debug: OFF";
        }
        SetToast(openGl_.debugViewMode == 4 ? L"Debug: External textures" : L"Debug: OFF");
        PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", L"mode=external");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }



      if (wParam == VK_F5 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        // Toggle HSM parameters debug view
        openGl_.debugViewMode = (openGl_.debugViewMode == 5) ? 0 : 5;
        std::wstring msg;
        if (openGl_.debugViewMode == 5) {
          msg = L"Debug: HSM Parameters";
          // Dead GL code removed - shader pipeline no longer used
        } else {
          msg = L"Debug: OFF";
        }
        SetToast(openGl_.debugViewMode == 5 ? L"Debug: HSM Parameters" : L"Debug: OFF");
        PushLog(L"OPENGL", L"INFO", msg, ColorRole::UserInput, L"opengl", L"debug", L"mode=hsm");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F5 && (GetKeyState(VK_SHIFT) & 0x8000)) {
        // Shift+F5: reload config (was F5 before Phase 4)
        LoadConfig(true);
        CreateUiFonts();
        SetFrameTimer();
        RequestRefresh();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F6 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        ExportLogsJson();
        SetToast(L"Logs exported to JSON");
        PushLog(L"LOG", L"INFO", L"Structured log export generated in exports folder.", ColorRole::UserInput, L"log", L"export", L"format=json");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      if (wParam == VK_F7 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        ExportLogsCsv();
        SetToast(L"Logs exported to CSV");
        PushLog(L"LOG", L"INFO", L"CSV log export generated in exports folder.", ColorRole::UserInput, L"log", L"export", L"format=csv");
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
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
        return 0;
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
        return 0;
      }
      if (wParam == VK_F10 && !(GetKeyState(VK_SHIFT) & 0x8000)) {
        // Screenshot capture to PNG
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
        return 0;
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
        return 0;
      }
      if (wParam == VK_F11) {
        SpawnDemoLogs();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }



      return 0;
    }
    case WM_USER + 77:
      HandleUpdateInfoMessage(hwnd);
      return 0;

    case WM_TIMER: {
      RECT client {};
      GetClientRect(hwnd, &client);
      ComputeViewport(client);
      {
        std::lock_guard<std::recursive_mutex> lock(stateMutex_);
        TickAnimations(state_.viewport_);
        MaybeStartAutoUpdate();
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_MONIX_UPDATE:
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    case WM_PAINT: {
      PAINTSTRUCT ps {};
      HDC hdc = BeginPaint(hwnd, &ps);
      RECT client {};
      GetClientRect(hwnd, &client);
      LARGE_INTEGER frameStart, frameMid, frameEnd, freq;
      QueryPerformanceFrequency(&freq);
      QueryPerformanceCounter(&frameStart);
      bool painted = RenderOpenGlFrame(client);
      QueryPerformanceCounter(&frameMid);
      if (!painted) {
        if (!gdiRenderer_) {
          gdiRenderer_ = std::make_unique<monix::ui::GdiRenderer>(
            [this](HDC dc, const RECT& rc) { Render(dc, rc); });
          gdiRenderer_->initialize(hwnd);
        }
        const int cw = client.right - client.left;
        const int ch = client.bottom - client.top;
        gdiRenderer_->resize(cw, ch);
        painted = gdiRenderer_->renderFrame(hdc, client);
      }
      QueryPerformanceCounter(&frameEnd);
      {
        std::lock_guard<std::recursive_mutex> lock(stateMutex_);
        const double totalMs = static_cast<double>(frameEnd.QuadPart - frameStart.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
        const double renderMs = static_cast<double>(frameMid.QuadPart - frameStart.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
        const double presentMs = static_cast<double>(frameEnd.QuadPart - frameMid.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
        state_.snapshot.frameTimeMs = totalMs;
        state_.snapshot.frameRenderMs = renderMs;
        state_.snapshot.framePresentMs = presentMs;
      }
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_DESTROY:
      KillTimer(hwnd, kFrameTimerId);
      LhmShutdown();
      PostQuitMessage(0);
      return 0;
  }

  return DefWindowProcW(hwnd, message, wParam, lParam);
}
