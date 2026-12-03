# Auditoría técnica de detectores y fuentes del LOG de Monix

**Fecha:** 2026-11-28  
**Proyecto:** Monix Desktop · .NET 10 / Windows x64  
**Alcance:** inspección estática de módulos, registro, fuentes, temporización, dependencias y límites de atribución.  
**Estado:** auditoría de primera pasada completada. No se han modificado los detectores durante esta auditoría.

## 1. Resumen ejecutivo

Monix ya dispone de una base amplia de detectores, pero la cobertura real no equivale a cobertura total del sistema. El principal límite arquitectónico es que varias fuentes importantes funcionan mediante sondeos y consultas externas, mientras que los detectores no siempre pueden atribuir un evento a un proceso o usuario.

El cambio de mayor impacto no es añadir muchos paquetes: es introducir captura ETW persistente y selectiva, sustituir el lector de Event Log basado en procesos PowerShell periódicos, mejorar la atribución y registrar explícitamente las pérdidas y degradaciones de cada fuente.

## 2. Dependencias verificadas

### NuGet del proyecto Desktop

La consulta ejecutada fue `dotnet list Monix.Desktop.csproj package --include-transitive`.

Paquetes NuGet directos y transitivos detectados:
- `System.Management 8.0.0`

No se han detectado otras dependencias NuGet en el grafo del proyecto Desktop.

### Bibliotecas de hardware distribuidas fuera de NuGet

El proyecto de pruebas referencia DLL copiadas desde `runtime\build`, entre ellas:
- LibreHardwareMonitorLib.dll
- HidSharp.dll
- DiskInfoToolkit.dll
- RAMSPDToolkit-NDD.dll
- BlackSharp.Core.dll
- System.Memory.dll
- System.Buffers.dll
- System.Numerics.Vectors.dll
- System.Runtime.CompilerServices.Unsafe.dll

Estas referencias de contenido no son PackageReference del proyecto Desktop. Deben inventariarse por separado con versión, procedencia, licencia, arquitectura y hash antes de reorganizarlas.

## 3. Módulos registrados en DashboardViewModel

El registro actual incluye:
- OS-KERNEL
- PROCESSES
- FILESYSTEM
- NETWORK
- Catálogo WindowsDetectionCatalog:
  - SECURITY-ACCOUNTS
  - TASK-SCHEDULER
  - SERVICES-DRIVERS
  - DEFENDER-INTEGRITY
  - FIREWALL
  - USB-PNP
  - BLUETOOTH
  - BACKUP-RESTORE
  - DNS-NETWORK-EVENTS
  - REMOTE-ACCESS
  - STORAGE-VOLUMES
  - SOFTWARE-INSTALLATION
  - POWERSHELL-EXECUTION
- REGISTRY-PERSISTENCE
- DNS-NETWORK-CONFIG
- VIRTUALIZATION
- SYNC-CLIENTS
- RECOVERY-TOOLS
- EVENT-CHANNEL-HUB

El catálogo contiene detectores semánticos adicionales, pero su capacidad depende de que los canales estén habilitados, tengan eventos y el usuario tenga permiso de lectura.

## 4. Auditoría por fuente

