# Monix WPF UI migration

**Status:** WPF desktop shell, live telemetry, detailed hardware sensors, local threshold settings and retro CRT presentation integrated; pixel-level visual acceptance remains open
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
- Eight-section dashboard arranged as a three-column CRT console with a separate live-log strip below.
- Live data binding for system overview, hardware, processes, performance history, logs, Windows events, network and settings.
- A one-second telemetry refresh cycle and rolling histories of 80 samples per graph.
- LibreHardwareMonitor helper process, isolated with its older .NET Framework dependencies under the `hardware` subdirectory of the published package.
- Process Explorer with up to 512 processes, search by executable/PID, sorting by CPU/memory/name/PID, per-process CPU/working set/thread/handle counts and selected-process metadata. It supports opening the executable location, graceful close and confirmed force-exit. Destructive actions verify executable name and process start time to prevent PID-reuse mistakes; Monix, its hardware helper and critical Windows processes are protected.
- LOG search with AND terms and field tokens (`source:`, `origin:`, `level:`, `severity:`, `id:`, `event:`, `text:`, `message:`), quoted phrases, four severity filters, match counters, pause/resume and clear.
- LOG and Windows Events export in CSV, JSON, XML and TXT; LOG export follows the full active filter/search view.
- Independently selectable Log rows with visible selection highlighting, per-entry time/source/level/ID/message details, and selection fallback when a search or filter removes the active row.
- Windows Event Log refresh, filtering and export; selectable event rows update both detail areas, the selected row receives a visible highlight, and selection falls back when a filter hides the active event.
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

The WPF frontend defaults to the embedded Ac437 SperryPC 8x16 terminal typeface. The WPF font manager exposes eight embedded terminal faces, including Acer 710, Apricot XenC, HP 150 RE, NEC APC3, Rainbow 100 RE and Sperry PC.

The default WPF font resource points to:

- src/windows/desktop/Monix.Desktop/Assets/Fonts/Ac437_SperryPC_8x16.ttf

The native CoreMonitor and login paths also use Ac437 SperryPC 8x16 from runtime/fonts/Ac437_SperryPC_8x16.ttf. WPF can still select another embedded typeface locally through F9 or the font manager.

The WPF theme uses aliased glyph rendering, pixel-snapped controls, a horizontal scan raster, a vertical aperture mask and restrained phosphor emission. The ComboBox, TextBox, Button and ProgressBar controls use terminal templates rather than the default modern WPF chrome. Font resources remain embedded and are not installed globally in Windows.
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
- 22 November feature expansion: Release build passed with zero warnings/errors; WPF smoke suite passed 15/15, including process inventory depth, thread/handle metadata and process start-time identity coverage. See `docs/reports/MONIX_FEATURE_EXPANSION_2026-11-22.md` for implemented scope and the remaining WPF migration inventory.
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

## 22 November 2026 - Monochrome CRT terminal pass

- Set the WPF default typeface to Ac437 SperryPC 8x16 and removed horizontal font stretching and global bolding.
- Replaced the default WPF ComboBox chrome with a dark terminal selector. Text boxes, buttons and progress bars also use terminal styling; the default resize grip is removed.
- Added visible horizontal scan raster, a subtle vertical aperture mask and CRT edge falloff. Removed the decorative green bezel and simulated reflection.
- Rebuilt the main performance graph as one 60-second, 0-100% scope with live CPU, GPU, RAM and VRAM traces, line-pattern legend, vertical percentage scale and -60s/NOW time axis.
- Overview retains four live CPU/memory/GPU/network instruments, with micro-scopes and a segmented memory indicator. The event stream remains one-line and data-bound.
- UI Automation verified the Process Explorer sort ComboBox expands and can select NAME; the resulting list was alphabetically ordered, then reset to CPU. Navigation returned to Overview.
- Release build passed with zero warnings/errors; WPF smoke tests passed 15/15. Hardware provider was online with 135 valid sensors. The published app launched and remained running.
- A complete 1536 x 1024 window capture was inspected. Exact pixel identity is not claimed; full pixel-difference validation remains outstanding. See docs/reports/MONIX_CRT_UI_RESTORATION_2026-11-22.md.

## 22 November 2026 - cross-page alignment repair

- Unified the main center workspace edges after finding several page panels inheriting an unintended 4-DIP default inset. Process Explorer and selected-process details now use the workspace edges directly; Log and Windows Events tables/details align to their action bars.
- Re-aligned Overview metric cards, performance graph, lower process panel and session console. Centered the four card headings and main values; CPU/GPU mini scopes use discrete terminal bars.
- Corrected the left navigation, Core and System Info insets and selected row pitch. Synchronized the right event/status/disk rail panels to common guides.
- Inspected live captures at 1536 x 1024 on Overview, Process Explorer, Log, Windows Events, Settings and Hardware.
- Final Release build: 0 warnings/errors; WPF smoke suite: 15/15. Standalone publish succeeded and the app was returned to Overview.
- No pixel-perfect claim is made. Same-resolution full-window image-difference validation remains outstanding.

## 22 November 2026 - dense 80s terminal dashboard pass

