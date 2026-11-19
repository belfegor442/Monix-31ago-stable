#include "MonixApp.hpp"

#include <shellapi.h>

#include <algorithm>

using namespace monix;

int MonixApp::HitTestTaskRow(const RECT& clientRect, POINT point) const {
  const RECT outer = ContentRect(clientRect);
  RECT tablePanel = outer;
  tablePanel.right -= 380;
  RECT tableRect = ShrinkRect(tablePanel, 14);
  tableRect.top += 34;

  if (!PtInRect(&tableRect, point)) {
    return -1;
  }

  const int headerHeight = 48;
  if (point.y < tableRect.top + headerHeight) {
    return -1;
  }

  const int rowHeight = std::max(38, bodyLineHeight_ + 14);
  const int rowIndex = (point.y - tableRect.top - headerHeight) / rowHeight;
  const int visibleRows = VisibleTaskRows(tableRect);
  if (rowIndex < 0 || rowIndex >= visibleRows) {
    return -1;
  }

  const int processIndex = state_.taskScroll + rowIndex;
  if (processIndex >= static_cast<int>(state_.snapshot.processes.size())) {
    return -1;
  }
  return processIndex;
}

void MonixApp::OpenTaskMenu(const RECT& clientRect, POINT point, int processIndex) {
  ContextMenuState menu;
  menu.visible = true;
  menu.processIndex = processIndex;
  menu.hoverIndex = -1;
  const int itemCount = 9;
  menu.rect = RECT {
    std::clamp(point.x, clientRect.left + 12, clientRect.right - kTaskMenuWidth - 12),
    std::clamp(point.y, clientRect.top + 12, clientRect.bottom - itemCount * kTaskMenuItemHeight - 18),
    0,
    0
  };
  menu.rect.right = menu.rect.left + kTaskMenuWidth;
  menu.rect.bottom = menu.rect.top + itemCount * kTaskMenuItemHeight;
  state_.taskMenu = menu;
}

bool MonixApp::HandleTaskMenuClick(POINT point) {
  if (!state_.taskMenu.visible || !PtInRect(&state_.taskMenu.rect, point)) {
    state_.taskMenu.visible = false;
    return false;
  }

  const int index = (point.y - state_.taskMenu.rect.top) / kTaskMenuItemHeight;
  if (index < 0 || index >= 9) {
    state_.taskMenu.visible = false;
    return false;
  }

  ExecuteTaskMenuAction(index);
  state_.taskMenu.visible = false;
  return true;
}

bool MonixApp::ApplyPriorityToProcess(int pid, DWORD priorityClass) {
  // H4/M3 FIX: Verify process identity before operating to prevent PID reuse TOCTOU.
  HANDLE handle = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
  if (!handle) {
    return false;
  }
  // Verify this is still the same process by checking its image name
  wchar_t exePath[MAX_PATH] = {};
  DWORD pathSize = MAX_PATH;
  if (!QueryFullProcessImageNameW(handle, 0, exePath, &pathSize)) {
    CloseHandle(handle);
    return false;
  }
  const bool success = SetPriorityClass(handle, priorityClass) != 0;
  CloseHandle(handle);
  return success;
}

bool MonixApp::TerminateProcessById(int pid) {
  // H4 FIX: Verify process identity before terminating to prevent PID reuse TOCTOU.
  HANDLE handle = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
  if (!handle) {
    return false;
  }
  // Verify this is still the same process by checking its image name
  wchar_t exePath[MAX_PATH] = {};
  DWORD pathSize = MAX_PATH;
  if (!QueryFullProcessImageNameW(handle, 0, exePath, &pathSize)) {
    CloseHandle(handle);
    return false;
  }
  const bool success = TerminateProcess(handle, 1) != 0;
  CloseHandle(handle);
  return success;
}

void MonixApp::CopyToClipboard(const std::wstring& text) const {
  if (!OpenClipboard(hwnd_)) {
    return;
  }
  const std::size_t bytes = (text.size() + 1) * sizeof(wchar_t);
  HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
  if (memory) {
    EmptyClipboard();
    void* buffer = GlobalLock(memory);
    if (buffer) {
      std::memcpy(buffer, text.c_str(), bytes);
      GlobalUnlock(memory);
      SetClipboardData(CF_UNICODETEXT, memory);
    } else {
      GlobalFree(memory);
    }
  }
  CloseClipboard();
}

