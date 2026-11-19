#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <iphlpapi.h>
#include <icmpapi.h>
#include <iptypes.h>
#include <netioapi.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "NetworkCollectors.hpp"
#include "../../../core/TextUtils.hpp"

#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "ws2_32.lib")

namespace monix {

std::uint64_t SelectPrimaryLinkSpeed(
    const std::vector<NetworkLinkCandidate>& candidates) noexcept {
  const NetworkLinkCandidate* selected = nullptr;
  for (const auto& candidate : candidates) {
    if (!candidate.hasDefaultGateway || candidate.linkSpeedBps == 0) continue;
    if (!selected || candidate.interfaceMetric < selected->interfaceMetric ||
        (candidate.interfaceMetric == selected->interfaceMetric &&
         candidate.linkSpeedBps > selected->linkSpeedBps)) {
      selected = &candidate;
    }
  }
  return selected ? selected->linkSpeedBps : 0;
}

int IcmpPingGateway() {
  HANDLE hIcmp = IcmpCreateFile();
  if (hIcmp == INVALID_HANDLE_VALUE) return -1;
  ULONG aaSize = 0;
  GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, nullptr, &aaSize);
  if (aaSize == 0) { IcmpCloseHandle(hIcmp); return -1; }
  std::vector<BYTE> aaBuf(aaSize);
  auto* aa = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(aaBuf.data());
  if (GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, aa, &aaSize) != NO_ERROR) { IcmpCloseHandle(hIcmp); return -1; }
  int rtt = -1;
  for (auto* a = aa; a; a = a->Next) {
    if (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
    for (auto* ga = a->FirstGatewayAddress; ga; ga = ga->Next) {
      if (!ga->Address.lpSockaddr) continue;
      if (ga->Address.lpSockaddr->sa_family != AF_INET) continue;
      auto* sa = reinterpret_cast<sockaddr_in*>(ga->Address.lpSockaddr);
      if (sa->sin_addr.S_un.S_addr == 0) continue;
      char replyBuf[512] {};
      DWORD result = IcmpSendEcho(hIcmp, sa->sin_addr.S_un.S_addr, nullptr, 0, nullptr, replyBuf, sizeof(replyBuf), 2000);
      if (result > 0) {
        auto* reply = reinterpret_cast<ICMP_ECHO_REPLY*>(replyBuf);
        rtt = static_cast<int>(reply->RoundTripTime);
        break;
      }
    }
    if (rtt >= 0) break;
  }
  IcmpCloseHandle(hIcmp);
  return rtt;
}

int ProbeDnsResolution() {
  ADDRINFO hints {};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  ADDRINFO* result = nullptr;
  auto start = std::chrono::steady_clock::now();
  int rc = getaddrinfo("google.com", nullptr, &hints, &result);
  auto elapsed = std::chrono::steady_clock::now() - start;
  int ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
  if (rc != 0 || !result) {
    if (result) freeaddrinfo(result);
    return -1;
  }
  freeaddrinfo(result);
  return ms;
}

std::uint64_t ComputeRouteTableHash() {
  ULONG tableSize = 0;
  GetIpForwardTable(nullptr, &tableSize, FALSE);
  if (tableSize == 0) return 0;
  std::vector<BYTE> buf(tableSize);
  auto* table = reinterpret_cast<PMIB_IPFORWARDTABLE>(buf.data());
  if (GetIpForwardTable(table, &tableSize, FALSE) != NO_ERROR) return 0;
  std::uint64_t hash = 0x12345678;
  for (DWORD i = 0; i < table->dwNumEntries; ++i) {
    const auto& entry = table->table[i];
    hash ^= static_cast<std::uint64_t>(entry.dwForwardDest) << (i % 5);
    hash ^= static_cast<std::uint64_t>(entry.dwForwardMask) << ((i + 2) % 7);
    hash ^= static_cast<std::uint64_t>(entry.dwForwardNextHop) << ((i + 3) % 3);
    hash = (hash << 7) | (hash >> 57);
  }
  return hash;
}

