# Monix WPF UI migration

**Status:** WPF desktop shell and live telemetry integrated; pixel-level visual acceptance remains open
**Target:** .NET 10 LTS, WPF, XAML, Windows x64

## Decision

The desktop presentation layer is being moved from the hand-built C++/Win32/GDI/OpenGL/Vulkan UI to C# and Windows Presentation Foundation (WPF).

WPF owns the new window, layout, control templates, styles, typography, binding, and visual composition. XAML is the declarative source for the dashboard rather than an additional wrapper around the old renderer.

The existing native executable and C++ modules are retained during the transition. They have not been deleted or silently represented as migrated. The native application still contains telemetry, logging, settings, diagnostics, updater, SCRAM and other services coupled to `MonixApp`.

## Desktop application

The WPF application lives at:

`src/windows/desktop/Monix.Desktop/`

It contains:

- .NET 10 Windows Desktop project targeting `net10.0-windows`.
- WPF `App.xaml`, dashboard window, and a separate theme dictionary.
- Eight-panel dashboard arranged as a four-column, two-row composition.
- Live data binding for hardware, processes, performance history, logs, Windows events, network and thresholds.
- A one-second UI refresh cycle and rolling graph histories.
- LibreHardwareMonitor helper process, isolated with its older .NET Framework dependencies under the `hardware` subdirectory of the published package.
- Process selection and live detail fields (PID, CPU, working set, priority and executable description).
- Log search, filtering, pause/resume, clear and TXT export.
- Windows Event Log refresh, filtering and TXT export.
- Editable CPU, GPU, RAM and temperature warning thresholds.
- Window chrome, resize, minimize, maximize and close behaviour.

Values that the operating system or sensor provider cannot supply are rendered as `N/D`. They are not filled with invented readings. On the test machine LibreHardwareMonitor supplied GPU temperature and load, but not a valid CPU temperature/frequency reading. Network latency is also not yet measured.

## Typeface

The previous Perfect DOS VGA 437 font has been removed from the project. The selected replacement is **Ac437 SperryPC 8x16**, from The Ultimate Oldschool PC Font Pack v2.2 by VileR.

The same unmodified font file is used by the WPF frontend and native theme/login paths:

- `src/windows/desktop/Monix.Desktop/Assets/Fonts/Ac437_SperryPC_8x16.ttf`
- `runtime/fonts/Ac437_SperryPC_8x16.ttf`

Attribution and the upstream CC BY-SA 4.0 license are recorded under `docs/licenses/`.

The WPF theme uses aliased glyph rendering. Native glyph width is compensated at the layout layer with role-specific horizontal `LayoutTransform` values; the font file is not edited or synthetically widened. Current WPF scales are 1.29 for body text, 1.63 for panel titles, 1.38 for the window title, 1.57 for the MONIX brand word and 1.31 for the tagline. All transforms preserve vertical scale at 1.00.

## Build and launch

Build/publish the Windows x64 standalone beta:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1
```

The self-contained package is written to:

`runtime/build/wpf/Monix.exe`

The hardware helper and its legacy dependencies are isolated in `runtime/build/wpf/hardware/`. The app package includes the .NET runtime and WPF framework and does not require a separate .NET installation on the target PC.

For a regular development build:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1 -NoPublish -Configuration Debug
```

The build script selects the per-user .NET installation when available and verifies that the selected SDK is version 10 before building.

## Native font integration

The same Ac437 SperryPC 8x16 typeface is configured in:

- CoreMonitor theme font loading.
- CoreMonitor reference dashboard drawing.
- Windows 98 theme font selection and manifest.
- Login diagnostics display.
- Login overlay.
- Theme manifest regression test.

The native build script copies `runtime/fonts/*.ttf` to `runtime/build/fonts/` and removes obsolete font files from that output before copying the current set.

## Migration boundary

The WPF frontend now gathers live telemetry through Windows APIs and the isolated LibreHardwareMonitor helper. It is not yet a complete migration of every native service.

The following remain native or have not yet been fully ported to the WPF frontend:

- Native telemetry orchestration and collectors beyond the feeds currently consumed by WPF.
- Existing native persistent log manager and history.
- Existing settings registry and configuration migration.
- SCRAM diagnostics and risk engine.
- Native update and startup flows.
- Several hardware sensors not exposed by the current provider/hardware combination.
- Network latency measurement.

The WPF Settings panel currently disables checkboxes for features that do not yet have an implementation, rather than presenting them as working settings.

## Visual fidelity rules

The supplied screenshot is a design reference, not evidence that the WPF window is pixel-identical. Measured glyph-region bounds for the window title, first four panel headings and MONIX wordmark have been compared after normalizing screenshots to the same dimensions. Their text bounding boxes are now close to the reference, but the whole window is not certified pixel-perfect.

Final visual acceptance still requires a complete same-resolution pixel-difference pass covering:

- Panel rectangles, line weights, spacing, typography, baselines and alignment.
- Individual glyph shapes, character widths and punctuation.
- Logos, symbols and other extracted assets.
- Colors, chart geometry, scrollbar dimensions and control chrome.
- Text clipping and actual measured widget boundaries.

Any remaining discrepancies must be recorded as measurements and corrected individually. The phrase “pixel-perfect” must not be used until a complete pixel-difference test supports it.
