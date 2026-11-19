#include "MonixApp.hpp"
#include "themes/CoreMonitor/CoreMonitorTheme.hpp"
#include "themes/Windows98/Win98Theme.hpp"

bool MonixApp::IsCoreMonitorThemeActive() const {
  return config_.themeMode >= monix::ui::kCoreMonitorThemeMode;
}

void MonixApp::RenderCoreMonitorTheme(HDC dc, const RECT& clientRect) {
  monix::ui::CoreMonitorTheme::SetDpiScale(dpiScale_);
  const bool win98 = config_.themeMode == monix::ui::kWin98ThemeMode;
  const bool freezeNow = state_.logState.livePaused || config_.pauseLiveLogs;
  state_.logState.SyncPause(freezeNow);

  const auto populateContext = [&](monix::ui::CoreMonitorThemeContext& ctx) {
    ctx.snapshot = &state_.snapshot;
    ctx.logs = &state_.logState.VisibleEntries();
    ctx.counters = &state_.logState.counters;
    ctx.cpuHistory = &state_.history.cpu;
    ctx.ramHistory = &state_.history.ram;
    ctx.gpuHistory = &state_.history.gpu;
    ctx.netHistory = &state_.history.net;
    ctx.netUploadHistory = &state_.history.netUpload;
    ctx.frameTimeHistory = &state_.history.frameTime;
    ctx.dashboardHistory = &state_.history.dashboard;
    ctx.config = config_;
    ctx.rootDir = paths_.rootDir;

    ctx.fonts.title = titleFont_;
    ctx.fonts.body = bodyFont_;
    ctx.fonts.smallText = smallFont_;
    ctx.fonts.logText = logFont_;
    ctx.fonts.headingText = headingFont_;
    ctx.fonts.bodyLineHeight = bodyLineHeight_;
    ctx.fonts.smallLineHeight = smallLineHeight_;
    ctx.fonts.logLineHeight = logLineHeight_;

    ctx.rendererName = openGl_.vkAvailable
      ? L"VULKAN " + openGl_.version : L"UNAVAILABLE";
    ctx.shaderName = paths_.crtShaderFile.empty()
      ? L"" : paths_.crtShaderFile.stem().wstring();
    ctx.menuIndex = state_.coreMonitorMenuIndex;
    ctx.dashboardActionFocus = state_.dashboardActionFocus;
    ctx.appUptimeSeconds = appStartTickMs_ > 0
      ? (GetTickCount64() - appStartTickMs_) / 1000 : 0;

    ctx.settingsCategory = state_.settingsCategory;
    ctx.selectedTaskIndex = state_.selectedTaskIndex;
    ctx.selectedTaskPid = state_.selectedTaskPid;
    ctx.taskScroll = state_.taskScroll;
    ctx.logScroll = state_.logState.scroll;
    ctx.windowsEventsScroll = state_.logState.windowsEventsScroll;
    ctx.windowsEventChannelFilter = state_.logState.windowsEventChannelFilter;
    ctx.windowsEventSeverityFilter = state_.logState.windowsEventSeverityFilter;
    ctx.selectedWindowsEventId = state_.logState.selectedWindowsEventId;

    ctx.livePaused = freezeNow && !state_.logState.demoMode;
    ctx.pausedAtCount = ctx.logs->size();
    ctx.frameCount = openGl_.frameCount;
    ctx.updateState = &state_.updateState;
    ctx.scram = &state_.scramState;

    ctx.activeFilter = static_cast<int>(state_.logState.activeFilter);
    ctx.logSearchQuery = state_.logState.searchQuery;
    ctx.selectedLogEventId = state_.logState.selectedEventId;
    ctx.logNewestFirst = state_.logState.newestFirst;
    ctx.logDemoMode = state_.logState.demoMode;
    ctx.logSearchFocused = state_.logState.searchFocused;
    ctx.pinnedEventIds = &state_.logState.pinnedEventIds;

    ctx.pressedButton = state_.pressedButton;
    ctx.hoveredMenuIndex = state_.hoveredMenuIndex;
  };

  monix::ui::CoreMonitorThemeContext ctx;
  populateContext(ctx);

  if (win98) {
    ctx.fontName = L"MS Sans Serif";
    if (win98Assets_.windowBase == nullptr) {
      monix::ui::Win98Theme::LoadAssets(win98Assets_, paths_.rootDir);
    }
    monix::ui::Win98Theme::Render(
      dc, clientRect, ctx, win98Fonts_, win98Assets_, paths_.rootDir);
    return;
  }

  ctx.fontName = fontFace_;
  ctx.crtShaderRequested = config_.crtEnabled;
  monix::ui::CoreMonitorTheme::Render(dc, clientRect, ctx);
}
