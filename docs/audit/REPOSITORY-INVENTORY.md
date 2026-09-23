# REPOSITORY-INVENTORY.md

**Repository:** belfegor442/Monix-31ago-stable  
**Date:** 2026-09-14  
**Commit:** `316ea2d` (HEAD)  
**Method:** Full tree scan + build system analysis + source file cross-reference

---

## 1. ├ürbol Actual del Repositorio

```
Monix-31ago-stable-repo/
Ôö£ÔöÇÔöÇ CMakeLists.txt                  ÔåÉ Build system (BROKEN ÔÇö see ┬º5)
Ôö£ÔöÇÔöÇ build_tests.bat                 ÔåÉ Builds 9 test executables
Ôö£ÔöÇÔöÇ AUDIT-REPORT.md                 ÔåÉ Previous audit (45 findings, 13 fixed)
Ôö£ÔöÇÔöÇ CHANGELOG-AUDIT.md              ÔåÉ 12 fixes documented
Ôö£ÔöÇÔöÇ README.md                       ÔåÉ Brief project overview
Ôö£ÔöÇÔöÇ .gitignore
Ôöé
Ôö£ÔöÇÔöÇ src/                            ÔåÉ REFACTORED tree (partial)
Ôöé   Ôö£ÔöÇÔöÇ core/                       ÔåÉ 107 .cpp files (events, eventbus, validation, collectors, etc.)
Ôöé   Ôö£ÔöÇÔöÇ native/                     ÔåÉ 18 .cpp + 4 .h (INCOMPLETE ÔÇö see ┬º3)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ main.cpp
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ vulkan_renderer.cpp/h
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ renderer_vk_unity.cpp
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ TelemetryInternal.hpp
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ render_backend.h, runtime_state.h
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ config/
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ core/ (TextUtils)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ GL/ (glext.h)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ KHR/ (khrplatform.h)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ kernel/ (KernelDiagnostics, KernelSelfTest)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ logging/ (LogEntry.hpp ONLY)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ renderer_vk/ (full Vulkan backend ÔÇö DUPLICATED)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ settings/ (SettingsRegistry + MonixConfigTypes)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ telemetry/ (Collectors.cpp + Snapshot.hpp ONLY)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ transitions/ (4 .cpp files)
Ôöé   Ôöé   ÔööÔöÇÔöÇ ui/ (AppState.hpp, CoreMonitorTheme.hpp ONLY)
Ôöé   ÔööÔöÇÔöÇ build_tests.bat
Ôöé
Ôö£ÔöÇÔöÇ Monix/Monix/                    ÔåÉ MONOLITHIC application (THE REAL BUILD)
Ôöé   Ôö£ÔöÇÔöÇ build.ps1                   ÔåÉ AUTHORITATIVE build system (469 lines)
Ôöé   Ôö£ÔöÇÔöÇ build_run.bat               ÔåÉ Wrapper that calls build.ps1
Ôöé   Ôö£ÔöÇÔöÇ build_tests.bat             ÔåÉ Builds 10 test executables
Ôöé   Ôö£ÔöÇÔöÇ publish.ps1                 ÔåÉ GitHub release script
Ôöé   Ôö£ÔöÇÔöÇ monix.ini                   ÔåÉ Runtime config
Ôöé   Ôö£ÔöÇÔöÇ src/native/                 ÔåÉ FULL application source (200+ .cpp)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ main.cpp, MonixApp.cpp, AppWindowProc.cpp, AppRenderer.cpp
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ TelemetryThread.cpp
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ renderer_vk/            ÔåÉ DUPLICATE of src/native/renderer_vk/
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ crash/, logging/, ui/, scram/, settings/, updater/
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ telemetry/ (full collector tree)
Ôöé   Ôöé   Ôö£ÔöÇÔöÇ shader/, platform/, app/, core/
Ôöé   Ôöé   ÔööÔöÇÔöÇ tests/ (test stubs + unity files)
Ôöé   Ôö£ÔöÇÔöÇ login/ (kernel boot + auth)
Ôöé   Ôö£ÔöÇÔöÇ sensors/ (hardware.c + cpu.asm)
Ôöé   Ôö£ÔöÇÔöÇ Shaders/ (GLSL, Slang presets, tests)
Ôöé   Ôö£ÔöÇÔöÇ themes/
Ôöé   Ôö£ÔöÇÔöÇ installer/ (install.bat + uninstall.bat)
Ôöé   Ôö£ÔöÇÔöÇ tests/ (SCRAM tests + shader test data)
Ôöé   Ôö£ÔöÇÔöÇ docs/
Ôöé   ÔööÔöÇÔöÇ cache_test/
Ôöé
Ôö£ÔöÇÔöÇ original/                       ÔåÉ PRE-REFACTOR originals (16 files)
Ôöé   Ôö£ÔöÇÔöÇ main_original.cpp
Ôöé   Ôö£ÔöÇÔöÇ login/ (BootUp, KernelDisplay, etc.)
Ôöé   Ôö£ÔöÇÔöÇ settings/, shader_panel/, transitions/, types/
Ôöé
Ôö£ÔöÇÔöÇ tests/                          ÔåÉ Core unit tests (31 files)
Ôöé   ÔööÔöÇÔöÇ core/ (collectors, eventbus, events, validation)
Ôöé
Ôö£ÔöÇÔöÇ docs/                           ÔåÉ Documentation
Ôöé
ÔööÔöÇÔöÇ Monix-2ago-unestable/           ÔåÉ FULL REPOSITORY SNAPSHOT (482 .cpp)
    Ôö£ÔöÇÔöÇ CMakeLists.txt              ÔåÉ Older copy (different RC path)
    Ôö£ÔöÇÔöÇ src/, Monix/, original/, tests/
    ÔööÔöÇÔöÇ [NOT referenced by any build system]
```

