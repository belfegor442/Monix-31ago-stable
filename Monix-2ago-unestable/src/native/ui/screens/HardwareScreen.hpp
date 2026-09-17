#pragma once
// Stub: HardwareScreen (no CORE equivalent exists yet)
#include "Screen.hpp"

namespace monix {

struct HardwareHistory;

class HardwareScreen : public Screen {
public:
  void SetHistory(const HardwareHistory*) {}
};

} // namespace monix
