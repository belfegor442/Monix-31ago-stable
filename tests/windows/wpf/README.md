# Monix WPF smoke tests

This package tests the active WPF application's Windows-facing services without adding a NuGet test framework.

## Run

From the repository root in Windows PowerShell:

```powershell
$dotnet = Join-Path $env:USERPROFILE '.dotnet\dotnet.exe'
& $dotnet run --project .\tests\windows\wpf\Monix.Wpf.SmokeTests.csproj -c Release
```

The project references the production WPF project and copies the same hardware helper and its runtime dependencies into the test output.

## Covered

- Settings file can be read and stored thresholds are within the supported ranges.
- Telemetry starts idempotently and returns valid CPU, memory, disk, network and process snapshots.
- Process snapshots contain unique PIDs and bounded CPU percentages.
- Hardware sensor values are finite and non-negative.
- Windows Event Log query returns structurally valid entries within the requested limit.
- Telemetry disposal is idempotent and use-after-dispose is rejected.

Hardware checks are reported as SKIP when the helper has not produced a fresh sensor stream or no sensors are exposed by the host. An empty Windows Event Log result is also SKIP, because access and log availability differ between Windows installations.

These are service-level smoke tests. They do not replace visual UI automation, extended memory-leak tests or cross-version Windows testing.
