# Monix

Monitor de sistema para Windows. La aplicación de escritorio oficial es **C# / WPF / XAML sobre .NET 10**.

## Aplicación activa

Proyecto: `src/windows/desktop/Monix.Desktop`

La aplicación WPF contiene las ocho secciones actuales: Overview, Hardware, Processes, Performance, Log, Windows Events, Network y Settings. La interfaz, navegación, temas, controles y view-models se mantienen exclusivamente en WPF.

La telemetría gestionada consulta los contadores de Windows y utiliza el helper de LibreHardwareMonitor cuando está disponible. Si un sensor no está disponible, Monix debe indicarlo como no disponible; nunca debe inventar lecturas.

## Compilar y publicar

Requiere el SDK .NET 10.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1
```

Salida: `runtime/build/wpf/Monix.exe`

El paquete es self-contained para Windows x64. El script copia el helper de hardware y sus dependencias a `runtime/build/wpf/hardware` cuando esos binarios están disponibles.

También se puede ejecutar `runtime/build.ps1`, que ahora redirige al build WPF oficial.

## Estructura mantenida

| Ruta | Responsabilidad |
|---|---|
| `src/windows/desktop` | Aplicación WPF, XAML, servicios, temas y recursos visuales |
| `src/windows/hardware` | Código fuente del helper de sensores |
| `src/windows/support` | Diagnóstico y soporte de bajo nivel |
| `src/windows/sensors` | Sondas nativas aún conservadas |
| `src/windows/application` | Servicios C++ conservados para migración; ya no contiene la interfaz antigua |
| `src/core` | Modelos, contratos, eventos y lógica compartida |
| `tests` | Pruebas y comprobaciones QA |
| `runtime` | Recursos, sonidos, fuentes, scripts y salida generada |
| `docs` | Arquitectura, auditorías y documentación |

## Límites de arquitectura

- WPF es la única interfaz de escritorio activa.
- No añadir nuevas ventanas, controles ni renderizadores a C++.
- Los módulos C++ que se han conservado son código de servicio pendiente de migración o evaluación; no forman parte del frontend WPF ni deben describirse como funciones activas sin un adaptador probado.
- No borrar sonidos, fuentes, datos de usuario ni recursos sin comprobar antes sus referencias.
- Los artefactos generados van en `runtime/build`, `runtime/cache`, `runtime/logs` y `runtime/exports`.
