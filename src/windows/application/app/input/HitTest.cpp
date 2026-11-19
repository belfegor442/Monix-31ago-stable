#include "MonixApp.hpp"
#include "themes/CoreMonitor/CoreMonitorTheme.hpp"

#include <algorithm>
#include <array>

using namespace monix;

bool MonixApp::HitTestTabs(const RECT& clientRect, POINT point, Tab& tab) const {
  const auto rects = TabRects(clientRect);
  for (std::size_t index = 0; index < rects.size(); ++index) {
    if (PtInRect(&rects[index], point)) {
      tab = static_cast<Tab>(index);
      return true;
    }
  }
  return false;
}

int MonixApp::VisibleLogLines(const RECT& logRect) const {
  const int available = std::max(0, static_cast<int>(logRect.bottom - logRect.top));
  return std::max(1, available / std::max(18, logLineHeight_ + 2));
}

int MonixApp::VisibleTaskRows(const RECT& tableRect) const {
  const int rowHeight = std::max(38, bodyLineHeight_ + 14);
  return std::max(4, static_cast<int>(tableRect.bottom - tableRect.top - 56) / rowHeight);
}

void MonixApp::ApplyLogToolbarAction(int idx) {
  if (idx == 0) {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    if (state_.logState.demoMode) {
      state_.logState.demoEntries.clear();
    } else if (logManager_) {
      logManager_->Clear();
      state_.logState.entries = logManager_->Entries();
      state_.logState.counters = logManager_->Counters();
      state_.logState.nextEventId = logManager_->NextEventId();
      state_.logState.warnHistory = logManager_->WarnHistory();
      state_.logState.errHistory = logManager_->ErrHistory();
      state_.logState.critHistory = logManager_->CritHistory();
      state_.logState.kernelHistory = logManager_->KernelHistory();
      state_.logState.netHistory = logManager_->NetHistory();
    } else {
      state_.logState.entries.clear();
      state_.logState.counters = SessionCounters{};
    }
    state_.logState.ClearPausedView();
    state_.logState.selectedEventId = 0;
    state_.logState.selectedEventIds.clear();
    state_.logState.pinnedEventIds.clear();
    state_.logState.scroll = 0;
    SetToast(L"Current session log cleared");
    return;
  }

  if (idx == 1) {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    const bool wasPaused = state_.logState.livePaused || config_.pauseLiveLogs;
    state_.logState.livePaused = !wasPaused;
    config_.pauseLiveLogs = false;
    state_.logState.SyncPause(state_.logState.livePaused);
    SetToast(state_.logState.livePaused ? L"LOG capture paused" : L"LOG capture resumed");
    return;
  }

  if (idx == 2) {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    state_.logState.searchFocused = true;
    SetToast(L"Search active: type text or source:, level:, pid:, module:, date:");
    return;
  }

  if (idx == 3 || idx == 4 || idx == 6 || idx == 7) {
    {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (state_.logState.demoMode) {
        SetToast(L"Export disabled in DEMO mode: synthetic records are isolated");
        return;
      }
    }
    if (idx == 3) { ExportLogsJson(); SetToast(L"JSON export written to runtime/exports"); }
    else if (idx == 4) { ExportLogsCsv(); SetToast(L"CSV export written to runtime/exports"); }
    else if (idx == 6) { ExportLogsTxt(); SetToast(L"TXT export written to runtime/exports"); }
    else { ExportLogsXml(); SetToast(L"XML export written to runtime/exports"); }
    return;
  }

  if (idx == 5) {
    std::lock_guard<std::recursive_mutex> lock(stateMutex_);
    const auto& entries = state_.logState.VisibleEntries();
    std::wstring copied;
    const auto selected = [&](std::uint64_t id) {
      return std::find(state_.logState.selectedEventIds.begin(),
                       state_.logState.selectedEventIds.end(), id) != state_.logState.selectedEventIds.end();
    };
    for (const auto& entry : entries) {
      if (!state_.logState.selectedEventIds.empty() && !selected(entry.eventId)) continue;
      copied += ComposeLogLine(entry) + L"\r\n";
      if (!entry.metadata.empty()) copied += L"    metadata: " + entry.metadata + L"\r\n";
    }
    if (copied.empty()) {
      SetToast(L"No log records selected");
    } else {
      CopyToClipboard(copied);
      SetToast(state_.logState.selectedEventIds.empty()
        ? L"Copied current session records" : L"Copied selected records");
    }
  }
}