| Fuente / módulo | Implementación actual | Cobertura y límite comprobado | Prioridad |
|---|---|---|---|
| Windows Event Log extendido | Un hub compartido que lanza Windows PowerShell y ejecuta Get-WinEvent cada 5 s. | No es captura en tiempo real. Inicia un proceso externo por ciclo; lee hasta 250 eventos por canal; los límites pueden generar huecos. | P0 |
| OS-KERNEL | Windows Event Log System/Application cada 2 s. | También depende de sondeo. Consulta los últimos 500 eventos; detecta saltos de RecordId, pero la consulta acotada puede perder contexto si hay ráfagas. | P0 |
| Procesos | WMI Win32_ProcessStartTrace/StopTrace; fallback por snapshots cada 2 s. | WMI es mejor que snapshots, pero el fallback omite procesos de vida corta. No ofrece cobertura kernel-equivalente cuando WMI falla. | P0 |
| Sistema de archivos | FileSystemWatcher/ReadDirectoryChangesW sobre raíces seleccionadas. | No vigila todos los directorios. Los eventos no proporcionan PID/usuario autor; hay riesgo de overflow de buffers y huecos. No es una auditoría forense completa. | P0 |
| Red TCP/UDP | IP Helper GetExtendedTcpTable/GetExtendedUdpTable y comparación de snapshots. | TCP puede omitir conexiones breves. UDP muestra endpoints locales, no destinos ni payload. La atribución del PID puede desaparecer en estados terminales. | P0 |
| Configuración de red | System.Net.NetworkInformation, snapshots cada 5 s. | Detecta cambios de adaptadores/IP/gateway/DNS, no conexiones o tráfico por proceso. | P2 |
| Persistencia de registro | Microsoft.Win32 RegistryKey, snapshots cada 4 s sobre siete ubicaciones. | No cubre todas las ubicaciones de persistencia, vistas/hives ni cambios transitorios entre sondeos. No atribuye proceso o usuario. | P1 |
| Tareas programadas | Windows Event Log TaskScheduler/Operational. | Depende de canal habilitado y eventos conservados. No constituye por sí solo un inventario completo del estado actual de tareas. | P1 |
| Servicios y drivers | System Event Log + DriverFrameworks. | Detecta eventos conocidos, no todos los cambios de configuración ni todos los estados actuales. | P1 |
| Defender / Code Integrity | Canales operacionales. | Depende de disponibilidad/configuración del proveedor y del canal. No sustituye a un motor antimalware. | P1 |
| DNS / WLAN / RDP / Firewall | Canales Windows específicos. | La cobertura varía por canal, política de auditoría y configuración. No se debe inferir tráfico completo a partir de eventos de estado. | P1 |
| Bluetooth / PnP | Canales operacionales y System. | Clasificación basada en canales/eventos disponibles; los textos de evento pueden variar entre versiones y proveedores. | P2 |
| Backup / VSS | Windows Backup, VSS, Volsnap y procesos conocidos. | No detecta universalmente las operaciones de todos los proveedores de terceros. La heurística de borrado por carpeta es señal de actividad, no prueba de destrucción efectiva. | P1 |
| Sincronización | Presencia/inicio/fin de procesos conocidos. | No conoce el estado real de transferencia, éxito, conflicto ni sincronización remota. | P2 |
| Virtualización | Presencia de procesos de hipervisores/VM. | Detecta procesos host conocidos; no prueba que exista un invitado activo ni su estado interno. | P2 |
| Hardware | DLL y lector de telemetría auxiliares. | Requiere auditoría separada de sensores soportados, permisos, controladores, frescura y lecturas simuladas/no disponibles. | P1 |

## 5. Hallazgos críticos

### P0-A — El hub de eventos no es en tiempo real

Archivo: `Services\Detection\WindowsEventChannelHub.cs`

- Intervalo fijo: 5 segundos.
- Cada ciclo ejecuta `WindowsEventChannelReader.ReadAsync`.
- El lector inicia `powershell.exe`, ejecuta `Get-WinEvent` y parsea JSON.
- Límite: 250 eventos por canal y ciclo.
- Timeout de consulta: 25 segundos.
- Se puede alcanzar el límite por canal; el hub informa CaptureGaps, pero el diseño de lectura debe garantizar recuperación completa y ordenada.

**Acción:** migrar lectura incremental a Windows Event Log API / EventLogWatcher o mecanismo nativo equivalente; usar bookmarks y recuperación por lotes, sin iniciar PowerShell en cada ciclo. Mantener el hub como bus interno de consumidores.

### P0-B — Los eventos de proceso tienen fallback con pérdida

Archivo: `Services\Detection\ProcessDetectionModule.cs`

- Fuente preferida: WMI ProcessStartTrace / ProcessStopTrace.
- Fallback: enumeración de procesos cada 2 segundos.
- El propio descriptor reconoce que puede perder procesos cortos.

**Acción:** añadir fuente ETW de proceso y ciclo de vida; mantener WMI como fuente secundaria y snapshots como reconciliación, no como detector principal.

### P0-C — Sistema de archivos no tiene atribución de proceso

Archivo: `Services\Detection\FileSystemDetectionModule.cs`

