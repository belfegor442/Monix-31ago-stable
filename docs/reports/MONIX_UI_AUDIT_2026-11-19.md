# Monix UI and Telemetry Audit — 2026-11-19

## Scope and repository state

Repository: `D:\North Assembly\Monix`

This report records the verified work from the 18–19 November UI refactor and follow-up verification. The working tree includes the intended repository-root migration from the nested `Monix/Monix` layout into `src/`, `runtime/`, `tests/` and `docs/`. No repository-wide reset or clean was performed. Project migration, source, tests, runtime assets, documentation and CI changes were committed in three focused commits and pushed to `origin/master`. Generated build outputs, QA reports, logs and exports are excluded by `.gitignore`.

## Implemented work

### Navigation, themes and dashboard

- Centralized stable theme IDs, names and bounds in `themes/Shared/ThemeCatalog.hpp/.cpp`.
- Preserved existing theme-mode IDs 0–5 and added Amber CRT at ID 6.
- Added explicit Green Phosphor and Amber Phosphor theme descriptors.
- Standardized the reference dashboard navigation to eight sections:
  0. SYSTEM / OVERVIEW
  1. HARDWARE
  2. PROCESSES
  3. PERFORMANCE
  4. LOG
  5. WINDOWS EVENTS
  6. NETWORK
  7. SETTINGS
- Updated keyboard selection to 1–8 and separated dashboard focus IDs from page IDs.
- Corrected dashboard click destinations and scroll routing.
- Refined the LOG toolbar to working BUSCAR, FILTRO, PAUSA/SIGUE, BORRAR and EXPORT controls. FILTER cycles the active log filter and the footer displays the current filter.
- Widened Windows Event ID cells and abbreviated common channels so IDs and severities remain readable.

### Live data and pages

- HARDWARE renders CPU topology and clock, temperature when supplied, memory, GPU, VRAM, storage and I/O values from the live snapshot. Unavailable values remain N/A.
- PROCESSES uses the real process snapshot and process table.
- PERFORMANCE uses application telemetry histories and current usage metrics.
- NETWORK shows the selected physical adapter, primary IPv4 address, gateway, DNS, link speed, latency, connection counts and separate download/upload histories.
- LOG uses session LogManager records, search/filter/selection state and the existing export paths.
- WINDOWS EVENTS is connected to the native Windows Event Log collector. It queries System, Application and Security channels through `EvtQuery`, `EvtNext` and `EvtRender`, emits records through the telemetry event pipeline, and supports channel/severity filters, historical scrolling, record selection and detail view. The detail panel reads original event process/thread IDs from metadata rather than Monix's own IDs.
- SETTINGS displays actual configuration values and routes clicks through existing setting mutation, validation and persistence paths.
- Windows Event Log access failures are emitted as channel status events. Security-channel access can depend on account permissions.

### Logging, process and sensor telemetry

- The log pause control freezes a copied view snapshot instead of dropping incoming records. Live collection continues while the view is paused.
- Updated counters, filtering, selection, scrolling and copy behavior to use the frozen visible-entry collection.
- Added a regression test for pause immutability, live-buffer rollover, clearing while paused and resuming.
- Added identity-only ProcessSnapshot capture for high-frequency process-diff collection; full metadata capture remains available when required.
- Corrected UTF-8 conversion buffer sizing in ProcessSnapshot.
- Corrected LibreHardwareMonitor load selection: CPU utilization uses the system-wide `CPU Total` sensor rather than the busiest individual core. GPU utilization prefers the dedicated NVIDIA `GPU Core` sensor, with `D3D 3D` as fallback. GPU Memory and GPU Bus percentages are no longer misreported as GPU core utilization.
- Corrected primary physical network adapter selection and separate download/upload histories.

### UI structure cleanup

- Removed ten redundant forwarding headers under `src/windows/application/ui/render/`.
- Consolidated repeated settings-row rendering logic.
- Removed unused Security and Shaders page renderers and an unreachable duplicate System Overview renderer.
- Removed the identical `RateTextShort` alias; call sites use `RateText`.
- Split the former 1,123-line reference dashboard fragment into dashboard, primitives, widgets and panels fragments.
- Split the former 578-line page file into process/hardware routing, LOG and WINDOWS EVENTS fragments.

