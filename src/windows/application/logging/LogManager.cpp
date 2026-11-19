#include "LogManager.hpp"

#include <algorithm>
#include <limits>

namespace monix {

static std::wstring CanonicalLogSeverity(const std::wstring& input, LogLevel fallback) {
  const std::wstring value = ToUpper(Trim(input));
  if (value == L"TRACE") return L"TRACE";
  if (value == L"DEBUG") return L"DEBUG";
  if (value == L"INFO") return L"INFO";
  if (value == L"NOTICE") return L"NOTICE";
  if (value == L"WARN" || value == L"WARNING") return L"WARNING";
  if (value == L"ERROR") return L"ERROR";
  if (value == L"CRITICAL") return L"CRITICAL";
  if (value == L"FATAL") return L"FATAL";
  return LogLevelText(fallback);
}

static std::uint64_t MonotonicNs() {
  static const std::uint64_t frequency = [] {
    LARGE_INTEGER f{};
    return QueryPerformanceFrequency(&f) && f.QuadPart > 0
      ? static_cast<std::uint64_t>(f.QuadPart) : 0;
  }();
  LARGE_INTEGER now {};
  if (frequency == 0 || !QueryPerformanceCounter(&now) || now.QuadPart <= 0) {
    return 0;
  }

  const auto ticks = static_cast<std::uint64_t>(now.QuadPart);
  const auto seconds = ticks / frequency;
  const auto remainder = ticks % frequency;
  constexpr std::uint64_t kNanosecondsPerSecond = 1000000000ULL;
  constexpr std::uint64_t kMax = (std::numeric_limits<std::uint64_t>::max)();
  if (seconds > kMax / kNanosecondsPerSecond) return kMax;

  const auto wholeNanoseconds = seconds * kNanosecondsPerSecond;
  const auto fractionalNanoseconds = remainder <= kMax / kNanosecondsPerSecond
    ? (remainder * kNanosecondsPerSecond) / frequency
    : static_cast<std::uint64_t>(
        static_cast<long double>(remainder) * kNanosecondsPerSecond / frequency);
  return wholeNanoseconds <= kMax - fractionalNanoseconds
    ? wholeNanoseconds + fractionalNanoseconds : kMax;
}

LogManager::LogManager(const LogManagerConfig& config)
    : config_(config) {}

bool LogManager::Push(std::wstring domain,
                      const std::wstring& severity,
                      std::wstring message,
                      ColorRole color,
                      std::wstring module,
                      std::wstring service,
                      std::wstring metadata,
                      EventType eventType,
                      LogEntry* affectedEntry) {
  const LogLevel level = ParseLogLevel(severity);
  const std::wstring normalizedSeverity = CanonicalLogSeverity(severity, level);

  LogEntry entry;
  bool isNewEntry = false;
  std::function<void(const LogEntry&)> savedOnNotification;
  std::function<void()> savedOnSound;
  {
    std::lock_guard<std::mutex> lock(mutex_);

    if (LogLevelRank(level) < LogLevelRank(config_.minLevel)) {
      return false;
    }

    // The event store must not silently discard real collector events by rate.
    // Collectors own sampling policy; the LOG preserves every event it receives.

    if (config_.deduplicate && domain != L"SCRAM" && !entries_.empty()) {
      const int total = static_cast<int>(entries_.size());
      const int scanLimit = (std::min)(total, 100);
      for (int i = 0; i < scanLimit; ++i) {
        auto& existing = entries_[total - 1 - i];
        if (existing.domain == domain &&
            existing.severity == normalizedSeverity &&
            existing.message == message &&
            existing.module == module &&
            existing.service == service &&
            existing.eventType == eventType) {
          existing.repeatCount += 1;
          existing.sequenceId = nextSequenceId_++;
          if (affectedEntry) *affectedEntry = existing;
          return false;
        }
      }
    }

    isNewEntry = true;
    const std::uint64_t monoNs = MonotonicNs();
    const std::wstring now = FormatClockNow(config_.logMilliseconds);
    const std::wstring nowIso = FormatIsoTimestampNow(config_.logMilliseconds);
    entry.time = now;
    entry.fullTimestamp = nowIso;
    entry.firstTime = now;
    entry.firstFullTimestamp = nowIso;
    entry.domain = std::move(domain);
    entry.severity = normalizedSeverity;
    entry.module = std::move(module);
    entry.service = std::move(service);
    entry.message = std::move(message);
    entry.metadata = std::move(metadata);
    entry.sessionId = config_.sessionId;
    entry.userId = config_.userId;
    entry.eventId = nextEventId_++;
    entry.sequenceId = nextSequenceId_++;
    entry.createdMonotonicNs = monoNs;
    entry.createdTickMs = GetTickCount64();
    entry.processId = GetCurrentProcessId();
    entry.threadId = GetCurrentThreadId();
    entry.level = level;
    entry.color = color;
    entry.eventType = eventType;

    // M6 FIX: Use O(1) push_back instead of O(n) insert at front.
    // Display order is reversed when rendering (newest first).
    entries_.push_back(entry);
    if (affectedEntry) *affectedEntry = entry;
    if (config_.bufferSize > 0) {
      while (static_cast<int>(entries_.size()) > config_.bufferSize) {
        entries_.pop_front();
      }
    }

    UpdateCounters(level, color);
    UpdateHistory(level, color);

    savedOnNotification = onNotification_;
    savedOnSound = onSound_;
  }

  // Critical/fatal events are emphasized in the LOG pane but do not open
  // interruptive notifications or play sounds.
  if (level == LogLevel::Warn || level == LogLevel::Error) {
    if (savedOnNotification) savedOnNotification(entry);
    if (savedOnSound) savedOnSound();
  }
  return isNewEntry;
}

void LogManager::Clear() {
  std::lock_guard<std::mutex> lock(mutex_);
  entries_.clear();
  counters_ = {};
  // Event and sequence identities are session-wide and must never be reused
  // after CLEAR. The buffers/counters reset; identity allocation continues.
  warnHistory_.clear();
  errHistory_.clear();
  critHistory_.clear();
  kernelHistory_.clear();
  netHistory_.clear();
}

void LogManager::Seed(const std::vector<LogEntry>& entries) {
  std::lock_guard<std::mutex> lock(mutex_);
  for (const LogEntry& source : entries) {
    LogEntry entry = source;
    if (entry.eventId >= nextEventId_) {
      nextEventId_ = entry.eventId + 1;
    }
    if (entry.sequenceId >= nextSequenceId_) {
      nextSequenceId_ = entry.sequenceId + 1;
    }
    UpdateCounters(entry.level, entry.color);
    UpdateHistory(entry.level, entry.color);
    entries_.push_back(std::move(entry));
    while (static_cast<int>(entries_.size()) > config_.bufferSize) {
      entries_.pop_front();
    }
  }
}

void LogManager::UpdateCounters(LogLevel level, ColorRole color) {
  switch (level) {
    case LogLevel::Debug: ++counters_.debug; break;
    case LogLevel::Info: ++counters_.info; break;
    case LogLevel::Warn: ++counters_.warnings; break;
    case LogLevel::Error: ++counters_.errors; break;
    case LogLevel::Critical: ++counters_.critical; break;
  }
  if (color == ColorRole::Network) {
    ++counters_.network;
  } else if (color == ColorRole::Kernel) {
    ++counters_.kernel;
  } else if (color == ColorRole::UserInput) {
    ++counters_.userInput;
  } else if (color == ColorRole::Storage) {
    ++counters_.storage;
  }
}

void LogManager::UpdateHistory(LogLevel level, ColorRole color) {
  const bool isWarn   = (level == LogLevel::Warn);
  const bool isErr    = (level == LogLevel::Error);
  const bool isCrit   = (level == LogLevel::Critical);
  const bool isKernel = (color == ColorRole::Kernel);
  const bool isNet    = (color == ColorRole::Network);
  const double alpha = 0.15;
  const auto ema = [&](std::vector<double>& hist, bool hit) {
    double prev = hist.empty() ? 0.0 : hist.back();
    double next = prev * (1.0 - alpha) + (hit ? alpha : 0.0);
    AppendBounded(hist, next, config_.historyCapacity);
  };
  ema(warnHistory_,   isWarn);
  ema(errHistory_,    isErr);
  ema(critHistory_,   isCrit);
  ema(kernelHistory_, isKernel);
  ema(netHistory_,    isNet);
}

} // namespace monix
