# Monix Stabilization Audit

**Detailed report:** [MONIX_STABILIZATION_REPORT_2026-10-01.md](reports/MONIX_STABILIZATION_REPORT_2026-10-01.md). This report consolidates findings, applied changes, issue tracking, residual risks, and required validation steps.

## Scope

This branch is a stabilization pass over the native Windows runtime. New product features and the auto-updater are intentionally out of scope.

## Fixed in this pass

- Restored the complete legacy `Snapshot` schema after a validity-marker change had accidentally removed its fields and struct preamble; the validity markers are now additive rather than destructive.

- Security collector outputs are reset before collection, preventing stale values on API failures and preventing `uacConsentProcesses` from accumulating across calls.
- OS/kernel collector outputs (driver inventory, handle/object counts, page-fault delta and I/O counters) are reset before queries so failed native API calls do not publish values copied from a prior snapshot.

- MonixApp::GetConfig() now returns a configuration snapshot by value. The previous implementation returned a reference after releasing configMutex_, which allowed a concurrent reload/mutation to race with telemetry/UI readers.
- Telemetry shutdown now waits for the worker to actually terminate before closing its handle and allowing MonixApp destruction to continue. This closes a use-after-free path after the previous 10-second grace period.
- Telemetry startup now detects _beginthreadex failure and records an explicit runtime error instead of leaving the application in a running-without-worker state.
- Snapshot::collectedAtWallMs now stores Unix wall-clock milliseconds derived from GetSystemTimeAsFileTime. It previously stored GetTickCount64() (system uptime) under a wall-clock field name.
- Config saving now derives the set of registry-owned keys from GetSettingsRegistry() instead of a stale hard-coded allowlist, preventing duplicate registry settings from being preserved as unknown extras.
- Live config reload now reapplies supported runtime settings to the log manager, notification queue, sound player, and frame timer instead of only replacing the Config struct.
- Config reload and config save use a copied `Config` snapshot; history trimming receives the copied capacity rather than reading `config_` without synchronization.
- Snapshot polling reads `session.sampleCount`, `hasPreviousSnapshot`, and the previous thread count under `stateMutex_`, then uses those local values for the polling cycle.
- The process and network-flow lists are cleared before each enumeration; copying the previous snapshot and appending current entries would otherwise duplicate them on every poll.
- CPU, RAM, disk, network, and process samples now reset per-tick validity markers before collection; the consumer uses those markers for collector health. Network diagnostics mark validity only when adapter enumeration or ping/DNS probing succeeds.
- Thermal telemetry now carries an explicit `thermalSampled` marker. Health, anomaly baselines, risk scoring, and threshold-crossing alerts no longer treat a value copied from the previous snapshot as a freshly collected thermal sample.
- Notification queue settings are normalized; a non-positive stack size disables queued notifications, invalid short durations are clamped, and overflowing stacks retain the newest alerts.
- Removed an empty per-process handle-count query whose result was discarded.
- Serialized normal UI event handling with stateMutex_ so input/render paths cannot race the telemetry worker over AppState containers; WM_DESTROY remains outside the lock because shutdown waits for the worker.
- Removed obsolete telemetry implementations that were not part of the active runtime path:
  - SnapshotStubs.cpp (duplicate legacy PollSnapshot() implementation)
  - ThresholdDetector
  - SnapshotChangeDetector
- Removed only the corresponding build-script entries for those removed implementations.
- Kept EntityTracker because ProcessChangeDetector actively owns and uses it.
- Kept CorrelationEngine and StateStore because PipelineOrchestrator actively uses them; they must not be classified as dead code.

## Deliberately not claimed yet

The branch has not been compiled with the Windows Visual Studio toolchain in this environment. The changes therefore require a real Windows build and test run before being treated as release-ready.

## Next audit targets

1. Telemetry collector validity/staleness semantics beyond the thermal cadence fix.
2. AppState synchronization between UI and telemetry threads.
3. Renderer resource lifecycle and shutdown ordering.
4. Configuration serialization/defaults versus runtime settings.
5. Error paths that silently fall back to stale snapshot values.
6. End-to-end test coverage for startup, telemetry loss, configuration reload, renderer fallback, and shutdown.
7. Build-script source/object consistency.

## Dead-code rule

A component is removed when it is not on the active runtime/build path, duplicates an active implementation, and has no demonstrated unique behavior worth restoring. Components with a unique useful behavior are integrated and tested before being retained.
