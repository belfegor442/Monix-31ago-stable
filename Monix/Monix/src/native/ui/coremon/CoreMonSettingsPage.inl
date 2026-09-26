#pragma once
  static std::wstring ThemeName(int themeMode) {
    switch (themeMode) {
      case 0: return L"DARK";
      case 1: return L"LIGHT";
      case 2: return L"SYSTEM";
      case kCoreMonitorThemeMode: return L"CORE MONITOR";
      case kWin98ThemeMode: return L"WINDOWS 98";
      case kModernThemeMode: return L"MODERN";
      default: return L"UNKNOWN";
    }
  }

  static void DrawSettingsPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    struct SettingRow { const wchar_t* label; std::wstring value; int group; };
    const std::vector<SettingRow> rows {
      { L"THEME", ThemeName(ctx.config.themeMode), 0 },
      { L"FONT", ctx.fontName.empty() ? L"TERMINAL" : ShortText(ctx.fontName, 24), 0 },
      { L"RENDERER", ctx.rendererName.empty() ? L"VULKAN 1.3" : ShortText(ctx.rendererName, 24), 0 },
      { L"SHADER", ctx.shaderName.empty() ? L"crt-geom" : ShortText(ctx.shaderName, 24), 0 },
      { L"DISPLAY", s.displayWidth > 0 ? std::to_wstring(s.displayWidth) + L"x" + std::to_wstring(s.displayHeight) + L" " + std::to_wstring(s.displayRefreshRateHz) + L"Hz" : L"1920x1080 60Hz", 1 },
      { L"RESOLUTION", s.displayWidth > 0 ? std::to_wstring(s.displayWidth) + L" x " + std::to_wstring(s.displayHeight) : L"1920 x 1080", 1 },
      { L"REFRESH RATE", s.displayRefreshRateHz > 0 ? std::to_wstring(s.displayRefreshRateHz) + L" Hz" : L"60 Hz", 1 },
      { L"PROCESSES", std::to_wstring(std::max(1, s.processCount)), 2 },
      { L"THREADS", std::to_wstring(std::max(1, s.threadCount)), 2 },
      { L"HANDLES", std::to_wstring(std::max(0, s.handleCount)), 2 },
      { L"DRIVERS", std::to_wstring(std::max(1UL, s.driverCount)), 2 },
      { L"UPTIME", s.uptimeSeconds > 0 ? Hms(s.uptimeSeconds) : L"N/A", 3 },
      { L"VERSION", L"0.8.7-dev", 3 },
      { L"BUILD", L"x64 DEBUG", 3 }
    };
    static const wchar_t* groupNames[] = { L"APPEARANCE", L"DISPLAY", L"SYSTEM", L"INFO" };
    int y = main.top + S(c, 56);
    int prevGroup = -1;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
      if (rows[i].group != prevGroup) {
        if (prevGroup >= 0) {
          Line(dc, main.left + S(c, 36), y - S(c, 4), main.right - S(c, 36), y - S(c, 4), s_pal->green5, 1, PS_DOT);
          y += S(c, 4);
        }
        Text(dc, RECT { main.left + S(c, 36), y, main.right - S(c, 36), y + S(c, 20) },
          groupNames[rows[i].group], ctx.fonts.smallText, s_pal->green4, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        y += S(c, 24);
        prevGroup = rows[i].group;
      }
      RECT row = { main.left + S(c, 36), y, main.right - S(c, 36), y + S(c, 28) };
      Fill(dc, row, RGB(3, 18, 5));
      Outline(dc, row, s_pal->green4);
      Text(dc, RECT { row.left + S(c, 12), row.top, row.left + S(c, 220), row.bottom },
        std::wstring(rows[i].label) + L"................", ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      Text(dc, RECT { row.left + S(c, 240), row.top, row.right - S(c, 12), row.bottom },
        rows[i].value, ctx.fonts.smallText, s_pal->green, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      y += S(c, 34);
      if (y > main.bottom - S(c, 18)) break;
    }
  }


