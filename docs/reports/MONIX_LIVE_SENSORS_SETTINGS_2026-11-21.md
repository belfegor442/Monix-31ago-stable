# Monix live telemetry, settings and hardware sensors — 21 November 2026

## Implemented

### Full hardware sensor stream

Extended the LibreHardwareMonitor helper's JSON protocol with a `readings` array. Each sensor record includes a provider identifier, device, name, type, current value and unit. The identifier incorporates the sensor type and name to distinguish channels where the upstream provider reuses an identifier.

The helper limits a sample to 256 sensors and ignores null, negative, NaN and infinite values. Temperature samples at or below 0 °C are also discarded so an invalid zero placeholder is not displayed as a real thermal value. The WPF data model maintains one observable row per unique identifier and updates readings in place. Settings > Sensors is a working, scrollable live sensor table.

Validation on the development PC: 135 valid sensor readings, 135 unique identifiers and 135 WPF rows. The helper's sensor count and the UI's displayed row count match.

### Network interface selection and LAN latency

Network selection now prefers the active adapter with the default IPv4 gateway. Traffic rates and byte totals are read from that adapter, keeping interface name, IPv4, DNS and RX/TX values consistent.

A cancellable asynchronous ICMP task probes the default gateway every two seconds. The value is labelled LAN latency, not Internet latency. The development PC reported Realtek Gaming 2.5GbE Family Controller, IPv4 192.168.1.128, gateway 192.168.1.1 and below 1 ms round-trip time during validation.

### Settings tabs and threshold persistence

The Settings view now has five selectable tabs: General, Monitoreo, Alertas, Visualización and Sensores. The currently selected tab receives the red active treatment. The former placeholder Sensors tab is now the live sensor table.

The four warning thresholds are persisted in:
`%LOCALAPPDATA%\North Assembly\Monix\settings.json`

The settings file is written using a temporary file and atomic replacement. CPU, GPU and RAM values are clamped to 1–100; temperature is clamped to 1–120. Changes commit when a threshold field loses focus.

Restart test:
1. CPU threshold changed from 90 to 87.
2. JSON file contained 87.
3. Monix was closed and restarted.
4. CPU threshold reloaded as 87.
5. The test restored CPU to 90; other defaults remained GPU 90, RAM 90 and temperature 80.

The General tab also persists three behaviour settings: start with Windows, minimize on start, and keep in background. Start-with-Windows writes the quoted executable path to the current user's Run key; turning it off removes that value. Minimize-on-start applies after the initial dashboard load. Background mode installs a custom Monix tray icon; closing the window hides it while the telemetry process and hardware helper remain alive. The exact validation record is in `MONIX_STARTUP_TRAY_BEHAVIOUR_2026-11-21.md`.

## Validation

| Check | Result |
|---|---|
| Native build | 282 units verified; 0 compiler warnings |
| Hardware helper JSON | 135 valid readings; 135 unique identifiers |
| Sensor values | No negative or non-finite values in the tested sample |
| WPF Release | Published successfully, .NET SDK 10.0.404 |
| Helper isolation | `Monix.Hw.exe` launched as a child in `hardware/` |
| Settings tab navigation | All five tabs invoked through UI Automation |
| Sensor table | 135 rows, matching the helper's 135 valid readings |
| Threshold controls | Four editors present; 90 / 90 / 90 / 80 |
| Persistence | Threshold write, restart load (87), restore default (90), and three behaviour Boolean values passed |
| Start with Windows | Current-user Run key write and removal passed |
| Minimize on start | Relaunch opened the dashboard in the minimized state |
| Keep in background | Closing the window hid it while Monix and Monix.Hw remained alive |
| Native Quick QA | 968 PASS, 0 FAIL, 74 SKIPPED, 0 BLOCKED, 0 ERROR |

Quick QA evidence is in `runtime/qa/reports/20261121-153047-440/` (summary, JSON and JUnit XML). The Quick profile validates the native lanes it selects; it is not a WPF UI end-to-end suite. The tray context-menu Open and Exit actions are implemented, but were not automated end-to-end.

## Remaining limits

- CPU temperature remains N/D: LibreHardwareMonitor reports 0 °C for the CPU thermal sensor, which Monix discards as invalid. CPU clock falls back to Windows Power Information through `CallNtPowerInformation`; the test machine reported 4.70 GHz.
- Network latency measures the local IPv4 gateway only. It does not represent a route to an Internet service.
- Tray-menu Open and Exit callbacks are implemented but not automated end-to-end; close-to-tray, persistence, startup registration and minimized startup were verified separately.
- The dashboard is live, but the complete dynamic WPF layout has not been proven pixel-identical to the reference. Earlier glyph bounding measurements are local measurements only, not a zero-difference whole-screen test.
- Full native Release, Extended and Hardware QA profiles have not been run as part of this WPF-focused change.

## Build outputs

- WPF executable: `runtime/build/wpf/Monix.exe`
- Hardware helper: `runtime/build/wpf/hardware/Monix.Hw.exe`
- Helper source: `src/windows/hardware/HwMonitor.cs`
