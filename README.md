# Monix

Windows system monitor transitioning its desktop presentation from a hand-built C++/Win32 renderer to **C# / WPF / XAML on .NET 10 LTS**.

The new WPF dashboard is the visual beta direction. The existing native C++ application remains in the repository as a compatibility path while telemetry, logging, diagnostics, settings and other services are separated from the old windowing and rendering code.

## Desktop applications

| Application | Technology | Status |
|---|---|---|
| `src/windows/desktop/Monix.Desktop` | C#, WPF, XAML, .NET 10 | New visual beta shell |
| `src/windows/application` | C++20, Win32, GDI, Vulkan/OpenGL | Legacy frontend and existing native services during migration |

The WPF desktop currently presents eight live sections: Overview, Hardware, Processes, Performance, Log, Windows Events, Network and Settings. Its presentation follows a green-phosphor CRT layout: arrow-led terminal navigation, left and right system rails, live telemetry instruments, dark scanlines, a glass-edge vignette and a persistent session-log console. The managed telemetry service reads Windows system counters and the bundled LibreHardwareMonitor helper. Hardware sensors, CPU/RAM/GPU/storage/network metrics, process inventory, Windows events, threshold alerts and persistent local logs are exposed through the WPF view-models. The Process Explorer supports filtering, sorting, process details and guarded process actions; LOG supports structured search, severity filters and CSV/JSON/XML/TXT export. Native SCRAM, correlation, session history, updater and other services are still in migration and must not be presented as WPF features until their adapters are tested.

## Build the WPF beta

Requires the .NET 10 SDK. The build script checks the selected SDK and refuses to publish with an older major version.

    powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1

Output: `runtime/build/wpf/Monix.exe`

The command publishes a self-contained Windows x64 package, including the .NET runtime and WPF framework. A separate .NET installation is not required on the target PC.

For a regular Debug build without publishing:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1 -NoPublish -Configuration Debug

## Build and test the legacy native application

    powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build.ps1

Output: `runtime/build/Monix.exe`

    & .\runtime\build\Monix.exe --test
    & .\runtime\build\Monix.exe --test-vulkan

## Repository structure

| Path | Responsibility |
|---|---|
| `src/core` | Platform-neutral event model, collectors, validation, integration, and shared data contracts |
| `src/windows/desktop` | New C# WPF desktop application, XAML, visual assets and view-models |
| `src/windows/application` | Existing C++ Windows application, telemetry runtime, SCRAM, logging, settings and legacy renderers |
| `src/windows/support` | Low-level Windows kernel diagnostics and support contracts |
| `src/windows/login` | Existing authentication and startup modules |
| `src/windows/sensors` | Native sensor probes and CPU assembly support |
| `src/windows/hardware` | Source for the managed LibreHardwareMonitor helper |
| `tests` | Platform-neutral and Windows integration/regression tests |
| `runtime` | Runtime assets, fonts, tools, build scripts and generated output |
| `docs` | Architecture, migration, audits and maintenance documentation |

## Dependency boundaries

- `src/core` remains platform-neutral.
- New desktop presentation work belongs in `src/windows/desktop`; do not add new WPF controls to the Win32 renderer.
- The WPF application must consume service contracts rather than depend on HWND, HDC, Win32 hit-testing or renderer internals.
- Native services remain available until each has a tested WPF-facing adapter or managed replacement.
- Sample values must remain visibly identified as sample data.

## Documentation

- `docs/architecture/WPF_UI_MIGRATION.md` — migration phases, boundaries, build and visual-fidelity rules
- `docs/PROJECT_STRUCTURE.md` — authoritative directory layout and module boundaries
- `docs/ARCHITECTURE.md` — telemetry and event flow
- `docs/naming-conventions.md` — source and directory conventions
- `docs/BUG_AUDIT.md` and `docs/ERROR_AUDIT.md` — historical audit records
