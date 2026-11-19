# Monix LOG v1 — implementación

**Fecha:** 18 de noviembre de 2026
**Estado:** compilado y validado con el perfil QA Quick
**Ejecutable:** `runtime/build/Monix.exe`

## Objetivo

Esta primera versión convierte la página LOG de CoreMonitor en un registro de sesión consultable y un panel de observación. La dirección visual sigue la referencia industrial/de instrumentación compartida para Monix: jerarquía clara, información técnica compacta y lectura a distancia. La prioridad es que el evento se entienda antes que decorar la pantalla.

## Implementado

### Captura y ciclo de vida
- Los eventos recibidos por el almacén LOG se mantienen en memoria durante la sesión.
- El buffer de la aplicación no tiene un límite artificial fijo por número de registros.
- El almacén ya no descarta eventos por sus antiguos límites globales/de dominio, ni agrupa eventos repetidos en la configuración de producto.
- La captura de LOG se puede pausar y reanudar sin detener los recolectores de telemetría.
- CLEAR vacía la sesión actual. Los identificadores internos de evento y secuencia no se reciclan después de borrar.
- Al cerrar Monix se descarta la sesión; no se recupera historial de logs desde disco ni se hace un vaciado periódico automático.
- Los formatos persistentes se generan solo cuando el usuario solicita exportar.

### Vista principal
- Tabla fija con hora, origen/módulo, severidad y mensaje.
- Orden predeterminado: más recientes primero; la tecla **O** invierte el orden.
- Panel lateral del evento seleccionado con timestamp completo, severidad, origen, módulo, servicio, PID/TID, tipo, mensaje y metadatos.
- **ENTER** abre los detalles del registro seleccionado en una ventana independiente.
- Los mensajes largos se conservan completos en los detalles; la fila principal prioriza legibilidad.
- Los eventos CRITICAL/FATAL se resaltan en la tabla sin abrir una ventana ni emitir sonido por esa severidad.

### Severidad e identidad
Se conservan las etiquetas TRACE, DEBUG, INFO, NOTICE, WARNING, ERROR, CRITICAL y FATAL como texto. La representación visual distingue los ocho niveles. Los eventos del bus legado se normalizan así: INFO → INFO, LOW → NOTICE, MEDIUM → WARNING, HIGH → ERROR y CRITICAL → CRITICAL. Los identificadores de evento solo se muestran para WARNING y ERROR; los identificadores internos siguen existiendo para selección, correlación y orden.

### Búsqueda y navegación
- **CTRL+F** abre la página LOG y enfoca la búsqueda.
- La búsqueda admite texto y tokens: `source:`, `category:`, `level:`, `module:`, `pid:`, `date:`, `from:` y `to:`.
- `from:` y `to:` comparan fechas ISO `YYYY-MM-DD`.
- El filtro de la barra recorre los filtros heredados de severidad/categoría.
- Se muestra el número de coincidencias frente al total de registros de la vista.
- CTRL+clic permite alternar registros en la selección múltiple.
- **P** fija/desfija el evento seleccionado.
- **CTRL+C** copia los registros seleccionados; sin selección explícita, copia la vista activa.

### Actividad y capacidad
- Gráfico de actividad basado en timestamps monotónicos de eventos reales recibidos durante los últimos 60 segundos.
- El gráfico divide ese intervalo en 30 segmentos de 2 segundos.
- Se muestran recuentos por severidad, tasa media de eventos por segundo y una estimación de memoria del buffer. La memoria es una estimación de los objetos y cadenas, no una medición del heap completo del proceso.

### Exportación
La barra ofrece TXT, JSON, CSV y XML. Los ficheros se escriben en `runtime/exports` a petición del usuario. Los ID visibles en las exportaciones siguen la regla WARNING/ERROR. La exportación está bloqueada durante DEMO para no presentar registros sintéticos como observaciones del equipo.

