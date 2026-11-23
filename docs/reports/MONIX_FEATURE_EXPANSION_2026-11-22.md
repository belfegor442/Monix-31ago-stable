# Monix — expansión funcional WPF

**Fecha:** 22 de noviembre de 2026
**Objetivo:** recuperar profundidad funcional en la interfaz WPF y documentar las capacidades nativas que aún no se han migrado.

## Funciones incorporadas en esta ronda

### Process Explorer

- Captura hasta 512 procesos en lugar de limitar la tabla al Top 10.
- Búsqueda por nombre de ejecutable o PID.
- Ordenación por CPU, memoria, nombre y PID.
- Métricas por proceso: CPU, working set, hilos y handles.
- Detalles del proceso seleccionado: PID, prioridad, memoria, CPU, hilos, handles, descripción y ruta cuando Windows permite leerla.
- Acción para abrir la ubicación del ejecutable en el Explorador.
- Cierre normal mediante solicitud a la ventana principal.
- Finalización forzada con confirmación explícita.
- Copia rápida del PID.
- Protección de Monix, su helper y procesos esenciales de Windows.
- Verificación de nombre y hora de inicio antes de actuar sobre un PID. Esto evita operar sobre otro proceso si Windows reutiliza un identificador entre dos muestras.
- Los datos inaccesibles aparecen como N/D, no como ceros inventados.

### LOG

- Cuatro modos de filtro consecutivos: ALL, IMPORTANT, ERRORS y CRITICAL.
- Búsqueda AND por términos.
- Campos de búsqueda: `source:`, `origin:`, `level:`, `severity:`, `id:`, `event:`, `text:` y `message:`.
- Frases entre comillas para buscar texto que contiene espacios.
- Contador de coincidencias, total de registros y límite de filas mostrado.
- Exportación de la vista filtrada completa, no solo de las primeras 80 filas.
- Exportación en CSV, JSON, XML y texto.
- Exportación multiformato también para Windows Events.

## Validación ejecutada

Proyecto WPF y proyecto de smoke tests compilados en Release con .NET SDK 10.0.404.

- 0 errores de compilación.
- 0 advertencias de compilación.
- Smoke tests: **15 PASS, 0 FAIL, 0 SKIP**.
- Proveedor LibreHardwareMonitor: iniciado.
- Sensores hardware: 135 lecturas válidas.
- Procesos capturados en el equipo de pruebas: 209.
- Procesos con hilos y handles legibles: 209.
- Procesos con hora de inicio disponible para verificar identidad: 209.
- Consulta de Windows Event Log: 12 eventos devueltos en el caso de prueba.
- La comprobación de procesos verifica unicidad de PID, límites de CPU, memoria, hilos, handles y marcas de inicio.

La prueba automatizada no finaliza procesos reales ni realiza clics destructivos. La compilación y los datos de telemetría están validados; la interacción visual de cada botón de Process Explorer y los cuatro diálogos de exportación aún requieren una pasada E2E de escritorio.

## Auditoría de capacidades que siguen pendientes en WPF

La siguiente lista diferencia funciones que permanecen en el código nativo/documentación arquitectónica de las funciones que ya ofrece el escritorio WPF. No significa que todo el código nativo esté eliminado: la migración de servicios y UI sigue siendo parcial.

1. Motor SCRAM completo y su evaluación de riesgo basada en las 29 reglas nativas.
2. Historial consultable de hallazgos SCRAM y cambios de severidad.
3. Detección de anomalías con baselines móviles y desviaciones estadísticas.
4. Motor de correlación de eventos y cadenas causales.
5. Timeline de snapshots de telemetría.
6. Grabación de sesiones y reproducción posterior.
7. Comparación entre dos snapshots o sesiones.
8. Inventario de servicios de Windows y sus estados.
9. Inventario de controladores, firmas y hallazgos de seguridad.
10. Inventario de elementos de inicio automático.
11. Vista detallada de conexiones TCP y UDP.
12. Relación de conexiones de red con procesos propietarios.
13. Diagnóstico de latencia hacia destinos de Internet configurables; WPF mide actualmente el gateway local.
14. Diagnóstico DNS activo y comparación entre servidores.
15. Inventario completo de volúmenes con tipo, sistema de archivos, etiqueta, espacio libre y uso.
16. Historial de lectura/escritura por volumen, no solo el contador agregado.
17. Estado de batería y métricas de alimentación.
18. Información ampliada de placa, BIOS, firmware y dispositivos.
19. Visor exhaustivo de canales Event Log, incluidos Security y canales seleccionables; la consulta WPF actual lee System y Application.
20. Consulta histórica paginada de Windows Events, no solo una ventana reciente.
21. Informes de diagnóstico agregados en JSON/PDF.
22. Consola técnica interactiva de solo lectura.
23. Filtros avanzados AND/OR guardables para registros y eventos.
24. Estadísticas de LOG por fuente, módulo, categoría y coste de captura.
25. Gestión de actualizaciones desde WPF.
26. Control y estado del relay HTTP/WebSocket de telemetría.
27. Configuración de temas CRT y perfiles visuales completos en WPF.
28. Alertas con duración mínima, histéresis configurable, notificaciones y reglas personalizadas.

## Orden recomendado de restauración

1. Volúmenes y métricas de almacenamiento detalladas.
2. Conexiones de red con PID propietario y filtros.
3. Motor de diagnósticos y anomalías integrado con el historial.
4. Sesiones y timeline persistente.
5. Inventario de servicios, drivers y elementos de inicio.
6. Visor de eventos con canales, intervalos y filtros guardables.
7. Alertas avanzadas, informes y actualización.

No se deben añadir controles que solo parezcan funcionales. Cada nueva acción debe tener un servicio real, manejo de errores y una prueba reproducible antes de aparecer como terminada.