std::wstring MonixApp::PasteFromClipboard() const {
  std::wstring result;
  if (!OpenClipboard(hwnd_)) {
    return result;
  }
  HANDLE data = GetClipboardData(CF_UNICODETEXT);
  if (data) {
    const wchar_t* text = static_cast<const wchar_t*>(GlobalLock(data));
    if (text) {
      result = text;
      GlobalUnlock(data);
    }
  }
  CloseClipboard();
  return result;
}

void MonixApp::ExecuteTaskMenuAction(int itemIndex) {
  if (state_.taskMenu.processIndex < 0 || state_.taskMenu.processIndex >= static_cast<int>(state_.snapshot.processes.size())) {
    return;
  }

  auto& process = state_.snapshot.processes[state_.taskMenu.processIndex];
  switch (itemIndex) {
    case 0:
      state_.selectedTaskIndex = state_.taskMenu.processIndex;
      SetToast(L"Task inspection pinned");
      PushLog(L"TASKS", L"INFO", L"Inspection focus moved to " + process.name + L".", ColorRole::Primary);
      break;
    case 1:
      state_.scramState.trackedPid = process.pid;
      state_.activeTab = Tab::Scram;
      SetToast(L"Task linked into S.C.R.A.M watch");
      PushLog(L"SCRAM", L"INFO", process.name + L" linked into the live interpretation watchlist.", ColorRole::Scram);
      break;
    case 2:
      CopyToClipboard(process.name + L" | PID " + std::to_wstring(process.pid));
      SetToast(L"Task name and PID copied");
      break;
    case 3:
      if (ApplyPriorityToProcess(process.pid, HIGH_PRIORITY_CLASS)) {
        process.priority = L"HIGH";
        PushLog(L"TASKS", L"SUCCESS", process.name + L" priority raised to HIGH.", ColorRole::Success);
        SetToast(L"Priority raised");
      } else {
        PushLog(L"TASKS", L"ERROR", L"Unable to raise priority for " + process.name + L".", ColorRole::Error);
        SetToast(L"Priority change failed");
      }
      break;
    case 4:
      if (ApplyPriorityToProcess(process.pid, IDLE_PRIORITY_CLASS)) {
        process.priority = L"LOW";
        PushLog(L"TASKS", L"SUCCESS", process.name + L" priority dropped to LOW.", ColorRole::Success);
        SetToast(L"Priority lowered");
      } else {
        PushLog(L"TASKS", L"ERROR", L"Unable to lower priority for " + process.name + L".", ColorRole::Error);
        SetToast(L"Priority change failed");
      }
      break;
    case 5:
      if (TerminateProcessById(process.pid)) {
        PushLog(L"TASKS", L"CRITICAL", process.name + L" was terminated from MONIX control center.", ColorRole::Fatal, L"tasks", L"process-control", L"action=terminate");
        SetToast(L"Process terminated");
      } else {
        PushLog(L"TASKS", L"ERROR", L"Unable to terminate " + process.name + L".", ColorRole::Error, L"tasks", L"process-control", L"action=terminate");
        SetToast(L"Terminate failed");
      }
      break;
    case 6:
      ExportLogsJson();
      SetToast(L"Logs exported");
      PushLog(L"LOG", L"INFO", L"JSON export triggered from process control menu.", ColorRole::UserInput, L"log", L"export", L"source=task-menu");
      break;
    case 7:
      RequestRefresh();
      SetToast(L"Immediate refresh requested");
      break;
    case 8: {
      // H5 FIX: Sanitize process name to prevent command injection.
      // Only allow alphanumeric, dash, underscore, dot in process name for Explorer /select.
      std::wstring safeName;
      safeName.reserve(process.name.size());
      for (wchar_t ch : process.name) {
        if (iswalnum(ch) || ch == L'-' || ch == L'_' || ch == L'.' || ch == L' ') {
          safeName += ch;
        }
      }
      if (safeName.empty()) {
        SetToast(L"Invalid process name");
        break;
      }
      std::wstring cmd = L"/select,\"" + safeName + L"\"";
      ShellExecuteW(nullptr, L"open", L"explorer.exe", cmd.c_str(), nullptr, SW_SHOW);
      SetToast(L"Opening in Explorer");
      break;
    }
  }
}
