# Monix QA — WPF

La aplicación activa es WPF. La comprobación rápida de la interfaz se ejecuta sobre el paquete publicado.

## Build

Desde la raíz del repositorio:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\build-desktop.ps1
```

## Smoke test de navegación

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\scripts\verify-monix-navigation.ps1
```

El smoke test abre la ventana Monix mediante UI Automation, recorre las ocho secciones, comprueba las opciones de tema, verifica que el proceso responde y confirma que el helper de hardware está iniciado.

## Qué comprueba y qué no

- PASS: navegación F1–F8, ventana activa, proceso respondiendo y helper de hardware iniciado.
- No es una prueba exhaustiva de cada acción, sensor, exportador o servicio.
- Los sensores no disponibles deben permanecer como N/D; el smoke test no convierte datos ausentes en lecturas válidas.
- Los módulos C++ conservados no se consideran integrados con WPF hasta que exista un adaptador probado.

Los informes de QA anteriores a la migración se conservan como historial; no describen el estado de la aplicación WPF actual.
