# Monix sanitation batch - 2026-11-20

## Scope

This batch addresses two concrete defects: the misclassified Win32 static window procedure and unsynchronized process-collector state/callback dispatch.

## Changes

### Win32 application ownership

- Moved `src/windows/application/TelemetryThread.cpp` to `src/windows/application/platform/win32/StaticWindowProcedure.cpp`. The old translation unit only implemented `MonixApp::StaticWndProc`; the actual telemetry worker remains under `telemetry/runtime/TelemetryThread.cpp`.
- Removed unrelated telemetry, logging, crash, and snapshot includes from the moved translation unit. It now includes only `MonixApp.hpp`.
- Added defensive handling for `WM_NCCREATE`: a null creation structure or null `lpCreateParams` aborts creation rather than dereferencing a null application pointer.
- Checked the `SetWindowLongPtrW` result with the zero-return / last-error pattern before publishing the application pointer into `GWLP_USERDATA`.
- Updated `runtime/build.ps1` to pick up the file through recursive `platform/win32` discovery and removed the obsolete `native_TelemetryThreadRoot` object from the explicit link list.

### Process collector synchronization

- Added a mutex-protected `trackingStats()` snapshot so tracked-process and initial-snapshot counts are read consistently.
- Synchronized collector state reads and callback replacement with the collector mutex.
- Changed polling to collect pending events while holding the state mutex, then invoke callbacks after releasing it. This prevents callbacks that query collector state from deadlocking and avoids calling user code while internal state is locked.
- Reset collector tracking state at start/stop boundaries and added thread-start exception cleanup.
- Prevented restart while the collector is running, stopping, or its previous polling thread remains joinable.
- Strengthened process lifecycle tests to verify actual Started/Terminated events from fixture processes and to exercise callback re-entry into `trackingStats()`.

## Validation

- Baseline Quick QA before the sanitation changes: run `20261120-175333-384`; **969 PASS, 0 FAIL, 73 SKIPPED, 0 BLOCKED, 0 ERROR**.
- An intermediate Quick run exposed two Process failures: the initial-snapshot-origin test and a host-load-sensitive 100-snapshot timing test. The five-second performance threshold was not weakened.
- Final build after all source changes: **PASS**; 1 stale unit compiled (`ProcessCollector.cpp`), **0 compiler warnings**, link succeeded, and `runtime/build/Monix.exe` was produced (6,042 KB). The optional `rcedit` utility was not installed, so post-build icon stamping was skipped; this did not fail the build.
- Final Quick QA: run `20261120-194213-586`; **969 PASS, 0 FAIL, 73 SKIPPED, 0 BLOCKED, 0 ERROR**, duration **44.13 s**.
- Quick QA build lane exited **0**. Native core records: 987; shader records: 18; Vulkan records: 0; Legacy records: 26.
- `KernelSelfTest/PROCESS/Rapid Process: 100 snapshots`: **PASS, 2,683.797 ms**.
- `KernelSelfTest/PROCESS/Process appearing after snapshot`: **PASS, 782.364 ms**.
- `KernelSelfTest/PROCESS/Process disappearing: terminated`: **PASS, 968.352 ms**.
- `KernelSelfTest/PROCESS/Initial snapshot: origin is initial`: **PASS, 526.327 ms**.
- `git diff --check`: **PASS**; only Git line-ending normalization notices were reported for existing Windows-CRLF files.

## Scope limits

- This batch does not claim full architectural decoupling of `MonixApp`.
- No UI behavior or telemetry cadence was intentionally changed.
- The null-context Win32 creation path is guarded in code, but automated Win32 UI end-to-end coverage is not available in the current QA environment.
- Quick QA is a targeted regression profile, not a complete release-clearance run; it skips extended, Vulkan, and hardware-specific cases.
