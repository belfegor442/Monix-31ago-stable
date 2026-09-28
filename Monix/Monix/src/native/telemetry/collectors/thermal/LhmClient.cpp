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
