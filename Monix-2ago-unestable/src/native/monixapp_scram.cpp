#include "MonixApp_full.hpp"
#include "MonixAppHelpers_full.hpp"

void MonixApp::UpdateScramSummary(const Snapshot& snapshot) {
  std::wstring headline;
  std::wstring insight;
  std::vector<std::wstring> diagnostics;
  int risk = 8;

  diagnostics.push_back(L"Kernel queue: " + std::to_wstring(snapshot.processorQueueLength) + L" | switches: " + std::to_wstring(snapshot.contextSwitchesPerSec) + L"/s");
  diagnostics.push_back(L"Thermals: CPU " + FormatTemperature(snapshot.cpuCoreTempC, snapshot.cpuCoreTempC) + L" | GPU " + FormatTemperature(snapshot.gpuTempC, snapshot.gpuTempEstimated));
  diagnostics.push_back(L"Storage: " + FormatTemperature(snapshot.storageTempC, snapshot.storageTempEstimated) + L" | pagefile " + FormatBytes(snapshot.pageFileUsedBytes));
  diagnostics.push_back(L"Live inventory: " + std::to_wstring(snapshot.processCount) + L" proc | " + std::to_wstring(snapshot.threadCount) + L" threads | " + std::to_wstring(snapshot.handleCount) + L" handles");

  if (snapshot.cpuPct >= 85.0 || snapshot.processorQueueLength >= 4) {
    headline = L"CPU scheduling pressure detected.";
    insight = L"Foreground activity is saturating execution slices or queue depth.";
    diagnostics.push_back(L"Root cause candidate: scheduler back-pressure and elevated interrupt activity.");
    risk += 26;
  }

  if (snapshot.gpuPct >= 85.0) {
    headline = L"GPU pipeline is operating near saturation.";
    insight = L"Likely render, shader, game scene or capture workload active.";
    diagnostics.push_back(L"Render path sustained above 85% utilization.");
    risk += 20;
  }

  if (snapshot.ramTotalBytes > 0) {
    const double ramPct = (static_cast<double>(snapshot.ramUsedBytes) / static_cast<double>(snapshot.ramTotalBytes)) * 100.0;
    const int ramUsedMB = static_cast<int>(snapshot.ramUsedBytes / (1024ull * 1024ull));
    const int ramTotalMB = static_cast<int>(snapshot.ramTotalBytes / (1024ull * 1024ull));
    const std::wstring ramDetail = FormatPercent(ramPct) + L" (" + std::to_wstring(ramUsedMB) + L"/" + std::to_wstring(ramTotalMB) + L" MB)";
    const bool wasRamPressure = state_.scramHeadline.find(L"RAM ") == 0;
    if (ramPct >= 95.0) {
      headline = L"RAM exhausted at " + ramDetail;
      insight = L"System at imminent risk of OOM kills and stall.";
      diagnostics.push_back(L"RAM exhaustion zone. Immediate intervention required.");
      risk += 24;
    } else if (ramPct >= 90.0) {
      headline = L"RAM critical at " + ramDetail;
      insight = L"Resident sets exceeding safe operating limits.";
      diagnostics.push_back(L"RAM in critical zone. Working sets must be reduced.");
      risk += 20;
    } else if (ramPct >= 85.0) {
      headline = L"RAM rising at " + ramDetail;
      insight = L"Resident sets are growing faster than reclaim and cache release.";
      diagnostics.push_back(L"RAM escalation past 85%. Reclaim rate insufficient.");
      risk += 18;
    } else if (ramPct >= 82.0) {
      headline = L"RAM elevated at " + ramDetail;
      insight = L"Resident sets are growing faster than reclaim and cache release.";
      diagnostics.push_back(L"RAM occupancy crossed 82% threshold.");
      risk += 15;
    } else if (ramPct < 75.0 && wasRamPressure) {
      headline = L"RAM normalized at " + ramDetail;
      insight = L"RAM usage returned below the 75% stabilization threshold.";
      risk -= 5;
    }
  }

  if (snapshot.cpuCoreTempC >= 78.0 || snapshot.gpuTempC >= 82.0 || snapshot.storageTempC >= 56.0) {
    headline = L"Thermal drift detected on active hardware.";
    insight = L"At least one sensor or estimate crossed the warm operating envelope.";
    diagnostics.push_back(L"Thermal watch is elevated. Review cooling and active tasks.");
    risk += 16;
  }

  if (state_.hasPreviousSnapshot) {
    const auto& prev = *state_.previousSnapshot;

    if (!snapshot.gpuModel.empty() && snapshot.gpuModel != prev.gpuModel) {
      headline = L"GPU model detection: " + snapshot.gpuModel;
      insight = L"GPU hardware identifier has changed.";
      diagnostics.push_back(L"GPU: " + snapshot.gpuModel);
      risk += 6;
    }

    if (!snapshot.gpuDriverVersion.empty() && snapshot.gpuDriverVersion != prev.gpuDriverVersion && !prev.gpuDriverVersion.empty()) {
      headline = L"GPU driver version change detected.";
      insight = L"Display driver has been updated or rolled back.";
      diagnostics.push_back(L"Driver: " + prev.gpuDriverVersion + L" -> " + snapshot.gpuDriverVersion);
      risk += 14;
    }

    if (snapshot.gpuPct > 95.0 && prev.gpuPct < 50.0) {
      headline = L"GPU driver reset suspected.";
      insight = L"GPU utilization spiked from low to maximum, possibly indicating a driver recovery.";
      diagnostics.push_back(L"GPU reset pattern: " + std::to_wstring((int)prev.gpuPct) + L"% -> " + std::to_wstring((int)snapshot.gpuPct) + L"%");
      risk += 16;
    }

    if (snapshot.gpuPct >= 95.0) {
      headline = L"GPU utilization spike detected.";
      insight = L"GPU is at or near maximum utilization.";
      diagnostics.push_back(L"GPU at " + std::to_wstring((int)snapshot.gpuPct) + L"% utilization.");
      risk += 10;
    }

    if (snapshot.gpuVramTotalBytes > 0 && snapshot.gpuVramUsedBytes > 0) {
      double vramPct = static_cast<double>(snapshot.gpuVramUsedBytes) / static_cast<double>(snapshot.gpuVramTotalBytes) * 100.0;
      if (vramPct >= 90.0) {
        headline = L"GPU memory saturation detected.";
        insight = L"VRAM usage is critically high.";
        diagnostics.push_back(L"VRAM: " + std::to_wstring((int)vramPct) + L"% (" + std::to_wstring(snapshot.gpuVramUsedBytes / (1024*1024)) + L"/" + std::to_wstring(snapshot.gpuVramTotalBytes / (1024*1024)) + L" MB)");
        risk += 14;
      }
    }

    if (snapshot.gpuVramUsedBytes > prev.gpuVramUsedBytes + 100ull * 1024ull * 1024ull) {
      const uint64_t growth = snapshot.gpuVramUsedBytes - prev.gpuVramUsedBytes;
      headline = L"VRAM allocation growth detected.";
      insight = L"GPU memory usage increased by over 100 MB in one sample.";
      diagnostics.push_back(L"VRAM grew by " + std::to_wstring(growth / (1024*1024)) + L" MB.");
      risk += 10;
    }

    if (prev.gpuVramUsedBytes > snapshot.gpuVramUsedBytes + 200ull * 1024ull * 1024ull) {
      const uint64_t evicted = prev.gpuVramUsedBytes - snapshot.gpuVramUsedBytes;
      diagnostics.push_back(L"VRAM eviction: freed " + std::to_wstring(evicted / (1024*1024)) + L" MB.");
      risk += 4;
    }

    if (snapshot.gpuPct >= 70.0 && snapshot.frameTimeMs > 33.3) {
      headline = L"Render queue backlog detected.";
      insight = L"GPU utilization is high with elevated frame times.";
      diagnostics.push_back(L"Frame time: " + std::to_wstring((int)snapshot.frameTimeMs) + L"ms at " + std::to_wstring((int)snapshot.gpuPct) + L"% GPU.");
      risk += 10;
    }

    if (snapshot.frameTimeMs > 50.0 && prev.frameTimeMs > 0 && prev.frameTimeMs < 20.0) {
      headline = L"Frame time spike detected.";
      insight = L"Frame time jumped significantly from baseline.";
      diagnostics.push_back(L"Frame time: " + std::to_wstring((int)prev.frameTimeMs) + L"ms -> " + std::to_wstring((int)snapshot.frameTimeMs) + L"ms");
      risk += 10;
    }

    if (prev.frameTimeMs > 0 && snapshot.frameTimeMs <= 0) {
      diagnostics.push_back(L"Frame drop event: frame time reset to zero.");
      risk += 6;
    }

    if (snapshot.displayRefreshRateHz != prev.displayRefreshRateHz && prev.displayRefreshRateHz > 0) {
      headline = L"Display refresh rate change detected.";
      insight = L"Monitor refresh rate has been modified.";
      diagnostics.push_back(L"Refresh: " + std::to_wstring(prev.displayRefreshRateHz) + L"Hz -> " + std::to_wstring(snapshot.displayRefreshRateHz) + L"Hz");
      risk += 14;
    }

    if ((snapshot.displayWidth != prev.displayWidth || snapshot.displayHeight != prev.displayHeight) && prev.displayWidth > 0) {
      headline = L"Resolution change detected.";
      insight = L"Display resolution has been modified.";
      diagnostics.push_back(L"Resolution: " + std::to_wstring(prev.displayWidth) + L"x" + std::to_wstring(prev.displayHeight) + L" -> " + std::to_wstring(snapshot.displayWidth) + L"x" + std::to_wstring(snapshot.displayHeight));
      risk += 14;
    }

    if (snapshot.displayMonitorCount != prev.displayMonitorCount && prev.displayMonitorCount > 0) {
      if (snapshot.displayMonitorCount > prev.displayMonitorCount) {
        headline = L"Display hotplug detected.";
        insight = L"New display has been connected.";
        diagnostics.push_back(L"Monitors: " + std::to_wstring(prev.displayMonitorCount) + L" -> " + std::to_wstring(snapshot.displayMonitorCount));
        risk += 6;
      } else {
        headline = L"Multi-monitor topology change detected.";
        insight = L"Display configuration has changed.";
        diagnostics.push_back(L"Monitors: " + std::to_wstring(prev.displayMonitorCount) + L" -> " + std::to_wstring(snapshot.displayMonitorCount));
        risk += 10;
      }
    }

    if (snapshot.displayBitsPerPel != prev.displayBitsPerPel && prev.displayBitsPerPel > 0) {
      headline = L"Color depth change detected.";
      insight = L"Display color depth has been modified.";
      diagnostics.push_back(L"Color depth: " + std::to_wstring(prev.displayBitsPerPel) + L" -> " + std::to_wstring(snapshot.displayBitsPerPel) + L" bpp");
      risk += 14;
    }

    if (snapshot.hdrEnabled != prev.hdrEnabled && prev.hdrEnabled >= 0) {
      headline = L"HDR state change detected.";
      insight = L"Display HDR mode has been toggled.";
      diagnostics.push_back(L"HDR: " + std::to_wstring(prev.hdrEnabled ? 1 : 0) + L" -> " + std::to_wstring(snapshot.hdrEnabled ? 1 : 0));
      risk += 14;
    }

    if (snapshot.vsyncEnabled != prev.vsyncEnabled && prev.vsyncEnabled >= 0) {
      headline = L"VSync state change detected.";
      insight = L"Vertical sync has been toggled.";
      diagnostics.push_back(L"VSync: " + std::to_wstring(prev.vsyncEnabled ? 1 : 0) + L" -> " + std::to_wstring(snapshot.vsyncEnabled ? 1 : 0));
      risk += 10;
    }

    if (snapshot.gpuTempC > prev.gpuTempC + 15.0 && snapshot.gpuTempC > 60.0) {
      headline = L"GPU temperature rise detected.";
      insight = L"GPU temperature jumped significantly.";
      diagnostics.push_back(L"GPU temp: " + FormatTemperature(prev.gpuTempC, prev.gpuTempEstimated) + L" -> " + FormatTemperature(snapshot.gpuTempC, snapshot.gpuTempEstimated));
      risk += 10;
    }

    if (snapshot.gpuPowerWatts > prev.gpuPowerWatts * 1.5 && snapshot.gpuPowerWatts > 100.0) {
      headline = L"GPU power spike detected.";
      insight = L"GPU power draw increased by over 50%.";
      diagnostics.push_back(L"GPU power: " + std::to_wstring((int)prev.gpuPowerWatts) + L"W -> " + std::to_wstring((int)snapshot.gpuPowerWatts) + L"W");
      risk += 12;
    }

    if (snapshot.desktopCompositionEnabled != prev.desktopCompositionEnabled && prev.desktopCompositionEnabled >= 0) {
      headline = L"Desktop composition change detected.";
      insight = L"DWM composition has been toggled.";
      diagnostics.push_back(L"DWM: " + std::to_wstring(prev.desktopCompositionEnabled ? 1 : 0) + L" -> " + std::to_wstring(snapshot.desktopCompositionEnabled ? 1 : 0));
      risk += 14;
    }

    if (snapshot.gpuFanRpm > 3000 && prev.gpuFanRpm > 0 && snapshot.gpuFanRpm < prev.gpuFanRpm * 0.3) {
      headline = L"GPU fan anomaly detected.";
      insight = L"GPU fan speed dropped significantly while under load.";
      diagnostics.push_back(L"Fan: " + std::to_wstring(prev.gpuFanRpm) + L" -> " + std::to_wstring(snapshot.gpuFanRpm) + L" RPM");
      risk += 12;
    }

    if (snapshot.gpuPct >= 85.0 && prev.gpuPct >= 85.0 && snapshot.gpuTempC > 80.0) {
      headline = L"TDR warning: GPU under sustained high load.";
      insight = L"Prolonged GPU saturation increases TDR risk.";
      diagnostics.push_back(L"TDR risk: GPU at " + std::to_wstring((int)snapshot.gpuPct) + L"% for >1 sample, temp " + FormatTemperature(snapshot.gpuTempC, snapshot.gpuTempEstimated));
      risk += 16;
    }

    if (prev.gpuPct >= 90.0 && snapshot.gpuPct < 30.0) {
      headline = L"TDR recovery detected.";
      insight = L"GPU utilization dropped from saturation to idle, possibly indicating driver recovery.";
      diagnostics.push_back(L"TDR recovery: " + std::to_wstring((int)prev.gpuPct) + L"% -> " + std::to_wstring((int)snapshot.gpuPct) + L"%");
      risk += 14;
    }

    if (snapshot.tdrLevel != prev.tdrLevel && prev.tdrLevel >= 0) {
      headline = L"PCIe link speed change or driver config change.";
      insight = L"Graphics driver configuration has been modified.";
      diagnostics.push_back(L"TDR level: " + std::to_wstring(prev.tdrLevel) + L" -> " + std::to_wstring(snapshot.tdrLevel));
      risk += 10;
    }

    const int threadDelta = snapshot.threadCount - prev.threadCount;
    if (threadDelta > 100) {
      diagnostics.push_back(L"Thread creation burst: +" + std::to_wstring(threadDelta) + L" threads.");
      risk += 8;
    } else if (threadDelta < -100) {
      diagnostics.push_back(L"Thread termination burst: " + std::to_wstring(threadDelta) + L" threads.");
      risk += 6;
    }

    if (snapshot.contextSwitchesPerSec > 50000) {
      headline = L"Context switch spike detected.";
      insight = L"Context switch rate exceeds the nominal baseline.";
      diagnostics.push_back(L"Context switches: " + std::to_wstring(snapshot.contextSwitchesPerSec) + L"/s");
      risk += 12;
    }

    if (snapshot.processorQueueLength >= 6) {
      headline = L"Ready queue buildup detected.";
      insight = L"Processor ready queue depth exceeds safe thresholds.";
      diagnostics.push_back(L"Queue depth: " + std::to_wstring(snapshot.processorQueueLength));
      risk += 14;
    }

    if (snapshot.processorQueueLength >= 4 && snapshot.cpuPct < 40.0) {
      headline = L"CPU starvation event detected.";
      insight = L"High ready queue with low CPU utilization suggests runnable threads are not being scheduled.";
      diagnostics.push_back(L"Starvation pattern: queue " + std::to_wstring(snapshot.processorQueueLength) + L" at " + std::to_wstring((int)snapshot.cpuPct) + L"% CPU");
      risk += 18;
    }

    if (snapshot.threadCreationDelta > 50) {
      diagnostics.push_back(L"Thread creation spike: +" + std::to_wstring(snapshot.threadCreationDelta) + L" this sample.");
      risk += 6;
    }

    if (snapshot.interruptsPerSec > 8000) {
      headline = L"High DPC latency detected.";
      insight = L"Interrupt and DPC activity is elevated, potentially causing scheduling delays.";
      diagnostics.push_back(L"DPC/IRQ pressure: " + std::to_wstring(snapshot.interruptsPerSec) + L" interrupts/s");
      risk += 14;
    }

    if (snapshot.interruptsPerSec > 15000) {
      headline = L"High ISR latency detected.";
      insight = L"ISR activity is extremely elevated, likely causing scheduling delays.";
      diagnostics.push_back(L"ISR burst: " + std::to_wstring(snapshot.interruptsPerSec) + L"/s");
      risk += 16;
    }

    if (snapshot.contextSwitchesPerSec > 30000 && snapshot.cpuPct >= 85.0) {
      headline = L"Scheduling latency spike detected.";
      insight = L"High context switch rate under heavy CPU load increases scheduling latency.";
      diagnostics.push_back(L"Scheduling latency: " + std::to_wstring(snapshot.contextSwitchesPerSec) + L"/s at " + std::to_wstring((int)snapshot.cpuPct) + L"%");
      risk += 12;
    }

    if (snapshot.suspendedThreadCount > prev.suspendedThreadCount + 50) {
      const int suspendDelta = snapshot.suspendedThreadCount - prev.suspendedThreadCount;
      diagnostics.push_back(L"Thread suspension burst: +" + std::to_wstring(suspendDelta) + L" suspended threads.");
      risk += 6;
    }
    if (prev.suspendedThreadCount > snapshot.suspendedThreadCount + 50) {
      const int resumeDelta = prev.suspendedThreadCount - snapshot.suspendedThreadCount;
      diagnostics.push_back(L"Thread resume burst: " + std::to_wstring(resumeDelta) + L" threads resumed.");
      risk += 4;
    }

    if (snapshot.readyThreadCount > 800) {
      headline = L"Wait chain anomaly detected.";
      insight = L"Excessive threads in ready state may indicate lock contention or priority inversion.";
      diagnostics.push_back(L"Ready threads: " + std::to_wstring(snapshot.readyThreadCount) + L" (waiting: " + std::to_wstring(snapshot.waitingThreadCount) + L")");
      risk += 12;
    }

    const int realtimeDelta = snapshot.realtimeThreadCount - prev.realtimeThreadCount;
    if (realtimeDelta > 5) {
      headline = L"Thread priority change detected.";
      insight = L"Abnormal number of real-time priority threads detected.";
      diagnostics.push_back(L"RT threads: " + std::to_wstring(prev.realtimeThreadCount) + L" -> " + std::to_wstring(snapshot.realtimeThreadCount));
      risk += 14;
    }

    if (snapshot.readyThreadCount > 500 && snapshot.cpuPct < 30.0 && snapshot.processorQueueLength >= 3) {
      headline = L"Priority inversion pattern detected.";
      insight = L"Many ready threads with low CPU utilization and deep queue suggests priority inversion.";
      diagnostics.push_back(L"Inversion: " + std::to_wstring(snapshot.readyThreadCount) + L" ready, " + std::to_wstring((int)snapshot.cpuPct) + L"% CPU");
      risk += 16;
    }

    if (snapshot.threadCount > prev.threadCount + 200) {
      headline = L"Core parking event suspected.";
      insight = L"Thread count surge may indicate core unparking behavior.";
      diagnostics.push_back(L"Thread surge: +" + std::to_wstring(snapshot.threadCount - prev.threadCount) + L" threads.");
      risk += 8;
    }

    if (snapshot.highPriorityThreadCount > prev.highPriorityThreadCount + 20) {
      diagnostics.push_back(L"High-priority thread burst: +" + std::to_wstring(snapshot.highPriorityThreadCount - prev.highPriorityThreadCount));
      risk += 6;
    }

    if (snapshot.processorQueueLength >= 2 && snapshot.contextSwitchesPerSec > 20000) {
      diagnostics.push_back(L"Lock contention spike: queue " + std::to_wstring(snapshot.processorQueueLength) + L" with " + std::to_wstring(snapshot.contextSwitchesPerSec) + L" context switches.");
      risk += 10;
    }

    for (const auto& addr : snapshot.netAdapterAddresses) {
      if (prev.netAdapterAddresses.find(addr) == prev.netAdapterAddresses.end()) {
        diagnostics.push_back(L"IP address change detected: new " + addr);
        risk += 14;
      }
    }
    for (const auto& addr : prev.netAdapterAddresses) {
      if (snapshot.netAdapterAddresses.find(addr) == snapshot.netAdapterAddresses.end()) {
        diagnostics.push_back(L"IP address removed: " + addr);
        risk += 10;
      }
    }
    for (const auto& gw : snapshot.netAdapterGateways) {
      if (prev.netAdapterGateways.find(gw) == prev.netAdapterGateways.end()) {
        diagnostics.push_back(L"Gateway change detected: " + gw);
        risk += 12;
      }
    }

    if (prev.netAdapterOperStatuses.size() > 0 && snapshot.netAdapterOperStatuses.size() > 0) {
      for (const auto& status : snapshot.netAdapterOperStatuses) {
        if (status == 1 && prev.netAdapterOperStatuses.find(1) == prev.netAdapterOperStatuses.end() && prev.netAdapterOperStatuses.size() > 0) {
          headline = L"Network link up event detected.";
          insight = L"A network adapter has transitioned to operational state.";
          diagnostics.push_back(L"Link up: adapter became operational.");
          risk += 6;
        }
      }
      for (const auto& status : prev.netAdapterOperStatuses) {
        if (status == 1 && snapshot.netAdapterOperStatuses.find(1) == snapshot.netAdapterOperStatuses.end() && snapshot.netAdapterOperStatuses.size() > 0) {
          headline = L"Network link down event detected.";
          insight = L"A network adapter has gone offline.";
          diagnostics.push_back(L"Link down: adapter lost operational status.");
          risk += 14;
        }
      }
    }

    for (const auto& speed : snapshot.netAdapterSpeeds) {
      if (speed > 0 && prev.netAdapterSpeeds.find(speed) == prev.netAdapterSpeeds.end() && prev.netAdapterSpeeds.size() > 0) {
        bool isWifiType = false;
        for (const auto& t : snapshot.netAdapterTypes) {
          if (t == IF_TYPE_IEEE80211) { isWifiType = true; break; }
        }
        if (isWifiType && speed < 72000000) {
          headline = L"Wi-Fi signal degradation detected.";
          insight = L"Wireless adapter speed dropped below nominal.";
          diagnostics.push_back(L"Wi-Fi speed: " + std::to_wstring(speed / 1000000) + L" Mbps (degraded).");
          risk += 10;
        } else {
          diagnostics.push_back(L"Ethernet speed renegotiated to " + std::to_wstring(speed / 1000000) + L" Mbps.");
          risk += 4;
        }
      }
    }

    if (prev.netAdapterOperStatuses.size() > 0 &&
        snapshot.netAdapterOperStatuses.size() < prev.netAdapterOperStatuses.size()) {
      diagnostics.push_back(L"Network interface reset detected: adapters bounced.");
      risk += 12;
    }

    if (snapshot.routeTableHash != 0 && prev.routeTableHash != 0 && snapshot.routeTableHash != prev.routeTableHash) {
      headline = L"Route table change detected.";
      insight = L"The IP forwarding table has changed unexpectedly.";
      diagnostics.push_back(L"Route table hash changed: routing may have shifted.");
      risk += 14;
    }

    if (prev.proxyEnabled >= 0 && snapshot.proxyEnabled != prev.proxyEnabled) {
      headline = L"Proxy configuration change detected.";
      insight = L"System proxy settings have been modified.";
      diagnostics.push_back(L"Proxy state changed: " + std::to_wstring(snapshot.proxyEnabled ? 1 : 0));
      risk += 14;
    }

    const int inboundDelta = snapshot.inboundConnections - prev.inboundConnections;
    if (inboundDelta > 20) {
      diagnostics.push_back(L"Inbound connection burst: +" + std::to_wstring(inboundDelta) + L" sockets.");
      risk += 6;
    }
    const int outboundDelta = snapshot.outboundConnections - prev.outboundConnections;
    if (outboundDelta > 30) {
      diagnostics.push_back(L"Outbound connection burst: +" + std::to_wstring(outboundDelta) + L" sockets.");
      risk += 8;
    }
    if (outboundDelta < -30) {
      diagnostics.push_back(L"Connection teardown spike: " + std::to_wstring(outboundDelta) + L" sockets.");
      risk += 4;
    }

    if (snapshot.tcpResets > prev.tcpResets && prev.tcpResets > 0) {
      const uint64_t resetDelta = snapshot.tcpResets - prev.tcpResets;
      if (resetDelta > 50) {
        headline = L"TCP reset spike detected.";
        insight = L"Abnormal number of TCP connections in terminal states.";
        diagnostics.push_back(L"TCP resets: +" + std::to_wstring(resetDelta) + L" in one sample.");
        risk += 12;
      }
    }

    if (snapshot.tcpRetransmits > prev.tcpRetransmits && prev.tcpRetransmits > 0) {
      const uint64_t retransDelta = snapshot.tcpRetransmits - prev.tcpRetransmits;
      if (retransDelta > 40) {
        headline = L"TCP retransmission spike detected.";
        insight = L"High retransmission rate indicates packet loss or congestion.";
        diagnostics.push_back(L"TCP retransmits: +" + std::to_wstring(retransDelta));
        risk += 12;
      }
    }

    if (snapshot.netPrimaryLinkSpeedBps > 0) {
      double utilization = 0.0;
      if (snapshot.netDownBytesPerSec + snapshot.netUpBytesPerSec > 0) {
        utilization = static_cast<double>(snapshot.netDownBytesPerSec + snapshot.netUpBytesPerSec) * 8.0 /
                      static_cast<double>(snapshot.netPrimaryLinkSpeedBps) * 100.0;
      }
      if (utilization >= 85.0) {
        headline = L"Bandwidth saturation detected.";
        insight = L"Aggregate throughput is near the link capacity.";
        diagnostics.push_back(L"Link utilization: " + std::to_wstring(static_cast<int>(utilization)) + L"%");
        risk += 12;
      }
    }

    if (snapshot.pingRttMs >= 0 && prev.pingRttMs >= 0) {
      if (snapshot.pingRttMs - prev.pingRttMs > 50) {
        headline = L"Latency spike detected.";
        insight = L"ICMP probe RTT jumped significantly.";
        diagnostics.push_back(L"Latency spike: " + std::to_wstring(prev.pingRttMs) + L"ms -> " + std::to_wstring(snapshot.pingRttMs) + L"ms");
        risk += 10;
      }
    }

    state_.pingRttSamples.push_back(snapshot.pingRttMs);
    if (state_.pingRttSamples.size() > 20) state_.pingRttSamples.erase(state_.pingRttSamples.begin());
    if (state_.pingRttSamples.size() >= 5) {
      double sum = 0.0;
      for (int v : state_.pingRttSamples) sum += v;
      double mean = sum / state_.pingRttSamples.size();
      double varSum = 0.0;
      for (int v : state_.pingRttSamples) {
        double d = v - mean;
        varSum += d * d;
      }
      state_.pingJitterStddev = std::sqrt(varSum / state_.pingRttSamples.size());
      if (state_.pingJitterStddev > 25.0) {
        headline = L"Jitter spike detected.";
        insight = L"ICMP probe latency variance exceeds the nominal envelope.";
        diagnostics.push_back(L"Jitter stddev: " + std::to_wstring(static_cast<int>(state_.pingJitterStddev)) + L"ms");
        risk += 10;
      }
    }

    if (snapshot.pingRttMs < 0 && prev.pingRttMs >= 0) {
      if (prev.tcpResets > snapshot.tcpResets) {
        headline = L"Packet loss spike detected.";
        insight = L"ICMP probe failed while TCP resets increased.";
        diagnostics.push_back(L"Packet loss: ICMP failed, resets up.");
        risk += 16;
      } else {
        headline = L"Gateway unreachable detected.";
        insight = L"ICMP probe to default gateway failed.";
        diagnostics.push_back(L"Gateway probe failed (was " + std::to_wstring(prev.pingRttMs) + L"ms).");
        risk += 16;
      }
    }

    if (snapshot.dnsResolutionOk == 0 && prev.dnsResolutionOk == 1) {
      headline = L"DNS resolution failure detected.";
      insight = L"DNS probe to google.com failed.";
      diagnostics.push_back(L"DNS probe returned failure.");
      risk += 16;
    }

    if (snapshot.dnsResolutionMs >= 0 && prev.dnsResolutionMs >= 0) {
      if (snapshot.dnsResolutionMs - prev.dnsResolutionMs > 100) {
        headline = L"DNS latency spike detected.";
        insight = L"DNS resolution time increased significantly.";
         diagnostics.push_back(L"DNS spike: " + std::to_wstring(prev.dnsResolutionMs) + L"ms -> " + std::to_wstring(snapshot.dnsResolutionMs) + L"ms");
        risk += 10;
      }
    }

    if (!prev.vpnAdapterDescriptions.empty() && snapshot.vpnAdapterDescriptions.empty()) {
      headline = L"VPN disconnect event detected.";
      insight = L"A VPN or tunnel adapter has been removed.";
      diagnostics.push_back(L"VPN adapter disappeared from interface list.");
      risk += 14;
    } else if (prev.vpnAdapterDescriptions.empty() && !snapshot.vpnAdapterDescriptions.empty()) {
      headline = L"VPN connect event detected.";
      insight = L"A VPN or tunnel adapter has been activated.";
      diagnostics.push_back(L"New VPN adapter detected in interface list.");
      risk += 6;
    }

    const int udpDelta = snapshot.udpConnectionCount - prev.udpConnectionCount;
    if (udpDelta < -40) {
      headline = L"UDP loss spike detected.";
      insight = L"Significant drop in active UDP connections.";
      diagnostics.push_back(L"UDP connections dropped by " + std::to_wstring(-udpDelta) + L".");
      risk += 10;
    }

    if (snapshot.outboundConnections < prev.outboundConnections * 0.5 && prev.outboundConnections > 20) {
      headline = L"Firewall drop event detected.";
      insight = L"Established connections dropped sharply without local action.";
      diagnostics.push_back(L"Connection collapse: " + std::to_wstring(prev.outboundConnections) + L" -> " + std::to_wstring(snapshot.outboundConnections));
      risk += 18;
    }

    std::set<std::wstring> currentRemotePorts;
    for (const auto& flow : snapshot.flows) {
      if (flow.state == L"ACTIVE") {
        auto colon = flow.remote.find(L':');
        if (colon != std::wstring::npos) {
          currentRemotePorts.insert(flow.remote.substr(0, colon));
        }
      }
    }
    if (currentRemotePorts.size() > 8) {
      diagnostics.push_back(L"Port scan pattern: " + std::to_wstring(currentRemotePorts.size()) + L" unique remote endpoints.");
      risk += 8;
    }
  }

  if (snapshot.latencyMs >= 45 || snapshot.outboundConnections >= 180) {
    diagnostics.push_back(L"Network latency or socket fan-out is above the nominal baseline.");
    risk += 10;
  }

  if (state_.hasPreviousSnapshot) {
    const int handleDelta = snapshot.handleCount - state_.previousSnapshot->handleCount;
    if (handleDelta > 10000) {
      headline = L"Handle surge detected: +" + std::to_wstring(handleDelta) + L" handles";
      insight = L"Rapid handle allocation may indicate a resource leak.";
      diagnostics.push_back(L"Handle count jumped by " + std::to_wstring(handleDelta) + L" in one sample.");
      risk += 12;
    } else if (handleDelta < -10000) {
      diagnostics.push_back(L"Handle count dropped by " + std::to_wstring(-handleDelta) + L" (mass release).");
      risk += 4;
    }
  }

  if (state_.hasPreviousSnapshot && cpuBaselineCaptured_) {
    const auto& prev = *state_.previousSnapshot;

    if (snapshot.cpuFamily != prev.cpuFamily || snapshot.cpuModel != prev.cpuModel || snapshot.cpuStepping != prev.cpuStepping) {
      headline = L"CPU model/stepping change detected.";
      insight = L"Processor identification changed between samples.";
      diagnostics.push_back(L"CPUID change: family " + std::to_wstring(prev.cpuFamily) + L"->" + std::to_wstring(snapshot.cpuFamily)
        + L" model " + std::to_wstring(prev.cpuModel) + L"->" + std::to_wstring(snapshot.cpuModel)
        + L" step " + std::to_wstring(prev.cpuStepping) + L"->" + std::to_wstring(snapshot.cpuStepping));
      risk += 30;
    }

    if (snapshot.cpuCores != prev.cpuCores || snapshot.cpuLogicalCpus != prev.cpuLogicalCpus) {
      headline = L"Core/thread count mismatch.";
      insight = L"CPU topology changed unexpectedly.";
      diagnostics.push_back(L"Cores: " + std::to_wstring(prev.cpuCores) + L"->" + std::to_wstring(snapshot.cpuCores)
        + L" | Logical: " + std::to_wstring(prev.cpuLogicalCpus) + L"->" + std::to_wstring(snapshot.cpuLogicalCpus));
      risk += 30;
    }

    if (snapshot.cpuHtEnabled != prev.cpuHtEnabled) {
      headline = L"Hyper-Threading / SMT state changed.";
      insight = L"SMT configuration altered.";
      diagnostics.push_back(L"HTT: " + std::wstring(prev.cpuHtEnabled ? L"enabled" : L"disabled")
        + L" -> " + std::wstring(snapshot.cpuHtEnabled ? L"enabled" : L"disabled"));
      risk += 25;
    }

    if (snapshot.cpuMicrocodeRev != prev.cpuMicrocodeRev) {
      headline = L"Microcode version change detected.";
      insight = L"CPU microcode was updated between samples.";
      diagnostics.push_back(L"Microcode: " + std::to_wstring(prev.cpuMicrocodeRev) + L" -> " + std::to_wstring(snapshot.cpuMicrocodeRev));
      risk += 25;
    }

    if (cpuBaseTscPerSec_ > 0 && snapshot.estimatedFrequencyMhz > 0) {
      const double baseMhz = (double)cpuBaseTscPerSec_ / 1000000.0;
      const double drift = std::abs(snapshot.estimatedFrequencyMhz - baseMhz) / baseMhz * 100.0;
      if (drift > 5.0) {
        headline = L"Base clock drift detected at " + std::to_wstring((int)drift) + L"%";
        insight = L"TSC timing relationship has shifted.";
        diagnostics.push_back(L"Estimated clock: " + std::to_wstring((int)snapshot.estimatedFrequencyMhz)
          + L" MHz vs base " + std::to_wstring((int)baseMhz) + L" MHz");
        risk += 10;
      }
    }

    if (snapshot.estimatedFrequencyMhz > 0 && cpuBaseTscPerSec_ > 0) {
      const double baseMhz = (double)cpuBaseTscPerSec_ / 1000000.0;
      if (snapshot.estimatedFrequencyMhz > baseMhz * 1.15) {
        diagnostics.push_back(L"Turbo boost active: " + std::to_wstring((int)snapshot.estimatedFrequencyMhz)
          + L" MHz (base " + std::to_wstring((int)baseMhz) + L" MHz)");
      }
    }

    if (snapshot.cpuPct >= 95.0 && snapshot.cpuCoreTempC >= 80.0) {
      headline = L"Thermal throttling detected.";
      insight = L"CPU temperature high under sustained load.";
      diagnostics.push_back(L"CPU at " + std::to_wstring((int)snapshot.cpuPct) + L"% with temp "
        + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C.");
      risk += 14;
    }

    if (snapshot.cpuPct >= 90.0 && snapshot.kernelUserRatio > 2.0) {
      headline = L"Power limit throttling (PL1) suspected.";
      insight = L"Kernel time disproportionately high under sustained load.";
      diagnostics.push_back(L"Kernel/user ratio: " + std::to_wstring((int)(snapshot.kernelUserRatio * 100)) + L"% at "
        + std::to_wstring((int)snapshot.cpuPct) + L"% CPU.");
      risk += 10;
    }

    if (snapshot.cpuPct >= 95.0 && snapshot.kernelUserRatio > 3.0) {
      headline = L"Power limit throttling (PL2) suspected.";
      insight = L"Extreme kernel time ratio indicates power budget exceeded.";
      diagnostics.push_back(L"PL2 indicator: kernel ratio " + std::to_wstring((int)(snapshot.kernelUserRatio * 100))
        + L"% at peak load.");
      risk += 12;
    }

    if (snapshot.cpuPct >= 85.0 && snapshot.kernelUserRatio > 1.5) {
      diagnostics.push_back(L"Current limit throttling indicator: elevated kernel time at high utilization.");
      risk += 6;
    }

    if (snapshot.cpuCoreTempC > 85.0) {
      headline = L"Package power excursion detected.";
      insight = L"CPU temperature exceeded safe operating envelope.";
      diagnostics.push_back(L"Package temp " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C at "
        + std::to_wstring((int)snapshot.cpuPct) + L"% load.");
      risk += 14;
    }

    if (snapshot.ipcEstimate > 0 && prev.ipcEstimate > 0) {
      const double ipcDelta = snapshot.ipcEstimate - prev.ipcEstimate;
      if (std::abs(ipcDelta) > 0.15) {
        diagnostics.push_back(L"Instruction retirement rate anomaly: IPC shift "
          + std::to_wstring((int)(ipcDelta * 100)) + L"%");
        risk += 6;
      }
    }

    if (snapshot.cpuFeaturesEdx != prev.cpuFeaturesEdx || snapshot.cpuExtFeatures != prev.cpuExtFeatures) {
      headline = L"CPU feature flags changed.";
      insight = L"Processor feature set altered between samples.";
      diagnostics.push_back(L"Features EDX: 0x" + std::to_wstring(snapshot.cpuFeaturesEdx)
        + L" ext: 0x" + std::to_wstring(snapshot.cpuExtFeatures));
      risk += 20;
    }
  }

  if (snapshot.cpuPct >= 95.0) {
    diagnostics.push_back(L"CPU utilization saturated at " + std::to_wstring((int)snapshot.cpuPct) + L"%.");
    risk += 8;
  }

  if (state_.hasPreviousSnapshot) {
    const double prevKuRatio = state_.previousSnapshot->kernelUserRatio;
    if (snapshot.kernelUserRatio > 2.5 && prevKuRatio < 1.5) {
      headline = L"Kernel/user time imbalance detected.";
      insight = L"Kernel time disproportionately increased.";
      diagnostics.push_back(L"Kernel/user ratio surged from " + std::to_wstring((int)(prevKuRatio * 100))
        + L"% to " + std::to_wstring((int)(snapshot.kernelUserRatio * 100)) + L"%");
      risk += 10;
    }
  }

  if (snapshot.cpuPct >= 70.0 && snapshot.interruptsPerSec > 500) {
    diagnostics.push_back(L"Interrupt load on CPU: " + std::to_wstring(snapshot.interruptsPerSec) + L"/s at "
      + std::to_wstring((int)snapshot.cpuPct) + L"% utilization.");
    risk += 6;
  }

  if (state_.hasPreviousSnapshot && cpuBaselineCaptured_) {
    bool prevVmx = (state_.previousSnapshot->cpuFeaturesEcx & (1 << 5)) != 0;
    bool currVmx = (snapshot.cpuFeaturesEcx & (1 << 5)) != 0;
    if (prevVmx != currVmx) {
      diagnostics.push_back(L"Virtualization instruction activity changed.");
      risk += 4;
    }
  }

  if (state_.hasPreviousSnapshot) {
    const auto& prev = *state_.previousSnapshot;

    if (prev.ramTotalBytes > 0 && snapshot.ramTotalBytes != prev.ramTotalBytes) {
      headline = L"Physical memory topology changed.";
      insight = L"Total physical memory differs between samples.";
      diagnostics.push_back(L"RAM total: " + std::to_wstring(prev.ramTotalBytes / (1024*1024))
        + L" -> " + std::to_wstring(snapshot.ramTotalBytes / (1024*1024)) + L" MB");
      risk += 30;
    }

    if (snapshot.ramAvailBytes > 0 && snapshot.ramAvailBytes < snapshot.ramTotalBytes * 0.05) {
      headline = L"Available memory critically depleted.";
      insight = L"Less than 5% of physical RAM available.";
      diagnostics.push_back(L"Available: " + std::to_wstring(snapshot.ramAvailBytes / (1024*1024))
        + L" MB / " + std::to_wstring(snapshot.ramTotalBytes / (1024*1024)) + L" MB");
      risk += 22;
    }

    const int64_t commitDelta = (int64_t)snapshot.commitUsedBytes - (int64_t)prev.commitUsedBytes;
    if (commitDelta > 512 * 1024 * 1024) {
      headline = L"Commit charge surge detected.";
      insight = L"Committed memory increased rapidly.";
      diagnostics.push_back(L"Commit: +" + std::to_wstring(commitDelta / (1024*1024)) + L" MB ("
        + std::to_wstring(snapshot.commitUsedBytes / (1024*1024)) + L"/"
        + std::to_wstring(snapshot.commitLimitBytes / (1024*1024)) + L" MB)");
      risk += 12;
    }

    if (snapshot.commitPressurePct > 90.0) {
      headline = L"Commit limit pressure at " + std::to_wstring((int)snapshot.commitPressurePct) + L"%";
      insight = L"Virtual address space approaching the commit limit.";
      diagnostics.push_back(L"Commit: " + std::to_wstring(snapshot.commitUsedBytes / (1024*1024))
        + L" / " + std::to_wstring(snapshot.commitLimitBytes / (1024*1024)) + L" MB");
      risk += 14;
    } else if (snapshot.commitPressurePct > 80.0) {
      diagnostics.push_back(L"Commit pressure elevated: " + std::to_wstring((int)snapshot.commitPressurePct) + L"%");
      risk += 6;
    }

    if (prev.workingSetTotalBytes > 0) {
      const int64_t wsDelta = (int64_t)snapshot.workingSetTotalBytes - (int64_t)prev.workingSetTotalBytes;
      if (wsDelta > 256 * 1024 * 1024) {
        headline = L"System working set growth detected.";
        insight = L"Working set expanding beyond reclaim capacity.";
        diagnostics.push_back(L"Working set: +" + std::to_wstring(wsDelta / (1024*1024)) + L" MB ("
          + std::to_wstring(snapshot.workingSetTotalBytes / (1024*1024)) + L" MB)");
        risk += 10;
      } else if (wsDelta < -256 * 1024 * 1024) {
        diagnostics.push_back(L"Working set trimmed: " + std::to_wstring(-wsDelta / (1024*1024)) + L" MB reclaimed");
        risk += 4;
      }
    }

    if (snapshot.pageFaultsDelta > 5000) {
      headline = L"Page fault rate spike: " + std::to_wstring(snapshot.pageFaultsDelta) + L" faults";
      insight = L"Excessive paging activity degrades performance.";
      diagnostics.push_back(L"Page faults: " + std::to_wstring(snapshot.pageFaultsDelta) + L" per sample");
      risk += 14;
    } else if (snapshot.pageFaultsDelta > 2000) {
      diagnostics.push_back(L"Elevated page faults: " + std::to_wstring(snapshot.pageFaultsDelta));
      risk += 6;
    }

    if (snapshot.hardPageFaultsDelta > 100) {
      headline = L"Hard page fault spike: " + std::to_wstring(snapshot.hardPageFaultsDelta) + L" faults";
      insight = L"Disk-backed page I/O causing severe latency.";
      risk += 18;
    }

    if (snapshot.modifiedListBytes > 128 * 1024 * 1024) {
      diagnostics.push_back(L"Modified page list growing: " + std::to_wstring(snapshot.modifiedListBytes / (1024*1024)) + L" MB pending writeback");
      risk += 8;
    }

    const uint64_t fragBytes = snapshot.freeListBytes + snapshot.zeroListBytes;
    if (prev.freeListBytes > 0) {
      const uint64_t prevFrag = prev.freeListBytes + prev.zeroListBytes;
      if (fragBytes > prevFrag * 1.5 && fragBytes > 64 * 1024 * 1024) {
        diagnostics.push_back(L"Memory fragmentation growing: " + std::to_wstring(fragBytes / (1024*1024)) + L" MB free/zero");
        risk += 8;
      }
    }

    if (snapshot.pagefilePctUsed > 90.0) {
      headline = L"Pagefile saturation at " + std::to_wstring((int)snapshot.pagefilePctUsed) + L"%";
      insight = L"Swap space nearly exhausted.";
      diagnostics.push_back(L"Pagefile: " + std::to_wstring(snapshot.pageFileUsedBytes / (1024*1024))
        + L" / " + std::to_wstring(snapshot.pageFileTotalBytes / (1024*1024)) + L" MB");
      risk += 16;
    } else if (snapshot.pagefilePctUsed > 75.0) {
      diagnostics.push_back(L"Pagefile usage elevated: " + std::to_wstring((int)snapshot.pagefilePctUsed) + L"%");
      risk += 6;
    }

    const int64_t pfDelta = (int64_t)snapshot.pageFileUsedBytes - (int64_t)prev.pageFileUsedBytes;
    if (pfDelta > 256 * 1024 * 1024) {
      diagnostics.push_back(L"Pagefile growth: +" + std::to_wstring(pfDelta / (1024*1024)) + L" MB");
      risk += 8;
    }

    if (snapshot.standbyListBytes > 0 && snapshot.standbyListBytes < 64 * 1024 * 1024) {
      diagnostics.push_back(L"Standby list depleted: " + std::to_wstring(snapshot.standbyListBytes / (1024*1024)) + L" MB");
      risk += 10;
    }

    if (prev.kernelPoolNonpagedBytes > 0) {
      const int64_t poolDelta = (int64_t)snapshot.kernelPoolNonpagedBytes - (int64_t)prev.kernelPoolNonpagedBytes;
      if (poolDelta > 16 * 1024 * 1024) {
        headline = L"Nonpaged pool growth: +" + std::to_wstring(poolDelta / (1024*1024)) + L" MB";
        insight = L"Kernel nonpaged pool may be leaking.";
        diagnostics.push_back(L"Nonpaged pool: " + std::to_wstring(snapshot.kernelPoolNonpagedBytes / (1024*1024)) + L" MB");
        risk += 12;
      }
    }

    if (prev.kernelPoolPagedBytes > 0) {
      const int64_t poolDelta = (int64_t)snapshot.kernelPoolPagedBytes - (int64_t)prev.kernelPoolPagedBytes;
      if (poolDelta > 32 * 1024 * 1024) {
        diagnostics.push_back(L"Paged pool growth: +" + std::to_wstring(poolDelta / (1024*1024)) + L" MB ("
          + std::to_wstring(snapshot.kernelPoolPagedBytes / (1024*1024)) + L" MB)");
        risk += 8;
      }
    }

    if (!snapshot.processes.empty() && !prev.processes.empty()) {
      uint64_t currentTotalWs = 0;
      uint64_t prevTotalWs = 0;
      for (const auto& p : snapshot.processes) currentTotalWs += p.ramBytes;
      for (const auto& p : prev.processes) prevTotalWs += p.ramBytes;
      if (currentTotalWs > prevTotalWs * 1.1 && currentTotalWs - prevTotalWs > 512 * 1024 * 1024) {
        diagnostics.push_back(L"Aggregate working set surge: +"
          + std::to_wstring((currentTotalWs - prevTotalWs) / (1024*1024)) + L" MB across all processes");
        risk += 10;
      }
    }

    if (snapshot.ramAvailBytes > 0 && snapshot.commitPressurePct > 85.0
        && snapshot.pageFaultsDelta < 500 && snapshot.cpuPct < 50.0) {
      diagnostics.push_back(L"Memory pressure recovery: avail " + std::to_wstring(snapshot.ramAvailBytes / (1024*1024))
        + L" MB, faults normalized");
      risk -= 4;
    }
  }

  if (snapshot.diskPctUsed > 95.0) {
    headline = L"Disk capacity critical at " + std::to_wstring((int)snapshot.diskPctUsed) + L"%";
    insight = L"Storage volume nearly full.";
    diagnostics.push_back(L"Disk: " + std::to_wstring(snapshot.diskFreeBytes / (1024*1024))
      + L" MB free / " + std::to_wstring(snapshot.diskTotalBytes / (1024*1024)) + L" MB");
    risk += 16;
  } else if (snapshot.diskPctUsed > 90.0) {
    diagnostics.push_back(L"Disk capacity elevated: " + std::to_wstring((int)snapshot.diskPctUsed) + L"% used");
    risk += 8;
  }

  if (snapshot.diskQueueLength > 4.0) {
    headline = L"Disk queue depth spike: " + std::to_wstring((int)snapshot.diskQueueLength);
    insight = L"I/O requests are queuing significantly.";
    diagnostics.push_back(L"Queue depth " + std::to_wstring((int)snapshot.diskQueueLength)
      + L" | read " + std::to_wstring((int)snapshot.diskReadLatencyMs) + L"ms"
      + L" | write " + std::to_wstring((int)snapshot.diskWriteLatencyMs) + L"ms");
    risk += 10;
  } else if (snapshot.diskQueueLength > 2.0) {
    diagnostics.push_back(L"Disk queue depth elevated: " + std::to_wstring((int)snapshot.diskQueueLength));
    risk += 4;
  }

  if (snapshot.diskReadLatencyMs > 20.0) {
    headline = L"Read latency spike: " + std::to_wstring((int)snapshot.diskReadLatencyMs) + L"ms";
    insight = L"Disk read operations are severely delayed.";
    risk += 10;
  } else if (snapshot.diskReadLatencyMs > 10.0) {
    diagnostics.push_back(L"Read latency elevated: " + std::to_wstring((int)snapshot.diskReadLatencyMs) + L"ms");
    risk += 4;
  }

  if (snapshot.diskWriteLatencyMs > 20.0) {
    headline = L"Write latency spike: " + std::to_wstring((int)snapshot.diskWriteLatencyMs) + L"ms";
    insight = L"Disk write operations are severely delayed.";
    risk += 10;
  } else if (snapshot.diskWriteLatencyMs > 10.0) {
    diagnostics.push_back(L"Write latency elevated: " + std::to_wstring((int)snapshot.diskWriteLatencyMs) + L"ms");
    risk += 4;
  }

  if (state_.hasPreviousSnapshot) {
    const auto& prev = *state_.previousSnapshot;
    const uint64_t totalIops = snapshot.diskReadIops + snapshot.diskWriteIops;
    const uint64_t prevTotalIops = prev.previousDiskReadIops + prev.previousDiskWriteIops;

    if (totalIops > 5000 && snapshot.cpuPct < 30.0) {
      diagnostics.push_back(L"Random I/O burst: " + std::to_wstring(totalIops) + L" IOPS");
      risk += 6;
    }

    const uint64_t totalBytesIo = snapshot.diskReadBytesPerSec + snapshot.diskWriteBytesPerSec;
    if (totalBytesIo > 200 * 1024 * 1024) {
      diagnostics.push_back(L"Sequential I/O burst: " + std::to_wstring(totalBytesIo / (1024*1024)) + L" MB/s");
      risk += 6;
    }

    if (totalIops > 10000) {
      headline = L"IOPS saturation at " + std::to_wstring(totalIops);
      insight = L"Disk IOPS at maximum sustainable rate.";
      risk += 12;
    }

    if (snapshot.diskTotalBytes != prev.diskTotalBytes && prev.diskTotalBytes > 0) {
      headline = L"Storage device topology changed.";
      diagnostics.push_back(L"Disk size: " + std::to_wstring(prev.diskTotalBytes / (1024*1024))
        + L" -> " + std::to_wstring(snapshot.diskTotalBytes / (1024*1024)) + L" MB");
      risk += 10;
    }

    if (snapshot.nvmeTempValid && snapshot.nvmeTempC > 70.0) {
      headline = L"NVMe temperature rise: " + std::to_wstring((int)snapshot.nvmeTempC) + L"C";
      insight = L"NVMe drive running hot.";
      risk += 10;
    }

    if (!snapshot.smartHealthOk) {
      headline = L"SSD health degradation detected.";
      insight = L"SMART reports imminent failure.";
      risk += 20;
    }

    const int64_t writeDelta = (int64_t)snapshot.diskWriteBytesPerSec - (int64_t)prev.previousDiskWriteBytesPerSec;
    if (writeDelta > 100 * 1024 * 1024) {
      diagnostics.push_back(L"Write throughput surge: +"
        + std::to_wstring(writeDelta / (1024*1024)) + L" MB/s");
      risk += 6;
    }

    const int64_t readDelta = (int64_t)snapshot.diskReadBytesPerSec - (int64_t)prev.previousDiskReadBytesPerSec;
    if (readDelta > 100 * 1024 * 1024) {
      diagnostics.push_back(L"Read throughput surge: +"
        + std::to_wstring(readDelta / (1024*1024)) + L" MB/s");
      risk += 6;
    }

    if (totalIops > prevTotalIops * 2 && totalIops > 3000) {
      diagnostics.push_back(L"Filesystem flush storm: IOPS " + std::to_wstring(prevTotalIops)
        + L" -> " + std::to_wstring(totalIops));
      risk += 8;
    }

    if (snapshot.diskWriteLatencyMs > 15.0 && prev.previousDiskWriteBytesPerSec < snapshot.diskWriteBytesPerSec * 2) {
      diagnostics.push_back(L"Cache flush latency: write "
        + std::to_wstring((int)snapshot.diskWriteLatencyMs) + L"ms at "
        + std::to_wstring(snapshot.diskWriteBytesPerSec / (1024*1024)) + L" MB/s");
      risk += 6;
    }

    if (snapshot.diskWriteBytesPerSec > 0 && snapshot.diskReadBytesPerSec == 0 && snapshot.cpuPct < 20.0) {
      diagnostics.push_back(L"Trim/discard activity suspected: write-only pattern");
      risk += 4;
    }

    if (snapshot.diskQueueLength < 0.1 && prev.diskQueueLength > 1.0) {
      diagnostics.push_back(L"Disk idle after heavy queue: possible sleep/wake cycle");
      risk += 2;
    }
  }

  if (snapshot.smartHealthOk && !state_.hasPreviousSnapshot) {
    diagnostics.push_back(L"SMART status: healthy");
  }

  if (!snapshot.processes.empty()) {
    const auto top = std::max_element(snapshot.processes.begin(), snapshot.processes.end(), [](const ProcessInfo& left, const ProcessInfo& right) {
      const double leftScore = left.cpuPct * 2.0 + (left.ramBytes / 1048576.0) * 0.02 + left.gpuPct * 1.5;
      const double rightScore = right.cpuPct * 2.0 + (right.ramBytes / 1048576.0) * 0.02 + right.gpuPct * 1.5;
      return leftScore < rightScore;
    });
    if (top != snapshot.processes.end()) {
      diagnostics.push_back(L"Top triage candidate: " + top->name + L" PID " + std::to_wstring(top->pid) + L" PPID " + std::to_wstring(top->parentPid));
      if (top->cpuPct >= 25.0 || top->ramBytes >= 2ull * 1024ull * 1024ull * 1024ull) {
        risk += 8;
      }
    }
  }

  if (state_.trackedPid != 0) {
    const auto tracked = std::find_if(snapshot.processes.begin(), snapshot.processes.end(), [this](const ProcessInfo& process) {
      return process.pid == state_.trackedPid;
    });
    if (tracked != snapshot.processes.end()) {
      diagnostics.push_back(L"Tracked task: " + tracked->name + L" | CPU " + FormatPercent(tracked->cpuPct) + L" | RAM " + FormatBytes(tracked->ramBytes));
    } else {
      diagnostics.push_back(L"Tracked task has exited or left the live process set.");
    }
  }

  // --- OS & Kernel Events (25 detections) ---
  if (state_.hasPreviousSnapshot) {
    const auto& prev = *state_.previousSnapshot;

    // 1. Kernel boot phase transition
    if (prev.bootPhase != snapshot.bootPhase) {
      const wchar_t* phases[] = { L"early boot", L"driver init", L"running" };
      const int prevPhase = std::clamp(prev.bootPhase, 0, 2);
      const int snapPhase = std::clamp(snapshot.bootPhase, 0, 2);
      headline = L"Kernel boot phase transition: " + std::wstring(phases[snapPhase]) + L".";
      insight = L"System boot phase has advanced.";
      diagnostics.push_back(L"Boot phase: " + std::wstring(phases[prevPhase]) + L" -> " + std::wstring(phases[snapPhase]));
      risk += 8;
    }

    // 2. Driver load event
    for (const auto& drv : snapshot.driverNames) {
      if (prev.driverNames.find(drv) == prev.driverNames.end()) {
        headline = L"Driver load event: " + drv;
        insight = L"A new kernel driver has been loaded into memory.";
        diagnostics.push_back(L"Driver loaded: " + drv);
        risk += 10;
      }
    }

    // 3. Driver unload event
    for (const auto& drv : prev.driverNames) {
      if (snapshot.driverNames.find(drv) == snapshot.driverNames.end()) {
        headline = L"Driver unload event: " + drv;
        insight = L"A kernel driver has been unloaded from memory.";
        diagnostics.push_back(L"Driver unloaded: " + drv);
        risk += 6;
      }
    }

    // 4. Driver count surge (proxy for callback registration)
    if (snapshot.driverCount > prev.driverCount + 3) {
      headline = L"Driver count surge detected.";
      insight = L"Multiple drivers loaded in short interval, possibly kernel callback registration burst.";
      diagnostics.push_back(L"Drivers: " + std::to_wstring(prev.driverCount) + L" -> " + std::to_wstring(snapshot.driverCount));
      risk += 12;
    }

    // 5. Driver count collapse
    if (prev.driverCount > snapshot.driverCount + 5 && prev.driverCount > 0) {
      headline = L"Driver unload burst detected.";
      insight = L"Multiple drivers unloaded simultaneously, possibly kernel callback failure.";
      diagnostics.push_back(L"Driver collapse: " + std::to_wstring(prev.driverCount) + L" -> " + std::to_wstring(snapshot.driverCount));
      risk += 14;
    }

    // 6. Handle object count anomaly (proxy for kernel object creation/deletion)
    if (prev.totalObjects > 0 && snapshot.totalObjects > 0) {
      const long long objDelta = static_cast<long long>(snapshot.totalObjects) - static_cast<long long>(prev.totalObjects);
      if (objDelta > 50000) {
        headline = L"Kernel object creation surge.";
        insight = L"Object count jumped by over 50k in one sample, indicating mass kernel object allocation.";
        diagnostics.push_back(L"Objects: +" + std::to_wstring(objDelta));
        risk += 14;
      } else if (objDelta < -50000) {
        headline = L"Kernel object mass deletion.";
        insight = L"Object count dropped by over 50k, indicating mass kernel object release.";
        diagnostics.push_back(L"Objects: " + std::to_wstring(objDelta));
        risk += 10;
      }
    }

    // 7. Handle count anomaly
    if (prev.totalHandles > 0 && snapshot.totalHandles > 0) {
      const long long hDelta = static_cast<long long>(snapshot.totalHandles) - static_cast<long long>(prev.totalHandles);
      if (hDelta > 30000) {
        headline = L"Handle table surge detected.";
        insight = L"Handle count jumped by over 30k, possibly indicating a handle leak.";
        diagnostics.push_back(L"Handles: +" + std::to_wstring(hDelta));
        risk += 12;
      } else if (hDelta < -30000) {
        diagnostics.push_back(L"Handle mass release: " + std::to_wstring(hDelta));
        risk += 4;
      }
    }

    // 8. Time change detection
    if (prev.systemTime100ns > 0 && snapshot.systemTime100ns > 0 &&
        snapshot.systemTime100ns >= prev.systemTime100ns && snapshot.uptimeMs >= prev.uptimeMs) {
      const long long timeDelta = static_cast<long long>(snapshot.systemTime100ns - prev.systemTime100ns);
      const long long expectedDelta = static_cast<long long>(snapshot.uptimeMs - prev.uptimeMs) * 10000LL;
      const long long drift = timeDelta - expectedDelta;
      if (drift > 100000000LL || drift < -100000000LL) {
        headline = L"System time change detected.";
        insight = L"System clock has been adjusted by more than 10 seconds.";
        diagnostics.push_back(L"Time drift: " + std::to_wstring(drift / 10000) + L" ms");
        risk += 16;
      }
    }

    // 9. Session start event
    if (snapshot.sessionCount > prev.sessionCount && prev.sessionCount > 0) {
      headline = L"Session start event detected.";
      insight = L"New user session has been created on the system.";
      diagnostics.push_back(L"Sessions: " + std::to_wstring(prev.sessionCount) + L" -> " + std::to_wstring(snapshot.sessionCount));
      risk += 8;
    }

    // 10. Session end event
    if (prev.sessionCount > snapshot.sessionCount && snapshot.sessionCount > 0) {
      headline = L"Session end event detected.";
      insight = L"A user session has been terminated.";
      diagnostics.push_back(L"Sessions: " + std::to_wstring(prev.sessionCount) + L" -> " + std::to_wstring(snapshot.sessionCount));
      risk += 6;
    }

    // 11. Critical process termination (session count drop to 0)
    if (prev.sessionCount > 0 && snapshot.sessionCount == 0) {
      headline = L"Critical session collapse detected.";
      insight = L"All user sessions have been terminated, indicating system-level process termination.";
      diagnostics.push_back(L"Session collapse: " + std::to_wstring(prev.sessionCount) + L" -> 0");
      risk += 20;
    }

    // 12. Process count burst (proxy for process notify events)
    const int procDelta = snapshot.processCount >= prev.processCount ?
      static_cast<int>(snapshot.processCount - prev.processCount) :
      -static_cast<int>(prev.processCount - snapshot.processCount);
    if (procDelta > 50) {
      headline = L"Process creation burst detected.";
      insight = L"Process count increased by over 50 in one sample, indicating mass process creation.";
      diagnostics.push_back(L"Processes: +" + std::to_wstring(procDelta));
      risk += 10;
    } else if (procDelta < -50) {
      headline = L"Process termination burst detected.";
      insight = L"Process count decreased by over 50 in one sample, indicating mass process termination.";
      diagnostics.push_back(L"Processes: " + std::to_wstring(procDelta));
      risk += 8;
    }

    // 13. Thread notify burst
    const int threadDelta = snapshot.threadCount >= prev.threadCount ?
      static_cast<int>(snapshot.threadCount - prev.threadCount) :
      -static_cast<int>(prev.threadCount - snapshot.threadCount);
    if (threadDelta > 200) {
      headline = L"Thread creation burst detected.";
      insight = L"Thread count increased by over 200 in one sample.";
      diagnostics.push_back(L"Threads: +" + std::to_wstring(threadDelta));
      risk += 10;
    } else if (threadDelta < -200) {
      headline = L"Thread termination burst detected.";
      insight = L"Thread count decreased by over 200 in one sample.";
      diagnostics.push_back(L"Threads: " + std::to_wstring(threadDelta));
      risk += 8;
    }

    // 14. Page fault spike (proxy for system call anomaly)
    if (prev.pageFaultsDelta > 0 && snapshot.pageFaultsDelta > 0) {
      const long long pfDelta = static_cast<long long>(snapshot.pageFaultsDelta) - static_cast<long long>(prev.pageFaultsDelta);
      if (pfDelta > 100000) {
        headline = L"System call anomaly detected.";
        insight = L"Page fault count surged by over 100k, indicating unusual memory access patterns.";
        diagnostics.push_back(L"Page faults: +" + std::to_wstring(pfDelta));
        risk += 12;
      }
    }

    // 15. I/O read burst (proxy for image load notify events)
    if (prev.ioReadBytesDelta > 0 && snapshot.ioReadBytesDelta > 0) {
      const long long ioDelta = static_cast<long long>(snapshot.ioReadBytesDelta) - static_cast<long long>(prev.ioReadBytesDelta);
      if (ioDelta > 500 * 1024 * 1024) {
        headline = L"I/O read burst detected.";
        insight = L"Read I/O increased by over 500 MB, possibly indicating large image load or driver read activity.";
        diagnostics.push_back(L"I/O read: +" + std::to_wstring(ioDelta / (1024 * 1024)) + L" MB");
        risk += 10;
      }
    }

    // 16. I/O write burst (proxy for registry callback events)
    if (prev.ioWriteBytesDelta > 0 && snapshot.ioWriteBytesDelta > 0) {
      const long long ioDelta = static_cast<long long>(snapshot.ioWriteBytesDelta) - static_cast<long long>(prev.ioWriteBytesDelta);
      if (ioDelta > 200 * 1024 * 1024) {
        headline = L"I/O write burst detected.";
        insight = L"Write I/O increased by over 200 MB, possibly indicating registry or config write activity.";
        diagnostics.push_back(L"I/O write: +" + std::to_wstring(ioDelta / (1024 * 1024)) + L" MB");
        risk += 10;
      }
    }

    // 17. Interrupt request event spike
    const uint64_t irqDelta = snapshot.totalInterruptCount >= prevTotalInterruptCount_ ? snapshot.totalInterruptCount - prevTotalInterruptCount_ : 0;
    if (irqDelta > 50000) {
      headline = L"Interrupt request event spike.";
      insight = L"Hardware interrupt count surged by over 50k, indicating elevated IRQ activity.";
      diagnostics.push_back(L"IRQ: +" + std::to_wstring(irqDelta));
      risk += 14;
    }

    // 18. DPC event spike
    const uint64_t dpcDelta = snapshot.totalDpcCount >= prevTotalDpcCount_ ? snapshot.totalDpcCount - prevTotalDpcCount_ : 0;
    if (dpcDelta > 30000) {
      headline = L"Deferred procedure call spike.";
      insight = L"DPC count surged by over 30k, indicating high deferred procedure activity.";
      diagnostics.push_back(L"DPC: +" + std::to_wstring(dpcDelta));
      risk += 14;
    }

    // 19. Context switch anomaly
    const uint64_t csDelta = snapshot.totalContextSwitches >= prevTotalContextSwitches_ ? snapshot.totalContextSwitches - prevTotalContextSwitches_ : 0;
    if (csDelta > 200000) {
      headline = L"Context switch anomaly detected.";
      insight = L"Context switch count surged by over 200k, indicating extreme scheduling pressure.";
      diagnostics.push_back(L"CS: +" + std::to_wstring(csDelta));
      risk += 16;
    }

    // 20. Watchdog timeout precursor (high CPU + high CS + high IRQ)
    if (snapshot.cpuPct >= 95.0 && snapshot.contextSwitchesPerSec > 40000 && irqDelta > 20000) {
      headline = L"Watchdog timeout precursor detected.";
      insight = L"System is under extreme load with high CPU, context switches, and interrupts — watchdog may trigger.";
      diagnostics.push_back(L"Watchdog: CPU " + std::to_wstring((int)snapshot.cpuPct) + L"%, CS " + std::to_wstring(snapshot.contextSwitchesPerSec) + L"/s");
      risk += 20;
    }

    // 21. Kernel panic precursor (multiple high-risk indicators)
    if (snapshot.cpuPct >= 98.0 && snapshot.ramTotalBytes > 0 && snapshot.ramUsedBytes > snapshot.ramTotalBytes * 95 / 100 && snapshot.diskQueueLength >= 4.0) {
      headline = L"Kernel panic precursor detected.";
      insight = L"System is critically overloaded: max CPU, exhausted RAM, and deep disk queue.";
      diagnostics.push_back(L"Panic precursor: CPU " + std::to_wstring((int)snapshot.cpuPct) + L"%, RAM " + FormatPercent(snapshot.ramUsedBytes * 100.0 / snapshot.ramTotalBytes) + L", DQ " + std::to_wstring(snapshot.diskQueueLength));
      risk += 20;
    }

    // 22. Bugcheck precursor (high DPC + high ISR + long scheduling delay)
    if (snapshot.readyThreadCount > 500 && snapshot.cpuPct >= 90.0 && snapshot.contextSwitchesPerSec > 50000) {
      headline = L"Bugcheck precursor detected.";
      insight = L"High ready thread count with extreme CPU and context switches may precede a bugcheck.";
      diagnostics.push_back(L"Bugcheck risk: " + std::to_wstring(snapshot.readyThreadCount) + L" ready, " + std::to_wstring((int)snapshot.cpuPct) + L"% CPU");
      risk += 18;
    }

    // 23. Kernel object creation (handle table growth)
    if (prev.totalHandles > 0 && snapshot.totalHandles > 0) {
      const long long hGrowth = static_cast<long long>(snapshot.totalHandles) - static_cast<long long>(prev.totalHandles);
      if (hGrowth > 10000 && hGrowth <= 30000) {
        diagnostics.push_back(L"Handle growth: +" + std::to_wstring(hGrowth) + L" (steady)");
        risk += 6;
      }
    }

    // 24. Device stack change (driver count delta of 1-3)
    if (snapshot.driverCount > prev.driverCount && snapshot.driverCount - prev.driverCount <= 3) {
      diagnostics.push_back(L"Device stack change: +" + std::to_wstring(snapshot.driverCount - prev.driverCount) + L" driver(s)");
      risk += 4;
    }

    // 25. System uptime anomaly (unexpected reboot detection)
    if (snapshot.uptimeMs < prev.uptimeMs && prev.uptimeMs > 60000) {
      headline = L"Unexpected system reboot detected.";
      insight = L"System uptime has decreased, indicating an unexpected restart or crash.";
      diagnostics.push_back(L"Uptime: " + std::to_wstring(prev.uptimeMs / 1000) + L"s -> " + std::to_wstring(snapshot.uptimeMs / 1000) + L"s");
      risk += 20;
    }
  }

  // --- Security & Integrity (25 detections) ---
  if (state_.hasPreviousSnapshot) {
    const auto& prev = *state_.previousSnapshot;

    // 1. Unsigned driver load
    for (const auto& drv : snapshot.unsignedDriverNames) {
      if (prev.unsignedDriverNames.find(drv) == prev.unsignedDriverNames.end()) {
        headline = L"Unsigned driver load: " + drv;
        insight = L"A kernel driver without a valid digital signature has been loaded.";
        diagnostics.push_back(L"Unsigned: " + drv);
        risk += 18;
      }
    }

    // 2. Code signature invalid (self)
    if (prev.selfSignatureValid == 1 && snapshot.selfSignatureValid == 0) {
      headline = L"Code signature invalid on executable.";
      insight = L"The running executable no longer passes signature verification.";
      diagnostics.push_back(L"Signature: valid -> invalid on " + snapshot.selfExePath);
      risk += 20;
    } else if (snapshot.selfSignatureValid == 0 && prev.selfSignatureValid != 0) {
      headline = L"Executable signature verification failed.";
      insight = L"The main executable does not have a valid code signature.";
      diagnostics.push_back(L"No valid signature on executable.");
      risk += 16;
    }

    // 3. Certificate chain failure (proxy: unsigned drivers)
    if (snapshot.unsignedDriverCount > prev.unsignedDriverCount && prev.unsignedDriverCount > 0) {
      headline = L"Certificate chain failure detected.";
      insight = L"Additional unsigned drivers loaded, indicating certificate chain issues.";
      diagnostics.push_back(L"Unsigned drivers: " + std::to_wstring(prev.unsignedDriverCount) + L" -> " + std::to_wstring(snapshot.unsignedDriverCount));
      risk += 14;
    }

    // 4. Tampered executable hash
    if (prev.selfHashComputed == 1 && snapshot.selfHashComputed == 0) {
      headline = L"Tampered executable hash detected.";
      insight = L"The executable file has been modified since last verification.";
      diagnostics.push_back(L"Executable hash verification changed.");
      risk += 20;
    }

    // 5. Binary reputation change (proxy: hash change)
    if (prev.selfHashComputed == 0 && snapshot.selfHashComputed == 1) {
      headline = L"Binary reputation restored.";
      insight = L"Executable hash now passes verification after previous failure.";
      diagnostics.push_back(L"Executable hash re-verified.");
      risk += 2;
    }

    // 6. Suspicious DLL sideloading (new hook/inject/detour modules)
    for (const auto& mod : snapshot.suspiciousModules) {
      if (prev.suspiciousModules.find(mod) == prev.suspiciousModules.end()) {
        headline = L"Suspicious DLL sideloading: " + mod;
        insight = L"A module with suspicious name characteristics has been loaded.";
        diagnostics.push_back(L"Suspicious module: " + mod);
        risk += 14;
      }
    }

    // 7. Suspicious script execution
    if (snapshot.suspiciousScriptHosts > prev.suspiciousScriptHosts && prev.suspiciousScriptHosts == 0) {
      headline = L"Suspicious script execution detected.";
      insight = L"Script host processes (wscript/cscript/mshta/powershell) detected running.";
      diagnostics.push_back(L"Script hosts: " + std::to_wstring(snapshot.suspiciousScriptHosts));
      risk += 12;
    }
    if (snapshot.suspiciousScriptHosts > 3) {
      headline = L"Script execution burst detected.";
      insight = L"Abnormal number of script host processes running simultaneously.";
      diagnostics.push_back(L"Script hosts: " + std::to_wstring(snapshot.suspiciousScriptHosts) + L" active");
      risk += 14;
    }

    // 8. Macro execution event (proxy: Office processes)
    if (snapshot.suspiciousScriptHosts > prev.suspiciousScriptHosts) {
      diagnostics.push_back(L"Macro/script activity increase detected.");
      risk += 6;
    }

    // 9. UAC prompt escalation
    if (snapshot.uacConsentProcesses > prev.uacConsentProcesses) {
      headline = L"UAC prompt escalation detected.";
      insight = L"User Account Control consent dialog is active, indicating privilege escalation request.";
      diagnostics.push_back(L"UAC consent processes: " + std::to_wstring(snapshot.uacConsentProcesses));
      risk += 10;
    }

    // 10. Admin token creation (proxy: UAC consent + high integrity)
    if (snapshot.uacConsentProcesses > 0 && snapshot.cpuPct > 50.0) {
      diagnostics.push_back(L"Admin token creation: UAC active under load.");
      risk += 8;
    }

    // 11. Protected process access (proxy: lsass access count changes)
    if (snapshot.lsassAccessCount > prev.lsassAccessCount) {
      headline = L"LSASS access attempt detected.";
      insight = L"Process count referencing lsass.exe has increased, indicating potential credential access.";
      diagnostics.push_back(L"LSASS references: " + std::to_wstring(snapshot.lsassAccessCount));
      risk += 18;
    }

    // 12. LSASS access attempt
    if (snapshot.lsassAccessCount > 3) {
      headline = L"LSASS enumeration pattern detected.";
      insight = L"Multiple processes have references to lsass.exe, a common credential dump target.";
      diagnostics.push_back(L"LSASS count: " + std::to_wstring(snapshot.lsassAccessCount));
      risk += 16;
    }

    // 13. Credential dump pattern (proxy: lsass + script host)
    if (snapshot.lsassAccessCount > 1 && snapshot.suspiciousScriptHosts > 0) {
      headline = L"Credential dump pattern detected.";
      insight = L"Script host processes running with LSASS references suggest credential harvesting.";
      diagnostics.push_back(L"Credential risk: " + std::to_wstring(snapshot.suspiciousScriptHosts) + L" scripts, " + std::to_wstring(snapshot.lsassAccessCount) + L" LSASS refs");
      risk += 20;
    }

    // 14. Anti-debugging indicator
    if (snapshot.debugPortActive == 1 && prev.debugPortActive == 0) {
      headline = L"Anti-debugging indicator detected.";
      insight = L"Debugger has been attached to the running process.";
      diagnostics.push_back(L"Debugger attached to process.");
      risk += 10;
    }

    // 15. Anti-VM indicator
    if (snapshot.vmIndicators > prev.vmIndicators && prev.vmIndicators == 0) {
      headline = L"Anti-VM indicator detected.";
      insight = L"Virtual machine guest services detected, indicating sandbox/analysis environment.";
      diagnostics.push_back(L"VM indicators: " + std::to_wstring(snapshot.vmIndicators));
      risk += 8;
    }

    // 16. Hook installation attempt
    if (snapshot.hookModulesDetected > prev.hookModulesDetected) {
      headline = L"Hook installation attempt detected.";
      insight = L"Modules with hook/inject/detour naming patterns have been loaded.";
      diagnostics.push_back(L"Hook modules: " + std::to_wstring(snapshot.hookModulesDetected));
      risk += 16;
    }

    // 17. Inline patch detection (proxy: PE header tamper)
    if (snapshot.peHeaderTamper > prev.peHeaderTamper && prev.peHeaderTamper == 0) {
      headline = L"Inline patch detected.";
      insight = L"PE header of a loaded module has been modified in memory.";
      diagnostics.push_back(L"PE tamper: " + std::to_wstring(snapshot.peHeaderTamper) + L" module(s)");
      risk += 18;
    }

    // 18. Import table patch detection (proxy: PE header tamper)
    if (snapshot.peHeaderTamper > 0) {
      diagnostics.push_back(L"Import table patch risk: " + std::to_wstring(snapshot.peHeaderTamper) + L" tampered headers.");
      risk += 8;
    }

    // 19. Syscall stub patch detection (proxy: PE tamper + hook modules)
    if (snapshot.peHeaderTamper > 0 && snapshot.hookModulesDetected > 0) {
      headline = L"Syscall stub patch risk detected.";
      insight = L"PE tampering combined with hook modules suggests syscall interception.";
      diagnostics.push_back(L"Syscall risk: " + std::to_wstring(snapshot.peHeaderTamper) + L" tamper, " + std::to_wstring(snapshot.hookModulesDetected) + L" hooks");
      risk += 18;
    }

    // 20. PE header tamper
    if (snapshot.peHeaderTamper > prev.peHeaderTamper) {
      headline = L"PE header tamper detected.";
      insight = L"Additional module headers have been modified in memory since last sample.";
      diagnostics.push_back(L"PE tamper delta: " + std::to_wstring(prev.peHeaderTamper) + L" -> " + std::to_wstring(snapshot.peHeaderTamper));
      risk += 16;
    }

    // 21. Integrity check failure
    if (snapshot.selfSignatureValid == 0 || snapshot.selfHashComputed == 0) {
      headline = L"Integrity check failure.";
      insight = L"Self-integrity verification failed for the running executable.";
      diagnostics.push_back(L"Self check: sig=" + std::to_wstring(snapshot.selfSignatureValid) + L" hash=" + std::to_wstring(snapshot.selfHashComputed));
      risk += 14;
    }

    // 22. Sandbox escape indicator (proxy: VM detection + hook modules)
    if (snapshot.vmIndicators > 0 && snapshot.hookModulesDetected > 0) {
      headline = L"Sandbox escape indicator detected.";
      insight = L"VM environment with hook modules suggests sandbox analysis or escape attempt.";
      diagnostics.push_back(L"Sandbox risk: VM=" + std::to_wstring(snapshot.vmIndicators) + L" hooks=" + std::to_wstring(snapshot.hookModulesDetected));
      risk += 16;
    }

    // 23. Privilege misuse pattern (proxy: UAC + admin processes)
    if (snapshot.uacConsentProcesses > 0 && snapshot.suspiciousScriptHosts > 0) {
      headline = L"Privilege misuse pattern detected.";
      insight = L"UAC escalation combined with script execution indicates privilege abuse.";
      diagnostics.push_back(L"Privilege risk: UAC=" + std::to_wstring(snapshot.uacConsentProcesses) + L" scripts=" + std::to_wstring(snapshot.suspiciousScriptHosts));
      risk += 14;
    }

    // 24. Suspicious scheduled task
    if (snapshot.scheduledTaskCount > prev.scheduledTaskCount + 5 && prev.scheduledTaskCount > 0) {
      headline = L"Suspicious scheduled task creation.";
      insight = L"Multiple new scheduled tasks have been created, a common persistence mechanism.";
      diagnostics.push_back(L"Tasks: " + std::to_wstring(prev.scheduledTaskCount) + L" -> " + std::to_wstring(snapshot.scheduledTaskCount));
      risk += 12;
    }

    // 25. Persistence mechanism detection
    if (snapshot.scheduledTaskCount > prev.scheduledTaskCount + 10 && prev.scheduledTaskCount > 0) {
      headline = L"Persistence mechanism detected.";
      insight = L"Large number of new scheduled tasks indicate persistence installation.";
      diagnostics.push_back(L"New tasks: +" + std::to_wstring(snapshot.scheduledTaskCount - prev.scheduledTaskCount));
      risk += 16;
    }
  }

  // --- Power & Battery (25 detections) ---
  if (state_.hasPreviousSnapshot) {
    const auto& prev = *state_.previousSnapshot;

    // 1. AC power connect
    if (prev.acLineStatus == 0 && snapshot.acLineStatus == 1) {
      headline = L"AC power connected.";
      insight = L"System has been connected to AC power.";
      diagnostics.push_back(L"AC line: disconnected -> connected.");
      risk += 4;
    }

    // 2. AC power disconnect
    if (prev.acLineStatus == 1 && snapshot.acLineStatus == 0) {
      headline = L"AC power disconnected.";
      insight = L"System has been disconnected from AC power.";
      diagnostics.push_back(L"AC line: connected -> disconnected.");
      risk += 6;
    }

    // 3. Battery present
    if (prev.batteryFlag == 128 && snapshot.batteryFlag != 128) {
      headline = L"Battery detected.";
      insight = L"A battery is now present in the system.";
      diagnostics.push_back(L"Battery: not present -> present.");
      risk += 2;
    }

    // 4. Battery removal
    if (prev.batteryFlag != 128 && snapshot.batteryFlag == 128) {
      headline = L"Battery removed.";
      insight = L"The battery is no longer detected.";
      diagnostics.push_back(L"Battery: present -> removed.");
      risk += 4;
    }

    // 5. Battery charge state
    if (snapshot.batteryLifePercent >= 0 && snapshot.batteryLifePercent <= 100 && prev.batteryLifePercent >= 0) {
      const int chargeDelta = snapshot.batteryLifePercent - prev.batteryLifePercent;
      if (chargeDelta > 5) {
        diagnostics.push_back(L"Battery charged: " + std::to_wstring(prev.batteryLifePercent) + L"% -> " + std::to_wstring(snapshot.batteryLifePercent) + L"%.");
        risk += 2;
      } else if (chargeDelta < -5) {
        diagnostics.push_back(L"Battery drained: " + std::to_wstring(prev.batteryLifePercent) + L"% -> " + std::to_wstring(snapshot.batteryLifePercent) + L"%.");
        risk += 4;
      }
    }

    // 6. Battery drain rate spike
    if (snapshot.batteryLifeTimeSec > 0 && prev.batteryLifeTimeSec > 0 && snapshot.acLineStatus == 0) {
      if (prev.batteryLifeTimeSec > snapshot.batteryLifeTimeSec + 600) {
        headline = L"Battery drain rate spike.";
        insight = L"Battery remaining time dropped by more than 10 minutes between samples.";
        diagnostics.push_back(L"Drain: " + std::to_wstring(prev.batteryLifeTimeSec / 60) + L"min -> " + std::to_wstring(snapshot.batteryLifeTimeSec / 60) + L"min.");
        risk += 10;
      }
    }

    // 7. Battery wear level
    if (snapshot.batteryWearLevel >= 0 && snapshot.batteryWearLevel != prev.batteryWearLevel && prev.batteryWearLevel >= 0) {
      if (snapshot.batteryWearLevel > 30) {
        headline = L"Battery wear level elevated.";
        insight = L"Battery wear has increased, indicating reduced capacity.";
        diagnostics.push_back(L"Wear: " + std::to_wstring(prev.batteryWearLevel) + L"% -> " + std::to_wstring(snapshot.batteryWearLevel) + L"%.");
        risk += 8;
      }
    }

    // 8. Battery cycle count
    if (snapshot.batteryCycleCount >= 0 && snapshot.batteryCycleCount != prev.batteryCycleCount && prev.batteryCycleCount >= 0) {
      const int cycleDelta = snapshot.batteryCycleCount - prev.batteryCycleCount;
      if (cycleDelta > 0) {
        diagnostics.push_back(L"Battery cycles: +" + std::to_wstring(cycleDelta) + L" (total: " + std::to_wstring(snapshot.batteryCycleCount) + L").");
        risk += 2;
      }
    }

    // 9. Charging speed change
    if (snapshot.batteryChargeRate != prev.batteryChargeRate && snapshot.batteryChargeRate != 0 && prev.batteryChargeRate != 0) {
      if (snapshot.batteryChargeRate < prev.batteryChargeRate * 0.5) {
        headline = L"Charging speed dropped.";
        insight = L"Battery charge rate has halved, possibly due to thermal throttling.";
        diagnostics.push_back(L"Charge rate: " + std::to_wstring(prev.batteryChargeRate) + L" -> " + std::to_wstring(snapshot.batteryChargeRate) + L" mW.");
        risk += 10;
      } else if (snapshot.batteryChargeRate > prev.batteryChargeRate * 2) {
        diagnostics.push_back(L"Charging speed increased: " + std::to_wstring(prev.batteryChargeRate) + L" -> " + std::to_wstring(snapshot.batteryChargeRate) + L" mW.");
        risk += 2;
      }
    }

    // 10. Fast charge state
    if (snapshot.batteryChargeRate > 40000 && prev.batteryChargeRate <= 40000) {
      headline = L"Fast charge state detected.";
      insight = L"Battery charge rate exceeds 40W, indicating fast charging.";
      diagnostics.push_back(L"Fast charge: " + std::to_wstring(snapshot.batteryChargeRate) + L" mW.");
      risk += 2;
    }

    // 11. Idle power draw rise
    if (snapshot.idlePowerDrawHigh == 1 && prevIdlePowerDrawHigh_ == 0) {
      headline = L"Idle power draw elevated.";
      insight = L"System is on battery with low CPU but draining quickly, indicating background activity.";
      diagnostics.push_back(L"Idle drain: battery " + std::to_wstring(snapshot.batteryLifeTimeSec / 60) + L"min remaining at " + std::to_wstring((int)snapshot.cpuPct) + L"% CPU.");
      risk += 10;
    }

    // 12. Suspended power state
    if (snapshot.sleepStateActive == 1 && prev.sleepStateActive == 0) {
      headline = L"Suspended power state.";
      insight = L"System has entered a suspended state.";
      diagnostics.push_back(L"Power state: suspended.");
      risk += 2;
    }

    // 13. Modern standby entry
    if (snapshot.modernStandbyActive == 1 && prev.modernStandbyActive != 1) {
      headline = L"Modern standby entry.";
      insight = L"System has entered Modern Standby (S0 Low Power Idle).";
      diagnostics.push_back(L"Standby: entered Modern Standby.");
      risk += 2;
    }

    // 14. Modern standby exit
    if (snapshot.modernStandbyActive == 0 && prev.modernStandbyActive == 1) {
      headline = L"Modern standby exit.";
      insight = L"System has exited Modern Standby.";
      diagnostics.push_back(L"Standby: exited Modern Standby.");
      risk += 2;
    }

    // 15. Sleep state entry (covered by rule 12)

    // 16. Sleep state exit
    if (snapshot.sleepStateActive == 0 && prev.sleepStateActive == 1) {
      headline = L"Sleep state exit.";
      insight = L"System has exited sleep state.";
      diagnostics.push_back(L"Sleep: exited sleep state.");
      risk += 2;
    }

    // 17. Hibernate entry
    if (snapshot.hibernateActive == 1 && prev.hibernateActive == 0) {
      headline = L"Hibernate entry.";
      insight = L"System is entering hibernation.";
      diagnostics.push_back(L"Hibernate: entering hibernation.");
      risk += 2;
    }

    // 18. Hibernate exit
    if (snapshot.hibernateActive == 0 && prev.hibernateActive == 1) {
      headline = L"Hibernate exit.";
      insight = L"System has exited hibernation.";
      diagnostics.push_back(L"Hibernate: exited hibernation.");
      risk += 2;
    }

    // 19. Power plan change
    if (snapshot.powerPlanIndex != prev.powerPlanIndex && prev.powerPlanIndex >= 0) {
      const wchar_t* plans[] = { L"Power Saver", L"Balanced", L"High Performance" };
      const int prevPlan = std::clamp(prev.powerPlanIndex, 0, 2);
      const int snapPlan = std::clamp(snapshot.powerPlanIndex, 0, 2);
      headline = L"Power plan changed.";
      insight = L"Active power plan has been modified.";
      diagnostics.push_back(L"Power plan: " + std::wstring(plans[prevPlan]) + L" -> " + std::wstring(plans[snapPlan]) + L".");
      risk += 8;
    }

    // 20. Power saver mode
    if (snapshot.powerSaverActive == 1 && prevPowerSaverActive_ == 0) {
      headline = L"Power saver mode activated.";
      insight = L"System has switched to power saving mode.";
      diagnostics.push_back(L"Power plan: Power Saver activated.");
      risk += 2;
    }

    // 21. High performance mode
    if (snapshot.highPerfActive == 1 && prevHighPerfActive_ == 0) {
      headline = L"High performance mode activated.";
      insight = L"System has switched to high performance mode, increasing power draw.";
      diagnostics.push_back(L"Power plan: High Performance activated.");
      risk += 8;
    }

    // 22. Balanced mode
    if (snapshot.balancedActive == 1 && prev.highPerfActive == 1) {
      headline = L"Balanced mode activated.";
      insight = L"System switched from High Performance to Balanced.";
      diagnostics.push_back(L"Power plan: Balanced mode restored.");
      risk += 2;
    }

    // 23. CPU package power cap
    if (snapshot.cpuPackagePowerCap >= 0 && snapshot.cpuPackagePowerCap != prev.cpuPackagePowerCap && prev.cpuPackagePowerCap >= 0) {
      if (snapshot.cpuPackagePowerCap < prev.cpuPackagePowerCap) {
        headline = L"CPU package power cap reduced.";
        insight = L"CPU power cap has been lowered, limiting maximum CPU performance.";
        diagnostics.push_back(L"CPU cap: " + std::to_wstring(prev.cpuPackagePowerCap) + L"% -> " + std::to_wstring(snapshot.cpuPackagePowerCap) + L"%.");
        risk += 8;
      } else {
        diagnostics.push_back(L"CPU cap: " + std::to_wstring(prev.cpuPackagePowerCap) + L"% -> " + std::to_wstring(snapshot.cpuPackagePowerCap) + L"%.");
        risk += 2;
      }
    }

    // 24. System-wide power cap
    if (snapshot.systemPowerCap >= 0 && snapshot.systemPowerCap != prev.systemPowerCap && prev.systemPowerCap >= 0) {
      headline = L"System-wide power cap changed.";
      insight = L"System power limit has been modified.";
      diagnostics.push_back(L"System cap: " + std::to_wstring(prev.systemPowerCap) + L"% -> " + std::to_wstring(snapshot.systemPowerCap) + L"%.");
      risk += 8;
    }

    // 25. Battery temperature rise
    if (snapshot.batteryTemperature >= 0 && prev.batteryTemperature >= 0) {
      if (snapshot.batteryTemperature > prev.batteryTemperature + 10) {
        headline = L"Battery temperature rising.";
        insight = L"Battery temperature has increased by more than 10C.";
        diagnostics.push_back(L"Battery temp: " + std::to_wstring(prev.batteryTemperature) + L"C -> " + std::to_wstring(snapshot.batteryTemperature) + L"C.");
        risk += 10;
      }
    }
  }

  // --- Thermal & Cooling (25 detections) ---
  if (state_.hasPreviousSnapshot) {
    const auto& prev = *state_.previousSnapshot;

    // 1. CPU package temperature rise
    if (snapshot.cpuCoreTempC > prev.cpuCoreTempC + 10.0 && snapshot.cpuCoreTempC > 50.0) {
      headline = L"CPU temperature rising.";
      insight = L"CPU package temperature increased by more than 10C above 50C.";
      diagnostics.push_back(L"CPU temp: " + std::to_wstring((int)prev.cpuCoreTempC) + L"C -> " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C.");
      risk += 12;
    }

    // 2. CPU core temperature rise
    if (snapshot.cpuCoreTempC > prevCpuCoreTempC_ + 8.0 && snapshot.cpuCoreTempC > 55.0) {
      headline = L"CPU core temperature rising.";
      insight = L"Average CPU core temperature increased by more than 8C.";
      diagnostics.push_back(L"Core temp: " + std::to_wstring((int)prevCpuCoreTempC_) + L"C -> " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C.");
      risk += 12;
    }

    // 3. GPU temperature rise
    if (snapshot.gpuTempC > prev.gpuTempC + 15.0 && snapshot.gpuTempC > 60.0 && !snapshot.gpuTempEstimated) {
      headline = L"GPU temperature rising.";
      insight = L"GPU temperature increased by more than 15C above 60C.";
      diagnostics.push_back(L"GPU temp: " + std::to_wstring((int)prev.gpuTempC) + L"C -> " + std::to_wstring((int)snapshot.gpuTempC) + L"C.");
      risk += 12;
    }

    // 4. VRM temperature rise
    if (snapshot.vrmTempC > prevVrmTempC_ + 8.0 && snapshot.vrmTempC > 60.0) {
      headline = L"VRM temperature rising.";
      insight = L"Voltage regulator module temperature increased significantly.";
      diagnostics.push_back(L"VRM temp: " + std::to_wstring((int)prevVrmTempC_) + L"C -> " + std::to_wstring((int)snapshot.vrmTempC) + L"C.");
      risk += 10;
    }

    // 5. Motherboard temperature rise
    if (snapshot.motherboardTempC > prevMotherboardTempC_ + 5.0 && snapshot.motherboardTempC > 40.0) {
      headline = L"Motherboard temperature rising.";
      insight = L"Motherboard sensor temperature increased by more than 5C.";
      diagnostics.push_back(L"MB temp: " + std::to_wstring((int)prevMotherboardTempC_) + L"C -> " + std::to_wstring((int)snapshot.motherboardTempC) + L"C.");
      risk += 10;
    }

    // 6. SSD temperature rise
    if (snapshot.storageTempC > prev.storageTempC + 8.0 && snapshot.storageTempC > 45.0) {
      headline = L"SSD temperature rising.";
      insight = L"Storage drive temperature increased by more than 8C.";
      diagnostics.push_back(L"SSD temp: " + std::to_wstring((int)prev.storageTempC) + L"C -> " + std::to_wstring((int)snapshot.storageTempC) + L"C.");
      risk += 10;
    }

    // 7. Fan speed increase
    if (snapshot.fanSpeeds.size() == prevFanSpeeds_.size() && !snapshot.fanSpeeds.empty()) {
      for (size_t i = 0; i < snapshot.fanSpeeds.size() && i < prevFanSpeeds_.size(); ++i) {
        if (snapshot.fanSpeeds[i] > prevFanSpeeds_[i] * 1.5 && snapshot.fanSpeeds[i] > 1000) {
          headline = L"Fan speed surge detected.";
          insight = L"Fan RPM increased by over 50%, indicating active cooling response.";
          diagnostics.push_back(L"Fan " + std::to_wstring(i) + L": " + std::to_wstring(prevFanSpeeds_[i]) + L" -> " + std::to_wstring(snapshot.fanSpeeds[i]) + L" RPM.");
          risk += 6;
        }
      }
    }

    // 8. Fan speed decrease
    if (snapshot.fanSpeeds.size() == prevFanSpeeds_.size() && !snapshot.fanSpeeds.empty()) {
      for (size_t i = 0; i < snapshot.fanSpeeds.size() && i < prevFanSpeeds_.size(); ++i) {
        if (prevFanSpeeds_[i] > 1000 && snapshot.fanSpeeds[i] < prevFanSpeeds_[i] * 0.5) {
          headline = L"Fan speed drop detected.";
          insight = L"Fan RPM dropped by over 50% under load, possibly indicating fan controller issue.";
          diagnostics.push_back(L"Fan " + std::to_wstring(i) + L": " + std::to_wstring(prevFanSpeeds_[i]) + L" -> " + std::to_wstring(snapshot.fanSpeeds[i]) + L" RPM.");
          risk += 10;
        }
      }
    }

    // 9. Fan stall
    if (!prevFanSpeeds_.empty()) {
      for (size_t i = 0; i < prevFanSpeeds_.size(); ++i) {
        if (prevFanSpeeds_[i] > 500) {
          int curSpeed = (i < snapshot.fanSpeeds.size()) ? snapshot.fanSpeeds[i] : 0;
          if (curSpeed == 0) {
            headline = L"Fan stall detected.";
            insight = L"A previously spinning fan has stopped while system is under load.";
            diagnostics.push_back(L"Fan " + std::to_wstring(i) + L" stalled: " + std::to_wstring(prevFanSpeeds_[i]) + L" -> 0 RPM.");
            risk += 16;
          }
        }
      }
    }

    // 10. Fan failure
    if (snapshot.fanCount < prevFanCount_ && prevFanCount_ > 0) {
      headline = L"Fan failure detected.";
      insight = L"A fan is no longer reported by the hardware monitoring subsystem.";
      diagnostics.push_back(L"Fan count: " + std::to_wstring(prevFanCount_) + L" -> " + std::to_wstring(snapshot.fanCount) + L".");
      risk += 18;
    }

    // 11. Pump failure
    if (snapshot.pumpPresent && snapshot.pumpSpeed == 0 && prevPumpSpeed_ > 0) {
      headline = L"Water pump failure detected.";
      insight = L"Water cooling pump has stopped while previously running.";
      diagnostics.push_back(L"Pump: " + std::to_wstring(prevPumpSpeed_) + L" -> 0 RPM.");
      risk += 20;
    }

    // 12. Cooling loop anomaly
    if (snapshot.cpuCoreTempC > 70.0 && !snapshot.fanSpeeds.empty() && snapshot.fanSpeeds[0] < 500) {
      headline = L"Cooling loop anomaly detected.";
      insight = L"CPU temperature is high but fan speed is low, indicating cooling system issue.";
      diagnostics.push_back(L"Cooling: CPU " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C at " + std::to_wstring(snapshot.fanSpeeds[0]) + L" RPM.");
      risk += 16;
    }

    // 13. Thermal throttling onset
    if (snapshot.cpuThrottling == 1 && prevCpuThrottling_ == 0) {
      headline = L"Thermal throttling onset.";
      insight = L"CPU has entered thermal throttle state due to high temperature.";
      diagnostics.push_back(L"Throttle: CPU at " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C, " + std::to_wstring((int)snapshot.cpuPct) + L"% util.");
      risk += 18;
    }

    // 14. Thermal throttling cleared
    if (snapshot.cpuThrottling == 0 && prevCpuThrottling_ == 1) {
      headline = L"Thermal throttling cleared.";
      insight = L"CPU has exited thermal throttle state.";
      diagnostics.push_back(L"Throttle cleared: CPU temp now " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C.");
      risk += 2;
    }

    // 15. Thermal sensor unavailable
    if (snapshot.thermalSensorFailures > prevThermalSensorFailures_) {
      headline = L"Thermal sensor unavailable.";
      insight = L"A thermal zone returned invalid or null readings.";
      diagnostics.push_back(L"Sensor failures: " + std::to_wstring(prevThermalSensorFailures_) + L" -> " + std::to_wstring(snapshot.thermalSensorFailures) + L".");
      risk += 10;
    }

    // 16. Thermal sensor drift
    if (snapshot.cpuCoreTempMax > 0.0 && snapshot.cpuCoreTempC > 0.0) {
      const double drift = snapshot.cpuCoreTempMax - snapshot.cpuCoreTempC;
      if (drift > 25.0) {
        headline = L"Thermal sensor drift detected.";
        insight = L"Large spread between hottest and average core temperature indicates uneven cooling.";
        diagnostics.push_back(L"Core spread: " + std::to_wstring((int)drift) + L"C (max " + std::to_wstring((int)snapshot.cpuCoreTempMax) + L"C).");
        risk += 10;
      }
    }

    // 17. Hotspot temperature spike
    if (snapshot.cpuCoreTempMax > prevCpuCoreTempMax_ + 15.0 && snapshot.cpuCoreTempMax > 80.0) {
      headline = L"Hotspot temperature spike.";
      insight = L"Hottest core temperature spiked by more than 15C, indicating localized overheating.";
      diagnostics.push_back(L"Hotspot: " + std::to_wstring((int)prevCpuCoreTempMax_) + L"C -> " + std::to_wstring((int)snapshot.cpuCoreTempMax) + L"C.");
      risk += 14;
    }

    // 18. Ambient temperature rise
    if (snapshot.ambientTempC > prevAmbientTempC_ + 5.0 && snapshot.ambientTempC > 30.0) {
      headline = L"Ambient temperature rise.";
      insight = L"Estimated ambient/room temperature has increased, reducing cooling efficiency.";
      diagnostics.push_back(L"Ambient: " + std::to_wstring((int)prevAmbientTempC_) + L"C -> " + std::to_wstring((int)snapshot.ambientTempC) + L"C.");
      risk += 8;
    }

    // 19. Overtemperature warning
    if (snapshot.cpuCoreTempC >= 85.0 || snapshot.gpuTempC >= 85.0 || snapshot.storageTempC >= 65.0) {
      headline = L"Overtemperature warning.";
      insight = L"Temperature has exceeded the safe operating envelope.";
      diagnostics.push_back(L"Temp: CPU " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C, GPU " + std::to_wstring((int)snapshot.gpuTempC) + L"C, SSD " + std::to_wstring((int)snapshot.storageTempC) + L"C.");
      risk += 16;
    }

    // 20. Critical temperature warning
    if (snapshot.cpuCoreTempC >= 95.0 || snapshot.gpuTempC >= 95.0) {
      headline = L"Critical temperature warning.";
      insight = L"Temperature at critical level. Hardware may shut down to prevent damage.";
      diagnostics.push_back(L"Critical temp: CPU " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C, GPU " + std::to_wstring((int)snapshot.gpuTempC) + L"C.");
      risk += 20;
    }

    // 21. Thermal hysteresis event (temp dropped >5C between samples while previously hot)
    if (prev.cpuCoreTempC > 70.0 && snapshot.cpuCoreTempC < prev.cpuCoreTempC - 5.0) {
      headline = L"Thermal hysteresis detected.";
      insight = L"Temperature dropped rapidly between samples, indicating unstable thermal state or cooler transition.";
      diagnostics.push_back(L"Hysteresis: " + std::to_wstring((int)prev.cpuCoreTempC) + L"C -> " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C.");
      risk += 10;
    }

    // 22. Heat soak detection
    if (snapshot.cpuCoreTempC > 70.0 && snapshot.cpuPct > 80.0) {
      if (heatSoakBaseline_ == 0.0) heatSoakBaseline_ = snapshot.cpuCoreTempC;
      if (snapshot.cpuCoreTempC > heatSoakBaseline_ + 10.0) {
        headline = L"Heat soak detected.";
        insight = L"CPU temperature has risen steadily under sustained load, indicating heat soak.";
        diagnostics.push_back(L"Heat soak: +10C above " + std::to_wstring((int)heatSoakBaseline_) + L"C baseline.");
        risk += 12;
      }
    } else {
      heatSoakBaseline_ = 0.0;
    }

    // 23. Cooling curve change
    if (snapshot.cpuCoreTempC < prev.cpuCoreTempC - 5.0 && prev.cpuPct > 80.0 && snapshot.cpuPct < 30.0) {
      headline = L"Cooling curve change.";
      insight = L"CPU temperature dropped quickly after load reduction, indicating cooling system response.";
      diagnostics.push_back(L"Cooling: " + std::to_wstring((int)prev.cpuCoreTempC) + L"C -> " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C after load drop.");
      risk += 2;
    }

    // 24. Thermal recovery event
    if (prev.cpuCoreTempC >= 85.0 && snapshot.cpuCoreTempC < 70.0) {
      headline = L"Thermal recovery event.";
      insight = L"System has recovered from overtemperature condition.";
      diagnostics.push_back(L"Recovery: " + std::to_wstring((int)prev.cpuCoreTempC) + L"C -> " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C.");
      risk += 2;
    }

    // 25. Airflow obstruction indicator
    if (snapshot.cpuCoreTempC > 70.0 && !snapshot.fanSpeeds.empty() && snapshot.fanSpeeds.size() == prevFanSpeeds_.size()) {
      bool allFansMax = true;
      for (size_t i = 0; i < snapshot.fanSpeeds.size(); ++i) {
        int maxFan = 0;
        if (i < prevFanSpeeds_.size()) maxFan = std::max(prevFanSpeeds_[i], snapshot.fanSpeeds[i]);
        if (maxFan < 2000) allFansMax = false;
      }
      if (allFansMax && snapshot.cpuCoreTempC > prev.cpuCoreTempC) {
        headline = L"Airflow obstruction suspected.";
        insight = L"Fans at high speed but temperature still rising, indicating possible airflow blockage.";
        diagnostics.push_back(L"Airflow: fans at high RPM, temp " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C rising.");
        risk += 14;
      }
    }
  }

  // --- Hardware Sensors & Board (25 detections) ---
  if (state_.hasPreviousSnapshot) {
    const auto& prev = *state_.previousSnapshot;

    // 1. Embedded controller event
    if (snapshot.ecEvents > prev.ecEvents) {
      headline = L"Embedded controller event detected.";
      insight = L"Embedded controller event count increased, indicating low-level hardware event.";
      diagnostics.push_back(L"EC events: +" + std::to_wstring(snapshot.ecEvents - prev.ecEvents) + L".");
      risk += 8;
    }

    // 6. Voltage rail anomaly
    if (snapshot.voltage12V > 0 && prev.voltage12V > 0) {
      const double delta12 = std::abs(snapshot.voltage12V - prev.voltage12V);
      if (delta12 > 0.5) {
        headline = L"Voltage rail anomaly detected.";
        insight = L"12V rail voltage fluctuated by more than 0.5V between samples.";
        diagnostics.push_back(L"12V: " + std::to_wstring((int)(prev.voltage12V * 1000)) + L"mV -> " + std::to_wstring((int)(snapshot.voltage12V * 1000)) + L"mV.");
        risk += 12;
      }
    }

    // 7. 12V rail drop
    if (snapshot.voltage12V > 0 && prev.voltage12V > 0 && snapshot.voltage12V < prev.voltage12V - 0.3) {
      headline = L"12V rail voltage drop.";
      insight = L"12V supply voltage dropped by more than 300mV, indicating power supply stress.";
      diagnostics.push_back(L"12V drop: " + std::to_wstring((int)(prev.voltage12V * 1000)) + L" -> " + std::to_wstring((int)(snapshot.voltage12V * 1000)) + L" mV.");
      risk += 14;
    }

    // 8. 5V rail drop
    if (snapshot.voltage5V > 0 && prev.voltage5V > 0 && snapshot.voltage5V < prev.voltage5V - 0.2) {
      headline = L"5V rail voltage drop.";
      insight = L"5V supply voltage dropped by more than 200mV.";
      diagnostics.push_back(L"5V drop: " + std::to_wstring((int)(prev.voltage5V * 1000)) + L" -> " + std::to_wstring((int)(snapshot.voltage5V * 1000)) + L" mV.");
      risk += 14;
    }

    // 9. 3.3V rail drop
    if (snapshot.voltage33V > 0 && prev.voltage33V > 0 && snapshot.voltage33V < prev.voltage33V - 0.15) {
      headline = L"3.3V rail voltage drop.";
      insight = L"3.3V supply voltage dropped by more than 150mV.";
      diagnostics.push_back(L"3.3V drop: " + std::to_wstring((int)(prev.voltage33V * 1000)) + L" -> " + std::to_wstring((int)(snapshot.voltage33V * 1000)) + L" mV.");
      risk += 12;
    }

    // 10. Vcore fluctuation
    if (snapshot.voltageVcore > 0 && prev.voltageVcore > 0) {
      const double vcoreDelta = std::abs(snapshot.voltageVcore - prev.voltageVcore);
      if (vcoreDelta > 0.1) {
        headline = L"Vcore voltage fluctuation.";
        insight = L"CPU core voltage fluctuated by more than 100mV, indicating VRM instability.";
        diagnostics.push_back(L"Vcore: " + std::to_wstring((int)(prev.voltageVcore * 1000)) + L" -> " + std::to_wstring((int)(snapshot.voltageVcore * 1000)) + L" mV.");
        risk += 10;
      }
    }

    // 11. VRAM voltage fluctuation
    if (snapshot.voltageVram > 0 && prev.voltageVram > 0) {
      const double vramDelta = std::abs(snapshot.voltageVram - prev.voltageVram);
      if (vramDelta > 0.05) {
        headline = L"VRAM voltage fluctuation.";
        insight = L"Memory/VRAM voltage fluctuated by more than 50mV.";
        diagnostics.push_back(L"VRAM V: " + std::to_wstring((int)(prev.voltageVram * 1000)) + L" -> " + std::to_wstring((int)(snapshot.voltageVram * 1000)) + L" mV.");
        risk += 10;
      }
    }

    // 12. Chipset sensor fault
    if (snapshot.sensorPollFailures > prevSensorPollFailures_ && snapshot.sensorPollFailures > 0) {
      headline = L"Chipset sensor fault.";
      insight = L"Sensor polling failures have increased, indicating chipset sensor issues.";
      diagnostics.push_back(L"Sensor faults: " + std::to_wstring(prevSensorPollFailures_) + L" -> " + std::to_wstring(snapshot.sensorPollFailures) + L".");
      risk += 14;
    }

    // 13. Motherboard sensor fault
    if (snapshot.boardTempHotspot > 0 && prev.boardTempHotspot > 0) {
      const double boardDelta = std::abs(snapshot.boardTempHotspot - prev.boardTempHotspot);
      if (boardDelta > 15.0) {
        headline = L"Motherboard sensor fault.";
        insight = L"Board temperature reading jumped by more than 15C, indicating sensor anomaly.";
        diagnostics.push_back(L"Board temp: " + std::to_wstring((int)prev.boardTempHotspot) + L"C -> " + std::to_wstring((int)snapshot.boardTempHotspot) + L"C.");
        risk += 14;
      }
    }

    // 14. PCIe bus error
    if (snapshot.pcieErrors > prev.pcieErrors) {
      headline = L"PCIe bus error detected.";
      insight = L"PCIe bus error count increased, indicating link instability.";
      diagnostics.push_back(L"PCIe errors: +" + std::to_wstring(snapshot.pcieErrors - prev.pcieErrors) + L".");
      risk += 12;
    }

    // 15. USB controller reset
    if (snapshot.usbResets > prev.usbResets) {
      headline = L"USB controller reset detected.";
      insight = L"USB controller has been reset, indicating USB device or controller instability.";
      diagnostics.push_back(L"USB resets: +" + std::to_wstring(snapshot.usbResets - prev.usbResets) + L".");
      risk += 8;
    }

    // 16. SATA controller reset
    if (snapshot.sataResets > prev.sataResets) {
      headline = L"SATA controller reset detected.";
      insight = L"SATA controller has been reset, indicating storage link instability.";
      diagnostics.push_back(L"SATA resets: +" + std::to_wstring(snapshot.sataResets - prev.sataResets) + L".");
      risk += 10;
    }

    // 17. Thunderbolt controller event
    if (snapshot.thunderboltEvents > prev.thunderboltEvents) {
      headline = L"Thunderbolt controller event.";
      insight = L"Thunderbolt controller event detected, indicating dock or device connectivity change.";
      diagnostics.push_back(L"TB events: +" + std::to_wstring(snapshot.thunderboltEvents - prev.thunderboltEvents) + L".");
      risk += 6;
    }

    // 18. TPM state change
    if (snapshot.tpmReady != prev.tpmReady && prev.tpmPresent == 1) {
      headline = L"TPM state change detected.";
      insight = L"Trusted Platform Module readiness state has changed.";
      diagnostics.push_back(L"TPM: " + std::wstring(prev.tpmReady ? L"ready" : L"not ready") + L" -> " + std::wstring(snapshot.tpmReady ? L"ready" : L"not ready") + L".");
      risk += 14;
    }

    // 19. TPM failure
    if (prev.tpmReady == 1 && snapshot.tpmReady == 0) {
      headline = L"TPM failure detected.";
      insight = L"Trusted Platform Module has become unavailable, affecting security features.";
      diagnostics.push_back(L"TPM failed: ready -> not ready.");
      risk += 18;
    }

    // 20. RTC drift
    if (prev.systemTime100ns > 0 && snapshot.systemTime100ns > 0 &&
        snapshot.systemTime100ns >= prev.systemTime100ns && snapshot.uptimeMs >= prev.uptimeMs) {
      const long long timeDelta = static_cast<long long>(snapshot.systemTime100ns - prev.systemTime100ns);
      const long long expectedDelta = static_cast<long long>(snapshot.uptimeMs - prev.uptimeMs) * 10000LL;
      const long long drift = timeDelta - expectedDelta;
      if (std::abs(drift) > 50000000LL && std::abs(drift) < 100000000LL) {
        headline = L"RTC drift detected.";
        insight = L"Real-time clock has drifted by more than 5 seconds from expected time.";
        diagnostics.push_back(L"RTC drift: " + std::to_wstring(drift / 10000) + L"ms.");
        risk += 10;
      }
    }

    // 21. CMOS battery low
    if (snapshot.cmosBatteryOk == 0 && prev.cmosBatteryOk == 1) {
      headline = L"CMOS battery low.";
      insight = L"CMOS battery voltage is low, settings may be lost on power cycle.";
      diagnostics.push_back(L"CMOS battery: OK -> low.");
      risk += 8;
    }

    // 22. Sensor polling failure
    if (snapshot.sensorPollFailures > prevSensorPollFailures_) {
      headline = L"Sensor polling failure.";
      insight = L"Hardware sensor polling has failed, reducing monitoring coverage.";
      diagnostics.push_back(L"Poll failures: " + std::to_wstring(prevSensorPollFailures_) + L" -> " + std::to_wstring(snapshot.sensorPollFailures) + L".");
      risk += 10;
    }

    // 23. Sensor calibration change
    if (snapshot.voltageVcore > 0 && prev.voltageVcore > 0) {
      const double vcoreRatio = snapshot.voltageVcore / prev.voltageVcore;
      if (vcoreRatio > 1.1 || vcoreRatio < 0.9) {
        headline = L"Sensor calibration change.";
        insight = L"Voltage reading shifted by more than 10%, possibly indicating sensor drift or calibration change.";
        diagnostics.push_back(L"Vcore ratio: " + std::to_wstring((int)(vcoreRatio * 100)) + L"%.");
        risk += 10;
      }
    }

    // 24. Board temperature hotspot
    if (snapshot.boardTempHotspot > 60.0 && snapshot.motherboardTempC > 0 && snapshot.boardTempHotspot > snapshot.motherboardTempC + 15.0) {
      headline = L"Board temperature hotspot.";
      insight = L"Board temperature hotspot is significantly higher than average board temperature.";
      diagnostics.push_back(L"Hotspot: " + std::to_wstring((int)snapshot.boardTempHotspot) + L"C vs avg " + std::to_wstring((int)snapshot.motherboardTempC) + L"C.");
      risk += 10;
    }

    // 25. Hardware watchdog event
    if (snapshot.uptimeMs < prev.uptimeMs && prev.uptimeMs > 60000) {
      headline = L"Hardware watchdog event suspected.";
      insight = L"Unexpected system reboot may have been triggered by hardware watchdog timer.";
      diagnostics.push_back(L"Reboot: uptime " + std::to_wstring(prev.uptimeMs / 1000) + L"s -> " + std::to_wstring(snapshot.uptimeMs / 1000) + L"s.");
      risk += 20;
    }
  }

  // --- Filesystem & Data (25 detections) ---
  if (state_.hasPreviousSnapshot) {
    const auto& prev = *state_.previousSnapshot;

    // 1. File create event (System32 file count increase)
    const int fs32Delta = snapshot.fsSystem32FileCount - prev.fsSystem32FileCount;
    if (fs32Delta > 20) {
      headline = L"File creation burst in System32.";
      insight = L"System32 file count increased by over 20 files between samples.";
      diagnostics.push_back(L"System32: +" + std::to_wstring(fs32Delta) + L" files.");
      risk += 10;
    }

    // 2. File delete event (System32 file count decrease)
    if (prev.fsSystem32FileCount > snapshot.fsSystem32FileCount + 10) {
      headline = L"File deletion event in System32.";
      insight = L"System32 file count decreased by over 10 files.";
      diagnostics.push_back(L"System32: " + std::to_wstring(prev.fsSystem32FileCount - snapshot.fsSystem32FileCount) + L" files deleted.");
      risk += 12;
    }

    // 3. File rename event (file count unchanged but drivers changed)
    if (snapshot.fsDriversFileCount != prev.fsDriversFileCount && snapshot.fsSystem32FileCount == prev.fsSystem32FileCount) {
      headline = L"File rename event in drivers.";
      insight = L"Driver file count changed while System32 count remained stable.";
      diagnostics.push_back(L"Drivers: " + std::to_wstring(prev.fsDriversFileCount) + L" -> " + std::to_wstring(snapshot.fsDriversFileCount) + L".");
      risk += 8;
    }

    // 4. File move event (Program Files count increase)
    const int pfDelta = snapshot.fsProgramFilesCount - prev.fsProgramFilesCount;
    if (pfDelta > 30) {
      headline = L"File move/copy event to Program Files.";
      insight = L"Program Files directory count increased by over 30, indicating installation.";
      diagnostics.push_back(L"Program Files: +" + std::to_wstring(pfDelta) + L".");
      risk += 8;
    }

    // 5. File overwrite event (recycle bin delta)
    if (snapshot.fsRecycleBinContentCount != prev.fsRecycleBinContentCount) {
      const int binDelta = snapshot.fsRecycleBinContentCount - prev.fsRecycleBinContentCount;
      if (binDelta > 50) {
        headline = L"File overwrite/replace burst.";
        insight = L"Recycle bin content increased by over 50, indicating mass file replacement.";
        diagnostics.push_back(L"Recycle bin: +" + std::to_wstring(binDelta) + L" items.");
        risk += 10;
      }
    }

    // 6. File truncation event (file count decrease in Program Files)
    if (prev.fsProgramFilesCount > snapshot.fsProgramFilesCount + 20) {
      headline = L"File truncation/removal in Program Files.";
      insight = L"Program Files directory count decreased by over 20.";
      diagnostics.push_back(L"Program Files: " + std::to_wstring(prev.fsProgramFilesCount - snapshot.fsProgramFilesCount) + L" files removed.");
      risk += 10;
    }

    // 7. Hidden file creation
    if (snapshot.fsSystem32HiddenCount > prev.fsSystem32HiddenCount + 3) {
      headline = L"Hidden file creation in System32.";
      insight = L"Hidden file count in System32 increased by more than 3.";
      diagnostics.push_back(L"Hidden: " + std::to_wstring(prev.fsSystem32HiddenCount) + L" -> " + std::to_wstring(snapshot.fsSystem32HiddenCount) + L".");
      risk += 12;
    }

    // 8. System file modification
    if (snapshot.fsSystem32SystemCount != prev.fsSystem32SystemCount && prev.fsSystem32SystemCount > 0) {
      headline = L"System file modification detected.";
      insight = L"System file count in System32 has changed.";
      diagnostics.push_back(L"System files: " + std::to_wstring(prev.fsSystem32SystemCount) + L" -> " + std::to_wstring(snapshot.fsSystem32SystemCount) + L".");
      risk += 16;
    }

    // 9. Hidden file in drivers
    if (snapshot.fsDriversHiddenCount > prev.fsDriversHiddenCount) {
      headline = L"Hidden file in drivers directory.";
      insight = L"Hidden file count in drivers directory has increased.";
      diagnostics.push_back(L"Hidden drivers: " + std::to_wstring(prev.fsDriversHiddenCount) + L" -> " + std::to_wstring(snapshot.fsDriversHiddenCount) + L".");
      risk += 14;
    }

    // 10. Volume dirty bit set
    if (snapshot.fsVolumeDirtyBit == 1 && prev.fsVolumeDirtyBit == 0) {
      headline = L"Volume dirty bit set.";
      insight = L"Filesystem dirty bit has been set, indicating unclean shutdown or corruption.";
      diagnostics.push_back(L"Volume dirty bit: set.");
      risk += 14;
    }

    // 11. Volume label change
    if (!snapshot.fsVolumeLabel.empty() && !prev.fsVolumeLabel.empty() && snapshot.fsVolumeLabel != prev.fsVolumeLabel) {
      headline = L"Volume label changed.";
      insight = L"Filesystem volume label has been modified.";
      diagnostics.push_back(L"Label: " + prev.fsVolumeLabel + L" -> " + snapshot.fsVolumeLabel + L".");
      risk += 10;
    }

    // 12. Mount point change
    if (snapshot.fsMountPointCount != 0) {
      diagnostics.push_back(L"Mount points: " + std::to_wstring(snapshot.fsMountPointCount) + L" active.");
    }

    // 13. Symbolic link/reparse point creation
    if (snapshot.fsReparsePointCount > prev.fsReparsePointCount + 2) {
      headline = L"Reparse point creation detected.";
      insight = L"Symbolic links or reparse points have been created in monitored directories.";
      diagnostics.push_back(L"Reparse: " + std::to_wstring(prev.fsReparsePointCount) + L" -> " + std::to_wstring(snapshot.fsReparsePointCount) + L".");
      risk += 12;
    }

    // 14. Sparse file creation
    if (snapshot.fsSparseFileCount > prev.fsSparseFileCount + 5) {
      headline = L"Sparse file creation detected.";
      insight = L"Additional sparse files created in System32.";
      diagnostics.push_back(L"Sparse: " + std::to_wstring(prev.fsSparseFileCount) + L" -> " + std::to_wstring(snapshot.fsSparseFileCount) + L".");
      risk += 8;
    }

    // 15. Alternate data stream creation
    if (snapshot.fsAdsWithDataCount > prev.fsAdsWithDataCount) {
      headline = L"Alternate data stream creation detected.";
      insight = L"ADS count on ntoskrnl.exe has increased, possibly indicating data hiding.";
      diagnostics.push_back(L"ADS: " + std::to_wstring(prev.fsAdsWithDataCount) + L" -> " + std::to_wstring(snapshot.fsAdsWithDataCount) + L".");
      risk += 14;
    }

    // 16. Filesystem corruption warning
    if (snapshot.fsVolumeDirtyBit == 1) {
      headline = L"Filesystem corruption warning.";
      insight = L"Volume dirty bit is set, indicating potential filesystem corruption.";
      diagnostics.push_back(L"FS corruption: dirty bit active.");
      risk += 16;
    }

    // 17. Chkdsk pending
    if (snapshot.fsChkdskPending == 1 && prev.fsChkdskPending == 0) {
      headline = L"Chkdsk pending.";
      insight = L"Filesystem dirty bit set, chkdsk should be run on next reboot.";
      diagnostics.push_back(L"Chkdsk: pending on C:.");
      risk += 12;
    }

    // 18. Directory enumeration burst
    if (fs32Delta > 100) {
      headline = L"Directory enumeration burst.";
      insight = L"Over 100 files added to System32 in one sample, indicating mass deployment.";
      diagnostics.push_back(L"Enum burst: +" + std::to_wstring(fs32Delta) + L" files.");
      risk += 14;
    }

    // 19. System file deletion
    if (prev.fsSystem32SystemCount > snapshot.fsSystem32SystemCount + 3) {
      headline = L"System file deletion detected.";
      insight = L"Multiple system files have been removed from System32.";
      diagnostics.push_back(L"Sys files removed: " + std::to_wstring(prev.fsSystem32SystemCount - snapshot.fsSystem32SystemCount) + L".");
      risk += 18;
    }

    // 20. File hash change (proxy: system file count + hidden count change)
    if (snapshot.fsSystem32SystemCount != prev.fsSystem32SystemCount && snapshot.fsSystem32HiddenCount != prev.fsSystem32HiddenCount) {
      headline = L"File integrity change detected.";
      insight = L"Both system and hidden file counts changed in System32, indicating possible hash modification.";
      diagnostics.push_back(L"Integrity: system delta + hidden delta in System32.");
      risk += 16;
    }

    // 21. Duplicate file burst
    if (fs32Delta > 50 && snapshot.fsSystem32HiddenCount == prev.fsSystem32HiddenCount) {
      headline = L"File duplicate burst detected.";
      insight = L"Many new files in System32 without hidden attribute change suggests duplication.";
      diagnostics.push_back(L"Dup burst: +" + std::to_wstring(fs32Delta) + L" non-hidden files.");
      risk += 10;
    }

    // 22. Sparse file creation in drivers
    if (snapshot.fsDriversHiddenCount > prev.fsDriversHiddenCount && snapshot.fsDriversFileCount == prev.fsDriversFileCount) {
      headline = L"Hidden file modification in drivers.";
      insight = L"Hidden file count changed in drivers without total count change.";
      diagnostics.push_back(L"Hidden drivers: " + std::to_wstring(prev.fsDriversHiddenCount) + L" -> " + std::to_wstring(snapshot.fsDriversHiddenCount) + L".");
      risk += 12;
    }

    // 23. Data integrity check failure
    if (snapshot.fsVolumeDirtyBit == 1 && snapshot.fsCorruptionWarnings > prev.fsCorruptionWarnings) {
      headline = L"Data integrity check failure.";
      insight = L"Volume corruption indicators increasing, data integrity at risk.";
      diagnostics.push_back(L"Integrity: dirty bit + corruption warnings.");
      risk += 18;
    }

    // 24. Recycle bin flush (mass deletion)
    if (prev.fsRecycleBinContentCount > snapshot.fsRecycleBinContentCount + 50) {
      headline = L"Recycle bin flush detected.";
      insight = L"Recycle bin emptied or mass deletion occurred.";
      diagnostics.push_back(L"Recycle bin: " + std::to_wstring(prev.fsRecycleBinContentCount) + L" -> " + std::to_wstring(snapshot.fsRecycleBinContentCount) + L".");
      risk += 8;
    }

    // 25. Large installation detected
    if (pfDelta > 100) {
      headline = L"Large installation detected.";
      insight = L"Program Files grew by over 100 files, indicating major software installation.";
      diagnostics.push_back(L"Install: +" + std::to_wstring(pfDelta) + L" files in Program Files.");
      risk += 6;
    }

    // --- Registry & Config (25 detections) ---

    // 1. Registry key create
    if (snapshot.regKeyCountRun > prevRegKeyCountRun_ + 1) {
      headline = L"Registry key creation in Run.";
      insight = L"New subkeys detected under the Run key, indicating persistence addition.";
      diagnostics.push_back(L"Run keys: " + std::to_wstring(prevRegKeyCountRun_) + L" -> " + std::to_wstring(snapshot.regKeyCountRun) + L".");
      risk += 10;
    }

    // 2. Registry key delete
    if (snapshot.regKeyCountRun < prevRegKeyCountRun_ - 1) {
      headline = L"Registry key deletion in Run.";
      insight = L"Subkeys removed from the Run key.";
      diagnostics.push_back(L"Run keys removed: " + std::to_wstring(prevRegKeyCountRun_ - snapshot.regKeyCountRun) + L".");
      risk += 12;
    }

    // 3. Registry value create
    if (snapshot.regValueCountRun > prevRegValueCountRun_ + 1) {
      headline = L"Registry value creation in Run.";
      insight = L"New values added to the Run key, possibly establishing persistence.";
      diagnostics.push_back(L"Run values: " + std::to_wstring(prevRegValueCountRun_) + L" -> " + std::to_wstring(snapshot.regValueCountRun) + L".");
      risk += 10;
    }

    // 4. Registry value delete
    if (snapshot.regValueCountRun < prevRegValueCountRun_ - 1) {
      headline = L"Registry value deletion in Run.";
      insight = L"Values removed from the Run key.";
      diagnostics.push_back(L"Run values removed: " + std::to_wstring(prevRegValueCountRun_ - snapshot.regValueCountRun) + L".");
      risk += 12;
    }

    // 5. Registry value modify
    if (snapshot.regHashRun != prevRegHashRun_ && snapshot.regValueCountRun == prevRegValueCountRun_) {
      headline = L"Registry value modification in Run.";
      insight = L"Value data changed in Run key without count change, indicating modification of existing persistence.";
      diagnostics.push_back(L"Run hash changed, values stable.");
      risk += 14;
    }

    // 6. Run key modification
    if (snapshot.regHashRun != prevRegHashRun_) {
      headline = L"Run key modification detected.";
      insight = L"The HKLM Run key hash has changed, indicating new or modified startup entries.";
      diagnostics.push_back(L"Run hash: " + std::to_wstring(prevRegHashRun_) + L" -> " + std::to_wstring(snapshot.regHashRun) + L".");
      risk += 12;
    }

    // 7. Shell open command change
    if (snapshot.regHashShell != prevRegHashShell_ && prevRegHashShell_ != 0) {
      headline = L"Shell open command changed.";
      insight = L"Registry shell\\open\\command key has been modified, which can intercept program execution.";
      diagnostics.push_back(L"Shell hash: " + std::to_wstring(prevRegHashShell_) + L" -> " + std::to_wstring(snapshot.regHashShell) + L".");
      risk += 16;
    }

    // 8. Startup folder change
    if (snapshot.startupFolderCount != prevStartupFolderCount_) {
      headline = L"Startup folder change detected.";
      insight = L"Number of items in the startup folder has changed.";
      diagnostics.push_back(L"Startup items: " + std::to_wstring(prevStartupFolderCount_) + L" -> " + std::to_wstring(snapshot.startupFolderCount) + L".");
      risk += 10;
    }

    // 9. Policy key modification
    if (snapshot.regHashPolicies != prevRegHashPolicies_ && prevRegHashPolicies_ != 0) {
      headline = L"Policy key modification detected.";
      insight = L"Group Policy registry keys have been modified.";
      diagnostics.push_back(L"Policies hash changed.");
      risk += 12;
    }

    // 10. Service config change
    if (snapshot.regHashServices != prevRegHashServices_ && prevRegHashServices_ != 0) {
      headline = L"Service configuration change.";
      insight = L"A service registry configuration has been modified.";
      diagnostics.push_back(L"Services hash: " + std::to_wstring(prevRegHashServices_) + L" -> " + std::to_wstring(snapshot.regHashServices) + L".");
      risk += 14;
    }

    // 11. Driver config change
    if (snapshot.regKeyCountDrivers != prevRegKeyCountDrivers_ && prevRegKeyCountDrivers_ != 0) {
      headline = L"Driver configuration change.";
      insight = L"The number of registered driver services has changed.";
      diagnostics.push_back(L"Driver services: " + std::to_wstring(prevRegKeyCountDrivers_) + L" -> " + std::to_wstring(snapshot.regKeyCountDrivers) + L".");
      risk += 16;
    }

    // 12. Telemetry config change
    if (snapshot.regHashTelemetry != prevRegHashTelemetry_ && prevRegHashTelemetry_ != 0) {
      headline = L"Telemetry configuration change.";
      insight = L"Windows telemetry/DiagTrack settings have been modified.";
      diagnostics.push_back(L"Telemetry hash changed.");
      risk += 10;
    }

    // 13. Audit policy change
    if (snapshot.regHashAudit != prevRegHashAudit_ && prevRegHashAudit_ != 0) {
      headline = L"Audit policy change.";
      insight = L"Local security audit policy registry keys have been modified.";
      diagnostics.push_back(L"Audit policy hash changed.");
      risk += 14;
    }

    // 14. Security policy change
    if (snapshot.regHashUac != prevRegHashUac_ && prevRegHashUac_ != 0) {
      headline = L"Security policy change.";
      insight = L"Security-related LSA registry values have been modified.";
      diagnostics.push_back(L"UAC/security policy hash changed.");
      risk += 16;
    }

    // 15. Firewall policy change
    if (snapshot.regHashFirewall != prevRegHashFirewall_ && prevRegHashFirewall_ != 0) {
      headline = L"Firewall policy change.";
      insight = L"Windows Firewall policy registry keys have been modified.";
      diagnostics.push_back(L"Firewall hash: " + std::to_wstring(prevRegHashFirewall_) + L" -> " + std::to_wstring(snapshot.regHashFirewall) + L".");
      risk += 18;
    }

    // 16. UAC policy change (covered by #14, same condition)

    // 17. Task scheduler config change
    if (snapshot.regHashTaskSched != prevRegHashTaskSched_ && prevRegHashTaskSched_ != 0) {
      headline = L"Task Scheduler configuration change.";
      insight = L"Task Scheduler registry cache has been modified.";
      diagnostics.push_back(L"TaskSched hash changed.");
      risk += 12;
    }

    // 18. COM registration change
    if (snapshot.regKeyCountCom != prevRegKeyCountCom_ && prevRegKeyCountCom_ != 0) {
      headline = L"COM registration change.";
      insight = L"Number of registered COM classes has changed.";
      diagnostics.push_back(L"COM CLSIDs: " + std::to_wstring(prevRegKeyCountCom_) + L" -> " + std::to_wstring(snapshot.regKeyCountCom) + L".");
      risk += 10;
    }

    // 19. Shell extension registration
    if (snapshot.regValueCountShellExt != prevRegValueCountShellExt_ && prevRegValueCountShellExt_ != 0) {
      headline = L"Shell extension registration change.";
      insight = L"Approved shell extensions list has been modified.";
      diagnostics.push_back(L"Shell extensions: " + std::to_wstring(prevRegValueCountShellExt_) + L" -> " + std::to_wstring(snapshot.regValueCountShellExt) + L".");
      risk += 10;
    }

    // 20. File association change
    if (snapshot.regHashFileAssoc != prevRegHashFileAssoc_ && prevRegHashFileAssoc_ != 0) {
      headline = L"File association change.";
      insight = L"File type associations have been modified.";
      diagnostics.push_back(L"File assoc hash changed.");
      risk += 12;
    }

    // 21. Default app change
    if (snapshot.regHashDefApp != prevRegHashDefApp_ && prevRegHashDefApp_ != 0) {
      headline = L"Default application change.";
      insight = L"Default application settings have been modified.";
      diagnostics.push_back(L"Default app hash changed.");
      risk += 8;
    }

    // 22. Environment variable change
    if (snapshot.envVarCount != prevEnvVarCount_) {
      headline = L"Environment variable change.";
      insight = L"Number of environment variables has changed.";
      diagnostics.push_back(L"Env vars: " + std::to_wstring(prevEnvVarCount_) + L" -> " + std::to_wstring(snapshot.envVarCount) + L".");
      risk += 10;
    }

    // 23. Path variable change
    if (snapshot.regHashEnvPath != prevRegHashEnvPath_ && prevRegHashEnvPath_ != 0) {
      headline = L"PATH variable change.";
      insight = L"The system PATH environment variable has been modified.";
      diagnostics.push_back(L"PATH hash: " + std::to_wstring(prevRegHashEnvPath_) + L" -> " + std::to_wstring(snapshot.regHashEnvPath) + L".");
      risk += 14;
    }

    // 24. Config file hash change
    if (snapshot.regHashConfigFile != prevRegHashConfigFile_ && prevRegHashConfigFile_ != 0) {
      headline = L"Configuration file hash change.";
      insight = L"A monitored configuration file has been modified.";
      diagnostics.push_back(L"Config hash changed.");
      risk += 12;
    }

    // 25. App association registry change
    if (snapshot.regHashAppAssoc != prevRegHashAppAssoc_ && prevRegHashAppAssoc_ != 0) {
      headline = L"Application association registry change.";
      insight = L"File extension application associations have been modified.";
      diagnostics.push_back(L"App assoc hash changed.");
      risk += 10;
    }

    // --- Audio & Multimedia (25 detections) ---

    // 1. Audio device connect
    if (snapshot.audioOutputDeviceCount > prevAudioOutputDeviceCount_ && prevAudioOutputDeviceCount_ > 0) {
      headline = L"Audio output device connected.";
      insight = L"New audio output device detected.";
      diagnostics.push_back(L"Outputs: " + std::to_wstring(prevAudioOutputDeviceCount_) + L" -> " + std::to_wstring(snapshot.audioOutputDeviceCount) + L".");
      risk += 4;
    }

    // 2. Audio device disconnect
    if (snapshot.audioOutputDeviceCount < prevAudioOutputDeviceCount_ && prevAudioOutputDeviceCount_ > 0) {
      headline = L"Audio output device disconnected.";
      insight = L"An audio output device has been removed.";
      diagnostics.push_back(L"Outputs: " + std::to_wstring(prevAudioOutputDeviceCount_) + L" -> " + std::to_wstring(snapshot.audioOutputDeviceCount) + L".");
      risk += 6;
    }

    // 3. Default output change
    if (snapshot.audioDeviceHash != prevAudioDeviceHash_ && prevAudioDeviceHash_ != 0) {
      headline = L"Default audio output device changed.";
      insight = L"The audio device topology has changed.";
      diagnostics.push_back(L"Device hash changed.");
      risk += 10;
    }

    // 4. Default input change
    if (snapshot.audioInputDeviceCount != prevAudioInputDeviceCount_ && prevAudioInputDeviceCount_ > 0) {
      headline = L"Audio input device count changed.";
      insight = L"The number of audio input devices has changed.";
      diagnostics.push_back(L"Inputs: " + std::to_wstring(prevAudioInputDeviceCount_) + L" -> " + std::to_wstring(snapshot.audioInputDeviceCount) + L".");
      risk += 8;
    }

    // 5. Sample rate change
    if (snapshot.audioSampleRate != prevAudioSampleRate_ && prevAudioSampleRate_ > 0) {
      headline = L"Audio sample rate changed.";
      insight = L"The audio sample rate configuration has been modified.";
      diagnostics.push_back(L"Sample rate bits: " + std::to_wstring(prevAudioSampleRate_) + L" -> " + std::to_wstring(snapshot.audioSampleRate) + L".");
      risk += 10;
    }

    // 6. Bit depth change
    if (snapshot.audioBitsPerSample != prevAudioBitsPerSample_ && prevAudioBitsPerSample_ > 0) {
      headline = L"Audio bit depth changed.";
      insight = L"The audio bit depth configuration has been modified.";
      diagnostics.push_back(L"Bit depth: " + std::to_wstring(prevAudioBitsPerSample_) + L" -> " + std::to_wstring(snapshot.audioBitsPerSample) + L".");
      risk += 10;
    }

    // 7. Channel count change
    if (snapshot.audioChannels != prevAudioChannels_ && prevAudioChannels_ > 0) {
      headline = L"Audio channel count changed.";
      insight = L"The audio channel configuration has been modified.";
      diagnostics.push_back(L"Channels: " + std::to_wstring(prevAudioChannels_) + L" -> " + std::to_wstring(snapshot.audioChannels) + L".");
      risk += 10;
    }

    // 8. Buffer underrun
    if (snapshot.audioLatencyMs > prevAudioLatencyMs_ + 50 && prevAudioLatencyMs_ > 0) {
      headline = L"Audio buffer underrun detected.";
      insight = L"Audio latency spiked, indicating buffer starvation.";
      diagnostics.push_back(L"Latency: " + std::to_wstring(prevAudioLatencyMs_) + L"ms -> " + std::to_wstring(snapshot.audioLatencyMs) + L"ms.");
      risk += 8;
    }

    // 9. Buffer overrun
    if (snapshot.audioLatencyMs < prevAudioLatencyMs_ - 50 && prevAudioLatencyMs_ > 100) {
      headline = L"Audio buffer behavior changed.";
      insight = L"Audio latency dropped significantly.";
      diagnostics.push_back(L"Latency: " + std::to_wstring(prevAudioLatencyMs_) + L"ms -> " + std::to_wstring(snapshot.audioLatencyMs) + L"ms.");
      risk += 4;
    }

    // 10. Audio service restart
    if (snapshot.audioServiceRunning != prevAudioServiceRunning_ && prevAudioServiceRunning_ >= 0) {
      headline = L"Audio service state changed.";
      insight = L"Windows Audio service (Audiosrv) state has changed.";
      diagnostics.push_back(L"Audiosrv: " + std::to_wstring(prevAudioServiceRunning_) + L" -> " + std::to_wstring(snapshot.audioServiceRunning) + L".");
      risk += 12;
    }

    // 11. Microphone mute
    if (snapshot.audioMicMuted == 1 && prevAudioMicMuted_ == 0) {
      headline = L"Microphone muted.";
      insight = L"The microphone has been muted.";
      diagnostics.push_back(L"Mic muted.");
      risk += 2;
    }

    // 12. Microphone unmute
    if (snapshot.audioMicMuted == 0 && prevAudioMicMuted_ == 1) {
      headline = L"Microphone unmuted.";
      insight = L"The microphone has been unmuted.";
      diagnostics.push_back(L"Mic unmuted.");
      risk += 2;
    }

    // 13. System mute
    if (snapshot.audioSystemMuted == 1 && prevAudioSystemMuted_ == 0) {
      headline = L"System audio muted.";
      insight = L"The system audio has been muted.";
      diagnostics.push_back(L"System muted.");
      risk += 2;
    }

    // 14. System unmute
    if (snapshot.audioSystemMuted == 0 && prevAudioSystemMuted_ == 1) {
      headline = L"System audio unmuted.";
      insight = L"The system audio has been unmuted.";
      diagnostics.push_back(L"System unmuted.");
      risk += 2;
    }

    // 15. Volume change
    if (snapshot.audioMasterVolume != prevAudioMasterVolume_ && prevAudioMasterVolume_ > 0) {
      headline = L"Master volume changed.";
      insight = L"The master volume level has been modified.";
      diagnostics.push_back(L"Volume: " + std::to_wstring(prevAudioMasterVolume_) + L" -> " + std::to_wstring(snapshot.audioMasterVolume) + L".");
      risk += 4;
    }

    // 16. Headphone jack insert
    if (snapshot.audioHeadphoneJack == 1 && prevAudioHeadphoneJack_ == 0) {
      headline = L"Headphone jack inserted.";
      insight = L"A headphone jack has been detected.";
      diagnostics.push_back(L"Headphone inserted.");
      risk += 2;
    }

    // 17. Headphone jack remove
    if (snapshot.audioHeadphoneJack == 0 && prevAudioHeadphoneJack_ == 1) {
      headline = L"Headphone jack removed.";
      insight = L"The headphone jack has been removed.";
      diagnostics.push_back(L"Headphone removed.");
      risk += 2;
    }

    // 18. Speaker anomaly
    if (snapshot.audioMasterVolumeLeft != prevAudioMasterVolumeLeft_ && prevAudioMasterVolumeLeft_ > 0 &&
        snapshot.audioMasterVolumeRight != prevAudioMasterVolumeRight_ && prevAudioMasterVolumeRight_ > 0 &&
        std::abs(static_cast<int>(snapshot.audioMasterVolumeLeft) - static_cast<int>(snapshot.audioMasterVolumeRight)) > 10000) {
      headline = L"Speaker volume imbalance detected.";
      insight = L"Left and right speaker volumes are significantly different.";
      diagnostics.push_back(L"L: " + std::to_wstring(snapshot.audioMasterVolumeLeft) + L" R: " + std::to_wstring(snapshot.audioMasterVolumeRight) + L".");
      risk += 6;
    }

    // 19. Codec driver event
    if (snapshot.audioCodecEvents != prevAudioCodecEvents_ && prevAudioCodecEvents_ >= 0) {
      headline = L"Audio codec driver event.";
      insight = L"An audio codec driver event has been detected.";
      diagnostics.push_back(L"Codec events: " + std::to_wstring(prevAudioCodecEvents_) + L" -> " + std::to_wstring(snapshot.audioCodecEvents) + L".");
      risk += 10;
    }

    // 20. Media playback start
    if (snapshot.audioWaveOutOpen > prevAudioWaveOutOpen_ && prevAudioWaveOutOpen_ >= 0) {
      headline = L"Media playback started.";
      insight = L"New audio output stream detected.";
      diagnostics.push_back(L"WaveOut: " + std::to_wstring(prevAudioWaveOutOpen_) + L" -> " + std::to_wstring(snapshot.audioWaveOutOpen) + L".");
      risk += 2;
    }

    // 21. Media playback stop
    if (snapshot.audioWaveOutOpen < prevAudioWaveOutOpen_ && prevAudioWaveOutOpen_ > 0) {
      headline = L"Media playback stopped.";
      insight = L"An audio output stream has been closed.";
      diagnostics.push_back(L"WaveOut: " + std::to_wstring(prevAudioWaveOutOpen_) + L" -> " + std::to_wstring(snapshot.audioWaveOutOpen) + L".");
      risk += 2;
    }

    // 22. Media decoder failure
    if (snapshot.audioDecoderErrors > prevAudioDecoderErrors_ && prevAudioDecoderErrors_ >= 0) {
      headline = L"Audio decoder failure.";
      insight = L"Audio decoder errors have been detected.";
      diagnostics.push_back(L"Decoder errors: " + std::to_wstring(prevAudioDecoderErrors_) + L" -> " + std::to_wstring(snapshot.audioDecoderErrors) + L".");
      risk += 12;
    }

    // 23. Audio latency spike
    if (snapshot.audioLatencyMs > prevAudioLatencyMs_ + 100 && prevAudioLatencyMs_ > 0) {
      headline = L"Audio latency spike detected.";
      insight = L"Audio latency has increased dramatically.";
      diagnostics.push_back(L"Latency: " + std::to_wstring(prevAudioLatencyMs_) + L"ms -> " + std::to_wstring(snapshot.audioLatencyMs) + L"ms.");
      risk += 10;
    }

    // 24. Recording permission change
    if (snapshot.audioWaveInOpen != prevAudioWaveInOpen_ && prevAudioWaveInOpen_ >= 0) {
      headline = L"Audio recording state changed.";
      insight = L"The number of active audio recording streams has changed.";
      diagnostics.push_back(L"WaveIn: " + std::to_wstring(prevAudioWaveInOpen_) + L" -> " + std::to_wstring(snapshot.audioWaveInOpen) + L".");
      risk += 8;
    }

    // 25. Audio spatialization change
    if (snapshot.audioSpatialization != prevAudioSpatialization_ && prevAudioSpatialization_ >= 0) {
      headline = L"Audio spatialization changed.";
      insight = L"Audio spatial sound configuration has been modified.";
      diagnostics.push_back(L"Spatial: " + std::to_wstring(prevAudioSpatialization_) + L" -> " + std::to_wstring(snapshot.audioSpatialization) + L".");
      risk += 8;
    }

    // --- Reliability & Recovery (25 detections) ---

    // 1. Application crash
    if (snapshot.crashEventsToday > prevCrashEventsToday_ && prevCrashEventsToday_ >= 0) {
      headline = L"Application crash detected.";
      insight = L"New crash dump files found in the system Minidump or CrashDumps directory.";
      diagnostics.push_back(L"Crashes today: " + std::to_wstring(prevCrashEventsToday_) + L" -> " + std::to_wstring(snapshot.crashEventsToday) + L".");
      risk += 18;
    }

    // 2. Unhandled exception
    if (snapshot.unhandledExceptionCount > prevUnhandledExceptionCount_ && prevUnhandledExceptionCount_ >= 0) {
      headline = L"Unhandled exception detected.";
      insight = L"An unhandled exception has been caught by the filter.";
      diagnostics.push_back(L"Unhandled: " + std::to_wstring(prevUnhandledExceptionCount_) + L" -> " + std::to_wstring(snapshot.unhandledExceptionCount) + L".");
      risk += 16;
    }

    // 3. Structured exception event
    if (snapshot.sehExceptionCount > prevSehExceptionCount_ && prevSehExceptionCount_ >= 0) {
      headline = L"Structured exception event.";
      insight = L"SEH exception handler was invoked by the vectored exception handler.";
      diagnostics.push_back(L"SEH: " + std::to_wstring(prevSehExceptionCount_) + L" -> " + std::to_wstring(snapshot.sehExceptionCount) + L".");
      risk += 14;
    }

    // 4. Stack overflow
    if (snapshot.stackOverflowCount > prevStackOverflowCount_ && prevStackOverflowCount_ >= 0) {
      headline = L"Stack overflow detected.";
      insight = L"A stack overflow exception was caught.";
      diagnostics.push_back(L"Stack overflows: " + std::to_wstring(snapshot.stackOverflowCount) + L".");
      risk += 20;
    }

    // 5. Heap corruption
    if (snapshot.heapCorruptionDetected > prevHeapCorruptionDetected_ && prevHeapCorruptionDetected_ >= 0) {
      headline = L"Heap corruption detected.";
      insight = L"Heap corruption exception was caught by the exception handler.";
      diagnostics.push_back(L"Heap corruption events: " + std::to_wstring(snapshot.heapCorruptionDetected) + L".");
      risk += 22;
    }

    // 6. Access violation
    if (snapshot.accessViolationCount > prevAccessViolationCount_ && prevAccessViolationCount_ >= 0) {
      headline = L"Access violation detected.";
      insight = L"An access violation exception was caught.";
      diagnostics.push_back(L"Access violations: " + std::to_wstring(prevAccessViolationCount_) + L" -> " + std::to_wstring(snapshot.accessViolationCount) + L".");
      risk += 16;
    }

    // 7. Assertion failure
    if (snapshot.assertionFailureCount > prevAssertionFailureCount_ && prevAssertionFailureCount_ >= 0) {
      headline = L"Assertion failure detected.";
      insight = L"An invalid parameter or pure virtual function call was detected.";
      diagnostics.push_back(L"Assertions: " + std::to_wstring(prevAssertionFailureCount_) + L" -> " + std::to_wstring(snapshot.assertionFailureCount) + L".");
      risk += 14;
    }

    // 8. Deadlock recovery
    if (snapshot.deadlockRecoveryCount > prevDeadlockRecoveryCount_ && prevDeadlockRecoveryCount_ >= 0) {
      headline = L"Deadlock recovery event.";
      insight = L"A potential deadlock condition was detected and recovered.";
      diagnostics.push_back(L"Deadlock recoveries: " + std::to_wstring(snapshot.deadlockRecoveryCount) + L".");
      risk += 16;
    }

    // 9. Watchdog reset
    if (snapshot.watchdogResetDetected > prevWatchdogResetDetected_ && prevWatchdogResetDetected_ >= 0) {
      headline = L"Watchdog reset detected.";
      insight = L"System watchdog timer reset was detected, indicating unresponsive processing.";
      diagnostics.push_back(L"Watchdog resets: " + std::to_wstring(snapshot.watchdogResetDetected) + L".");
      risk += 20;
    }

    // 10. Service recovery action
    if (snapshot.serviceRecoveryAction > prevServiceRecoveryAction_ && prevServiceRecoveryAction_ >= 0) {
      headline = L"Service recovery action triggered.";
      insight = L"A Windows service recovery action has been executed.";
      diagnostics.push_back(L"Service recoveries: " + std::to_wstring(snapshot.serviceRecoveryAction) + L".");
      risk += 14;
    }

    // 11. Process restart
    if (snapshot.processHash != prevProcessHash_ && prevProcessHash_ != 0) {
      headline = L"Process set changed.";
      insight = L"The process list hash has changed, indicating process creation or termination.";
      diagnostics.push_back(L"Process hash changed.");
      risk += 8;
    }

    // 12. Module reload
    if (snapshot.moduleHash != prevModuleHash_ && prevModuleHash_ != 0) {
      headline = L"Module reload detected.";
      insight = L"A loaded module list has changed, indicating DLL load or unload.";
      diagnostics.push_back(L"Module hash changed.");
      risk += 10;
    }

    // 13. UI freeze detection
    if (snapshot.uiResponsivenessMs > 200 && prevUiResponsivenessMs_ > 0) {
      headline = L"UI freeze detected.";
      insight = L"The main thread message pump took over 200ms to process.";
      diagnostics.push_back(L"UI latency: " + std::to_wstring(snapshot.uiResponsivenessMs) + L"ms.");
      risk += 12;
    }

    // 14. Hang detection
    if (snapshot.mainThreadResponsive == 0 && prevMainThreadResponsive_ == 1) {
      headline = L"Thread hang detected.";
      insight = L"The main thread is no longer responsive to message pump queries.";
      diagnostics.push_back(L"Main thread unresponsive.");
      risk += 16;
    }

    // 15. Timeout exceeded
    if (snapshot.uiResponsivenessMs > 500 && prevUiResponsivenessMs_ <= 500 && prevUiResponsivenessMs_ > 0) {
      headline = L"Timeout exceeded.";
      insight = L"Message processing timeout exceeded 500ms threshold.";
      diagnostics.push_back(L"Timeout: " + std::to_wstring(snapshot.uiResponsivenessMs) + L"ms.");
      risk += 14;
    }

    // 16. Retry storm
    if (snapshot.sehExceptionCount > prevSehExceptionCount_ + 5 && prevSehExceptionCount_ >= 0) {
      headline = L"Retry storm detected.";
      insight = L"Multiple SEH exceptions in rapid succession, indicating a failure loop.";
      diagnostics.push_back(L"SEH burst: +" + std::to_wstring(snapshot.sehExceptionCount - prevSehExceptionCount_) + L".");
      risk += 16;
    }

    // 17. Backoff escalation
    if (snapshot.timeoutExceeded > prevTimeoutExceeded_ + 3 && prevTimeoutExceeded_ >= 0) {
      headline = L"Backoff escalation detected.";
      insight = L"Multiple timeouts in sequence, indicating escalating delays.";
      diagnostics.push_back(L"Timeouts: " + std::to_wstring(prevTimeoutExceeded_) + L" -> " + std::to_wstring(snapshot.timeoutExceeded) + L".");
      risk += 12;
    }

    // 18. Circuit breaker open
    if (snapshot.circuitBreakerOpen > prevCircuitBreakerOpen_ && prevCircuitBreakerOpen_ >= 0) {
      headline = L"Circuit breaker opened.";
      insight = L"The failure threshold has been exceeded and the circuit breaker is open.";
      diagnostics.push_back(L"Circuit breaker: open.");
      risk += 10;
    }

    // 19. Circuit breaker close
    if (snapshot.circuitBreakerClose > prevCircuitBreakerClose_ && prevCircuitBreakerClose_ >= 0) {
      headline = L"Circuit breaker closed.";
      insight = L"The circuit breaker has recovered and is allowing operations.";
      diagnostics.push_back(L"Circuit breaker: closed.");
      risk += 4;
    }

    // 20. Fallback mode entry
    if (snapshot.fallbackModeEntry > prevFallbackModeEntry_ && prevFallbackModeEntry_ >= 0) {
      headline = L"Fallback mode entered.";
      insight = L"The system has entered a fallback or degraded mode.";
      diagnostics.push_back(L"Fallback mode: active.");
      risk += 10;
    }

    // 21. Fallback mode exit
    if (snapshot.fallbackModeExit > prevFallbackModeExit_ && prevFallbackModeExit_ >= 0) {
      headline = L"Fallback mode exited.";
      insight = L"The system has exited fallback mode and resumed normal operation.";
      diagnostics.push_back(L"Fallback mode: exited.");
      risk += 4;
    }

    // 22. Configuration rollback
    if (snapshot.configRollbackDetected > prevConfigRollbackDetected_ && prevConfigRollbackDetected_ >= 0) {
      headline = L"Configuration rollback detected.";
      insight = L"A configuration file has been rolled back to a previous version.";
      diagnostics.push_back(L"Config rollback events: " + std::to_wstring(snapshot.configRollbackDetected) + L".");
      risk += 14;
    }

    // 23. Safe mode entry
    if (snapshot.safeModeActive == 1 && prevSafeModeActive_ == 0) {
      headline = L"Safe mode entry detected.";
      insight = L"The system has entered safe mode.";
      diagnostics.push_back(L"Safe mode: active.");
      risk += 18;
    }

    // 24. Safe mode exit
    if (snapshot.safeModeActive == 0 && prevSafeModeActive_ == 1) {
      headline = L"Safe mode exit detected.";
      insight = L"The system has exited safe mode.";
      diagnostics.push_back(L"Safe mode: exited.");
      risk += 6;
    }

    // 25. Telemetry drop detection
    if (snapshot.telemetryDropDetected > prevTelemetryDropDetected_ && prevTelemetryDropDetected_ >= 0) {
      headline = L"Telemetry drop detected.";
      insight = L"Telemetry data collection gaps have been detected.";
      diagnostics.push_back(L"Telemetry drops: " + std::to_wstring(snapshot.telemetryDropDetected) + L".");
      risk += 10;
    }
  }

  while (diagnostics.size() < 6) {
    diagnostics.push_back(L"Passive correlation engine is waiting for more variance in telemetry.");
  }

  state_.scramHeadline = headline;
  state_.scramInsight = insight;
  state_.scramDiagnostics = diagnostics;
  state_.scramRiskScore = std::clamp(risk, 0, 100);
}

void MonixApp::SeedReferenceState() {
  state_.snapshot.host = L"MONIX";
  state_.snapshot.cpuPct = 18.0;
  state_.snapshot.gpuPct = 24.0;
  state_.snapshot.ramUsedBytes = 10ull * 1024ull * 1024ull * 1024ull;
  state_.snapshot.ramTotalBytes = 32ull * 1024ull * 1024ull * 1024ull;
  state_.snapshot.diskReadBytesPerSec = 62ull * 1024ull * 1024ull;
  state_.snapshot.diskWriteBytesPerSec = 8ull * 1024ull * 1024ull;
  state_.snapshot.netUpBytesPerSec = 3ull * 1024ull * 1024ull;
  state_.snapshot.netDownBytesPerSec = 10ull * 1024ull * 1024ull;
  state_.snapshot.inboundConnections = 28;
  state_.snapshot.outboundConnections = 116;
  state_.snapshot.dnsPseudo = 18;
  state_.snapshot.latencyMs = 24;
  state_.snapshot.cpuCoreTempC = 47.2;
  state_.snapshot.gpuTempC = 42.8;
  state_.snapshot.gpuTempEstimated = true;
  state_.snapshot.storageTempC = 33.1;
  state_.snapshot.storageTempEstimated = true;
  state_.snapshot.processCount = 198;
  state_.snapshot.threadCount = 3344;
  state_.snapshot.handleCount = 60102;
  state_.snapshot.pageFileUsedBytes = 1700ull * 1024ull * 1024ull;
  state_.snapshot.pageFileTotalBytes = 4096ull * 1024ull * 1024ull;
  state_.snapshot.processorQueueLength = 1;
  state_.snapshot.contextSwitchesPerSec = 12200;
  state_.snapshot.systemCallsPerSec = 182000;
  state_.snapshot.interruptsPerSec = 1600;
  state_.snapshot.processorCount = 16;
  state_.snapshot.suspendedThreadCount = 120;
  state_.snapshot.readyThreadCount = 45;
  state_.snapshot.waitingThreadCount = 3100;
  state_.snapshot.realtimeThreadCount = 2;
  state_.snapshot.highPriorityThreadCount = 18;
  state_.snapshot.threadCreationDelta = 0;
  state_.snapshot.uptimeSeconds = 11ull * 3600ull + 24ull * 60ull;
  state_.snapshot.processes = {
    {L"Game.exe", 9210, 900, 1, 42.0, 5ull * 1024ull * 1024ull * 1024ull + 200ull * 1024ull * 1024ull, 88.0, 0, L"RUNNING", L"HIGH", L"P-000023FA-SEED"},
    {L"chrome.exe", 4210, 880, 1, 12.0, 2900ull * 1024ull * 1024ull, 4.0, 0, L"ACTIVE", L"NORMAL", L"P-00001072-SEED"},
    {L"discord.exe", 4912, 880, 1, 4.0, 512ull * 1024ull * 1024ull, 1.0, 0, L"ACTIVE", L"NORMAL", L"P-00001330-SEED"},
    {L"obs64.exe", 6216, 880, 1, 18.0, 1400ull * 1024ull * 1024ull, 22.0, 0, L"RECORDING", L"HIGH", L"P-00001848-SEED"},
    {L"explorer.exe", 1820, 744, 1, 1.0, 184ull * 1024ull * 1024ull, 0.0, 0, L"SYSTEM", L"NORMAL", L"P-0000071C-SEED"},
    {L"render_service.exe", 2600, 900, 1, 28.0, 2100ull * 1024ull * 1024ull, 35.0, 0, L"RUNNING", L"HIGH", L"P-00000A28-SEED"},
    {L"Monix.exe", 3000, 1820, 1, 2.0, 142ull * 1024ull * 1024ull, 3.0, 0, L"ACTIVE", L"NORMAL", L"P-00000BB8-SEED"},
    {L"System.exe", 4, 0, 0, 0.0, 88ull * 1024ull * 1024ull, 0.0, 0, L"KERNEL", L"HIGH", L"P-00000004-SEED"}
  };
  state_.snapshot.flows = {
    {L"discord.exe", 4, L"162.159.133.234:443", L"ACTIVE"},
    {L"Game.exe", 2, L"52.94.xxx.xxx", L"ACTIVE"},
    {L"chrome.exe", 6, L"multiple", L"ACTIVE"}
  };
  state_.knownFlowCounts = {
    {L"discord.exe", 4},
    {L"Game.exe", 2},
    {L"chrome.exe", 6}
  };
  state_.snapshot.netAdapterAddresses = {L"192.168.1.105", L"127.0.0.1"};
  state_.snapshot.netAdapterGateways = {L"192.168.1.1"};
  state_.snapshot.netAdapterSpeeds = {1000000000};
  state_.snapshot.netAdapterOperStatuses = {1};
  state_.snapshot.netAdapterTypes = {6};
  state_.snapshot.netPrimaryLinkSpeedBps = 1000000000;
  state_.snapshot.pingRttMs = 8;
  state_.snapshot.dnsResolutionMs = 12;
  state_.snapshot.dnsResolutionOk = 1;
  state_.snapshot.tcpRetransmits = 0;
  state_.snapshot.tcpResets = 12;
  state_.snapshot.routeTableHash = 0xABCD1234;
  state_.snapshot.proxyEnabled = 0;
  state_.snapshot.netAdapterCount = 2;
  state_.snapshot.udpConnectionCount = 18;

  state_.intro.active = config_.introEnabled;
  if (testMode_) { state_.loggedIn = true; state_.intro.active = false; }
  state_.trackedPid = 9210;
  PushLog(L"SYSTEM", L"SUCCESS", L"Runtime shell initialized with live tabs and full-screen log viewport.", ColorRole::Success);
  PushLog(L"ENGINE", L"INFO", L"VHS Gothic font loaded. OpenGL post-process path is active on the main window.", ColorRole::Primary);
  PushLog(L"CONFIG", L"INFO", L"Settings are writable live from the panel and persisted to monix.ini.", ColorRole::Success);
  PushLog(L"NETWORK", L"INFO", L"Socket flow monitor attached to the native collector.", ColorRole::Network);
  PushLog(L"SCRAM", L"INFO", L"Passive analysis engine prepared for hardware and kernel depth.", ColorRole::Scram);
  AppendHistoryPoint(state_.snapshot);
  UpdateScramSummary(state_.snapshot);
}

