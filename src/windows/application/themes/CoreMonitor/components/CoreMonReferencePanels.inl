#pragma once
  static std::wstring RefEventSummary(const LogEntry& entry) {
    const std::wstring& message = entry.message;
    if (message.rfind(L"Process '", 0) == 0) {
      const std::size_t quote = message.find(L'\'', 9);
      if (quote != std::wstring::npos) {
        const std::wstring process = message.substr(9, quote - 9);
        if (message.find(L"started", quote) != std::wstring::npos) return process + L" started";
        if (message.find(L"exited", quote) != std::wstring::npos) return process + L" exited";
      }
    }
    if (message.rfind(L"Allocated ", 0) == 0) {
      const std::size_t mb = message.find(L" MB", 10);
      if (mb != std::wstring::npos) return L"allocation +" + message.substr(10, mb - 10) + L" MB";
    }
    if (message.find(L"Command buffer submitted") != std::wstring::npos) return L"queue submitted";
    if (message.find(L"Latency") != std::wstring::npos && message.find(L"above threshold") != std::wstring::npos)
      return L"latency above threshold";
    if (message.find(L"Pipeline") != std::wstring::npos && message.find(L"cache hit") != std::wstring::npos)
      return L"pipeline cache hit";
    if (message.find(L"telemetry") != std::wstring::npos && message.find(L"updated") != std::wstring::npos)
      return L"telemetry updated";
    if (message.find(L"processes updated") != std::wstring::npos) {
      const std::size_t end = message.find(L'.');
      return end == std::wstring::npos ? message : message.substr(0, end);
    }
    if (message.find(L"Heuristic") != std::wstring::npos && message.find(L"completed") != std::wstring::npos)
      return L"heuristic scan completed";
    const std::size_t usage = message.find(L"usage is above ");
    if (usage != std::wstring::npos) {
      const std::size_t start = usage + 15;
      const std::size_t percent = message.find(L'%', start);
      if (percent != std::wstring::npos) return L"usage above " + message.substr(start, percent - start + 1);
    }
    if (message.find(L"connection established") != std::wstring::npos) return L"connection established";
    if (message.find(L"backup completed") != std::wstring::npos) return L"backup completed";
    return message;
  }

  static void RefDrawEvents(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    RefPanel(dc, c, 1070, 82, 416, 338);
    RefText(dc, c, 1083, 96, 388, 27, ctx.livePaused ? L"EVENT STREAM [PAUSED]" : L"EVENT STREAM [LIVE]",
      RefHeadingFont(ctx), kRefGreen);
    const HFONT eventFont = RefEventFont(ctx.fonts.smallText);
    const auto entries = DashboardEventEntries(ctx);
    const int total = static_cast<int>(entries.size());
    const int scroll = std::clamp(ctx.logScroll, 0, (std::max)(0, total - 12));
    const int end = total - scroll;
    const int begin = (std::max)(0, end - 12);
    if (begin == end) {
      RefText(dc, c, 1084, 137, 386, 26, L"NO EVENTS YET", ctx.fonts.smallText, kRefDim);
    }
    for (int i = begin; i < end; ++i) {
      const LogEntry& entry = *entries[static_cast<std::size_t>(i)];
      std::wstring time = entry.time.empty() ? L"--:--:--" : entry.time;
      const auto millis = time.find(L'.');
      if (millis != std::wstring::npos) time.resize(millis);
      if (time.size() > 8) time = time.substr(time.size() - 8);
      const std::wstring severity = PadRight(ShortText(entry.severity.empty() ? L"INFO" : entry.severity, 5), 5);
      std::wstring domain = ShortText(entry.domain.empty() ? (entry.module.empty() ? L"SYSTEM" : entry.module) : entry.domain, 8);
      for (wchar_t& ch : domain) if (ch >= L'a' && ch <= L'z') ch = static_cast<wchar_t>(ch - (L'a' - L'A'));
      const int y = 127 + (i - begin) * 22;
      const COLORREF color = RefSeverityColor(entry.severity);
      RefText(dc, c, 1084, y, 74, 21, time, eventFont, kRefGreen);
      RefText(dc, c, 1160, y, 65, 21, L"[" + severity + L"]", eventFont, color);
      RefText(dc, c, 1227, y, 72, 21, domain, eventFont, color);
      RefText(dc, c, 1303, y, 181, 21, RefEventSummary(entry), eventFont, color);
    }
    RefText(dc, c, 1265, 390, 202, 22, L"VIEW ALL (ENTER)", ctx.fonts.smallText,
      ctx.dashboardActionFocus == 4 ? kRefBright : kRefGreen, DT_RIGHT);
  }

  static void RefDrawStatus(HDC dc, const Canvas& c, const Snapshot& s,
                            const CoreMonitorThemeContext& ctx) {
    RefPanel(dc, c, 1070, 430, 416, 173);
    RefText(dc, c, 1084, 436, 386, 25, L"SYSTEM STATUS", RefHeadingFont(ctx), kRefGreen);
    const bool ramOk = s.ramSampleValid && s.ramTotalBytes > 0;
    const auto& volumes = ctx.visualReferenceMode ? ReferenceFixture().volumes : MountedVolumeUsage();
    const bool storageOk = ctx.visualReferenceMode || !volumes.empty() || s.diskSampleValid || s.diskTotalBytes > 0;
    double maxDiskPct = ctx.visualReferenceMode ? 0.0 : s.diskPctUsed;
    if (!ctx.visualReferenceMode) {
      for (const auto& volume : volumes) {
        if (volume.totalBytes > 0) maxDiskPct = (std::max)(maxDiskPct,
          static_cast<double>(volume.usedBytes) * 100.0 / static_cast<double>(volume.totalBytes));
      }
    }
    const bool securityOk = s.selfSignatureValid >= 0 && s.selfHashComputed >= 0;
    const bool securityFailed = s.selfSignatureValid == 0 || s.selfHashComputed == 0;
    struct Row { const wchar_t* name; bool valid; double pct; bool failed; std::wstring data; };
    const std::array<Row, 6> rows {{
      { L"CPU", s.cpuSampleValid, s.cpuPct, false, s.cpuSampleValid ? Fixed(s.cpuPct, 0) + L"%   " + (s.cpuCoreTempC > 0 ? Fixed(s.cpuCoreTempC, 0) + L"C" : L"TEMP N/A") : L"DATA N/A" },
      { L"MEMORY", ramOk, ramOk ? BytesToGb(s.ramUsedBytes) * 100.0 / BytesToGb(s.ramTotalBytes) : 0.0, false, ramOk ? Fixed(BytesToGb(s.ramUsedBytes), 1) + L"/" + Fixed(BytesToGb(s.ramTotalBytes), 0) + L"GB" : L"DATA N/A" },
      { L"GPU", s.gpuPctValid == 1, s.gpuPct, false, s.gpuPctValid == 1 ? Fixed(s.gpuPct, 0) + L"%   " + (s.gpuTempC > 0 ? Fixed(s.gpuTempC, 0) + L"C" : L"TEMP N/A") : L"DATA N/A" },
      { L"STORAGE", storageOk, maxDiskPct, false, !volumes.empty() ? std::to_wstring(volumes.size()) + L" VOLUMES   MAX " + Fixed(maxDiskPct, 0) + L"%" : storageOk ? Fixed(s.diskPctUsed, 0) + L"%   " + Fixed(BytesToGb(s.diskTotalBytes - (std::min)(s.diskFreeBytes, s.diskTotalBytes)), 0) + L"/" + Fixed(BytesToGb(s.diskTotalBytes), 0) + L"GB" : L"DATA N/A" },
      { L"NETWORK", s.networkSampleValid, s.latencyMs >= 0 ? std::min(100.0, s.latencyMs * 0.5) : 0.0, false, s.networkSampleValid ? L"DN " + RateText(s.netDownBytesPerSec) + L" UP " + RateText(s.netUpBytesPerSec) + (s.latencyMs >= 0 ? L"  " + std::to_wstring(s.latencyMs) + L"ms" : L"") : L"DATA N/A" },
      { L"SECURITY", securityOk, 0.0, securityFailed, securityFailed ? L"INTEGRITY CHECK FAILED" : securityOk ? L"SIGNATURE/HASH OK" : L"STATUS UNKNOWN" }
    }};
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
      const int y = 463 + i * 22;
      const bool warning = rows[i].valid && rows[i].pct >= 65.0;
      const bool critical = rows[i].valid && rows[i].pct >= 85.0;
      const COLORREF stateColor = rows[i].failed || critical ? kRefBright : !rows[i].valid ? kRefDim : warning ? RGB(72, 177, 59) : kRefGreen;
      const std::wstring badge = rows[i].failed ? L"[ERROR]" : !rows[i].valid ? L"[N/A]" : critical ? L"[CRIT]" : warning ? L"[WARN]" : L"[ OK ]";
      RefText(dc, c, 1084, y, 106, 21, rows[i].name, ctx.fonts.smallText, stateColor);
      const int leaderY = Y(c, 463 + i * 22 + 11);
      const int leaderStart = X(c, 1084 + static_cast<int>(std::wcslen(rows[i].name)) * 11);
      const int leaderEnd = X(c, 1389);
      const int dot = S(c, 2);
      const int pitch = S(c, 5);
      for (int px = leaderStart; px + dot < leaderEnd; px += pitch)
        Fill(dc, RECT { px, leaderY - dot / 2, px + dot, leaderY - dot / 2 + dot }, kRefDim);
      RefText(dc, c, 1392, y, 82, 21, badge, ctx.fonts.smallText, stateColor, DT_CENTER);
    }
  }

  static void RefDrawDisks(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                           const Snapshot& s) {
    RefPanel(dc, c, 1070, 609, 416, 143);
    RefText(dc, c, 1084, 615, 385, 23, L"DISK USAGE", RefHeadingFont(ctx), kRefGreen);
    const auto& volumes = ctx.visualReferenceMode ? ReferenceFixture().volumes : MountedVolumeUsage();
    if (!volumes.empty()) {
      const int visible = (std::min)(3, static_cast<int>(volumes.size()));
      for (int i = 0; i < visible; ++i) {
        const auto& volume = volumes[static_cast<std::size_t>(i)];
        const double total = BytesToGb(volume.totalBytes);
        const double used = BytesToGb(volume.usedBytes);
        const double pct = ctx.visualReferenceMode && volume.root == L"C:\\"
          ? 48.0 : total > 0.0 ? used * 100.0 / total : 0.0;
        const int y = 642 + i * 25;
        const std::wstring label = volume.root.substr(0, 3) + L" " + Fixed(used, 0) + L" GB / " + Fixed(total, 0) + L" GB [" + Fixed(pct, 0) + L"%]";
        RefText(dc, c, 1085, y, 273, 22, label, ctx.fonts.smallText,
          pct >= 85.0 ? kRefBright : kRefGreen);
        RefBar(dc, c, 1338, y + 4, 138, 15, pct, 16, kRefGreen);
      }
      if (volumes.size() > static_cast<std::size_t>(visible)) {
        RefText(dc, c, 1085, 720, 390, 20,
          L"+ " + std::to_wstring(volumes.size() - static_cast<std::size_t>(visible)) + L" MORE - VIEW ALL (ENTER)",
          ctx.fonts.smallText, ctx.dashboardActionFocus == 3 ? kRefBright : kRefDim);
      }
    } else if (s.diskTotalBytes > 0) {
      const double pct = std::clamp(s.diskPctUsed, 0.0, 100.0);
      RefText(dc, c, 1085, 642, 214, 22,
        L"SYSTEM VOLUME " + Fixed(BytesToGb(s.diskTotalBytes - (std::min)(s.diskFreeBytes, s.diskTotalBytes)), 0) + L"/" + Fixed(BytesToGb(s.diskTotalBytes), 0) + L" GB",
        ctx.fonts.smallText, kRefGreen);
      RefBar(dc, c, 1306, 646, 168, 15, pct);
    } else {
      RefText(dc, c, 1085, 646, 385, 22, L"STORAGE DATA UNAVAILABLE", ctx.fonts.smallText, kRefDim);
    }
  }

  static void RefDrawLogs(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    RefPanel(dc, c, 278, 762, 1220, 174);
    RefText(dc, c, 291, 768, 250, 23, L"LOGS [" + LogFilterName(ctx.activeFilter) + L"]",
      RefHeadingFont(ctx), ctx.dashboardActionFocus == 1 ? kRefBright : kRefGreen);
    const auto rows = BuildLogRows(ctx, 8);
    RefText(dc, c, 1215, 768, 120, 23, L"(F1=HELP)", ctx.fonts.smallText, kRefDim, DT_RIGHT);
    RefText(dc, c, 1340, 768, 135, 23, L"(F5=CLEAR)", ctx.fonts.smallText, kRefDim, DT_RIGHT);
    Line(dc, X(c, 290), Y(c, 794), X(c, 1487), Y(c, 794), kRefLine, S(c, 2), PS_SOLID);
    if (rows.empty()) {
      RefText(dc, c, 296, 810, 1180, 24, L"NO LOG ENTRIES", ctx.fonts.smallText, kRefDim);
      return;
    }
    for (int i = 0; i < static_cast<int>(rows.size()); ++i)
      RefText(dc, c, 292, 798 + i * 17, 1192, 17, rows[static_cast<std::size_t>(i)], RefLogFont(ctx.fonts.logText),
        RefSeverityColor(rows[static_cast<std::size_t>(i)]));
  }

  static void RefDrawFooter(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const RECT footer = R(c, 47, 946, 1440, 45);
    RefPanel(dc, c, 47, 946, 1440, 45);
    const int events = ctx.counters ? ctx.counters->info + ctx.counters->debug + ctx.counters->warnings + ctx.counters->errors + ctx.counters->critical : 0;
    const int warnings = ctx.counters ? ctx.counters->warnings : 0;
    const int errors = ctx.counters ? ctx.counters->errors : 0;
    const std::array<int, 8> stops { 47, 300, 523, 721, 907, 1121, 1344, 1487 };
    const std::wstring renderer = ctx.rendererName.empty() ? L"UNAVAILABLE" : ShortText(ctx.rendererName, 15);
    const std::wstring overall = ctx.visualReferenceMode ? L"READY" :
      errors > 0 ? L"ERROR" : warnings > 0 ? L"WARNING" : L"READY";
    const std::array<std::wstring, 7> values {
      L"MONIX CORE: RUNNING", L"EVENTS: " + RefCommaNumber(events), L"WARNINGS: " + FixedWidthNumber(warnings, 2),
      L"ERRORS: " + FixedWidthNumber(errors, 2), L"UPTIME: " + Hms(ctx.appUptimeSeconds), renderer, overall
    };
    for (int i = 1; i < 7; ++i) Line(dc, X(c, stops[i]), footer.top, X(c, stops[i]), footer.bottom, kRefInnerLine);
    for (int i = 0; i < 7; ++i) {
      COLORREF color = i == 6 && errors == 0 ? kRefBright : kRefGreen;
      if (i == 2 && warnings > 0) color = kRefBright;
      if (i == 3 && errors > 0) color = kRefBright;
      RefText(dc, c, stops[i] + 4, 953, stops[i + 1] - stops[i] - 8, 30, values[i], ctx.fonts.smallText, color, DT_CENTER);
    }
  }
