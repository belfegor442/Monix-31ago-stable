# Monix — selectable Windows events and live event details

Date: 21 November 2026
Target: WPF .NET 10, Windows x64.

## Changes

- Each row in the Windows Events panel is now an accessible, clickable WPF button.
- Selecting a row updates the selected event's channel/provider, level, event ID and message.
- The same selected event details appear in the detail areas of both the Log and Windows Events panels.
- The Log panel's former fixed example message ("Temperatura del CPU supera 80 °C") has been removed. Its message now binds to the selected real Windows event.
- Refresh selects the newest event returned by Windows.
- Filtering keeps the current selection when it remains visible; if the selected event is excluded by the filter, the details move to the first visible event. An empty result set displays an explicit no-events state.
- Accessible row names include channel, event ID and timestamp, with the event message exposed as help text.

## Validation

- WPF Release build completed using .NET SDK 10.0.404.
- The application launched and remained responsive.
- UI Automation found 50 accessible Windows event row buttons.
- UI Automation invoked an older event row: Application · 16394 · 21/11/2026 11:57:44.
- The selected event's message was exposed through the row help text.
- An older event row (Application, ID 16394) was invoked first; both detail areas changed to ID: 16394 / Nivel: Information.
- A second run selected the visible top row (System, ID 10029); both detail areas changed to ID: 10029 / Nivel: Error.
- Filtering was tested after selecting an informational Application event. The error-only view contained 21 rows and zero Information rows; the detail selection fell back to the first visible System error (ID 10029).
- The all-events view was restored and returned 50 rows, including 29 Information rows.
- The selected row received the dark-green selection background.
- The selected-row screenshot was captured at runtime/build/event-selected-row-highlight.png.
- XAML parsed successfully.
- A source scan found no remaining hardcoded CPU-temperature warning message in the Log detail panel.

The event list contains operating-system events returned from the System and Application event logs; historical errors remain visible because they are real entries in those logs. Their presence is not an assertion that the current Monix process is failing.
