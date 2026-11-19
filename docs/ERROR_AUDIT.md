> HISTORICAL SNAPSHOT — generated in September 2026 against an earlier directory layout. Paths, file locations, line numbers, and proposed fixes in this report are not current instructions. The canonical source layout is documented in PROJECT_STRUCTURE.md. Production code now lives under src/core and src/windows; tests live under tests; runtime assets live under runtime.
================================================================================
  MONIX ERROR AUDIT COMPLETO
  Fecha: 2026-09-17
  Commit base: bdfe59f (5 commits behind en local, pulled)
================================================================================

--- RESUMEN ---
  Errores visibles en build: 198 (MSVC cap a 100/TU, solo 5 TUs compilaron)
  Errores estimados totales: 9000+ (reportados por usuario)
  Root causes identificados: 5
  Archivos a modificar: ~35

--- DISTRIBUCION POR ERROR CODE ---
  48x C2011  - Redefinition (LEAF/CORE duplicacion renderer_vk)
  36x C2065  - Undeclared identifier (cascading from C2011)
  25x C2838  - Invalid member declaration (missing enum Transition*)
  24x C2131  - Expression not constant (cascading from missing enum)
  19x C2039  - Not a member (field name mismatches)
  18x C2051  - Case expression not constant (cascading from enum)
  13x C2027  - Type undefined (cascading from C2011)
   4x C2955  - Use of deleted function
   3x C2084  - Function already has body
   3x C2079  - Undefined struct
   2x C1003  - Error count exceeds 100
   1x C7741  - Aggregation not allowed
   1x C2737  - Const object must be initialized
   1x C2953  - Template argument deduction failed

================================================================================
CAUSA RAIZ 1: DUPLICACION LEAF/CORE renderer_vk
================================================================================
  PROBLEMA:
    src/native/renderer_vk/ tiene COPIAS COMPLETAS de todos los headers y .cpp
    del CORE tree (Monix/Monix/src/native/renderer_vk/). ~170 archivos.
    El CMakeLists tiene include paths para AMBOS arboles.
    MSVC encuentra la misma definicion 2 veces -> 48 C2011.
    Esto bloquea la compilacion de TODOS los .cpp del renderer_vk.

  ARCHIVOS AFECTADOS: ~170 archivos en src/native/renderer_vk/

  FIX: Eliminar src/native/renderer_vk/ COMPLETAMENTE.
    - Los .cpp del CORE se compilan desde Monix/Monix/src/native/renderer_vk/
    - Los .cpp del LEAF en src/native/renderer_vk/ NO se compilan (no estan en vcxproj)
    - main.cpp necesita updates en sus #include paths

  IMPACTO: Resuelve 48 C2011 + 36 C2065 + 13 C2027 + cascading = ~100+ errores

================================================================================
CAUSA RAIZ 2: Config::Transition* MISSING
================================================================================
  PROBLEMA:
    SettingsRegistry.cpp usa 7 SettingId enum values y 7 Config struct fields
    que NO existen en la version CORE de MonixConfigTypes.hpp.
    El LEAF MonixConfigTypes.hpp (src/native/settings/) era un redirect pero
    apunta al CORE que no tiene estos campos.

  ENUM VALUES FALTANTES (en SettingId):
    TransitionEnabled        (despues de ProcessPriority)
    TransitionDurationMs
    TransitionScanlineWidth
    TransitionIntensity
    TransitionDistortion
    TransitionNoise
    TransitionFlicker

  CONFIG FIELDS FALTANTES:
    bool   transitionEnabled        = true;
    double transitionDurationMs     = 220.0;
    double transitionScanlineWidth  = 0.012;
    double transitionIntensity      = 0.8;
    double transitionDistortion     = 0.002;
    double transitionNoise          = 0.015;
    double transitionFlicker        = 0.025;

  TAMBIEN: kSettingCount en SettingsRegistry.hpp debe cambiar de 71 a 78.

  ARCHIVOS A MODIFICAR:
    Monix/Monix/src/native/settings/MonixConfigTypes.hpp (agregar 7 enum + 7 fields)
    Monix/Monix/src/native/settings/SettingsRegistry.hpp (kSettingCount = 78)

  IMPACTO: Resuelve 25 C2838 + 24 C2131 + 18 C2051 = 49 errores

