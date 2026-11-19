#pragma once
  static const Snapshot& SnapshotOrDefault(const CoreMonitorThemeContext& ctx) {
    static const Snapshot fallback {};
    return ctx.snapshot ? *ctx.snapshot : fallback;
  }

  static void DrawMetricCard(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx,
                             int x, const std::wstring& title, const std::wstring& value,
                             const std::wstring& subLeft, const std::wstring& subRight,
                             const std::vector<double>* history, double maxValue, bool bar, bool isPercentage = false) {
    if (s_pal->useRoundedPanels) {
      DrawPanel(dc, c, x, 138, 172, 156, L"", ctx.fonts.smallText, true);
      const wchar_t* icon = title == L"CPU" ? L"cpu.png" : title == L"MEMORY" ? L"ram.png" :
        title == L"GPU" ? L"gpu.png" : L"net.png";
      const COLORREF iconTint = title == L"MEMORY" ? s_pal->accent :
        title == L"GPU" ? RGB(70, 220, 145) : s_pal->greenBright;
      DrawModernIcon(dc, c, ctx, icon, x + 13, 145, 22, iconTint);
      Text(dc, R(c, x + 40, 143, 118, 25), title, ctx.fonts.smallText, s_pal->green,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    } else {
      DrawPanel(dc, c, x, 138, 172, 156, title, ctx.fonts.smallText, true);
    }
    double valPct = PercentTextValue(value);
    COLORREF valueColor = isPercentage ? ThresholdColor(valPct) : s_pal->green;
    Text(dc, R(c, x + 20, 170, 132, 42), value, ctx.fonts.title, valueColor, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (bar) {
      DrawSegmentedBar(dc, c, R(c, x + 16, 218, 140, 24), PercentTextValue(value), 16,
        s_pal->useRoundedPanels && title == L"MEMORY" ? s_pal->accent : CLR_INVALID);
    } else {
      DrawMiniBars(dc, c, R(c, x + 14, 213, 144, 38), history, maxValue, ctx.fonts.smallText);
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
    const double refreshRate = s.displayRefreshRateHz > 0 ? static_cast<double>(s.displayRefreshRateHz) : 0.0;
    const bool cpuValid = s.cpuSampleValid;
    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const bool gpuValid = s.gpuPctValid == 1;
    const double cpu = cpuValid ? std::clamp(s.cpuPct, 0.0, 100.0) : 0.0;
    const double ram = ramValid ? std::clamp(BytesToGb(s.ramUsedBytes) * 100.0 / std::max(0.1, BytesToGb(s.ramTotalBytes)), 0.0, 100.0) : 0.0;
    const double gpu = gpuValid ? std::clamp(s.gpuPct, 0.0, 100.0) : 0.0;
    const bool modern = s_pal->useRoundedPanels;
    DrawPanel(dc, c, 288, 86, 772, 34, modern ? L"// SYSTEM OVERVIEW" : L"SYSTEM OVERVIEW",
      ctx.fonts.body, !modern);
    Text(dc, R(c, 978, 92, 72, 20), refreshRate > 0.0 ? Fixed(refreshRate, 0) + L" Hz" : L"N/A",
      ctx.fonts.smallText, s_pal->green3, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    const double cpuGhz = s.estimatedFrequencyMhz > 0.0 ? s.estimatedFrequencyMhz / 1000.0 : 0.0;
    const double ramUsed = ramValid ? BytesToGb(s.ramUsedBytes) : 0.0;
    const double ramTotal = ramValid ? BytesToGb(s.ramTotalBytes) : 0.0;
    const double vramUsed = s.gpuVramUsedBytes ? BytesToGb(s.gpuVramUsedBytes) : 0.0;

    DrawMetricCard(dc, c, ctx, 300, L"CPU", cpuValid ? Fixed(cpu, 0) + L"%" : L"N/A",
      cpuGhz > 0.0 ? Fixed(cpuGhz, 2) + L"G" : L"FREQ N/A",
      s.cpuCoreTempC > 0.0 ? Fixed(s.cpuCoreTempC, 0) + L" C" : L"TEMP N/A", ctx.cpuHistory, 100.0, false, true);
    DrawMetricCard(dc, c, ctx, 490, L"MEMORY", ramValid ? Fixed(ramUsed, 1) + L"GB" : L"N/A",
      ramValid ? L"/ " + Fixed(ramTotal, 0) + L" GB" : L"TOTAL N/A",
      ramValid ? Fixed(ram, 1) + L"%" : L"USAGE N/A", ctx.ramHistory, 100.0, true, true);
    DrawMetricCard(dc, c, ctx, 680, L"GPU", gpuValid ? Fixed(gpu, 0) + L"%" : L"N/A",
      s.gpuTempC > 0.0 ? Fixed(s.gpuTempC, 0) + L" C" : L"TEMP N/A",
      vramUsed > 0.0 ? Fixed(vramUsed, 1) + L"G VRAM" : L"VRAM N/A", ctx.gpuHistory, 100.0, false, true);
    DrawMetricCard(dc, c, ctx, 870, L"NETWORK", RateText(s.netDownBytesPerSec),
      L"DN " + RateText(s.netDownBytesPerSec), L"UP " + RateText(s.netUpBytesPerSec), ctx.netHistory, 70.0, false);

    DrawPerformanceGraph(dc, c, ctx, R(c, 292, 314, 768, 220));
    DrawProcessTable(dc, c, ctx, R(c, 288, 546, 526, 208), 5);
    DrawGpuFramePanel(dc, c, ctx, R(c, 815, 546, 245, 128));
    DrawMemoryPanel(dc, c, ctx, R(c, 815, 681, 245, 74));
  }

  static void DrawRightRail(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx) {
    if (s_pal->useRoundedPanels) {
      DrawEventStream(dc, c, ctx, R(c, 1072, 86, 428, 312));
      DrawModernStatusPanel(dc, c, ctx, R(c, 1072, 406, 428, 144));
      DrawDiss_panel(dc, c, ctx, R(c, 1072, 558, 428, 190));
      return;
    }
    DrawEventStream(dc, c, ctx, R(c, 1072, 110, 428, 312));
    DrawStatusPanel(dc, c, ctx, R(c, 1072, 428, 428, 166));
    DrawDiss_panel(dc, c, ctx, R(c, 1072, 600, 428, 148));
  }
