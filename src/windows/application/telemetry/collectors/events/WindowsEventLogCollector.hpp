#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "../../../events/SystemEvent.hpp"

namespace monix {

class WindowsEventLogCollector {
public:
  static constexpr std::uint64_t kPollIntervalMs = 5000;
  static constexpr std::uint32_t kInitialRecordsPerChannel = 12;
  static constexpr std::uint32_t kRecordsPerPoll = 64;

  std::vector<SystemEvent> CollectDueEvents();

  static EventSeverity SeverityFromLevel(std::uint8_t level) noexcept;
  static std::wstring DescribeQueryFailure(const std::wstring& channel, unsigned long errorCode);

private:
  bool PollDue(std::uint64_t nowMs) noexcept;
  std::uint64_t lastPollMs_ = 0;
  std::map<std::wstring, std::uint64_t> lastRecordIds_;
  std::map<std::wstring, unsigned long> channelErrors_;
};

}