================================================================================
CAUSA RAIZ 3: FIELD NAME MISMATCHES (LEAF vs CORE)
================================================================================
  PROBLEMA:
    CORE Snapshot.hpp usa nombres diferentes a los del LEAF original.
    main.cpp, Collectors.cpp y otros archivos LEAF refieren los nombres viejos.

  CAMBIOS DE NOMBRE:
    selfHashVerified      -> selfHashComputed     (int)
    cpuTempC              -> cpuCoreTempC         (double)
    cpuTempEstimated      -> (verificar en CORE)
    SystemSnapshot        -> monix::Snapshot      (tipo)
    CountTcpResets        -> (funcion no definida en CORE)
    FormatTemperature     -> (cambio en signature)
    selfSignatureValid    -> (verificar si existe en CORE)

  ARCHIVOS A MODIFICAR:
    src/native/main.cpp (lineas ~2786, 3244, 3899, etc.)
    src/native/telemetry/Collectors.cpp (linea 461)
    src/native/ui/CoreMonitorTheme.hpp (redirect a CORE - ya correcto)

  IMPACTO: Resuelve 19 C2039 + cascading

================================================================================
CAUSA RAIZ 4: REDIRECT PATHS INCORRECTOS
================================================================================
  PROBLEMA:
    28 archivos .hpp en src/native/ son redirects a CORE pero con paths rotos.
    Apuntan a: ../../../telemetry/Snapshot.hpp
    Deberian:  ../../../Monix/Monix/src/native/telemetry/Snapshot.hpp

  ARCHIVOS CON REDIRECTS ROTOS (28):
    config/MonixConfig.hpp
    core/TextUtils.hpp
    core/Types.hpp
    logging/LogEntry.hpp
    renderer_vk/opengl/GlBackend.hpp
    renderer_vk/vulkan/VulkanBackend.hpp
    settings/MonixConfigTypes.hpp
    settings/SettingsRegistry.hpp
    telemetry/Collectors.hpp
    telemetry/Snapshot.hpp
    ui/AppState.hpp
    ui/CoreMonitorTheme.hpp
    ui/Win98Theme.hpp
    ui/Win98Types.hpp
    vulkan-headers/vulkan.hpp (+ 13 mas de vulkan-headers)

  FIX: Corregir cada redirect para que incluya "Monix/Monix/src/native/" en el path.
    Formula: dots = depth_del_directorio + 2
    Ejemplo: src/native/telemetry/Snapshot.hpp -> 3 dots + Monix/Monix/src/native/

  IMPACTO: Resuelve C1083 (file not found) para TUs que usan estos headers

================================================================================
CAUSA RAIZ 5: TYPE MISMATCHES EN CORE
================================================================================
  PROBLEMA 1: AnomalyDetector.hpp linea 130
    "sigma from mean" (narrow char) concatenado con std::wstring
    FIX: Cambiar a L"sigma from mean"

  PROBLEMA 2: MonixCore.hpp linea 206
    BroadcastStatus() recibe const std::string& pero GenerateStatusJson() retorna wstring
    FIX: Convertir wstring a string antes de llamar

  ARCHIVOS:
    Monix/Monix/src/native/core/anomaly/AnomalyDetector.hpp
    Monix/Monix/src/native/core/MonixCore.hpp

  IMPACTO: Resuelve 2 errores de tipos

================================================================================
ORDEN DE EJECUCION
================================================================================
  1. Escribir este audit a ERROR_AUDIT.txt
  2. Eliminar src/native/renderer_vk/ completo (~170 archivos)
  3. Corregir 28 redirect paths en src/native/
  4. Agregar Transition* a MonixConfigTypes.hpp + kSettingCount
  5. Renombrar campos en main.cpp/Collectors.cpp
  6. Fix AnomalyDetector.hpp + MonixCore.hpp
  7. Fix main.cpp include paths (renderer_vk/public -> renderer_vk/api, etc.)
  8. Rebuild completo y verificar error count
  9. Commit y push
