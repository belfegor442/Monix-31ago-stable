#pragma once
  static void DrawProcessTable(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel, int rows) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 6), panel.right - S(c, 12), panel.top + S(c, 30) },
      L"TOP PROCESSES", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const int y0 = panel.top + S(c, 34);
    Text(dc, RECT { panel.left + S(c, 18), y0, panel.right - S(c, 8), y0 + S(c, 22) },
      L"PID    PROCESS          CPU%   RAM      GPU%   STATUS", ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Line(dc, panel.left + S(c, 14), y0 + S(c, 25), panel.right - S(c, 14), y0 + S(c, 25), s_pal->green5, 1, PS_DOT);

    std::vector<ProcessInfo> processes = SnapshotOrDefault(ctx).processes;
    if (processes.empty()) {
      processes = FallbackProcesses();
    }
    std::sort(processes.begin(), processes.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
      return (a.cpuPct + a.gpuPct) > (b.cpuPct + b.gpuPct);
    });
    for (int i = 0; i < rows && i < static_cast<int>(processes.size()); ++i) {
      const ProcessInfo& p = processes[i];
      COLORREF bgColor = (i % 2 == 0) ? s_pal->panel : s_pal->panelSoft;
      RECT rowBg = { panel.left + S(c, 12), y0 + S(c, 28 + i * 23) - S(c, 2), panel.right - S(c, 8), y0 + S(c, 28 + i * 23) + S(c, 21) };
      Fill(dc, rowBg, bgColor);
      std::wostringstream row;
      row << std::setw(5) << p.pid << L"  "
          << std::left << std::setw(14) << ShortText(p.name, 14) << std::right
          << std::setw(5) << Fixed(p.cpuPct, 1) << L"  "
          << std::setw(7) << FormatBytes(p.ramBytes) << L"  "
          << std::setw(3) << Fixed(p.gpuPct, 0) << L"    "
          << (p.status.empty() ? L"RUNNING" : p.status);
      COLORREF statusColor = s_pal->green;
      if (p.cpuPct > 50.0) statusColor = s_pal->warn;
      if (p.cpuPct > 80.0) statusColor = s_pal->error;
      Text(dc, RECT { panel.left + S(c, 18), y0 + S(c, 28 + i * 23), panel.right - S(c, 8), y0 + S(c, 50 + i * 23) },
        row.str(), ctx.fonts.smallText, statusColor, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    Text(dc, RECT { panel.right - S(c, 190), panel.bottom - S(c, 28), panel.right - S(c, 20), panel.bottom - S(c, 6) },
      L"VIEW ALL (ENTER)", ctx.fonts.smallText, s_pal->green, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawGpuFramePanel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 6), panel.right - S(c, 10), panel.top + S(c, 28) },
      L"GPU FRAME TIME", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const double frame = SnapshotOrDefault(ctx).frameTimeMs > 0.01 ? SnapshotOrDefault(ctx).frameTimeMs : 3.82;
    const int refreshRate = SnapshotOrDefault(ctx).displayRefreshRateHz > 0 ? SnapshotOrDefault(ctx).displayRefreshRateHz : 60;
    const double maxFrameMs = 1000.0 / static_cast<double>(refreshRate);
    const double fps = frame > 0.01 ? 1000.0 / frame : 0.0;
    const bool frameOk = frame <= maxFrameMs;
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 28), panel.right - S(c, 12), panel.top + S(c, 52) },
      Fixed(frame, 2) + L" ms", ctx.fonts.title, frameOk ? s_pal->green : s_pal->error, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 52), panel.right - S(c, 12), panel.top + S(c, 70) },
      Fixed(fps, 1) + L" FPS  GPU " + Fixed(SnapshotOrDefault(ctx).gpuPct > 0 ? SnapshotOrDefault(ctx).gpuPct : 42.0, 0) + L"%",
      ctx.fonts.smallText, frameOk ? s_pal->green3 : s_pal->warn, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT graph = { panel.left + S(c, 12), panel.top + S(c, 72), panel.right - S(c, 12), panel.bottom - S(c, 16) };
    Fill(dc, graph, s_pal->chartBg);
    Outline(dc, graph, s_pal->green4);
    DrawGeneratedLine(dc, graph, 45.0, static_cast<int>(ctx.frameCount % 20));
    Text(dc, RECT { panel.right - S(c, 80), graph.top - S(c, 6), panel.right - S(c, 12), graph.top + S(c, 12) },
      Fixed(maxFrameMs, 1) + L"ms", ctx.fonts.smallText, s_pal->green3, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static void DrawMemoryPanel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const double used = s.ramUsedBytes ? BytesToGb(s.ramUsedBytes) : 11.8;
    const double total = s.ramTotalBytes ? BytesToGb(s.ramTotalBytes) : 32.0;
    const double pct = std::clamp(used * 100.0 / std::max(0.1, total), 0.0, 100.0);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 5), panel.right - S(c, 12), panel.top + S(c, 28) },
      L"MEMORY USAGE", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 31), panel.right - S(c, 12), panel.top + S(c, 54) },
      Fixed(used, 1) + L"/" + Fixed(total, 0) + L"GB " + Fixed(pct, 0) + L"%", ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    DrawSegmentedBar(dc, c, RECT { panel.left + S(c, 14), panel.bottom - S(c, 18), panel.right - S(c, 14), panel.bottom - S(c, 8) }, pct, 22);
  }

  static std::vector<std::wstring> SampleEventRows() {
    return {
      L"22:59 [I] PROC  chrome.exe started",
      L"22:59 [I] MEM   alloc +84 MB",
      L"22:59 [D] GPU   queue submitted",
      L"22:59 [W] NET   latency high",
      L"22:59 [I] SHADER cache hit",
      L"22:59 [I] SYS   telemetry updated",
      L"22:59 [D] TASKS 2 procs updated",
      L"22:59 [I] SEC   heuristic scan done",
      L"22:59 [W] DISK  usage above 85%",
      L"22:59 [I] NET   connection ok",
      L"22:59 [D] GPU   frame: 3.82 ms",
      L"22:59 [I] SYS   backup done"
    };
  }

  static std::vector<std::wstring> BuildEventRows(const CoreMonitorThemeContext& ctx, int maxRows) {
    std::vector<std::wstring> rows;
    if (ctx.logs && !ctx.logs->empty()) {
      const int total = static_cast<int>(ctx.logs->size());
      const int scroll = std::clamp(ctx.logScroll, 0, (std::max)(0, total - maxRows));
      const int end = total - scroll;
      const int begin = (std::max)(0, end - maxRows);
      for (int i = begin; i < end; ++i) {
        const LogEntry& e = (*ctx.logs)[i];
      std::wstring time = e.time.empty() ? ClockText() : e.time;
      if (time.size() > 5) {
        time = time.substr(time.size() - 5);
      }
        std::wstring sev = e.severity.empty() ? L"I" : e.severity;
        if (sev.size() > 1) {
          sev = sev.substr(0, 1);
        }
        std::wstring dom = e.domain.empty() ? L"SYS" : ShortText(e.domain, 5);
        rows.push_back(time + L" [" + sev + L"] " + PadRight(dom, 5) + L" " + ShortText(e.message, 22));
      }
    }
    if (rows.empty()) {
      rows = SampleEventRows();
    }
    if (static_cast<int>(rows.size()) > maxRows) {
      rows.erase(rows.begin(), rows.end() - maxRows);
    }
    return rows;
  }

  static void DrawEventStream(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Outline(dc, Pad(panel, S(c,2), S(c,2), S(c,2), S(c,2)), s_pal->green5);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 8), panel.right - S(c, 12), panel.top + S(c, 34) },
      ctx.livePaused ? L"EVENT STREAM [PAUSED]" : L"EVENT STREAM [LIVE]", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const auto rows = BuildEventRows(ctx, 13);
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
      COLORREF color = SeverityColor(rows[i]);
      Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 38 + i * 20), panel.right - S(c, 12), panel.top + S(c, 58 + i * 20) },
        rows[i], ctx.fonts.smallText, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    Text(dc, RECT { panel.left + S(c, 12), panel.bottom - S(c, 28), panel.right - S(c, 12), panel.bottom - S(c, 8) },
      L"VIEW ALL (ENTER)", ctx.fonts.smallText, s_pal->green3, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

