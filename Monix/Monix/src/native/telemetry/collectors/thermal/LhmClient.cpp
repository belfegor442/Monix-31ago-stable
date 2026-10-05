#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "LhmClient.hpp"

namespace monix {
namespace {

struct Sample {
  double cpu = -1.0;
  double cpuMax = -1.0;
  double gpu = -1.0;
  double storage = -1.0;
  double board = -1.0;
  double vrm = -1.0;
  double cpuLoad = -1.0, gpuLoad = -1.0;
  double cpuClockMHz = -1.0, gpuClockMHz = -1.0;
  double vramUsedMB = -1.0, vramTotalMB = -1.0, powerW = -1.0;
  double diskReadMBps = -1.0, diskWriteMBps = -1.0;
  double diskReadOps = -1.0, diskWriteOps = -1.0, diskQueue = -1.0;
  double networkRxMBps = -1.0, networkTxMBps = -1.0, networkLoad = -1.0;
  double ramLoad = -1.0, ramUsedMB = -1.0, ramTotalMB = -1.0;
  std::vector<int> fans;
  int sensors = 0;
  ULONGLONG tick = 0;
};

struct Client {
  std::mutex ops;   // ciclo de vida: spawn/limpieza/shutdown
  std::mutex data;  // sample compartido con el hilo lector
  HANDLE process = nullptr;
  HANDLE pipeRead = nullptr;
  std::thread reader;
  bool spawned = false;
  std::atomic<bool> stopping{false};
  ULONGLONG nextAttemptMs = 0;
  Sample sample;
};

// Almacenado en heap sin liberar: evita destructores en la salida del proceso
// mientras el hilo lector podria seguir vivo.
Client& C() {
  static Client* c = new Client();
  return *c;
}

bool ParseNumber(const std::string& line, const char* key, double& out) {
  const std::string k = std::string("\"") + key + "\":";
  const size_t pos = line.find(k);
  if (pos == std::string::npos) return false;
  const char* begin = line.c_str() + static_cast<std::ptrdiff_t>(pos + k.size());
  char* end = nullptr;
  const double v = strtod(begin, &end);
  if (end == begin) return false;
  out = v;
  return true;
}

void ParseFans(const std::string& line, std::vector<int>& fans) {
  fans.clear();
  size_t pos = line.find("\"fans\":[");
  if (pos == std::string::npos) return;
  pos += 8;
  while (pos < line.size()) {
    const char c = line[pos];
    if (c == ' ' || c == ',') {
      pos++;
      continue;
    }
    if (c == ']') break;
    char* end = nullptr;
    const double v = strtod(line.c_str() + static_cast<std::ptrdiff_t>(pos), &end);
    if (end == line.c_str() + static_cast<std::ptrdiff_t>(pos)) break;
    fans.push_back(static_cast<int>(v));
    pos = static_cast<size_t>(end - line.c_str());
  }
}

void HandleLine(const std::string& line) {
  Sample s;
  ParseNumber(line, "cpu", s.cpu);
  ParseNumber(line, "cpuMax", s.cpuMax);
  ParseNumber(line, "gpu", s.gpu);
  ParseNumber(line, "storage", s.storage);
  ParseNumber(line, "board", s.board);
  ParseNumber(line, "vrm", s.vrm);
  ParseNumber(line, "cpuLoad", s.cpuLoad);
  ParseNumber(line, "gpuLoad", s.gpuLoad);
  ParseNumber(line, "cpuClockMHz", s.cpuClockMHz);
  ParseNumber(line, "gpuClockMHz", s.gpuClockMHz);
  ParseNumber(line, "vramUsedMB", s.vramUsedMB);
  ParseNumber(line, "vramTotalMB", s.vramTotalMB);
  ParseNumber(line, "powerW", s.powerW);
  ParseNumber(line, "diskReadMBps", s.diskReadMBps);
  ParseNumber(line, "diskWriteMBps", s.diskWriteMBps);
  ParseNumber(line, "diskReadOps", s.diskReadOps);
  ParseNumber(line, "diskWriteOps", s.diskWriteOps);
  ParseNumber(line, "diskQueue", s.diskQueue);
  ParseNumber(line, "networkRxMBps", s.networkRxMBps);
  ParseNumber(line, "networkTxMBps", s.networkTxMBps);
  ParseNumber(line, "networkLoad", s.networkLoad);
  ParseNumber(line, "ramLoad", s.ramLoad);
  ParseNumber(line, "ramUsedMB", s.ramUsedMB);
  ParseNumber(line, "ramTotalMB", s.ramTotalMB);
  ParseFans(line, s.fans);
  double sensors = 0.0;
  if (ParseNumber(line, "sensors", sensors)) {
    s.sensors = static_cast<int>(sensors);
  }
  s.tick = GetTickCount64();
  std::lock_guard<std::mutex> lk(C().data);
  C().sample = s;
}

void ReaderLoop(HANDLE rd) {
  std::string buf;
  char chunk[1024];
  for (;;) {
    DWORD read = 0;
    if (!ReadFile(rd, chunk, sizeof(chunk), &read, nullptr) || read == 0) break;
    buf.append(chunk, read);
    size_t nl;
    while ((nl = buf.find('\n')) != std::string::npos) {
      std::string line = buf.substr(0, nl);
      buf.erase(0, nl + 1);
      if (!line.empty() && line[line.size() - 1] == '\r') line.resize(line.size() - 1);
      if (!line.empty()) HandleLine(line);
    }
    if (buf.size() > 65536) buf.clear();
  }
}

bool Alive(HANDLE h) {
  return h != nullptr && WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
}

// Caller debe tener ops bloqueado.
void CleanupLocked(Client& c) {
  if (c.reader.joinable()) {
    if (Alive(c.process)) TerminateProcess(c.process, 0);
    c.reader.join();
  }
  if (c.pipeRead) {
    CloseHandle(c.pipeRead);
    c.pipeRead = nullptr;
  }
  if (c.process) {
    CloseHandle(c.process);
    c.process = nullptr;
  }
  c.spawned = false;
}

// Caller debe tener ops bloqueado.
bool SpawnLocked(Client& c) {
  wchar_t exePath[MAX_PATH] {};
  if (!GetModuleFileNameW(nullptr, exePath, MAX_PATH)) return false;
  std::wstring dir(exePath);
  const size_t slash = dir.find_last_of(L"\\/");
  if (slash == std::wstring::npos) return false;
  dir.resize(slash);
  const std::wstring helper = dir + L"\\Monix.Hw.exe";
  const DWORD attrs = GetFileAttributesW(helper.c_str());
  if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) return false;