bool MonixApp::HitTestLogToolbar(const RECT& clientRect, POINT point) {
  auto r = LogToolbarRects(clientRect);
  if (PtInRect(&r.clear, point)) {
    ApplyLogToolbarAction(0);
    return true;
  }
  if (PtInRect(&r.pause, point)) {
    ApplyLogToolbarAction(1);
    return true;
  }
  if (PtInRect(&r.search, point)) {
    ApplyLogToolbarAction(2);
    return true;
  }
  if (PtInRect(&r.json, point)) {
    ApplyLogToolbarAction(3);
    return true;
  }
  if (PtInRect(&r.csv, point)) {
    ApplyLogToolbarAction(4);
    return true;
  }
  if (PtInRect(&r.copy, point)) {
    ApplyLogToolbarAction(5);
    return true;
  }
  return false;
}

bool MonixApp::HitTestLogFilters(const RECT& clientRect, POINT point) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  auto rects = LogFilterRects(clientRect);
  const std::array<LogFilter, 6> filters = {
    LogFilter::All, LogFilter::Warn, LogFilter::Net,
    LogFilter::Crit, LogFilter::Err, LogFilter::Kernel
  };
  for (std::size_t i = 0; i < 6; ++i) {
    if (PtInRect(&rects[i], point)) {
      state_.logState.activeFilter = filters[i];
      state_.logState.scroll = 0;
      return true;
    }
  }
  return false;
}

void MonixApp::ShowSelectedLogDetails(HWND hwnd) {
  std::lock_guard<std::recursive_mutex> lock(stateMutex_);
  const auto& entries = state_.logState.VisibleEntries();
  const LogEntry* selected = nullptr;
  for (const auto& entry : entries) {
    if (entry.eventId == state_.logState.selectedEventId) {
      selected = &entry;
      break;
    }
  }
  if (!selected && !entries.empty()) selected = &entries.back();
  if (!selected) {
    SetToast(L"No event selected");
    return;
  }

  std::wstring report;
  report += L"MONIX / EVENT DETAILS\r\n";
  report += L"================================================\r\n";
  report += L"Timestamp : " + selected->fullTimestamp + L"\r\n";
  report += L"Severity  : " + selected->severity + L"\r\n";
  report += L"Source    : " + selected->domain + L"\r\n";
  report += std::wstring(L"Module    : ") + (selected->module.empty() ? L"N/A" : selected->module) + L"\r\n";
  report += std::wstring(L"Service   : ") + (selected->service.empty() ? L"N/A" : selected->service) + L"\r\n";
  report += L"Event ID  : ";
  if (selected->severity == L"WARNING" || selected->severity == L"WARN" ||
      selected->severity == L"ERROR") report += std::to_wstring(selected->eventId);
  else report += L"N/A";
  report += L"\r\nSequence  : " + std::to_wstring(selected->sequenceId) + L"\r\n";
  report += L"Process   : " + std::to_wstring(selected->processId) + L"\r\n";
  report += L"Thread    : " + std::to_wstring(selected->threadId) + L"\r\n";
  report += std::wstring(L"Event type: ") + EventTypeName(selected->eventType) + L"\r\n";
  report += L"Session   : " + selected->sessionId + L"\r\n";
  report += L"\r\nMESSAGE\r\n------------------------------------------------\r\n";
  report += selected->message + L"\r\n";
  report += L"\r\nMETADATA\r\n------------------------------------------------\r\n";
  report += selected->metadata.empty() ? L"(none)" : selected->metadata;
  if (state_.logState.demoMode) report += L"\r\n\r\nNOTICE: SYNTHETIC DEMO RECORD";
  MessageBoxW(hwnd, report.c_str(), L"MONIX | EVENT DETAILS", MB_OK | MB_ICONINFORMATION);
}
