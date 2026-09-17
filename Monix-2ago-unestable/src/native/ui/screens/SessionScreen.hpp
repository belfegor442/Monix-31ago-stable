#pragma once
// Stub: SessionScreen (no CORE equivalent exists yet)
#include "Screen.hpp"

namespace monix {

struct SessionManager;

class SessionScreen : public Screen {
public:
  void SetSessionManager(const SessionManager*) {}
};

} // namespace monix
