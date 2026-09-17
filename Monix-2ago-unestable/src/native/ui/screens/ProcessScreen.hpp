#pragma once
// Stub: ProcessScreen (no CORE equivalent exists yet)
#include "Screen.hpp"

namespace monix {

struct ProcessHistory;

class ProcessScreen : public Screen {
public:
  void SetHistory(const ProcessHistory*) {}
};

} // namespace monix
