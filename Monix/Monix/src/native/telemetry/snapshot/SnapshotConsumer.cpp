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
    netSrc.RecordFailure(monotonicNs, L"network collector returned no valid sample");
  }

  auto& diskSrc = health.GetSource(L"disk");
  diskSrc.name = L"disk";
  diskSrc.staleAfterNs = 5000000000ULL;
  if (snapshot.diskSampleValid) {
    diskSrc.RecordSuccess(monotonicNs);
  } else {
    diskSrc.RecordFailure(monotonicNs, L"disk collector returned no valid sample");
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