---

## 2. Clasificaci├│n de Componentes

### `src/` ÔÇö Refactored Tree

| Sub├írbol | Estado | Notas |
|----------|--------|-------|
| `src/core/` (107 .cpp) | **ACTIVE** | Compilable como `monix_core` est├ítica. Events, eventbus, validation, collectors, security, platform |
| `src/native/main.cpp` | **ACTIVE** | Entry point usado por CMakeLists.txt |
| `src/native/vulkan_renderer.cpp/h` | **ACTIVE** | Vulkan renderer principal (referenciado por CMake) |
| `src/native/renderer_vk/` | **DUPLICATED** | Copia id├®ntica de `Monix/Monix/src/native/renderer_vk/` |
| `src/native/kernel/` | **ACTIVE** | KernelDiagnostics + KernelSelfTest (compilados por CMake) |
| `src/native/transitions/` | **ACTIVE** | 4 archivos .cpp (compilados por CMake, NO por build.ps1) |
| `src/native/settings/` | **ACTIVE** | SettingsRegistry (compilado por CMake) |
| `src/native/telemetry/` | **STUB** | Solo Collectors.cpp (1 l├¡nea `#include`) + Snapshot.hpp |
| `src/native/logging/` | **STUB** | Solo LogEntry.hpp |
| `src/native/ui/` | **STUB** | Solo AppState.hpp + CoreMonitorTheme.hpp |
| `src/native/config/` | **STUB** | Solo MonixConfigTypes.hpp |
| `src/native/core/` | **STUB** | Solo TextUtils.cpp/hpp + Types.hpp |
| `src/native/*.cpp` (test unity) | **DEAD** | 12 test unity files compilados por .bat, no por CMake |
| `src/native/runtime_state.h` | **LEGACY** | Header sin referencia en build |
| `src/native/render_backend.h` | **LEGACY** | Header sin referencia en build |

### `Monix/Monix/` ÔÇö Monolithic Tree

