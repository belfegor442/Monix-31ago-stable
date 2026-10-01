# Monix — Informe de auditoría y estabilización

**Fecha:** 2026-10-01  
**Repositorio:** `belfegor442/Monix-31ago-stable`  
**Rama auditada:** `fix/anomaly-thresholds`  
**Rama base:** `master`  
**PR de referencia:** [#6 — Stabilize telemetry, configuration, UI synchronization, and legacy runtime paths](https://github.com/belfegor442/Monix-31ago-stable/pull/6)  
**Issue principal:** [#7 — Telemetría: validar frescura y errores en todos los recolectores](https://github.com/belfegor442/Monix-31ago-stable/issues/7)

> **Estado ejecutivo:** se han aplicado correcciones de estabilización en la rama, pero no existe todavía validación de compilación y ejecución en Windows en este entorno. Este informe no declara el PR listo para integrar ni la aplicación lista para distribuir.

## 1. Objetivo y alcance

El objetivo de esta intervención es reducir errores de concurrencia, estado obsoleto, contaminación entre muestras y discrepancias entre configuración persistida y configuración en ejecución. La auditoría se centra en el runtime nativo de Windows, el pipeline de telemetría, el consumidor de snapshots, la sincronización de la UI, la gestión de configuración y las rutas de cierre.

Quedan fuera de alcance las nuevas funcionalidades de producto y la validación end-to-end del auto-updater. La existencia de issues de arquitectura o herramientas se documenta, pero no se considera resuelta por esta rama salvo que exista una modificación y una comprobación específica.

## 2. Resumen de estado

| Área | Resultado de la revisión | Validación |
|---|---|---|
| Integridad de `Snapshot.hpp` | Esquema completo restaurado; los marcadores de validez son aditivos | Inspección del archivo en la rama |
| Ciclo de snapshots | Se vacían listas de procesos y flujos antes de reconstruirlas | Inspección del código; falta prueba en ejecución |
| Validez de telemetría | Marcadores explícitos para CPU, RAM, disco, red, procesos y temperatura | Inspección del productor y consumidor |
| Recolectores de sistema | Reinicio de campos propios antes de consultas susceptibles de fallar | Inspección de los recolectores modificados |
| Configuración | Copias sincronizadas y reaplicación de ajustes compatibles en recarga | Inspección del código |
| Concurrencia y cierre | Se sincronizan rutas de UI y se espera al fin del hilo de telemetría | Inspección del código; falta prueba de estrés |
| Tests y build de Windows | No ejecutados desde este entorno | Pendiente |
| Pull request | Abierto en borrador; requiere revisión y validación | Estado de GitHub consultado durante esta auditoría |

## 3. Hallazgos técnicos y cambios realizados

### 3.1 Integridad del modelo Snapshot

Se detectó que una modificación anterior del esquema había eliminado accidentalmente el preámbulo de la estructura y campos de `Snapshot`. Esto podía causar errores de compilación y romper consumidores que dependen de campos históricos. Se restauró el esquema completo y se mantuvieron los nuevos indicadores como campos adicionales.

Archivo: `Monix/Monix/src/native/telemetry/Snapshot.hpp`

Indicadores añadidos:
- `thermalSampled`
- `cpuSampleValid`
- `ramSampleValid`
- `diskSampleValid`
- `networkSampleValid`
- `processSampleValid`

**Criterio de diseño:** un marcador de validez debe complementar los datos existentes, no reemplazar ni eliminar parte del contrato compartido.

### 3.2 Contaminación entre muestras

El poller inicializa cada muestra a partir del snapshot anterior. Esto exige que las colecciones y campos que se reconstruyen en cada ciclo se reinicien antes de volver a poblarse.

Cambios realizados en `SnapshotPoller.cpp`:
- Se limpia `snapshot.processes` antes de enumerar procesos.
- Se limpia `snapshot.flows` antes de reconstruir los flujos de red.
- Se reinician los indicadores de validez de las muestras que deben producirse en cada ciclo.
- Se captura bajo `stateMutex_` el contador de muestras, la existencia de muestra previa y el número de hilos anterior; el ciclo usa esas copias locales.
- Se calcula `collectedAtWallMs` con hora de pared de Windows convertida a milisegundos Unix, en vez de almacenar el uptime de `GetTickCount64()` bajo un campo que representa hora de pared.
- Se elimina una consulta vacía de recuento de handles de proceso cuyo resultado se descartaba.

**Riesgo residual:** las pruebas deben comprobar que las colecciones no crecen artificialmente, que una muestra vacía real se distingue de un fallo de enumeración y que los deltas de contadores siguen siendo correctos en el primer ciclo y tras un fallo intermedio.

### 3.3 Semántica de validez y frescura

El consumidor usa los indicadores de validez para registrar éxito o fallo de CPU, RAM, disco, red y procesos. La temperatura dispone de `thermalSampled`, ya que el recolector térmico se ejecuta con menor frecuencia que otros recolectores.

Cambios realizados:
- La línea base térmica solo se actualiza cuando se ha realizado una muestra térmica.
- La evaluación de riesgo y las alertas térmicas respetan el indicador de muestra.
- La salud de los recolectores de CPU/RAM/disco/red/procesos no se marca como correcta basándose exclusivamente en valores numéricos heredados.
- Los diagnósticos de red solo se marcan como válidos cuando la enumeración de adaptadores o las sondas de ping/DNS indican una consulta utilizable.

**Riesgo residual:** la política de validez necesita pruebas específicas para resultados parciales. Un resultado de cero puede ser válido en algunos campos y significar “dato ausente” en otros; no se debe imponer una interpretación uniforme sin considerar cada métrica. También debe definirse claramente cómo se propaga la antigüedad del último valor válido cuando un recolector no se ejecuta en un ciclo.

### 3.4 Recolectores del sistema y valores obsoletos

Se revisaron campos que podían conservar datos del snapshot anterior cuando una llamada del sistema fallaba.

| Archivo | Cambio documentado |
|---|---|
| `SchedulerCollector.cpp` | Los contadores absolutos y los estados de hilos se reinician antes de volver a calcularlos; evita sumar contadores absolutos sobre una copia previa. |
| `NetworkCollectors.cpp` | Se limpian campos de adaptadores, velocidades, gateways, proxy y listas asociadas antes de las consultas. |
| `SecurityCollector.cpp` | Se reinician los resultados de seguridad; se evita que `uacConsentProcesses` se acumule entre llamadas y que `selfHashComputed` permanezca activo tras un fallo. |
| `OsKernelCollector.cpp` | Se reinician inventario de drivers y contadores de kernel antes de las consultas nativas. |
| `RegistryCollector.cpp` | Se reinician resultados de registro antes de consultar; se separan los contadores del entorno de usuario y se limpia el hash de PATH si falla la lectura. |
| `PowerCollector.cpp` | Se reinician los campos del plan energético y de batería antes de consultar Windows/WMI; se evita conservar valores previos cuando la consulta falla o devuelve un sentinel de desconocido. |
| `HardwareBoardCollector.cpp` | Se reinician los hashes SMBIOS y ACPI antes de consultar las tablas de firmware. |

La política de reinicio debe mantenerse alineada con el contrato de cada campo. Si una pantalla necesita mostrar el último valor válido durante un fallo transitorio, ese comportamiento debe implementarse explícitamente con antigüedad/estado de obsolescencia, no dejando accidentalmente un valor anterior en el objeto actual.

### 3.5 Anomalías y línea base estadística

Se ajustó el detector para que los umbrales absolutos de advertencia y criticidad puedan evaluarse antes de que la línea base estadística esté caliente. Los valores no finitos se ignoran y la detección estadística sigue requiriendo muestras suficientes. La muestra actual se evalúa antes de actualizar la línea base para que no diluya su propia desviación.

Se añadieron casos de prueba para umbrales de CPU de advertencia y criticidad sin una línea base caliente. **Los casos están escritos en el repositorio, pero no se afirma que se hayan ejecutado en Windows en esta intervención.**

### 3.6 Concurrencia, configuración y ciclo de vida

Cambios documentados en la rama:
- `GetConfig()` devuelve una copia de la configuración bajo bloqueo, no una referencia cuyo bloqueo ya se ha liberado.
- El guardado y la recarga trabajan con snapshots de configuración para evitar lecturas concurrentes inconsistentes.
- La recarga reaplica ajustes compatibles a logging, notificaciones, sonido y temporizador de frames.
- El recorte de historial recibe la capacidad copiada en vez de leer configuración compartida sin sincronización.
- El inicio del hilo de telemetría detecta fallos de `_beginthreadex`.
- El cierre espera a que el worker termine antes de permitir que se destruya el objeto propietario.
- El manejo normal de eventos de ventana se sincroniza con el estado compartido; `WM_DESTROY` queda fuera del bloqueo porque el cierre espera al worker.

Estos cambios reducen riesgos evidentes de carrera y uso después de liberar recursos, pero requieren pruebas de estrés de arranque, recarga, interacción UI y cierre durante telemetría activa.

### 3.7 Configuración persistida y notificaciones

- El guardado deriva las claves administradas a partir de `GetSettingsRegistry()`, evitando depender de una lista fija desactualizada.
- Se normalizan los límites de configuración de la cola de notificaciones.
- Una pila desbordada conserva las alertas más recientes.
- Una duración inválida se limita a un mínimo y una capacidad no positiva puede deshabilitar la cola.

La revisión funcional pendiente debe comprobar que los valores guardados, los valores mostrados en la UI y los valores aplicados al runtime coinciden tras guardar, reiniciar y recargar.

### 3.8 Código obsoleto y límites de eliminación

Se eliminaron implementaciones consideradas duplicadas o fuera del camino de ejecución activo:
- `SnapshotStubs.cpp`
- `ThresholdDetector`
- `SnapshotChangeDetector`
- sus entradas correspondientes en los scripts de build.

Se conservaron deliberadamente:
- `EntityTracker`, utilizado por `ProcessChangeDetector`.
- `CorrelationEngine` y `StateStore`, utilizados por `PipelineOrchestrator`.

La eliminación de código debe continuar siguiendo esta regla: confirmar que está fuera de la ruta activa o duplica una implementación vigente y que no aporta comportamiento único útil. Las decisiones de arquitectura pendientes se mantienen separadas de esta estabilización.

## 4. Issues y seguimiento

### Issue principal

[#7 — Telemetría: validar frescura y errores en todos los recolectores](https://github.com/belfegor442/Monix-31ago-stable/issues/7)

Debe permanecer abierto hasta que se comprueben los casos de fallo parcial, la semántica de muestras no ejecutadas y las regresiones en Windows.

### Issues relacionados que no se consideran resueltos por este informe

- [#2 — Tests bloqueados por herramientas ausentes](https://github.com/belfegor442/Monix-31ago-stable/issues/2): la incidencia registra `slangc.exe` ausente y `rcedit.exe` no disponible. La suite debe distinguir los fallos reales de las pruebas que dependen de herramientas externas.
- [#3 — Capa core v2 sin conectar](https://github.com/belfegor442/Monix-31ago-stable/issues/3): necesita una decisión de arquitectura explícita (conectar, retirar o congelar/documentar).
- [#5 — Fuentes duplicadas/stubs en el build](https://github.com/belfegor442/Monix-31ago-stable/issues/5): quedan verificaciones de consistencia del build separadas de las eliminaciones efectuadas en esta rama.
- [#1 — Validación E2E del auto-updater](https://github.com/belfegor442/Monix-31ago-stable/issues/1): queda fuera del alcance de este informe.

## 5. Estado del repositorio en la revisión

En la consulta de GitHub realizada para este informe:
- La rama `fix/anomaly-thresholds` estaba 86 commits por delante y 0 por detrás de `master`.
- El diff de la rama incluía 29 archivos cambiados.
- El PR #6 seguía abierto y en borrador.
- La comprobación de mergeabilidad no era positiva en esa consulta; debe revisarse de nuevo después de los cambios y antes de integrar.
- No se obtuvieron estados de CI asociados al commit consultado.

Estos datos son una fotografía del momento de la consulta y pueden cambiar con nuevos commits o ejecuciones de CI.

## 6. Plan de validación obligatorio

### P0 — Antes de considerar la rama integrable
- [ ] Ejecutar `Monix/Monix/build.ps1` en un entorno Windows con Visual Studio y Windows SDK.
- [ ] Ejecutar `Monix.exe --test` y conservar la salida completa.
- [ ] Resolver o clasificar correctamente los tests que dependen de `slangc.exe` y `rcedit.exe`; no ocultar fallos como éxitos.
- [ ] Revisar el diff completo de `Snapshot.hpp` y los consumidores para confirmar compatibilidad de todos los campos.
- [ ] Volver a comprobar el estado del PR, los conflictos y los checks de CI.

### P1 — Regresión de telemetría
- [ ] Ejecutar muchos ciclos y confirmar que `processes` y `flows` no se duplican.
- [ ] Probar primera muestra, muestra vacía válida, fallo de API y recuperación posterior.
- [ ] Simular fallos de consultas de red, registro, energía y firmware; confirmar que no se publican valores antiguos como si fueran nuevos.
- [ ] Verificar deltas de CPU, red, disco y scheduler en secuencias normales y tras fallos.
- [ ] Verificar que los recolectores de menor frecuencia no generan alertas o baselines a partir de datos térmicos retenidos.
- [ ] Verificar límites de notificaciones, recarga de configuración y persistencia.

### P1 — Concurrencia y recursos
- [ ] Cerrar la aplicación mientras el worker está activo y durante un ciclo de consulta lento.
- [ ] Repetir inicio/cierre y recarga de configuración para detectar carreras o deadlocks.
- [ ] Revisar la vida útil de recursos del renderer y sus rutas de fallback.
- [ ] Confirmar que los bloqueos no se mantienen durante operaciones que puedan esperar al worker.

### P2 — Calidad y mantenimiento
- [ ] Completar el inventario de recolectores con una matriz de campo, frecuencia, validez, antigüedad y comportamiento ante error.
- [ ] Revisar consistencia de fuentes y objetos incluidos por `build.ps1`.
- [ ] Decidir y documentar el alcance de la arquitectura core v2.
- [ ] Añadir pruebas automatizadas para la semántica `sampled / valid / stale`.

## 7. Criterios de cierre

La auditoría de telemetría puede considerarse cerrada cuando:
1. Cada campo de telemetría tenga un comportamiento definido para consulta correcta, fallo parcial y ciclo no muestreado.
2. Los consumidores distingan un cero válido de un dato ausente y de un valor obsoleto.
3. Las pruebas demuestren que los snapshots no duplican colecciones ni acumulan contadores absolutos accidentalmente.
4. La compilación y la suite se hayan ejecutado en Windows, con fallos, skips y dependencias documentados.
5. El PR se haya revisado sobre su diff final y el estado de integración/CI sea conocido.
6. Los issues que quedan fuera de alcance sigan abiertos o tengan una resolución independiente documentada.

## 8. Historial de cambios del informe

- **2026-10-01:** consolidación de los hallazgos de estabilidad de snapshots, validez de telemetría, recolectores, configuración, sincronización y cierre; enlace al issue #7 y al PR #6.
- Este documento debe actualizarse en cada nueva tanda de auditoría, junto con `docs/STABILIZATION_AUDIT.md` y los issues relacionados.
