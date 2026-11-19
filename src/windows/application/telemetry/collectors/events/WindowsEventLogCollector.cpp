#include "WindowsEventLogCollector.hpp"

#include <windows.h>
#include <winevt.h>

#include <algorithm>
#include <array>
#include <cwchar>
#include <map>
#include <string>
#include <utility>
#include <vector>

#pragma comment(lib, "wevtapi.lib")

namespace monix {
namespace {

class EventHandle final {
public:
  explicit EventHandle(EVT_HANDLE value = nullptr) noexcept : value_(value) {}
  ~EventHandle() { Reset(); }
  EventHandle(const EventHandle&) = delete;
  EventHandle& operator=(const EventHandle&) = delete;
  EventHandle(EventHandle&& other) noexcept : value_(std::exchange(other.value_, nullptr)) {}
  EventHandle& operator=(EventHandle&& other) noexcept {
    if (this != &other) {
      Reset();
      value_ = std::exchange(other.value_, nullptr);
    }
    return *this;
  }
  EVT_HANDLE Get() const noexcept { return value_; }
  explicit operator bool() const noexcept { return value_ != nullptr; }
  void Reset(EVT_HANDLE value = nullptr) noexcept {
    if (value_) EvtClose(value_);
    value_ = value;
  }
private:
  EVT_HANDLE value_ = nullptr;
};

struct PendingEvent {
  std::uint64_t recordId = 0;
  ULONGLONG createdFileTime = 0;
  SystemEvent event;
};

class PublisherMetadataHandles final {
public:
  ~PublisherMetadataHandles() {
    for (const auto& entry : handles_) {
      if (entry.second) EvtClose(entry.second);
    }
  }