  SECURITY_ATTRIBUTES sa {};
  sa.nLength = sizeof(sa);
  sa.bInheritHandle = TRUE;
  HANDLE rd = nullptr;
  HANDLE wr = nullptr;
  if (!CreatePipe(&rd, &wr, &sa, 0)) return false;
  SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

  STARTUPINFOW si {};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdOutput = wr;
  si.hStdError = wr;
  si.hStdInput = nullptr;
  PROCESS_INFORMATION pi {};
  std::wstring cmd = L"\"" + helper + L"\" --parent " + std::to_wstring(GetCurrentProcessId());
  const BOOL ok = CreateProcessW(helper.c_str(), cmd.data(), nullptr, nullptr, TRUE,
                                 CREATE_NO_WINDOW, nullptr, dir.c_str(), &si, &pi);
  CloseHandle(wr);
  if (!ok) {
    CloseHandle(rd);
    return false;
  }
  CloseHandle(pi.hThread);
  c.process = pi.hProcess;
  c.pipeRead = rd;
  c.reader = std::thread(ReaderLoop, rd);
  c.spawned = true;
  return true;
}

void EnsureStarted(Client& c) {
  const ULONGLONG now = GetTickCount64();
  std::lock_guard<std::mutex> lk(c.ops);
  if (c.stopping) return;
  if (c.spawned && Alive(c.process)) return;
  if (c.spawned) CleanupLocked(c);
  if (c.nextAttemptMs != 0 && now < c.nextAttemptMs) return;
  if (!SpawnLocked(c)) {
    c.nextAttemptMs = now + 60000;
  }
}

}  // namespace

