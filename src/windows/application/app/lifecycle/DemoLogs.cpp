#include "../../MonixApp.hpp"

#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <string>

using namespace monix;

void MonixApp::SpawnDemoLogs() {
  if (!state_.loggedIn) {
    SetToast(L"Access denied — authentication required");
    return;
  }

  if (state_.logState.demoMode) {
    state_.logState.demoMode = false;
    state_.logState.selectedEventId = 0;
    state_.logState.selectedEventIds.clear();
    state_.logState.scroll = 0;
    SetToast(L"DEMO closed — showing real session events");
    return;
  }

  struct DemoEntry {
    const wchar_t* domain;
    const wchar_t* severity;
    const wchar_t* module;
    const wchar_t* message;
    const wchar_t* metadata;
  };
  static constexpr std::array<DemoEntry, 24> sample {{
    { L"PROCESS", L"INFO", L"ProcessCollector", L"Discord.exe process created.", L"pid=8420; parent=explorer.exe" },
    { L"PROCESS", L"NOTICE", L"ProcessCollector", L"Process inventory snapshot completed.", L"records=184" },
    { L"CPU", L"INFO", L"HardwareCollector", L"CPU utilization sample received.", L"usage=37.4%; frequency=4.20GHz" },
    { L"CPU", L"WARNING", L"ThermalMonitor", L"CPU package temperature crossed the configured warning threshold.", L"temperature=86.2C; threshold=85C" },
    { L"RAM", L"INFO", L"MemoryCollector", L"Physical memory sample received.", L"used=11.8GB; total=32GB" },
    { L"RAM", L"ERROR", L"MemoryCollector", L"Memory counter query returned an invalid status.", L"provider=Win32_OperatingSystem; status=unavailable" },
    { L"GPU", L"DEBUG", L"GpuCollector", L"GPU utilization counter refreshed.", L"adapter=0; utilization=42%" },
    { L"GPU", L"CRITICAL", L"GpuMonitor", L"GPU telemetry provider reported a device reset.", L"status=DEVICE_REMOVED; synthetic=true" },
    { L"DISK", L"INFO", L"StorageCollector", L"Disk throughput sample received.", L"read=128MB/s; write=34MB/s" },
    { L"DISK", L"WARNING", L"StorageCollector", L"Volume free space is below the configured threshold.", L"volume=C:; free=8%; threshold=10%" },
    { L"NETWORK", L"INFO", L"NetworkCollector", L"Network interface sample received.", L"adapter=Ethernet; rx=42MB/s; tx=8MB/s" },
    { L"NETWORK", L"NOTICE", L"NetworkCollector", L"Interface link state remains connected.", L"speed=2.5Gbps" },
    { L"WINDOWS", L"INFO", L"EventLogReader", L"Windows Application event was received.", L"provider=Application Error; event_id=1000" },
    { L"WINDOWS", L"ERROR", L"EventLogReader", L"Windows event source returned an access error.", L"channel=System; win32_error=5" },
    { L"SERVICE", L"WARNING", L"ServiceCollector", L"A monitored service reported a stopped state.", L"service=Spooler; state=STOPPED" },
    { L"MONIX", L"DEBUG", L"LogManager", L"Log event appended to the current session buffer.", L"store=memory; persistence=disabled" },
    { L"MONIX", L"INFO", L"Renderer", L"LOG view frame completed.", L"render_time=4.1ms" },
    { L"MONIX", L"NOTICE", L"LogManager", L"Current log query returned matching events.", L"query=source:CPU; matches=3" },
    { L"MONIX", L"FATAL", L"DemoHarness", L"Demonstration fatal event. No system failure occurred.", L"synthetic=true; isolated=true" },
    { L"MONIX", L"TRACE", L"DemoHarness", L"Demonstration trace record.", L"synthetic=true; isolated=true" },
    { L"MONIX", L"WARNING", L"DemoHarness", L"Demonstration warning record.", L"synthetic=true; isolated=true" },
    { L"MONIX", L"ERROR", L"DemoHarness", L"Demonstration error record.", L"synthetic=true; isolated=true" },
    { L"MONIX", L"CRITICAL", L"DemoHarness", L"Demonstration critical record.", L"synthetic=true; isolated=true" },
    { L"MONIX", L"INFO", L"DemoHarness", L"Demo dataset generated independently from live telemetry.", L"synthetic=true; live_log_untouched=true" }
  }};

  const ULONGLONG nowTick = GetTickCount64();
  SYSTEMTIME nowSystem {};
  GetLocalTime(&nowSystem);
  FILETIME nowFile {};
  SystemTimeToFileTime(&nowSystem, &nowFile);
  ULARGE_INTEGER baseFile {};
  baseFile.LowPart = nowFile.dwLowDateTime;
  baseFile.HighPart = nowFile.dwHighDateTime;

  std::vector<LogEntry> demo;
  demo.reserve(sample.size());
  for (std::size_t i = 0; i < sample.size(); ++i) {
    const auto& source = sample[i];
    const ULONGLONG ageMs = static_cast<ULONGLONG>(sample.size() - i - 1) * 2200ULL;
    ULARGE_INTEGER eventFile = baseFile;
    const ULONGLONG age100ns = ageMs * 10000ULL;
    if (eventFile.QuadPart > age100ns) eventFile.QuadPart -= age100ns;
    FILETIME eventFt {};
    eventFt.dwLowDateTime = eventFile.LowPart;
    eventFt.dwHighDateTime = eventFile.HighPart;
    SYSTEMTIME eventTime {};
    FileTimeToSystemTime(&eventFt, &eventTime);

    wchar_t timestamp[40] {};
    std::swprintf(timestamp, 40, L"%04u-%02u-%02uT%02u:%02u:%02u.%03u",
      eventTime.wYear, eventTime.wMonth, eventTime.wDay,
      eventTime.wHour, eventTime.wMinute, eventTime.wSecond, eventTime.wMilliseconds);

    LogEntry entry;
    entry.fullTimestamp = timestamp;
    entry.firstFullTimestamp = entry.fullTimestamp;
    entry.time = entry.fullTimestamp.substr(entry.fullTimestamp.find(L'T') + 1);
    entry.firstTime = entry.time;
    entry.domain = source.domain;
    entry.severity = source.severity;
    entry.module = source.module;
    entry.service = L"DEMO";
    entry.message = source.message;
    entry.metadata = std::wstring(source.metadata) + L"; synthetic=true; isolated=true";
    entry.sessionId = L"DEMO";
    entry.eventId = i + 1;
    entry.sequenceId = i + 1;
    entry.createdTickMs = nowTick >= ageMs ? nowTick - ageMs : 0;
    entry.level = ParseLogLevel(entry.severity);
    entry.eventType = EventType::TelemetrySample;
    entry.color = ColorRole::White;
    entry.processId = 0;
    entry.threadId = 0;
    demo.push_back(std::move(entry));
  }

  state_.logState.demoEntries = std::move(demo);
  state_.logState.demoMode = true;
  state_.logState.activeFilter = LogFilter::All;
  state_.logState.searchQuery.clear();
  state_.logState.searchFocused = false;
  state_.logState.scroll = 0;
  state_.logState.pinnedEventIds.clear();
  state_.logState.selectedEventIds.clear();
  if (!state_.logState.demoEntries.empty()) {
    state_.logState.selectedEventId = state_.logState.demoEntries.back().eventId;
    state_.logState.selectedEventIds.push_back(state_.logState.selectedEventId);
  }
  SetToast(L"DEMO mode: synthetic records are isolated from the live LOG");
}
