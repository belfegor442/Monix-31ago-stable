      : 0ULL;
  }
  g_phase = "POLL:SNAP_CREATED";
  internal::HeapOk("SNAP_CREATED");

  wchar_t hostBuffer[MAX_COMPUTERNAME_LENGTH + 1] {};
  DWORD hostSize = static_cast<DWORD>(std::size(hostBuffer));
  if (GetComputerNameW(hostBuffer, &hostSize)) {
    snapshot.host = hostBuffer;
  }
  g_phase = "POLL:HOST_DONE";
  internal::HeapOk("HOST_DONE");

  LARGE_INTEGER nowQpc {};
  QueryPerformanceCounter(&nowQpc);
  double elapsedSeconds = 0.0;
  if (lastNativeSampleQpc_.QuadPart > 0 && qpcFrequency_.QuadPart > 0) {
    elapsedSeconds = static_cast<double>(nowQpc.QuadPart - lastNativeSampleQpc_.QuadPart) / static_cast<double>(qpcFrequency_.QuadPart);
  }
  if (elapsedSeconds <= 0.0) {
    elapsedSeconds = 0.10;
  }

  // These collectors run every polling tick. Clear validity first because the
  // Snapshot starts as a copy of the previous sample.
  snapshot.cpuSampleValid = false;
  snapshot.ramSampleValid = false;
  snapshot.diskSampleValid = false;
  snapshot.networkSampleValid = false;
  snapshot.processSampleValid = false;

  RamInfo ramInfo;
  hw_read_ram(&ramInfo);
  snapshot.ramTotalBytes = ramInfo.totalBytes;
  snapshot.ramUsedBytes = ramInfo.usedBytes;
  snapshot.ramSampleValid = snapshot.ramTotalBytes > 0 && snapshot.ramUsedBytes <= snapshot.ramTotalBytes;
  g_phase = "POLL:RAM_DONE";
  internal::HeapOk("RAM_DONE");

  PERFORMANCE_INFORMATION performance {};
  performance.cb = sizeof(performance);
  GetPerformanceInfo(&performance, sizeof(performance));
  snapshot.handleCount = static_cast<int>(performance.HandleCount);
  snapshot.processCount = static_cast<int>(performance.ProcessCount);
  snapshot.threadCount = static_cast<int>(performance.ThreadCount);
  g_phase = "POLL:PERF_DONE";
  internal::HeapOk("PERF_DONE");

  {
    PROCESS_MEMORY_COUNTERS_EX selfPmc {};
    selfPmc.cb = sizeof(selfPmc);
    if (GetProcessMemoryInfo(GetCurrentProcess(),
        reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&selfPmc), sizeof(selfPmc))) {
      snapshot.selfWorkingSetBytes = selfPmc.WorkingSetSize;
      snapshot.selfPrivateBytes = selfPmc.PrivateUsage;
      snapshot.selfPeakWorkingSetBytes = selfPmc.PeakWorkingSetSize;
      snapshot.selfMemoryValid = 1;
      snapshot.selfMemoryState = L"AVAILABLE";
    } else {
      snapshot.selfMemoryValid = -1;
      snapshot.selfMemoryState = L"UNAVAILABLE";
    }
  }
  g_phase = "POLL:SELF_MEM_DONE";
  internal::HeapOk("SELF_MEM_DONE");

  MemoryInfo memInfo;
  hw_read_memory_info(&memInfo);
  snapshot.ramAvailBytes = memInfo.availablePhysicalBytes;
  g_phase = "POLL:MEM_DONE";
  internal::HeapOk("MEM_DONE");

  CpuTimes cpuTimes;
  hw_read_cpu_times(&cpuTimes);
  snapshot.cpuSampleValid = (cpuTimes.userTime + cpuTimes.kernelTime) > 0;
  g_phase = "POLL:CPUTIMES_DONE";