void CollectNetworkDiagnostics(Snapshot& snapshot) {
  // The caller seeds Snapshot from the previous poll. Clear diagnostic fields
  // that this collector owns so a failed OS query cannot publish stale state.
  snapshot.netAdapterCount = 0;
  snapshot.netPrimaryLinkSpeedBps = 0;
  snapshot.proxyEnabled = 0;
  snapshot.netAdapterAddresses.clear();
  snapshot.netAdapterGateways.clear();
  snapshot.netPrimaryAdapterName.clear();
  snapshot.netPrimaryIpv4Address.clear();
  snapshot.netPrimaryIpv4Gateway.clear();
  snapshot.netPrimaryDnsServers.clear();
  snapshot.netAdapterSpeeds.clear();
  snapshot.netAdapterOperStatuses.clear();
  snapshot.netAdapterTypes.clear();
  snapshot.vpnAdapterDescriptions.clear();

  snapshot.pingRttMs = IcmpPingGateway();
  snapshot.dnsResolutionMs = ProbeDnsResolution();
  snapshot.dnsResolutionOk = (snapshot.dnsResolutionMs >= 0) ? 1 : 0;
  snapshot.routeTableHash = ComputeRouteTableHash();

  bool adapterQuerySucceeded = false;
  std::vector<NetworkLinkCandidate> primaryLinkCandidates;
  std::uint32_t bestLanMetric = UINT32_MAX;
  std::uint64_t bestLanSpeed = 0;
  bool bestLanHasGateway = false;
  ULONG aaSize = 0;
  GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX | GAA_FLAG_INCLUDE_GATEWAYS,
                        nullptr, nullptr, &aaSize);
  if (aaSize > 0) {
    std::vector<BYTE> aaBuf(aaSize);
    auto* aa = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(aaBuf.data());
    if (GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX | GAA_FLAG_INCLUDE_GATEWAYS,
                             nullptr, aa, &aaSize) == NO_ERROR) {
      adapterQuerySucceeded = true;
      snapshot.netAdapterCount = 0;
      snapshot.netAdapterOperStatuses.clear();
      snapshot.netAdapterTypes.clear();
      snapshot.vpnAdapterDescriptions.clear();
      snapshot.netAdapterSpeeds.clear();
      snapshot.netAdapterAddresses.clear();
      snapshot.netAdapterGateways.clear();
      for (auto* a = aa; a; a = a->Next) {
        if (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        if (a->OperStatus != IfOperStatusUp) continue;
        snapshot.netAdapterCount++;
        snapshot.netAdapterOperStatuses.insert(a->OperStatus);
        snapshot.netAdapterTypes.insert(a->IfType);
        bool vpnAdapter = a->IfType == IF_TYPE_TUNNEL || a->IfType == IF_TYPE_PPP ||
          a->IfType == IF_TYPE_IEEE1394;
        std::wstring adapterDescription = a->Description ? a->Description : L"";
        for (auto& ch : adapterDescription) ch = towlower(ch);
        if (adapterDescription.find(L"vpn") != std::wstring::npos ||
            adapterDescription.find(L"tunnel") != std::wstring::npos ||
            adapterDescription.find(L"wireguard") != std::wstring::npos ||
            adapterDescription.find(L"tap") != std::wstring::npos ||
            adapterDescription.find(L"openvpn") != std::wstring::npos ||
            adapterDescription.find(L"forticlient") != std::wstring::npos) {
          vpnAdapter = true;
        }
        if (vpnAdapter) {
          snapshot.vpnAdapterDescriptions.insert(a->FriendlyName ? a->FriendlyName : L"VPN");
        }
        const std::uint64_t speed = a->TransmitLinkSpeed;
        snapshot.netAdapterSpeeds.insert(speed);

        bool hasIpv4DefaultGateway = false;
        bool hasIpv6DefaultGateway = false;
        for (auto* ga = a->FirstGatewayAddress; ga; ga = ga->Next) {
          if (!ga->Address.lpSockaddr) continue;
          const auto* address = ga->Address.lpSockaddr;
          if (address->sa_family == AF_INET) {
            const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(address);
            hasIpv4DefaultGateway = hasIpv4DefaultGateway ||
              ipv4->sin_addr.S_un.S_addr != 0;
          } else if (address->sa_family == AF_INET6) {
            const auto* ipv6 = reinterpret_cast<const sockaddr_in6*>(address);
            hasIpv6DefaultGateway = hasIpv6DefaultGateway ||
              !IN6_IS_ADDR_UNSPECIFIED(&ipv6->sin6_addr);
          }
        }

        std::uint32_t adapterMetric = UINT32_MAX;
        const auto addPrimaryLinkCandidate = [&](ADDRESS_FAMILY family) {
          if (speed == 0) return;
          MIB_IPINTERFACE_ROW interfaceRow {};
          interfaceRow.Family = family;
          interfaceRow.InterfaceIndex = a->IfIndex;
          const DWORD interfaceMetric = GetIpInterfaceEntry(&interfaceRow) == NO_ERROR
            ? interfaceRow.Metric : UINT32_MAX;
          adapterMetric = (std::min)(adapterMetric, static_cast<std::uint32_t>(interfaceMetric));
          primaryLinkCandidates.push_back(NetworkLinkCandidate {
            speed, interfaceMetric, true
          });
        };
        if (hasIpv4DefaultGateway) addPrimaryLinkCandidate(AF_INET);
        if (hasIpv6DefaultGateway) addPrimaryLinkCandidate(AF_INET6);

        std::wstring adapterIpv4;
        std::wstring adapterGateway;
        std::wstring adapterDns;
        for (auto* ua = a->FirstUnicastAddress; ua; ua = ua->Next) {
          if (!ua->Address.lpSockaddr) continue;
          if (ua->Address.lpSockaddr->sa_family == AF_INET) {
            auto* sa4 = reinterpret_cast<sockaddr_in*>(ua->Address.lpSockaddr);
            char ipBuf[INET_ADDRSTRLEN] {};
            inet_ntop(AF_INET, &sa4->sin_addr, ipBuf, sizeof(ipBuf));
            const std::wstring address = Utf8ToWide(ipBuf);
            snapshot.netAdapterAddresses.insert(address);
            if (adapterIpv4.empty()) adapterIpv4 = address;
          }
        }
        for (auto* ga = a->FirstGatewayAddress; ga; ga = ga->Next) {
          if (!ga->Address.lpSockaddr) continue;
          if (ga->Address.lpSockaddr->sa_family == AF_INET) {
            auto* sa4 = reinterpret_cast<sockaddr_in*>(ga->Address.lpSockaddr);
            char ipBuf[INET_ADDRSTRLEN] {};
            inet_ntop(AF_INET, &sa4->sin_addr, ipBuf, sizeof(ipBuf));
            std::wstring gw = Utf8ToWide(ipBuf);
            if (gw != L"0.0.0.0") {
              snapshot.netAdapterGateways.insert(gw);
              if (adapterGateway.empty()) adapterGateway = gw;
            }
          }
        }
        for (auto* da = a->FirstDnsServerAddress; da; da = da->Next) {
          if (!da->Address.lpSockaddr || da->Address.lpSockaddr->sa_family != AF_INET) continue;
          auto* dns4 = reinterpret_cast<sockaddr_in*>(da->Address.lpSockaddr);
          char ipBuf[INET_ADDRSTRLEN] {};
          inet_ntop(AF_INET, &dns4->sin_addr, ipBuf, sizeof(ipBuf));
          const std::wstring dns = Utf8ToWide(ipBuf);
          if (dns.empty() || dns == L"0.0.0.0") continue;
          if (!adapterDns.empty()) adapterDns += L", ";
          adapterDns += dns;
        }

        // The dashboard's LAN identity must describe a physical adapter, not
        // a VPN tunnel. Prefer a physical interface with a default gateway,
        // then the lowest interface metric, then the fastest physical link.
        const bool hasGateway = hasIpv4DefaultGateway || hasIpv6DefaultGateway;
        const bool betterLan = !vpnAdapter && !adapterIpv4.empty() &&
          (snapshot.netPrimaryIpv4Address.empty() ||
           (hasGateway && !bestLanHasGateway) ||
           (hasGateway == bestLanHasGateway &&
            (adapterMetric < bestLanMetric ||
             (adapterMetric == bestLanMetric && speed > bestLanSpeed))));
        if (betterLan) {
          bestLanHasGateway = hasGateway;
          bestLanMetric = adapterMetric;
          bestLanSpeed = speed;
          snapshot.netPrimaryAdapterName = a->FriendlyName ? a->FriendlyName : L"";
          snapshot.netPrimaryIpv4Address = adapterIpv4;
          snapshot.netPrimaryIpv4Gateway = adapterGateway;
          snapshot.netPrimaryDnsServers = adapterDns;
        }
      }
    }
  }

  snapshot.netPrimaryLinkSpeedBps = SelectPrimaryLinkSpeed(primaryLinkCandidates);

  HKEY hKey = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
    DWORD proxyEnabled = 0;
    DWORD dataSize = sizeof(proxyEnabled);
    RegQueryValueExW(hKey, L"ProxyEnable", nullptr, nullptr, reinterpret_cast<BYTE*>(&proxyEnabled), &dataSize);
    snapshot.proxyEnabled = static_cast<int>(proxyEnabled);
    RegCloseKey(hKey);
  }
  snapshot.networkSampleValid = adapterQuerySucceeded || snapshot.pingRttMs >= 0 || snapshot.dnsResolutionMs >= 0;
}

std::uint64_t CountTcpTeardownStates() {
  std::uint64_t count = 0;
  DWORD tableSize = 0;
  GetExtendedTcpTable(nullptr, &tableSize, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
  if (tableSize > 0) {
    std::vector<BYTE> buf(tableSize);
    auto* tcp = reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(buf.data());
    if (GetExtendedTcpTable(tcp, &tableSize, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0) == NO_ERROR) {
      for (DWORD i = 0; i < tcp->dwNumEntries; ++i) {
        DWORD st = tcp->table[i].dwState;
        if (st == MIB_TCP_STATE_TIME_WAIT || st == MIB_TCP_STATE_CLOSING || st == MIB_TCP_STATE_LAST_ACK) {
          count++;
        }
      }
    }
  }
  return count;

}

}
