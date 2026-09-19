#include "MonixApp_full.hpp"
#include "MonixAppHelpers_full.hpp"
#include "monixapp_globals.hpp"

void MonixApp::ConsumeSnapshot(Snapshot snapshot) {
  const bool hadPrevious = state_.hasPreviousSnapshot;
  state_.previousSnapshot = std::make_unique<Snapshot>(std::move(state_.snapshot));
  state_.hasPreviousSnapshot = true;
  AppendHistoryPoint(snapshot);
  ++state_.sampleCount;
  const auto& previous = *state_.previousSnapshot;

  if (!state_.initialized) {
    PushLog(L"SYSTEM", L"SUCCESS", L"Collector synchronized with native render surface.", ColorRole::Success);
    PushLog(L"KERNEL", L"INFO", L"Kernel counters and thermal matrix are online.", ColorRole::Kernel);
    state_.initialized = true;
  }

  std::map<int, std::wstring> currentProcesses;
  for (const auto& process : snapshot.processes) {
    currentProcesses.emplace(process.pid, process.name);
  }

  constexpr int kDwellThreshold = 4;
  constexpr int kGoneThreshold = 4;

  for (const auto& entry : currentProcesses) {
    const int pid = entry.first;
    const std::wstring& name = entry.second;
    if (state_.knownProcesses.find(pid) != state_.knownProcesses.end()) {
      state_.processSeenCount[pid] = 0;
      state_.processGoneCount.erase(pid);
    } else {
      int& seen = state_.processSeenCount[pid];
      ++seen;
      if (seen >= kDwellThreshold && name != L"SYSTEM" && name != L"KERNEL") {
        PushLog(L"PROCESS", L"INFO", name + L" entered the active task set (PID " + std::to_wstring(pid) + L")", ColorRole::Success, L"process", L"lifecycle");
        state_.knownProcesses[pid] = name;
        seen = 0;
      }
    }
  }

  for (auto it = state_.knownProcesses.begin(); it != state_.knownProcesses.end(); ) {
    if (currentProcesses.find(it->first) == currentProcesses.end()) {
      int& gone = state_.processGoneCount[it->first];
      ++gone;
      if (gone >= kGoneThreshold) {
        PushLog(L"PROCESS", L"WARNING", it->second + L" left the active task set (PID " + std::to_wstring(it->first) + L")", ColorRole::Warning, L"process", L"lifecycle");
        state_.processSeenCount.erase(it->first);
        it = state_.knownProcesses.erase(it);
        gone = 0;
      } else {
        ++it;
      }
    } else {
      state_.processGoneCount.erase(it->first);
      ++it;
    }
  }

  if (!state_.processEventsInitialized && !currentProcesses.empty()) {
    state_.knownProcesses = currentProcesses;
    state_.processSeenCount.clear();
    state_.processGoneCount.clear();
    state_.processEventsInitialized = true;
  }

  if ((!hadPrevious || previous.cpuPct < 78.0) && snapshot.cpuPct >= 78.0 && !snapshot.processes.empty()) {
    const auto topIt = std::max_element(snapshot.processes.begin(), snapshot.processes.end(),
      [](const ProcessInfo& a, const ProcessInfo& b) { return a.cpuPct < b.cpuPct; });
    if (topIt != snapshot.processes.end() && topIt->cpuPct >= 5.0) {
      const bool dominant = topIt->cpuPct > (snapshot.cpuPct * 0.4);
      std::wstring msg = L"CPU pressure at " + FormatPercent(snapshot.cpuPct) + L" \xe2\x80\x94 ";
      if (dominant) {
        msg += topIt->name + L" (PID " + std::to_wstring(topIt->pid) + L") " + FormatPercent(topIt->cpuPct) + L" dominant";
      } else {
        msg += L"top: " + topIt->name + L" " + FormatPercent(topIt->cpuPct) + L", no single dominant process";
      }
      msg += L" | threshold 78%";
      PushLog(L"CPU", L"WARNING", msg, ColorRole::Warning);
    }
  }

  if ((!hadPrevious || previous.gpuPct < 85.0) && snapshot.gpuPct >= 85.0) {
    PushLog(L"GPU", L"WARNING", L"GPU utilization crossed the hot path threshold.", ColorRole::Warning);
  }

  if (hadPrevious) {
    if (!snapshot.gpuDriverVersion.empty() && snapshot.gpuDriverVersion != previous.gpuDriverVersion && !previous.gpuDriverVersion.empty()) {
      PushLog(L"GPU", L"ERROR", L"GPU driver version changed: " + previous.gpuDriverVersion + L" -> " + snapshot.gpuDriverVersion, ColorRole::Error, L"gpu", L"driver", L"event=driver_change");
    }
    if ((snapshot.displayWidth != previous.displayWidth || snapshot.displayHeight != previous.displayHeight) && previous.displayWidth > 0) {
      PushLog(L"DISPLAY", L"ERROR", L"Resolution changed: " + std::to_wstring(previous.displayWidth) + L"x" + std::to_wstring(previous.displayHeight) + L" -> " + std::to_wstring(snapshot.displayWidth) + L"x" + std::to_wstring(snapshot.displayHeight), ColorRole::Error, L"display", L"resolution", L"event=res_change");
    }
    if (snapshot.displayRefreshRateHz != previous.displayRefreshRateHz && previous.displayRefreshRateHz > 0) {
      PushLog(L"DISPLAY", L"ERROR", L"Refresh rate changed: " + std::to_wstring(previous.displayRefreshRateHz) + L"Hz -> " + std::to_wstring(snapshot.displayRefreshRateHz) + L"Hz", ColorRole::Error, L"display", L"refresh", L"event=refresh_change");
    }
    if (snapshot.displayMonitorCount != previous.displayMonitorCount && previous.displayMonitorCount > 0) {
      PushLog(L"DISPLAY", L"INFO", L"Monitor topology changed: " + std::to_wstring(previous.displayMonitorCount) + L" -> " + std::to_wstring(snapshot.displayMonitorCount), ColorRole::Network, L"display", L"monitor", L"event=monitor_change");
    }
    if (snapshot.hdrEnabled != previous.hdrEnabled && previous.hdrEnabled >= 0) {
      PushLog(L"DISPLAY", L"ERROR", L"HDR state toggled: " + std::to_wstring(previous.hdrEnabled ? 1 : 0) + L" -> " + std::to_wstring(snapshot.hdrEnabled ? 1 : 0), ColorRole::Error, L"display", L"hdr", L"event=hdr_change");
    }
    if (snapshot.frameTimeMs > 50.0 && previous.frameTimeMs > 0 && previous.frameTimeMs < 20.0) {
      PushLog(L"GPU", L"WARNING", L"Frame time spike: " + std::to_wstring((int)previous.frameTimeMs) + L"ms -> " + std::to_wstring((int)snapshot.frameTimeMs) + L"ms", ColorRole::Warning, L"gpu", L"render", L"event=frame_spike");
    }
    if (snapshot.desktopCompositionEnabled != previous.desktopCompositionEnabled && previous.desktopCompositionEnabled >= 0) {
      PushLog(L"DISPLAY", L"ERROR", L"Desktop composition toggled: " + std::to_wstring(previous.desktopCompositionEnabled ? 1 : 0) + L" -> " + std::to_wstring(snapshot.desktopCompositionEnabled ? 1 : 0), ColorRole::Error, L"display", L"dwm", L"event=dwm_change");
    }
  }

  if ((!hadPrevious || previous.storageTempC < 55.0) && snapshot.storageTempC >= 55.0) {
    PushLog(L"DISK", L"WARNING", L"Storage temperature climbed into the warm envelope.", ColorRole::Warning);
  }

  std::map<std::wstring, int> currentFlowCounts;
  for (const auto& flow : snapshot.flows) {
    if (!flow.name.empty()) {
      currentFlowCounts[flow.name] = flow.activeConnections;
    }
  }

  if ((!hadPrevious || previous.latencyMs < 60) && snapshot.latencyMs >= 60) {
    PushLog(L"NETWORK", L"ERROR", L"Latency crossed the degraded threshold at " + std::to_wstring(snapshot.latencyMs) + L"ms.", ColorRole::Error, L"network", L"collector", L"latency=high");
  }

  if ((!hadPrevious || previous.outboundConnections < 240) && snapshot.outboundConnections >= 240) {
    PushLog(L"NETWORK", L"ERROR", L"Outbound socket fan-out crossed 240 active connections.", ColorRole::Error, L"network", L"collector", L"sockets=high");
  }

  if (hadPrevious && (std::abs(snapshot.latencyMs - previous.latencyMs) >= 12 || std::abs(snapshot.outboundConnections - previous.outboundConnections) >= 24)) {
    PushLog(
      L"NETWORK",
      L"INFO",
      L"Traffic profile changed: latency " + std::to_wstring(previous.latencyMs) + L"->" + std::to_wstring(snapshot.latencyMs) +
        L"ms, established " + std::to_wstring(previous.outboundConnections) + L"->" + std::to_wstring(snapshot.outboundConnections) + L".",
      ColorRole::Network,
      L"network",
      L"collector",
      L"delta=true"
    );
  }

  for (const auto& entry : currentFlowCounts) {
    const std::wstring& name = entry.first;
    const int connections = entry.second;
    const int previousConnections = state_.knownFlowCounts.find(name) != state_.knownFlowCounts.end() ? state_.knownFlowCounts[name] : -1;
    if (previousConnections == -1 && connections > 0) {
      PushLog(L"NETWORK", L"INFO", name + L" opened " + std::to_wstring(connections) + L" connections.", ColorRole::Network, L"network", L"flows", L"flow=enter");
    } else if (previousConnections >= 0 && std::abs(connections - previousConnections) >= 3) {
      const ULONGLONG nowMs = GetTickCount64();
      if (state_.flowFirstDeltaMs.find(name) != state_.flowFirstDeltaMs.end()) {
        const ULONGLONG burstStart = state_.flowFirstDeltaMs[name];
        if (nowMs - burstStart < 2000) {
          state_.flowBurstEnd[name] = connections;
          continue;
        }
      }
      int startConns = state_.flowBurstStart.find(name) != state_.flowBurstStart.end() ? state_.flowBurstStart[name] : previousConnections;
      int endConns = state_.flowBurstEnd.find(name) != state_.flowBurstEnd.end() ? state_.flowBurstEnd[name] : connections;
      if (startConns != endConns) {
        const wchar_t* arrow = endConns > startConns ? L"\xe2\x86\x91" : L"\xe2\x86\x93";
        PushLog(L"NETWORK", L"INFO", name + L" sockets: " + std::to_wstring(startConns) + L" " + std::wstring(arrow) + L" " + std::to_wstring(endConns), ColorRole::Network, L"network", L"flows", L"flow=burst");
      } else {
        PushLog(L"NETWORK", L"INFO", name + L" socket load: " + std::to_wstring(previousConnections) + L" \xe2\x86\x92 " + std::to_wstring(connections) + L".", ColorRole::Network, L"network", L"flows", L"flow=delta");
      }
      state_.flowFirstDeltaMs.erase(name);
      state_.flowBurstStart.erase(name);
      state_.flowBurstEnd.erase(name);
    }
  }

  std::vector<std::wstring> toRemove;
  for (const auto& entry : state_.flowFirstDeltaMs) {
    const std::wstring& name = entry.first;
    if (currentFlowCounts.find(name) == currentFlowCounts.end()) {
      toRemove.push_back(name);
    }
  }
  for (const auto& name : toRemove) {
    state_.flowFirstDeltaMs.erase(name);
    state_.flowBurstStart.erase(name);
    state_.flowBurstEnd.erase(name);
  }

  for (const auto& entry : currentFlowCounts) {
    const std::wstring& name = entry.first;
    const int connections = entry.second;
    const int previousConnections = state_.knownFlowCounts.find(name) != state_.knownFlowCounts.end() ? state_.knownFlowCounts[name] : -1;
    if (previousConnections >= 0 && std::abs(connections - previousConnections) >= 3 && state_.flowFirstDeltaMs.find(name) == state_.flowFirstDeltaMs.end()) {
      state_.flowFirstDeltaMs[name] = GetTickCount64();
      state_.flowBurstStart[name] = previousConnections;
      state_.flowBurstEnd[name] = connections;
    }
  }

  state_.knownFlowCounts = currentFlowCounts;

  if (hadPrevious) {
    for (const auto& addr : snapshot.netAdapterAddresses) {
      if (previous.netAdapterAddresses.find(addr) == previous.netAdapterAddresses.end()) {
        PushLog(L"KERNEL", L"WARNING", L"IP address changed: new " + addr, ColorRole::Kernel, L"network", L"adapter", L"event=ip_change");
      }
    }
    for (const auto& addr : previous.netAdapterAddresses) {
      if (snapshot.netAdapterAddresses.find(addr) == snapshot.netAdapterAddresses.end()) {
        PushLog(L"KERNEL", L"WARNING", L"IP address removed: " + addr, ColorRole::Kernel, L"network", L"adapter", L"event=ip_removed");
      }
    }
    if (previous.netAdapterOperStatuses.size() > 0 && snapshot.netAdapterOperStatuses.size() == 0) {
      PushLog(L"KERNEL", L"ERROR", L"Network link down: all adapters went offline.", ColorRole::Error, L"network", L"adapter", L"event=link_down");
    } else if (previous.netAdapterOperStatuses.size() == 0 && snapshot.netAdapterOperStatuses.size() > 0) {
      PushLog(L"KERNEL", L"INFO", L"Network link up: adapter became operational.", ColorRole::Network, L"network", L"adapter", L"event=link_up");
    }
    if (previous.routeTableHash != 0 && snapshot.routeTableHash != 0 && snapshot.routeTableHash != previous.routeTableHash) {
      PushLog(L"KERNEL", L"WARNING", L"Route table changed.", ColorRole::Kernel, L"network", L"routing", L"event=route_change");
    }
    if (previous.proxyEnabled != snapshot.proxyEnabled) {
      PushLog(L"KERNEL", L"ERROR", L"Proxy configuration changed.", ColorRole::Error, L"network", L"adapter", L"event=proxy_change");
    }
    if (!previous.vpnAdapterDescriptions.empty() && snapshot.vpnAdapterDescriptions.empty()) {
      PushLog(L"KERNEL", L"WARNING", L"VPN disconnect: tunnel adapter removed.", ColorRole::Kernel, L"network", L"adapter", L"event=vpn_disconnect");
    } else if (previous.vpnAdapterDescriptions.empty() && !snapshot.vpnAdapterDescriptions.empty()) {
      PushLog(L"KERNEL", L"INFO", L"VPN connect: tunnel adapter activated.", ColorRole::Network, L"network", L"adapter", L"event=vpn_connect");
    }
    if (snapshot.pingRttMs < 0 && previous.pingRttMs >= 0) {
      PushLog(L"KERNEL", L"ERROR", L"Gateway unreachable: ICMP probe failed.", ColorRole::Error, L"network", L"probe", L"event=gateway_down");
    }
    if (snapshot.dnsResolutionOk == 0 && previous.dnsResolutionOk == 1) {
      PushLog(L"KERNEL", L"ERROR", L"DNS resolution failure: probe to google.com failed.", ColorRole::Error, L"network", L"probe", L"event=dns_fail");
    }
    if (snapshot.tcpResets > previous.tcpResets && previous.tcpResets > 0) {
      const uint64_t resetDelta = snapshot.tcpResets - previous.tcpResets;
      if (resetDelta > 50) {
        PushLog(L"KERNEL", L"WARNING", L"TCP reset spike: +" + std::to_wstring(resetDelta) + L" in one sample.", ColorRole::Kernel, L"network", L"tcp", L"event=reset_spike");
      }
    }
    if (snapshot.tcpRetransmits > previous.tcpRetransmits && previous.tcpRetransmits > 0) {
      const uint64_t retransDelta = snapshot.tcpRetransmits - previous.tcpRetransmits;
      if (retransDelta > 40) {
        PushLog(L"KERNEL", L"WARNING", L"TCP retransmission spike: +" + std::to_wstring(retransDelta), ColorRole::Kernel, L"network", L"tcp", L"event=retrans_spike");
      }
    }
    const int udpDelta = snapshot.udpConnectionCount - previous.udpConnectionCount;
    if (udpDelta < -40) {
      PushLog(L"KERNEL", L"WARNING", L"UDP loss spike: " + std::to_wstring(-udpDelta) + L" connections dropped.", ColorRole::Kernel, L"network", L"udp", L"event=udp_loss");
    }
  }

  if (hadPrevious) {
    const int threadDelta = snapshot.threadCount - previous.threadCount;
    if (threadDelta > 100) {
      PushLog(L"KERNEL", L"WARNING", L"Thread creation burst: +" + std::to_wstring(threadDelta) + L" threads.", ColorRole::Kernel, L"scheduler", L"thread", L"event=thread_create");
    } else if (threadDelta < -100) {
      PushLog(L"KERNEL", L"WARNING", L"Thread termination burst: " + std::to_wstring(threadDelta) + L" threads.", ColorRole::Kernel, L"scheduler", L"thread", L"event=thread_term");
    }
    if (snapshot.contextSwitchesPerSec > 50000) {
      PushLog(L"KERNEL", L"WARNING", L"Context switch spike: " + std::to_wstring(snapshot.contextSwitchesPerSec) + L"/s.", ColorRole::Kernel, L"scheduler", L"context", L"event=cs_spike");
    }
    if (snapshot.processorQueueLength >= 6) {
      PushLog(L"KERNEL", L"ERROR", L"Ready queue buildup: depth " + std::to_wstring(snapshot.processorQueueLength) + L".", ColorRole::Error, L"scheduler", L"queue", L"event=queue_buildup");
    }
    if (snapshot.processorQueueLength >= 4 && snapshot.cpuPct < 40.0) {
      PushLog(L"KERNEL", L"ERROR", L"CPU starvation: queue " + std::to_wstring(snapshot.processorQueueLength) + L" at " + std::to_wstring((int)snapshot.cpuPct) + L"% CPU.", ColorRole::Error, L"scheduler", L"starvation", L"event=starvation");
    }
    if (snapshot.interruptsPerSec > 8000) {
      PushLog(L"KERNEL", L"WARNING", L"High DPC/ISR latency: " + std::to_wstring(snapshot.interruptsPerSec) + L" interrupts/s.", ColorRole::Kernel, L"scheduler", L"dpc", L"event=dpc_spike");
    }
    if (snapshot.readyThreadCount > 800 && previous.readyThreadCount <= 800) {
      PushLog(L"KERNEL", L"WARNING", L"Wait chain anomaly: " + std::to_wstring(snapshot.readyThreadCount) + L" ready threads.", ColorRole::Kernel, L"scheduler", L"wait", L"event=wait_anomaly");
    }
    const int rtDelta = snapshot.realtimeThreadCount - previous.realtimeThreadCount;
    if (rtDelta > 5) {
      PushLog(L"KERNEL", L"ERROR", L"Thread priority change: RT threads " + std::to_wstring(previous.realtimeThreadCount) + L" -> " + std::to_wstring(snapshot.realtimeThreadCount) + L".", ColorRole::Error, L"scheduler", L"priority", L"event=priority_change");
    }
  }

  if (hadPrevious) {
    for (const auto& drv : snapshot.driverNames) {
      if (previous.driverNames.find(drv) == previous.driverNames.end()) {
        PushLog(L"KERNEL", L"INFO", L"Driver load: " + drv, ColorRole::Kernel, L"os", L"driver", L"event=driver_load");
      }
    }
    for (const auto& drv : previous.driverNames) {
      if (snapshot.driverNames.find(drv) == snapshot.driverNames.end()) {
        PushLog(L"KERNEL", L"INFO", L"Driver unload: " + drv, ColorRole::Kernel, L"os", L"driver", L"event=driver_unload");
      }
    }
    if (previous.sessionCount > snapshot.sessionCount && snapshot.sessionCount > 0) {
      PushLog(L"KERNEL", L"INFO", L"Session end: " + std::to_wstring(previous.sessionCount) + L" -> " + std::to_wstring(snapshot.sessionCount) + L".", ColorRole::Kernel, L"os", L"session", L"event=session_end");
    }
    if (snapshot.sessionCount > previous.sessionCount && previous.sessionCount > 0) {
      PushLog(L"KERNEL", L"INFO", L"Session start: " + std::to_wstring(previous.sessionCount) + L" -> " + std::to_wstring(snapshot.sessionCount) + L".", ColorRole::Kernel, L"os", L"session", L"event=session_start");
    }
    if (previous.sessionCount > 0 && snapshot.sessionCount == 0) {
      PushLog(L"KERNEL", L"ERROR", L"Critical session collapse: all sessions terminated.", ColorRole::Error, L"os", L"session", L"event=session_collapse");
    }
    if (snapshot.uptimeMs < previous.uptimeMs && previous.uptimeMs > 60000) {
      PushLog(L"KERNEL", L"ERROR", L"Unexpected reboot detected: uptime " + std::to_wstring(previous.uptimeMs / 1000) + L"s -> " + std::to_wstring(snapshot.uptimeMs / 1000) + L"s.", ColorRole::Error, L"os", L"boot", L"event=unexpected_reboot");
    }
    if (previous.systemTime100ns > 0 && snapshot.systemTime100ns > 0 &&
        snapshot.systemTime100ns >= previous.systemTime100ns && snapshot.uptimeMs >= previous.uptimeMs) {
      const long long timeDelta = static_cast<long long>(snapshot.systemTime100ns - previous.systemTime100ns);
      const long long expectedDelta = static_cast<long long>(snapshot.uptimeMs - previous.uptimeMs) * 10000LL;
      const long long drift = timeDelta - expectedDelta;
      if (drift > 100000000LL || drift < -100000000LL) {
        PushLog(L"KERNEL", L"WARNING", L"System time change: drift " + std::to_wstring(drift / 10000) + L"ms.", ColorRole::Kernel, L"os", L"time", L"event=time_change");
      }
    }
  }

  if (hadPrevious) {
    for (const auto& drv : snapshot.unsignedDriverNames) {
      if (previous.unsignedDriverNames.find(drv) == previous.unsignedDriverNames.end()) {
        PushLog(L"SECURITY", L"ERROR", L"Unsigned driver load: " + drv, ColorRole::Error, L"security", L"driver", L"event=unsigned_driver");
      }
    }
    if (previous.selfSignatureValid == 1 && snapshot.selfSignatureValid == 0) {
      PushLog(L"SECURITY", L"ERROR", L"Executable signature became invalid: " + snapshot.selfExePath, ColorRole::Error, L"security", L"signature", L"event=sig_invalid");
    }
    if (previous.selfHashComputed == 1 && snapshot.selfHashComputed == 0) {
      PushLog(L"SECURITY", L"ERROR", L"Executable hash tampered.", ColorRole::Error, L"security", L"hash", L"event=hash_tamper");
    }
    for (const auto& mod : snapshot.suspiciousModules) {
      if (previous.suspiciousModules.find(mod) == previous.suspiciousModules.end()) {
        PushLog(L"SECURITY", L"WARNING", L"Suspicious module loaded: " + mod, ColorRole::Kernel, L"security", L"module", L"event=suspicious_module");
      }
    }
    if (snapshot.suspiciousScriptHosts > previous.suspiciousScriptHosts) {
      PushLog(L"SECURITY", L"WARNING", L"Script host process detected: " + std::to_wstring(snapshot.suspiciousScriptHosts) + L" active.", ColorRole::Kernel, L"security", L"script", L"event=script_host");
    }
    if (snapshot.uacConsentProcesses > previous.uacConsentProcesses) {
      PushLog(L"SECURITY", L"INFO", L"UAC prompt: consent.exe active.", ColorRole::Kernel, L"security", L"uac", L"event=uac_prompt");
    }
    if (snapshot.lsassAccessCount > previous.lsassAccessCount) {
      PushLog(L"SECURITY", L"ERROR", L"LSASS access increase detected: " + std::to_wstring(snapshot.lsassAccessCount) + L" references.", ColorRole::Error, L"security", L"lsass", L"event=lsass_access");
    }
    if (snapshot.hookModulesDetected > previous.hookModulesDetected) {
      PushLog(L"SECURITY", L"WARNING", L"Hook module detected: " + std::to_wstring(snapshot.hookModulesDetected) + L" active.", ColorRole::Kernel, L"security", L"hook", L"event=hook_detected");
    }
    if (snapshot.peHeaderTamper > previous.peHeaderTamper) {
      PushLog(L"SECURITY", L"ERROR", L"PE header tamper detected: " + std::to_wstring(snapshot.peHeaderTamper) + L" module(s).", ColorRole::Error, L"security", L"pe", L"event=pe_tamper");
    }
    if (snapshot.scheduledTaskCount > previous.scheduledTaskCount + 5) {
      PushLog(L"SECURITY", L"INFO", L"Scheduled tasks increased: " + std::to_wstring(previous.scheduledTaskCount) + L" -> " + std::to_wstring(snapshot.scheduledTaskCount) + L".", ColorRole::Kernel, L"security", L"tasks", L"event=new_tasks");
    }
  }

  if (hadPrevious) {
    if (previous.acLineStatus == 0 && snapshot.acLineStatus == 1) {
      PushLog(L"POWER", L"INFO", L"AC power connected.", ColorRole::Success, L"power", L"ac", L"event=ac_connect");
    }
    if (previous.acLineStatus == 1 && snapshot.acLineStatus == 0) {
      PushLog(L"POWER", L"WARNING", L"AC power disconnected.", ColorRole::Kernel, L"power", L"ac", L"event=ac_disconnect");
    }
    if (previous.batteryFlag == 128 && snapshot.batteryFlag != 128) {
      PushLog(L"POWER", L"INFO", L"Battery detected.", ColorRole::Success, L"power", L"battery", L"event=battery_present");
    }
    if (previous.batteryFlag != 128 && snapshot.batteryFlag == 128) {
      PushLog(L"POWER", L"WARNING", L"Battery removed.", ColorRole::Kernel, L"power", L"battery", L"event=battery_removed");
    }
    if (snapshot.batteryLifePercent >= 0 && snapshot.batteryLifePercent <= 10 && snapshot.acLineStatus == 0) {
      PushLog(L"POWER", L"ERROR", L"Battery critical: " + std::to_wstring(snapshot.batteryLifePercent) + L"% remaining.", ColorRole::Error, L"power", L"battery", L"event=battery_critical");
    }
    if (snapshot.powerPlanIndex != previous.powerPlanIndex && previous.powerPlanIndex >= 0 && snapshot.powerPlanIndex >= 0) {
      const wchar_t* plans[] = { L"Power Saver", L"Balanced", L"High Performance" };
      const int prevPlan = std::clamp(previous.powerPlanIndex, 0, 2);
      const int snapPlan = std::clamp(snapshot.powerPlanIndex, 0, 2);
      PushLog(L"POWER", L"WARNING", L"Power plan changed: " + std::wstring(plans[prevPlan]) + L" -> " + std::wstring(plans[snapPlan]) + L".", ColorRole::Kernel, L"power", L"plan", L"event=plan_change");
    }
    if (snapshot.highPerfActive == 1 && previous.highPerfActive == 0) {
      PushLog(L"POWER", L"WARNING", L"High performance mode activated.", ColorRole::Kernel, L"power", L"plan", L"event=high_perf");
    }
    if (snapshot.batteryWearLevel >= 0 && snapshot.batteryWearLevel > 30 && previous.batteryWearLevel >= 0 && snapshot.batteryWearLevel > previous.batteryWearLevel) {
      PushLog(L"POWER", L"INFO", L"Battery wear increased: " + std::to_wstring(snapshot.batteryWearLevel) + L"%.", ColorRole::Kernel, L"power", L"battery", L"event=battery_wear");
    }
    if (snapshot.batteryTemperature >= 0 && previous.batteryTemperature >= 0 && snapshot.batteryTemperature > previous.batteryTemperature + 10) {
      PushLog(L"POWER", L"WARNING", L"Battery temperature rising: " + std::to_wstring(snapshot.batteryTemperature) + L"C.", ColorRole::Kernel, L"power", L"battery", L"event=battery_temp");
    }
  }

  if (hadPrevious) {
    if (snapshot.cpuCoreTempC > previous.cpuCoreTempC + 10.0 && snapshot.cpuCoreTempC > 50.0) {
      PushLog(L"THERMAL", L"WARNING", L"CPU temperature rising: " + std::to_wstring((int)previous.cpuCoreTempC) + L"C -> " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C.", ColorRole::Kernel, L"thermal", L"cpu", L"event=cpu_temp_rise");
    }
    if (snapshot.gpuTempC > previous.gpuTempC + 15.0 && snapshot.gpuTempC > 60.0) {
      PushLog(L"THERMAL", L"WARNING", L"GPU temperature rising: " + std::to_wstring((int)previous.gpuTempC) + L"C -> " + std::to_wstring((int)snapshot.gpuTempC) + L"C.", ColorRole::Kernel, L"thermal", L"gpu", L"event=gpu_temp_rise");
    }
    if (snapshot.cpuThrottling == 1 && !previous.cpuThrottling) {
      PushLog(L"THERMAL", L"ERROR", L"Thermal throttling onset at " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C.", ColorRole::Error, L"thermal", L"throttle", L"event=throttle_onset");
    }
    if (snapshot.cpuThrottling == 0 && previous.cpuThrottling) {
      PushLog(L"THERMAL", L"INFO", L"Thermal throttling cleared.", ColorRole::Success, L"thermal", L"throttle", L"event=throttle_clear");
    }
    if (snapshot.cpuCoreTempC >= 85.0 || snapshot.gpuTempC >= 85.0) {
      PushLog(L"THERMAL", L"ERROR", L"Overtemperature warning: CPU " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C, GPU " + std::to_wstring((int)snapshot.gpuTempC) + L"C.", ColorRole::Error, L"thermal", L"overtemp", L"event=overtemp");
    }
    if (snapshot.cpuCoreTempC >= 95.0 || snapshot.gpuTempC >= 95.0) {
      PushLog(L"THERMAL", L"ERROR", L"CRITICAL temperature: CPU " + std::to_wstring((int)snapshot.cpuCoreTempC) + L"C, GPU " + std::to_wstring((int)snapshot.gpuTempC) + L"C. Shutdown imminent.", ColorRole::Error, L"thermal", L"critical", L"event=critical_temp");
    }
    if (snapshot.fanCount < previous.fanCount && previous.fanCount > 0) {
      PushLog(L"THERMAL", L"ERROR", L"Fan failure detected: " + std::to_wstring(previous.fanCount) + L" -> " + std::to_wstring(snapshot.fanCount) + L" fans.", ColorRole::Error, L"thermal", L"fan", L"event=fan_failure");
    }
  }

  if (hadPrevious) {
    if (snapshot.tpmReady != previous.tpmReady && previous.tpmPresent == 1) {
      PushLog(L"HARDWARE", L"WARNING", L"TPM state changed: " + std::wstring(previous.tpmReady ? L"ready" : L"not ready") + L" -> " + std::wstring(snapshot.tpmReady ? L"ready" : L"not ready") + L".", ColorRole::Kernel, L"hardware", L"tpm", L"event=tpm_state");
    }
    if (previous.tpmReady == 1 && snapshot.tpmReady == 0) {
      PushLog(L"HARDWARE", L"ERROR", L"TPM failure detected.", ColorRole::Error, L"hardware", L"tpm", L"event=tpm_failure");
    }
    if (snapshot.pcieErrors > previous.pcieErrors) {
      PushLog(L"HARDWARE", L"WARNING", L"PCIe bus error detected.", ColorRole::Kernel, L"hardware", L"pcie", L"event=pcie_error");
    }
    if (snapshot.voltage12V > 0 && previous.voltage12V > 0 && snapshot.voltage12V < previous.voltage12V - 0.3) {
      PushLog(L"HARDWARE", L"WARNING", L"12V rail drop: " + std::to_wstring((int)(previous.voltage12V * 1000)) + L" -> " + std::to_wstring((int)(snapshot.voltage12V * 1000)) + L" mV.", ColorRole::Kernel, L"hardware", L"voltage", L"event=v12_drop");
    }
    if (snapshot.voltage5V > 0 && previous.voltage5V > 0 && snapshot.voltage5V < previous.voltage5V - 0.2) {
      PushLog(L"HARDWARE", L"WARNING", L"5V rail drop: " + std::to_wstring((int)(previous.voltage5V * 1000)) + L" -> " + std::to_wstring((int)(snapshot.voltage5V * 1000)) + L" mV.", ColorRole::Kernel, L"hardware", L"voltage", L"event=v5_drop");
    }
    if (snapshot.cmosBatteryOk == 0 && previous.cmosBatteryOk == 1) {
      PushLog(L"HARDWARE", L"INFO", L"CMOS battery low.", ColorRole::Kernel, L"hardware", L"cmos", L"event=cmos_low");
    }
  }

  if (hadPrevious) {
    if (snapshot.fsVolumeDirtyBit == 1 && previous.fsVolumeDirtyBit == 0) {
      PushLog(L"FILESYSTEM", L"ERROR", L"Volume dirty bit set on C:.", ColorRole::Error, L"filesystem", L"dirty", L"event=dirty_bit");
    }
    if (!snapshot.fsVolumeLabel.empty() && !previous.fsVolumeLabel.empty() && snapshot.fsVolumeLabel != previous.fsVolumeLabel) {
      PushLog(L"FILESYSTEM", L"WARNING", L"Volume label changed: " + previous.fsVolumeLabel + L" -> " + snapshot.fsVolumeLabel + L".", ColorRole::Kernel, L"filesystem", L"label", L"event=label_change");
    }
    if (snapshot.fsSystem32HiddenCount > previous.fsSystem32HiddenCount + 3) {
      PushLog(L"FILESYSTEM", L"WARNING", L"Hidden file creation in System32: +" + std::to_wstring(snapshot.fsSystem32HiddenCount - previous.fsSystem32HiddenCount) + L".", ColorRole::Kernel, L"filesystem", L"hidden", L"event=hidden_create");
    }
    if (snapshot.fsSystem32SystemCount != previous.fsSystem32SystemCount && previous.fsSystem32SystemCount > 0) {
      PushLog(L"FILESYSTEM", L"ERROR", L"System file modification in System32.", ColorRole::Error, L"filesystem", L"sysfile", L"event=sys_mod");
    }
    if (snapshot.fsReparsePointCount > previous.fsReparsePointCount + 2) {
      PushLog(L"FILESYSTEM", L"WARNING", L"Reparse point creation detected.", ColorRole::Kernel, L"filesystem", L"reparse", L"event=reparse_create");
    }
    if (snapshot.fsAdsWithDataCount > previous.fsAdsWithDataCount) {
      PushLog(L"FILESYSTEM", L"WARNING", L"Alternate data stream creation on ntoskrnl.exe.", ColorRole::Kernel, L"filesystem", L"ads", L"event=ads_create");
    }
    if (snapshot.regHashRun != previous.regHashRun && previous.regHashRun != 0) {
      PushLog(L"REGISTRY", L"ERROR", L"Run key hash changed. Persistence entries modified.", ColorRole::Error, L"registry", L"run", L"event=run_change");
    }
    if (snapshot.regValueCountRun != previous.regValueCountRun) {
      PushLog(L"REGISTRY", L"WARNING", L"Run key value count changed: " + std::to_wstring(previous.regValueCountRun) + L" -> " + std::to_wstring(snapshot.regValueCountRun) + L".", ColorRole::Warning, L"registry", L"run", L"event=run_count");
    }
    if (snapshot.regHashShell != previous.regHashShell && previous.regHashShell != 0) {
      PushLog(L"REGISTRY", L"ERROR", L"Shell open command hash changed.", ColorRole::Error, L"registry", L"shell", L"event=shell_change");
    }
    if (snapshot.regHashFirewall != previous.regHashFirewall && previous.regHashFirewall != 0) {
      PushLog(L"REGISTRY", L"ERROR", L"Firewall policy hash changed.", ColorRole::Error, L"registry", L"firewall", L"event=fw_change");
    }
    if (snapshot.regHashUac != previous.regHashUac && previous.regHashUac != 0) {
      PushLog(L"REGISTRY", L"ERROR", L"UAC policy hash changed.", ColorRole::Error, L"registry", L"uac", L"event=uac_change");
    }
    if (snapshot.startupFolderCount != previous.startupFolderCount) {
      PushLog(L"REGISTRY", L"WARNING", L"Startup folder item count changed: " + std::to_wstring(previous.startupFolderCount) + L" -> " + std::to_wstring(snapshot.startupFolderCount) + L".", ColorRole::Warning, L"registry", L"startup", L"event=startup_change");
    }
    if (snapshot.regHashEnvPath != previous.regHashEnvPath && previous.regHashEnvPath != 0) {
      PushLog(L"REGISTRY", L"WARNING", L"PATH environment variable changed.", ColorRole::Warning, L"registry", L"path", L"event=path_change");
    }
    if (snapshot.regKeyCountDrivers != previous.regKeyCountDrivers && previous.regKeyCountDrivers > 0) {
      PushLog(L"REGISTRY", L"WARNING", L"Driver service count changed: " + std::to_wstring(previous.regKeyCountDrivers) + L" -> " + std::to_wstring(snapshot.regKeyCountDrivers) + L".", ColorRole::Warning, L"registry", L"driver", L"event=driver_reg");
    }
    if (snapshot.regHashServices != previous.regHashServices && previous.regHashServices != 0) {
      PushLog(L"REGISTRY", L"INFO", L"Service configuration hash changed.", ColorRole::Network, L"registry", L"service", L"event=svc_change");
    }
    if (snapshot.audioOutputDeviceCount != previous.audioOutputDeviceCount && previous.audioOutputDeviceCount > 0) {
      const wchar_t* action = snapshot.audioOutputDeviceCount > previous.audioOutputDeviceCount ? L"connected" : L"disconnected";
      PushLog(L"AUDIO", L"INFO", L"Audio output device " + std::wstring(action) + L" (" + std::to_wstring(previous.audioOutputDeviceCount) + L" -> " + std::to_wstring(snapshot.audioOutputDeviceCount) + L").", ColorRole::Network, L"audio", L"device", L"event=audio_device");
    }
    if (snapshot.audioDeviceHash != previous.audioDeviceHash && previous.audioDeviceHash != 0) {
      PushLog(L"AUDIO", L"ERROR", L"Default audio output device changed.", ColorRole::Error, L"audio", L"output", L"event=audio_output");
    }
    if (snapshot.audioServiceRunning != previous.audioServiceRunning && previous.audioServiceRunning >= 0) {
      PushLog(L"AUDIO", L"ERROR", L"Windows Audio service state changed: " + std::to_wstring(previous.audioServiceRunning) + L" -> " + std::to_wstring(snapshot.audioServiceRunning) + L".", ColorRole::Error, L"audio", L"service", L"event=audio_svc");
    }
    if (snapshot.audioSystemMuted != previous.audioSystemMuted && previous.audioSystemMuted >= 0) {
      PushLog(L"AUDIO", L"INFO", snapshot.audioSystemMuted ? L"System audio muted." : L"System audio unmuted.", ColorRole::Network, L"audio", L"mute", L"event=audio_mute");
    }
    if (snapshot.audioSampleRate != previous.audioSampleRate && previous.audioSampleRate > 0) {
      PushLog(L"AUDIO", L"ERROR", L"Audio sample rate changed.", ColorRole::Error, L"audio", L"format", L"event=audio_format");
    }
    if (snapshot.audioLatencyMs > previous.audioLatencyMs + 80 && previous.audioLatencyMs > 0) {
      PushLog(L"AUDIO", L"WARNING", L"Audio latency spike: " + std::to_wstring(previous.audioLatencyMs) + L"ms -> " + std::to_wstring(snapshot.audioLatencyMs) + L"ms.", ColorRole::Warning, L"audio", L"latency", L"event=audio_latency");
    }
    if (snapshot.sehExceptionCount > previous.sehExceptionCount && previous.sehExceptionCount >= 0) {
      PushLog(L"RELIABILITY", L"ERROR", L"SEH exception count increased: " + std::to_wstring(previous.sehExceptionCount) + L" -> " + std::to_wstring(snapshot.sehExceptionCount) + L".", ColorRole::Error, L"reliability", L"exception", L"event=seh");
    }
    if (snapshot.accessViolationCount > previous.accessViolationCount && previous.accessViolationCount >= 0) {
      PushLog(L"RELIABILITY", L"ERROR", L"Access violation detected: " + std::to_wstring(snapshot.accessViolationCount) + L".", ColorRole::Error, L"reliability", L"access_violation", L"event=av");
    }
    if (snapshot.stackOverflowCount > previous.stackOverflowCount && previous.stackOverflowCount >= 0) {
      PushLog(L"RELIABILITY", L"ERROR", L"Stack overflow detected: " + std::to_wstring(snapshot.stackOverflowCount) + L".", ColorRole::Error, L"reliability", L"stack", L"event=stack_overflow");
    }
    if (snapshot.heapCorruptionDetected > previous.heapCorruptionDetected && previous.heapCorruptionDetected >= 0) {
      PushLog(L"RELIABILITY", L"ERROR", L"Heap corruption detected: " + std::to_wstring(snapshot.heapCorruptionDetected) + L".", ColorRole::Error, L"reliability", L"heap", L"event=heap_corrupt");
    }
    if (snapshot.crashEventsToday > previous.crashEventsToday && previous.crashEventsToday >= 0) {
      PushLog(L"RELIABILITY", L"ERROR", L"Crash dump files found: " + std::to_wstring(snapshot.crashEventsToday) + L" today.", ColorRole::Error, L"reliability", L"crash", L"event=crash");
    }
    if (snapshot.processHash != previous.processHash && previous.processHash != 0) {
      PushLog(L"RELIABILITY", L"INFO", L"Process set changed (hash delta detected).", ColorRole::Network, L"reliability", L"process", L"event=proc_change");
    }
    if (snapshot.moduleHash != previous.moduleHash && previous.moduleHash != 0) {
      PushLog(L"RELIABILITY", L"INFO", L"Module list changed (DLL load/unload).", ColorRole::Network, L"reliability", L"module", L"event=mod_change");
    }
    if (snapshot.mainThreadResponsive == 0 && previous.mainThreadResponsive == 1) {
      PushLog(L"RELIABILITY", L"WARNING", L"Main thread became unresponsive.", ColorRole::Warning, L"reliability", L"hang", L"event=hang");
    }
    if (snapshot.uiResponsivenessMs > 300 && previous.uiResponsivenessMs > 0) {
      PushLog(L"RELIABILITY", L"WARNING", L"UI freeze detected: " + std::to_wstring(snapshot.uiResponsivenessMs) + L"ms response time.", ColorRole::Warning, L"reliability", L"freeze", L"event=freeze");
    }
    if (snapshot.safeModeActive != previous.safeModeActive && previous.safeModeActive >= 0) {
      PushLog(L"RELIABILITY", L"WARNING", snapshot.safeModeActive ? L"Entered safe mode." : L"Exited safe mode.", ColorRole::Warning, L"reliability", L"safe_mode", L"event=safe_mode");
    }
    if (snapshot.assertionFailureCount > previous.assertionFailureCount && previous.assertionFailureCount >= 0) {
      PushLog(L"RELIABILITY", L"ERROR", L"Assertion failure: " + std::to_wstring(snapshot.assertionFailureCount) + L".", ColorRole::Error, L"reliability", L"assert", L"event=assert");
    }
  }

  if (state_.sampleCount % 40 == 0) {
    PushLog(L"NETWORK", L"INFO", L"Latency " + std::to_wstring(snapshot.latencyMs) + L"ms, " + std::to_wstring(snapshot.outboundConnections) + L" established / " + std::to_wstring(snapshot.inboundConnections) + L" listening sockets.", ColorRole::Network);
  }

  if (state_.sampleCount % 60 == 0) {
    PushLog(L"KERNEL", L"INFO", L"Queue ALL " + std::to_wstring(snapshot.processorQueueLength) + L" | switches " + std::to_wstring(snapshot.contextSwitchesPerSec) + L"/s | IRQ " + std::to_wstring(snapshot.interruptsPerSec) + L"/s | threads " + std::to_wstring(snapshot.threadCount) + L" | handles " + std::to_wstring(snapshot.handleCount), ColorRole::Kernel);
  }

  UpdateScramSummary(snapshot);
  {
    const double currentRisk = static_cast<double>(state_.scramRiskScore);
    const double prevRisk = state_.prevScramRisk;
    const double delta = currentRisk - prevRisk;

    state_.smoothedScramRisk = state_.smoothedScramRisk * 0.7 + currentRisk * 0.3;

    int rawSeverity = currentRisk >= 60 ? 2 : currentRisk >= 50 ? 1 : 0;

    if (rawSeverity == 2) {
      state_.scramErrorHold++;
    } else {
      state_.scramErrorHold = 0;
    }
    if (rawSeverity < 2 && state_.scramCurrentSeverity == 3) {
      rawSeverity = 2;
    }
    if (state_.scramErrorHold >= 10 && rawSeverity >= 2) {
      rawSeverity = 3;
    }

    if (rawSeverity > state_.scramCurrentSeverity) {
      state_.scramCurrentSeverity = rawSeverity;
      state_.scramSeverityHold = 0;
    } else if (rawSeverity < state_.scramCurrentSeverity) {
      state_.scramSeverityHold++;
      if (state_.scramSeverityHold < 6) {
        rawSeverity = state_.scramCurrentSeverity;
      } else {
        state_.scramCurrentSeverity = rawSeverity;
        state_.scramSeverityHold = 0;
      }
    } else {
      state_.scramSeverityHold = 0;
    }

    const int prevSeverity = static_cast<int>(prevRisk >= 80 ? 3 : prevRisk >= 60 ? 2 : prevRisk >= 50 ? 1 : 0);
    const bool severityChanged = state_.scramCurrentSeverity != prevSeverity;
    const bool significantChange = std::abs(delta) >= 3.0;

    if (severityChanged || (significantChange && state_.sampleCount % 10 == 0)) {
      if (!state_.scramHeadline.empty()) {
        const wchar_t* trend = delta > 0 ? L"\x2191" : delta < 0 ? L"\x2193" : L"\x2192";
        const ColorRole color = state_.scramCurrentSeverity == 3 ? ColorRole::CriticalScram
                              : state_.scramCurrentSeverity == 2 ? ColorRole::Error
                              : state_.scramCurrentSeverity == 1 ? ColorRole::Warning
                              : ColorRole::Scram;
        const std::wstring sevText = state_.scramCurrentSeverity == 3 ? L"CRITICAL"
                                   : state_.scramCurrentSeverity == 2 ? L"ERROR"
                                   : state_.scramCurrentSeverity == 1 ? L"WARNING"
                                   : L"INFO";
        const int displayRisk = static_cast<int>(state_.smoothedScramRisk + 0.5);
        std::wstring msg = state_.scramHeadline;
        msg += L" [risk=" + std::to_wstring(displayRisk) + L" " + std::wstring(trend) + L"]";
        PushLog(L"SCRAM", sevText, msg, color, L"scram", L"risk");
      }
    }
    state_.prevScramRisk = currentRisk;
  }
  state_.snapshot = std::move(snapshot);
  g_phase = "CONSUME:DONE";
}

