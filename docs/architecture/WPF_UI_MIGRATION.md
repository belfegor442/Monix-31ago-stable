# Monix WPF UI migration

**Status:** WPF desktop shell, live telemetry, detailed hardware sensors and local threshold settings integrated; pixel-level visual acceptance remains open
**Target:** .NET 10, WPF, XAML, Windows x64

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
- Live data binding for system overview, hardware, processes, performance history, logs, Windows events, network and settings.
- A one-second telemetry refresh cycle and rolling histories of 80 samples per graph.
- LibreHardwareMonitor helper process, isolated with its older .NET Framework dependencies under the `hardware` subdirectory of the published package.
- Process selection and live detail fields (PID, CPU, working set, priority and executable description), with selection falling back to the first displayed process when the current PID exits or leaves the Top 10.
- Log search, filtering, pause/resume, clear and TXT export.
- Independently selectable Log rows with visible selection highlighting, per-entry time/source/level/ID/message details, and selection fallback when a search or filter removes the active row.
- Windows Event Log refresh, filtering and TXT export; selectable event rows update both detail areas, the selected row receives a visible highlight, and selection falls back when a filter hides the active event.
- Five working Settings tabs: General, Monitoring, Alerts, Display and Sensors.
- The General tab's LIVE TELEMETRY action opens the detailed Sensors tab.
- General monitoring-source indicators reflect current process, hardware, event-log, network and Monix feed availability.
- Four editable warning thresholds and three General behaviour options persisted to the local user profile.
- Per-user Windows startup registration through the HKCU Run key.
- Minimize-on-start behaviour and notification-area mode with Open and Exit commands.
- Window chrome, resize, minimize, maximize, close-to-tray and explicit-exit behaviour.

Values that the operating system or sensor provider cannot supply are rendered as `N/D`. They are not filled with invented readings. On the test machine LibreHardwareMonitor provides GPU temperature/load and 135 valid detailed sensor readings, but its CPU temperature sensor returns 0 °C and is treated as unavailable. CPU clock falls back to the Windows Power Information API (`CallNtPowerInformation`), which reported 4.70 GHz during validation. CPU temperature remains `N/D`.

## Hardware sensor pipeline

The native helper is `src/windows/hardware/HwMonitor.cs`. It uses the packaged LibreHardwareMonitor library and emits a JSON stream to the WPF process.

Every reading includes:

- Sensor identifier (provider identifier combined with sensor type and sensor name to preserve distinct channels).
- Hardware group and device name.
- Sensor name and type.
- Numeric reading and unit (°C, RPM, %, MHz, W, V, A, MB/s or MB where the provider supplies that category).

The stream is capped at 256 entries per sample and ignores null, negative, NaN and infinite values. The view model keys rows by stable sensor identifier, updates values in place, and retains distinct sensors even where LibreHardwareMonitor happens to reuse a provider identifier for two channels. The Settings > Sensors tab displays the live collection in a scrollable table.

Validation on the development PC:

- Helper JSON parsed successfully.
- 135 reported valid readings.
- 135 unique sensor identifiers after disambiguation.
- 135 detailed rows in the WPF view model.
- The provider count and view-model row count matched.
- CPU total and GPU sensors were present in the UI Automation tree. The CPU clock fallback reported 4.70 GHz; CPU temperature remains N/D.

## Network telemetry

The network panel now selects the active adapter with the default IPv4 gateway rather than choosing an adapter solely because its lifetime byte counters are largest. Rates and cumulative RX/TX values are sampled from that selected interface, so adapter name, address, DNS and traffic refer to the same network interface.

A background ICMP task probes the default IPv4 gateway every two seconds. The UI labels this measurement **LAN latency** because it measures the local router/gateway, not an arbitrary Internet host. If the gateway cannot be reached, the field displays `N/D`.

Development-PC validation returned:

- Adapter: Realtek Gaming 2.5GbE Family Controller.
- IPv4: 192.168.1.128.
- Gateway: 192.168.1.1.
- LAN latency: below 1 ms during the validation interval.

## Settings and persistence

The Settings panel contains five tabs:

