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
    if (processes.empty()) {
      Text(dc, RECT { panel.left + S(c, 18), y0 + S(c, 38), panel.right - S(c, 8), panel.bottom - S(c, 34) },
        L"WAITING FOR PROCESS DATA", ctx.fonts.smallText, s_pal->green3,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    if (!processes.empty()) {
      Text(dc, RECT { panel.right - S(c, 190), panel.bottom - S(c, 28), panel.right - S(c, 20), panel.bottom - S(c, 6) },
        L"VIEW ALL (ENTER)", ctx.fonts.smallText, s_pal->green, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  static void DrawGpuFramePanel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 6), panel.right - S(c, 10), panel.top + S(c, 28) },
      L"GPU FRAME TIME", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const double frame = s.frameTimeMs;
    const int refreshRate = s.displayRefreshRateHz;
    const double maxFrameMs = refreshRate > 0 ? 1000.0 / static_cast<double>(refreshRate) : 0.0;
    const double fps = frame > 0.01 ? 1000.0 / frame : 0.0;
    const bool frameOk = maxFrameMs > 0.0 && frame <= maxFrameMs;
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 28), panel.right - S(c, 12), panel.top + S(c, 52) },
      frame > 0.01 ? Fixed(frame, 2) + L" ms" : L"N/A",
      ctx.fonts.title, frame > 0.01 && maxFrameMs > 0.0 && !frameOk ? s_pal->error : s_pal->green,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 52), panel.right - S(c, 12), panel.top + S(c, 70) },
      frame > 0.01 ? Fixed(fps, 1) + L" FPS" : L"GPU FRAME DATA UNAVAILABLE",
      ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT graph = { panel.left + S(c, 12), panel.top + S(c, 72), panel.right - S(c, 12), panel.bottom - S(c, 16) };
    Fill(dc, graph, s_pal->chartBg);
    Outline(dc, graph, s_pal->green4);
    if (frame > 0.01 && maxFrameMs > 0.0) {
      Text(dc, graph, L"FRAME BUDGET", ctx.fonts.smallText, s_pal->green3,
        DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
      const double budgetPct = std::min(100.0, frame * 100.0 / maxFrameMs);
      DrawSegmentedBar(dc, c, RECT { graph.left + S(c, 12), graph.top + S(c, 30), graph.right - S(c, 12), graph.bottom - S(c, 10) }, budgetPct, 22);
    } else {
      Text(dc, graph, L"FRAME BUDGET UNAVAILABLE", ctx.fonts.smallText, s_pal->green3,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    if (maxFrameMs > 0.0) {
      Text(dc, RECT { panel.right - S(c, 80), graph.top - S(c, 6), panel.right - S(c, 12), graph.top + S(c, 12) },
        Fixed(maxFrameMs, 1) + L"ms", ctx.fonts.smallText, s_pal->green3, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  static void DrawMemoryPanel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const bool valid = s.ramSampleValid && s.ramTotalBytes > 0;
    const double used = valid ? BytesToGb(s.ramUsedBytes) : 0.0;
    const double total = valid ? BytesToGb(s.ramTotalBytes) : 0.0;
    const double pct = std::clamp(used * 100.0 / std::max(0.1, total), 0.0, 100.0);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 5), panel.right - S(c, 12), panel.top + S(c, 28) },
      L"MEMORY USAGE", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 31), panel.right - S(c, 12), panel.top + S(c, 54) },
      valid ? Fixed(used, 1) + L"/" + Fixed(total, 0) + L"GB " + Fixed(pct, 0) + L"%" : L"N/A",
      ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    DrawSegmentedBar(dc, c, RECT { panel.left + S(c, 14), panel.bottom - S(c, 18), panel.right - S(c, 14), panel.bottom - S(c, 8) }, pct, 22);
  }

  static std::wstring WindowsEventMetadataValue(
      const std::wstring& metadata, const wchar_t* key) {
    const std::size_t keyLength = std::wcslen(key);
    const std::size_t position = metadata.find(key);
    if (position == std::wstring::npos) return {};
    const std::size_t valueStart = position + keyLength;
    const std::size_t valueEnd = metadata.find(L';', valueStart);
    return metadata.substr(valueStart,
      valueEnd == std::wstring::npos ? std::wstring::npos : valueEnd - valueStart);
  }

  static bool MatchesWindowsEventSeverity(const LogEntry& entry, int filter) {
    if (filter <= 0) return true;
    const std::wstring level = LowerLogText(entry.severity);
    switch (filter) {
      case 1: return level == L"info" || level == L"notice";
      case 2: return level == L"warning" || level == L"warn";
      case 3: return level == L"error";
      case 4: return level == L"critical" || level == L"fatal";
      default: return true;
    }
  }

  static std::vector<const LogEntry*> FilteredWindowsEventEntries(
      const CoreMonitorThemeContext& ctx) {
    std::vector<const LogEntry*> selected;
    if (!ctx.logs || ctx.logs->empty()) return selected;

    std::size_t available = ctx.logs->size();
    if (ctx.livePaused && !ctx.logDemoMode) {
      available = (std::min)(available, ctx.pausedAtCount);
    }
    selected.reserve(available);

    static constexpr const wchar_t* kChannels[] = {
      L"", L"System", L"Application", L"Security"
    };
    for (std::size_t i = 0; i < available; ++i) {
      const LogEntry& entry = (*ctx.logs)[i];
      if (entry.module != L"windows-event-log") continue;
      if (!MatchesWindowsEventSeverity(entry, ctx.windowsEventSeverityFilter)) continue;
      if (ctx.windowsEventChannelFilter > 0 &&
          ctx.windowsEventChannelFilter < static_cast<int>(std::size(kChannels))) {
        if (WindowsEventMetadataValue(entry.metadata, L"channel=") !=
            kChannels[ctx.windowsEventChannelFilter]) continue;
      }
      selected.push_back(&entry);
    }
    return selected;
  }

  static std::size_t CountWindowsEventLogEntries(const CoreMonitorThemeContext& ctx) {
    return FilteredWindowsEventEntries(ctx).size();
  }

  static const wchar_t* WindowsEventChannelFilterName(int filter) {
    static constexpr const wchar_t* names[] = {
      L"ALL CHANNELS", L"SYSTEM", L"APPLICATION", L"SECURITY"
    };
    return names[std::clamp(filter, 0, 3)];
  }

  static const wchar_t* WindowsEventSeverityFilterName(int filter) {
    static constexpr const wchar_t* names[] = {
      L"ALL LEVELS", L"INFORMATION", L"WARNING", L"ERROR", L"CRITICAL"
    };
    return names[std::clamp(filter, 0, 4)];
  }

  static std::wstring FormatWindowsEventRow(const LogEntry& entry) {
    std::wstring time = WindowsEventMetadataValue(entry.metadata, L"event_time=");
    if (time.empty()) time = entry.time.empty() ? ClockText() : entry.time;

    const std::wstring level = LowerLogText(entry.severity);
    const wchar_t* severityTag = L"[I]";
    if (level == L"warning" || level == L"warn") severityTag = L"[W]";
    else if (level == L"error" || level == L"critical" || level == L"fatal") severityTag = L"[E]";
    else if (level == L"debug" || level == L"trace") severityTag = L"[D]";

    std::wstring channel = WindowsEventMetadataValue(entry.metadata, L"channel=");
    if (channel == L"Application") channel = L"APP";
    else if (channel == L"System") channel = L"SYS";
    else if (channel == L"Security") channel = L"SEC";
    if (channel.empty()) channel = entry.domain.empty() ? L"SYSTEM" : entry.domain;
    channel = ShortText(channel, 8);
    for (wchar_t& ch : channel) {
      if (ch >= L'a' && ch <= L'z') ch = static_cast<wchar_t>(ch - (L'a' - L'A'));
    }
    return time + L" " + severityTag + L" " + PadRight(channel, 8) + L" " + entry.message;
  }

  static std::vector<std::wstring> BuildEventRows(
      const CoreMonitorThemeContext& ctx, int maxRows, bool windowsEventLogOnly = false) {
    std::vector<std::wstring> rows;
    if (maxRows <= 0 || !ctx.logs || ctx.logs->empty()) return rows;

    std::size_t available = ctx.logs->size();
    if (ctx.livePaused && !ctx.logDemoMode) {
      available = (std::min)(available, ctx.pausedAtCount);
    }

    std::vector<const LogEntry*> selected;
    if (windowsEventLogOnly) {
      selected = FilteredWindowsEventEntries(ctx);
    } else {
      selected.reserve(available);
      for (std::size_t i = 0; i < available; ++i) {
        selected.push_back(&(*ctx.logs)[i]);
      }
    }

    const int total = static_cast<int>(selected.size());
    const int requestedScroll = windowsEventLogOnly ? ctx.windowsEventsScroll : ctx.logScroll;
    const int scroll = std::clamp(requestedScroll, 0, (std::max)(0, total - maxRows));
    const int end = total - scroll;
    const int begin = (std::max)(0, end - maxRows);
    rows.reserve(static_cast<std::size_t>(end - begin));

    for (int i = begin; i < end; ++i) {
      const LogEntry& entry = *selected[static_cast<std::size_t>(i)];
      if (windowsEventLogOnly) {
        rows.push_back(FormatWindowsEventRow(entry));
      } else {
        std::wstring time = entry.time.empty() ? ClockText() : entry.time;
        const std::wstring level = LowerLogText(entry.severity);
        const wchar_t* severityTag = L"[I]";
        if (level == L"warning" || level == L"warn") severityTag = L"[W]";
        else if (level == L"error" || level == L"critical" || level == L"fatal") severityTag = L"[E]";
        else if (level == L"debug" || level == L"trace") severityTag = L"[D]";
        rows.push_back(time + L" " + severityTag + L" " + entry.message);
      }
    }
    return rows;
  }

  static void DrawEventStream(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Outline(dc, Pad(panel, S(c,2), S(c,2), S(c,2), S(c,2)), s_pal->green5);
    Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 8), panel.right - S(c, 12), panel.top + S(c, 34) },
      ctx.livePaused ? L"EVENT STREAM [PAUSED]" : L"EVENT STREAM [LIVE]", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const int panelHeight = static_cast<int>((panel.bottom - panel.top) / c.scaleY);
    const int visibleRows = std::clamp((panelHeight - 78) / 22, 0, 13);
    const auto rows = BuildEventRows(ctx, visibleRows);
    if (rows.empty()) {
      Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 42), panel.right - S(c, 12), panel.bottom - S(c, 12) },
        L"NO EVENTS YET", ctx.fonts.smallText, s_pal->green3,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
      COLORREF color = SeverityColor(rows[i]);
      Text(dc, RECT { panel.left + S(c, 12), panel.top + S(c, 38 + i * 22), panel.right - S(c, 12), panel.top + S(c, 58 + i * 22) },
        rows[i], ctx.fonts.smallText, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
    Text(dc, RECT { panel.left + S(c, 12), panel.bottom - S(c, 28), panel.right - S(c, 12), panel.bottom - S(c, 8) },
      L"VIEW ALL (ENTER)", ctx.fonts.smallText, s_pal->green3, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }
