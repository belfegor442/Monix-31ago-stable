# Monix

Native Windows system monitor built with C++20 and Win32. It combines hardware telemetry, system diagnostics, SCRAM risk analysis, a native UI, Vulkan/OpenGL rendering, and shader-based post-processing.

## Repository structure

| Path | Responsibility |
|---|---|
| src/core | Platform-neutral event model, collectors, validation, integration, and shared data contracts |
| src/windows/application | Windows application, telemetry runtime, SCRAM, logging, settings, UI, themes, and renderers |
| src/windows/support | Low-level Windows kernel diagnostics and support contracts shared with the application |
| src/windows/login | Authentication, startup flow, login UI, and kernel-facing UI modules |
| src/windows/sensors | Native sensor probes and CPU assembly support |
| src/windows/hardware | Source for the managed LibreHardwareMonitor helper |
| tests/core | Platform-neutral tests |
| tests/windows | Windows, Vulkan, theme, and hardware integration tests |
| runtime | Runtime assets, shaders, fonts, themes, DLLs, tools, configuration, build output, logs, and exports |
| docs | Architecture, audits, and maintenance documentation |

## Dependency boundaries

- src/core must remain platform-neutral. It must not include Win32, Vulkan, GDI, or application UI headers.
- src/windows/application is the Windows composition layer. It may consume src/core and src/windows/support.
- src/windows/login, src/windows/sensors, and src/windows/hardware are Windows-specific modules, not runtime asset folders.
- runtime contains no maintained C++ source. It is resolved relative to the executable and holds assets and runtime dependencies.
- Tests live outside production source directories. Production code must not depend on test implementation headers except in explicit test builds.

## Build

    powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build.ps1

Output: runtime/build/Monix.exe

## Test modes

    & .\runtime\build\Monix.exe --test
    & .\runtime\build\Monix.exe --test-vulkan

## Documentation

- docs/PROJECT_STRUCTURE.md — authoritative directory layout and module boundaries
- docs/ARCHITECTURE.md — telemetry and event flow
- docs/naming-conventions.md — source and directory conventions
- docs/BUG_AUDIT.md and docs/ERROR_AUDIT.md — historical audit records
