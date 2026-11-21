# Monix live telemetry, settings and hardware sensors — 21 November 2026

## Implemented

### Full hardware sensor stream

Extended the LibreHardwareMonitor helper's JSON protocol with a `readings` array. Each sensor record includes a provider identifier, device, name, type, current value and unit. The identifier incorporates the sensor type and name to distinguish channels where the upstream provider reuses an identifier.

The helper limits a sample to 256 sensors and ignores null, negative, NaN and infinite values. The WPF data model now maintains one observable row per unique identifier and updates readings in place. Settings > Sensors is a working, scrollable live sensor table.

Validation on the development PC: 136 sensor readings, 136 unique identifiers and 136 WPF rows. The helper's sensor count and the UI's displayed row count match.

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

## Validation

| Check | Result |
|---|---|
| Native build | 282 units verified; 0 compiler warnings |
| Hardware helper JSON | 136 readings; 136 unique identifiers |
| Sensor values | No negative or non-finite values in the tested sample |
| WPF Release | Published successfully, .NET SDK 10.0.404 |
| Helper isolation | `Monix.Hw.exe` launched as a child in `hardware/` |
| Settings tab navigation | All five tabs invoked through UI Automation |
| Sensor table | 136 rows, matching the helper's 136 readings |
| Threshold controls | Four editors present; 90 / 90 / 90 / 80 |
| Persistence | Write, restart load (87), and restore default (90) passed |
| LAN latency | Below 1 ms to local gateway during the test |
| Native Quick QA | 968 PASS, 0 FAIL, 74 SKIPPED, 0 BLOCKED, 0 ERROR |

Quick QA evidence is in `runtime/qa/reports/20261121-145840-473/` (summary, JSON and JUnit XML). The Quick profile validates the native lanes it selects; it is not a WPF UI end-to-end suite.

## Remaining limits

- CPU temperature and clock are still N/D on the development PC because LibreHardwareMonitor did not supply a valid reading for those sensors.
- Network latency measures the local IPv4 gateway only. It does not represent a route to an Internet service.
- Start-with-Windows, minimize-on-start and background-mode options remain disabled until implemented.
- The dashboard is live, but the complete dynamic WPF layout has not been proven pixel-identical to the reference. Earlier glyph bounding measurements are local measurements only, not a zero-difference whole-screen test.
- Full native Release, Extended and Hardware QA profiles have not been run as part of this WPF-focused change.

## Build outputs

- WPF executable: `runtime/build/wpf/Monix.exe`
- Hardware helper: `runtime/build/wpf/hardware/Monix.Hw.exe`
- Helper source: `src/windows/hardware/HwMonitor.cs`
