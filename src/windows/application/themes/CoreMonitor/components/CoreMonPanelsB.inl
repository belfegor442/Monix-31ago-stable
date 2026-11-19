#pragma once
  static void DrawStatusPanel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Outline(dc, Pad(panel, S(c,2), S(c,2), S(c,2), S(c,2)), s_pal->green5);
    Text(dc, RECT { panel.left + S(c, 14), panel.top + S(c, 6), panel.right - S(c, 12), panel.top + S(c, 30) },
      L"SYSTEM STATUS", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const bool cpuValid = s.cpuSampleValid;
    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const bool gpuValid = s.gpuPctValid == 1;
    const bool diskValid = s.diskTotalBytes > 0;
    const double cpuPct = cpuValid ? std::clamp(s.cpuPct, 0.0, 100.0) : 0.0;
    const double ramPct = ramValid ? BytesToGb(s.ramUsedBytes) * 100.0 / std::max(0.1, BytesToGb(s.ramTotalBytes)) : 0.0;
    const double gpuPct = gpuValid ? std::clamp(s.gpuPct, 0.0, 100.0) : 0.0;
    const double diskPct = diskValid ? std::clamp(s.diskPctUsed, 0.0, 100.0) : 0.0;
    const double netDownMB = s.netDownBytesPerSec > 0 ? static_cast<double>(s.netDownBytesPerSec) / (1024.0 * 1024.0) : 0.0;
    const double netPct = std::min(100.0, netDownMB * 2.0);
    const bool networkValid = s.netDownBytesPerSec > 0 || s.netUpBytesPerSec > 0 ||
      (ctx.netHistory && !ctx.netHistory->empty()) ||
      (ctx.netUploadHistory && !ctx.netUploadHistory->empty());
    struct SubStatus { const wchar_t* name; double pct; bool valid; const std::wstring detail; };
    const std::array<SubStatus, 6> subs {{
      { L"CPU", cpuPct, cpuValid, cpuValid ? Fixed(cpuPct, 0) + L"%  " + (s.cpuCoreTempC > 0.0 ? Fixed(s.cpuCoreTempC, 0) + L"C" : L"TEMP N/A") : L"DATA N/A" },
      { L"MEMORY", ramPct, ramValid, ramValid ? Fixed(ramPct, 0) + L"%  " + Fixed(BytesToGb(s.ramUsedBytes), 1) + L"/" + Fixed(BytesToGb(s.ramTotalBytes), 0) + L"GB" : L"DATA N/A" },
      { L"GPU", gpuPct, gpuValid, gpuValid ? Fixed(gpuPct, 0) + L"%  " + (s.gpuTempC > 0.0 ? Fixed(s.gpuTempC, 0) + L"C" : L"TEMP N/A") : L"DATA N/A" },
      { L"STORAGE", diskPct, diskValid, diskValid ? Fixed(diskPct, 0) + L"%  " + Fixed(BytesToGb(s.diskTotalBytes - s.diskFreeBytes), 0) + L"/" + Fixed(BytesToGb(s.diskTotalBytes), 0) + L"GB" : L"DATA N/A" },
      { L"NETWORK", netPct, networkValid, networkValid ?
        L"DN " + RateText(s.netDownBytesPerSec) + L" UP " + RateText(s.netUpBytesPerSec) : L"DATA N/A" },
      { L"SECURITY", s.selfSignatureValid == 0 ? 90.0 : 5.0, s.selfSignatureValid >= 0, s.selfSignatureValid == 0 ? L"SIGN FAIL" : s.selfSignatureValid < 0 ? L"STATUS N/A" : L"VERIFIED" }
    }};
    for (int i = 0; i < static_cast<int>(subs.size()); ++i) {
      const bool crit = subs[i].valid && subs[i].pct >= 85.0;
      const bool warn = subs[i].valid && subs[i].pct >= 65.0 && !crit;
      const wchar_t* badge = !subs[i].valid ? L"[N/A]" : crit ? L"[CRIT]" : warn ? L"[WARN]" : L"[ OK ]";
      COLORREF color = !subs[i].valid ? s_pal->textDim : crit ? s_pal->error : warn ? s_pal->warn : s_pal->green2;
      Text(dc, RECT { panel.left + S(c, 14), panel.top + S(c, 34 + i * 22), panel.left + S(c, 110), panel.top + S(c, 56 + i * 22) },
        std::wstring(subs[i].name), ctx.fonts.smallText, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, RECT { panel.left + S(c, 112), panel.top + S(c, 34 + i * 22), panel.left + S(c, 186), panel.top + S(c, 56 + i * 22) },
        badge, ctx.fonts.smallText, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, RECT { panel.left + S(c, 190), panel.top + S(c, 34 + i * 22), panel.right - S(c, 12), panel.top + S(c, 56 + i * 22) },
        subs[i].detail, ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    }
  }

  static void DrawModernStatusPanel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    DrawPanel(dc, c, 1072, 406, 428, 144, L"", ctx.fonts.smallText);
    Text(dc, RECT { panel.left + S(c, 14), panel.top + S(c, 5), panel.right - S(c, 12), panel.top + S(c, 27) },
      L"SYSTEM STATUS", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const bool diskValid = s.diskTotalBytes > 0;
    const bool netValid = s.networkSampleValid || s.netDownBytesPerSec > 0 || s.netUpBytesPerSec > 0;
    struct Item { const wchar_t* label; const wchar_t* icon; bool valid; bool warning; };
    const Item items[] = {
      { L"CPU", L"cpu.png", s.cpuSampleValid, s.cpuSampleValid && s.cpuPct >= 85.0 },
      { L"MEMORY", L"ram.png", ramValid, ramValid && BytesToGb(s.ramUsedBytes) * 100.0 / BytesToGb(s.ramTotalBytes) >= 85.0 },
      { L"GPU", L"gpu.png", s.gpuPctValid == 1, s.gpuPctValid == 1 && s.gpuPct >= 85.0 },
      { L"STORAGE", L"storage.png", diskValid, diskValid && s.diskPctUsed >= 85.0 },
      { L"NETWORK", L"net.png", netValid, false },
      { L"SECURITY", L"security.png", s.selfSignatureValid >= 0, s.selfSignatureValid == 0 }
    };
    const int colW = 132;
    for (int i = 0; i < 6; ++i) {
      const int col = i % 3;
      const int row = i / 3;
      const int x = 1088 + col * 136;
      const int y = 438 + row * 48;
      const COLORREF iconTint = !items[i].valid ? s_pal->textDim :
        items[i].warning ? s_pal->warn : s_pal->greenBright;
      DrawModernIcon(dc, c, ctx, items[i].icon, x, y + 1, 22, iconTint);
      Text(dc, R(c, x + 30, y, colW - 34, 20), items[i].label, ctx.fonts.smallText, s_pal->textPrimary,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      const wchar_t* value = !items[i].valid ? L"N/A" : items[i].warning ? L"WARNING" : L"OK";
      Text(dc, R(c, x + 30, y + 18, colW - 34, 18), value, ctx.fonts.smallText,
        !items[i].valid ? s_pal->textDim : items[i].warning ? s_pal->warn : s_pal->green2,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
  }

  struct MountedVolume {
    std::wstring root;
    std::uint64_t usedBytes = 0;
    std::uint64_t totalBytes = 0;
  };

  static const std::vector<MountedVolume>& MountedVolumeUsage() {
    static std::vector<MountedVolume> volumes;
    static ULONGLONG lastRefresh = 0;
    const ULONGLONG now = GetTickCount64();
    if (lastRefresh != 0 && now - lastRefresh < 3000) return volumes;

    volumes.clear();
    const DWORD driveMask = GetLogicalDrives();
    for (wchar_t letter = L'C'; letter <= L'Z'; ++letter) {
      const DWORD bit = 1u << (letter - L'A');
      if ((driveMask & bit) == 0) continue;
      const std::wstring root { letter, L':', L'\\' };
      if (GetDriveTypeW(root.c_str()) != DRIVE_FIXED) continue;
      ULARGE_INTEGER available {}, total {}, free {};
      if (!GetDiskFreeSpaceExW(root.c_str(), &available, &total, &free) || total.QuadPart == 0) continue;
      volumes.push_back({ root, total.QuadPart - free.QuadPart, total.QuadPart });
    }
    lastRefresh = now;
    return volumes;
  }

  static void DrawDiss_panel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& panel) {
    if (s_pal->useRoundedPanels) {
      DrawPanel(dc, c, 1072, 558, 428, 190, L"DISK USAGE", ctx.fonts.smallText);
      const auto& volumes = MountedVolumeUsage();
      const int rowCount = (std::min)(3, static_cast<int>(volumes.size()));
      for (int i = 0; i < rowCount; ++i) {
        const auto& volume = volumes[static_cast<std::size_t>(i)];
        const double totalGb = BytesToGb(volume.totalBytes);
        const double usedGb = BytesToGb(volume.usedBytes);
        const double usedPct = volume.totalBytes > 0
          ? static_cast<double>(volume.usedBytes) * 100.0 / static_cast<double>(volume.totalBytes) : 0.0;
        const int y = 596 + i * 44;
        const std::wstring label = volume.root + L"  " + Fixed(usedGb, 0) + L" GB / " + Fixed(totalGb, 0) +
          L" GB  [" + Fixed(usedPct, 0) + L"%]";
        Text(dc, R(c, 1088, y, 204, 24), label, ctx.fonts.smallText,
          usedPct >= 85.0 ? s_pal->error : usedPct >= 65.0 ? s_pal->warn : s_pal->textPrimary,
          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        const COLORREF barColor = usedPct >= 85.0 ? s_pal->error : usedPct >= 65.0 ? s_pal->warn : s_pal->greenBright;
        const RECT bar = R(c, 1300, y + 5, 184, 14);
        Fill(dc, bar, s_pal->panelDeep);
        Outline(dc, bar, s_pal->green4);
        RECT fill = bar;
        fill.left += S(c, 1);
        fill.top += S(c, 1);
        fill.bottom -= S(c, 1);
        fill.right = fill.left + static_cast<int>((bar.right - bar.left - S(c, 2)) * std::clamp(usedPct, 0.0, 100.0) / 100.0);
        if (fill.right > fill.left) Fill(dc, fill, barColor);
      }
      if (volumes.empty()) {
        Text(dc, R(c, 1088, 600, 396, 28), L"NO FIXED VOLUMES DETECTED", ctx.fonts.smallText,
          s_pal->textDim, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      }
      return;
    }
    Fill(dc, panel, s_pal->panel);
    Outline(dc, panel, s_pal->green3);
    Outline(dc, Pad(panel, S(c,2), S(c,2), S(c,2), S(c,2)), s_pal->green5);
    Text(dc, RECT { panel.left + S(c, 14), panel.top + S(c, 6), panel.right - S(c, 12), panel.top + S(c, 30) },
      L"DISK USAGE", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const Snapshot& s = SnapshotOrDefault(ctx);
    const bool diskValid = s.diskTotalBytes > 0;
    const double diskPct = diskValid ? std::clamp(s.diskPctUsed, 0.0, 100.0) : 0.0;
    const double diskUsedGB = diskValid ? BytesToGb(s.diskTotalBytes - s.diskFreeBytes) : 0.0;
    const double diskTotalGB = diskValid ? BytesToGb(s.diskTotalBytes) : 0.0;
    const std::array<std::wstring, 3> labels {
      diskValid ? L"C:\\  " + Fixed(diskUsedGB, 0) + L" / " + Fixed(diskTotalGB, 0) + L" GB [" + Fixed(diskPct, 0) + L"%]" : L"STORAGE DATA N/A",
      L"READ.." + RateText(s.diskReadBytesPerSec),
      L"WRITE." + RateText(s.diskWriteBytesPerSec)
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

  static bool LogMatchesFilter(LogFilter filter, const LogEntry& entry) {
    const std::wstring level = LowerLogText(entry.severity);
    switch (filter) {
      case LogFilter::Warn: return level == L"warning" || level == L"warn";
      case LogFilter::Net: return entry.domain == L"NETWORK" || entry.module == L"NETWORK";
      case LogFilter::Crit: return level == L"critical" || level == L"fatal";
      case LogFilter::Err: return level == L"error";
      case LogFilter::Kernel: return entry.domain == L"KERNEL" || entry.module == L"KERNEL";
      case LogFilter::Info: return level == L"info";
      case LogFilter::All: default: return true;
    }
  }

  static std::wstring LogFilterName(int filter) {
    switch (static_cast<LogFilter>(std::clamp(filter, 0, static_cast<int>(LogFilter::Info)))) {
      case LogFilter::Warn: return L"WARN";
      case LogFilter::Net: return L"NETWORK";
      case LogFilter::Crit: return L"CRITICAL";
      case LogFilter::Err: return L"ERROR";
      case LogFilter::Kernel: return L"KERNEL";
      case LogFilter::Info: return L"INFO";
      case LogFilter::All: default: return L"ALL";
    }
  }

  static std::wstring LowerLogText(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(),
      [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
    return value;
  }

  static bool ContainsLogText(const std::wstring& value, const std::wstring& query) {
    if (query.empty()) return true;
    return LowerLogText(value).find(LowerLogText(query)) != std::wstring::npos;
  }

  static bool LogMatchesSearch(const LogEntry& entry, const std::wstring& query) {
    if (query.empty()) return true;
    std::wstring searchable = entry.fullTimestamp + L" " + entry.time + L" " +
      entry.domain + L" " + entry.severity + L" " + entry.module + L" " +
      entry.service + L" " + entry.message + L" " + entry.metadata + L" " +
      std::to_wstring(entry.processId) + L" " + std::to_wstring(entry.threadId) + L" " +
      std::to_wstring(entry.eventId);
    std::wistringstream tokens(query);
    std::wstring token;
    while (tokens >> token) {
      const std::size_t colon = token.find(L':');
      if (colon != std::wstring::npos && colon > 0 && colon + 1 < token.size()) {
        const std::wstring key = LowerLogText(token.substr(0, colon));
        const std::wstring value = token.substr(colon + 1);
        if (key == L"source" && !ContainsLogText(entry.domain + L" " + entry.module + L" " + entry.service, value)) return false;
        else if (key == L"category" && !ContainsLogText(entry.domain, value)) return false;
        else if (key == L"level" && !ContainsLogText(entry.severity, value)) return false;
        else if (key == L"module" && !ContainsLogText(entry.module, value)) return false;
        else if (key == L"pid" && !ContainsLogText(std::to_wstring(entry.processId), value)) return false;
        else if (key == L"date" && !ContainsLogText(entry.fullTimestamp, value)) return false;
        else if (key == L"from" &&
                 entry.fullTimestamp.substr(0, 10) < value) return false;
        else if (key == L"to" &&
                 entry.fullTimestamp.substr(0, 10) > value) return false;
        else if (key != L"source" && key != L"category" && key != L"level" &&
                 key != L"module" && key != L"pid" && key != L"date" &&
                 key != L"from" && key != L"to" &&
                 !ContainsLogText(searchable, token)) return false;
      } else if (!ContainsLogText(searchable, token)) {
        return false;
      }
    }
    return true;
  }

  static COLORREF LogSeverityColor(const std::wstring& severity) {
    const std::wstring level = LowerLogText(severity);
    if (level == L"trace") return s_pal->textDim;
    if (level == L"debug") return s_pal->green4;
    if (level == L"info") return s_pal->green2;
    if (level == L"notice") return RGB(72, 190, 210);
    if (level == L"warning" || level == L"warn") return s_pal->warn;
    if (level == L"error") return RGB(255, 145, 72);
    if (level == L"critical") return s_pal->error;
    if (level == L"fatal") return RGB(255, 48, 44);
    return s_pal->green2;
  }

  static std::vector<const LogEntry*> FilteredLogEntries(const CoreMonitorThemeContext& ctx) {
    std::vector<const LogEntry*> filtered;
    if (!ctx.logs) return filtered;
    const std::size_t available = ctx.livePaused
      ? (std::min)(ctx.pausedAtCount, ctx.logs->size()) : ctx.logs->size();
    const auto filter = static_cast<LogFilter>(std::clamp(ctx.activeFilter, 0, static_cast<int>(LogFilter::Info)));
    filtered.reserve(available);
    for (std::size_t i = 0; i < available; ++i) {
      const LogEntry& entry = (*ctx.logs)[i];
      if (LogMatchesFilter(filter, entry) && LogMatchesSearch(entry, ctx.logSearchQuery)) filtered.push_back(&entry);
    }
    return filtered;
  }

  static std::vector<std::wstring> BuildLogRows(const CoreMonitorThemeContext& ctx, int maxRows) {
    std::vector<std::wstring> rows;
    const auto entries = FilteredLogEntries(ctx);
    const int total = static_cast<int>(entries.size());
    const int scroll = std::clamp(ctx.logScroll, 0, (std::max)(0, total - maxRows));
    const int end = total - scroll;
    const int begin = (std::max)(0, end - maxRows);
    rows.reserve(static_cast<std::size_t>(end - begin));
    for (int i = begin; i < end; ++i) {
      const LogEntry& e = *entries[static_cast<std::size_t>(i)];
      std::wstring time = e.time.empty() ? L"--:--:--.---" : e.time;
      const std::size_t dateSeparator = time.find_last_of(L' ');
      if (dateSeparator != std::wstring::npos) time.erase(0, dateSeparator + 1);
      const std::size_t isoSeparator = time.find_last_of(L'T');
      if (isoSeparator != std::wstring::npos) time.erase(0, isoSeparator + 1);
      rows.push_back(PadRight(time, 12) + L"  [" + PadRight(e.severity.empty() ? L"INFO" : ShortText(e.severity, 5), 5) + L"] [" +
        PadRight(ShortText(e.module.empty() ? e.domain : e.module, 15), 15) + L"] " + e.message);
    }
    return rows;
  }

  static void DrawLogPanel(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    RECT panel = R(c, 288, 762, 1200, 176);
    Fill(dc, panel, s_pal->panel);
    if (s_pal->useRoundedPanels) {
      HPEN pen = CreatePen(PS_SOLID, 1, s_pal->green4);
      HGDIOBJ oldPen = SelectObject(dc, pen);
      HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
      RoundRect(dc, panel.left, panel.top, panel.right, panel.bottom, S(c, 8), S(c, 8));
      SelectObject(dc, oldBrush);
      SelectObject(dc, oldPen);
      DeleteObject(pen);
    } else {
      Outline(dc, panel, s_pal->green3);
      Outline(dc, Pad(panel, S(c,1), S(c,1), S(c,1), S(c,1)), s_pal->green5);
    }
    if (s_pal->useRoundedPanels) {
      Text(dc, R(c, 300, 768, 60, 24), L"LOGS", ctx.fonts.smallText, s_pal->green,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      const std::array<const wchar_t*, 6> chips { L"ALL", L"INFO", L"DEBUG", L"WARN", L"ERROR", L"CRITICAL" };
      int chipX = 354;
      for (int i = 0; i < static_cast<int>(chips.size()); ++i) {
        const int chipW = i == 5 ? 72 : 54;
        RECT chip = R(c, chipX, 768, chipW, 20);
        Fill(dc, chip, i == 0 ? s_pal->green4 : s_pal->panelDeep);
        Outline(dc, chip, i == 0 ? s_pal->green3 : s_pal->green5);
        Text(dc, chip, chips[i], ctx.fonts.smallText, i == 0 ? s_pal->greenBright : s_pal->textSecondary,
          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        chipX += chipW + 4;
      }
      auto drawField = [&](int x, int w, const wchar_t* label) {
        RECT field = R(c, x, 768, w, 20);
        Fill(dc, field, s_pal->panelDeep);
        Outline(dc, field, s_pal->green5);
        Text(dc, Pad(field, S(c, 4), S(c, 2), S(c, 4), S(c, 2)), label, ctx.fonts.smallText, s_pal->textSecondary,
          DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      };
      drawField(760, 300, L"SEARCH LOGS...");
      drawField(1070, 160, L"SOURCE (ALL)  \u25BC");
      drawField(1238, 160, L"TIME (ALL)  \u25BC");
      Text(dc, R(c, 1410, 768, 64, 20), L"CLEAR", ctx.fonts.smallText, s_pal->textSecondary,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    } else {
      Text(dc, R(c, 292, 770, 180, 24), L"LOGS [ALL]", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, R(c, 1210, 770, 180, 24), L"(F1=DEBUG) (F5=CLEAR)", ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    const auto rows = BuildLogRows(ctx, 7);
    if (rows.empty()) {
      Text(dc, R(c, 292, 796, 1188, 120), L"NO LOG ENTRIES", ctx.fonts.smallText, s_pal->green3,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    Line(dc, X(c, 292), Y(c, 792), X(c, 1480), Y(c, 792), s_pal->green5, 1, PS_DOT);
    if (!s_pal->useRoundedPanels) {
      int infoCount = 0, warnCount = 0, errCount = 0;
      for (const auto& r : rows) {
        if (r.find(L"WARN") != std::wstring::npos) ++warnCount;
        else if (r.find(L"ERROR") != std::wstring::npos) ++errCount;
        else ++infoCount;
      }
      RECT infoBar = R(c, 1220, 773, 80, 16);
      RECT warnBar = R(c, 1308, 773, 50, 16);
      RECT errBar = R(c, 1366, 773, 40, 16);
      if (infoCount > 0) { Fill(dc, infoBar, s_pal->panelSoft); Text(dc, infoBar, L"I:" + std::to_wstring(infoCount), ctx.fonts.smallText, s_pal->green2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false); }
      if (warnCount > 0) { Fill(dc, warnBar, s_pal->healthWarn); Text(dc, warnBar, L"W:" + std::to_wstring(warnCount), ctx.fonts.smallText, s_pal->warn, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false); }
      if (errCount > 0) { Fill(dc, errBar, s_pal->healthCrit); Text(dc, errBar, L"E:" + std::to_wstring(errCount), ctx.fonts.smallText, s_pal->error, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX, false); }
    }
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
      L"DISK " + RateText(s.diskReadBytesPerSec) + L"/" + RateText(s.diskWriteBytesPerSec),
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