- Switched the outer console to responsive three-column proportions (0.95 : 3.1 : 1.65) so navigation and live system rails grow with widescreen displays instead of remaining fixed-width strips.
- The Overview now binds to a dedicated Top 64 process collection, separate from the full 512-capable Process Explorer, and offers a working VIEW ALL route. Tightened the process-row rhythm to embedded terminal typography.
- Added a separate latest-24 event stream for the overview rail with a working VIEW ALL route to Windows Events.
- Replaced sparse GPU/memory blocks with four full-cell live oscilloscope instruments for GPU thermal/load, VRAM, physical memory and disk transfer.
- Rebalanced and populated System Status as a two-column live readout of CPU/RAM/GPU/storage, latency, source state, process/sensor counts, network totals, clocks, disk I/O and processor threads.
- Final capture inspected at 1536 x 1024; UI Automation verified 64 Overview process rows and both navigation commands. Process Explorer and Windows Events navigation succeeded.
- Final WPF Release build: 0 warnings/errors; smoke suite 15/15; standalone publish succeeded. Published app was relaunched and left on Overview.
- No pixel-perfect claim is made; a formal per-pixel comparison with the source bitmap remains outstanding.

## 23 November 2026 - final original-bitmap Overview skin

- Replaced the rejected glow/sweep recreation with the source bitmap itself: Assets/Reference/Monix-CRT-Reference.png (1536 x 1024). The original bezel, raster, pixel geometry, panel frames, title strip and logo are now preserved directly instead of being redrawn.
- Added a dedicated ReferenceOverview control. It masks only stale sample-value regions and overlays current system telemetry, process inventory, Windows events, logs and counters using the embedded Ac437 SperryPC 8x16 face.
- Reused the original selected-navigation bitmap and made all eight page routes plus both VIEW ALL routes accessible. UI Automation successfully navigated to Hardware and back to the bitmap Overview.
- Overview displays four live metric cards, a multi-series 60-second performance plot, the five highest-CPU processes, GPU thermal data, memory usage, recent events, six system status lines, the detected C: volume, live session logs and footer counters.
- No invented process-GPU percentage or GPU frame-time data. Those fields are displayed as N/D or replaced with real thermal telemetry.
- Removed the artificial all-screen refresh beam, power-on aperture, flicker and global text glow from the active Overview. Motion now comes from real telemetry history updates.
- Release build: 0 warnings/errors. WPF smoke suite: 15/15. Hardware provider: 135 valid readings. Published app launched on the desktop.
- Full pixel-difference identity is not claimed; the bitmap is retained as the base image, while live readings necessarily replace its static sample values.

## 23 November 2026 - CRT mask texture and phosphor alignment

- Replaced all 18 flat #000200 content masks in ReferenceOverview with an ImageBrush tiled from a verified blank 24 x 32 pixel region of the original reference bitmap (x=176, y=336). The masks retain the original image's dark-green phosphor texture and raster instead of producing smooth black rectangles.
- Added a restrained 1.65-DIP phosphor halo to live overlay text and normalized the overlay's pale/soft greens to the source's main monochrome green (#43F43A).
- Set explicit source-green text on the live event rows and the session log so those data surfaces no longer render in a different pale/white tone.
- Extended the left Core/System Info masks to cover the final stale pixels and added a 2 x 14 pixel texture patch for the remaining two-pixel remnant at the right end of the GPU-name row. The underlying panel guide remains visible.
- Inspected a fresh 1536 x 1024 published-app capture: the flat black rectangles are gone and the former right-edge text remnant is no longer visible.
- Release build: 0 warnings, 0 errors. WPF smoke suite: 15 PASS, 0 FAIL, 0 SKIP. Hardware provider: 135 valid readings. Published app relaunched and left on Overview.

## 23 November 2026 - shared CRT visual system across all WPF pages

The original-bitmap treatment remains the Overview landing page. The remaining seven pages now use the same reusable CRT surface and text-rendering resources rather than falling back to the older flat, bright WPF styling.

### Shared visual system
- The MainWindow background and every panel frame use the extracted 24 x 24 pixel dark phosphor texture (Assets/Extracted/Reference/CRT-blank-tile.png).
- The global TextBlock style uses the embedded Ac437 SperryPC 8x16 face, display-mode aliased rasterization, monochrome #43F43A phosphor and a repeating 3-pixel horizontal phosphor mask.
- Panel titles use the same phosphor and raster settings. Standard panel borders retain the reference green line weight.
- LiveGraph no longer paints a synthetic moving sweep beam, glow pen or moving point. It now draws a crisp pixel-snapped stepped trace and subdued horizontal CRT scan bands. Data still updates from the real telemetry collection.

### Seven page layouts
- Hardware: textured metric frames and live sensor inventory.
- Tasks / Process Explorer: textured process inventory, selection/details and action console remain functional.
- Usage / Performance: six telemetry instruments now use full-height graph areas, uniform heading sizes and one phosphor color. The RAM graph binds to the populated RAM-percentage history.
- Logs: dedicated terminal title strip, compact command toolbar, event rows and selected-entry detail.
- Events: dedicated Windows Event Log title strip, controls, event table and selected-event detail.
- Network: dedicated link telemetry header, adapter summary, two large live traffic scopes and latency/transfer readouts.
- Settings: five existing settings sub-tabs retain their controls; the General tab is arranged as four textured CRT status/configuration panels.

The Overview bitmap skin is unchanged. Existing bindings, page routing, process controls, event filters, exports, network counters and settings commands were retained; this pass changes presentation and graph drawing, not their underlying behavior.

### Verification
- Release build: 0 warnings, 0 errors.
- WPF smoke suite: 15 PASS, 0 FAIL, 0 SKIP.
- Hardware provider: 135 valid readings.
- UI Automation navigated through Tasks, Hardware, Usage, Logs, Events, Network and Settings, captured each page, and returned to Overview.
- After the final layout adjustments, fresh screenshots of Performance, Network and Settings were inspected. Their chart regions now fill the available panel area and the Settings General page uses four balanced panels.
- Published executable: runtime/build/wpf/Monix.exe. The embedded CRT blank texture was verified in the published resource table.
