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
    const double cpu = PercentOr(s.cpuPct, 37.0);
    const double gpu = PercentOr(s.gpuPct, 42.0);
    const double ram = s.ramTotalBytes ? BytesToGb(s.ramUsedBytes) * 100.0 / std::max(0.1, BytesToGb(s.ramTotalBytes)) : 36.8;
    const double disk = s.diskPctUsed > 0.0 ? s.diskPctUsed : 48.0;
    const double netDown = s.netDownBytesPerSec ? std::min(100.0, static_cast<double>(s.netDownBytesPerSec) / (1024.0 * 1024.0) * 2.0) : 42.8;
    const double kernelQ = std::min(100.0, static_cast<double>(s.processorQueueLength) * 11.0);
    const std::array<std::pair<std::wstring, double>, 6> rows {{
      { L"CPU UTILIZATION", cpu },
      { L"GPU UTILIZATION", gpu },
      { L"MEMORY PRESSURE", ram },
      { L"DISK OCCUPANCY", disk },
      { L"NETWORK DOWNLINK", netDown },
      { L"KERNEL QUEUE", kernelQ }
    }};
    int y = main.top + S(c, 72);
    for (const auto& row : rows) {
      COLORREF labelColor = ThresholdColor(row.second);
      Text(dc, RECT { main.left + S(c, 28), y, main.left + S(c, 240), y + S(c, 28) },
        row.first, ctx.fonts.smallText, labelColor, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      DrawSegmentedBar(dc, c, RECT { main.left + S(c, 270), y + S(c, 5), main.right - S(c, 120), y + S(c, 24) }, row.second, 36);
      Text(dc, RECT { main.right - S(c, 112), y, main.right - S(c, 58), y + S(c, 28) },
        Fixed(row.second, 0) + L"%", ctx.fonts.smallText, labelColor, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, RECT { main.right - S(c, 56), y, main.right - S(c, 4), y + S(c, 28) },
        UsageStatus(row.second), ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      y += S(c, 48);
    }
    Line(dc, main.left + S(c, 28), y, main.right - S(c, 28), y, s_pal->green5, 1, PS_DOT);
    y += S(c, 12);
    const std::wstring diskRead = L"DISK READ....." + RateText(s.diskReadBytesPerSec, 0.0);
    const std::wstring diskWrite = L"DISK WRITE...." + RateText(s.diskWriteBytesPerSec, 0.0);
    const std::wstring netUp = L"NET UPLINK...." + RateText(s.netUpBytesPerSec, 8.3);
    const std::wstring netDownStr = L"NET DOWNLINK.." + RateText(s.netDownBytesPerSec, 42.8);
    const std::wstring procs = L"PROCESSES....." + std::to_wstring(std::max(1, s.processCount));
    const std::wstring handles = L"HANDLES......." + std::to_wstring(std::max(0, s.handleCount));
    const std::array<std::wstring, 6> details { diskRead, diskWrite, netUp, netDownStr, procs, handles };
    for (const auto& d : details) {
      Text(dc, RECT { main.left + S(c, 28), y, main.right - S(c, 28), y + S(c, 24) },
        d, ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      y += S(c, 24);
      if (y > main.bottom - S(c, 240)) break;
    }
    DrawPerformanceGraph(dc, c, ctx, RECT { main.left + S(c, 18), main.bottom - S(c, 236), main.right - S(c, 18), main.bottom - S(c, 20) });
  }

  static void DrawSecurityPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    int failCount = 0, warnCount = 0, okCount = 0;
    struct SecRow { const wchar_t* label; std::wstring value; int section; };
    std::vector<SecRow> rows {
      { L"SELF SIGNATURE...........", s.selfSignatureValid == 0 ? L"[ FAIL ]" : s.selfSignatureValid < 0 ? L"[UNKNOWN]" : L"[ OK ]", 0 },
      { L"SELF HASH................", s.selfHashComputed == 0 ? L"[ FAIL ]" : s.selfHashComputed < 0 ? L"[UNKNOWN]" : L"[ OK ]", 0 },
      { L"UNSIGNED DRIVERS.........", std::to_wstring(s.unsignedDriverCount), 1 },
      { L"SCRIPT HOSTS.............", std::to_wstring(s.suspiciousScriptHosts), 1 },
      { L"UAC CONSENT..............", std::to_wstring(s.uacConsentProcesses), 1 },
      { L"LSASS REFERENCES.........", std::to_wstring(s.lsassAccessCount), 1 },
      { L"DEBUG PORT...............", s.debugPortActive ? L"[ WARN ]" : L"[ OK ]", 2 },
      { L"HOOK MODULES.............", std::to_wstring(s.hookModulesDetected), 2 },
      { L"PE TAMPER................", std::to_wstring(s.peHeaderTamper), 2 },
      { L"SCHEDULED TASKS..........", std::to_wstring(s.scheduledTaskCount), 3 },
      { L"VM INDICATORS............", std::to_wstring(s.vmIndicators), 3 },
      { L"CRASH EVENTS TODAY.......", std::to_wstring(s.crashEventsToday), 3 }
    };
    for (const auto& r : rows) {
      if (r.value.find(L"FAIL") != std::wstring::npos) ++failCount;
      else if (r.value.find(L"WARN") != std::wstring::npos) ++warnCount;
      else ++okCount;
    }
    RECT summary = { main.left + S(c, 28), main.top + S(c, 54), main.right - S(c, 28), main.top + S(c, 82) };
    Fill(dc, summary, failCount > 0 ? RGB(30, 8, 6) : RGB(6, 20, 8));
    Text(dc, { main.left + S(c, 38), main.top + S(c, 54), main.right - S(c, 38), main.top + S(c, 82) },
      L"FAIL: " + std::to_wstring(failCount) + L"   WARN: " + std::to_wstring(warnCount) + L"   OK: " + std::to_wstring(okCount),
      ctx.fonts.smallText, failCount > 0 ? s_pal->error : s_pal->green, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    static const wchar_t* sectionNames[] = { L"INTEGRITY", L"DRIVERS", L"MEMORY", L"SYSTEM" };
    int y = main.top + S(c, 90);
    int prevSection = -1;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
      if (rows[i].section != prevSection) {
        if (prevSection >= 0) {
          Line(dc, main.left + S(c, 36), y - S(c, 4), main.right - S(c, 36), y - S(c, 4), s_pal->green5, 1, PS_DOT);
          y += S(c, 4);
        }
        Text(dc, RECT { main.left + S(c, 36), y, main.right - S(c, 36), y + S(c, 20) },
          sectionNames[rows[i].section], ctx.fonts.smallText, s_pal->green4, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        y += S(c, 22);
        prevSection = rows[i].section;
      }
      COLORREF color = s_pal->green2;
      if (rows[i].value.find(L"FAIL") != std::wstring::npos) color = s_pal->error;
      else if (rows[i].value.find(L"WARN") != std::wstring::npos) color = s_pal->warn;
      else if (rows[i].value.find(L"OK") != std::wstring::npos) color = s_pal->green;
      Text(dc, RECT { main.left + S(c, 52), y, main.right - S(c, 38), y + S(c, 24) },
        rows[i].label + rows[i].value, ctx.fonts.smallText, color, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      y += S(c, 34);
      if (y > main.bottom - S(c, 18)) break;
    }
  }

  static void DrawShadersPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    const std::wstring gpuName = s.gpuModel.empty() ? L"Unavailable" : ShortText(s.gpuModel, 30);
    const std::wstring driverVer = s.gpuDriverVersion.empty() ? L"N/A" : s.gpuDriverVersion;
    const double vramGB = s.gpuVramTotalBytes ? BytesToGb(s.gpuVramTotalBytes) : 0.0;
    const double vramUsedGB = s.gpuVramUsedBytes ? BytesToGb(s.gpuVramUsedBytes) : 0.0;
    const double vramPct = vramGB > 0.0 ? vramUsedGB * 100.0 / vramGB : 0.0;
    const double gpuTemp = s.gpuTempC > 0.0 ? s.gpuTempC : 0.0;
    const double gpuPct = PercentOr(s.gpuPct, 42.0);
    const std::array<std::wstring, 7> gpuRows {
      L"ACTIVE PRESET..........." + (ctx.shaderName.empty() ? L"DEFAULT" : ShortText(ctx.shaderName, 28)),
      L"RENDER BACKEND.........." + (ctx.rendererName.empty() ? L"Vulkan" : ShortText(ctx.rendererName, 24)),
      L"GPU DEVICE.............." + gpuName,
      L"GPU DRIVER.............." + ShortText(driverVer, 24),
      L"GPU VRAM................" + (vramGB > 0.0 ? Fixed(vramUsedGB, 1) + L" / " + Fixed(vramGB, 0) + L" GB" : L"N/A"),
      L"GPU TEMPERATURE........." + (gpuTemp > 0.0 ? Fixed(gpuTemp, 0) + L" C" : L"N/A"),
      L"GPU UTILIZATION........." + Fixed(gpuPct, 0) + L"%"
    };
    int y = main.top + S(c, 54);
    for (int i = 0; i < static_cast<int>(gpuRows.size()); ++i) {
      Text(dc, RECT { main.left + S(c, 38), y, main.right - S(c, 38), y + S(c, 28) },
        gpuRows[i], ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
      y += S(c, 34);
    }
    y += S(c, 4);
    DrawSegmentedBar(dc, c, RECT { main.left + S(c, 38), y, main.right - S(c, 38), y + S(c, 14) }, vramPct, 40);
    y += S(c, 22);
    Line(dc, main.left + S(c, 36), y, main.right - S(c, 36), y, s_pal->green5, 1, PS_DOT);
    y += S(c, 12);
    Text(dc, RECT { main.left + S(c, 38), y, main.right - S(c, 38), y + S(c, 24) },
      L"SHADER PIPELINE STATUS", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    y += S(c, 28);
    static const std::array<std::pair<const wchar_t*, const wchar_t*>, 6> pipelines {{
      { L"SCANLINE MODULE", L"ACTIVE" }, { L"PHOSPHOR MODULE", L"ACTIVE" },
      { L"GLOW MODULE", L"ACTIVE" }, { L"CURVATURE MODULE", L"ACTIVE" },
      { L"FLICKER MODULE", L"ACTIVE" }, { L"FRAME COMPOSITOR", L"ONLINE" }
    }};
    for (const auto& p : pipelines) {
      Text(dc, RECT { main.left + S(c, 52), y, main.left + S(c, 340), y + S(c, 22) },
        p.first, ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      Text(dc, RECT { main.left + S(c, 360), y, main.right - S(c, 38), y + S(c, 22) },
        p.second, ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
      y += S(c, 24);
      if (y > main.bottom - S(c, 18)) break;
    }
  }

  static void DrawNetworkPage(HDC dc, const Canvas& c, const CoreMonitorThemeContext& ctx, const RECT& main) {
    const Snapshot& s = SnapshotOrDefault(ctx);
    const int totalConn = s.inboundConnections + s.outboundConnections;
    const double downMB = s.netDownBytesPerSec > 0 ? static_cast<double>(s.netDownBytesPerSec) / (1024.0 * 1024.0) : 42.8;
    const double upMB = s.netUpBytesPerSec > 0 ? static_cast<double>(s.netUpBytesPerSec) / (1024.0 * 1024.0) : 8.3;
    const double downPct = std::min(100.0, downMB * 2.0);
    const double upPct = std::min(100.0, upMB * 10.0);
    Text(dc, RECT { main.left + S(c, 36), main.top + S(c, 64), main.right - S(c, 36), main.top + S(c, 90) },
      L"NETWORK ACTIVITY", ctx.fonts.smallText, s_pal->green, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    Text(dc, RECT { main.left + S(c, 36), main.top + S(c, 92), main.left + S(c, 200), main.top + S(c, 112) },
      L"DOWNLINK", ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DrawSegmentedBar(dc, c, RECT { main.left + S(c, 210), main.top + S(c, 95), main.right - S(c, 38), main.top + S(c, 109) }, downPct, 30);
    Text(dc, RECT { main.left + S(c, 36), main.top + S(c, 114), main.left + S(c, 200), main.top + S(c, 134) },
      L"UPLINK", ctx.fonts.smallText, s_pal->green2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DrawSegmentedBar(dc, c, RECT { main.left + S(c, 210), main.top + S(c, 117), main.right - S(c, 38), main.top + S(c, 131) }, upPct, 30);
    Line(dc, main.left + S(c, 34), main.top + S(c, 144), main.right - S(c, 34), main.top + S(c, 144), s_pal->green5, 1, PS_DOT);
    Text(dc, RECT { main.left + S(c, 36), main.top + S(c, 150), main.right - S(c, 36), main.top + S(c, 170) },
      L"CONNECTIONS: " + std::to_wstring(totalConn) + L"   ADAPTERS: " + std::to_wstring(s.netAdapterCount) +
      L"   LATENCY: " + (s.pingRttMs >= 0 ? std::to_wstring(s.pingRttMs) + L"ms" : s.latencyMs >= 0 ? std::to_wstring(s.latencyMs) + L"ms" : L"N/A"),
      ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    int y = main.top + S(c, 178);
    std::vector<NetworkFlow> flows = s.flows;
    if (flows.empty()) {
      flows = {
        { L"chrome.exe", 18, L"142.250.184.14", L"ACTIVE" },
        { L"Discord.exe", 7, L"162.159.135.234", L"ACTIVE" },
        { L"Spotify.exe", 3, L"35.186.224.25", L"ACTIVE" },
        { L"Monix.exe", 2, L"127.0.0.1", L"LISTEN" }
      };
    }
    Text(dc, RECT { main.left + S(c, 36), y, main.right - S(c, 36), y + S(c, 20) },
      L"PROCESS          CONN  REMOTE              STATE", ctx.fonts.smallText, s_pal->green3, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    y += S(c, 26);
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