| Sub├írbol | Estado | Notas |
|----------|--------|-------|
| `Monix/Monix/src/native/` | **ACTIVE** | Build.ps1 compila ~80+ archivos de aqu├¡ |
| `Monix/Monix/login/` | **ACTIVE** | Kernel boot + auth (compilado por build.ps1) |
| `Monix/Monix/sensors/` | **ACTIVE** | hardware.c + cpu.asm |
| `Monix/Monix/Shaders/` | **ACTIVE** | GLSL + Slang presets + tests |
| `Monix/Monix/renderer_vk/` | **DUPLICATED** | Espejo de `src/native/renderer_vk/` |
| `Monix/Monix/tests/` | **ACTIVE** | SCRAM tests + shader test data |
| `Monix/Monix/installer/` | **ACTIVE** | install.bat + uninstall.bat |
| `Monix/Monix/docs/` | **ACTIVE** | Documentation |
| `Monix/Monix/themes/` | **ACTIVE** | Theme files |
| `Monix/Monix/0a6d0857b27dea91.*` | **DEAD** | Archivos sueltos de testing |
| `Monix/Monix/MEGA_BEZEL_*` | **DEAD** | Reportes de fases anteriores |
| `Monix/Monix/pass_captures/` | **DEAD** | Datos de captura |
| `Monix/Monix/PHASE4_VISUAL_REPORT.txt` | **DEAD** | Reporte hist├│rico |

### `original/` ÔÇö Legacy

| Componente | Estado | Notas |
|-----------|--------|-------|
| `original/main_original.cpp` | **LEGACY** | Original pre-refactor |
| `original/login/` | **LEGACY** | Login originals |
| `original/settings/` | **LEGACY** | Settings originales |
| `original/shader_panel/` | **LEGACY** | ShaderBrowserPanel original |
| `original/transitions/` | **LEGACY** | Transitions originales |
| `original/types/` | **LEGACY** | TextUtils original |

### `tests/` ÔÇö Core Tests

| Componente | Estado | Notas |
|-----------|--------|-------|
| `tests/core/collectors/` (15 files) | **ACTIVE** | Unit tests para collectors |
| `tests/core/eventbus/` (1 file) | **ACTIVE** | EventBus tests |
| `tests/core/events/` (2 files) | **ACTIVE** | Event system tests |
| `tests/core/validation/` (1 file) | **ACTIVE** | Validation tests |

### `Monix-2ago-unestable/` ÔÇö Archive

| Componente | Estado | Notas |
|-----------|--------|-------|
| Todo el ├írbol (482 .cpp) | **ARCHIVE** | Snapshot completo del repo en fecha anterior. NO referenciado por ning├║n build |

---

## 3. Fuentes No Compiladas (src/native/)

Los siguientes archivos/directorios existen en `src/native/` pero est├ín **referenciados por CMakeLists.txt** bajo rutas que **no existen**:

| Referencia CMake | Ruta Esperada | Estado |
|-----------------|---------------|--------|
| `${MONIX_NATIVE}/Draw.cpp` | `src/native/Draw.cpp` | **MISSING** |
| `${MONIX_NATIVE}/Telemetry.cpp` | `src/native/Telemetry.cpp` | **MISSING** |
| `${MONIX_NATIVE}/Input.cpp` | `src/native/Input.cpp` | **MISSING** |
| `${MONIX_NATIVE}/resources.rc` | `src/native/resources.rc` | **MISSING** (real: `Monix/Monix/src/native/resources.rc`) |
| `src/native/app/` | Directorio completo | **MISSING** |
| `src/native/platform/` | Directorio completo | **MISSING** |
| `src/native/crash/` | Directorio completo | **MISSING** |
| `src/native/scram/` | Directorio completo | **MISSING** |
| `src/native/updater/` | Directorio completo | **MISSING** |

Estos archivos/directorios existen solamente en `Monix/Monix/src/native/`.

---

## 4. Fuentes Compiladas

### build.ps1 (AUTORITATIVO ÔÇö genera Monix.exe)

Compila **~80+ archivos .cpp** de `Monix/Monix/src/native/`, organizados en:

