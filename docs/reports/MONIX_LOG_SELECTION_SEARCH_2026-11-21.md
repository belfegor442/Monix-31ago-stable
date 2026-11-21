# Monix — independent log-row selection and details

Date: 21 November 2026
Target: WPF .NET 10, Windows x64.

## Changes

The Log panel now has its own selected entry, separate from the selected Windows Event Log event.

- Log rows are clickable and expose their time, source, level and ID as an accessible name. The full message is available as help text.
- The selected log row receives the same dark-green CRT selection highlight used by the Windows Events panel.
- The Log detail area now displays the selected log entry's time, source, level, ID and message. It no longer reuses the selected Windows event details.
- Selection is kept while the selected record remains in the current view.
- Search and error-level filtering choose the first visible record when the previous selection is excluded.
- Clearing the list and adding the clear-session notice also flows through the same selection update path.
- The selected record is matched back to the view-model's canonical log entry before the detail panel and row highlight are updated.

Windows Events retains its independent selection and detail panel.

## Validation

- WPF Release build completed using .NET SDK 10.0.404.
- Application launched and remained responsive.
- UI Automation selected a Hardware / INFO / SENSORS entry. The Log detail area changed to the matching time, source, level, ID and provider message.
- The selected row reported `IsSelected = True` and `RowBackground = #FF00360C`.
- An informational log entry was selected and the error-level filter applied. The filtered view contained 18 rows and zero INFO rows. Selection fell back to a CPU / WARNING entry, and the details showed the matching ID and level.
- Searching for `SENSORS` returned exactly one log row. That row was selected and its details matched. The search was then cleared and the full log view restored.
- XAML parsed successfully and `git diff --check` passed.

## Scope

The Log panel selection is independent of Windows Events selection. The Log panel still uses its existing in-memory session history and TXT export path; this change does not add persistent log-file rotation or disk-backed history.
