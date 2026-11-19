#pragma once

#include <windows.h>
#include <cstdint>

namespace monix {

LONG CALLBACK CrashVehHandler(EXCEPTION_POINTERS* ep);
void InstallTerminateHandler();

} // namespace monix
