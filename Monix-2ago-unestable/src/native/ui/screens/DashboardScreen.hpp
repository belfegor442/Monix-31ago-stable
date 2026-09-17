#pragma once
// Stub: DashboardScreen (no CORE equivalent exists yet)
#include "Screen.hpp"
#include "telemetry/Snapshot.hpp"

namespace monix {

class DashboardScreen : public Screen {
public:
  void SetSnapshot(const Snapshot*) {}
  void SetScore(int) {}
};

} // namespace monix
