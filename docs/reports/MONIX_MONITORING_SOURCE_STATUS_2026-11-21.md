# Monix — live monitoring-source indicators

Date: 21 November 2026

## Change

The five source markers under Settings > General were previously hard-coded as checked. They now reflect the current feed state and remain read-only indicators:

| Source | Active condition |
|---|---|
| Windows processes | The latest process sample contains at least one process |
| Hardware and sensors | LibreHardwareMonitor helper is running and reported at least one sensor |
| Windows event log | The most recent System/Application query returned one or more events |
| Windows network | An active adapter has a valid IPv4 address |
| Monix components | Monix's own monitoring/logging interface is running |

The indicators expose tooltips with the corresponding provider, event-query or network-adapter state.

The WPF CheckBox bindings explicitly use `Mode=OneWay` because their view-model properties are read-only. The first runtime check exposed WPF's default TwoWay binding behaviour for CheckBox.IsChecked, which throws on a read-only property. Explicit one-way bindings remove that startup exception and retain the intended read-only status behaviour.

## Validation

- WPF Release build completed with .NET SDK 10.0.404.
- Application launched and remained responsive.
- UI Automation found all five source indicators and reported them On on the development PC.
- All five indicators were disabled for editing, as intended for status-only controls.
- The General LIVE TELEMETRY action opened Settings > Sensors.
- The previous invalid TwoWay binding no longer prevents the window from opening.

The active-state checks represent the current development PC during this run. A feed that is unavailable will now turn its own indicator off instead of continuing to appear active.
