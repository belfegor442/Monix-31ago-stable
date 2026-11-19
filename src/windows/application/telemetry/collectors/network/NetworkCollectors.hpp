#pragma once

#include <cstdint>
#include <vector>

#include "../../Snapshot.hpp"

namespace monix {

struct NetworkLinkCandidate {
  std::uint64_t linkSpeedBps = 0;
  std::uint32_t interfaceMetric = UINT32_MAX;
  bool hasDefaultGateway = false;
};

std::uint64_t SelectPrimaryLinkSpeed(
  const std::vector<NetworkLinkCandidate>& candidates) noexcept;

int IcmpPingGateway();
int ProbeDnsResolution();
std::uint64_t ComputeRouteTableHash();
void CollectNetworkDiagnostics(Snapshot& snapshot);
std::uint64_t CountTcpTeardownStates();

}