- **General:** active monitoring sources and provider status.
- **Monitoreo:** enabled feeds and sampling cadence.
- **Alertas:** CPU, GPU, RAM and temperature thresholds.
- **Visualización:** active font/rendering and graph-history configuration.
- **Sensores:** live hardware sensor table.

CPU, GPU and RAM thresholds are clamped to 1–100; temperature is clamped to 1–120 °C. Changes are saved when the field loses focus, using an atomic temporary-file replacement under:

`%LOCALAPPDATA%\North Assembly\Monix\settings.json`

The settings store loads defaults when no file exists or when the file cannot be read. A restart test changed the CPU threshold to 87, closed and relaunched Monix, verified 87 was restored, then restored the default 90. The four initial thresholds on the test profile are CPU 90, GPU 90, RAM 90 and temperature 80.

The General tab also exposes three working behaviour settings. Start with Windows writes a quoted apphost command to `HKCU\Software\Microsoft\Windows\CurrentVersion\Run\Monix`; disabling it removes the value. Minimize on start defers minimization until after the first window load. Keep in background creates a Windows notification-area icon, hides the window on close/minimize, and keeps telemetry running until the user selects Exit from the tray menu. These values are persisted alongside the thresholds.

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
- Native update orchestration and any remaining native startup integration.
- Some hardware sensors not exposed by the current provider/hardware combination.
- Internet-host latency (the current network latency field measures the local default gateway only).

The three General startup/background behaviour options are implemented. Other Settings controls remain disabled when their underlying behaviour has not yet been implemented.

## Validation record — 21 November 2026

- Native build completed: 282 compilation units verified, zero compiler warnings; the hardware helper rebuilt.
- Hardware JSON: 135 valid readings, 135 distinct identifiers; non-finite values and non-positive temperature samples are excluded.
- WPF Release publish completed with .NET SDK 10.0.404.
- UI Automation switched through all five Settings tabs.
- The four alert threshold editors were present and exposed 90, 90, 90 and 80.
- Settings persistence across application restart was verified.
- The sensor table reported 135 rows, matching the helper's 135 valid readings.
- LAN gateway latency field displayed below 1 ms during the test.
- General behaviour checkboxes were present and enabled through UI Automation.
- The five General monitoring-source indicators were checked through UI Automation; all were active on the development PC.
- The LIVE TELEMETRY shortcut opened the detailed Sensors tab.
- UI Automation selected an older Windows event row and confirmed that both detail areas displayed its event ID and level.
- Log-row selection, selected-row highlighting and independent Log detail fields were verified through UI Automation.
- Error filtering removed INFO logs and selected a visible WARNING fallback; the details matched that fallback.
- Searching for `SENSORS` returned one selected row with matching details; clearing search restored the full log view.
- Start-with-Windows registration and removal were checked against the current-user Run key.
- Minimize-on-start was verified after restart using Win32 window-state checks.
- Close-to-tray was verified: the window became hidden while the WPF process and hardware helper remained alive.
- The three behaviour options and Run registration were reset to disabled after testing.

Native Quick QA run `20261121-153047-440` completed with 968 PASS, 0 FAIL, 74 SKIPPED, 0 BLOCKED and 0 ERROR. This is the native Quick profile; it is not a WPF end-to-end test suite. Tray-menu open/exit callbacks are implemented but were not automated end-to-end.

## Visual fidelity rules

The supplied screenshot is a design reference, not evidence that the WPF window is pixel-identical. Measured glyph-region bounds for the window title, first four panel headings and MONIX wordmark have been compared after normalizing screenshots to the same dimensions. Their text bounding boxes are close to the reference, but the whole window is not certified pixel-perfect.

Final visual acceptance still requires a complete same-resolution pixel-difference pass covering:

- Panel rectangles, line weights, spacing, typography, baselines and alignment.
- Individual glyph shapes, character widths and punctuation.
- Logos, symbols and other extracted assets.
- Colors, chart geometry, scrollbar dimensions and control chrome.
- Text clipping and actual measured widget boundaries.

Any remaining discrepancies must be recorded as measurements and corrected individually. The phrase “pixel-perfect” must not be used until a complete pixel-difference test supports it.
