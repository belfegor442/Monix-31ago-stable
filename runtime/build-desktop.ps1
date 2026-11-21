[CmdletBinding()]
param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release",

    [switch]$NoPublish
)

$ErrorActionPreference = "Stop"
$runtimeRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Split-Path $runtimeRoot -Parent
$project = Join-Path $repoRoot "src\windows\desktop\Monix.Desktop\Monix.Desktop.csproj"
$output = Join-Path $runtimeRoot "build\wpf"

$profileDotnet = Join-Path $env:USERPROFILE ".dotnet\dotnet.exe"
if (Test-Path $profileDotnet) {
    $dotnet = $profileDotnet
} else {
    $command = Get-Command dotnet.exe -ErrorAction Stop
    $dotnet = $command.Source
}

$env:DOTNET_ROOT = Split-Path $dotnet -Parent
$env:PATH = "$($env:DOTNET_ROOT);$env:PATH"

$sdk = (& $dotnet --version).Trim()
if ($LASTEXITCODE -ne 0 -or $sdk -notmatch "^10\.") {
    throw "Monix WPF requires the .NET 10 SDK. Selected SDK: $sdk"
}

if (-not (Test-Path $project)) {
    throw "WPF project not found: $project"
}

Write-Host "Monix WPF build"
Write-Host "  SDK: $sdk"
Write-Host "  Configuration: $Configuration"
Write-Host "  Project: $project"

if ($NoPublish) {
    & $dotnet build $project -c $Configuration
} else {
    New-Item -ItemType Directory -Force $output | Out-Null
    $staleHelperNames = @(
        "Monix.Hw.exe",
        "Monix.Hw.exe.config",
        "LibreHardwareMonitorLib.dll",
        "HidSharp.dll",
        "DiskInfoToolkit.dll",
        "RAMSPDToolkit-NDD.dll",
        "BlackSharp.Core.dll",
        "System.Memory.dll",
        "System.Buffers.dll",
        "System.Numerics.Vectors.dll",
        "System.Runtime.CompilerServices.Unsafe.dll"
    )
    foreach ($name in $staleHelperNames) {
        $stalePath = Join-Path $output $name
        if (Test-Path $stalePath) {
            Remove-Item -LiteralPath $stalePath -Force
        }
    }
    & $dotnet publish $project -c $Configuration -r win-x64 --self-contained true -o $output
}

if ($LASTEXITCODE -ne 0) {
    throw "Monix WPF build failed with exit code $LASTEXITCODE"
}

if (-not $NoPublish) {
    $helperSource = Join-Path $runtimeRoot "build"
    $helperOutput = Join-Path $output "hardware"
    New-Item -ItemType Directory -Force $helperOutput | Out-Null
    $helperAssets = @(
        "Monix.Hw.exe",
        "Monix.Hw.exe.config",
        "LibreHardwareMonitorLib.dll",
        "HidSharp.dll",
        "DiskInfoToolkit.dll",
        "RAMSPDToolkit-NDD.dll",
        "BlackSharp.Core.dll",
        "System.Memory.dll",
        "System.Buffers.dll",
        "System.Numerics.Vectors.dll",
        "System.Runtime.CompilerServices.Unsafe.dll"
    )

    foreach ($asset in $helperAssets) {
        $sourcePath = Join-Path $helperSource $asset
        if (Test-Path $sourcePath) {
            Copy-Item -LiteralPath $sourcePath -Destination (Join-Path $helperOutput $asset) -Force
            Write-Host "  Hardware runtime: hardware\\$asset"
        } else {
            Write-Warning "Hardware runtime asset unavailable: $asset"
        }

    }
}

if (-not $NoPublish) {
    $executable = Join-Path $output "Monix.exe"
    if (-not (Test-Path $executable)) {
        throw "Publish completed without producing $executable"
    }

    $sizeMb = [Math]::Round((Get-Item $executable).Length / 1MB, 2)
    Write-Host "WPF beta published: $executable ($sizeMb MB apphost; self-contained runtime in package)"
}