#include "LogSink.hpp"

#include "../MonixApp.hpp"
#include "../core/TextUtils.hpp"

#include <windows.h>
#include <nlohmann/json.hpp>
#include <chrono>
#include <codecvt>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <iterator>

using namespace monix;

std::filesystem::path MonixApp::ResolveLogFilePathLocked(const std::wstring& extension, ULONGLONG maxFileBytes) const {
  std::filesystem::create_directories(paths_.logsDir);

  SYSTEMTIME time {};
  GetLocalTime(&time);
  wchar_t baseName[64];
  swprintf(baseName, 64, L"monix-%04d-%02d-%02d", time.wYear, time.wMonth, time.wDay);

  std::error_code ec;
  std::filesystem::path candidate = paths_.logsDir / (std::wstring(baseName) + L"." + extension);

  if (std::filesystem::exists(candidate) && std::filesystem::file_size(candidate, ec) >= maxFileBytes) {
    wchar_t stamp[32];
    swprintf(stamp, 32, L"-%02d%02d%02d", time.wHour, time.wMinute, time.wSecond);
    candidate = paths_.logsDir / (std::wstring(baseName) + std::wstring(stamp) + L"." + extension);
  }

  return candidate;
}

std::filesystem::path MonixApp::ResolveLogFilePath(const std::wstring& extension) const {
  std::shared_lock<std::shared_mutex> lock(configMutex_);
  return ResolveLogFilePathLocked(extension, config_.logMaxFileBytes);
}

void MonixApp::CleanupLogFiles() {
  if (!std::filesystem::exists(paths_.logsDir)) {
    return;
  }

  try {
    std::shared_lock<std::shared_mutex> lock(configMutex_);
    const auto cutoff = std::filesystem::file_time_type::clock::now() - std::chrono::hours(24 * std::max<UINT>(1, config_.logRetentionDays));
    for (const auto& entry : std::filesystem::directory_iterator(paths_.logsDir)) {
      if (!entry.is_regular_file()) {
        continue;
      }
      const auto extension = ToUpper(entry.path().extension().wstring());
      if (extension != L".LOG" && extension != L".JSONL" && extension != L".CSV" && extension != L".JSON") {
        continue;
      }
      std::error_code ec;
      const auto lastWrite = std::filesystem::last_write_time(entry.path(), ec);
      if (!ec && lastWrite < cutoff) {
        std::filesystem::remove(entry.path(), ec);
      }
    }
  } catch (const std::exception&) {
  }
}

void MonixApp::CleanupStaleLogFiles() {
  if (!std::filesystem::exists(paths_.logsDir)) {
    return;
  }
  try {
    for (const auto& entry : std::filesystem::directory_iterator(paths_.logsDir)) {
      if (!entry.is_regular_file()) continue;
      const auto stem = entry.path().stem().wstring();
      const auto ext = entry.path().extension().wstring();
      if (ext != L".log" && ext != L".jsonl") continue;
      if (stem.length() <= 16) continue;
      if (stem.substr(0, 6) != L"monix-") continue;
      if (stem[16] != L'-') continue;
      bool allDigits = true;
      for (size_t k = 17; k < stem.length(); ++k) {
        if (stem[k] < L'0' || stem[k] > L'9') { allDigits = false; break; }
      }
      if (allDigits) {
        std::error_code ec;
        std::filesystem::remove(entry.path(), ec);
      }
    }
  } catch (const std::exception&) {
  }
}

