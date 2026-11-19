#include "KernelSelfTest.hpp"
#include "KernelDiagnostics.hpp"
#include <cstring>
#include <functional>
#include <cstddef>
#include <chrono>
#include <cstdio>
#include <exception>
#include <string>

// Common struct types matching test file definitions (global scope)
struct KTestEntry { const char* name; void (*func)(); };
struct KBoolTestEntry { const char* name; bool (*func)(); };

// Pattern A: void test_* with gPassed/gFailed (C++ linkage)
extern const KTestEntry* GetKTests_EventCore();
extern std::size_t GetKTestCount_EventCore();
extern int GetFailedCount_EventCoreTests();

extern const KTestEntry* GetKTests_EventBus();
extern std::size_t GetKTestCount_EventBus();
extern int GetFailedCount_EventBusTests();

extern const KTestEntry* GetKTests_Validation();
extern std::size_t GetKTestCount_Validation();
extern int GetFailedCount_ValidationTests();

extern const KTestEntry* GetKTests_Collector();
extern std::size_t GetKTestCount_Collector();
extern int GetFailedCount_CollectorTests();

extern const KTestEntry* GetKTests_CollectorConfig();
extern std::size_t GetKTestCount_CollectorConfig();
extern int GetFailedCount_CollectorConfigTests();

extern const KTestEntry* GetKTests_Filesystem();
extern std::size_t GetKTestCount_Filesystem();
extern int GetFailedCount_FilesystemTests();

extern const KTestEntry* GetKTests_FilesystemScope();
extern std::size_t GetKTestCount_FilesystemScope();
extern int GetFailedCount_FilesystemScopeTests();

extern const KTestEntry* GetKTests_ProcessCollector();
extern std::size_t GetKTestCount_ProcessCollector();
extern int GetFailedCount_ProcessCollectorTests();

extern const KTestEntry* GetKTests_UserSessionCollector();
extern std::size_t GetKTestCount_UserSessionCollector();
extern int GetFailedCount_UserSessionCollectorTests();

extern const KTestEntry* GetKTests_ScriptCollector();
extern std::size_t GetKTestCount_ScriptCollector();
extern int GetFailedCount_ScriptCollectorTests();

extern const KTestEntry* GetKTests_DeviceCollector();
extern std::size_t GetKTestCount_DeviceCollector();
extern int GetFailedCount_DeviceCollectorTests();

extern const KTestEntry* GetKTests_StorageCollector();
extern std::size_t GetKTestCount_StorageCollector();
extern int GetFailedCount_StorageCollectorTests();

extern const KTestEntry* GetKTests_NetworkCollector();
extern std::size_t GetKTestCount_NetworkCollector();
extern int GetFailedCount_NetworkCollectorTests();

extern const KTestEntry* GetKTests_Universal();
extern std::size_t GetKTestCount_Universal();
extern int GetFailedCount_UniversalTests();

// Pattern B: bool test_* (C++ linkage)
extern const KBoolTestEntry* GetKBoolTests_SensorCollector();
extern std::size_t GetKBoolTestCount_SensorCollector();

extern const KBoolTestEntry* GetKBoolTests_SnapshotEngine();
extern std::size_t GetKBoolTestCount_SnapshotEngine();

extern const KBoolTestEntry* GetKBoolTests_Health();
extern std::size_t GetKBoolTestCount_Health();

extern const KBoolTestEntry* GetKBoolTests_Phases23_26();
extern std::size_t GetKBoolTestCount_Phases23_26();

extern const KBoolTestEntry* GetKBoolTests_Phases27_29();
extern std::size_t GetKBoolTestCount_Phases27_29();

extern const KBoolTestEntry* GetKBoolTests_Phases30_33();
extern std::size_t GetKBoolTestCount_Phases30_33();

extern const KBoolTestEntry* GetKBoolTests_Phases34_39();
extern std::size_t GetKBoolTestCount_Phases34_39();

extern const KBoolTestEntry* GetKBoolTests_Phases40_44();
extern std::size_t GetKBoolTestCount_Phases40_44();

extern const KBoolTestEntry* GetKBoolTests_Phases45_49();
extern std::size_t GetKBoolTestCount_Phases45_49();

