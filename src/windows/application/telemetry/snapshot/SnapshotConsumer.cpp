#include "SnapshotConsumer.hpp"

#include "../../MonixApp.hpp"
#include "../../TelemetryInternal.hpp"
#include "../../core/TextUtils.hpp"

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "telemetry/state/ProcessChangeDetector.hpp"
#include "telemetry/state/UeoCorrelator.hpp"

using namespace monix;
using namespace monix::telemetry;

static double ComputeRamPct(const Snapshot& s) {
  if (s.ramTotalBytes == 0) return 0.0;
  return (static_cast<double>(s.ramUsedBytes) / static_cast<double>(s.ramTotalBytes)) * 100.0;
}

static double ComputeRiskScore(const Snapshot& cur, const Snapshot* prev) {
  double risk = 0.0;

  // CPU pressure (0-30 points)
  if (cur.cpuSampleValid) {
    risk += std::min(30.0, cur.cpuPct * 0.3);
  }

  // RAM pressure (0-25 points)
  if (cur.ramSampleValid && cur.ramTotalBytes > 0) {
    const double ramPct = ComputeRamPct(cur);
    risk += std::min(25.0, ramPct * 0.25);
  }

  // GPU pressure (0-15 points)
  if (cur.gpuPctValid == 1) {
    risk += std::min(15.0, cur.gpuPct * 0.15);
  }

  // Thermal stress (0-15 points)
  if (cur.thermalSampled && cur.cpuCoreTempC > 0.0) {
    if (cur.cpuCoreTempC > 90.0) risk += 15.0;
    else if (cur.cpuCoreTempC > 80.0) risk += 10.0;
    else if (cur.cpuCoreTempC > 70.0) risk += 5.0;
  }
  if (cur.gpuTempC > 85.0) risk += 8.0;
  else if (cur.gpuTempC > 75.0) risk += 4.0;

  // Context switch storm (0-10 points)
  if (cur.contextSwitchesPerSec > 50000) risk += 10.0;
  else if (cur.contextSwitchesPerSec > 20000) risk += 6.0;
  else if (cur.contextSwitchesPerSec > 10000) risk += 3.0;

  // Processor queue depth (0-5 points)
  if (cur.processorQueueLength > 4) risk += 5.0;
  else if (cur.processorQueueLength > 2) risk += 2.0;

  // Delta acceleration: if CPU jumped sharply from previous sample
  if (prev && cur.cpuSampleValid && prev->cpuSampleValid) {
    const double cpuDelta = cur.cpuPct - prev->cpuPct;
    if (cpuDelta > 20.0) risk += 10.0;
    else if (cpuDelta > 10.0) risk += 5.0;
  }
  if (prev && cur.ramSampleValid && prev->ramSampleValid) {
    const double ramDelta = static_cast<double>(cur.ramUsedBytes) - static_cast<double>(prev->ramUsedBytes);
    if (ramDelta > 500000000.0) risk += 8.0;  // 500MB jump
    else if (ramDelta > 200000000.0) risk += 4.0;  // 200MB jump
  }

  return std::min(100.0, std::max(0.0, risk));
}

