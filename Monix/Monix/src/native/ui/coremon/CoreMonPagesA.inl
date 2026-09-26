#pragma once
  static void DrawTaskManagerPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    std::vector<ProcessInfo> processes = s.processes;
    if (processes.empty()) processes = FallbackProcesses();
    std::sort(processes.begin(), processes.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
      return (a.cpuPct + a.gpuPct) > (b.cpuPct + b.gpuPct);
    });
    double totalCpu = 0.0, totalRam = 0.0;
    for (const auto& p : processes) { totalCpu += p.cpuPct; totalRam += BytesToGb(p.ramBytes); }
    const int pad = S(c, 16);
    RECT summaryBar = Pad(main, pad, S(c, 54), pad, main.bottom - main.top - S(c, 80));
    summaryBar.bottom = summaryBar.top + S(c, 26);
    Fill(dc, summaryBar, RGB(3, 18, 5));
    Text(dc, Pad(summaryBar, S(c, 6), 0, S(c, 6), 0),
      L"PROCESSES: " + std::to_wstring(processes.size()) + L"   TOTAL CPU: " + Fixed(totalCpu, 1) + L"%   TOTAL RAM: " + Fixed(totalRam, 1) + L" GB",
      ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT table = Pad(main, pad, S(c, 86), pad, S(c, 20));
    DrawProcessTable(dc, c, ctx, table, 18);
  }

  static void DrawSectionPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    static const std::array<const wchar_t*, kMenuCount> titles {
      L"SYSTEM OVERVIEW", L"LOG VIEW", L"TASK MANAGER", L"USAGE", L"EVENT STREAM", L"SECURITY", L"SHADERS", L"NETWORK", L"SETTINGS"
    };
    static const std::array<const wchar_t*, kMenuCount> subtitles {
      L"", L"RECENT SYSTEM LOG ENTRIES",
      L"ACTIVE PROCESSES SORTED BY RESOURCE USAGE",
      L"SYSTEM RESOURCE UTILIZATION OVERVIEW",
      L"REAL-TIME EVENT MONITORING",
      L"SYSTEM INTEGRITY AND SECURITY CHECKS",
      L"GPU SHADER PIPELINE CONFIGURATION",
      L"NETWORK ACTIVITY AND CONNECTION STATUS",
      L"APPLICATION CONFIGURATION AND PREFERENCES"
    };
    const int index = std::clamp(ctx.menuIndex, 0, kMenuCount - 1);
    RECT main = R(c, 288, 86, 772, 666);
    Fill(dc, main, s_pal->panel);
    Outline(dc, main, s_pal->green3);
    Outline(dc, Pad(main, S(c,1), S(c,1), S(c,1), S(c,1)), s_pal->green5);
    Text(dc, RECT { main.left + S(c, 12), main.top + S(c, 8), main.right - S(c, 12), main.top + S(c, 36) },
      titles[index], ctx.fonts.body, s_pal->green, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (index > 0) {
      Text(dc, RECT { main.left + S(c, 20), main.top + S(c, 36), main.right - S(c, 20), main.top + S(c, 52) },
        subtitles[index], ctx.fonts.smallText, s_pal->green3, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Line(dc, main.left + S(c, 30), main.top + S(c, 54), main.right - S(c, 30), main.top + S(c, 54), s_pal->green4, 1, PS_DOT);
    }

    switch (index) {
      case 1:
        DrawLogRowsPage(dc, c, ctx, main);
        break;
      case 2:
        DrawTaskManagerPage(dc, c, ctx, main);
        break;
      case 3:
        DrawUsagePage(dc, c, ctx, main);
        break;
      case 4:
        DrawEventRowsPage(dc, c, ctx, main);
        break;
      case 5:
        DrawSecurityPage(dc, c, ctx, main);
        break;
      case 6:
        DrawShadersPage(dc, c, ctx, main);
        break;
      case 7:
        DrawNetworkPage(dc, c, ctx, main);
        break;
      case 8:
        DrawSettingsPage(dc, c, ctx, main);
        break;
      default:
        DrawUsagePage(dc, c, ctx, main);
        break;
    }
  }

  static void DrawLogRowsPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const auto rows = BuildLogRows(ctx, 24);
    int warnCount = 0, errCount = 0, infoCount = 0;
    for (const auto& r : rows) {
      if (r.find(L"WARN") != std::wstring::npos) ++warnCount;
      else if (r.find(L"ERROR") != std::wstring::npos) ++errCount;
      else ++infoCount;
    }
    RECT filterBar = { main.left + S(c, 16), main.top + S(c, 54), main.right - S(c, 16), main.top + S(c, 80) };
    Fill(dc, filterBar, RGB(3, 18, 5));
    Text(dc, { main.left + S(c, 20), main.top + S(c, 54), main.right - S(c, 20), main.top + S(c, 80) },
      L"SHOWING " + std::to_wstring(rows.size()) + L" ENTRIES",
      ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT infoBadge = { main.left + S(c, 280), main.top + S(c, 56), main.left + S(c, 360), main.top + S(c, 76) };
    RECT warnBadge = { main.left + S(c, 370), main.top + S(c, 56), main.left + S(c, 450), main.top + S(c, 76) };
    RECT errBadge = { main.left + S(c, 450), main.top + S(c, 56), main.left + S(c, 530), main.top + S(c, 76) };
    Fill(dc, infoBadge, RGB(0, 24, 6));
    Text(dc, infoBadge, L"I: " + std::to_wstring(infoCount), ctx.fonts.smallText, s_pal->green2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
    if (warnCount > 0) { Fill(dc, warnBadge, RGB(30, 26, 4)); Text(dc, warnBadge, L"W: " + std::to_wstring(warnCount), ctx.fonts.smallText, s_pal->warn, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false); }
    if (errCount > 0) { Fill(dc, errBadge, RGB(30, 8, 4)); Text(dc, errBadge, L"E: " + std::to_wstring(errCount), ctx.fonts.smallText, s_pal->error, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false); }
    Line(dc, main.left + S(c, 16), main.top + S(c, 82), main.right - S(c, 16), main.top + S(c, 82), s_pal->green5, 1, PS_DOT);
    int y = main.top + S(c, 90);
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
      COLORREF bgColor = (i % 2 == 0) ? s_pal->panel : s_pal->panelSoft;
      RECT rowBg = { main.left + S(c, 14), y - S(c, 2), main.right - S(c, 14), y + S(c, 20) };
      Fill(dc, rowBg, bgColor);
      COLORREF textColor = SeverityColor(rows[i]);
      Text(dc, RECT { main.left + S(c, 18), y, main.right - S(c, 18), y + S(c, 21) },
        rows[i], ctx.fonts.logText, textColor, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      y += S(c, 24);
      if (y > main.bottom - S(c, 18)) break;
    }
    if (static_cast<int>(rows.size()) >= 24) {
      Text(dc, RECT { main.right - S(c, 120), main.bottom - S(c, 20), main.right - S(c, 18), main.bottom - S(c, 4) },
        L"SCROLL FOR MORE", ctx.fonts.smallText, s_pal->green4, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  static void DrawEventRowsPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const auto rows = BuildEventRows(ctx, 24);
    int infoC = 0, warnC = 0, errC = 0, debugC = 0;
    for (const auto& r : rows) {
      if (r.find(L"[W]") != std::wstring::npos) ++warnC;
      else if (r.find(L"[E]") != std::wstring::npos) ++errC;
      else if (r.find(L"[D]") != std::wstring::npos) ++debugC;
      else ++infoC;
    }
    RECT filterBar = { main.left + S(c, 16), main.top + S(c, 54), main.right - S(c, 16), main.top + S(c, 80) };
    Fill(dc, filterBar, RGB(3, 18, 5));
    Text(dc, { main.left + S(c, 20), main.top + S(c, 54), main.right - S(c, 20), main.top + S(c, 80) },
      L"EVENTS: " + std::to_wstring(rows.size()), ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT iB = { main.left + S(c, 160), main.top + S(c, 56), main.left + S(c, 224), main.top + S(c, 76) };
    RECT wB = { main.left + S(c, 234), main.top + S(c, 56), main.left + S(c, 298), main.top + S(c, 76) };
    RECT eB = { main.left + S(c, 308), main.top + S(c, 56), main.left + S(c, 372), main.top + S(c, 76) };
    RECT dB = { main.left + S(c, 382), main.top + S(c, 56), main.left + S(c, 446), main.top + S(c, 76) };
    Fill(dc, iB, RGB(0, 24, 6)); Text(dc, iB, L"I:" + std::to_wstring(infoC), ctx.fonts.smallText, s_pal->green2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
    if (warnC > 0) { Fill(dc, wB, RGB(30, 26, 4)); Text(dc, wB, L"W:" + std::to_wstring(warnC), ctx.fonts.smallText, s_pal->warn, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false); }
    if (errC > 0) { Fill(dc, eB, RGB(30, 8, 4)); Text(dc, eB, L"E:" + std::to_wstring(errC), ctx.fonts.smallText, s_pal->error, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false); }
    Fill(dc, dB, RGB(4, 20, 8)); Text(dc, dB, L"D:" + std::to_wstring(debugC), ctx.fonts.smallText, s_pal->green4, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false);
    Line(dc, main.left + S(c, 16), main.top + S(c, 82), main.right - S(c, 16), main.top + S(c, 82), s_pal->green5, 1, PS_DOT);
    int y = main.top + S(c, 90);
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
      COLORREF bgColor = (i % 2 == 0) ? s_pal->panel : s_pal->panelSoft;
      RECT rowBg = { main.left + S(c, 14), y - S(c, 2), main.right - S(c, 14), y + S(c, 22) };
      Fill(dc, rowBg, bgColor);
      COLORREF textColor = SeverityColor(rows[i]);
      Text(dc, RECT { main.left + S(c, 22), y, main.right - S(c, 22), y + S(c, 24) },
        rows[i], ctx.fonts.smallText, textColor, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      y += S(c, 25);
      if (y > main.bottom - S(c, 18)) break;
    }
  }

