# Monix QA — Execution Report

**Execution date:** 17 November 2026
**Host:** belfegor442-PC, Windows 11 x64, PowerShell 5.1, MSVC 2022 Build Tools, Windows SDK 10.0.26100.0
**Repository:** D:\North Assembly\Monix
**Result policy:** a profile is FAIL if any selected check is FAIL, ERROR or BLOCKED. SKIPPED checks are never counted as PASS.

## 1. Initial audit

The repository already contained a native Core test registry, Legacy test mode, Vulkan test mode, shader compiler checks and a first tests/qa runner. A second framework or duplicate set of tests would have been counterproductive.

The existing test sources cover core event models and serialization, event bus, validation, collectors, process and filesystem observation, sensors, CLI regressions, shader compilation and Vulkan rendering. The inventory is maintained in INVENTORY.md.

The audit found these concrete issues:
- The PowerShell report construction failed when converting generic lists directly into JSON.
- The Core summary parser did not accept Windows CRLF line endings, creating a false harness ERROR even though the summary was present.
- Repeat detection ignored the first run when comparing result status.
- The Legacy parser only retained aggregate summaries, not individual case results.
- The Vulkan parser was counting PASS labels outside the actual final test summary.
- Resource metrics used a post-exit value that was zero on this host, and the process-run serializer omitted the new in-run sampling fields.
- The CollectorConfig concurrent read/write test depended on thread scheduling and could fail before the reader was scheduled.

## 2. Infrastructure changes

The existing runner was extended in place; no third-party test dependency was added.

- JSON, JUnit XML and human-readable summary are emitted per run, with raw stdout/stderr retained.
- Generic-list report fields use explicit arrays.
- Summary parsing accepts CRLF and validates reported totals against emitted case records.
- Legacy pipeline and MegaDrive test cases are recorded individually and reconciled with their summaries. Shader PASS/FAIL rows are recorded individually.
- Vulkan test cases are recorded from the final test summary, with summary reconciliation and process-exit consistency checks.
- Repeat mode compares stable Core, Legacy and Vulkan test identities across all requested iterations, including the first iteration.
- The runner samples the direct child process working set every 50 ms while it is alive. JSON records the sampled peak, sample count, interval, CPU time and metric availability. A sampled peak is not presented as a kernel-guaranteed exact peak; unavailable values remain null.
- Profiles now scope capability checks correctly: capabilities outside a selected profile are SKIPPED; missing required capabilities in comprehensive profiles are BLOCKED.
- GitHub Actions runs Quick on push/PR and offers all five profiles on manual dispatch.
- CollectorConfig concurrency coverage now uses a start barrier, counts completed writes and proves that a write is interleaved between reader observations; the final state is asserted.

## 3. Files created or modified

Created during this task:
- .github/workflows/monix-qa.yml
- tests/qa/EXECUTION_REPORT.md

Extended existing, previously untracked QA files:
- tests/qa/Invoke-MonixQA.ps1
- tests/qa/README.md
- tests/qa/INVENTORY.md

Modified:
- tests/core/collectors/CollectorConfigTests.cpp

The existing repository tree was not reorganized. Other pre-existing working-tree changes were left untouched.

## 4. Real execution results

| Profile / run | PASS | FAIL | SKIPPED | BLOCKED | ERROR | Overall |
|---|---:|---:|---:|---:|---:|---|
| Quick, final with build — 20261117-235512-174 | 968 | 0 | 73 | 0 | 0 | PASS |
| Full — 20261117-230537-245 | 976 | 0 | 72 | 3 | 0 | FAIL |
| Extended — 20261117-230708-429 | 1,040 | 0 | 4 | 7 | 0 | FAIL |
| Hardware — 20261117-234344-618 | 1,041 | 0 | 1 | 9 | 0 | FAIL |
| Release, final compiled executable — 20261117-235623-106 | 1,041 | 0 | 1 | 9 | 0 | FAIL |

The overall FAIL states in Full, Extended, Hardware and Release are due to documented BLOCKED capabilities, not failing executed assertions.

### Repeat execution