void MonixApp::FlushLogQueues(bool force) {
  const ULONGLONG now = GetTickCount64();

  bool doFlush = false;
  bool logPlain = false;
  bool logJson = false;
  {
    std::unique_lock<std::shared_mutex> lock(configMutex_);
    if (!force && now - lastLogFlushAtMs_ < config_.logFlushIntervalMs) {
      return;
    }
    if ((pendingPlainLogs_.empty() && pendingJsonLogs_.empty()) && !force) {
      lastLogFlushAtMs_ = now;
      if (now - lastRetentionSweepAtMs_ > 60000) {
        lastRetentionSweepAtMs_ = now;
      }
      return;
    }
    doFlush = true;
    logPlain = config_.logPlainEnabled;
    logJson = config_.logJsonEnabled;
    lastLogFlushAtMs_ = now;
    if (now - lastRetentionSweepAtMs_ > 60000 || force) {
      lastRetentionSweepAtMs_ = now;
    }
  }

  if (!doFlush) return;

  std::filesystem::create_directories(paths_.logsDir);

  std::vector<std::wstring> plainBatch;
  std::vector<std::wstring> jsonBatch;
  {
    std::unique_lock<std::shared_mutex> lock(configMutex_);
    if (logPlain && !pendingPlainLogs_.empty()) {
      plainBatch = std::move(pendingPlainLogs_);
      pendingPlainLogs_.clear();
    }
    if (logJson && !pendingJsonLogs_.empty()) {
      jsonBatch = std::move(pendingJsonLogs_);
      pendingJsonLogs_.clear();
    }
  }

  const auto writeBatch = [this](const std::vector<std::wstring>& batch,
                                 const std::wstring& extension,
                                 bool useLocale) {
    if (batch.empty()) return true;
    try {
      std::wofstream output(ResolveLogFilePath(extension), std::ios::app);
      if (!output.is_open()) return false;
      if (useLocale) output.imbue(std::locale(""));
      for (const auto& line : batch) {
        output << line << L"\n";
        if (!output) return false;
      }
      output.flush();
      return output.good();
    } catch (const std::exception&) {
      return false;
    }
  };
  const auto restoreBatch = [this](std::vector<std::wstring>& pending,
                                   std::vector<std::wstring>& batch) {
    if (batch.empty()) return;
    std::unique_lock<std::shared_mutex> lock(configMutex_);
    pending.insert(pending.begin(),
                   std::make_move_iterator(batch.begin()),
                   std::make_move_iterator(batch.end()));
  };

  if (!writeBatch(plainBatch, L"log", true)) {
    restoreBatch(pendingPlainLogs_, plainBatch);
  }
  if (!writeBatch(jsonBatch, L"jsonl", false)) {
    restoreBatch(pendingJsonLogs_, jsonBatch);
  }

  CleanupLogFiles();
}

void MonixApp::PushLog(
  std::wstring domain,
  std::wstring severity,
  std::wstring message,
  ColorRole color,
  std::wstring module,
  std::wstring service,
  std::wstring metadata,
  monix::EventType eventType
) {
  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    // Pause freezes the visible log view; it must not discard incoming telemetry or OS events.
    if (logManager_->EntriesSize() == 0 && !state_.logState.entries.empty()) {
      logManager_->Seed(state_.logState.entries);
    }
  }

  LogEntry affectedEntry;
  const bool isNewEntry = logManager_->Push(std::move(domain), std::move(severity), std::move(message),
                     color, std::move(module), std::move(service), std::move(metadata),
                     eventType, &affectedEntry);
  const LogManagerSnapshot managerState = logManager_->Snapshot();
  {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    const auto mirrorSequence = state_.logState.entries.empty()
      ? 0 : state_.logState.entries.back().sequenceId;
    const auto snapshotSequence = managerState.entries.empty()
      ? 0 : managerState.entries.back().sequenceId;
    if (state_.logState.entries.empty() || snapshotSequence >= mirrorSequence) {
      state_.logState.entries = managerState.entries;
      state_.logState.counters = managerState.counters;
      state_.logState.nextEventId = managerState.nextEventId;
      state_.logState.warnHistory = managerState.warnHistory;
      state_.logState.errHistory = managerState.errHistory;
      state_.logState.critHistory = managerState.critHistory;
      state_.logState.kernelHistory = managerState.kernelHistory;
      state_.logState.netHistory = managerState.netHistory;
    }
  }

  if (!isNewEntry) return;

  // Entries remain in LogManager memory for this application session.
  // Persistent output is available only through the explicit Export command.

}
