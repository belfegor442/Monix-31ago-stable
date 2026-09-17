#pragma once
// Stub: TimelineScreen (no CORE equivalent exists yet)
#include "Screen.hpp"

namespace monix {

struct Timeline;

class TimelineScreen : public Screen {
public:
  void SetTimeline(const Timeline*) {}
};

} // namespace monix