## Live verification

The running application was manually exercised after the final UI changes:

- BUSCAR navigates to LOG and focuses the search field.
- FILTRO changes the active filter; the dashboard footer updates (verified with WARN and restored to ALL).
- PAUSA changes to SIGUE; SIGUE resumes the live view.
- BORRAR clears the current log view; new live records are subsequently collected again.
- EXPORT generates a CSV. The final observed export contained 4,344 rows and zero empty message fields.
- A settings toggle was turned on and back off to restore its original value.
- The dashboard was captured and compared against the supplied 1536×864 reference. The eight-panel composition, CRT palette, separators, typography and spacing were reviewed. This was a dashboard review, not a claim of pixel-perfect parity across every detail page or resolution.

### Data cross-checks

Values were checked against Windows volume/network APIs, WMI and `nvidia-smi`:

- C: volume: 739.9 GB total, 15.1 GB free, approximately 98% used.
- Ethernet: 1 Gbps.
- LAN IPv4: 192.168.1.128.
- Gateway: 192.168.1.1.
- DNS: 212.230.135.2 and 212.230.135.1.
- GPU model, utilization, temperature and memory were compared with `nvidia-smi`.
- RAM totals and availability were compared with WMI.
- Windows exposes six logical processors in this session. Monix reports the six processors visible to Windows rather than inventing twelve. If twelve are expected for this CPU, SMT/BIOS configuration needs separate verification.
- CPU, motherboard and VRM temperatures remain N/A where the current hardware provider does not supply a valid reading. GPU temperature is available.

## Validation

### Latest build

- Build: PASS.
- Units recompiled: 18.
- Compiler warnings: 0.
- Executable: `runtime/build/Monix.exe` (6,038 KB).
- Optional icon stamping was skipped because `rcedit.exe` is not installed; this did not fail the build.

### Latest Quick QA

- Run ID: `20261119-171403-679`.
- Overall: PASS.
- 969 PASS, 0 FAIL, 73 SKIPPED, 0 BLOCKED, 0 ERROR.

### Extended QA repeated three times

- Run ID: `20261119-165808-509`.
- Aggregate: 3,126 PASS, 0 FAIL, 2 SKIPPED, 9 BLOCKED, 0 ERROR.
- 1,041 native case identities were exercised across three repetitions with no failing or flaky cases.
- The nine blocked records are three missing Vulkan validation-layer checks plus UI E2E automation, long-duration memory/soak, property-based testing, fuzzing, mutation testing and source coverage instrumentation.
- The two skipped records are the multi-version Windows/hardware compatibility matrix and a dedicated hardware-live-sensor QA lane. Live hardware values were separately cross-checked manually above.
- Application Verifier low-resource fault injection was not run because the current Windows account is not an administrator. The tool is installed, but enabling its fault-injection layer requires elevation.

Repeated Extended QA is functional/integration stress. It is not a long-duration memory soak or a substitute for fuzzing.

## Explicitly not complete

- The application's main coordinator and state ownership remain coupled through `MonixApp`; a full service-boundary refactor has not been done.
- The CoreMonitor renderer still uses inline fragments included inside a large theme header. The files are more manageable, but they have not been migrated to independent translation units with a narrow rendering contract.
- Pixel-perfect parity across all eight detail pages and multiple DPI/resolution combinations has not been completed.
- Long-duration soak, dedicated fuzz/property-based and mutation testing, coverage instrumentation, and automated Windows UI end-to-end testing remain unavailable/blocked.
- Vulkan execution tests ran, but validation-layer diagnostics were unavailable because the Vulkan validation layer is not installed.
- Application Verifier fault injection remains unrun because this session is not elevated.
- Legacy themes remain for compatibility and have not all been redesigned to the same visual specification.
- CPU, motherboard and VRM temperature sensors are unavailable from the current provider. The UI correctly reports N/A instead of fabricating measurements.

## Safe continuation point

The final build and latest Quick QA are green. Extended QA completed three repetitions with zero failures. The repository is pushed to `origin/master` and the working tree is clean. Do not reset or clean this working tree. Remaining high-value work: run elevated AppVerifier/fault injection, integrate a real fuzz target and coverage instrumentation, perform a sustained memory soak, and finish screenshot parity review for all eight pages.
