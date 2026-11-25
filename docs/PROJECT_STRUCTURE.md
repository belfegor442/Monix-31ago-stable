# Monix — estructura del proyecto

La aplicación de escritorio activa es C# / WPF / XAML sobre .NET 10. El antiguo frontend Win32/GDI/Vulkan se ha retirado del árbol de producción.

## Árbol mantenido

    Monix/
    ├── src/
    │   ├── core/                         modelos, eventos y contratos compartidos
    │   └── windows/
    │       ├── desktop/                  aplicación oficial C# / WPF / XAML
    │       ├── application/              servicios C++ conservados para migración
    │       │   ├── core/
    │       │   ├── crash/
    │       │   ├── events/
    │       │   ├── logging/
    │       │   ├── scram/
    │       │   ├── settings/
    │       │   ├── telemetry/
    │       │   └── updater/
    │       ├── hardware/                 fuente del helper LibreHardwareMonitor
    │       ├── sensors/                  sondas de hardware conservadas
    │       └── support/                  diagnósticos de bajo nivel
    ├── tests/
    │   ├── core/
    │   ├── qa/
    │   └── windows/
    ├── runtime/
    │   ├── build/                        salida generada y dependencias locales del helper
    │   ├── Sound/                        sonidos
    │   ├── fonts/                        fuentes
    │   ├── themes/                       recursos históricos conservados
    │   ├── helper/                       configuración del helper
    │   ├── build-desktop.ps1             compilación oficial WPF
    │   └── build.ps1                     alias compatible del build oficial
    └── docs/

## Responsabilidades

### src/windows/desktop

Única capa de presentación activa. Aloja ventana principal, controles, temas, navegación, servicios gestionados, view-models y recursos visuales. Toda nueva funcionalidad visual debe implementarse aquí.

### src/windows/application

Contiene módulos C++ de servicios que se han conservado para no perder lógica potencialmente reutilizable durante la migración. No contiene ya el antiguo arranque de aplicación, entrada Win32, renderizadores, temas ni UI Vulkan/OpenGL. Estos módulos no se consideran conectados a WPF hasta disponer de adaptadores y pruebas.

### src/windows/hardware

Fuente C# del helper de sensores. El ejecutable y las bibliotecas se copian al subdirectorio `hardware` del paquete publicado.

### src/core y src/windows/support

Contratos compartidos y diagnósticos de bajo nivel. Mantenerlos independientes de cualquier frontend.

### tests

Pruebas de lógica, integración y QA. No reintroducir pruebas del renderer nativo retirado.

### runtime

Mantiene recursos de ejecución, sonidos, fuentes, herramientas y artefactos generados. Los binarios y salidas temporales no deben confundirse con código fuente mantenido.

## Build oficial

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1
```

Salida: `runtime/build/wpf/Monix.exe`.

El build debe incluir el helper de sensores cuando las dependencias locales están disponibles; de lo contrario, la aplicación conserva el fallback gestionado de Windows.