extern const KBoolTestEntry* GetKBoolTests_ServiceCollector();
extern std::size_t GetKBoolTestCount_ServiceCollector();

extern const KBoolTestEntry* GetKBoolTests_DriverCollector();
extern std::size_t GetKBoolTestCount_DriverCollector();

extern const KBoolTestEntry* GetKBoolTests_ConfigCollector();
extern std::size_t GetKBoolTestCount_ConfigCollector();

namespace monix {
namespace kernel {

static bool RunVoidTest(void (*fn)(), int (*getFailureCount)()) {
  if (!fn || !getFailureCount) return false;
  const int failuresBefore = getFailureCount();
  fn();
  return getFailureCount() == failuresBefore;
}

static bool RunBoolTest(bool (*fn)()) {
  return fn();
}

static bool IsSlowTest(const char* name) {
  if (!name) return false;
  if (strstr(name, "Perf")) return true;
  if (strstr(name, "Concurrency")) return true;
  if (strstr(name, "Stress")) return true;
  if (strstr(name, "Storm")) return true;
  if (strstr(name, "Accept")) return true;
  if (strstr(name, "1M")) return true;
  for (const char* p = name; *p; ++p) {
    if (*p >= '1' && *p <= '9') {
      const char* q = p + 1;
      while (*q >= '0' && *q <= '9') ++q;
      if ((*q == 'K' || *q == 'k') && (q[1] == ' ' || q[1] == '\0' || q[1] == ')' || q[1] == ',')) return true;
    }
  }
  return false;
}

KernelSelfTest& KernelSelfTest::Instance() {
  static KernelSelfTest i;
  return i;
}

std::size_t KernelSelfTest::TotalTests() const {
  std::size_t t = 0;
  for (auto& g : groups_) t += g.tests.size();
  return t;
}

void KernelSelfTest::RegisterGroups(bool includeSlowTests) {
  groups_.clear();

  // --- EVENT CORE ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_EventCore();
    std::size_t count = GetKTestCount_EventCore();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_EventCoreTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"EVENT CORE", std::move(tests)});
  }
  // --- EVENT BUS ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_EventBus();
    std::size_t count = GetKTestCount_EventBus();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_EventBusTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"EVENT BUS", std::move(tests)});
  }
  // --- UNIVERSAL ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_Universal();
    std::size_t count = GetKTestCount_Universal();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_UniversalTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"UNIVERSAL", std::move(tests)});
  }
  // --- VALIDATION ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_Validation();
    std::size_t count = GetKTestCount_Validation();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_ValidationTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"VALIDATION", std::move(tests)});
  }
  // --- COLLECTOR BASE ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_Collector();
    std::size_t count = GetKTestCount_Collector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_CollectorTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"COLLECTOR BASE", std::move(tests)});
  }
  // --- COLLECTOR CONFIG ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_CollectorConfig();
    std::size_t count = GetKTestCount_CollectorConfig();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_CollectorConfigTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"COLLECTOR CONFIG", std::move(tests)});
  }
  // --- FILESYSTEM ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_Filesystem();
    std::size_t count = GetKTestCount_Filesystem();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Storage, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_FilesystemTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"FILESYSTEM", std::move(tests)});
  }
  // --- FILESCOPE ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_FilesystemScope();
    std::size_t count = GetKTestCount_FilesystemScope();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Storage, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_FilesystemScopeTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"FILESCOPE", std::move(tests)});
  }
  // --- PROCESS ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_ProcessCollector();
    std::size_t count = GetKTestCount_ProcessCollector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Process, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_ProcessCollectorTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"PROCESS", std::move(tests)});
  }
  // --- USER SESSION ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_UserSessionCollector();
    std::size_t count = GetKTestCount_UserSessionCollector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Security, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_UserSessionCollectorTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"USER SESSION", std::move(tests)});
  }
  // --- SCRIPT ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_ScriptCollector();
    std::size_t count = GetKTestCount_ScriptCollector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Process, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_ScriptCollectorTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"SCRIPT", std::move(tests)});
  }
  // --- DEVICE ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_DeviceCollector();
    std::size_t count = GetKTestCount_DeviceCollector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Devices, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_DeviceCollectorTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"DEVICE", std::move(tests)});
  }
  // --- STORAGE ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_StorageCollector();
    std::size_t count = GetKTestCount_StorageCollector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Storage, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_StorageCollectorTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"STORAGE", std::move(tests)});
  }
  // --- NETWORK ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKTests_NetworkCollector();
    std::size_t count = GetKTestCount_NetworkCollector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      void (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Network, false, [fn, nm]() -> TestResult { bool ok = RunVoidTest(fn, GetFailedCount_NetworkCollectorTests); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"NETWORK", std::move(tests)});
  }
  // --- SENSOR ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_SensorCollector();
    std::size_t count = GetKBoolTestCount_SensorCollector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Sensors, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"SENSOR", std::move(tests)});
  }
  // --- SNAPSHOT ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_SnapshotEngine();
    std::size_t count = GetKBoolTestCount_SnapshotEngine();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"SNAPSHOT", std::move(tests)});
  }
  // --- HEALTH ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_Health();
    std::size_t count = GetKBoolTestCount_Health();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Error, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"HEALTH", std::move(tests)});
  }
  // --- CIRCUIT/CORR ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_Phases23_26();
    std::size_t count = GetKBoolTestCount_Phases23_26();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"CIRCUIT/CORR", std::move(tests)});
  }
  // --- STORM/QUAR ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_Phases27_29();
    std::size_t count = GetKBoolTestCount_Phases27_29();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"STORM/QUAR", std::move(tests)});
  }
  // --- CAMERA/TRUST ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_Phases30_33();
    std::size_t count = GetKBoolTestCount_Phases30_33();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Devices, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"CAMERA/TRUST", std::move(tests)});
  }
  // --- STORAGE/RET ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_Phases34_39();
    std::size_t count = GetKBoolTestCount_Phases34_39();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Storage, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"STORAGE/RET", std::move(tests)});
  }
  // --- RULE/CONTEXT ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_Phases40_44();
    std::size_t count = GetKBoolTestCount_Phases40_44();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"RULE/CONTEXT", std::move(tests)});
  }
  // --- FAIL/PLAT/SEC ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_Phases45_49();
    std::size_t count = GetKBoolTestCount_Phases45_49();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"FAIL/PLAT/SEC", std::move(tests)});
  }
  // --- SERVICE ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_ServiceCollector();
    std::size_t count = GetKBoolTestCount_ServiceCollector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Kernel, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"SERVICE", std::move(tests)});
  }
  // --- DRIVER ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_DriverCollector();
    std::size_t count = GetKBoolTestCount_DriverCollector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Devices, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"DRIVER", std::move(tests)});
  }
  // --- CONFIG COLLECTOR ---
  {
    std::vector<DiagnosticTest> tests;
    auto* entries = GetKBoolTests_ConfigCollector();
    std::size_t count = GetKBoolTestCount_ConfigCollector();
    for (std::size_t i = 0; i < count; ++i) {
      const char* nm = entries[i].name;
      if (!includeSlowTests && IsSlowTest(nm)) continue;
      bool (*fn)() = entries[i].func;
      tests.push_back({nm, EventSubsystem::Configuration, false, [fn, nm]() -> TestResult { bool ok = RunBoolTest(fn); return {nm, ok ? TestSeverity::Pass : TestSeverity::Fail, ok ? "ok" : "FAIL"}; }});
    }
    groups_.push_back({"CONFIG COLLECTOR", std::move(tests)});
  }
}

