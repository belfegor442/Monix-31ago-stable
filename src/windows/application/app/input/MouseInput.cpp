#include "MonixApp.hpp"
#include "themes/Windows98/Win98Theme.hpp"

#include <windowsx.h>

#include <algorithm>

using namespace monix;

void MonixApp::HandleRightClick(HWND hwnd, LPARAM lParam) {
  PlayClickSound();
  RECT client {};
  GetClientRect(hwnd, &client);
  ComputeViewport(client);
  POINT wndPt { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  if (!state_.intro.active && IsCoreMonitorThemeActive()) {
    state_.taskMenu.visible = false;
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (!state_.intro.active && state_.activeTab == Tab::Tasks) {
    const int processIndex = HitTestTaskRow(client, wndPt);
    if (processIndex >= 0) {
      state_.selectedTaskIndex = processIndex;
      OpenTaskMenu(client, wndPt, processIndex);
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }
  }
  state_.taskMenu.visible = false;
  InvalidateRect(hwnd, nullptr, FALSE);
  return;
}

void MonixApp::HandleMouseWheel(HWND hwnd, WPARAM wParam) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  if (state_.intro.active) {
    return;
  }
  if (IsCoreMonitorThemeActive()) {
    HandleCoreMonitorWheel(hwnd, wParam);
    return;
  }
  HandleLegacyWheel(hwnd, wParam);
}

void MonixApp::HandleLegacyWheel(HWND hwnd, WPARAM wParam) {
  const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
  const int step = delta > 0 ? -1 : 1;
  RECT client {};
  GetClientRect(hwnd, &client);
  if (state_.activeTab == Tab::Log) {
    const RECT contentRect = ContentRect(client);
    const RECT listRect {
      contentRect.left + 14,
      contentRect.top + 140,
      contentRect.right - 328,
      contentRect.bottom - 14
    };
    const int maxScroll = std::max(0, CountFilteredLogs() - VisibleLogLines(listRect));
    state_.logState.scroll = std::clamp(state_.logState.scroll + step, 0, maxScroll);
  } else if (state_.activeTab == Tab::Tasks) {
    RECT tablePanel = ContentRect(client);
    tablePanel.right -= 380;
    RECT tableRect = ShrinkRect(tablePanel, 14);
    tableRect.top += 34;
    const int maxScroll = (std::max)(0, static_cast<int>(state_.snapshot.processes.size()) - VisibleTaskRows(tableRect));
    state_.taskScroll = std::clamp(state_.taskScroll + step, 0, maxScroll);
  } else if (state_.activeTab == Tab::Settings && state_.shaderUi.panel.subTab == monix::renderer_vk::SettingsSubTab::Shaders) {
    int maxScroll = 0;
    if (shaderBrowserPanel_) {
      const auto cats = shaderBrowserPanel_->categoryGroups();
      int totalRows = 0;
      for (const auto& cat : cats) totalRows += static_cast<int>(cat.entryIndices.size());
      const RECT outerRect = ContentRect(client);
      const int listPanelH = (outerRect.bottom - outerRect.top) - 80;
      const int rowPitch = std::max(26, smallLineHeight_ + 4) + 2;
      const int visibleRows = (std::max)(1, (listPanelH - 98) / rowPitch);
      maxScroll = (std::max)(0, totalRows - visibleRows);
    }
    state_.shaderUi.panel.scrollOffset = std::clamp(state_.shaderUi.panel.scrollOffset + step, 0, maxScroll);
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return;
}

bool MonixApp::HandleLegacyTabClick(const RECT& client, POINT point) {
  Tab tab = Tab::Log;
  if (HitTestTabs(client, point, tab)) {
    if (tab != state_.activeTab) {
      state_.activeTab = tab;
    }
    return true;
  }

  if (state_.activeTab == Tab::Tasks) {
    const int processIndex = HitTestTaskRow(client, point);
    if (processIndex >= 0) {
      state_.selectedTaskIndex = processIndex;
      return true;
    }
  } else if (state_.activeTab == Tab::Log) {
    if (HitTestLogToolbar(client, point)) {
      return true;
    }
    if (HitTestLogFilters(client, point)) {
      return true;
    }
  } else if (state_.activeTab == Tab::Settings) {
    if (HandleSettingsClick(client, point)) {
      return true;
    }
  }
  return false;
}

void MonixApp::HandleLeftClick(HWND hwnd, LPARAM lParam) {
  SetFocus(hwnd);
  RECT client {};
  GetClientRect(hwnd, &client);
  ComputeViewport(client);
  POINT wndPt { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
  POINT point = MapToViewport(wndPt);
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  if (state_.clickDebug.mode) {
    state_.clickDebug.wnd = wndPt;
    state_.clickDebug.bmp = point;
    state_.clickDebug.ms = GetTickCount64();
  }
  if (!state_.loggedIn) {
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  PlayClickSound();

  state_.pressedButton = -1;

  if (HandleUpdateDialogClick(hwnd, client, wndPt)) {
    return;
  }

  if (state_.taskMenu.visible && HandleTaskMenuClick(wndPt)) {
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  state_.taskMenu.visible = false;

  if (!state_.intro.active) {
    if (IsCoreMonitorThemeActive()) {
      HandleCoreMonitorClick(hwnd, client, wndPt);
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }

    if (HandleLegacyTabClick(client, wndPt)) {
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return;
}

void MonixApp::HandleMouseMove(HWND hwnd, LPARAM lParam) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  RECT client {};
  GetClientRect(hwnd, &client);
  POINT wndPt { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
  if (state_.taskMenu.visible) {
    if (PtInRect(&state_.taskMenu.rect, wndPt)) {
      state_.taskMenu.hoverIndex = std::clamp(static_cast<int>((wndPt.y - state_.taskMenu.rect.top) / kTaskMenuItemHeight), 0, 8);
    } else {
      state_.taskMenu.hoverIndex = -1;
    }
  }
  if (IsCoreMonitorThemeActive()) {
    monix::ui::CoreMonitorTheme::SetDpiScale(dpiScale_);
    if (config_.themeMode == monix::ui::kWin98ThemeMode) {
      const auto canvas = monix::ui::Win98Theme::MakeCanvas(client, win98Fonts_, win98Assets_);
      int newHover = -1;
      monix::ui::Win98Theme::HitTestMenuBar(canvas, wndPt, newHover);
      state_.hoveredMenuIndex = newHover;
      state_.dashboardActionFocus = -1;
    } else {
      int newHover = -1;
      if (config_.themeMode == monix::ui::kCoreMonitorThemeMode &&
          state_.coreMonitorMenuIndex == 0) {
        newHover = monix::ui::CoreMonitorTheme::HitTestMatrixTileInput(client, wndPt);
      } else {
        monix::ui::CoreMonitorTheme::HitTestMenu(client, wndPt, newHover, config_.themeMode);
      }
      state_.hoveredMenuIndex = newHover;
      int focusId = -1;
      state_.dashboardActionFocus = monix::ui::IsReferenceDashboardTheme(config_.themeMode) &&
        config_.themeMode != monix::ui::kCoreMonitorThemeMode &&
        state_.coreMonitorMenuIndex == 0 &&
        monix::ui::CoreMonitorTheme::HitTestDashboardFocus(client, wndPt, focusId) ? focusId : -1;
    }
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return;
}

void MonixApp::HandleLeftButtonUp(HWND hwnd) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  if (state_.pressedButton >= 0) {
    state_.pressedButton = -1;
    ReleaseCapture();
    InvalidateRect(hwnd, nullptr, FALSE);
  }
  return;
}
