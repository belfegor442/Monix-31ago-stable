#include "HistoryAppend.hpp"

#include "../../MonixApp.hpp"
#include "../../TelemetryInternal.hpp"
#include "../../telemetry/Snapshot.hpp"
#include "../../core/TextUtils.hpp"

#include <algorithm>

using namespace monix;

void MonixApp::AppendHistoryPoint(const Snapshot& snapshot) {
  monix::internal::g_phase = "APPEND:ENTER";
  const Config cfg = GetConfig();
  if (!cfg.analyticsHistoryEnabled) {
    return;
  }
  monix::internal::g_phase = "APPEND:CHECK_DONE";

  const double ramPct = snapshot.ramTotalBytes == 0 ? 0.0 :
    (static_cast<double>(snapshot.ramUsedBytes) / static_cast<double>(snapshot.ramTotalBytes)) * 100.0;
  const double netUpMb = std::min(100.0, static_cast<double>(snapshot.netUpBytesPerSec) / (1024.0 * 1024.0));
  const double netDownMb = std::min(100.0, static_cast<double>(snapshot.netDownBytesPerSec) / (1024.0 * 1024.0));

  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    AppendBounded(state_.history.cpu, snapshot.cpuPct, cfg.historyCapacity);
    AppendBounded(state_.history.ram, ramPct, cfg.historyCapacity);
    AppendBounded(state_.history.gpu, snapshot.gpuPct, cfg.historyCapacity);
    AppendBounded(state_.history.netUpload, netUpMb, cfg.historyCapacity);
    AppendBounded(state_.history.net, netDownMb, cfg.historyCapacity);
    AppendBounded(state_.history.latency, static_cast<double>(snapshot.latencyMs), cfg.historyCapacity);
  }
}