- FileSystemWatcher usa ReadDirectoryChangesW.
- Raíces segmentadas; no es vigilancia recursiva total.
- El descriptor reconoce que la API no aporta PID ni usuario autor.
- Existen exclusiones de ruido, por lo que la cobertura es deliberadamente selectiva.

**Acción:** combinar ETW File I/O para correlación temporal/proceso cuando los eventos y stacks permitan atribución, USN Journal para reconciliación de cambios NTFS y ReadDirectoryChangesW para notificación rápida. Ninguna de estas fuentes aislada demuestra siempre qué proceso causó cada modificación.

### P0-D — Red basada en snapshots

Archivo: `Services\Detection\NetworkDetectionModule.cs`

- IP Helper ofrece tablas TCP/UDP y PID propietario cuando el sistema lo proporciona.
- La diferencia entre snapshots no es una traza completa.
- UDP no aporta remote endpoint mediante la tabla utilizada.
- TCP de vida corta puede no aparecer entre sondeos.

**Acción:** ETW TCP/IP para eventos de conexión y WFP ALE para decisiones/capas de conexión con aplicación/usuario. Conservar IP Helper como reconciliación del estado actual. No capturar payload por defecto.

### P1-A — Persistencia del registro incompleta

Archivo: `Services\Detection\RegistryPersistenceDetectionModule.cs`

- Siete destinos de registro.
- Polling de 4 segundos.
- Valores almacenados como SHA-256; no se conserva el contenido de valor en el evento.
- Sin PID/usuario autor.

**Acción:** ampliar ubicaciones con un catálogo versionado y cobertura de hives/vistas; incorporar notificaciones de cambios de registro (RegNotifyChangeKeyValue) para reducir latencia. Para atribución fiable, usar auditoría de registro/ETW cuando esté configurada y disponible.

### P1-B — Correlación aún insuficiente

El contrato `DetectionRecord` contiene timestamp, módulo, categoría, fuente, severidad, confianza, ID y mensaje, pero no campos tipados para:
- ProcessId y ProcessStartKey / identidad de instancia.
- ParentProcessId.
- User SID / LogonId.
- FileId / VolumeId.
- Local/remote endpoint estructurados.
- ActivityId / RelatedActivityId.
- Fuente primaria y fuentes corroborantes.
- EventRecordId / ETW provider, event ID y versión.
- Precisión temporal y calidad de atribución.

**Acción:** introducir un modelo tipado de evidencia y una clave de correlación estable. Evitar parsear metadatos de texto para construir incidentes.

## 6. Arquitectura objetivo

1. **ETW Capture Service**: sesiones persistentes, proveedores explícitos, buffer y contadores de eventos perdidos.
2. **Windows Event Log Service**: suscripciones/bookmarks nativos y lectura de recuperación.
3. **WFP Network Sensor**: ALE connect/auth classify; telemetría de metadatos, sin payload por defecto.
4. **NTFS Change Sensor**: USN Journal para reconciliación y File I/O ETW para actividad/proceso cuando esté disponible.
5. **Registry Sensor**: notificaciones de cambios y auditoría/ETW opcional para atribución.
6. **Process Identity Service**: identidad de instancia que no dependa únicamente de PID reutilizable.
7. **Evidence Pipeline**: normalización tipada, deduplicación, timestamp de origen/recepción, secuencia y calidad.
8. **Correlation Engine**: incidentes construidos desde evidencia primaria y corroborante.
9. **Coverage/Health Registry**: cada sensor informa activo/degradado/no disponible, configuración, permisos, última señal y pérdidas.
10. **LOG Presentation**: eventos legibles, pero detalle técnico consultable sin perder evidencia original.

## 7. Bibliotecas y APIs recomendadas

### Incorporar primero

- `Microsoft.Diagnostics.Tracing.TraceEvent 4.0.2`: sesiones y lectura ETW; compatible con .NET 10 según la ficha NuGet consultada.
- Windows Event Log API / `System.Diagnostics.Eventing.Reader`: EventLogWatcher y EventBookmark para evitar procesos PowerShell periódicos.
- Windows Filtering Platform (WFP): API nativa; evaluar P/Invoke tipado o Vanara solo donde reduzca errores.
- NTFS USN Journal: API nativa `FSCTL_READ_USN_JOURNAL`; wrapper propio pequeño y auditado.
- Registro: `RegNotifyChangeKeyValue` mediante P/Invoke o SafeRegistryHandle.

