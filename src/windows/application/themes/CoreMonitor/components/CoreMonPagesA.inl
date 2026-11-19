#pragma once
  static void DrawTaskManagerPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    std::vector<ProcessInfo> processes = s.processes;
    std::sort(processes.begin(), processes.end(), [](const ProcessInfo& a, const ProcessInfo& b) {
      return (a.cpuPct + a.gpuPct) > (b.cpuPct + b.gpuPct);
    });
    double totalCpu = 0.0, totalRam = 0.0;
    for (const auto& p : processes) { totalCpu += p.cpuPct; totalRam += BytesToGb(p.ramBytes); }
    const int pad = S(c, 16);
    RECT summaryBar = Pad(main, pad, S(c, 54), pad, main.bottom - main.top - S(c, 80));
    summaryBar.bottom = summaryBar.top + S(c, 26);
    Fill(dc, summaryBar, s_pal->panelDeep);
    Text(dc, Pad(summaryBar, S(c, 6), 0, S(c, 6), 0),
      processes.empty() ? L"PROCESS DATA UNAVAILABLE" :
        L"PROCESSES: " + std::to_wstring(processes.size()) + L"   TOTAL CPU: " + Fixed(totalCpu, 1) +
          L"%   TOTAL RAM: " + Fixed(totalRam, 1) + L" GB",
      ctx.fonts.smallText, processes.empty() ? s_pal->textDim : s_pal->green2,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    RECT table = Pad(main, pad, S(c, 86), pad, S(c, 20));
    DrawProcessTable(dc, c, ctx, table, 18);
  }

  static void DrawHardwarePage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    const int gap = 14;
    const int left = main.left + S(c, 16);
    const int top = main.top + S(c, 62);
    const int panelW = (static_cast<int>(main.right - main.left) - S(c, 48)) / 2;
    const int panelH = (static_cast<int>(main.bottom - main.top) - S(c, 92)) / 2;
    const int right = left + panelW + S(c, gap);
    const int bottom = top + panelH + S(c, gap);

    const RECT cpuPanel = R(c, static_cast<int>((left - c.rect.left) / c.scaleX),
      static_cast<int>((top - c.rect.top) / c.scaleY),
      static_cast<int>(panelW / c.scaleX), static_cast<int>(panelH / c.scaleY));
    const RECT memPanel = R(c, static_cast<int>((right - c.rect.left) / c.scaleX),
      static_cast<int>((top - c.rect.top) / c.scaleY),
      static_cast<int>(panelW / c.scaleX), static_cast<int>(panelH / c.scaleY));
    const RECT gpuPanel = R(c, static_cast<int>((left - c.rect.left) / c.scaleX),
      static_cast<int>((bottom - c.rect.top) / c.scaleY),
      static_cast<int>(panelW / c.scaleX), static_cast<int>(panelH / c.scaleY));
    const RECT diskPanel = R(c, static_cast<int>((right - c.rect.left) / c.scaleX),
      static_cast<int>((bottom - c.rect.top) / c.scaleY),
      static_cast<int>(panelW / c.scaleX), static_cast<int>(panelH / c.scaleY));

    const int x1 = static_cast<int>((left - c.rect.left) / c.scaleX);
    const int y1 = static_cast<int>((top - c.rect.top) / c.scaleY);
    const int x2 = static_cast<int>((right - c.rect.left) / c.scaleX);
    const int y2 = static_cast<int>((bottom - c.rect.top) / c.scaleY);
    const int w = static_cast<int>(panelW / c.scaleX);
    const int h = static_cast<int>(panelH / c.scaleY);
    DrawPanel(dc, c, x1, y1, w, h, L"CPU / THERMAL", ctx.fonts.smallText);
    DrawPanel(dc, c, x2, y1, w, h, L"PHYSICAL MEMORY", ctx.fonts.smallText);
    DrawPanel(dc, c, x1, y2, w, h, L"GRAPHICS PROCESSOR", ctx.fonts.smallText);
    DrawPanel(dc, c, x2, y2, w, h, L"STORAGE / DISK I/O", ctx.fonts.smallText);

    const auto drawField = [&](const RECT& panel, int row, const std::wstring& label,
                               const std::wstring& value, COLORREF color = 0) {
      const int px = panel.left + S(c, 12);
      const int py = panel.top + S(c, 34) + row * S(c, 25);
      const int pw = static_cast<int>(panel.right - panel.left) - S(c, 24);
      const std::wstring text = label + L"  " + value;
      Text(dc, RECT { px, py, px + pw, py + S(c, 22) }, text, ctx.fonts.smallText,
        color == 0 ? s_pal->green2 : color,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    };

    const std::wstring cpuName = s.cpuBrand[0] ? Utf8ToWide(s.cpuBrand) : L"NOT REPORTED";
    const std::wstring cpuCores = s.cpuCores > 0 && s.cpuLogicalCpus > 0
      ? std::to_wstring(s.cpuCores) + L" CORES / " + std::to_wstring(s.cpuLogicalCpus) + L" THREADS" : L"N/A";
    drawField(cpuPanel, 0, L"PROCESSOR", cpuName);
    drawField(cpuPanel, 1, L"TOPOLOGY", cpuCores);
    drawField(cpuPanel, 2, L"BASE CLOCK", s.cpuBaseClockMhz > 0.0 ? Fixed(s.cpuBaseClockMhz, 0) + L" MHz" : L"N/A");
    drawField(cpuPanel, 3, L"EST. CLOCK", s.estimatedFrequencyMhz > 0.0 ? Fixed(s.estimatedFrequencyMhz, 0) + L" MHz" : L"N/A");
    drawField(cpuPanel, 4, L"CORE TEMP", s.cpuCoreTempC > 0.0 ? Fixed(s.cpuCoreTempC, 1) + L" C" : L"N/A",
      s.cpuCoreTempC >= 90.0 ? s_pal->error : s_pal->green2);
    const double cpuPct = s.cpuSampleValid ? std::clamp(s.cpuPct, 0.0, 100.0) : 0.0;
    Text(dc, RECT { cpuPanel.left + S(c, 12), cpuPanel.bottom - S(c, 49),
      cpuPanel.right - S(c, 12), cpuPanel.bottom - S(c, 29) },
      s.cpuSampleValid ? L"CPU LOAD  " + Fixed(cpuPct, 1) + L"%" : L"CPU LOAD  N/A",
      ctx.fonts.smallText, s.cpuSampleValid ? s_pal->green : s_pal->textDim,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (s.cpuSampleValid) DrawSegmentedBar(dc, c,
      RECT { cpuPanel.left + S(c, 12), cpuPanel.bottom - S(c, 25), cpuPanel.right - S(c, 12), cpuPanel.bottom - S(c, 10) },
      cpuPct, 24);

    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const double ramPct = ramValid ? std::clamp(static_cast<double>(s.ramUsedBytes) * 100.0 /
      static_cast<double>(s.ramTotalBytes), 0.0, 100.0) : 0.0;
    drawField(memPanel, 0, L"INSTALLED", ramValid ? Fixed(BytesToGb(s.ramTotalBytes), 1) + L" GB" : L"N/A");
    drawField(memPanel, 1, L"IN USE", ramValid ? Fixed(BytesToGb(s.ramUsedBytes), 1) + L" GB" : L"N/A");
    drawField(memPanel, 2, L"AVAILABLE", ramValid ? Fixed(BytesToGb(s.ramAvailBytes), 1) + L" GB" : L"N/A");
    drawField(memPanel, 3, L"COMMIT", s.commitLimitBytes > 0
      ? Fixed(BytesToGb(s.commitUsedBytes), 1) + L" / " + Fixed(BytesToGb(s.commitLimitBytes), 1) + L" GB" : L"N/A");
    drawField(memPanel, 4, L"PAGE FILE", s.pageFileTotalBytes > 0
      ? Fixed(BytesToGb(s.pageFileUsedBytes), 1) + L" / " + Fixed(BytesToGb(s.pageFileTotalBytes), 1) + L" GB" : L"N/A");
    Text(dc, RECT { memPanel.left + S(c, 12), memPanel.bottom - S(c, 49),
      memPanel.right - S(c, 12), memPanel.bottom - S(c, 29) },
      ramValid ? L"MEMORY LOAD  " + Fixed(ramPct, 1) + L"%" : L"MEMORY LOAD  N/A",
      ctx.fonts.smallText, ramValid ? s_pal->green : s_pal->textDim,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (ramValid) DrawSegmentedBar(dc, c,
      RECT { memPanel.left + S(c, 12), memPanel.bottom - S(c, 25), memPanel.right - S(c, 12), memPanel.bottom - S(c, 10) },
      ramPct, 24);

    const bool gpuValid = s.gpuPctValid == 1;
    const bool vramValid = s.gpuVramTotalBytes > 0;
    drawField(gpuPanel, 0, L"DEVICE", s.gpuModel.empty() ? L"N/A" : s.gpuModel);
    drawField(gpuPanel, 1, L"DRIVER", s.gpuDriverVersion.empty() ? L"N/A" : s.gpuDriverVersion);
    drawField(gpuPanel, 2, L"TEMPERATURE", s.gpuTempC > 0.0 ? Fixed(s.gpuTempC, 1) + L" C" : L"N/A",
      s.gpuTempC >= 85.0 ? s_pal->error : s_pal->green2);
    drawField(gpuPanel, 3, L"VRAM", vramValid
      ? Fixed(BytesToGb(s.gpuVramUsedBytes), 1) + L" / " + Fixed(BytesToGb(s.gpuVramTotalBytes), 1) + L" GB" : L"N/A");
    drawField(gpuPanel, 4, L"FAN / POWER", s.gpuFanRpm > 0 || s.gpuPowerWatts > 0.0
      ? (s.gpuFanRpm > 0 ? std::to_wstring(s.gpuFanRpm) + L" RPM" : L"FAN N/A") +
        L" / " + (s.gpuPowerWatts > 0.0 ? Fixed(s.gpuPowerWatts, 1) + L" W" : L"POWER N/A") : L"N/A");
    Text(dc, RECT { gpuPanel.left + S(c, 12), gpuPanel.bottom - S(c, 49),
      gpuPanel.right - S(c, 12), gpuPanel.bottom - S(c, 29) },
      gpuValid ? L"GPU LOAD  " + Fixed(s.gpuPct, 1) + L"%" : L"GPU LOAD  N/A",
      ctx.fonts.smallText, gpuValid ? s_pal->green : s_pal->textDim,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (gpuValid) DrawSegmentedBar(dc, c,
      RECT { gpuPanel.left + S(c, 12), gpuPanel.bottom - S(c, 25), gpuPanel.right - S(c, 12), gpuPanel.bottom - S(c, 10) },
      std::clamp(s.gpuPct, 0.0, 100.0), 24);

    const bool diskValid = s.diskSampleValid && s.diskTotalBytes > 0;
    drawField(diskPanel, 0, L"CAPACITY", diskValid ? Fixed(BytesToGb(s.diskTotalBytes), 1) + L" GB" : L"N/A");
    drawField(diskPanel, 1, L"FREE SPACE", diskValid ? Fixed(BytesToGb(s.diskFreeBytes), 1) + L" GB" : L"N/A");
    drawField(diskPanel, 2, L"READ RATE", s.diskSampleValid ? RateText(s.diskReadBytesPerSec) : L"N/A");
    drawField(diskPanel, 3, L"WRITE RATE", s.diskSampleValid ? RateText(s.diskWriteBytesPerSec) : L"N/A");
    drawField(diskPanel, 4, L"HEALTH / TEMP",
      s.smartHealthOk >= 0 ? (s.smartHealthOk ? L"HEALTHY" : L"CHECK REQUIRED") :
        (s.nvmeTempValid == 1 ? Fixed(s.nvmeTempC, 1) + L" C" : L"N/A"),
      s.smartHealthOk == 0 ? s_pal->error : s_pal->green2);
    (void)gap;
  }


  static void DrawSectionPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    static const std::array<const wchar_t*, kMenuCount> titles {
      L"SYSTEM / OVERVIEW", L"HARDWARE / SENSORS", L"PROCESS MANAGER", L"PERFORMANCE TELEMETRY",
      L"SYSTEM LOG", L"WINDOWS EVENTS", L"NETWORK", L"SETTINGS"
    };
    static const std::array<const wchar_t*, kMenuCount> subtitles {
      L"", L"CPU, GPU, MEMORY, THERMAL AND STORAGE TELEMETRY",
      L"ACTIVE PROCESSES SORTED BY RESOURCE USAGE",
      L"CPU, GPU, MEMORY, STORAGE AND NETWORK PERFORMANCE",
      L"AUTHENTIC SESSION LOG / SEARCH / EVENT DETAILS",
      L"SYSTEM / APPLICATION / SECURITY CHANNELS - LIVE WINDOWS RECORDS",
      L"ADAPTERS, CONNECTIONS AND TRAFFIC",
      L"THEME, DISPLAY AND SYSTEM CONFIGURATION"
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
      case 0: DrawOverview(dc, c, ctx); break;
      case 1: DrawHardwarePage(dc, c, ctx, main); break;
      case 2: DrawTaskManagerPage(dc, c, ctx, main); break;
      case 3: DrawUsagePage(dc, c, ctx, main); break;
      case 4: DrawLogRowsPage(dc, c, ctx, main); break;
      case 5: DrawEventRowsPage(dc, c, ctx, main); break;
      case 6: DrawNetworkPage(dc, c, ctx, main); break;
      case 7: DrawSettingsPage(dc, c, ctx, main); break;
      default: DrawUsagePage(dc, c, ctx, main); break;
    }
  }
