#include "CrashHandler.hpp"

#include "../TelemetryInternal.hpp"

#include <dbghelp.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

#pragma comment(lib, "dbghelp.lib")

namespace monix {

using monix::internal::g_phase;
using monix::internal::g_telTid;
using monix::internal::GetCrashLogPath;

static std::string GetMinidumpPath() {
  char tempPath[MAX_PATH];
  if (GetTempPathA(MAX_PATH, tempPath)) {
    return std::string(tempPath) + "monix_crash.dmp";
  }
  return "C:\\Windows\\Temp\\monix_crash.dmp";
}

static void WriteMinidump(EXCEPTION_POINTERS* ep) {
  const std::string dumpPath = GetMinidumpPath();
  HANDLE file = CreateFileA(dumpPath.c_str(),
    GENERIC_WRITE, FILE_SHARE_READ, nullptr,
    CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) {
    return;
  }
  MINIDUMP_EXCEPTION_INFORMATION exInfo {};
  exInfo.ThreadId = GetCurrentThreadId();
  exInfo.ExceptionPointers = ep;
  exInfo.ClientPointers = FALSE;
  const BOOL ok = MiniDumpWriteDump(
    GetCurrentProcess(),
    GetCurrentProcessId(),
    file,
    MiniDumpWithIndirectlyReferencedMemory,
    ep ? &exInfo : nullptr,
    nullptr,
    nullptr);
  (void)ok;
  CloseHandle(file);
}

static std::atomic<bool> g_dumpWritten{false};

// Codes that are raised by the OS or the debugger and never indicate a fault
// in this process. 0x4001xxxx is the DBG facility: OutputDebugStringA/W raises
// 0x40010006 (DBG_PRINTEXCEPTION_C), which the renderer_vk error macros hit on
// every failed vkResult. Dumping those wrote a minidump on every launch and
// consumed the one-shot g_dumpWritten latch, hiding a later real crash.
// Language exceptions are benign too: whether they reach a caller's catch or
// std::terminate is decided after this handler returns.
static bool IsBenignException(DWORD code) {
  if ((code & 0xFFFF0000u) == 0x40010000u) return true;
  switch (code) {
    case 0x80000003:  // EXCEPTION_BREAKPOINT
    case 0x80000004:  // EXCEPTION_SINGLE_STEP
    case 0xE06D7363:  // C++ exception, reported by InstallTerminateHandler if uncaught
    case 0xE0434352:  // CLR exception
      return true;
    default:
      return false;
  }
}

LONG CALLBACK CrashVehHandler(EXCEPTION_POINTERS* ep) {
  if (ep && ep->ExceptionRecord) {
    const DWORD code = ep->ExceptionRecord->ExceptionCode;
    if (IsBenignException(code)) {
      return EXCEPTION_CONTINUE_SEARCH;
    }
    const char* name = "UNKNOWN";
    switch (code) {
      case 0xC0000005: name = "ACCESS_VIOLATION"; break;
      case 0xC00000FD: name = "STACK_OVERFLOW"; break;
      case 0xC000013A: name = "TERMINATION"; break;
      case 0xC0000374: name = "HEAP_CORRUPTION"; break;
      case 0xE06D7363: name = "CPP_EXCEPTION"; break;
      case 0xE0434352: name = "CLR_EXCEPTION"; break;
      case 0x80000003: name = "BREAKPOINT"; break;
      case 0xC0000008: name = "INVALID_HANDLE"; break;
      case 0xC000000D: name = "INVALID_PARAMETER"; break;
      case 0xC0000088: name = "NOT_ENOUGH_MEMORY"; break;
    }
    HANDLE h = CreateFileA(GetCrashLogPath().c_str(),
      GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
      OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
      SetFilePointer(h, 0, nullptr, FILE_END);
      char buf[512];
      auto addr = reinterpret_cast<uintptr_t>(ep->ExceptionRecord->ExceptionAddress);
      auto base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
      auto offset = addr - base;
      const char* phase = g_phase.load();
      DWORD crashTid = GetCurrentThreadId();
      DWORD telTid = g_telTid.load();
      int len = snprintf(buf, sizeof(buf), "VEH CODE=0x%08X (%s) Phase=%s Addr=0x%llx Offset=0x%llx TID=%lu TelTID=%lu\n",
        (unsigned)code, name, phase ? phase : "?",
        (unsigned long long)addr, (unsigned long long)offset,
        (unsigned long)crashTid, (unsigned long)telTid);
      if (len > 0 && static_cast<size_t>(len) < sizeof(buf)) {
        DWORD written = 0;
        WriteFile(h, buf, static_cast<DWORD>(len), &written, nullptr);
      }
      FlushFileBuffers(h);
      CloseHandle(h);
    }
    bool expected = false;
    if (g_dumpWritten.compare_exchange_strong(expected, true)) {
      WriteMinidump(ep);
    }
    return EXCEPTION_CONTINUE_SEARCH;
  }
  return EXCEPTION_CONTINUE_SEARCH;
}

// The VEH cannot see the difference between a C++ exception that is about to be
// caught by a caller and one that reaches std::terminate, and dumping the first
// one seen would latch g_dumpWritten and hide a later real fault. Language
// exceptions are therefore skipped above and reported here instead, which is the
// only place an uncaught one is observable.
void InstallTerminateHandler() {
  std::set_terminate([] {
    HANDLE h = CreateFileA(GetCrashLogPath().c_str(),
      GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
      OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
      SetFilePointer(h, 0, nullptr, FILE_END);
      const char* phase = g_phase.load();
      char buf[256];
      int len = snprintf(buf, sizeof(buf), "UNCAUGHT_CPP_EXCEPTION Phase=%s TID=%lu\n",
        phase ? phase : "?", (unsigned long)GetCurrentThreadId());
      if (len > 0 && static_cast<size_t>(len) < sizeof(buf)) {
        DWORD written = 0;
        WriteFile(h, buf, static_cast<DWORD>(len), &written, nullptr);
      }
      CloseHandle(h);
    }
    bool expected = false;
    if (g_dumpWritten.compare_exchange_strong(expected, true)) {
      WriteMinidump(nullptr);
    }
    std::abort();
  });
}

} // namespace monix
