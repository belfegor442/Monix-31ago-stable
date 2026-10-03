#pragma once
  static void DrawAlerts(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    DrawGroupbox(dc, c, 8, 720, 830, 266, L"ALERTS / NOTIFICATIONS", c.fonts->menuFont);

    RECT alertBg = R(c, 16, 736, 814, 242);
    Fill(dc, alertBg, kWin98ConsoleBg);
    Win98Bevel(dc, alertBg, true);

    int ly = 742;
    const int lineH = 17;
    int alertCount = 0;
    if (ctx.logs && !ctx.logs->empty()) {
      for (int i = static_cast<int>(ctx.logs->size()) - 1; i >= 0 && alertCount < 15; --i) {
        const auto& e = (*ctx.logs)[i];
        bool isAlert = e.level == LogLevel::Warn || e.level == LogLevel::Error ||
                       e.level == LogLevel::Critical ||
                       e.severity.find(L"WARN") != std::wstring::npos ||
                       e.severity.find(L"ERROR") != std::wstring::npos ||
                       e.severity.find(L"FAIL") != std::wstring::npos;
        if (!isAlert) continue;
        DrawConsoleLine(dc, c, 20, ly, 796, lineH, e.time, e.severity, e.message, c.fonts->logFont);
        ly += lineH + 1;
        ++alertCount;
        if (ly > 972) break;
      }
    }
    if (alertCount == 0) {
      static const std::array<std::tuple<const wchar_t*, const wchar_t*, const wchar_t*>, 3> alerts {{
        { L"[12:03:18]", L"[WARN ]", L"High memory usage detected." },
        { L"[12:03:21]", L"[TEMP ]", L"CPU temperature elevated." },
        { L"[12:03:22]", L"[WARN ]", L"Swap usage elevated." }
      }};
      for (const auto& [ts, lvl, msg] : alerts) {
        DrawConsoleLine(dc, c, 20, ly, 796, lineH, ts, lvl, msg, c.fonts->logFont);
        ly += lineH + 1;
        if (ly > 972) break;
      }
    }
  }

  static void DrawSystemOverview(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    const double cpuPct = PercentOr(s.cpuPct, 42.0);
    const double ramPct = s.ramTotalBytes ? BytesToGb(s.ramUsedBytes) * 100.0 / (std::max)(0.1, BytesToGb(s.ramTotalBytes)) : 78.0;
    const bool gpuValid = s.gpuPctValid == 1;
    const double gpuPct = gpuValid ? std::clamp(s.gpuPct, 0.0, 100.0) : 0.0;
    const bool diskValid = s.diskTotalBytes > 0;
    const double diskPct = diskValid ? std::clamp(s.diskPctUsed, 0.0, 100.0) : 0.0;
    const double cpuTemp = s.cpuCoreTempC;
    const double gpuTemp = s.gpuTempC;
    const std::uint64_t uptime = s.uptimeSeconds > 0 ? s.uptimeSeconds : 8253;
    const int processes = s.processCount > 0 ? s.processCount : 112;
    const int threads = s.threadCount > 0 ? s.threadCount : 1568;
    const int handles = s.handleCount > 0 ? s.handleCount : 48231;

    const int panelX = 8;
    const int panelW = 750;
    DrawGroupbox(dc, c, panelX, 94, panelW, 390, L"SYSTEM OVERVIEW", c.fonts->menuFont);

    int barX = panelX + 12;
    int barW = 300;
    int barH = 18;
    int ly = 114;

    Text(dc, R(c, barX, ly, 100, barH), L"CPU Usage", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DrawSegmentedBar(dc, c, barX + 100, ly, barW, barH, cpuPct, RGB(0, 180, 0));
    Text(dc, R(c, barX + 100 + barW + 6, ly, 50, barH), Fixed(cpuPct, 0) + L"%", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 42;

    Text(dc, R(c, barX, ly, 100, barH), L"RAM Usage", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DrawSegmentedBar(dc, c, barX + 100, ly, barW, barH, ramPct, RGB(180, 180, 0));
    Text(dc, R(c, barX + 100 + barW + 6, ly, 50, barH), Fixed(ramPct, 0) + L"%", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 42;

    Text(dc, R(c, barX, ly, 100, barH), L"GPU Usage", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DrawSegmentedBar(dc, c, barX + 100, ly, barW, barH, gpuPct, RGB(200, 0, 0));
    Text(dc, R(c, barX + 100 + barW + 6, ly, 50, barH), gpuValid ? Fixed(gpuPct, 0) + L"%" : L"--", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ly += 42;

    Text(dc, R(c, barX, ly, 100, barH), L"Disk Usage", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DrawSegmentedBar(dc, c, barX + 100, ly, barW, barH, diskPct, RGB(0, 0, 180));
    Text(dc, R(c, barX + 100 + barW + 6, ly, 50, barH), diskValid ? Fixed(diskPct, 0) + L"%" : L"--", c.fonts->menuFont, kWin98Black,
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    int infoY = 290;
    int infoW = 236;
    int infoH = 44;
    struct InfoBox { int x; const wchar_t* label; std::wstring value; };
    InfoBox boxes[] = {
      { panelX + 12, L"CPU Temp", cpuTemp > 0.0 ? Fixed(cpuTemp, 0) + L"\u00B0C" : L"--" },
      { panelX + 12 + infoW + 12, L"GPU Temp", gpuTemp > 0.0 ? Fixed(gpuTemp, 0) + L"\u00B0C" : L"--" },
      { panelX + 12 + (infoW + 12) * 2, L"Uptime", Hms(uptime) }
    };
    for (const auto& b : boxes) {
      RECT box = R(c, b.x, infoY, infoW, infoH);
      Fill(dc, box, kWin98White);
      Win98Bevel(dc, box, true);
      Text(dc, R(c, b.x + 8, infoY + 4, infoW - 16, 14), b.label, c.fonts->smallFont, kWin98DarkGray,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, b.x + 8, infoY + 20, infoW - 16, 28), b.value, c.fonts->titleBar, kWin98Black,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    infoY += infoH + 8;
    InfoBox boxes2[] = {
      { panelX + 12, L"Processes", std::to_wstring(processes) },
      { panelX + 12 + infoW + 12, L"Threads", std::to_wstring(threads) },
      { panelX + 12 + (infoW + 12) * 2, L"Handles", std::to_wstring(handles) }
    };
    for (const auto& b : boxes2) {
      RECT box = R(c, b.x, infoY, infoW, infoH);
      Fill(dc, box, kWin98White);
      Win98Bevel(dc, box, true);
      Text(dc, R(c, b.x + 8, infoY + 4, infoW - 16, 14), b.label, c.fonts->smallFont, kWin98DarkGray,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, b.x + 8, infoY + 20, infoW - 16, 28), b.value, c.fonts->titleBar, kWin98Black,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  static void DrawRealTimeGraph(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const int panelX = 766;
    const int panelW = 762;
    DrawGroupbox(dc, c, panelX, 94, panelW, 390, L"REAL-TIME GRAPHS", c.fonts->menuFont);

    const int gw = (panelW - 40) / 2;
    const int gh = 160;
    const int gx = panelX + 12;
    DrawMiniGraph(dc, c, gx, 114, gw, gh, ctx.cpuHistory, RGB(0, 200, 0), L"CPU");
    DrawMiniGraph(dc, c, gx + gw + 8, 114, gw, gh, ctx.ramHistory, RGB(200, 200, 0), L"RAM");

    const int gy = 114 + gh + 8;
    DrawMiniGraph(dc, c, gx, gy, gw, gh, ctx.gpuHistory, RGB(200, 0, 0), L"GPU");
    DrawMiniGraph(dc, c, gx + gw + 8, gy, gw, gh, ctx.netHistory, RGB(200, 0, 200), L"NET");
  }

