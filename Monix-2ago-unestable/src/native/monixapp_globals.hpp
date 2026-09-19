#pragma once
#include <atomic>
#include <string>
#include <windows.h>

extern std::atomic<const char*> g_phase;
extern std::atomic<DWORD> g_telTid;

std::string GetCrashLogPath();
LONG CALLBACK CrashVehHandler(EXCEPTION_POINTERS* ep);
