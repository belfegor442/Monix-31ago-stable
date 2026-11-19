#pragma once
  static COLORREF ThresholdColor(double pct) {
    if (pct >= 85.0) return s_pal->error;
    if (pct >= 65.0) return s_pal->warn;
    return s_pal->green;
  }

  static std::wstring UsageStatus(double pct) {
    if (pct >= 85.0) return L"CRITICAL";
    if (pct >= 65.0) return L"ELEVATED";
    if (pct >= 30.0) return L"NOMINAL";
    return L"IDLE";
  }

  static void DrawUsagePage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    const bool cpuValid = s.cpuSampleValid;
    const bool gpuValid = s.gpuPctValid == 1;
    const bool ramValid = s.ramSampleValid && s.ramTotalBytes > 0;
    const bool diskValid = s.diskTotalBytes > 0;
    const bool netValid = s.networkSampleValid || s.netAdapterCount > 0 || s.tcpTableValid ||
      (ctx.netHistory && !ctx.netHistory->empty()) ||
      (ctx.netUploadHistory && !ctx.netUploadHistory->empty());
    const bool netCapacityValid = netValid && s.netPrimaryLinkSpeedBps > 0;
    const double cpu = cpuValid ? std::clamp(s.cpuPct, 0.0, 100.0) : 0.0;
    const double gpu = gpuValid ? std::clamp(s.gpuPct, 0.0, 100.0) : 0.0;
    const double ram = ramValid ? BytesToGb(s.ramUsedBytes) * 100.0 / std::max(0.1, BytesToGb(s.ramTotalBytes)) : 0.0;
    const double disk = diskValid ? std::clamp(s.diskPctUsed, 0.0, 100.0) : 0.0;
    const double netDown = netCapacityValid
      ? LinkUtilizationPercent(s.netDownBytesPerSec, s.netPrimaryLinkSpeedBps) : 0.0;
    const double netUp = netCapacityValid
      ? LinkUtilizationPercent(s.netUpBytesPerSec, s.netPrimaryLinkSpeedBps) : 0.0;
    const bool kernelQueueValid = s.schedulerSampleValid && s.processorQueueLength >= 0;
    struct UsageRow { const wchar_t* label; double value; bool valid; };
    const std::array<UsageRow, 6> rows {{
      { L"CPU UTILIZATION", cpu, cpuValid },
      { L"GPU UTILIZATION", gpu, gpuValid },
      { L"MEMORY PRESSURE", ram, ramValid },
      { L"DISK OCCUPANCY", disk, diskValid },
      { L"NETWORK DOWNLINK", netDown, netCapacityValid },
      { L"NETWORK UPLINK", netUp, netCapacityValid }
    }};
    int y = main.top + S(c, 72);
    for (const auto& row : rows) {
      COLORREF labelColor = row.valid ? ThresholdColor(row.value) : s_pal->textDim;
      Text(dc, RECT { main.left + S(c, 28), y, main.left + S(c, 240), y + S(c, 28) },
        row.label, ctx.fonts.smallText, labelColor, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      DrawSegmentedBar(dc, c, RECT { main.left + S(c, 270), y + S(c, 5), main.right - S(c, 120), y + S(c, 24) }, row.value, 36);
      Text(dc, RECT { main.right - S(c, 112), y, main.right - S(c, 58), y + S(c, 28) },
        row.valid ? Fixed(row.value, 1) + L"%" : L"N/A", ctx.fonts.smallText, labelColor, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, RECT { main.right - S(c, 56), y, main.right - S(c, 4), y + S(c, 28) },
        row.valid ? UsageStatus(row.value) : L"--", ctx.fonts.smallText, labelColor, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      y += S(c, 48);
    }
    Line(dc, main.left + S(c, 28), y, main.right - S(c, 28), y, s_pal->green5, 1, PS_DOT);
    y += S(c, 12);
    const std::wstring diskRates = L"DISK R/W........ " +
      (s.diskSampleValid ? RateText(s.diskReadBytesPerSec) + L" / " + RateText(s.diskWriteBytesPerSec) : L"N/A");
    const std::wstring networkRates = L"NETWORK RX/TX... " +
      (s.networkSampleValid ? RateText(s.netDownBytesPerSec) + L" / " + RateText(s.netUpBytesPerSec) : L"N/A");
    const std::wstring processCounts = L"PROCESSES / THREADS / HANDLES... " +
      (s.processCount > 0 ? std::to_wstring(s.processCount) : L"N/A") + L" / " +
      (s.threadCount > 0 ? std::to_wstring(s.threadCount) : L"N/A") + L" / " +
      (s.handleCount > 0 ? std::to_wstring(s.handleCount) : L"N/A");
    const std::wstring readyQueue = L"READY QUEUE........ " +
      (kernelQueueValid ? std::to_wstring(s.processorQueueLength) + L" THREADS" : L"N/A");
    const std::array<std::wstring, 4> details { diskRates, networkRates, processCounts, readyQueue };
    const RECT graphRect {
      main.left + S(c, 18), main.bottom - S(c, 236),
      main.right - S(c, 18), main.bottom - S(c, 20)
    };
    for (const auto& detail : details) {
      if (y + S(c, 24) > graphRect.top - S(c, 12)) break;
      Text(dc, RECT { main.left + S(c, 28), y, main.right - S(c, 28), y + S(c, 24) },
        detail, ctx.fonts.smallText, s_pal->green2,
        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      y += S(c, 24);
    }
    DrawPerformanceGraph(dc, c, ctx, graphRect);
  }



  static void DrawNetworkPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    const int totalConn = s.inboundConnections + s.outboundConnections;
    const bool networkValid = s.networkSampleValid || s.netAdapterCount > 0 || s.tcpTableValid ||
      (ctx.netHistory && !ctx.netHistory->empty()) ||
      (ctx.netUploadHistory && !ctx.netUploadHistory->empty());
    const bool rateValid = s.networkSampleValid || s.tcpTableValid || s.netAdapterCount > 0;
    const bool linkCapacityValid = networkValid && s.netPrimaryLinkSpeedBps > 0;
    const double downPct = linkCapacityValid
      ? LinkUtilizationPercent(s.netDownBytesPerSec, s.netPrimaryLinkSpeedBps) : 0.0;
    const double upPct = linkCapacityValid
      ? LinkUtilizationPercent(s.netUpBytesPerSec, s.netPrimaryLinkSpeedBps) : 0.0;
    const int barLeft = main.left + S(c, 210);
    const int barRight = main.right - S(c, 190);
    const int rateLeft = main.right - S(c, 180);
    const int rateRight = main.right - S(c, 36);
    Text(dc, RECT { main.left + S(c, 36), main.top + S(c, 64), main.right - S(c, 36), main.top + S(c, 90) },
      L"NETWORK ACTIVITY  /  LINK CAPACITY: " + LinkSpeedText(s.netPrimaryLinkSpeedBps),
      ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    Text(dc, RECT { main.left + S(c, 36), main.top + S(c, 92), main.left + S(c, 200), main.top + S(c, 112) },
      L"DOWNLINK", ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (linkCapacityValid) {
      DrawSegmentedBar(dc, c, RECT { barLeft, main.top + S(c, 95), barRight, main.top + S(c, 109) }, downPct, 30);
    } else {
      Text(dc, RECT { barLeft, main.top + S(c, 92), barRight, main.top + S(c, 112) },
        L"LINK SPEED N/A", ctx.fonts.smallText, s_pal->textDim, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    Text(dc, RECT { rateLeft, main.top + S(c, 92), rateRight, main.top + S(c, 112) },
      rateValid ? RateText(s.netDownBytesPerSec) : L"N/A",
      ctx.fonts.smallText, rateValid ? s_pal->green2 : s_pal->textDim,
      DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, RECT { main.left + S(c, 36), main.top + S(c, 114), main.left + S(c, 200), main.top + S(c, 134) },
      L"UPLINK", ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (linkCapacityValid) {
      DrawSegmentedBar(dc, c, RECT { barLeft, main.top + S(c, 117), barRight, main.top + S(c, 131) }, upPct, 30);
    } else {
      Text(dc, RECT { barLeft, main.top + S(c, 114), barRight, main.top + S(c, 134) },
        L"LINK SPEED N/A", ctx.fonts.smallText, s_pal->textDim, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    Text(dc, RECT { rateLeft, main.top + S(c, 114), rateRight, main.top + S(c, 134) },
      rateValid ? RateText(s.netUpBytesPerSec) : L"N/A",
      ctx.fonts.smallText, rateValid ? s_pal->green2 : s_pal->textDim,
      DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Line(dc, main.left + S(c, 34), main.top + S(c, 144), main.right - S(c, 34), main.top + S(c, 144), s_pal->green5, 1, PS_DOT);
    Text(dc, RECT { main.left + S(c, 36), main.top + S(c, 150), main.right - S(c, 36), main.top + S(c, 170) },
      L"CONNECTIONS: " + (networkValid ? std::to_wstring(totalConn) : L"N/A") +
      L"   ADAPTERS: " + (s.netAdapterCount > 0 ? std::to_wstring(s.netAdapterCount) : L"N/A") +
      L"   LINK: " + LinkSpeedText(s.netPrimaryLinkSpeedBps) +
      L"   LATENCY: " + (s.pingRttMs >= 0 ? std::to_wstring(s.pingRttMs) + L"ms" : s.latencyMs >= 0 ? std::to_wstring(s.latencyMs) + L"ms" : L"N/A"),
      ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    int y = main.top + S(c, 178);
    const std::vector<NetworkFlow>& flows = s.flows;
    Text(dc, RECT { main.left + S(c, 36), y, main.right - S(c, 36), y + S(c, 20) },
      L"PROCESS          CONN  REMOTE              STATE", ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    y += S(c, 26);
    if (flows.empty()) {
      const wchar_t* emptyText = networkValid ? L"NO ACTIVE CONNECTIONS" : L"WAITING FOR NETWORK DATA";
      Text(dc, RECT { main.left + S(c, 36), y, main.right - S(c, 36), main.bottom - S(c, 24) },
        emptyText, ctx.fonts.smallText, s_pal->textDim, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    for (int i = 0; i < static_cast<int>(flows.size()); ++i) {
      const auto& flow = flows[i];
      COLORREF bgColor = (i % 2 == 0) ? s_pal->panel : s_pal->panelSoft;
      RECT rowBg = { main.left + S(c, 34), y - S(c, 2), main.right - S(c, 34), y + S(c, 20) };
      Fill(dc, rowBg, bgColor);
      std::wostringstream row;
      row << std::left << std::setw(16) << ShortText(flow.name, 16)
          << std::right << std::setw(4) << flow.activeConnections << L"  "
          << std::left << std::setw(18) << ShortText(flow.remote, 18)
          << flow.state;
      Text(dc, RECT { main.left + S(c, 38), y, main.right - S(c, 38), y + S(c, 22) },
        row.str(), ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      y += S(c, 24);
      if (y > main.bottom - S(c, 28)) break;
    }
  }
