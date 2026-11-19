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
  monix::internal::g_phase = "APPEND:CHECK_DONE";

  const ULONGLONG now = GetTickCount64();
  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    auto& dashboard = state_.history.dashboard;
    if (dashboard.empty() || now - dashboard.back().timestampMs >= 200) {
      DashboardTelemetrySample sample;
      sample.timestampMs = now;
      sample.cpuValid = snapshot.cpuSampleValid;
      sample.ramValid = snapshot.ramSampleValid && snapshot.ramTotalBytes > 0;
      sample.gpuValid = snapshot.gpuPctValid == 1;
      sample.vramValid = snapshot.gpuVramTotalBytes > 0;
      sample.networkValid = snapshot.networkSampleValid;
      sample.cpuPct = sample.cpuValid ? std::clamp(snapshot.cpuPct, 0.0, 100.0) : 0.0;
      sample.ramPct = sample.ramValid
        ? std::clamp(static_cast<double>(snapshot.ramUsedBytes) * 100.0 / snapshot.ramTotalBytes, 0.0, 100.0) : 0.0;
      sample.gpuPct = sample.gpuValid ? std::clamp(snapshot.gpuPct, 0.0, 100.0) : 0.0;
      sample.vramPct = sample.vramValid
        ? std::clamp(static_cast<double>(snapshot.gpuVramUsedBytes) * 100.0 / snapshot.gpuVramTotalBytes, 0.0, 100.0) : 0.0;
      sample.netDownMBps = static_cast<double>(snapshot.netDownBytesPerSec) / 1000000.0;
      sample.netUpMBps = static_cast<double>(snapshot.netUpBytesPerSec) / 1000000.0;
      dashboard.push_back(sample);
    }
    while (!dashboard.empty() && now - dashboard.front().timestampMs > 60000) {
      dashboard.erase(dashboard.begin());
    }
    constexpr std::size_t kDashboardSampleLimit = 301;
    if (dashboard.size() > kDashboardSampleLimit) {
      dashboard.erase(dashboard.begin(), dashboard.begin() + (dashboard.size() - kDashboardSampleLimit));
    }
  }

  if (!cfg.analyticsHistoryEnabled) return;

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
