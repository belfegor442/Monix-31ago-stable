#pragma once
// Stub: DiagnosticsScreen (no CORE equivalent exists yet)
#include "Screen.hpp"

namespace monix {

struct DiagnosticsReport;

class DiagnosticsScreen : public Screen {
public:
  void SetReport(const DiagnosticsReport*) {}
};

} // namespace monix