### DEMO aislado
- **F11** activa/desactiva el conjunto de demostración.
- Los 24 registros DEMO se guardan en un vector separado; no entran en el gestor del LOG real ni se exportan.
- Cada fila DEMO se marca como sintética en sus metadatos y en la cabecera de la vista.
- CLEAR en DEMO solo borra el conjunto sintético.

## Validación ejecutada

### Compilación
- Comando: `powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build.ps1`
- Resultado: **Build succeeded**.
- Primera integración de la v1: 21 unidades recompiladas, **0 advertencias**.
- Reconstrucciones incrementales finales: `MonixApp.cpp` y la batería de regresión LOG, ambas con **0 advertencias**.
- Ejecutable final: `runtime/build/Monix.exe` (5,930,496 bytes).
- El paso opcional de incrustar icono con `rcedit` se omitió porque esa utilidad no está instalada; no afecta a la compilación del ejecutable.

### QA Quick
- Ejecución: `tests/qa/Invoke-MonixQA.ps1 -Level Quick -NoBuild`
- Run: `20261118-020213-566`
- Resultado global: **PASS**
- PASS: **967**
- FAIL: **0**
- SKIPPED: **74**
- BLOCKED: **0**
- ERROR: **0**
- Casos del core nativo observados: 986.
- Casos de shaders: 18.
- Doctest: **28/28 casos** y **275/275 aserciones** aprobados.

Informe generado en:
- `runtime/qa/reports/20261118-020213-566/summary.txt`
- `runtime/qa/reports/20261118-020213-566/Monix-QA.json`
- `runtime/qa/reports/20261118-020213-566/Monix-QA.junit.xml`

### Perfil Release
También se ejecutó el perfil Release, que amplía las comprobaciones:
- Run: `20261118-020329-789`
- PASS: **1041**
- FAIL: **0**
- SKIPPED: **1**
- BLOCKED: **9**
- ERROR: **0**

El orquestador marca el estado global como FAIL porque exige que no haya capacidades bloqueadas. **No hubo casos individuales en FAIL ni ERROR.** Los nueve bloqueos son limitaciones de instrumentación/entorno, no fallos detectados: capa Vulkan validation ausente, E2E de UI sin driver, soak/leak sin profiler, property/fuzz/mutation sin herramientas, cobertura sin instrumentación, matriz de compatibilidad de un solo host y validación cruzada de sensores físicos sin fuente independiente.

Informe:
- `runtime/qa/reports/20261118-020329-789/summary.txt`
- `runtime/qa/reports/20261118-020329-789/Monix-QA.json`
- `runtime/qa/reports/20261118-020329-789/Monix-QA.junit.xml`

## Límites conocidos de esta v1

No se debe confundir el PASS del perfil Quick con una certificación funcional de cada función de interfaz en un escritorio real. El perfil ejecuta la batería automática indicada arriba; no realiza una inspección visual/manual de todas las interacciones de ventana.

Queda trabajo para completar el cuestionario original:
1. Consola técnica interactiva de solo lectura: aún no está implementada.
2. Selector de intervalo con calendario: por ahora se utiliza búsqueda `from:` / `to:`; no hay calendario gráfico.
3. Constructor de filtros AND/OR y gestión avanzada de categorías: la búsqueda tokenizada está disponible, pero el control de filtro de la barra sigue siendo el selector heredado.
4. Estadísticas detalladas por categoría/fuente y medición real del coste de CPU del propio LOG: no están completas. La v1 muestra distribución de severidad, tasa de eventos y memoria estimada.
5. Integración exhaustiva de todos los canales/proveedores de Windows Event Log: no se declara completada por esta implementación.
6. Pruebas E2E de ratón/teclado y revisión visual a distintas resoluciones: no ejecutadas en esta sesión.

## Alcance de la limpieza

Se desactivó el camino automático de persistencia/historial de LOG para cumplir la política de sesión y exportación manual. Se conservaron las implementaciones de lectura/historial y los archivos del sistema de logging que aún forman parte de la arquitectura, en vez de borrarlos por intuición. No se hizo una limpieza global del repositorio ni un reset de Git: el árbol ya contenía numerosos cambios y eliminaciones ajenos a esta tarea.