void MonixApp::ConsumeSnapshot(Snapshot snapshot) {
  const bool hadPrevious = state_.hasPreviousSnapshot;
  state_.previousSnapshot = std::make_unique<Snapshot>(std::move(state_.snapshot));
  state_.hasPreviousSnapshot = true;
  AppendHistoryPoint(snapshot);
  ++state_.session.sampleCount;
  const auto& previous = *state_.previousSnapshot;

  auto& health = logManager_->HealthManager();
  std::uint64_t monotonicNs = 0;
  {
    LARGE_INTEGER freq, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
      monotonicNs = static_cast<std::uint64_t>(now.QuadPart) * 1000000000ULL /
      static_cast<std::uint64_t>(freq.QuadPart);
  }

  const auto pipelineResult = pipeline_.ProcessSnapshot(snapshot,
    hadPrevious ? &previous : nullptr, scramEngine_, scramResult_,
    monotonicNs / 1000000ULL, static_cast<int>(state_.session.sampleCount));
  if (pipelineResult.validationIssues > 0 &&
      health.GetRateLimiter(L"pipeline").Allow()) {
    PushLog(L"PIPELINE", L"INFO",
      L"validation issues=" + std::to_wstring(pipelineResult.validationIssues),
      ColorRole::Kernel, L"pipeline", L"validate", L"event=pipeline_validation");
  }

  {
    const monix::SystemSnapshot sysSnap = monix::SnapshotAdapter::FromLegacy(snapshot);
    anomalyDetector_.RecordSnapshot(sysSnap);
    if (snapshot.cpuSampleValid) {
      anomalyDetector_.RecordBaseline(L"cpu.pct", sysSnap.cpu.pct);
    }
    if (snapshot.ramSampleValid && snapshot.ramTotalBytes > 0) {
      anomalyDetector_.RecordBaseline(L"memory.usedPct", ComputeRamPct(snapshot));
    }
    if (snapshot.gpuPctValid == 1) {
      anomalyDetector_.RecordBaseline(L"gpu.pct", sysSnap.gpu.pct);
    }
    if (sysSnap.gpu.tempC > 0.0) {
      anomalyDetector_.RecordBaseline(L"gpu.tempC", sysSnap.gpu.tempC);
    }
    if (snapshot.thermalSampled && sysSnap.thermal.cpuCoreTempC > 0.0) {
      anomalyDetector_.RecordBaseline(L"thermal.cpuCoreTempC", sysSnap.thermal.cpuCoreTempC);
    }
    if (sysSnap.network.latencyMs >= 0) {
      anomalyDetector_.RecordBaseline(L"network.latencyMs",
        static_cast<double>(sysSnap.network.latencyMs));
    }
    if (sysSnap.network.pingRttMs >= 0) {
      anomalyDetector_.RecordBaseline(L"network.pingRttMs",
        static_cast<double>(sysSnap.network.pingRttMs));
    }
    anomalyDetector_.RecordBaseline(L"storage.readBytesPerSec",
      static_cast<double>(sysSnap.storage.readBytesPerSec));
    anomalyDetector_.RecordBaseline(L"storage.writeBytesPerSec",
      static_cast<double>(sysSnap.storage.writeBytesPerSec));
    anomalyDetector_.RecordBaseline(L"processes.count",
      static_cast<double>(sysSnap.processes.count));

    while (lastAnomalyNs_.size() > 256) {
      auto oldest = lastAnomalyNs_.begin();
      for (auto it = lastAnomalyNs_.begin(); it != lastAnomalyNs_.end(); ++it) {
        if (it->second < oldest->second) oldest = it;
      }
      lastAnomalyNs_.erase(oldest);
    }
    for (const auto& anomaly : anomalyDetector_.Detect(sysSnap, monotonicNs)) {
      std::wstring dedupeKey = anomaly.metricName + L"|" + anomaly.anomalyType;
      if (anomaly.processId > 0) {
        dedupeKey += L"|" + std::to_wstring(anomaly.processId);
      }
      const auto seenIt = lastAnomalyNs_.find(dedupeKey);
      if (seenIt != lastAnomalyNs_.end() &&
          (monotonicNs - seenIt->second) < 5000000000ULL) {
        continue;
      }
      lastAnomalyNs_[dedupeKey] = monotonicNs;
      monix::SystemEvent event;
      event.timestampNs = monotonicNs;
      event.category = monix::EventCategory::Diagnostic;
      event.severity = anomaly.severity;
      event.type = L"Anomaly";
      event.description = anomaly.description;
      event.subsystem = L"anomaly";
      event.processId = anomaly.processId;
      event.processName = anomaly.processName;
      event.correlationId = anomaly.correlationId;
      event.metadata = L"metric=" + anomaly.metricName + L" type=" + anomaly.anomalyType;
      eventBus_.Emit(std::move(event));
    }
  }

  auto& cpuSrc = health.GetSource(L"cpu");
  cpuSrc.name = L"cpu";
  cpuSrc.staleAfterNs = 3000000000ULL;
  if (snapshot.cpuSampleValid) {
    cpuSrc.RecordSuccess(monotonicNs);
  } else {
    cpuSrc.RecordFailure(monotonicNs, L"CPU sample invalid");
  }

  auto& ramSrc = health.GetSource(L"ram");
  ramSrc.name = L"ram";
  ramSrc.staleAfterNs = 3000000000ULL;
  if (snapshot.ramSampleValid && snapshot.ramTotalBytes > 0) {
    ramSrc.RecordSuccess(monotonicNs);
  } else {
    ramSrc.RecordFailure(monotonicNs, L"RAM sample invalid");
  }

  auto& gpuSrc = health.GetSource(L"gpu");
  gpuSrc.name = L"gpu";
  gpuSrc.staleAfterNs = 5000000000ULL;
  if (snapshot.gpuPctValid == 1) {
    gpuSrc.RecordSuccess(monotonicNs);
  } else {
    gpuSrc.RecordFailure(monotonicNs, L"gpuPctValid != 1");
  }

  auto& netSrc = health.GetSource(L"network");
  netSrc.name = L"network";
  netSrc.staleAfterNs = 10000000000ULL;
  if (snapshot.networkSampleValid) {
    netSrc.RecordSuccess(monotonicNs);
  } else {
    netSrc.RecordFailure(monotonicNs, L"no network data");
  }

  auto& diskSrc = health.GetSource(L"disk");
  diskSrc.name = L"disk";
  diskSrc.staleAfterNs = 5000000000ULL;
  if (snapshot.diskSampleValid) {
    diskSrc.RecordSuccess(monotonicNs);
  } else {
    diskSrc.RecordFailure(monotonicNs, L"no disk I/O");
  }

  auto& thermalSrc = health.GetSource(L"thermal");
  thermalSrc.name = L"thermal";
  thermalSrc.staleAfterNs = 10000000000ULL;
  if (snapshot.thermalSampled && (snapshot.cpuCoreTempC > 0.0 || snapshot.gpuTempC > 0.0)) {
    thermalSrc.RecordSuccess(monotonicNs);
  } else {
    thermalSrc.RecordFailure(monotonicNs, L"no thermal data");
  }

  auto& processSrc = health.GetSource(L"process");
  processSrc.name = L"process";
  processSrc.staleAfterNs = 3000000000ULL;
  if (snapshot.processSampleValid) {
    processSrc.RecordSuccess(monotonicNs);
  } else {
    processSrc.RecordFailure(monotonicNs, L"process collector returned no valid sample");
  }

  health.CheckStaleness(monotonicNs);
  health.ResetAllTick();

  static constexpr const wchar_t* kHealthSourceNames[] = {
    L"cpu", L"ram", L"gpu", L"network", L"disk", L"thermal", L"process"};
  for (const wchar_t* sourceName : kHealthSourceNames) {
    const CollectorState currentState = health.GetSource(sourceName).state;
    const auto previousStateIt = lastCollectorStates_.find(sourceName);
    if (previousStateIt != lastCollectorStates_.end() &&
        previousStateIt->second != currentState) {
      telemetryBridge_.OnCollectorStateChange(sourceName,
        CollectorStateName(currentState), monotonicNs);
    }
    lastCollectorStates_[sourceName] = currentState;
  }

  if (!state_.session.initialized) {
    PushLog(L"SYSTEM", L"SUCCESS", L"Collector synchronized with native render surface.", ColorRole::Success);
    PushLog(L"KERNEL", L"INFO", L"Kernel counters and thermal matrix are online.", ColorRole::Kernel);
    state_.session.initialized = true;
  }

  // --- Compute risk and accumulate into window ---
  const double ramPct = ComputeRamPct(snapshot);
  const double currentRisk = ComputeRiskScore(snapshot, hadPrevious ? &previous : nullptr);
  state_.scramState.riskScore = static_cast<int>(currentRisk + 0.5);
  state_.scramState.smoothedRisk = state_.scramState.smoothedRisk * 0.7 + currentRisk * 0.3;

  auto& win = state_.metricsWindow;
  if (win.sampleCount == 0) {
    win.windowStartNs = monotonicNs;
  }
  win.Accumulate(snapshot, ramPct, currentRisk);

  // --- Process lifecycle: only detect AFTER first snapshot ---
  ChangeSet processChanges;
  if (snapshot.processSampleValid) {
    state_.processDetector.Detect(snapshot, hadPrevious ? &previous : nullptr,
      snapshot.collectedAtMonotonicNs, processChanges);
  }
  telemetryBridge_.OnChangeSet(processChanges, monotonicNs);
  if (hadPrevious) {
    for (const auto& evt : processChanges.events) {
      if (evt.kind == ChangeEvent::Kind::Created) {
        win.processesCreated++;
        std::wstring detail = L"pid=" + std::to_wstring(evt.entity.idLow);
        const ProcessInfo* found = nullptr;
        for (const auto& p : snapshot.processes) {
          if (p.pid == evt.entity.idLow) { found = &p; break; }
        }
        if (found) {
          detail += L" " + found->name
            + L" cpu=" + std::to_wstring(static_cast<int>(found->cpuPct)) + L"%"
            + L" ram=" + std::to_wstring(found->ramBytes / 1048576) + L"MB";
          if (found->cpuPct > 50.0) {
            state_.ueoCorrelator.AddSignal({L"process_created", found->name, found->cpuPct, monotonicNs});
          }
        }
        PushLog(L"PROCESS", L"INFO", detail, ColorRole::Success,
          L"process", L"lifecycle", L"event=process_created");
      } else if (evt.kind == ChangeEvent::Kind::Terminated) {
        win.processesTerminated++;
        PushLog(L"PROCESS", L"WARNING",
          L"pid=" + std::to_wstring(evt.entity.idLow) + L" exited",
          ColorRole::Warning, L"process", L"lifecycle", L"event=process_terminated");
      }
    }
  }

  // --- Thermal alerts (immediate, crossing threshold) ---
  if (snapshot.thermalSampled && snapshot.cpuCoreTempC > 85.0 && (!hadPrevious || previous.cpuCoreTempC <= 85.0)) {
    state_.ueoCorrelator.AddSignal({L"thermal", L"CPU " + std::to_wstring(static_cast<int>(snapshot.cpuCoreTempC)) + L"C", snapshot.cpuCoreTempC, monotonicNs});
    PushLog(L"THERMAL", L"WARNING",
      L"CPU temp " + std::to_wstring(static_cast<int>(snapshot.cpuCoreTempC)) + L"C",
      ColorRole::Warning, L"thermal", L"cpu", L"event=thermal_cpu_high");
  }
  if (snapshot.thermalSampled && snapshot.cpuCoreTempC > 95.0 && (!hadPrevious || previous.cpuCoreTempC <= 95.0)) {
    state_.ueoCorrelator.AddSignal({L"thermal", L"CPU CRITICAL " + std::to_wstring(static_cast<int>(snapshot.cpuCoreTempC)) + L"C", snapshot.cpuCoreTempC, monotonicNs});
    PushLog(L"THERMAL", L"CRITICAL",
      L"CPU CRITICAL " + std::to_wstring(static_cast<int>(snapshot.cpuCoreTempC)) + L"C",
      ColorRole::Fatal, L"thermal", L"cpu", L"event=thermal_cpu_critical");
  }
  if (snapshot.thermalSampled && snapshot.gpuPctValid == 1 && snapshot.gpuTempC > 85.0 && (!hadPrevious || previous.gpuTempC <= 85.0)) {
    PushLog(L"THERMAL", L"WARNING",
      L"GPU temp " + std::to_wstring(static_cast<int>(snapshot.gpuTempC)) + L"C",
      ColorRole::Warning, L"thermal", L"gpu", L"event=thermal_gpu_high");
  }

  // --- Window evaluation: every 5 seconds ---
  constexpr std::uint64_t kWindowNs = 5000000000ULL;
  if (hadPrevious && win.IsWindowComplete(monotonicNs, kWindowNs)) {
    const int n = win.sampleCount;
    const double avgCpu = win.cpuSum / n;
    const double avgRamPct = win.ramPctSum / n;
    const double avgRisk = win.riskSum / n;
    const double avgNetDown = win.netDownSum / n;
    const int avgProc = win.processCountSum / n;

    state_.scramState.smoothedRisk = state_.scramState.smoothedRisk * 0.7 + avgRisk * 0.3;
    const double effectiveRisk = state_.scramState.smoothedRisk;
    int rawSeverity = effectiveRisk >= 70 ? 3 : effectiveRisk >= 50 ? 2 : effectiveRisk >= 30 ? 1 : 0;

    if (rawSeverity == 3) {
      state_.scramState.errorHold++;
    } else {
      state_.scramState.errorHold = 0;
    }
    if (state_.scramState.errorHold >= 3 && rawSeverity >= 2) {
      rawSeverity = 3;
    }

    if (rawSeverity > state_.scramState.currentSeverity) {
      state_.scramState.currentSeverity = rawSeverity;
      state_.scramState.severityHold = 0;
    } else if (rawSeverity < state_.scramState.currentSeverity) {
      state_.scramState.severityHold++;
      if (state_.scramState.severityHold < 3) {
        rawSeverity = state_.scramState.currentSeverity;
      } else {
        state_.scramState.currentSeverity = rawSeverity;
        state_.scramState.severityHold = 0;
      }
    } else {
      state_.scramState.severityHold = 0;
    }

    // Correlation: start/end incidents
    auto& inc = state_.incidentTracker;
    if (state_.scramState.currentSeverity >= 1 && !inc.IsActive()) {
      inc.BeginIncident(monotonicNs, state_.scramState.currentSeverity);
    } else if (state_.scramState.currentSeverity == 0 && inc.IsActive()) {
      inc.EndIncident();
    }
    const std::wstring corrMeta = inc.IsActive()
      ? L"corr=" + inc.CurrentId() + L" "
      : L"";

    // SCRAM report on severity change
    const bool severityChanged = state_.scramState.currentSeverity != state_.scramState.prevLoggedSeverity;
    const bool cooldownExpired = (monotonicNs - state_.scramState.lastScramLogNs) >= 30000000000ULL;
    if (severityChanged && cooldownExpired) {
      state_.scramState.prevLoggedSeverity = state_.scramState.currentSeverity;
      state_.scramState.lastScramLogNs = monotonicNs;
      const ColorRole color = state_.scramState.currentSeverity == 3 ? ColorRole::CriticalScram
                        : state_.scramState.currentSeverity == 2 ? ColorRole::Error
                        : state_.scramState.currentSeverity == 1 ? ColorRole::Warning
                        : ColorRole::Scram;
      const std::wstring sevText = state_.scramState.currentSeverity == 3 ? L"CRITICAL"
                         : state_.scramState.currentSeverity == 2 ? L"ERROR"
                         : state_.scramState.currentSeverity == 1 ? L"WARNING"
                         : L"INFO";

      std::wstring topProc;
      if (!snapshot.processes.empty()) {
        const ProcessInfo* topPtr = nullptr;
        for (const auto& p : snapshot.processes) {
          if (p.pid <= 0) continue;
          if (topPtr == nullptr || p.cpuPct > topPtr->cpuPct) topPtr = &p;
        }
        if (topPtr && topPtr->cpuPct >= 10.0) {
          topProc = L" " + topPtr->name + L" cpu=" + std::to_wstring(static_cast<int>(topPtr->cpuPct)) + L"%";
        }
      }

      std::wstring msg;
      msg += L"risk=" + std::to_wstring(static_cast<int>(avgRisk + 0.5))
        + L" cpu=" + std::to_wstring(static_cast<int>(avgCpu)) + L"%"
        + L" ram=" + std::to_wstring(static_cast<int>(avgRamPct)) + L"%"
        + topProc;
      PushLog(L"SCRAM", sevText, msg, color, L"scram", L"risk",
        corrMeta + L"event=scram_risk_report",
        rawSeverity >= 2 ? EventType::Anomaly : EventType::Warning);
      telemetryBridge_.OnScramFinding(msg, corrMeta + sevText,
        static_cast<int>(effectiveRisk + 0.5), monotonicNs);
      pipeline_.RecordScramEvent(scramResult_, monotonicNs / 1000000ULL);
    }

    // Resource spike: window-over-window comparison
    static double lastWindowAvgCpu = -1.0;
    if (lastWindowAvgCpu >= 0.0) {
      const double cpuDelta = avgCpu - lastWindowAvgCpu;
      const int procDelta = snapshot.processCount - avgProc;
      if (cpuDelta > 20.0 || procDelta > 20) {
        state_.ueoCorrelator.AddSignal({L"cpu_spike", L"delta=" + std::to_wstring(static_cast<int>(cpuDelta)), avgCpu, monotonicNs});
        std::wstring msg;
        msg += L"cpu=" + std::to_wstring(static_cast<int>(avgCpu)) + L"%"
          + L"(+" + std::to_wstring(static_cast<int>(cpuDelta)) + L")"
          + L" ram=" + std::to_wstring(static_cast<int>(avgRamPct)) + L"%"
          + L" proc=" + std::to_wstring(avgProc);
        PushLog(L"RESOURCE", L"WARNING", msg, ColorRole::Warning,
          L"resource", L"spike", corrMeta + L"event=resource_spike");
      }
    }
    lastWindowAvgCpu = avgCpu;

    // Network: only if high throughput sustained in window
    if (avgNetDown > 10485760.0) {
      state_.ueoCorrelator.AddSignal({L"network_spike", L"down=" + std::to_wstring(static_cast<int>(avgNetDown / 1048576)) + L"MB/s", avgNetDown / 1048576.0, monotonicNs});
      PushLog(L"NETWORK", L"INFO",
        L"Avg download: " + std::to_wstring(static_cast<int>(avgNetDown / 1048576)) + L"MB/s",
        ColorRole::Network, L"network", L"throughput", corrMeta + L"event=network_throughput");
    }

    // Reset window
    win.Reset(monotonicNs);
  }

  // --- UEO flush: emit correlated incidents ---
  if (state_.ueoCorrelator.ShouldFlush(monotonicNs)) {
    auto incident = state_.ueoCorrelator.Flush(monotonicNs, state_.nextUeoIncidentId++);
    if (incident.severity >= 1 && !incident.signals.empty()) {
      const ColorRole color = incident.severity >= 2 ? ColorRole::Error : ColorRole::Warning;
      const std::wstring sev = incident.severity >= 2 ? L"ERROR" : L"WARNING";
      std::wstring signalTypes;
      for (size_t i = 0; i < incident.signals.size(); ++i) {
        if (i > 0) signalTypes += L"+";
        signalTypes += incident.signals[i].type;
      }
      std::wstring msg = incident.summary
        + L" [" + signalTypes + L"]"
        + L" signals=" + std::to_wstring(static_cast<int>(incident.signals.size()));
      PushLog(L"UEO", sev, msg, color, L"ueo", L"correlate",
        L"corr=" + incident.correlationId + L" root=" + incident.rootCause + L" event=ueo_incident");
    }
  }

  state_.snapshot = std::move(snapshot);
}
