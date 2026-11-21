# Monix — integración de telemetría real en WPF

Fecha: 21 de noviembre de 2026
Ámbito: aplicación de escritorio WPF, .NET 10, Windows x64.

## Resultado

La ventana principal deja de depender de una captura estática. Los paneles del dashboard reciben muestras de las APIs de Windows y del proveedor LibreHardwareMonitor, y se actualizan cada segundo. Las gráficas mantienen un historial móvil de 80 muestras. Los valores no disponibles se muestran como N/D; no se sustituyen por cifras de ejemplo.

## Fuentes de datos

| Área | Fuente | Datos |
| --- | --- | --- |
| CPU | LibreHardwareMonitor; fallback Win32 GetSystemTimes | Carga, nombre del procesador y procesadores lógicos expuestos al proceso |
| GPU | LibreHardwareMonitor y EnumDisplayDevices | Modelo, carga, temperatura, frecuencia y memoria gráfica cuando el sensor está disponible |
| RAM | GlobalMemoryStatusEx | Memoria física total, disponible, usada y porcentaje |
| Almacenamiento | DriveInfo y Windows PDH | Uso del volumen del sistema, lectura/escritura MB/s y actividad cuando PDH los entrega |
| Red | NetworkInterface | Adaptador, IPv4, DNS, bytes acumulados y tasas RX/TX |
| Procesos | System.Diagnostics.Process | PID, nombre, CPU calculada por deltas de tiempo de procesador y Working Set; diez procesos principales |
| Eventos | Windows Event Log mediante Get-WinEvent | Últimos 50 eventos de System y Application, con proveedor, ID, nivel, fecha y mensaje |

## Implementación

- Añadido SystemTelemetryService, que recoge las muestras de Windows y consume el flujo JSON del auxiliar de hardware.
- Reutilizado Monix.Hw y LibreHardwareMonitor. El auxiliar se ejecuta como proceso hijo y termina con Monix.
- Aisladas las DLL del auxiliar en la carpeta hardware. Esto evita que las dependencias antiguas de .NET Framework sustituyan ensamblados del runtime WPF .NET 10.
- Incorporado LiveGraph, control WPF que dibuja el historial de cada métrica desde colecciones observables.
- Rehecho DashboardViewModel para publicar métricas, historiales, procesos, umbrales y registros mediante bindings.
- Añadida lectura del registro de eventos de Windows y exportación de los registros de Monix y de eventos a TXT.
- Los procesos se actualizan conservando sus objetos de fila para evitar reconstruir la lista en cada ciclo; la selección con ratón actualiza PID, memoria, CPU, prioridad y descripción.
- Los valores de CPU, GPU, RAM y temperatura usan umbrales editables; las transiciones generan entradas en el registro.
- Búsqueda, filtrado, pausa, limpieza y exportación de los registros de sesión están conectados. La vista de eventos permite actualizar, filtrar y exportar el conjunto consultado.
- Las cuatro cajas de umbral se comprobaron con UI Automation: CPU 90, GPU 90, RAM 90 y temperatura 80; todas aparecen habilitadas.

## Dependencias de hardware empaquetadas

Se copia al subdirectorio hardware el auxiliar Monix.Hw.exe, LibreHardwareMonitorLib.dll y sus dependencias (HidSharp, DiskInfoToolkit, RAMSPDToolkit-NDD, BlackSharp.Core y ensamblados auxiliares). El runtime principal de .NET 10 permanece en la raíz de publicación.

## Validación realizada

- Publicación Release x64 con el SDK .NET 10.0.404 completada.
- Aplicación abierta y sin bloqueo; el proceso WPF responde.
- Auxiliar Monix.Hw ejecutándose como proceso hijo.
- Comprobada mediante UI Automation la presencia de los ocho paneles: System/Overview, Hardware, Processes, Performance, Log, Windows Events, Network y Settings.
- Comprobada la geometría de la ventana en el monitor de prueba: 1680 × 900 unidades WPF, equivalentes a 2520 × 1350 píxeles físicos a 144 DPI. Los ocho encabezados quedan dentro del área de la ventana.
- La lectura de procesos, RAM, disco, red y eventos devuelve datos del equipo en ejecución; LibreHardwareMonitor transmite lecturas.
- Validada con UI Automation la selección de una fila de proceso mediante InvokePattern: al seleccionar RazerCortex.exe, el panel de detalles cambia de Monix.exe a RazerCortex.exe.
- Verificados cuatro umbrales editables con sus valores actuales (CPU 90, GPU 90, RAM 90 y temperatura 80).
- Los controles de búsqueda, filtrado, pausa, limpieza, exportación y actualización de eventos aparecen habilitados y conectados a sus manejadores; no se ha automatizado de extremo a extremo el guardado de exportaciones ni el diálogo de confirmación de limpieza.
- Capturada la ventana completa mediante PrintWindow; se observan los ocho paneles, las cuatro gráficas y datos variables de varias muestras.
- El XML XAML se valida y la publicación Release se completa sin advertencias ni errores en el registro final.

## Límites observados y pendientes

- En el equipo de prueba, LibreHardwareMonitor no entrega lectura válida de temperatura ni frecuencia de CPU; Monix muestra N/D. No se inventan esos valores.
- La latencia de red no está implementada; se muestra N/D.
- Windows expone actualmente seis procesadores lógicos a este proceso, por lo que la interfaz muestra ese dato devuelto por el sistema.
- Las casillas de configuración que aún no tienen implementación (por ejemplo, iniciar con Windows) quedan deshabilitadas para no simular opciones funcionales.
- No se ha ejecutado la batería completa de QA del núcleo C++; esta validación cubre el cambio de telemetría y la publicación WPF.
- La lectura del registro de eventos consulta System y Application y se limita a los 50 eventos más recientes.

## Artefacto de ejecución

Publicación local de validación: runtime/build/wpf/Monix.exe
Script de publicación: runtime/build-desktop.ps1
