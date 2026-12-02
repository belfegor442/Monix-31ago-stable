# Monix Windows x64 Installer

Release channel: beta
Version: 1.0.0-beta.1
Supported platform: Windows 10 version 1809 or later / Windows 11, x64.

## Runtime model

The desktop application is published self-contained for win-x64. The installer includes the .NET 10 runtime and Windows Desktop runtime files required by the WPF application. Users do not need to install the .NET SDK or .NET Desktop Runtime separately.

This installer is not cross-platform. It does not support macOS, Linux, Android, iOS, ARM64 Windows or 32-bit Windows.

## Build

Publish the application with the .NET 10 SDK:

    dotnet publish .\src\windows\desktop\Monix.Desktop\Monix.Desktop.csproj -c Release -r win-x64 --self-contained true -o .\runtime\release\Monix-1.0.0-beta.1-win-x64

Copy the optional hardware helper and companion libraries from runtime\build into the package's hardware subdirectory when present.

Compile with Inno Setup 6:

    ISCC.exe .\runtime\installer\MonixSetup.iss

The installer is written to runtime\release.

## Installation

Run Monix-Setup-1.0.0-beta.1-win-x64.exe. It installs per-user to %LOCALAPPDATA%\Programs\Monix, creates Start Menu shortcuts and optionally a desktop shortcut. Administrator privileges are not required.

## Important release notes

- Beta software; hardware sensor coverage depends on the device and available drivers.
- Missing or unsupported sensors should be reported as unavailable; they must not be interpreted as measured values.
- The package is unsigned. Windows SmartScreen or organizational application-control policy may display a warning.
- The installer does not terminate an already-running Monix process.
- Uninstall removes the application installation. User settings and logs outside the application directory are not intentionally removed.