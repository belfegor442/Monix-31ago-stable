#pragma once

  static void DrawDashboardLog(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                               int x, int y, int w, int h) {
    DrawGroupbox(dc, c, x, y, w, h, L"LOG CONSOLE", c.fonts->menuFont);
    RECT body = R(c, x + 8, y + 14, w - 20, h - 24);
    Fill(dc, body, kWin98ConsoleBg);
    Win98Bevel(dc, body, true);
    const std::size_t limit = ctx.logs ? (ctx.livePaused
        ? (std::min)(ctx.pausedAtCount, ctx.logs->size()) : ctx.logs->size()) : 0;
    const int lineH = 18;
    const int visible = (h - 30) / lineH;
    const int begin = (std::max)(0, static_cast<int>(limit) - visible);
    int lineY = y + 18;
    for (int i = begin; i < static_cast<int>(limit); ++i) {
      const LogEntry& entry = (*ctx.logs)[static_cast<std::size_t>(i)];
      DrawConsoleLine(dc, c, x + 14, lineY, w - 38, lineH,
                      entry.time, entry.severity, entry.message, c.fonts->logFont);
      lineY += lineH;
      if (lineY + lineH > y + h - 8) break;
    }
    if (limit == 0) {
      Text(dc, body, L"WAITING FOR SYSTEM LOGS", c.fonts->logFont, RGB(0, 190, 0),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  static void DrawDashboardOverview(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                                    int x, int y, int w, int h) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    DrawGroupbox(dc, c, x, y, w, h, L"SYSTEM OVERVIEW", c.fonts->menuFont);
    const bool cpuValid = s.cpuSampleValid;
    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const bool gpuValid = s.gpuPctValid == 1;
    const bool swapValid = s.pageFileTotalBytes > 0;
    const double cpu = cpuValid ? std::clamp(s.cpuPct, 0.0, 100.0) : 0.0;
    const double ram = ramValid ? BytesToGb(s.ramUsedBytes) * 100.0 / BytesToGb(s.ramTotalBytes) : 0.0;
    const double gpu = gpuValid ? std::clamp(s.gpuPct, 0.0, 100.0) : 0.0;
    const double swap = swapValid ? std::clamp(s.pagefilePctUsed, 0.0, 100.0) : 0.0;
    const int rowX = x + 14;
    const int labelW = 112;
    const int valueW = 48;
    const int barW = (std::max)(120, w - labelW - valueW - 48);
    const int rowH = 22;
    struct Metric { const wchar_t* name; double value; bool valid; COLORREF color; };
    const Metric metrics[] = {
      { L"CPU Usage", cpu, cpuValid, RGB(0, 180, 0) },
      { L"RAM Usage", ram, ramValid, RGB(220, 190, 0) },
      { L"GPU Usage", gpu, gpuValid, RGB(220, 32, 64) },
      { L"Swap Usage", swap, swapValid, RGB(0, 145, 230) }
    };
    for (int i = 0; i < 4; ++i) {
      const int rowY = y + 34 + i * 50;
      Text(dc, R(c, rowX, rowY, labelW, rowH), metrics[i].name, c.fonts->menuFont,
           kWin98Black, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      DrawSegmentedBar(dc, c, rowX + labelW, rowY + 2, barW, 18,
                       metrics[i].valid ? metrics[i].value : 0.0, metrics[i].color);
      Text(dc, R(c, rowX + labelW + barW + 5, rowY, valueW, rowH),
           metrics[i].valid ? Fixed(metrics[i].value, 0) + L"%" : L"--",
           c.fonts->menuFont, kWin98Black, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    const int infoY = y + h - 116;
    const int infoW = (w - 32) / 3;
    const int infoH = 52;
    struct Info { const wchar_t* label; std::wstring value; };
    const Info info[] = {
      { L"CPU Temp", s.cpuCoreTempC > 0 ? Fixed(s.cpuCoreTempC, 0) + L" C" : L"--" },
      { L"GPU Temp", s.gpuTempC > 0 ? Fixed(s.gpuTempC, 0) + L" C" : L"--" },
      { L"Uptime", s.uptimeSeconds > 0 ? Hms(s.uptimeSeconds) : L"--" },
      { L"Processes", s.processSampleValid ? std::to_wstring(s.processCount) : L"--" },
      { L"Threads", s.threadCountsSampleValid ? std::to_wstring(s.threadCount) : L"--" },
      { L"Handles", s.threadCountsSampleValid ? std::to_wstring(s.handleCount) : L"--" }
    };
    for (int i = 0; i < 6; ++i) {
      const int col = i % 3;
      const int row = i / 3;
      const int bx = x + 12 + col * (infoW + 2);
      const int by = infoY + row * 56;
      RECT box = R(c, bx, by, infoW, infoH);
      Fill(dc, box, kWin98Black);
      Win98Bevel(dc, box, true);
      Text(dc, R(c, bx + 7, by + 5, infoW - 14, 16), info[i].label,
           c.fonts->smallFont, RGB(210, 210, 210), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, bx + 7, by + 23, infoW - 14, 24), info[i].value,
           c.fonts->titleBar, RGB(0, 200, 0), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  static void DrawDashboardTasks(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                                 int x, int y, int w, int h) {
    DrawGroupbox(dc, c, x, y, w, h, L"ACTIVE TASKS", c.fonts->menuFont);
    RECT table = R(c, x + 8, y + 14, w - 20, h - 24);
    Fill(dc, table, kWin98ConsoleBg);
    Win98Bevel(dc, table, true);
    const int rowH = 23;
    const int x0 = x + 18;
    Text(dc, R(c, x0, y + 17, w - 44, 20), L"PID       NAME                         CPU%        RAM           STATUS",
         c.fonts->menuFont, RGB(255, 220, 0), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Line(dc, X(c, x + 12), Y(c, y + 39), X(c, x + w - 14), Y(c, y + 39), kWin98DarkGray);
    std::vector<ProcessInfo> processes = SnapshotOrDefault(ctx).processes;
    std::sort(processes.begin(), processes.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
      return a.cpuPct > b.cpuPct;
    });
    const int visible = (h - 52) / rowH;
    for (int i = 0; i < visible && i < static_cast<int>(processes.size()); ++i) {
      const auto& p = processes[static_cast<std::size_t>(i)];
      const int rowY = y + 41 + i * rowH;
      if ((i & 1) != 0) Fill(dc, R(c, x + 10, rowY, w - 24, rowH), RGB(10, 10, 10));
      std::wostringstream row;
      row << std::setw(6) << p.pid << L"   " << std::left << std::setw(25) << ShortText(p.name, 25)
          << std::right << std::setw(6) << Fixed(p.cpuPct, 1) << L"   "
          << std::setw(9) << FormatBytes(p.ramBytes) << L"   "
          << (p.status.empty() ? L"Running" : ShortText(p.status, 10));
      Text(dc, R(c, x0, rowY, w - 42, rowH), row.str(), c.fonts->logFont,
           RGB(225, 225, 225), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    if (processes.empty()) {
      Text(dc, table, L"PROCESS DATA UNAVAILABLE", c.fonts->logFont, kWin98DarkGray,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    Text(dc, R(c, x + w - 170, y + h - 24, 145, 18), L"VIEW ALL (ENTER)",
         c.fonts->smallFont, kWin98Navy, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawDashboardGraphs(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                                  int x, int y, int w, int h) {
    DrawGroupbox(dc, c, x, y, w, h, L"REAL-TIME GRAPH", c.fonts->menuFont);
    const int graphX = x + 12;
    const int graphW = w - 24;
    const int gap = 4;
    const int graphH = (h - 28 - gap * 3) / 4;
    const int graphY = y + 16;
    DrawMiniGraph(dc, c, graphX, graphY, graphW, graphH, ctx.cpuHistory, RGB(0, 190, 0), L"CPU");
    DrawMiniGraph(dc, c, graphX, graphY + graphH + gap, graphW, graphH, ctx.ramHistory, RGB(220, 190, 0), L"RAM");
    DrawMiniGraph(dc, c, graphX, graphY + (graphH + gap) * 2, graphW, graphH, ctx.gpuHistory, RGB(220, 32, 64), L"GPU");
    DrawMiniGraph(dc, c, graphX, graphY + (graphH + gap) * 3, graphW, graphH, ctx.netHistory, RGB(0, 145, 230), L"NET");
  }

  static void DrawDashboardAlerts(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                                  int x, int y, int w, int h) {
    DrawGroupbox(dc, c, x, y, w, h, L"ALERTS / NOTIFICATIONS", c.fonts->menuFont);
    RECT body = R(c, x + 8, y + 14, w - 20, h - 24);
    Fill(dc, body, kWin98ConsoleBg);
    Win98Bevel(dc, body, true);
    const std::size_t limit = ctx.logs ? (ctx.livePaused
        ? (std::min)(ctx.pausedAtCount, ctx.logs->size()) : ctx.logs->size()) : 0;
    int lineY = y + 20;
    int count = 0;
    for (int i = static_cast<int>(limit) - 1; i >= 0 && count < 8; --i) {
      const auto& entry = (*ctx.logs)[static_cast<std::size_t>(i)];
      if (entry.level != LogLevel::Warn && entry.level != LogLevel::Error && entry.level != LogLevel::Critical) continue;
      DrawConsoleLine(dc, c, x + 14, lineY, w - 38, 20, entry.time, entry.severity,
                      entry.message, c.fonts->logFont);
      lineY += 22;
      ++count;
      if (lineY + 20 > y + h - 8) break;
    }
    if (count == 0) {
      Text(dc, body, L"NO ACTIVE ALERTS", c.fonts->menuFont, RGB(0, 170, 0),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  static void DrawDashboardAi(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                              int x, int y, int w, int h) {
    DrawGroupbox(dc, c, x, y, w, h, L"AI CONTEXT ENGINE", c.fonts->menuFont);
    RECT body = R(c, x + 8, y + 14, w - 20, h - 24);
    Fill(dc, body, kWin98ConsoleBg);
    Win98Bevel(dc, body, true);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const ScramState* scram = ctx.scram;
    const std::array<std::wstring, 4> rows {
      L"Risk score: " + std::to_wstring(scram ? scram->riskScore : 0) + L"/100",
      L"Processes: " + (s.processSampleValid ? std::to_wstring(s.processCount) : L"--"),
      std::wstring(L"Security: ") + (s.selfSignatureValid > 0 ? L"verified" : s.selfSignatureValid == 0 ? L"check failed" : L"unavailable"),
      scram ? ShortText(scram->headline, 38) : L"Waiting for telemetry"
    };
    int rowY = y + 22;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
      Text(dc, R(c, x + 18, rowY, w - 40, 22), rows[static_cast<std::size_t>(i)], c.fonts->logFont,
           i == 0 && scram && scram->currentSeverity >= 2 ? kWin98Red : RGB(0, 205, 0),
           DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      rowY += 28;
    }
  }

  static void DrawDashboardScram(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                                int x, int y, int w, int h) {
    DrawGroupbox(dc, c, x, y, w, h, L"SCRAM!", c.fonts->menuFont);
    RECT body = R(c, x + 8, y + 14, w - 20, h - 24);
    Fill(dc, body, kWin98ConsoleBg);
    Win98Bevel(dc, body, true);
    const ScramState* scram = ctx.scram;
    const int risk = scram ? scram->riskScore : 0;
    const COLORREF riskColor = risk >= 70 ? kWin98Red : risk >= 40 ? RGB(210, 140, 0) : RGB(0, 190, 0);
    Text(dc, R(c, x + 14, y + 24, w - 32, 34), L"SCRAM!", c.fonts->titleBar, kWin98Red,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, x + 14, y + 60, w - 32, 24), L"RISK " + std::to_wstring(risk) + L" / 100",
         c.fonts->menuFont, riskColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const int btnW = (w - 42) / 2;
    Win98Button(dc, c, x + 14, y + h - 48, btnW, 26, L"TEST", ctx.pressedButton == 200);
    RECT real = R(c, x + 20 + btnW, y + h - 48, btnW, 26);
    Fill(dc, real, RGB(255, 205, 205));
    Win98Bevel(dc, real, ctx.pressedButton != 201);
    Text(dc, real, L"REAL", c.fonts->menuFont, kWin98Red,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawDashboard(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    constexpr int leftX = 8;
    constexpr int leftW = 780;
    constexpr int rightX = 796;
    constexpr int rightW = 732;
    DrawDashboardLog(dc, c, ctx, leftX, 94, leftW, 370);
    DrawDashboardOverview(dc, c, ctx, rightX, 94, rightW, 370);
    DrawDashboardTasks(dc, c, ctx, leftX, 474, leftW, 266);
    DrawDashboardGraphs(dc, c, ctx, rightX, 474, rightW, 266);
    DrawDashboardAlerts(dc, c, ctx, 8, 750, 724, 232);
    DrawDashboardAi(dc, c, ctx, 742, 750, 468, 232);
    DrawDashboardScram(dc, c, ctx, 1220, 750, 308, 232);
  }
