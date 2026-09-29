# Monix

Monitor de sistema nativo para Windows (Win32, C++20) con render retro-terminal
(Vulkan/OpenGL + superficie CRT), telemetría multi-subsistema, diagnósticos de
shader/runtime y análisis de riesgo **S.C.R.A.M.** (29 reglas).

Este directorio contiene el código de la aplicación, assets y el script de build.

## Build

Desde la raíz del repositorio:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "Monix\Monix\build.ps1"
```

Salida: `Monix/Monix/build/Monix.exe` (helper de temperatura `Monix.Hw.exe` en
`build/`).

Requisitos: Visual Studio 2022 Build Tools (cl.exe x64, `/W4`, C++20), Windows
SDK 10.0.26100. El build compila con **0 avisos**.

## Tests

```powershell
& "Monix\Monix\build\Monix.exe" --test
```

- Core (colecciones + pipeline de eventos): **17/17**
- Renderer (pipeline + runtime Vulkan): **19/21** — los 2 FAIL requieren
  `slangc.exe` en PATH (ausente en este entorno; preexistente)

## Layout

| Path | Purpose |
|------|---------|
| `src/native` | App: MonixApp, UI, runtime de telemetría, scrm, updater |
| `src/core` | Ultra Logger: colecciones, eventbus, validación, seguridad |
| `tests/core` | Tests unitarios de core (suite `--test`) |
| `Monix/Monix` | Fuentes de la app, assets y `build.ps1` |
| `docs` | Arquitectura, auditorías, plan de refactor, convenciones |

## Docs

- `docs/ARCHITECTURE.md` — pipeline de datos, relay (`relay_enabled`),
  detección de anomalías, trabajo futuro
- `docs/refactor-plan.md` — plan histórico de split de main.cpp
- `docs/naming-conventions.md` — reglas de nombres de archivos/directorios
- `docs/BUG_AUDIT.md` — auditoría de 561 bugs (2026-09-18)
- `docs/ERROR_AUDIT.md` — auditoría de errores de build (2026-09-17)

## Configuración

- `monix.ini` (raíz de la app, junto a `build/`): settings persistentes, p. ej.
  `relay_enabled=true` habilita el relay WS `8421` + HTTP `8422` (off por
  defecto; requiere reinicio).
- Canal de updates: `update_server` en `monix.ini` apunta al ws-server de
  actualización (default `https://127.0.0.1:8080`).
