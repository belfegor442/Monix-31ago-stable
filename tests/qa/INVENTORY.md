# Monix test inventory and coverage map

Audit baseline: 17 November 2026. This inventory was derived from the current repository tree and test registrations, not from the historical BUG_AUDIT.md. Test counts in a run report are the test records actually emitted by the runners; source-file counts are not treated as test counts.

## Current test sources

The current tests tree contains 41 C++ source/header files.

### Core suite sources

| Area | Source files | Main responsibilities |
|---|---|---|
| Events | tests/core/events/EventCoreTests.cpp | EventId, event types, metadata, builders, factories, serialization/deserialization, error handling, concurrent ID generation and microbenchmarks |
| Event bus | tests/core/eventbus/EventBusTests.cpp | Publish/subscribe, filtering, retries, dead-letter handling, shutdown, restart, backpressure |
| Validation | tests/core/validation/ValidationTests.cpp | Schema/structural/semantic validation, integrity, pipeline, quarantine, metrics |
| Universal | tests/core/universal/UniversalTests.cpp | Shared types and cross-platform primitives |
| Collector base/config | tests/core/collectors/CollectorTests.cpp and CollectorConfigTests.cpp | Lifecycle, state, registration, configuration, error isolation |
| Camera / circuit / rules | tests/core/collectors/camera/Phases30_33Tests.cpp; tests/core/collectors/circuit/Phases23_26Tests.cpp; tests/core/collectors/ruleengine/Phases40_44Tests.cpp | Detection contexts, circuit behavior, rule evaluation and risk logic |
| Filesystem | tests/core/collectors/filesystem/FilesystemTests.cpp and FilesystemScopeTests.cpp | Polling/native watcher behavior, file/directory events, scopes, deduplication, hashing, coalescing |
| Process | tests/core/collectors/process/ProcessCollectorTests.cpp | Windows process enumeration, snapshots, lifecycle and polling origin |
| Device/driver/network | tests/core/collectors/device/DeviceCollectorTests.cpp; tests/core/collectors/driver/DriverCollectorTests.cpp; tests/core/collectors/network/NetworkCollectorTests.cpp | Device/driver/network models and collectors |
| Sensor/service/session | tests/core/collectors/sensor/SensorCollectorTests.cpp; tests/core/collectors/service/ServiceCollectorTests.cpp; tests/core/collectors/usersession/UserSessionCollectorTests.cpp | Sensor thresholds/state, service collection, Windows session model |
| Snapshot/storage/script/health | tests/core/collectors/snapshot/SnapshotEngineTests.cpp; tests/core/collectors/storage/StorageCollectorTests.cpp; tests/core/collectors/script/ScriptCollectorTests.cpp; tests/core/collectors/health/HealthTests.cpp | Snapshot lifecycle, storage, script metadata and collector health |
| Fault injection / stress phases | tests/core/collectors/failureinject/Phases45_49Tests.cpp; tests/core/collectors/storm/Phases27_29Tests.cpp; tests/core/collectors/storage/Phases34_39Tests.cpp | Failure injection, event storms, storage phase tests |
| Diagnostics utilities | tests/core/collectors/driver/driver_api_timing.cpp; driver_timing.cpp; name_check.cpp; tests/core/collectors/service/diag_test.cpp; enum_test.cpp | Standalone timing/diagnostic executables; these are not assumed to run inside Monix's unified test CLI |

### Windows and rendering suite sources

| Source | Responsibilities |
|---|---|
| tests/windows/renderer_vk/test_runtime.cpp | Vulkan device/instance/window, rendering passes, descriptor binding, resize, pixel checks and cleanup |
| tests/windows/renderer_vk/test_pipeline.cpp | Shader preset parsing, compilation, aliases, render-graph checks |
| tests/windows/thirdparty/CoreMonitorHitTests.cpp | Core Monitor hit-testing and UI geometry behavior |
| tests/windows/thirdparty/LibraryTests.cpp | Shared native library regression cases |
| tests/windows/thirdparty/SensorAsmTests.cpp | Real host CPUID/XGETBV comparisons against Monix's x64 CPU-identification assembly |
| tests/windows/thirdparty/TelemetryLoggingRegressionTests.cpp | Telemetry and logging regressions, including CLI argument parsing |
| tests/windows/thirdparty/ThemeManifestTests.cpp | Theme manifest/resource checks |
| tests/windows/thirdparty/doctest_runner.cpp | Existing doctest implementation and runner; Monix test cases are executed serially |

### Test discovery and integration facts

- The project currently has 31 source files with standalone main() entry points under tests; they are separate executables or diagnostics, not automatically all executed by Monix.exe.
- The unified Windows executable links native core test registries for event, event-bus, validation, universal and collector groups.
- The unified legacy --test mode runs the existing pipeline, MegaDrive preset and doctest runners.
- The --test-vulkan mode runs the existing Vulkan runtime runner.
- Shader compilation/graph checks are part of the existing --test path.
- SensorAsmTests is compiled into the doctest runner; its assertions read CPUID/XGETBV from the host CPU. This does not validate temperature or GPU telemetry.

## Component-to-test map

