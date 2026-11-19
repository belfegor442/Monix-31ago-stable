#pragma once
  static std::wstring ThemeName(int themeMode) {
    const ThemeDescriptor* theme = FindTheme(themeMode);
    return theme ? std::wstring(theme->displayName) : L"UNKNOWN";
  }

  static void DrawSettingsPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const auto onOff = [](bool value) { return value ? std::wstring(L"ON") : std::wstring(L"OFF"); };
    struct SettingRow { const wchar_t* label; std::wstring value; bool active; };
    const std::vector<SettingRow> appearanceRows {
      { L"ACTIVE THEME", ThemeName(ctx.config.themeMode), true },
      { L"CRT POSTPROCESS", onOff(ctx.config.crtEnabled), ctx.config.crtEnabled },
      { L"NOTIFICATIONS", onOff(ctx.config.notificationsEnabled), ctx.config.notificationsEnabled },
      { L"ALERT SOUND", onOff(ctx.config.soundEnabled), ctx.config.soundEnabled },
      { L"PAUSE LIVE LOGS", onOff(ctx.config.pauseLiveLogs), ctx.config.pauseLiveLogs },
      { L"FPS OVERLAY", onOff(ctx.config.showFps), ctx.config.showFps }
    };
    const std::vector<SettingRow> systemRows {
      { L"TELEMETRY INTERVAL", std::to_wstring(ctx.config.telemetryIntervalMs) + L" ms", true },
      { L"FRAME TARGET", ctx.config.frameTargetFps > 0 ? std::to_wstring(ctx.config.frameTargetFps) + L" FPS" : L"AUTO", true },
      { L"VERTICAL SYNC", onOff(ctx.config.vSyncEnabled), ctx.config.vSyncEnabled },
      { L"HISTORY CAPACITY", std::to_wstring(ctx.config.historyCapacity) + L" samples", true },
      { L"FONT SCALE", Fixed(ctx.config.fontScale, 2) + L"x", true },
      { L"ALWAYS ON TOP", onOff(ctx.config.alwaysOnTop), ctx.config.alwaysOnTop }
    };

    const auto drawGroup = [&](const RECT& panel, const wchar_t* title,
                               const std::vector<SettingRow>& rows, bool themeChooser) {
      Fill(dc, panel, s_pal->panel);
      Outline(dc, panel, s_pal->green3);
      Text(dc, { panel.left + S(c, 12), panel.top + S(c, 8), panel.right - S(c, 12), panel.top + S(c, 32) },
        title, ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
      Line(dc, panel.left + S(c, 12), panel.top + S(c, 36), panel.right - S(c, 12), panel.top + S(c, 36), s_pal->green5, 1, PS_DOT);

      constexpr int kRowPitch = 78;
      for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const int y = panel.top + S(c, 46 + i * kRowPitch);
        RECT row = { panel.left + S(c, 10), y, panel.right - S(c, 10), y + S(c, 66) };
        Fill(dc, row, (i % 2) == 0 ? s_pal->panelDeep : s_pal->panelSoft);
        Outline(dc, row, s_pal->green4);
        Text(dc, { row.left + S(c, 12), row.top + S(c, 5), row.right - S(c, 12), row.top + S(c, 28) },
          rows[i].label, ctx.fonts.smallText, s_pal->green2,
          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
        const COLORREF valueColor = rows[i].active ? s_pal->green : s_pal->textDim;
        Text(dc, { row.left + S(c, 12), row.top + S(c, 30), row.right - S(c, 66), row.bottom - S(c, 4) },
          rows[i].value, ctx.fonts.body, valueColor,
          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
        Text(dc, { row.right - S(c, 54), row.top + S(c, 30), row.right - S(c, 10), row.bottom - S(c, 4) },
          (themeChooser && i == 0) ? L"<  >" : L"EDIT",
          ctx.fonts.smallText, s_pal->green3,
          DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
      }
    };

    RECT appearance = { main.left + S(c, 14), main.top + S(c, 48), main.left + S(c, 376), main.bottom - S(c, 18) };
    RECT system = { main.left + S(c, 390), main.top + S(c, 48), main.right - S(c, 14), main.bottom - S(c, 18) };
    drawGroup(appearance, L"APPEARANCE / NOTIFICATIONS", appearanceRows, true);
    drawGroup(system, L"TELEMETRY / SYSTEM", systemRows, false);

    RECT status = { main.left + S(c, 20), main.bottom - S(c, 14), main.right - S(c, 20), main.bottom - S(c, 2) };
    Text(dc, status, L"CLICK A ROW TO TOGGLE   |   CLICK LEFT / RIGHT HALF TO ADJUST   |   THEME: GREEN / AMBER / LEGACY",
      ctx.fonts.smallText, s_pal->green3, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS, false);
  }