- Core-only Quick, three repetitions using the strengthened concurrency test — 20261117-235346-695: 2,767 PASS, 205 SKIPPED, no FAIL/BLOCKED/ERROR. The explicit consistency record compared 986 stable test identities across all three iterations; status-changing identities: 0.
- Core-only Quick, two repetitions before the final performance rerun — 20261117-231852-439: 1,843 PASS, 2 FAIL, 141 SKIPPED, no BLOCKED/ERROR. Both failures were the process-enumeration performance budget test, which exceeded 5 seconds under that run's host load.

## 5. Build and report validation

A source-change build compiled CollectorConfigTests.cpp successfully with zero warnings. The final Quick profile then ran the normal build step:

- Build result: PASS.
- MSVC build plan: 0 stale of 279 units.
- 279 units verified; zero warnings.
- Executable produced/validated at runtime/build/Monix.exe.

The PowerShell parser reported **0 syntax errors**. The GitHub Actions YAML parsed successfully. The final Quick JSON and JUnit XML each contained **1,041 records/cases**, with matching totals: 0 JUnit failures, 0 errors and 73 skipped.

Final Quick direct-child process samples (50 ms interval):
- Build: 238,850,048-byte sampled peak; 27 samples.
- Core: 23,859,200-byte sampled peak; 309 samples.
- Legacy: 19,501,056-byte sampled peak; 156 samples.

The final Quick run's process-enumeration benchmark passed at 3,064 ms.

These are sampled working-set peaks for the direct child process, not total system memory or helper-process memory.

## 6. Important failures and observations

### Corrected: CollectorConfig concurrency test

The original reader could be scheduled only after the writer had completed all writes, causing readCount > 0 to fail without exercising overlapping reads/writes. The final test synchronizes thread start, counts completed writes, and checks that at least one completed write is interleaved between the reader's before/after counters. It also verifies the read loop ran, the configuration remains valid and the final sampling interval is 9999. The final strengthened test compiled with zero warnings and passed in all three repeat runs and in the final Release run.

### Corrected: QA harness/reporting defects

The JSON list conversion, CRLF summary parsing, repeat comparison and Legacy/Vulkan case extraction issues were corrected. Later reports have valid JSON/JUnit output with reconciled case counts.

### Performance budget needs monitoring

In the two-repeat Core run, Rapid Process: 100 snapshots in under 5s failed in both iterations at approximately 5.18 s. It subsequently passed in the final three-repeat Core run (2.95–3.04 s), final Quick (3.06 s) and final Release (3.10 s). The 5-second expectation was not raised or weakened. The result is host-load-sensitive and should remain a performance watch item until a controlled benchmark baseline explains the variance.

## 7. Remaining blocked capabilities

The comprehensive profiles correctly expose these gaps:
- Windows UI Automation / end-to-end navigation and persistence tests.
- Vulkan validation-layer diagnostics; the layer is not installed on this host.
- Source coverage instrumentation; no coverage percentage is available.
- Long-duration memory/leak soak instrumentation.
- Property-based testing framework.
- Fuzz targets, corpus and bounded fuzz campaign.
- Mutation testing engine and mutation score.
- Multi-version Windows, hardware, driver and DPI compatibility matrix.
- Independent Monix live sensor cross-check for CPU/RAM/GPU/disk/thermal readings.

The host CPUID/XGETBV assembly test did execute and PASS. This does **not** verify CPU temperature/frequency, GPU telemetry, disk throughput or Monix's live sensor-provider accuracy.

## 8. Commands

Run from the repository root in Windows PowerShell:

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Quick
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Full
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Extended
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Hardware
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Release
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\qa\Invoke-MonixQA.ps1 -Level Extended -Repeat 3
~~~

Use -Category Core, Legacy, Vulkan or Hardware to select lanes, and -NoBuild only when intentionally validating an existing executable.

## 9. Completion status

The repository-native QA runner, profile commands, CI workflow, JSON/JUnit reporting, raw evidence retention, real profile execution and result reconciliation are implemented and exercised.

The project is **not yet fully QA-cleared for release**: the final Release run reports 1,041 PASS, 1 SKIPPED and 9 BLOCKED. Those 9 limitations must be addressed or explicitly accepted by the release owner; they must not be converted into PASS.