void LhmApply(Snapshot& snapshot) {
  Client& c = C();
  EnsureStarted(c);
  std::lock_guard<std::mutex> lk(c.data);
  const Sample& s = c.sample;
  if (s.tick == 0 || GetTickCount64() - s.tick > 5000) return;

  const auto valid = [](double v) { return v > 0.0 && v < 150.0; };
  bool any = false;
  if (valid(s.cpu)) {
    snapshot.cpuCoreTempC = s.cpu;
    any = true;
  }
  if (valid(s.cpuMax) && s.cpuMax > snapshot.cpuCoreTempMax) {
    snapshot.cpuCoreTempMax = s.cpuMax;
    any = true;
  }
  if (valid(s.gpu)) {
    snapshot.gpuTempC = s.gpu;
    snapshot.gpuTempEstimated = false;
    any = true;
  }
  if (s.gpuLoad >= 0.0 && s.gpuLoad <= 100.0) { snapshot.gpuPct = s.gpuLoad; snapshot.gpuPctValid = 1; snapshot.gpuPctState = L"AVAILABLE"; any = true; }
  if (s.cpuLoad >= 0.0 && s.cpuLoad <= 100.0) { snapshot.cpuPct = s.cpuLoad; snapshot.cpuSampleValid = true; any = true; }
  if (s.ramTotalMB > 0.0) snapshot.ramTotalBytes = static_cast<std::uint64_t>(s.ramTotalMB * 1048576.0);
  if (s.ramUsedMB >= 0.0) snapshot.ramUsedBytes = static_cast<std::uint64_t>(s.ramUsedMB * 1048576.0);
  if (s.ramLoad >= 0.0 && s.ramLoad <= 100.0) { snapshot.ramSampleValid = true; any = true; }
  if (s.vramTotalMB >= 0.0) { snapshot.gpuVramTotalBytes = static_cast<std::uint64_t>(s.vramTotalMB * 1048576.0); if (s.vramUsedMB >= 0.0) snapshot.gpuVramUsedBytes = static_cast<std::uint64_t>(s.vramUsedMB * 1048576.0); any = true; }
  if (s.powerW >= 0.0) snapshot.gpuPowerWatts = s.powerW;
  if (s.diskReadMBps >= 0.0) snapshot.diskReadBytesPerSec = static_cast<std::uint64_t>(s.diskReadMBps * 1048576.0);
  if (s.diskWriteMBps >= 0.0) snapshot.diskWriteBytesPerSec = static_cast<std::uint64_t>(s.diskWriteMBps * 1048576.0);
  if (s.diskReadOps >= 0.0) snapshot.diskReadIops = static_cast<std::uint64_t>(s.diskReadOps);
  if (s.diskWriteOps >= 0.0) snapshot.diskWriteIops = static_cast<std::uint64_t>(s.diskWriteOps);
  if (s.diskQueue >= 0.0) snapshot.diskQueueLength = s.diskQueue;
  if (s.networkRxMBps >= 0.0) snapshot.netDownBytesPerSec = static_cast<std::uint64_t>(s.networkRxMBps * 1048576.0);
  if (s.networkTxMBps >= 0.0) snapshot.netUpBytesPerSec = static_cast<std::uint64_t>(s.networkTxMBps * 1048576.0);
  if (valid(s.storage)) {
    snapshot.storageTempC = s.storage;
    snapshot.storageTempEstimated = false;
    snapshot.nvmeTempC = s.storage;
    snapshot.nvmeTempValid = 1;
    any = true;
  }
  if (valid(s.board)) {
    snapshot.motherboardTempC = s.board;
    any = true;
  }
  if (valid(s.vrm)) {
    snapshot.vrmTempC = s.vrm;
    any = true;
  }
  if (!s.fans.empty()) {
    snapshot.fanSpeeds = s.fans;
    snapshot.fanCount = static_cast<int>(s.fans.size());
    any = true;
  }
  if (any) {
    snapshot.thermalState = L"AVAILABLE";
    if (s.sensors > snapshot.thermalSensorCount) {
      snapshot.thermalSensorCount = s.sensors;
    }
  }
}

void LhmShutdown() {
  Client& c = C();
  std::lock_guard<std::mutex> lk(c.ops);
  c.stopping = true;
  CleanupLocked(c);
}

}