| Categor├¡a | Archivos | Origen |
|-----------|----------|--------|
| Core (main, app, UI) | 8 | `src/native/*.cpp` |
| Vulkan renderer | ~30+ | `src/native/renderer_vk/**/*.cpp` |
| Settings | 3 | `src/native/settings/` |
| Core (TextUtils) | 1 | `src/native/core/` |
| Telemetry (collectors) | 14 | `src/native/telemetry/collectors/` |
| Telemetry (snapshot) | 4 | `src/native/telemetry/snapshot/` |
| Telemetry (state) | 4 | `src/native/telemetry/state/` |
| Telemetry (runtime) | 1 | `src/native/telemetry/runtime/TelemetryThread.cpp` |
| Telemetry (other) | 3 | ChangeDetector, EnvironmentCollector, etc. |
| SCRAM | 1 + 25 rules | `src/native/scram/` |
| Logging | 6 | `src/native/logging/` |
| Login (kernel) | 6 | `login/` |
| Crash | 2 | `src/native/crash/` |
| Updater | 1 | `src/native/updater/` |
| Sensors | 2 | `sensors/hardware.c` + `sensors/cpu.asm` |
| OpenGL | 1 | `src/native/renderer_vk/opengl/GlBackend.cpp` |
| Shader (GLSL parser) | 1 | `src/native/shader/` |
| Platform | 1 | `src/native/platform/win32/WindowFactory.cpp` |
| App lifecycle | 2 | `src/native/app/lifecycle/` |
| App bootstrap | 1 | `src/native/app/bootstrap/CliParser.cpp` |

### CMakeLists.txt (ROTO ÔÇö genera targets parciales)