  EVT_HANDLE FindOrOpen(const std::wstring& provider) {
    const auto found = handles_.find(provider);
    if (found != handles_.end()) return found->second;
    EVT_HANDLE handle = EvtOpenPublisherMetadata(nullptr, provider.c_str(), nullptr, 0, 0);
    if (handle) handles_.emplace(provider, handle);
    return handle;
  }

private:
  std::map<std::wstring, EVT_HANDLE> handles_;
};

const EVT_VARIANT* Property(const EVT_VARIANT* values, DWORD count, EVT_SYSTEM_PROPERTY_ID id) noexcept {
  const auto index = static_cast<DWORD>(id);
  return values && index < count ? &values[index] : nullptr;
}

std::wstring StringProperty(const EVT_VARIANT* values, DWORD count, EVT_SYSTEM_PROPERTY_ID id) {
  const EVT_VARIANT* value = Property(values, count, id);
  if (!value || value->Type != EvtVarTypeString || !value->StringVal) return {};
  return value->StringVal;
}

std::wstring FormatEventTime(ULONGLONG fileTimeValue) {
  if (fileTimeValue == 0) return L"TIME UNKNOWN";

  FILETIME utc {};
  utc.dwLowDateTime = static_cast<DWORD>(fileTimeValue & 0xFFFFFFFFull);
  utc.dwHighDateTime = static_cast<DWORD>(fileTimeValue >> 32);

  FILETIME local {};
  SYSTEMTIME system {};
  if (!FileTimeToLocalFileTime(&utc, &local) || !FileTimeToSystemTime(&local, &system)) {
    return L"TIME UNKNOWN";
  }

  wchar_t buffer[32] {};
  swprintf_s(buffer, L"%04u-%02u-%02u %02u:%02u:%02u",
    system.wYear, system.wMonth, system.wDay,
    system.wHour, system.wMinute, system.wSecond);
  return buffer;
}

std::wstring FormatPublisherMessage(
    EVT_HANDLE eventHandle,
    const std::wstring& provider,
    PublisherMetadataHandles& publisherCache) {
  if (provider.empty()) return L"Publisher message unavailable";

  const EVT_HANDLE publisher = publisherCache.FindOrOpen(provider);
  if (!publisher) return L"Publisher message unavailable";

  DWORD requiredChars = 0;
  if (EvtFormatMessage(publisher, eventHandle, 0, 0, nullptr,
      EvtFormatMessageEvent, 0, nullptr, &requiredChars)) {
    return L"";
  }

  const DWORD sizingError = GetLastError();
  if (sizingError != ERROR_INSUFFICIENT_BUFFER || requiredChars == 0 || requiredChars > 32768) {
    return L"Publisher message unavailable";
  }

  std::vector<wchar_t> buffer(static_cast<std::size_t>(requiredChars) + 1u, L'\0');
  DWORD writtenChars = 0;
  if (!EvtFormatMessage(publisher, eventHandle, 0, 0, nullptr,
      EvtFormatMessageEvent, static_cast<DWORD>(buffer.size()), buffer.data(), &writtenChars)) {
    return L"Publisher message unavailable";
  }

  std::wstring message(buffer.data());
  for (wchar_t& ch : message) {
    if (ch == L'\r' || ch == L'\n' || ch == L'\t') ch = L' ';
  }
  if (message.size() > 640) {
    message.resize(637);
    message += L"...";
  }
  return message.empty() ? L"Publisher message unavailable" : message;
}

bool RenderRecord(
    EVT_HANDLE renderContext,
    EVT_HANDLE eventHandle,
    const std::wstring& requestedChannel,
    PublisherMetadataHandles& publisherCache,
    PendingEvent& output) {
  DWORD requiredBytes = 0;
  DWORD propertyCount = 0;
  if (EvtRender(renderContext, eventHandle, EvtRenderEventValues, 0, nullptr,
      &requiredBytes, &propertyCount)) {
    return false;
  }
  if (GetLastError() != ERROR_INSUFFICIENT_BUFFER ||
      requiredBytes < sizeof(EVT_VARIANT) * static_cast<DWORD>(EvtSystemPropertyIdEND)) {
    return false;
  }

  std::vector<BYTE> buffer(requiredBytes);
  if (!EvtRender(renderContext, eventHandle, EvtRenderEventValues, requiredBytes,
      buffer.data(), &requiredBytes, &propertyCount)) {
    return false;
  }

  const auto* values = reinterpret_cast<const EVT_VARIANT*>(buffer.data());
  const EVT_VARIANT* recordProperty = Property(values, propertyCount, EvtSystemEventRecordId);
  if (!recordProperty || recordProperty->Type != EvtVarTypeUInt64 || recordProperty->UInt64Val == 0) {
    return false;
  }

  const std::uint64_t recordId = recordProperty->UInt64Val;
  const EVT_VARIANT* idProperty = Property(values, propertyCount, EvtSystemEventID);
  const EVT_VARIANT* levelProperty = Property(values, propertyCount, EvtSystemLevel);
  const EVT_VARIANT* timeProperty = Property(values, propertyCount, EvtSystemTimeCreated);
  const EVT_VARIANT* pidProperty = Property(values, propertyCount, EvtSystemProcessID);
  const EVT_VARIANT* tidProperty = Property(values, propertyCount, EvtSystemThreadID);

  const std::wstring provider = StringProperty(values, propertyCount, EvtSystemProviderName);
  const std::wstring channel = StringProperty(values, propertyCount, EvtSystemChannel);
  const std::wstring effectiveChannel = channel.empty() ? requestedChannel : channel;
  const std::uint16_t eventId = idProperty && idProperty->Type == EvtVarTypeUInt16
    ? idProperty->UInt16Val : 0;
  const std::uint8_t level = levelProperty && levelProperty->Type == EvtVarTypeByte
    ? levelProperty->ByteVal : 0;
  const ULONGLONG created = timeProperty && timeProperty->Type == EvtVarTypeFileTime
    ? timeProperty->FileTimeVal : 0;
  const DWORD processId = pidProperty && pidProperty->Type == EvtVarTypeUInt32
    ? pidProperty->UInt32Val : 0;
  const DWORD threadId = tidProperty && tidProperty->Type == EvtVarTypeUInt32
    ? tidProperty->UInt32Val : 0;

  const std::wstring eventTime = FormatEventTime(created);
  const std::wstring message = FormatPublisherMessage(eventHandle, provider, publisherCache);

  SystemEvent event;
  event.timestampNs = GetTickCount64() * 1000000ull;
  event.category = effectiveChannel == L"Security" ? EventCategory::Security : EventCategory::System;
  event.severity = WindowsEventLogCollector::SeverityFromLevel(level);
  event.type = L"WindowsEventLogRecord";
  event.subsystem = L"windows-event-log";
  event.processId = static_cast<int>(processId);
  event.threadId = threadId;
  event.description =
    (provider.empty() ? L"UNKNOWN PROVIDER" : provider) +
    L" / ID " + std::to_wstring(eventId) +
    L" / RECORD " + std::to_wstring(recordId) + L": " + message;
  event.metadata = L"source=WindowsEventLog;channel=" + effectiveChannel +
    L";provider=" + provider +
    L";event_id=" + std::to_wstring(eventId) +
    L";record_id=" + std::to_wstring(recordId) +
    L";event_time=" + eventTime +
    L";process_id=" + std::to_wstring(processId) +
    L";thread_id=" + std::to_wstring(threadId);
  output.recordId = recordId;
  output.createdFileTime = created;
  output.event = std::move(event);
  return true;
}

SystemEvent MakeCollectorStatusEvent(
    const std::wstring& channel,
    const std::wstring& type,
    EventSeverity severity,
    const std::wstring& description,
    unsigned long errorCode) {
  SystemEvent event;
  event.timestampNs = GetTickCount64() * 1000000ull;
  event.category = channel == L"Security" ? EventCategory::Security : EventCategory::System;
  event.severity = severity;
  event.type = type;
  event.subsystem = L"windows-event-log";
  event.description = description;
  event.metadata = L"source=WindowsEventLog;channel=" + channel +
    L";win32_error=" + std::to_wstring(errorCode);
  return event;
}

}  // namespace

EventSeverity WindowsEventLogCollector::SeverityFromLevel(std::uint8_t level) noexcept {
  switch (level) {
    case 1: return EventSeverity::Critical;
    case 2: return EventSeverity::High;
    case 3: return EventSeverity::Medium;
    case 5: return EventSeverity::Low;
    case 0:
    case 4:
    default: return EventSeverity::Info;
  }
}

std::wstring WindowsEventLogCollector::DescribeQueryFailure(
    const std::wstring& channel, unsigned long errorCode) {
  if (errorCode == ERROR_ACCESS_DENIED) {
    return L"Access denied reading the Windows '" + channel +
      L"' event channel. Some records require an elevated session.";
  }
  return L"Could not query the Windows '" + channel +
    L"' event channel (Win32 error " + std::to_wstring(errorCode) + L").";
}

bool WindowsEventLogCollector::PollDue(std::uint64_t nowMs) noexcept {
  if (lastPollMs_ != 0 && nowMs >= lastPollMs_ && nowMs - lastPollMs_ < kPollIntervalMs) {
    return false;
  }
  lastPollMs_ = nowMs;
  return true;
}

std::vector<SystemEvent> WindowsEventLogCollector::CollectDueEvents() {
  std::vector<SystemEvent> output;
  if (!PollDue(GetTickCount64())) return output;

  static constexpr const wchar_t* kChannels[] = { L"System", L"Application", L"Security" };
  EventHandle renderContext(EvtCreateRenderContext(0, nullptr, EvtRenderContextSystem));
  if (!renderContext) {
    const unsigned long errorCode = GetLastError();
    output.push_back(MakeCollectorStatusEvent(
      L"System", L"WindowsEventLogRenderContextUnavailable", EventSeverity::High,
      L"Could not initialise Windows Event Log record rendering (Win32 error " +
        std::to_wstring(errorCode) + L").", errorCode));
    return output;
  }
  PublisherMetadataHandles publisherCache;
  std::vector<PendingEvent> allRecords;
  std::vector<SystemEvent> statusEvents;

  for (const wchar_t* channelName : kChannels) {
    const std::wstring channel(channelName);
    const auto previous = lastRecordIds_.find(channel);
    const bool initialRead = previous == lastRecordIds_.end();
    const std::uint64_t lastRecordId = initialRead ? 0 : previous->second;

    const std::wstring queryText = initialRead
      ? L"*"
      : L"*[System[EventRecordID > " + std::to_wstring(lastRecordId) + L"]]";
    const DWORD queryFlags = EvtQueryChannelPath |
      (initialRead ? EvtQueryReverseDirection : 0);

    EventHandle query(EvtQuery(nullptr, channel.c_str(), queryText.c_str(), queryFlags));
    if (!query) {
      const unsigned long errorCode = GetLastError();
      const auto oldError = channelErrors_.find(channel);
      if (oldError == channelErrors_.end() || oldError->second != errorCode) {
        statusEvents.push_back(MakeCollectorStatusEvent(channel,
          L"WindowsEventLogChannelUnavailable", EventSeverity::Medium,
          DescribeQueryFailure(channel, errorCode), errorCode));
      }
      channelErrors_[channel] = errorCode;
      continue;
    }

    const auto previousError = channelErrors_.find(channel);
    if (previousError != channelErrors_.end()) {
      statusEvents.push_back(MakeCollectorStatusEvent(channel,
        L"WindowsEventLogChannelRecovered", EventSeverity::Info,
        L"Access to the Windows '" + channel + L"' event channel has been restored.", 0));
      channelErrors_.erase(previousError);
    }

    std::vector<PendingEvent> pending;
    pending.reserve(initialRead ? kInitialRecordsPerChannel : kRecordsPerPoll);
    DWORD fetchedTotal = 0;
    const DWORD recordLimit = initialRead ? kInitialRecordsPerChannel : kRecordsPerPoll;

    while (fetchedTotal < recordLimit) {
      const DWORD remaining = recordLimit - fetchedTotal;
      const DWORD requestCount = (std::min<DWORD>)(32u, remaining);
      std::array<EVT_HANDLE, 32> handles {};
      DWORD fetched = 0;
      if (!EvtNext(query.Get(), requestCount, handles.data(), 0, 0, &fetched)) {
        const DWORD errorCode = GetLastError();
        if (errorCode != ERROR_NO_MORE_ITEMS) {
          const auto oldError = channelErrors_.find(channel);
          if (oldError == channelErrors_.end() || oldError->second != errorCode) {
            statusEvents.push_back(MakeCollectorStatusEvent(channel,
              L"WindowsEventLogReadFailed", EventSeverity::Medium,
              L"Could not read records from the Windows '" + channel +
                L"' event channel (Win32 error " + std::to_wstring(errorCode) + L").",
              errorCode));
          }
          channelErrors_[channel] = errorCode;
        }
        break;
      }

      fetchedTotal += fetched;
      for (DWORD i = 0; i < fetched; ++i) {
        EventHandle eventHandle(handles[i]);
        PendingEvent record;
        if (RenderRecord(renderContext.Get(), eventHandle.Get(), channel, publisherCache, record) &&
            record.recordId > lastRecordId) {
          pending.push_back(std::move(record));
        }
      }
      if (fetched == 0) break;
    }

    std::sort(pending.begin(), pending.end(),
      [](const PendingEvent& left, const PendingEvent& right) {
        return left.recordId < right.recordId;
      });

    std::uint64_t newestRecordId = lastRecordId;
    for (auto& record : pending) {
      if (record.recordId <= newestRecordId) continue;
      newestRecordId = record.recordId;
      allRecords.push_back(std::move(record));
    }

    if (initialRead || newestRecordId > lastRecordId) {
      lastRecordIds_[channel] = newestRecordId;
    }
  }

  std::stable_sort(allRecords.begin(), allRecords.end(),
    [](const PendingEvent& left, const PendingEvent& right) {
      return left.createdFileTime < right.createdFileTime;
    });
  output.reserve(allRecords.size() + statusEvents.size());
  for (auto& record : allRecords) {
    output.push_back(std::move(record.event));
  }
  for (auto& status : statusEvents) {
    output.push_back(std::move(status));
  }
  return output;
}

}
