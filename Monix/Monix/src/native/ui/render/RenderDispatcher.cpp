#include "ui/render/RenderDispatcher.hpp"
#include "ui/render/primitives/RenderPrimitives.hpp"
#include "ui/render/overlays/RenderOverlay.hpp"
#include "ui/render/RenderCoreMonitor.hpp"
#include "ui/render/panels/log/RenderLog.hpp"
#include "ui/render/panels/tasks/RenderTasks.hpp"
#include "ui/render/panels/hardware/RenderHardware.hpp"
#include "ui/render/panels/network/RenderNetwork.hpp"
#include "ui/render/panels/scram/RenderScram.hpp"
#include "ui/render/panels/settings/RenderSettings.hpp"

void MonixApp::Render(HDC dc, const RECT& clientRect) {
  // H1 FIX: Copy state snapshot under lock, then render without holding the lock.
  // This prevents blocking the telemetry thread during the entire frame.
  struct RenderState {
    bool loggedIn = false;
    bool introActive = false;
    Tab activeTab = Tab::Log;
    bool taskMenuVisible = false;
  };
  RenderState rs;
  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    rs.loggedIn = state_.loggedIn;
    rs.introActive = state_.intro.active;
    rs.activeTab = state_.activeTab;
    rs.taskMenuVisible = state_.taskMenu.visible;
  }

  DrawBackground(dc, clientRect);

  if (!rs.loggedIn) {
    kernel_.Update();
    if (!kernel_.IsRunning()) {
      kernelDisplay_.Draw(dc, clientRect, kernel_, bodyFont_, smallFont_, dpiScale_);
      DrawToast(dc, clientRect);
      DrawClickDebug(dc, clientRect);
      return;
    }
    TransitionToLoggedIn();
  }

  if (rs.introActive) {
    DrawIntro(dc, clientRect);
    return;
  }

  if (IsCoreMonitorThemeActive()) {
    RenderCoreMonitorTheme(dc, clientRect);
    DrawToast(dc, clientRect);
    DrawClickDebug(dc, clientRect);
    return;
  }

  DrawTabs(dc, clientRect);

  switch (rs.activeTab) {
    case Tab::Log: DrawLogView(dc, clientRect); break;
    case Tab::Tasks: DrawTasksView(dc, clientRect); break;
    case Tab::Hardware: DrawHardwareView(dc, clientRect); break;
    case Tab::Network: DrawNetworkView(dc, clientRect); break;
    case Tab::Scram: DrawScramView(dc, clientRect); break;
    case Tab::Settings: DrawSettingsView(dc, clientRect); break;
  }

  if (rs.taskMenuVisible) {
    DrawTaskContextMenu(dc);
  }

  DrawFooter(dc, clientRect);
  DrawToast(dc, clientRect);
  DrawClickDebug(dc, clientRect);
  DrawNotifications(dc, clientRect);
  DrawDevShell(dc, clientRect);
}
