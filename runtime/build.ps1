[CmdletBinding()]
param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release",
    [switch]$NoPublish
)

$ErrorActionPreference = "Stop"
$script = Join-Path $PSScriptRoot "build-desktop.ps1"
if (-not (Test-Path $script)) {
    throw "Official WPF build script not found: $script"
}

& $script -Configuration $Configuration -NoPublish:$NoPublish
exit $LASTEXITCODE
