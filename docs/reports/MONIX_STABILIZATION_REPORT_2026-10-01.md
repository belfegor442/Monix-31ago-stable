# Monix — Registro de bugs y correcciones

**Fecha:** 2026-10-01  
**Repositorio:** `belfegor442/Monix-31ago-stable`  
**Rama:** `fix/anomaly-thresholds`  
**PR:** [#6](https://github.com/belfegor442/Monix-31ago-stable/pull/6)  
**Issue de seguimiento:** [#7 — Telemetría: frescura y errores](https://github.com/belfegor442/Monix-31ago-stable/issues/7)

> La inspección del código no equivale a validación de ejecución. La compilación y las pruebas en Windows siguen pendientes; no se marcan como superadas.

## #001 — Esquema de Snapshot incompleto

**Detail**  
Una edición previa de `Snapshot.hpp` había eliminado parte del preámbulo y campos históricos de la estructura compartida. Los productores y consumidores podían dejar de compilar o perder compatibilidad con el contrato de datos existente.

**Solution**  
Restaurar el esquema histórico completo y añadir los indicadores de validez como campos aditivos: `thermalSampled`, `cpuSampleValid`, `ramSampleValid`, `diskSampleValid`, `networkSampleValid` y `processSampleValid`.

**Rules and validation parameters of fixes**
- No eliminar ni renombrar campos existentes sin migrar todos los consumidores.
- Los nuevos indicadores deben ser aditivos y tener valores iniciales explícitos.
- Comparar el esquema completo con los consumidores y compilar todos los objetivos nativos en Windows.
- **Validación actual:** inspección del archivo; compilación pendiente.

## #002 — Acumulación de procesos y flujos entre snapshots

**Detail**  
El poller parte de un snapshot anterior. Si las listas se vuelven a poblar sin vaciarlas, procesos o flujos pueden duplicarse en cada ciclo y mostrar datos que ya no pertenecen a la muestra actual.

**Solution**  
Vaciar `snapshot.processes` antes de enumerar procesos y `snapshot.flows` antes de reconstruir los flujos de red.

**Rules and validation parameters of fixes**
- Toda colección reconstruida íntegramente en cada ciclo debe limpiarse antes de insertar resultados.
- Diferenciar una enumeración válida sin resultados de un fallo de consulta.
- Ejecutar múltiples ciclos con listas variables y comprobar que el tamaño coincide con la enumeración actual, sin crecimiento artificial.
- **Validación actual:** cambio inspeccionado; prueba de ejecución pendiente.

## #003 — Datos heredados presentados como una muestra nueva

**Detail**  
Al copiar el snapshot anterior, un recolector que no ejecuta o falla puede dejar valores anteriores en el objeto actual. El consumidor puede interpretar esos valores como telemetría recién obtenida y reportar una salud incorrecta.

**Solution**  
Añadir y reiniciar indicadores de validez por muestra para CPU, RAM, disco, red y procesos. Marcar la validez únicamente cuando la consulta correspondiente haya producido un resultado utilizable. Reiniciar los campos propios de los recolectores antes de consultar el sistema.

**Rules and validation parameters of fixes**
- Cada métrica debe distinguir entre valor válido, fallo de consulta y ciclo no muestreado.
- No usar un valor numérico heredado como prueba de éxito.
- No asumir que cero siempre significa fallo: definirlo según el significado de cada campo.
- Probar éxito, cero válido, fallo de API y recuperación posterior.
- **Validación actual:** cambios inspeccionados en poller y recolectores; pruebas de fallos simulados pendientes.

## #004 — Frecuencia térmica distinta de la frecuencia general

**Detail**  
La telemetría térmica se recoge con menor frecuencia. Evaluar la línea base, el riesgo o las alertas en ciclos sin una nueva muestra puede tratar una lectura antigua como actual.

**Solution**  
Usar `thermalSampled` para identificar cuándo se obtuvo una muestra térmica nueva y condicionar a ese indicador la actualización de la línea base, la evaluación de riesgo y las alertas térmicas.

**Rules and validation parameters of fixes**
- Actualizar baselines térmicas solo tras una muestra nueva y válida.
- No emitir una alerta nueva basándose únicamente en una lectura retenida de un ciclo anterior.
- Verificar ciclos intermedios sin muestreo, fallo térmico y recuperación.
- **Validación actual:** lógica inspeccionada; prueba en runtime pendiente.

## #005 — Hora de pared confundida con tiempo de actividad

**Detail**  
`GetTickCount64()` representa tiempo de actividad del sistema, no una marca temporal Unix. Guardarlo en un campo que representa hora de pared produce timestamps incompatibles con consumidores que esperan tiempo real.

**Solution**  
Calcular `collectedAtWallMs` desde la hora de pared de Windows y convertirla a milisegundos Unix.

**Rules and validation parameters of fixes**
- Los campos de hora de pared deben usar una época documentada y unidades consistentes.
- Reservar contadores monotónicos como `GetTickCount64()` para intervalos y medición de duración.
- Verificar que el timestamp se aproxima a la hora Unix actual y que los deltas monotónicos siguen usando la fuente adecuada.
- **Validación actual:** implementación inspeccionada; comprobación de runtime pendiente.

## #006 — Umbrales absolutos bloqueados por una línea base estadística fría

**Detail**  
Si los umbrales de advertencia y criticidad dependen de que la línea base estadística ya esté caliente, una métrica puede superar un límite absoluto sin generar la alerta correspondiente durante el arranque.

**Solution**  
Evaluar los umbrales absolutos independientemente de la disponibilidad de una línea base estadística. Ignorar valores no finitos y mantener el requisito mínimo de muestras para la detección estadística. Evaluar la muestra actual antes de incorporarla a la línea base.

**Rules and validation parameters of fixes**
- Los umbrales absolutos deben funcionar desde la primera muestra válida.
- La detección estadística debe exigir un mínimo de 10 muestras de baseline.
- Ignorar valores NaN e infinitos.
- La muestra actual no debe diluir su propia desviación antes de ser evaluada.
- Se añadieron casos para CPU al 85 % (advertencia) y 96 % (crítico) sin baseline caliente.
- **Validación actual:** casos añadidos al código de tests; ejecución en Windows pendiente.

## #007 — Acceso concurrente a la configuración

**Detail**  
Devolver una referencia a configuración compartida después de liberar el bloqueo permite que otros hilos la modifiquen mientras el llamador la lee. Guardar o aplicar ajustes desde lecturas inconsistentes puede causar carreras y diferencias entre configuración persistida y configuración activa.

**Solution**  
Hacer que `GetConfig()` devuelva una copia protegida por `configMutex_`. Usar snapshots locales al guardar, recargar o ajustar temporizadores; proteger por separado las lecturas del estado compartido y reaplicar la configuración recargada a los subsistemas compatibles.

**Rules and validation parameters of fixes**
- No exponer referencias a estado mutable compartido fuera del alcance de su bloqueo.
- Mantener un orden de bloqueo coherente y evitar operaciones de espera dentro de bloqueos que puedan necesitar otros hilos.
- Comprobar que guardar, recargar, reiniciar y volver a leer produce valores coherentes en UI y runtime.
- Ejecutar pruebas repetidas de recarga bajo actividad; buscar deadlocks y carreras.
- **Validación actual:** cambios inspeccionados; pruebas de estrés pendientes.

## #008 — Cierre con worker de telemetría aún activo

**Detail**  
Un cierre que abandona la espera del hilo de telemetría tras un timeout puede permitir que el worker continúe usando el objeto propietario después de su destrucción.

**Solution**  
Detectar fallos al crear el hilo mediante `_beginthreadex` y esperar a que el worker termine antes de destruir el objeto propietario.

**Rules and validation parameters of fixes**
- No destruir el estado compartido mientras un worker pueda acceder a él.
- Cada ruta de inicio debe contemplar el fallo de creación del hilo.
- Probar el cierre durante una consulta lenta, durante actividad de UI y después de múltiples ciclos de inicio/cierre.
- **Validación actual:** lógica inspeccionada; prueba de estrés en Windows pendiente.

## #009 — Campos obsoletos en recolectores del sistema

**Detail**  
Varios recolectores conservaban campos del snapshot previo si una consulta fallaba o devolvía un resultado incompleto. Esto podía publicar inventarios, contadores, valores de energía o hashes antiguos como si fueran actuales.

**Solution**  
Reiniciar los campos que cada recolector posee antes de consultar el sistema y utilizar estados desconocidos o indicadores de validez cuando corresponda. Se aplicaron cambios en scheduler, red, seguridad, kernel/OS, registro, energía y firmware/placa base.

**Rules and validation parameters of fixes**
- Cada recolector debe definir los campos que posee y reiniciar sus resultados antes de reconstruirlos.
- No convertir un fallo de consulta en un cero válido ni mantener silenciosamente un dato antiguo como dato actual.
- Si el producto necesita conservar el último valor válido para mostrarlo, debe acompañarse de estado de obsolescencia y antigüedad explícitos.
- Simular fallos parciales por recolector y verificar que no sobreviven resultados antiguos sin señalizar.
- **Validación actual:** cambios inspeccionados; matriz completa de fallo/recuperación pendiente.

## #010 — Validez de diagnóstico de red ambigua

**Detail**  
Los diagnósticos de red combinan consultas de adaptadores y tablas/conectividad. Sin registrar si las consultas útiles tuvieron éxito, los consumidores pueden tratar resultados parciales como una muestra completa.

**Solution**  
Reiniciar los campos de diagnóstico al inicio de la recolección y calcular `networkSampleValid` a partir del resultado de las consultas relevantes, en lugar de inferir éxito solo por valores heredados.

**Rules and validation parameters of fixes**
- Documentar qué consultas son obligatorias y cuáles permiten un resultado parcial válido.
- Una respuesta parcial debe distinguirse de un fallo total.
- Probar fallo de enumeración de adaptadores, fallo de tabla TCP, ausencia real de interfaces y recuperación.
- **Validación actual:** cambios inspeccionados; pruebas de escenarios parciales pendientes.

## #011 — Límites y sincronización de la cola de notificaciones

**Detail**  
Valores de configuración inválidos o una cola desbordada pueden provocar una pila de notificaciones fuera de los límites esperados, duración no válida o retención de alertas antiguas.

**Solution**  
Añadir reconfiguración explícita de la cola, normalizar capacidad y duración, limpiar cuando se deshabilita o la configuración es inválida y descartar las alertas más antiguas al desbordarse para conservar las recientes.

**Rules and validation parameters of fixes**
- La capacidad debe ser no negativa y la duración debe tener un mínimo de 250 ms.
- La configuración deshabilitada o inválida no debe dejar una cola en estado inconsistente.
- Probar capacidad cero, duración inferior al mínimo, desbordamiento y recarga de configuración.
- **Validación actual:** lógica inspeccionada; ejecución de pruebas pendiente.

## #012 — Código duplicado o stubs en rutas de build

**Detail**  
Los stubs y detectores duplicados aumentan la ambigüedad sobre qué implementación se compila y ejecuta, y pueden ocultar rutas de código obsoletas.

**Solution**  
Eliminar `SnapshotStubs.cpp`, `ThresholdDetector`, `SnapshotChangeDetector` y las entradas de build correspondientes. Conservar `EntityTracker`, `CorrelationEngine` y `StateStore` porque siguen teniendo consumidores activos identificados.

**Rules and validation parameters of fixes**
- Eliminar código solo tras confirmar que no aporta comportamiento único ni tiene consumidores activos.
- Mantener sincronizados los archivos fuente y las listas del sistema de build.
- Compilar todos los objetivos y revisar referencias residuales antes de cerrar el hallazgo.
- **Validación actual:** cambios inspeccionados; compilación y revisión completa del build pendientes.

## #013 — Dependencias de pruebas no disponibles

**Detail**  
La validación de algunas rutas depende de herramientas externas como `slangc.exe` y `rcedit.exe`, que no estaban disponibles en el entorno registrado por el issue correspondiente.

**Solution**  
Mantener la incidencia de tooling documentada y clasificar cada prueba según si puede ejecutarse, necesita una dependencia o falla realmente. No presentar un test bloqueado como aprobado.

**Rules and validation parameters of fixes**
- Registrar comandos, entorno, dependencias, resultado y salida relevante.
- Separar explícitamente PASS, FAIL y BLOCKED/SKIPPED.
- Ejecutar `Monix/Monix/build.ps1` y `Monix.exe --test` en un entorno Windows preparado.
- **Validación actual:** ejecutada en este entorno (2026-10-01) en cada lote del triage (Batches 1-4, HEAD `abff98c`): `build.ps1` → `Build succeeded` sin `warning C*`/`error C*`/`error LNK`; `Monix.exe --test` → 19/19 PASS en pipeline+anomaly y 2/4 en megadrive, los 2 FAIL clasificados como dependencia ausente (`slangc.exe`), sin resultados sin clasificar. Desde el lote 4 (#205/#206) el exit code de `--test` es el nº de tests fallidos (2 en este entorno), por lo que un entorno sin tooling queda visible como fallo en lugar de pasar como PASS.

## #014 — Validación de integración incompleta

**Detail**  
El PR #6 sigue sujeto a revisión y no se dispone en este informe de una ejecución verificada de compilación y tests de Windows. La inspección estática por sí sola no demuestra que el conjunto de cambios sea integrable ni que no existan regresiones.

**Solution**  
Mantener la integración pendiente hasta ejecutar build y tests, revisar el diff final, comprobar los estados de CI y resolver o clasificar los fallos encontrados.

**Rules and validation parameters of fixes**
- No declarar el PR listo para merge o distribución sin evidencia de build y tests.
- Confirmar estado de conflictos y CI sobre el commit final, no sobre una revisión anterior.
- Documentar fallos, skips y herramientas ausentes sin ocultarlos.
- **Validación actual:** build y tests locales ejecutados tras cada lote de los Batches 1-4 (HEAD local `abff98c`, 0 avisos W4, 19/19 + 2/4 con `slangc.exe` ausente). Pendiente: ejecutar CI sobre el commit final, revisar el estado de PR #6 y la decisión de merge/push (no se ha pusheado: `1200c74`, `ac08428`, `3f4fad4`, `abff98c`).


## Ronda ampliada de auditoría

Registro estructurado de 200 candidatos de bug para comprobación y reproducción: [MONIX_AUDIT_BATCH_001_200_2026-10-01.md](MONIX_AUDIT_BATCH_001_200_2026-10-01.md). Los candidatos no se consideran bugs confirmados hasta que exista evidencia específica; las incidencias confirmadas deben incorporarse a este informe con el formato acordado.
