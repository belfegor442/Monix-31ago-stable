#include "ThermalDriftRule.hpp"

#include "../../telemetry/Snapshot.hpp"
#include "../../core/TextUtils.hpp"

#include <cmath>

namespace monix {

void ThermalDriftRule::Evaluate(const Snapshot& current,
                                const Snapshot* previous,
                                std::vector<ScramFinding>& findings) {
  const bool cpuHot = !std::isnan(current.cpuCoreTempC) && current.cpuCoreTempC >= 78.0;
  const bool gpuHot = !std::isnan(current.gpuTempC) && current.gpuTempC >= 82.0;
  const bool storageHot = !std::isnan(current.storageTempC) && current.storageTempC >= 56.0;
  const bool anyHot = cpuHot || gpuHot || storageHot;

  bool wasHot = false;
  if (previous) {
    wasHot = (!std::isnan(previous->cpuCoreTempC) && previous->cpuCoreTempC >= 78.0)
          || (!std::isnan(previous->gpuTempC) && previous->gpuTempC >= 82.0)
          || (!std::isnan(previous->storageTempC) && previous->storageTempC >= 56.0);
  }

  if (anyHot && !wasHot) {
    findings.push_back({
      L"Thermal drift detected on active hardware.",
      L"At least one sensor or estimate crossed the warm operating envelope.",
      L"Thermal watch is elevated. Review cooling and active tasks.",
      16
    });
  }
}

} // namespace monix
