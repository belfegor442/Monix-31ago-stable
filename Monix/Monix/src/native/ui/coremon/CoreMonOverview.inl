#pragma once
  static const Snapshot& SnapshotOrDefault(const CoreMonitorThemeContext& ctx) {
    static const Snapshot fallback {};
    return ctx.snapshot ? *ctx.snapshot : fallback;
  }

  static void DrawMetricCard(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                             int x, const std::wstring& title, const std::wstring& value,
                             const std::wstring& subLeft, const std::wstring& subRight,
                             const std::vector<double>* history, double maxValue, bool bar, bool isPercentage = false) {
    DrawPanel(dc, c, x, 138, 172, 156, title, ctx.fonts.smallText, true);
    double valPct = PercentTextValue(value);
    COLORREF valueColor = isPercentage ? ThresholdColor(valPct) : s_pal->green;
    Text(dc, R(c, x + 20, 170, 132, 42), value, ctx.fonts.title, valueColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (bar) {
      DrawSegmentedBar(dc, c, R(c, x + 16, 218, 140, 24), PercentTextValue(value), 16);
    } else {
      DrawMiniBars(dc, c, R(c, x + 14, 213, 144, 38), history, maxValue);
    }
    TextLine(dc, c, x + 12, 263, 72, subLeft, ctx.fonts.smallText, ctx.fonts.smallLineHeight, s_pal->green);
    Text(dc, R(c, x + 86, 263, 80, 22), subRight, ctx.fonts.smallText, s_pal->green, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  }

  static double PercentTextValue(const std::wstring& text) {
    try {
      return std::stod(text);
    } catch (const std::exception&) {
      // Non-numeric text in metric display; return 0 as safe fallback
      return 0.0;
    }
  }

  static void DrawOverview(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    const double refreshRate = s.displayRefreshRateHz > 0 ? static_cast<double>(s.displayRefreshRateHz) : 60.0;
    const double cpu = PercentOr(s.cpuPct, 37.0);
    const double ram = s.ramTotalBytes ? std::clamp(BytesToGb(s.ramUsedBytes) * 100.0 / std::max(0.1, BytesToGb(s.ramTotalBytes)), 0.0, 100.0) : 36.8;
    const double gpu = PercentOr(s.gpuPct, 42.0);
    const double diskPct = s.diskPctUsed > 0.0 ? s.diskPctUsed : 48.0;
    int critCount = 0, warnCount = 0;
    if (cpu >= 85.0) ++critCount; else if (cpu >= 65.0) ++warnCount;
    if (ram >= 85.0) ++critCount; else if (ram >= 65.0) ++warnCount;
    if (gpu >= 85.0) ++critCount; else if (gpu >= 65.0) ++warnCount;
    if (diskPct >= 85.0) ++critCount; else if (diskPct >= 65.0) ++warnCount;
    RECT healthBar = R(c, 292, 86, 768, 22);
    Fill(dc, healthBar, critCount > 0 ? s_pal->healthCrit : warnCount > 0 ? s_pal->healthWarn : s_pal->healthOk);
    const std::wstring healthText = critCount > 0 ?
      L"  " + std::to_wstring(critCount) + L" CRITICAL   " + std::to_wstring(warnCount) + L" WARNING" :
      warnCount > 0 ?
      L"  " + std::to_wstring(warnCount) + L" WARNING   ALL SYSTEMS NOMINAL" :
      L"  ALL SYSTEMS NOMINAL";
    Text(dc, R(c, 292, 86, 768, 22), healthText,
      ctx.fonts.smallText, critCount > 0 ? s_pal->error : warnCount > 0 ? s_pal->warn : s_pal->greenBright,
      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DrawPanel(dc, c, 288, 110, 772, 426, L"SYSTEM OVERVIEW", ctx.fonts.body, true);
    Text(dc, R(c, 1020, 120, 50, 20), Fixed(refreshRate, 0) + L" Hz", ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const double cpuGhz = s.estimatedFrequencyMhz > 0.0 ? s.estimatedFrequencyMhz / 1000.0 : 4.82;
    const double cpuTemp = s.cpuCoreTempC > 0.0 ? s.cpuCoreTempC : 0.0;
    const double gpuTemp = s.gpuTempC > 0.0 ? s.gpuTempC : 61.0;
    const double ramUsed = s.ramUsedBytes ? BytesToGb(s.ramUsedBytes) : 11.8;
    const double ramTotal = s.ramTotalBytes ? BytesToGb(s.ramTotalBytes) : 32.0;
    const double vramUsed = s.gpuVramUsedBytes ? BytesToGb(s.gpuVramUsedBytes) : 8.2;

    DrawMetricCard(dc, c, ctx, 300, L"CPU", Fixed(cpu, 0) + L"%", Fixed(cpuGhz, 2) + L"G", Fixed(cpuTemp, 0) + L" C", ctx.cpuHistory, 100.0, false, true);
    DrawMetricCard(dc, c, ctx, 490, L"MEMORY", Fixed(ramUsed, 1) + L"GB", L"/ " + Fixed(ramTotal, 0) + L" GB", Fixed(ram, 1) + L"%", ctx.ramHistory, 100.0, true, true);
    DrawMetricCard(dc, c, ctx, 680, L"GPU", Fixed(gpu, 0) + L"%", Fixed(gpuTemp, 0) + L" C", Fixed(vramUsed, 1) + L"G VRAM", ctx.gpuHistory, 100.0, false, true);
    DrawMetricCard(dc, c, ctx, 870, L"NETWORK", RateTextShort(s.netDownBytesPerSec, 42.8), L"DN " + RateTextShort(s.netDownBytesPerSec, 42.8), L"UP " + RateTextShort(s.netUpBytesPerSec, 8.3), ctx.netHistory, 70.0, false);

    DrawPerformanceGraph(dc, c, ctx, R(c, 292, 314, 768, 220));
    DrawProcessTable(dc, c, ctx, R(c, 288, 546, 526, 208), 5);
    DrawGpuFramePanel(dc, c, ctx, R(c, 815, 546, 245, 128));
    DrawMemoryPanel(dc, c, ctx, R(c, 815, 681, 245, 74));
  }

  static void DrawRightRail(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    DrawEventStream(dc, c, ctx, R(c, 1072, 110, 428, 312));
    DrawStatusPanel(dc, c, ctx, R(c, 1072, 428, 428, 166));
    DrawDiss_panel(dc, c, ctx, R(c, 1072, 600, 428, 148));
  }

