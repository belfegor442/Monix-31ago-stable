# Monix — instalación y compatibilidad

## Compatibilidad de esta versión

Monix 1.0.0-beta.1 es una aplicación de escritorio WPF compilada para Windows x64.

- Windows 10, versión 1809 o posterior, x64.
- Windows 11, x64.
- No requiere que el usuario instale .NET 10: el instalador incorpora el runtime .NET y Windows Desktop Runtime.
- No requiere permisos de administrador para instalarse en el perfil del usuario.

No es una aplicación multiplataforma. No se ofrece soporte nativo para macOS, Linux, Android, iOS, Windows ARM64 ni Windows de 32 bits. No se ha certificado su funcionamiento en todas las combinaciones de GPU, controladores, firmware o sensores.

## Instalación

1. Descarga `Monix-Setup-1.0.0-beta.1-win-x64.exe` desde la release.
2. Ejecuta el instalador.
3. Selecciona si quieres un acceso directo en el escritorio.
4. Abre Monix desde el menú Inicio o desde el escritorio.

El destino predeterminado es `%LOCALAPPDATA%\Programs\Monix`. No se fuerza el cierre de una instancia de Monix que ya esté abierta.

## Seguridad y distribución

- El instalador beta se distribuye sin firma Authenticode. Windows SmartScreen puede mostrar una advertencia.
- Comprueba el SHA-256 publicado con el archivo descargado.
- La telemetría de hardware depende de la disponibilidad de sensores, controladores y permisos. Los sensores no disponibles no deben interpretarse como lecturas válidas.
- El paquete no garantiza compatibilidad universal con todos los equipos Windows.

## Compilar el instalador

Requisitos de desarrollo: Windows x64, .NET 10 SDK e Inno Setup 6.

Desde la raíz del repositorio:

    powershell -NoProfile -ExecutionPolicy Bypass -File .\runtime\installer\build-installer.ps1

El instalador generado se guarda en `runtime/release`.