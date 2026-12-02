[CmdletBinding()]
param([string]$Configuration = "Release")
$ErrorActionPreference = "Stop"
$installerRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$runtimeRoot = Split-Path -Parent $installerRoot
$repoRoot = Split-Path -Parent $runtimeRoot
$project = Join-Path $repoRoot "src\windows\desktop\Monix.Desktop\Monix.Desktop.csproj"
$version = ([xml](Get-Content $project -Raw)).Project.PropertyGroup | Where-Object { $_.Version } | Select-Object -First 1 -ExpandProperty Version
if (-not $version) { throw "Project Version is missing." }
$publishDir = Join-Path $runtimeRoot "release\Monix-$version-win-x64"
$releaseDir = Join-Path $runtimeRoot "release"
$dotnet = Join-Path $env:USERPROFILE ".dotnet\dotnet.exe"
if (-not (Test-Path $dotnet)) { $dotnet = (Get-Command dotnet.exe -ErrorAction Stop).Source }
$sdk = (& $dotnet --version).Trim()
if ($sdk -notmatch "^10\.") { throw "Monix requires .NET 10 SDK. Found $sdk" }
if (Test-Path $publishDir) { Remove-Item -LiteralPath $publishDir -Recurse -Force }
New-Item -ItemType Directory -Force $publishDir | Out-Null
& $dotnet publish $project -c $Configuration -r win-x64 --self-contained true -p:PublishSingleFile=false -o $publishDir
if ($LASTEXITCODE -ne 0) { throw "dotnet publish failed: $LASTEXITCODE" }
$hardwareDir = Join-Path $publishDir "hardware"
New-Item -ItemType Directory -Force $hardwareDir | Out-Null
$hardwareAssets = @("Monix.Hw.exe","Monix.Hw.exe.config","LibreHardwareMonitorLib.dll","HidSharp.dll","DiskInfoToolkit.dll","RAMSPDToolkit-NDD.dll","BlackSharp.Core.dll","System.Memory.dll","System.Buffers.dll","System.Numerics.Vectors.dll","System.Runtime.CompilerServices.Unsafe.dll")
foreach ($asset in $hardwareAssets) { $source = Join-Path (Join-Path $runtimeRoot "build") $asset; if (Test-Path $source) { Copy-Item -LiteralPath $source -Destination $hardwareDir -Force } }
$iscc = Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $iscc)) { $candidate = Get-Command ISCC.exe -ErrorAction SilentlyContinue; if ($candidate) { $iscc = $candidate.Source } else { throw "Inno Setup 6 compiler not found. Install JRSoftware.InnoSetup." } }
& $iscc (Join-Path $installerRoot "MonixSetup.iss")
if ($LASTEXITCODE -ne 0) { throw "Inno Setup compilation failed: $LASTEXITCODE" }
$setup = Join-Path $releaseDir "Monix-Setup-$version-win-x64.exe"
if (-not (Test-Path $setup)) { throw "Installer output missing: $setup" }
Get-FileHash -LiteralPath $setup -Algorithm SHA256 | Format-List
Get-Item -LiteralPath $setup | Select-Object FullName,Length