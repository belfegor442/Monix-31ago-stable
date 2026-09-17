#pragma once
// Stub: NetworkScreen (no CORE equivalent exists yet)
#include "Screen.hpp"

namespace monix {

struct NetworkHistory;

class NetworkScreen : public Screen {
public:
  void SetHistory(const NetworkHistory*) {}
};

} // namespace monix
