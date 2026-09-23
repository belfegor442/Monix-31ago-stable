# Monix

Native Windows system monitor with retro terminal-inspired rendering, telemetry collection, shader/runtime diagnostics, and SCRAM risk summaries.

## Layout

| Path | Purpose |
|------|---------|
| `src/core` | Platform-neutral collectors, events, validation, security, integration |
| `src/native` | Kernel diagnostics + telemetry headers shared with the app |
| `tests` | Unit tests for core collectors and event pipeline |
| `Monix/Monix` | Application source, assets, and `build.ps1` |
| `docs` | Architecture, audits, refactor plan, naming conventions |

## Build

```powershell
pwsh Monix/Monix/build.ps1
```

Output: `Monix/Monix/build/Monix.exe`

## Docs

- `docs/ARCHITECTURE.md` — data-flow pipeline (sensors → validation → state → SCRAM → UI)
- `docs/refactor-plan.md` — historical god-function split plan
- `docs/naming-conventions.md` — file/directory naming rules
- `docs/BUG_AUDIT.md` — 561-bug audit (2026-09-18)
- `docs/ERROR_AUDIT.md` — build error root-cause audit (2026-09-17)

See `docs/refactor-plan.md` and `docs/naming-conventions.md` before moving files so build references stay in sync.
