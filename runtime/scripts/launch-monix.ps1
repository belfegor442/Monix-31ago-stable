$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root "build\wpf\Monix.exe"
if (-not (Test-Path $exe)) { throw "Monix WPF is not published. Run runtime\build-desktop.ps1 first." }
Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe -Parent)