Compila **~30 archivos** de:
- `src/core/**/*.cpp` ÔåÆ `monix_core` static library (~107 files)
- `src/native/` (only files that exist: main.cpp, vulkan_renderer.cpp, kernel/*.cpp)
- `Monix/Monix/login/` (6 files)
- `Monix/Monix/sensors/` (2 files)
- `Monix/Monix/src/native/scram/` + `scram/rules/` (26 files)
- `Monix/Monix/src/native/logging/` (3 files by name)
- `Monix/Monix/src/native/renderer_vk/opengl/GlBackend.cpp`
- `Monix/Monix/src/native/settings/SettingsRegistry.cpp`
- `Monix/Monix/src/native/core/TextUtils.cpp`
- `Monix/Monix/src/native/telemetry/Collectors.cpp`
- `src/native/transitions/` (4 files)
- `tests/core/**/*.cpp` ÔåÆ `monix_tests`

### build_tests.bat (REPO ROOT ÔÇö genera 9 test executables)

Compila test unity files + test mains para:
1. shader_runtime_tests.exe
2. production_hardening_tests.exe
3. integration_tests.exe
4. shader_library_tests.exe
5. shader_library_compiler_tests.exe
6. shader_browser_panel_tests.exe
7. gpu_validation_tests.exe
8. fase13_validation_tests.exe
9. external_compat_tests.exe

---

## 5. Dependencias Cruzadas

```
CMakeLists.txt
  Ôö£ÔöÇÔöÇ usa GLOB_RECURSE sobre src/core/           ÔåÆ monix_core (STATIC)
  Ôö£ÔöÇÔöÇ referencia src/native/Draw.cpp              ÔåÆ NO EXISTE
  Ôö£ÔöÇÔöÇ referencia src/native/Telemetry.cpp         ÔåÆ NO EXISTE
  Ôö£ÔöÇÔöÇ referencia src/native/Input.cpp             ÔåÆ NO EXISTE
  Ôö£ÔöÇÔöÇ referencia src/native/resources.rc          ÔåÆ NO EXISTE (real: Monix/)
  Ôö£ÔöÇÔöÇ referencia src/native/transitions/*.cpp     ÔåÆ EXISTE (4 archivos)
  Ôö£ÔöÇÔöÇ referencia Monix/Monix/login/*.cpp          ÔåÆ EXISTE
  Ôö£ÔöÇÔöÇ referencia Monix/Monix/sensors/*            ÔåÆ EXISTE
  Ôö£ÔöÇÔöÇ referencia Monix/Monix/src/native/scram/    ÔåÆ EXISTE
  Ôö£ÔöÇÔöÇ referencia Monix/Monix/src/native/logging/  ÔåÆ EXISTE (parcial)
  ÔööÔöÇÔöÇ NO referencia:
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/MonixApp.cpp
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/AppWindowProc.cpp
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/AppRenderer.cpp
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/telemetry/ (14 collectors)
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/telemetry/snapshot/ (4 files)
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/telemetry/state/ (4 files)
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/ui/ (FontManager + render)
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/settings/ (SettingHelpers, SettingDefs, SettingSerializer)
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/updater/AutoUpdater.cpp
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/crash/ (2 files)
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/renderer_vk/ (25+ VK files)
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/app/ (bootstrap + lifecycle)
      Ôö£ÔöÇÔöÇ Monix/Monix/src/native/platform/ (WindowFactory)
      ÔööÔöÇÔöÇ Monix/Monix/src/native/shader/ (GlslpPresetParser)

build.ps1 (AUTORITATIVO)
  Ôö£ÔöÇÔöÇ compila ~80+ archivos de Monix/Monix/src/native/
  Ôö£ÔöÇÔöÇ compila Monix/Monix/login/ (6 files)
  Ôö£ÔöÇÔöÇ compila sensors/ (hardware.c + cpu.asm)
  Ôö£ÔöÇÔöÇ compila src/core/**/*.cpp via wildcard
  Ôö£ÔöÇÔöÇ NO compila src/native/ (excepto src/native/main.cpp references)
  ÔööÔöÇÔöÇ NO compila src/native/transitions/

src/native/renderer_vk/    ÔåÉ DUPLICADO
Monix/Monix/src/native/renderer_vk/  ÔåÉ DUPLICADO (copia id├®ntica)
```

---

## 6. Riesgos Encontrados

### CR├ìTICOS

| # | Riesgo | Impacto |
|---|--------|---------|
| C1 | **CMakeLists.txt no puede compilar el ejecutable completo.** Falta ~50 archivos que solo existen en `Monix/Monix/` | El target `monix` de CMake no linkagea ÔÇö errores de linker masivos |
| C2 | **build.ps1 apunta a `D:\Monix-10sept-stable\Monix-31ago-stable\Monix-2ago-unestable\` en build_run.bat** | La ruta est├í hardcoded al directorio del build anterior, no al repo clonado |
| C3 | **Renderer_vk DUPLICADO entre `src/native/renderer_vk/` y `Monix/Monix/src/native/renderer_vk/`** | Cambios en uno no se reflejan en otro; el build usa la copia de Monix/ |
| C4 | **CMakeLists.txt referencia archivos fantasma** (`Draw.cpp`, `Telemetry.cpp`, `Input.cpp`) ÔÇö a├║n despu├®s del FIX-11/12 del audit anterior | La auditor├¡a anterior dice que los removi├│, pero siguen listados en el HEAD actual |

### ALTOS

| # | Riesgo | Impacto |
|---|--------|---------|
| A1 | **`/w` (suppress ALL warnings)** en los 3 targets de CMake + build.ps1 | No se detectan bugs en compile-time |
| A2 | **`GLOB_RECURSE` para sources** en CMake | Agregar/quitar archivos no se detecta sin reconfigure |
| A3 | **`monix_tests` no tiene framework de tests** ni `ctest` integration | No hay forma de ejecutar tests desde CMake |
| A4 | **KernelSelfTest referencia s├¡mbolos de test** en el target `monix` (no `monix_tests`) | 153 errores de linker si se compila completo |
| A5 | **~90 function pointers Vulkan son `static`** en vulkan_renderer.cpp | No visibles desde renderer_vk_unity.cpp ÔÇö 8 errores de linker |
| A6 | **`src/core/` tiene 107 archivos .cpp** pero `monix_tests` solo linkea `monix_core` sin Win32 libs | Tests no pueden probar c├│digo que depende de Win32 |

### MEDIOS

| # | Riesgo | Impacto |
|---|--------|---------|
| M1 | **`Monix-2ago-unestable/` (482 .cpp) es un snapshot completo no archivado** | Confusi├│n, duplicaci├│n de espacio, unclear si es backup o alternativa |
| M2 | **`original/` (16 files) sin referencia** | No se sabe si son alternativas o legacy |
| M3 | **Test unity files en `src/native/`** (12 archivos `*_test_unity.cpp`) mezclados con source principal | No separados de la aplicaci├│n |
| M4 | **`Monix/Monix/build_tests.bat`** referencia rutas relativas que asumen `cd` al directorio correcto | Fr├ígil, puede fallar desde otras ubicaciones |
| M5 | **No hay `.github/workflows/`** ÔÇö sin CI/CD | Sin validaci├│n autom├ítica |
| M6 | **`/Zm800` inconsistente** ÔÇö en monix pero no en monix_core | Posible problema con headers grandes |
| M7 | **No hay `CMAKE_BUILD_TYPE` default** | En single-config generators, sin optimizaci├│n por defecto |
| M8 | **No hay `install()` rules** | No se puede instalar v├¡a CMake |

### BAJO

| # | Riesgo | Impacto |
|---|--------|---------|
| L1 | **`/D` flags redundantes** en `target_compile_options` para monix_core | Code smell, no funcional |
| L2 | **ASM_MASM habilitado dos veces** en CMake | Redundante |
| L3 | **Archivos sueltos en Monix/Monix/** (0a6d0857b27dea91.*, MEGA_BEZEL_*, PHASE4_*) | Clutter |
| L4 | **README.md m├¡nimo** | No documenta setup, build, o arquitectura |
| L5 | **Sin `set(CMAKE_BUILD_TYPE)` default** | En single-config generators, sin optimizaci├│n por defecto |
| L6 | **winhttp.lib linkado por build.ps1 pero no por CMake** | Diferencia entre sistemas de build |
| L7 | **wbemuuid + shcore linkados por CMake pero no por build.ps1** | Diferencia entre sistemas de build |

---

## 7. Recomendaci├│n de Reorganizaci├│n

### ├ürbol Oficial: `Monix/Monix/src/native/`

**`build.ps1`** es el sistema de build autoritativo. El ejecutable se genera desde `Monix/Monix/`. CMakeLists.txt es un intento de reestructuraci├│n que no se complet├│.

### Prioridad de acci├│n:

1. **Unificar el ├írbol de fuentes**: Mover todo el c├│digo de `Monix/Monix/src/native/` a `src/native/` (la ubicaci├│n que CMake espera)
2. **O eliminar `src/` y reescribir CMakeLists.txt** para apuntar a `Monix/Monix/`
3. **Resolver la duplicaci├│n de renderer_vk/**: Decidir cu├íl es la fuente y eliminar la otra
4. **Archivar `Monix-2ago-unestable/`** al repo `Archive`
5. **Archivar `original/`** al repo `Archive`
6. **Separar test unity files** del source principal
7. **Corregir build_run.bat** para apuntar al directorio correcto

### Mapa de dependencias real (solo build.ps1):

```
build.ps1
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/*.cpp (main, MonixApp, AppWindowProc, ...)
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/app/**/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/core/TextUtils.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/crash/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/logging/**/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/renderer_vk/**/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/scram/**/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/settings/**/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/shader/**/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/telemetry/**/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/updater/**/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/ui/**/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/src/native/platform/**/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/login/*.cpp
Ôö£ÔöÇÔöÇ Monix/Monix/sensors/hardware.c
Ôö£ÔöÇÔöÇ Monix/Monix/sensors/cpu.asm
Ôö£ÔöÇÔöÇ src/core/**/*.cpp (via wildcard)
Ôö£ÔöÇÔöÇ tests/core/**/*Tests.cpp (via wildcard)
ÔööÔöÇÔöÇ librer├¡as Win32 (23 libs)
```
