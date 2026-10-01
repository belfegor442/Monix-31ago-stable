  int pid = 0;
  int parentPid = 0;
  int sessionId = 0;
  double cpuPct = 0.0;
  std::uint64_t ramBytes = 0;
  double gpuPct = 0.0;
  std::uint64_t createTime100ns = 0;
  std::wstring status;
  std::wstring priority;
  std::wstring processGuid;
};

struct NetworkFlow {
  std::wstring name;
  int activeConnections = 0;
  std::wstring remote;
  std::wstring state;
};

struct Snapshot {
  std::uint64_t snapshotId = 0;
  std::uint64_t collectedAtMonotonicNs = 0;
  std::uint64_t collectedAtWallMs = 0;
  std::wstring host = L"UNKNOWN";
  double cpuPct = 0.0;
  double kernelTimePct = 0.0;
  double userTimePct = 0.0;
  std::uint64_t ramUsedBytes = 0;
  std::uint64_t ramTotalBytes = 0;
  double gpuPct = 0.0;
  int gpuPctValid = 0;
  std::wstring gpuPctState = L"UNKNOWN";
  std::wstring thermalState = L"UNKNOWN";
  // True only when the thermal collector actually ran for this snapshot.
  // Thermal data is intentionally sampled less often than CPU/RAM.
  bool thermalSampled = false;
  // Validity markers describe whether the corresponding collector produced a real sample.
  bool cpuSampleValid = false;
  bool ramSampleValid = false;
  bool diskSampleValid = false;
  bool networkSampleValid = false;
  bool processSampleValid = false;
  std::wstring selfMemoryState = L"UNKNOWN";
  std::uint64_t diskReadBytesPerSec = 0;
  std::uint64_t diskWriteBytesPerSec = 0;
  std::uint64_t netUpBytesPerSec = 0;
  std::uint64_t netDownBytesPerSec = 0;
  int inboundConnections = 0;
  int outboundConnections = 0;
  int dnsPseudo = 0;
  int latencyMs = -1;
  std::wstring latencySource = L"unavailable";