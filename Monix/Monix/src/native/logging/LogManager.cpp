#include "LogManager.hpp"

#include <algorithm>
#include <atomic>

namespace monix {

static std::uint64_t MonotonicNs() {
  static const std::atomic<LARGE_INTEGER> freq{ [] {
    LARGE_INTEGER f{};
    QueryPerformanceFrequency(&f);
    return f;
  }() };
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  return static_cast<std::uint64_t>(now.QuadPart) * 1000000000ULL /
    static_cast<std::uint64_t>(freq.load().QuadPart);
}

LogManager::LogManager(const LogManagerConfig& config)
    : config_(config) {}

bool LogManager::Push(std::wstring domain,
                      std::wstring severity,
                      std::wstring message,
                      ColorRole color,
                      std::wstring module,
                      std::wstring service,
                      std::wstring metadata,
                      EventType eventType) {
  const LogLevel level = ParseLogLevel(severity);
  const std::wstring normalizedSeverity = LogLevelText(level);

  LogEntry entry;
  bool isNewEntry = false;
  std::function<void(const LogEntry&)> savedOnNotification;
  std::function<void()> savedOnSound;
  {
    std::lock_guard<std::mutex> lock(mutex_);

    if (LogLevelRank(level) < LogLevelRank(config_.minLevel)) {
      return false;
    }

    auto& rateLimiter = healthManager_.GetRateLimiter(domain);
    if (!rateLimiter.Allow()) {
      return false;
    }

    if (!globalRateLimiter_.Allow(level)) {
      return false;
    }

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
    entry.processId = GetCurrentProcessId();
    entry.threadId = GetCurrentThreadId();
    entry.level = level;
    entry.color = color;
    entry.eventType = eventType;

    // M6 FIX: Use O(1) push_back instead of O(n) insert at front.
    // Display order is reversed when rendering (newest first).
    entries_.push_back(entry);
    while (static_cast<int>(entries_.size()) > config_.bufferSize) {
      entries_.pop_front();
    }

    UpdateCounters(level, color);
    UpdateHistory(level, color);

    savedOnNotification = onNotification_;
    savedOnSound = onSound_;
  }

  if (level == LogLevel::Warn || level == LogLevel::Error || level == LogLevel::Critical) {
    if (savedOnNotification) savedOnNotification(entry);
  }
  return isNewEntry;
}

void LogManager::Clear() {
  std::lock_guard<std::mutex> lock(mutex_);
  entries_.clear();
  counters_ = {};
  nextEventId_ = 1;
  nextSequenceId_ = 1;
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