int KernelSelfTest::RunAllTests(bool includeSlowTests) {
  using Clock = std::chrono::steady_clock;
  const auto runStarted = Clock::now();
  RegisterGroups(true);
  const std::vector<DiagnosticGroup> fullGroups = groups_;
  if (!includeSlowTests) RegisterGroups(false);

  std::size_t total = 0;
  std::size_t passed = 0;
  std::size_t failed = 0;
  std::size_t skipped = 0;
  std::size_t blocked = 0;
  std::size_t errors = 0;

  auto cleanField = [](const char* value) {
    std::string result = value ? value : "";
    for (char& c : result) {
      if (c == '|' || c == '\r' || c == '\n') c = ' ';
    }
    return result;
  };

  if (!includeSlowTests) {
    for (const auto& fullGroup : fullGroups) {
      for (const auto& fullTest : fullGroup.tests) {
        bool scheduled = false;
        for (const auto& activeGroup : groups_) {
          if (std::string(activeGroup.title) != fullGroup.title) continue;
          for (const auto& activeTest : activeGroup.tests) {
            if (std::string(activeTest.name) == fullTest.name) {
              scheduled = true;
              break;
            }
          }
          break;
        }
        if (!scheduled) {
          ++total;
          ++skipped;
          const std::string id = cleanField(fullGroup.title) + "/" + cleanField(fullTest.name);
          std::printf("MONIX_QA_CASE|KernelSelfTest/%s|SKIPPED|0|Filtered by Quick profile; run --test-core-extended\n",
            id.c_str());
        }
      }
    }
  }

  for (const auto& group : groups_) {
    for (const auto& test : group.tests) {
      ++total;
      const auto testStarted = Clock::now();
      TestSeverity severity = TestSeverity::Fatal;
      std::string detail;

      if (!test.runner) {
        ++blocked;
        detail = "No executable runner is registered";
        const auto elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
          Clock::now() - testStarted).count();
        const std::string id = cleanField(group.title) + "/" + cleanField(test.name);
        std::printf("MONIX_QA_CASE|KernelSelfTest/%s|BLOCKED|%lld|%s\n",
          id.c_str(), static_cast<long long>(elapsedUs), cleanField(detail.c_str()).c_str());
        continue;
      }

      try {
        const TestResult result = test.runner();
        severity = result.severity;
        detail = result.detail ? result.detail : "";
      } catch (const std::exception& exception) {
        ++errors;
        detail = exception.what();
        const auto elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
          Clock::now() - testStarted).count();
        const std::string id = cleanField(group.title) + "/" + cleanField(test.name);
        const std::string safeDetail = cleanField(detail.c_str());
        std::printf("MONIX_QA_CASE|KernelSelfTest/%s|ERROR|%lld|%s\n",
          id.c_str(), static_cast<long long>(elapsedUs), safeDetail.c_str());
        continue;
      } catch (...) {
        ++errors;
        detail = "Unknown exception escaped the test runner";
        const auto elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
          Clock::now() - testStarted).count();
        const std::string id = cleanField(group.title) + "/" + cleanField(test.name);
        const std::string safeDetail = cleanField(detail.c_str());
        std::printf("MONIX_QA_CASE|KernelSelfTest/%s|ERROR|%lld|%s\n",
          id.c_str(), static_cast<long long>(elapsedUs), safeDetail.c_str());
        continue;
      }

      const char* status = "ERROR";
      switch (severity) {
        case TestSeverity::Pass:
          status = "PASS";
          ++passed;
          break;
        case TestSeverity::Fail:
        case TestSeverity::Fatal:
          status = "FAIL";
          ++failed;
          break;
        case TestSeverity::Skipped:
          status = "SKIPPED";
          ++skipped;
          break;
        case TestSeverity::Warning:
        default:
          status = "ERROR";
          ++errors;
          if (detail.empty()) detail = "Non-conclusive warning severity";
          break;
      }

      const auto elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
        Clock::now() - testStarted).count();
      const std::string id = cleanField(group.title) + "/" + cleanField(test.name);
      const std::string safeDetail = cleanField(detail.c_str());
      std::printf("MONIX_QA_CASE|KernelSelfTest/%s|%s|%lld|%s\n",
        id.c_str(), status, static_cast<long long>(elapsedUs), safeDetail.c_str());
    }
  }

  const auto runElapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
    Clock::now() - runStarted).count();
  std::printf("MONIX_QA_SUMMARY|%zu|%zu|%zu|%zu|%zu|%zu|%lld\n",
    total, passed, failed, skipped, blocked, errors, static_cast<long long>(runElapsedUs));
  std::fflush(stdout);
  return (failed == 0 && blocked == 0 && errors == 0) ? 0 : 1;
}

int RunKernelSelfTests(bool includeSlowTests) {
  return KernelSelfTest::Instance().RunAllTests(includeSlowTests);
}

} // namespace kernel
} // namespace monix
