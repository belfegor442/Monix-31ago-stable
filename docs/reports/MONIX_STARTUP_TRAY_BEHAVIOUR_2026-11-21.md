# Monix — startup and system-tray behaviour

Date: 21 November 2026
Target: WPF .NET 10, Windows x64.

## Implemented

The three controls in Settings > General that previously appeared disabled are now operational:

- **Iniciar con Windows** registers or removes Monix in the current user's Windows Run key.
- **Minimizar al iniciar** starts the window minimized after the initial view and telemetry setup.
- **Mantener en segundo plano** keeps the process alive when the window is minimized or closed and exposes a notification-area icon.

The state is persisted with the four monitoring thresholds in:

`%LOCALAPPDATA%\North Assembly\Monix\settings.json`

The registry value is stored under:

`HKCU\Software\Microsoft\Windows\CurrentVersion\Run\Monix`

The registered command uses a quoted absolute path to the published apphost. This is a per-user registration and does not require administrator privileges. Disabling the option removes the value.

## Notification-area implementation

WPF owns the main application window and lifecycle. Windows Forms `NotifyIcon` provides the notification-area integration only. The tray context menu contains:

- **Abrir Monix** — restores and activates the dashboard.
- **Salir** — explicitly exits the application.

The icon is derived from the existing Monix pixel logo and packaged as `Assets/Monix.ico`. The same icon is assigned to the WPF window and tray notification icon.

When background mode is active, the normal window-close event is cancelled and the window is hidden. The telemetry timer, WPF dispatcher and LibreHardwareMonitor helper remain active. Explicitly choosing Exit permits the close and disposes the tray icon and helper process.

## Validation performed on the development PC

| Test | Result |
|---|---|
| Release WPF build, .NET SDK 10.0.404 | PASS |
| Window and tray ICO packaged | PASS; 32×32 ICO opened with System.Drawing |
| All three General behaviour checkboxes present and enabled | PASS via UI Automation |
| General LIVE TELEMETRY shortcut | PASS; opens the Sensors tab and sensor rows are present |
| Start with Windows | PASS; Run value written with quoted absolute apphost path |
| Disable start with Windows | PASS; Run value removed |
| Settings persistence | PASS; all three Boolean values read back from settings.json |
| Minimize on start | PASS; after restart Win32 reported the window as iconic while the process remained responsive |
| Keep in background | PASS; after enabling it, invoking the window close event hid the window while Monix stayed alive |
| Sensor helper lifetime | PASS; Monix.Hw remained alive after the WPF window was hidden |
| Reset test options | PASS; the three options were returned to false and the Run value removed |
| Native build | PASS; 282 compilation units verified, zero compiler warnings |
| Native Quick QA | PASS; 968 PASS, 0 FAIL, 74 SKIPPED, 0 BLOCKED, 0 ERROR |

The Quick QA profile tests native lanes; it is not a WPF end-to-end suite. The tray callbacks for opening the dashboard and explicitly exiting are implemented, but the context-menu and double-click interactions have not been automated end-to-end in this validation.

## Files

- `Services/MonixSettingsStore.cs`
- `Services/WindowsStartupRegistration.cs`
- `ViewModels/DashboardViewModel.cs`
- `MainWindow.xaml`
- `MainWindow.xaml.cs`
- `Monix.Desktop.csproj`
- `Assets/Monix.ico`

The default profile was left with all three behaviour options disabled so the next normal launch opens the dashboard visibly and does not register itself to Windows startup.