| Production component | Existing evidence | QA level | Known gap |
|---|---|---|---|
| Core event models and serialization | EventCoreTests | Quick / Extended | Storage persistence and cross-version migration require separate scenarios |
| EventBus | EventBusTests | Quick / Extended | Production UI subscriber and long-duration queue soak |
| Validation and quarantine | ValidationTests and failure-injection phase suites | Quick / Extended | Fuzzing and exhaustive malformed-input campaign |
| Collector lifecycle/config | CollectorTests, CollectorConfigTests and collector suites | Quick / Extended | Broader real-device availability matrix |
| Filesystem watcher | FilesystemTests and FilesystemScopeTests | Quick / Extended | Native ReadDirectoryChangesW behavior under high-rate overflow and remote volumes |
| Process collector | ProcessCollectorTests | Quick / Extended | Large process churn, protected processes and permission matrix |
| Sensor core | SensorCollectorTests | Quick / Extended | Live thermal/GPU sensor provider cross-check and unavailable-sensor matrix |
| CPU identification assembly | SensorAsmTests using CPUID/XGETBV | Full / Hardware | Multiple CPU vendors/generations and virtualized hosts |
| Telemetry/logging | TelemetryLoggingRegressionTests and existing pipeline runner | Full | Long-duration persistence, crash/restart and data-volume soak |
| Theme/UI geometry | CoreMonitorHitTests, ThemeManifestTests | Full | Automated real window navigation, interaction and screenshot comparison |
| Vulkan renderer | test_runtime.cpp | Full / Extended | Validation layer is environment-dependent; device/driver matrix |
| Shader preset/render graph | test_pipeline.cpp and shader compiler test output | Full | More GPU/driver combinations and visual golden-image comparisons |
| Startup and CLI | CLI doctest regressions and main.cpp test modes | Quick / Full | Full graphical MonixApp login-to-close workflow |
| Hardware/system telemetry UI | No end-to-end sensor presentation test identified in current registry | Hardware | Real Windows/provider readings compared to independent APIs |

## Current categorization of requested QA areas

| Category | Current state | Evidence / limitation |
|---|---|---|
| Unit tests | Implemented in existing suites | Native registry, doctest and standalone suites |
| Integration tests | Partial | Event bus, collectors, telemetry/logging and pipeline integration |
| System tests | Partial | Native subsystem and Vulkan runtime modes; full application lifecycle not automated |
| End-to-end UI | BLOCKED | No UI Automation driver/harness in repository |
| Regression | Implemented for identified cases | CLI parser, filesystem directory polling and process polling regressions added/strengthened |
| Stress/concurrency | Partial | Existing large-count and concurrency cases; slow cases are selected in Extended |
| Failure testing | Partial | Existing failure-injection and error-handling suites |
| Performance | Partial | Existing microbenchmarks; no stable CPU/RAM/latency thresholds or profiling baseline |
| Memory/leak | BLOCKED | No leak instrumentation or soak harness |
| Security | Partial | Existing integrity, redaction, validation and failure-injection tests; no full security audit |
| Compatibility | BLOCKED | One Windows host only; no supported-version/hardware matrix |
| Rendering | Partial | Vulkan pass/resize/pixel tests; no full UI visual regression suite |
| Shaders | Implemented for existing preset suite | Shader parsing, compiler invocation and graph checks |
| Hardware | Partial | Actual CPUID/XGETBV CPU identification; live sensor and temperature accuracy unverified |
| Mutation testing | BLOCKED | No mutation tool or mutation run |
| Property-based testing | BLOCKED | No property-based runner |
| Fuzz testing | BLOCKED | No fuzz targets/corpus or bounded campaign |
| Flaky-test detection | Available in runner | Run repeated profiles with -Repeat N; only repetitions actually requested are assessed |
| Coverage | BLOCKED / unmeasured | No coverage instrumentation in current MSVC build |

Do not infer coverage percentages from source line count, test-file count, doctest count or registered test count. A BLOCKED item is a visible gap, not a pass.


## QA runner validation — 17 November 2026

The repository-native runner was executed on Windows 11 x64. Full run details, blocked capabilities and exact commands are recorded in [EXECUTION_REPORT.md](EXECUTION_REPORT.md).

| Profile | Run ID | PASS | FAIL | SKIPPED | BLOCKED | ERROR |
|---|---|---:|---:|---:|---:|---:|
| Quick (final, with build) | 20261117-235512-174 | 968 | 0 | 73 | 0 | 0 |
| Full | 20261117-230537-245 | 976 | 0 | 72 | 3 | 0 |
| Extended | 20261117-230708-429 | 1,040 | 0 | 4 | 7 | 0 |
| Hardware | 20261117-234344-618 | 1,041 | 0 | 1 | 9 | 0 |
| Release (final compiled executable) | 20261117-235623-106 | 1,041 | 0 | 1 | 9 | 0 |

The Quick build verified 279 build units with zero warnings. Its JUnit XML contained 1,041 cases, matching the JSON result-record count. Extended/Hardware/Release execute the full 986-case native Core registry, 24 Legacy result records, 18 shader records, two doctest aggregates and 10 Vulkan rendering cases.

The CPUID/XGETBV CPU assembly assertions ran and passed in Hardware and the final Release run. The strengthened CollectorConfig read/write test passed three repeated Core executions and final Release. The flaky-test consistency check compared 986 identities across three repetitions with zero status changes. Live thermal/GPU/disk sensor cross-checks remain BLOCKED. The process-enumeration performance case is host-load-sensitive: it failed twice at about 5.18 seconds in an earlier repeated Core run, then passed all three later repeats at 2.95–3.04 seconds and passed final Quick/Release at 3.06/3.10 seconds; its 5-second threshold was not relaxed.
