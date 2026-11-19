#include "MonixApp.hpp"
#include "updater/Version.hpp"

#include <algorithm>

using namespace monix;

bool MonixApp::HandleDevShellChar(HWND hwnd, WPARAM wParam) {
  if (!state_.devShell.active) {
    return false;
  }
  if (wParam == 8) {
    if (!state_.devShell.input.empty()) state_.devShell.input.pop_back();
  } else if (wParam >= 32 && wParam != 127 && state_.devShell.input.size() < 200) {
    state_.devShell.input += static_cast<wchar_t>(wParam);
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return true;
}

void MonixApp::ExecuteDevCommand(const std::wstring& cmd) {
  if (cmd == L"help") {
    state_.devShell.history.push_back(L"Commands: help, status, version, processes, scram, clear, config, log, uptime, memory, fps, theme, font");
  } else if (cmd == L"status") {
    wchar_t buf[256];
    double ramPct = (state_.snapshot.ramTotalBytes > 0) ?
      (static_cast<double>(state_.snapshot.ramUsedBytes) / state_.snapshot.ramTotalBytes * 100.0) : 0.0;
    _snwprintf_s(buf, 256, L"CPU: %.0f%%  RAM: %.0f%%  Risk: %.0f  Procs: %d",
      state_.snapshot.cpuPct, ramPct, state_.scramState.smoothedRisk,
      static_cast<int>(state_.snapshot.processes.size()));
    state_.devShell.history.push_back(buf);
  } else if (cmd == L"version") {
    state_.devShell.history.push_back(L"MONIX v" MONIX_VERSION_W " (C++20, Vulkan + OpenGL)");
  } else if (cmd == L"processes") {
    for (const auto& p : state_.snapshot.processes) {
      if (p.cpuPct >= 5.0 || p.ramBytes > 100000000) {
        wchar_t buf[256];
        _snwprintf_s(buf, 256, L"  %s [PID %d] CPU %.0f%% RAM %lluMB",
          p.name.c_str(), p.pid, p.cpuPct, static_cast<unsigned long long>(p.ramBytes / 1048576));
        state_.devShell.history.push_back(buf);
      }
    }
  } else if (cmd == L"scram") {
    wchar_t buf[256];
    _snwprintf_s(buf, 256, L"SCRAM risk=%d severity=%d smoothed=%.1f",
      state_.scramState.riskScore, state_.scramState.currentSeverity, state_.scramState.smoothedRisk);
    state_.devShell.history.push_back(buf);
  } else if (cmd == L"clear") {
    state_.devShell.history.clear();
  } else if (cmd == L"config") {
    wchar_t buf[256];
    _snwprintf_s(buf, 256, L"interval=%dms theme=%d loglevel=%d notifications=%s",
      config_.telemetryIntervalMs, config_.themeMode, config_.logLevel,
      config_.notificationsEnabled ? L"on" : L"off");
    state_.devShell.history.push_back(buf);
  } else if (cmd == L"log") {
    for (int i = std::max(0, static_cast<int>(state_.logState.entries.size()) - 10); i < static_cast<int>(state_.logState.entries.size()); ++i) {
      state_.devShell.history.push_back(ComposeLogLine(state_.logState.entries[i]));
    }
  } else if (cmd == L"uptime") {
    ULONGLONG ms = GetTickCount64();
    wchar_t buf[128];
    _snwprintf_s(buf, 128, L"Uptime: %llum %llum %llus", ms / 3600000, (ms / 60000) % 60, (ms / 1000) % 60);
    state_.devShell.history.push_back(buf);
  } else if (cmd == L"memory") {
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    GlobalMemoryStatusEx(&mem);
    wchar_t buf[256];
    _snwprintf_s(buf, 256, L"RAM: %lluMB / %lluMB (%.0f%%)  PageFile: %lluMB",
      (mem.ullTotalPhys - mem.ullAvailPhys) / 1048576, mem.ullTotalPhys / 1048576, static_cast<double>(mem.dwMemoryLoad),
      mem.ullTotalPageFile / 1048576);
    state_.devShell.history.push_back(buf);
  } else if (cmd == L"fps") {
    wchar_t buf[256];
    _snwprintf_s(buf, 256, L"Frame: %.2fms (render %.2fms, present %.2fms)  ~%.0f fps",
      state_.snapshot.frameTimeMs, state_.snapshot.frameRenderMs, state_.snapshot.framePresentMs,
      state_.snapshot.frameTimeMs > 0.01 ? 1000.0 / state_.snapshot.frameTimeMs : 0.0);
    state_.devShell.history.push_back(buf);
  } else if (cmd == L"theme") {
    static const wchar_t* kThemeNames[] = { L"Dark", L"Light", L"System", L"Core Monitor", L"Windows 98", L"Modern" };
    const int mode = config_.themeMode;
    wchar_t buf[256];
    if (mode >= 0 && mode < 6) {
      _snwprintf_s(buf, 256, L"theme=%d (%ls)  interval=%dms", mode, kThemeNames[mode], config_.telemetryIntervalMs);
    } else {
      _snwprintf_s(buf, 256, L"theme=%d  interval=%dms", mode, config_.telemetryIntervalMs);
    }
    state_.devShell.history.push_back(buf);
  } else if (cmd == L"font") {
    if (!paths_.fontList.empty() && state_.currentFontIndex >= 0 &&
        state_.currentFontIndex < static_cast<int>(paths_.fontList.size())) {
      const auto& font = paths_.fontList[state_.currentFontIndex];
      wchar_t buf[256];
      _snwprintf_s(buf, 256, L"Font: %ls (%ls)  [%d/%d]",
        font.displayName.c_str(), font.faceName.c_str(),
        state_.currentFontIndex + 1, static_cast<int>(paths_.fontList.size()));
      state_.devShell.history.push_back(buf);
    } else {
      state_.devShell.history.push_back(L"No fonts available");
    }
  } else if (!cmd.empty()) {
    state_.devShell.history.push_back(L"Unknown command: " + cmd);
  }
}

bool MonixApp::HandleDevShellKey(HWND hwnd, WPARAM wParam, bool ctrlHeld, bool shiftHeld, bool altHeld) {
  if (ctrlHeld && shiftHeld && altHeld && wParam == VK_F5) {
    state_.devShell.active = !state_.devShell.active;
    if (state_.devShell.active && state_.devShell.history.empty()) {
      state_.devShell.history.push_back(L"MONIX DevShell v3.1.0 \u2014 type 'help' for commands");
      state_.devShell.history.push_back(std::wstring(45, L'\u2500'));
    }
    SetToast(state_.devShell.active ? L"DevShell: ON (Ctrl+Shift+Alt+F5)" : L"DevShell: OFF");
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (!state_.devShell.active) {
    return false;
  }
  if (wParam == VK_ESCAPE) {
    state_.devShell.active = false;
    SetToast(L"DevShell: OFF");
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (ctrlHeld && wParam == 'V') {
    const std::wstring pasted = PasteFromClipboard();
    for (const wchar_t ch : pasted) {
      if (ch >= 32 && ch != 127 && state_.devShell.input.size() < 200) {
        state_.devShell.input += ch;
      }
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (wParam == VK_RETURN) {
    std::wstring cmd = state_.devShell.input;
    state_.devShell.history.push_back(L"> " + cmd);
    state_.devShell.input.clear();
    ExecuteDevCommand(cmd);
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (wParam == VK_BACK) {
    if (!state_.devShell.input.empty()) state_.devShell.input.pop_back();
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (wParam == VK_UP) {
    if (state_.devShell.scrollOffset > 0) state_.devShell.scrollOffset--;
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  if (wParam == VK_DOWN) {
    state_.devShell.scrollOffset++;
    InvalidateRect(hwnd, nullptr, FALSE);
    return true;
  }
  InvalidateRect(hwnd, nullptr, FALSE);
  return true;
}