### Evaluar, no incorporar a ciegas

- Vanara: útil como wrapper de Win32, pero no añadir toda la suite si basta con pocos bindings propios y bien probados.
- LibreHardwareMonitor: mantener separado del motor de seguridad; inventariar versión, licencia, sensores y procedencia.
- System.Management: conservar como fallback WMI, no usar como fuente primaria de alta precisión.

### No incorporar todavía

- Captura de paquetes/payload como comportamiento por defecto.
- Driver kernel propio.
- Agentes de terceros o servicios residentes adicionales sin caso de uso y modelo de permisos definidos.

## 8. Plan de implementación priorizado

### Fase 1 — ETW y procesos
- Añadir TraceEvent 4.0.2.
- Crear ETW session manager con nombre propio, control de sesión, limpieza al cerrar y manejo de sesión ya existente.
- Capturar eventos de proceso con identidad y timestamps ETW.
- Contabilizar eventos perdidos, buffer pressure, permisos y sesión.
- WMI/snapshot como fuentes secundarias con deduplicación.

### Fase 2 — Event Log nativo
- Sustituir PowerShell cada 5 segundos.
- EventLogWatcher para señal inmediata.
- Bookmarks por canal y lectura de recuperación para cierres/reinicios.
- Límite de backfill con detección explícita de huecos.

### Fase 3 — Red
- Añadir sensor WFP ALE y eventos ETW TCP/IP.
- IP Helper se mantiene para reconciliación.
- Diferenciar bind, listen, connect, accept, close, DNS y bloqueo de firewall.
- No atribuir endpoint UDP remoto si la fuente no lo proporciona.

### Fase 4 — Archivos y registro
- USN Journal + ETW File I/O + FileSystemWatcher.
- RegNotifyChangeKeyValue + auditoría/ETW para atribución.
- Dedupe por identidad de objeto y actividad.

### Fase 5 — Evidencia y correlación
- Contratos tipados.
- Correlación proceso-archivo-red-registro-servicio.
- Score basado en reglas explicables, fuentes y temporalidad.
- Calidad de atribución separada de severidad.

### Fase 6 — Pruebas y validación
- Pruebas unitarias de parsers, correlación y pérdida.
- Pruebas de integración en VM con elevación y sin elevación.
- Carga alta de eventos, buffer overflow y reinicio del sensor.
- Comparación con ETW/WPR/Windows Event Viewer.
- Verificación de que Monix no pierde ni duplica eventos durante backfill.

## 9. Criterios de aceptación

- Ningún sensor puede declararse Active si la fuente no está operativa.
- Ningún hueco de captura puede ocultarse; debe emitirse estado de pérdida.
- Todo evento conserva fuente primaria, timestamp de origen y calidad de atribución.
- PID aislado no es identidad suficiente; debe considerarse reutilización de PID.
- Los sondeos quedan como reconciliación, no como única fuente para eventos efímeros.
- Ningún evento de detección afirma intención maliciosa sin evidencia corroborante.
- La aplicación no debe activar políticas de auditoría ni cambiar configuración de seguridad de Windows silenciosamente.
- La captura de red se limita a metadatos por defecto; no se recoge payload.

## 10. Resultado de esta auditoría

**Conclusión:** Monix tiene una cobertura funcional amplia, pero todavía no tiene precisión homogénea ni captura de baja latencia en todas las áreas.

Las prioridades técnicas verificadas son:
1. Reemplazar el hub PowerShell/Event Log de 5 s.
2. Introducir ETW para proceso y actividad del kernel.
3. Añadir WFP para atribución de red.
4. Combinar USN Journal y ETW File I/O para archivos.
5. Ampliar la observación de registro con notificaciones nativas.
6. Formalizar evidencia y salud/cobertura de cada fuente.

**No se ha afirmado que ETW/WFP/USN estén implementados por esta auditoría.** Son las siguientes incorporaciones, pendientes de implementación y pruebas de integración.
