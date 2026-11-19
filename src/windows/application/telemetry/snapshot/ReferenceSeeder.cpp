#include "ReferenceSeeder.hpp"

#include "../../MonixApp.hpp"

using namespace monix;

void MonixApp::SeedReferenceState() {
  state_.intro.active = config_.introEnabled;
  if (testMode_) { state_.loggedIn = true; state_.intro.active = false; }
  state_.scramState.trackedPid = 0;
  {
    state_.scramState.headline = L"SCRAM calibrating baseline\u2026";
    state_.scramState.insight = L"Waiting for telemetry samples before evaluating risk.";
    state_.scramState.riskScore = 0;
    state_.scramState.smoothedRisk = 0.0;
    state_.scramState.prevRisk = 0.0;
    state_.scramState.currentSeverity = 0;
  }
}
