#include "MonixApp.hpp"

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
  switch (idx) {
    case 0: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (logManager_) {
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
      state_.logState.scroll = 0;
      SetToast(L"Logs cleared");
      break;
    }
    case 1: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      state_.logState.livePaused = !state_.logState.livePaused;
      SetToast(state_.logState.livePaused ? L"Live logs paused" : L"Live logs resumed");
      break;
    }
    case 2:
      SetToast(L"Search: use Ctrl+F to search logs");
      break;
    case 3:
      ExportLogsJson();
      SetToast(L"Exported logs as JSON");
      break;
    case 4:
      ExportLogsCsv();
      SetToast(L"Exported logs as CSV");
      break;
    case 5: {
      std::lock_guard<std::recursive_mutex> lock(stateMutex_);
      if (!state_.logState.entries.empty()) {
        std::wstring all;
        for (const auto& e : state_.logState.entries) {
          all += ComposeLogLine(e) + L"\r\n";
        }
        CopyToClipboard(all);
        SetToast(L"Copied all logs to clipboard");
      }
      break;
    }
    default:
      break;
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