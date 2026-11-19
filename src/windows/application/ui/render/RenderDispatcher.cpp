#include "MonixApp.hpp"
#include "themes/Windows98/Win98Theme.hpp"

void MonixApp::Render(HDC dc, const RECT& clientRect) {
  // Rendering panels retain pointers into AppState. Keeping the lock for the
  // complete frame prevents those pointers from racing with telemetry updates.
  // The previous implementation only locked while copying four top-level fields,
  // then rendered directly from live state.
  std::lock_guard<std::recursive_mutex> stateLock(stateMutex_);
  struct RenderState {
    bool loggedIn = false;
    bool introActive = false;
    Tab activeTab = Tab::Log;
    bool taskMenuVisible = false;
  };
  RenderState rs;
  rs.loggedIn = state_.loggedIn;
  rs.introActive = state_.intro.active;
  rs.activeTab = state_.activeTab;
  rs.taskMenuVisible = state_.taskMenu.visible;

  DrawBackground(dc, clientRect);

  if (!rs.loggedIn) {
    if (!bootUpStarted_) {
      bootUp_.Start();
      bootUpStarted_ = true;
    }
    if (!bootUp_.Update()) {
      bootUpDisplay_.Draw(dc, clientRect, bootUp_, bodyFont_, smallFont_, dpiScale_);
      DrawToast(dc, clientRect);
      DrawClickDebug(dc, clientRect);
      return;
    }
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
    if (state_.updateState.dialogVisible && config_.themeMode != monix::ui::kWin98ThemeMode) {
      if (win98Assets_.windowBase == nullptr) {
        monix::ui::Win98Theme::LoadAssets(win98Assets_, paths_.rootDir);
      }
      const auto updateCanvas = monix::ui::Win98Theme::MakeCanvas(clientRect, win98Fonts_, win98Assets_);
      monix::ui::Win98Theme::EnsureScaledFonts(win98Fonts_, updateCanvas.scale, paths_.rootDir);
      monix::ui::Win98Theme::DrawUpdateDialog(dc, updateCanvas, state_.updateState);
    }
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
  if (state_.updateState.dialogVisible) {
    if (win98Assets_.windowBase == nullptr) {
      monix::ui::Win98Theme::LoadAssets(win98Assets_, paths_.rootDir);
    }
    const auto updateCanvas = monix::ui::Win98Theme::MakeCanvas(clientRect, win98Fonts_, win98Assets_);
    monix::ui::Win98Theme::EnsureScaledFonts(win98Fonts_, updateCanvas.scale, paths_.rootDir);
    monix::ui::Win98Theme::DrawUpdateDialog(dc, updateCanvas, state_.updateState);
  }
}
