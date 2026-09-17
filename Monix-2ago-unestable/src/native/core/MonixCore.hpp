#pragma once
// Stub: MonixCore class definition (no CORE equivalent exists yet)
#include <cstdint>
#include <string>

namespace monix {

struct Snapshot;

struct CoreConfig {};

struct HardwareHistory {};
struct NetworkHistory {};
struct ProcessHistory {};
struct SessionManager {};
struct Timeline {};
struct DiagnosticsReport {};
struct ScramEngine {};

struct ProcessSnapshotResult {
  DiagnosticsReport diagnostics;
};

class MonixCore {
public:
  explicit MonixCore(const CoreConfig&) {}
  void Initialize() {}
  ProcessSnapshotResult ProcessSnapshot(const Snapshot& snap, void* extra, ScramEngine& scram, int64_t timestampMs) { return {}; }
  HardwareHistory& GetHardwareHistory() { static HardwareHistory h; return h; }
  NetworkHistory& GetNetworkHistory() { static NetworkHistory n; return n; }
  ProcessHistory& GetProcessHistory() { static ProcessHistory p; return p; }
  SessionManager& GetSessionManager() { static SessionManager s; return s; }
  Timeline& GetTimeline() { static Timeline t; return t; }
};

} // namespace monix
