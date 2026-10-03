#pragma once
  static std::wstring StatusLine(const std::wstring& label) {
    const int target = 33;
    std::wstring out = label;
    if (static_cast<int>(out.size()) < target) {
      out.append(target - out.size(), L'.');
    }
    return out + L"[ OK ]";
  }

  static void DrawStatusPanel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Outline(dc, Pad(panel, S(c,2), S(c,2), S(c,2), S(c,2)), s_pal->green5);
    Text(dc, RECT { panel.left + S(c, 14), panel.top + S(c, 6), panel.right - S(c, 12), panel.top + S(c, 30) },
      L"SYSTEM STATUS", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const double cpuPct = PercentOr(s.cpuPct, 37.0);
    const double ramPct = s.ramTotalBytes ? BytesToGb(s.ramUsedBytes) * 100.0 / std::max(0.1, BytesToGb(s.ramTotalBytes)) : 36.8;
    const double gpuPct = PercentOr(s.gpuPct, 42.0);
    const double diskPct = s.diskPctUsed > 0.0 ? s.diskPctUsed : 48.0;
    const double gpuTemp = s.gpuTempC > 0.0 ? s.gpuTempC : 61.0;
    const double netDownMB = s.netDownBytesPerSec > 0 ? static_cast<double>(s.netDownBytesPerSec) / (1024.0 * 1024.0) : 0.0;
    const double netPct = std::min(100.0, netDownMB * 2.0);
    struct SubStatus { const wchar_t* name; double pct; const std::wstring detail; };
    const std::array<SubStatus, 6> subs {{
      { L"CPU",     cpuPct,  Fixed(cpuPct, 0) + L"%  " + Fixed(s.cpuCoreTempC > 0.0 ? s.cpuCoreTempC : 0.0, 0) + L"C" },
      { L"MEMORY",  ramPct,  Fixed(ramPct, 0) + L"%  " + (s.ramTotalBytes ? Fixed(BytesToGb(s.ramUsedBytes), 1) + L"/" + Fixed(BytesToGb(s.ramTotalBytes), 0) + L"GB" : L"") },
      { L"GPU",     gpuPct,  Fixed(gpuPct, 0) + L"%  " + Fixed(gpuTemp, 0) + L"C" },
      { L"STORAGE", diskPct, Fixed(diskPct, 0) + L"%  " + (s.diskTotalBytes ? Fixed(BytesToGb(s.diskTotalBytes - s.diskFreeBytes), 0) + L"/" + Fixed(BytesToGb(s.diskTotalBytes), 0) + L"GB" : L"") },
      { L"NETWORK", netPct,  L"DN " + RateTextShort(s.netDownBytesPerSec, 0.0) + L" UP " + RateTextShort(s.netUpBytesPerSec, 0.0) },
      { L"SECURITY", s.selfSignatureValid == 0 ? 90.0 : s.selfSignatureValid < 0 ? 50.0 : 5.0, s.selfSignatureValid == 0 ? L"SIGN FAIL" : s.selfSignatureValid < 0 ? L"UNKNOWN" : L"VERIFIED" }
    }};
    for (int i = 0; i < static_cast<int>(subs.size()); ++i) {
      const bool crit = subs[i].pct >= 85.0;
      const bool warn = subs[i].pct >= 65.0 && !crit;
      const wchar_t* badge = crit ? L"[CRIT]" : warn ? L"[WARN]" : L"[ OK ]";
      COLORREF color = crit ? s_pal->error : warn ? s_pal->warn : s_pal->green2;
      Text(dc, RECT { panel.left + S(c, 14), panel.top + S(c, 34 + i * 22), panel.left + S(c, 110), panel.top + S(c, 56 + i * 22) },
        std::wstring(subs[i].name), ctx.fonts.smallText, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, RECT { panel.left + S(c, 112), panel.top + S(c, 34 + i * 22), panel.left + S(c, 186), panel.top + S(c, 56 + i * 22) },
        badge, ctx.fonts.smallText, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, RECT { panel.left + S(c, 190), panel.top + S(c, 34 + i * 22), panel.right - S(c, 12), panel.top + S(c, 56 + i * 22) },
        subs[i].detail, ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
  }

  static void DrawDiss_panel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Outline(dc, Pad(panel, S(c,2), S(c,2), S(c,2), S(c,2)), s_pal->green5);
    Text(dc, RECT { panel.left + S(c, 14), panel.top + S(c, 6), panel.right - S(c, 12), panel.top + S(c, 30) },
      L"DISK USAGE", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const double diskPct = s.diskPctUsed > 0.0 ? s.diskPctUsed : 48.0;
    const double diskUsedGB = s.diskTotalBytes ? BytesToGb(s.diskTotalBytes - s.diskFreeBytes) : 231.0;
    const double diskTotalGB = s.diskTotalBytes ? BytesToGb(s.diskTotalBytes) : 476.0;
    const std::array<std::wstring, 3> labels {
      L"C:\\  " + Fixed(diskUsedGB, 0) + L" / " + Fixed(diskTotalGB, 0) + L" GB [" + Fixed(diskPct, 0) + L"%]",
      L"READ.." + RateTextShort(s.diskReadBytesPerSec, 0.0),
      L"WRITE." + RateTextShort(s.diskWriteBytesPerSec, 0.0)
    };
    const std::array<double, 3> pcts { diskPct,
      std::min(100.0, static_cast<double>(s.diskReadBytesPerSec) / (50.0 * 1024.0 * 1024.0) * 100.0),
      std::min(100.0, static_cast<double>(s.diskWriteBytesPerSec) / (50.0 * 1024.0 * 1024.0) * 100.0)
    };
    for (int i = 0; i < 3; ++i) {
      const int y = panel.top + S(c, 38) + i * S(c, 36);
      Text(dc, RECT { panel.left + S(c, 16), y, panel.left + S(c, 220), y + S(c, 22) }, labels[i], ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      DrawSegmentedBar(dc, c, RECT { panel.left + S(c, 225), y + S(c, 4), panel.right - S(c, 16), y + S(c, 16) }, pcts[i], 20);
    }
  }

  static std::vector<std::wstring> SampleLogRows() {
    return {
      L"22:59:38.421  [INFO ] [ProcessMonitor ] Process 'chrome.exe' (PID: 18472) started successfully.",
      L"22:59:38.742  [INFO ] [MemoryManager ] Allocated 84 MB to process 'chrome.exe' (PID: 18472).",
      L"22:59:39.105  [DEBUG] [GPUQueue      ] Command buffer submitted to graphics queue (ID: 0x7f2a).",
      L"22:59:40.225  [WARN ] [NetworkMonitor] Latency 128ms is above threshold (100ms).",
      L"22:59:40.982  [INFO ] [ShaderCache   ] Pipeline 'Base.slangp' cache hit (98.7%).",
      L"22:59:41.337  [INFO ] [Telemetry     ] System telemetry data updated successfully.",
      L"22:59:41.884  [DEBUG] [TaskManager   ] 2 processes updated. Total: 128 active.",
      L"22:59:42.201  [WARN ] [DiskMonitor   ] Drive D:\\ usage is above 85% (812 GB / 931 GB)."
    };
  }

  static std::vector<std::wstring> BuildLogRows(const CoreMonitorThemeContext& ctx, int maxRows) {
    std::vector<std::wstring> rows;
    if (ctx.logs && !ctx.logs->empty()) {
      const int total = static_cast<int>(ctx.logs->size());
      const int scroll = std::clamp(ctx.logScroll, 0, (std::max)(0, total - maxRows));
      const int end = total - scroll;
      const int begin = (std::max)(0, end - maxRows);
      for (int i = begin; i < end; ++i) {
        const LogEntry& e = (*ctx.logs)[i];
        const std::wstring time = e.time.empty() ? ClockText() : e.time;
        rows.push_back(time + L"  [" + PadRight(e.severity.empty() ? L"INFO" : ShortText(e.severity, 5), 5) + L"] [" +
          PadRight(ShortText(e.module.empty() ? e.domain : e.module, 15), 15) + L"] " + e.message);
      }
    }
    if (rows.empty()) {
      rows = SampleLogRows();
    }
    if (static_cast<int>(rows.size()) > maxRows) {
      rows.erase(rows.begin(), rows.end() - maxRows);
    }
    return rows;
  }

  static void DrawLogPanel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    RECT panel = R(c, 288, 762, 1200, 176);
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Outline(dc, Pad(panel, S(c,1), S(c,1), S(c,1), S(c,1)), s_pal->green5);
    Text(dc, R(c, 292, 770, 180, 24), L"LOGS [ALL]", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, R(c, 1210, 770, 180, 24), L"(F1=DEBUG) (F5=CLEAR)", ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const auto rows = BuildLogRows(ctx, 7);
    int infoCount = 0, warnCount = 0, errCount = 0;
    for (const auto& r : rows) {
      if (r.find(L"WARN") != std::wstring::npos) ++warnCount;
      else if (r.find(L"ERROR") != std::wstring::npos) ++errCount;
      else ++infoCount;
    }
    Line(dc, X(c, 292), Y(c, 789), X(c, 1210), Y(c, 789), s_pal->green5, 1, PS_DOT);
    RECT infoBar = R(c, 1220, 773, 80, 16);
    RECT warnBar = R(c, 1308, 773, 50, 16);
    RECT errBar = R(c, 1366, 773, 40, 16);
    if (infoCount > 0) { Fill(dc, infoBar, RGB(0, 28, 6)); Text(dc, infoBar, L"I:" + std::to_wstring(infoCount), ctx.fonts.smallText, s_pal->green2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false); }
    if (warnCount > 0) { Fill(dc, warnBar, RGB(30, 28, 4)); Text(dc, warnBar, L"W:" + std::to_wstring(warnCount), ctx.fonts.smallText, s_pal->warn, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false); }
    if (errCount > 0) { Fill(dc, errBar, RGB(30, 8, 4)); Text(dc, errBar, L"E:" + std::to_wstring(errCount), ctx.fonts.smallText, s_pal->error, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false); }
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
      COLORREF color = SeverityColor(rows[i]);
      Text(dc, R(c, 294, 798 + i * 20, 1170, 20), rows[i], ctx.fonts.logText, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
  }

  static void DrawFooter(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    RECT footer = R(c, 48, 952, 1438, 36);
    Fill(dc, footer, s_pal->panel);
    Outline(dc, footer, s_pal->green4);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const int events = ctx.counters ? ctx.counters->info + ctx.counters->debug + ctx.counters->warnings + ctx.counters->errors + ctx.counters->critical : 0;
    const int warnings = ctx.counters ? ctx.counters->warnings : 0;
    const int errors = ctx.counters ? ctx.counters->errors : 0;
    const std::array<std::wstring, 7> cells {
      L"MONIX: RUNNING",
      L"EVENTS: " + std::to_wstring(events),
      L"WARN: " + FixedWidthNumber(warnings, 3),
      L"ERR: " + FixedWidthNumber(errors, 3),
      L"DISK " + RateTextShort(s.diskReadBytesPerSec, 0.0) + L"/" + RateTextShort(s.diskWriteBytesPerSec, 0.0),
      L"FRAMES " + std::to_wstring(ctx.frameCount),
      L"READY"
    };
    const std::array<int, 8> stops { 48, 248, 448, 618, 768, 978, 1208, 1486 };
    for (int i = 1; i < static_cast<int>(stops.size()) - 1; ++i) {
      Line(dc, X(c, stops[i]), footer.top, X(c, stops[i]), footer.bottom, s_pal->green5, 1);
    }
    for (int i = 0; i < static_cast<int>(cells.size()); ++i) {
      COLORREF cellColor = s_pal->green2;
      if (i == 4) cellColor = s_pal->green;
      if (i == 6 && errors == 0) cellColor = s_pal->greenBright;
      Text(dc, RECT { X(c, stops[i] + 6), footer.top + S(c, 2), X(c, stops[i + 1] - 6), footer.bottom - S(c, 2) },
        cells[i], ctx.fonts.smallText, cellColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
  }

