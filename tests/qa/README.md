# Monix QA runner

This directory contains the repository-native QA entry point. It uses the existing MSVC build, Monix CLI test modes, native kernel test registry, doctest runner, Vulkan runtime tests, and shader compiler checks. It adds no package dependency.

## Commands

Run from the repository root in Windows PowerShell.

Quick development profile:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Quick

Full tests, including Vulkan runtime/rendering:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Full

Slow, stress, concurrency and performance-labeled native cases:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Extended

Extended native tests, CPU CPUID doctests and Vulkan checks. Live thermal/telemetry cross-checks remain BLOCKED until implemented:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Hardware

Release candidate validation:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Release

Run one lane only; category filters can be combined:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Full -Category Core
    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Full -Category Legacy
    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Full -Category Vulkan
    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Hardware -Category Hardware

Repeat a profile to expose status variation:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Extended -Repeat 3

Use an existing executable without invoking runtime/build.ps1:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Quick -NoBuild

The Category parameter accepts All, Core, Legacy, Vulkan, and Hardware. Repeat is bounded from 1 to 20. Executable and ReportRoot allow an alternate executable and report destination.

## Profile scope

Profiles select real lanes; capabilities outside the selected profile are SKIPPED, never represented as passed:

| Profile | Executed lanes | Additional capability status |
|---|---|---|
| Quick | Native Core (fast filter) and Legacy (pipeline, MegaDrive, shader compiler, doctest) | UI E2E, Vulkan, live sensors, memory soak, advanced campaigns and coverage are not selected |
| Full | Native Core, Legacy and Vulkan Runtime | UI E2E and coverage are BLOCKED; Vulkan validation is BLOCKED if the validation layer is absent |
| Extended | Native Core Extended, Legacy and Vulkan Runtime | Slow/stress/concurrency/performance-labelled registered core tests are included; memory soak, property-based, fuzz, mutation and coverage remain BLOCKED |
| Hardware | Native Core Extended, Legacy and Vulkan Runtime | Host CPUID/XGETBV assertions run; live thermal/GPU/disk sensor cross-check and multi-device compatibility remain BLOCKED |
| Release | Native Core Extended, Legacy and Vulkan Runtime | Includes hardware capability checks; UI E2E, coverage and missing hardware/validation capabilities remain visible as BLOCKED |

The Legacy lane includes the real host CPU identification assembly tests from `SensorAsmTests.cpp`. A successful Legacy run records this CPUID/XGETBV check as PASS in any profile that selected the Legacy lane. This is not a claim that Monix's CPU frequency, temperature, GPU, RAM or disk telemetry has been independently cross-checked.

A BLOCKED capability is included only when its corresponding validation scope is selected. For example, Quick is allowed to pass its selected checks without implying that UI E2E or mutation testing has passed; those capabilities are marked SKIPPED in Quick and BLOCKED in the comprehensive profiles that require them.

## Exit policy

The runner returns exit code 0 only when every executed check passes and no check is BLOCKED or ERROR. It returns non-zero when there are FAIL, BLOCKED, or ERROR results. SKIPPED cases are explicitly reported and do not independently fail the process.

- PASS: test actually executed and passed.
- FAIL: test executed and failed.
- SKIPPED: intentionally not run (for example a slow case excluded by Quick).
- BLOCKED: verification could not be completed due to an unavailable prerequisite or missing test capability.
- ERROR: runner, result parser, or test execution failed unexpectedly.

A BLOCKED result is never converted into PASS. In JUnit XML, BLOCKED is represented using JUnit's skipped element with a BLOCKED prefix in its message; the JSON report retains the exact status.

## Reports and evidence

Each invocation writes a unique directory under runtime/qa/reports/<runId>/ containing:

- Monix-QA.json: full status records, environment, process exit codes, wall time and resource metrics.
- Monix-QA.junit.xml: JUnit-compatible test report whose case count is reconciled with the JSON record count.
- summary.txt: human-readable totals.
- Per-process stdout/stderr logs, including the build.

For each direct child process, the runner samples its working set every 50 ms while it is alive and records the sampled maximum, sample count and interval. The value is a sampled peak, not a kernel-guaranteed exact peak; it is `null` when no nonzero sample is available. CPU time is read from the process API after exit. Metrics describe the Monix process itself and do not aggregate helper child processes such as shader compiler processes.

runtime/qa/reports/history.json retains the latest 100 run summaries. Raw process logs are preserved; the orchestrator does not rewrite failing output or infer a pass from process startup.

When `-Repeat N` is greater than one, the runner compares stable test identities and statuses across the Core, Legacy and Vulkan lanes, including the first repetition. A status change creates a FAIL record; the report also includes an explicit PASS/FAIL consistency result with the number of identities compared. It does not label duration variation alone as a flaky test.

## Current limits

The current runner aggregates pre-existing legacy summaries for the pipeline, MegaDrive and doctest, and parses individual results from the native core registry, shader compiler output and Vulkan runtime runner. It does not claim line coverage, mutation score, fuzz corpus coverage, memory leak freedom, UI end-to-end coverage, a Windows compatibility matrix, or accurate CPU/GPU thermal sensor telemetry. Those capabilities are BLOCKED when included in a comprehensive profile and SKIPPED when they are outside the selected profile; neither status is treated as PASS.

The GitHub Actions workflow runs Quick on pushes and pull requests to main/master. A manual workflow dispatch exposes Quick, Full, Extended, Hardware and Release choices; reports and raw logs are uploaded even when a profile fails.

`--test-core` excludes cases identified by the existing slow-case naming policy and reports each excluded registry entry as SKIPPED. `--test-core-extended` includes those cases. The registry's void-test adapter checks the suite's actual failure counter before reporting PASS; it no longer unconditionally returns true. The concurrent `CollectorConfig` read/write test synchronizes the reader and writer with an explicit start/observation handshake and a bounded wait, so it tests overlapping operations rather than relying on thread scheduling luck.


## Latest execution evidence

See [INVENTORY.md](INVENTORY.md) for the profile result matrix and [EXECUTION_REPORT.md](EXECUTION_REPORT.md) for the audit, implementation details, exact run IDs, observed failures, remaining BLOCKED capabilities and reproducible commands. Raw per-run JSON, JUnit XML, summaries and process logs are retained under runtime/qa/reports/<runId>/.
