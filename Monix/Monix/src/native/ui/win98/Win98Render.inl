#pragma once
  static void Render(HDC dc, const RECT& clientRect, const CoreMonitorThemeContext& ctx,
                     Win98ThemeFonts& fonts, const Win98Assets& assets,
                     const std::filesystem::path& rootDir) {
    Canvas c = MakeCanvas(clientRect, fonts, assets);
    EnsureScaledFonts(fonts, c.scale, rootDir);
    Fill(dc, clientRect, kWin98Gray);
    Fill(dc, c.rect, kWin98Gray);

    DrawTitleBar(dc, c, ctx);
    DrawMenuBar(dc, c, ctx);
    DrawTabBar(dc, c, ctx);

    const int activeTab = std::clamp(ctx.menuIndex, 0, 4);
    switch (activeTab) {
      case 0: // LOG — side-by-side: Log Console left, Alerts right
      {
        const int contentY = 94;
        const int contentH = 910;
        const int halfW = 754;

        DrawLogConsoleLeft(dc, c, ctx, contentY, contentH, halfW);
        DrawAlertsRight(dc, c, ctx, contentY, contentH, halfW);
        break;
      }
      case 1: // TASKS
        DrawActiveTasks(dc, c, ctx);
        break;
      case 2: // USAGE
        DrawSystemOverview(dc, c, ctx);
        DrawRealTimeGraph(dc, c, ctx);
        DrawAiContextEngine(dc, c, ctx);
        DrawScramPanel(dc, c, ctx);
        break;
      case 3: // AI — side-by-side: Context Engine left, Alerts right
      {
        const int contentY = 94;
        const int contentH = 910;
        const int halfW = 754;
        DrawAiContextEngineFull(dc, c, ctx, contentY, contentH, halfW);
        DrawAlertsRight(dc, c, ctx, contentY, contentH, halfW);
        break;
      }
      case 4: // SETTINGS
        DrawSettingsTab(dc, c, ctx);
        break;
    }

    DrawStatusBar(dc, c, ctx);

    if (ctx.updateState && ctx.updateState->dialogVisible) {
      DrawUpdateDialog(dc, c, *ctx.updateState);
    }
  }
