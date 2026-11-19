# Monix UI audit and first refactor pass — 2026-11-18

## Scope

Repository: `D:\North Assembly\Monix`

This pass is deliberately limited to verified UI structure cleanup. The repository already contained a large pre-existing set of modified, deleted and untracked files before this work. No global reset, clean, mass deletion, or unrelated source cleanup was performed.

## Verified changes

1. Removed ten forwarding headers under `src/windows/application/ui/render/`. Each contained only `#pragma once` plus an include of `MonixApp.hpp` (the settings wrapper also included `SettingGroups.hpp`, which is already included by `MonixApp.hpp`). The corresponding implementation units now include `MonixApp.hpp` directly.
2. Removed the obsolete wrapper includes from `RenderDispatcher.cpp`; the dispatcher now includes the application declaration and the Windows 98 theme it directly uses.
3. Consolidated five identical settings-row drawing lambdas in `RenderSettings.cpp` into one shared renderer. The row list and selected-row clamp are now computed once per settings frame rather than repeated in each settings branch.

## Current architecture findings

- `MonixApp.hpp` is still a large application coordinator (404 lines) that owns window lifecycle, input routing, rendering declarations, telemetry, logging, updater state, theme state and process actions. This is the largest architectural coupling to address next.
- `RenderDispatcher.cpp` remains the central switchboard for the individual render panels.
- `CoreMonitorTheme.hpp` is a 616-line header implementation with multiple included `.inl` fragments. `CoreMonReferenceDashboard.inl` is approximately 58 KB. This makes the theme expensive to compile and difficult to navigate.
- `Windows98/Win98Theme.hpp` includes `CoreMonitorTheme.hpp`, so the theme implementations are not independent.
- `Modern` is documented as a mode of the Core Monitor renderer, not an independent theme implementation.
- Settings metadata is spread across the setting registry, adjustment logic, serialization/presentation logic and UI groups. Theme names and valid theme-mode bounds are repeated in those layers.
- The application source tree currently contains 164 C++ translation units. The build script has explicit source discovery and link coverage checks; source movement must update and validate that build graph.

## Validation

- Build: succeeded; 10 units compiled in the first pass, then 1 unit after the settings-row consolidation.
- Compiler warnings: 0.
- Quick QA after the final source changes: PASS.
  - 967 PASS
  - 0 FAIL
  - 74 SKIPPED
  - 0 BLOCKED
  - 0 ERROR
- QA run: `20261118-140749-333`.
- Executable: `runtime/build/Monix.exe`, 5,790 KB.
- Optional post-build icon stamping was skipped because `rcedit.exe` is not present. This did not fail the build.

## Not yet done

- No new theme has been added or renamed in this pass.
- No visual redesign or screenshot-parity work has been applied.
- No broad deletion of old/unused files has been attempted. Unused status must be proven from build references, runtime loading, configuration compatibility and tests before removal.
- The large `MonixApp` coordinator and coupled theme headers remain architectural debt.
- Quick QA does not include UI end-to-end automation; this pass does not claim visual interaction coverage.

## Next safe refactoring sequence

1. Introduce a narrow UI/theme contract and remove direct theme-to-theme includes.
2. Move theme implementations out of giant header/inl compilation units into proper translation units where practical.
3. Split input routing, frame composition and window lifecycle away from `MonixApp` behind small owned services, without duplicating state.
4. Centralize theme identity, labels, ids, valid ranges and palette lookup in one registry.
5. Add the requested retro themes and reproduce the eight reference screens using live application data.
6. Add visual smoke tests and screenshot comparisons before removing any legacy rendering path.
