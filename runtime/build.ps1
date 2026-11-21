$ErrorActionPreference = "Stop"

# Runtime root: assets, tools, DLLs, generated output.
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
# Repository root: all maintained source code lives here.
$projectRoot = Split-Path $root -Parent
$windowsSourceRoot = Join-Path $projectRoot "src\windows"
$appSourceRoot = Join-Path $windowsSourceRoot "application"
$supportSourceRoot = Join-Path $windowsSourceRoot "support"
$testSourceRoot = Join-Path $projectRoot "tests\windows"

$source = Join-Path $appSourceRoot "main.cpp"
$monixAppSource = Join-Path $appSourceRoot "MonixApp.cpp"
$cliParserSource = Join-Path $appSourceRoot "app\bootstrap\CliParser.cpp"
$pipelineTestsSource = Join-Path $testSourceRoot "renderer_vk\test_pipeline.cpp"
$runtimeTestsSource = Join-Path $testSourceRoot "renderer_vk\test_runtime.cpp"
$crashHandlerSource = Join-Path $appSourceRoot "crash\CrashHandler.cpp"
$vulkanRendererSource = Join-Path $appSourceRoot "vulkan_renderer.cpp"
$rendererVkSource = Join-Path $appSourceRoot "renderer_vk_unity.cpp"
$settingsRegistrySource = Join-Path $appSourceRoot "settings\SettingsRegistry.cpp"
$settingDefsSource = Join-Path $appSourceRoot "settings\registry\SettingDefs.cpp"
$settingPresentationSource = Join-Path $appSourceRoot "settings\serialization\SettingPresentation.cpp"
$settingWriterSource = Join-Path $appSourceRoot "settings\serialization\SettingWriter.cpp"
$settingReaderSource = Join-Path $appSourceRoot "settings\serialization\SettingReader.cpp"
$textUtilsSource = Join-Path $appSourceRoot "core\TextUtils.cpp"
$collectorsSource = Join-Path $appSourceRoot "telemetry\Collectors.cpp"
$kernelDiagSource = Join-Path $supportSourceRoot "kernel\KernelDiagnostics.cpp"
$loginSource = Join-Path $windowsSourceRoot "login\LoginOverlay.cpp"
$monixKernelSource = Join-Path $windowsSourceRoot "login\MonixKernel.cpp"
$kernelDisplaySource = Join-Path $windowsSourceRoot "login\KernelDisplay.cpp"
$bootUpSource = Join-Path $windowsSourceRoot "login\BootUp.cpp"
$bootUpDisplaySource = Join-Path $windowsSourceRoot "login\BootUpDisplay.cpp"
$gdiPlusLoaderSource = Join-Path $windowsSourceRoot "login\GdiPlusLoader.cpp"
$glBackendSource = Join-Path $appSourceRoot "renderer_vk\opengl\GlBackend.cpp"
$hwCSource = Join-Path $windowsSourceRoot "sensors\hardware.c"
$cpuAsmSource = Join-Path $windowsSourceRoot "sensors\cpu.asm"
$resourceFile = Join-Path $appSourceRoot "resources.rc"
$icoFile = Join-Path $root "ico.ico"
$rcedit = Join-Path $root "tools\rcedit\rcedit.exe"
$outputDir = Join-Path $root "build"
$output = Join-Path $outputDir "Monix.exe"
$resOutput = Join-Path $outputDir "resources.res"
$objOutput = Join-Path $outputDir "main.obj"
$monixAppObjOutput = Join-Path $outputDir "MonixApp.obj"
$cliParserObjOutput = Join-Path $outputDir "CliParser.obj"
$pipelineTestsObjOutput = Join-Path $outputDir "test_pipeline.obj"
$runtimeTestsObjOutput = Join-Path $outputDir "test_runtime.obj"
$crashHandlerObjOutput = Join-Path $outputDir "CrashHandler.obj"
$vkSourceDir = Join-Path $appSourceRoot "renderer_vk\vk"
$vulkanRendererObjOutput = Join-Path $outputDir "vulkan_renderer.obj"
$rendererVkObjOutput = Join-Path $outputDir "renderer_vk_unity.obj"
$settingsRegistryObjOutput = Join-Path $outputDir "SettingsRegistry.obj"
$settingDefsObjOutput = Join-Path $outputDir "SettingDefs.obj"
$settingPresentationObjOutput = Join-Path $outputDir "SettingPresentation.obj"
$settingWriterObjOutput = Join-Path $outputDir "SettingWriter.obj"
$settingReaderObjOutput = Join-Path $outputDir "SettingReader.obj"
$textUtilsObjOutput = Join-Path $outputDir "TextUtils.obj"
$collectorsObjOutput = Join-Path $outputDir "Collectors.obj"
$kernelDiagObjOutput = Join-Path $outputDir "KernelDiagnostics.obj"
$loginObjOutput = Join-Path $outputDir "LoginOverlay.obj"
$monixKernelObjOutput = Join-Path $outputDir "MonixKernel.obj"
$kernelDisplayObjOutput = Join-Path $outputDir "KernelDisplay.obj"
$bootUpObjOutput = Join-Path $outputDir "BootUp.obj"
$bootUpDisplayObjOutput = Join-Path $outputDir "BootUpDisplay.obj"
$gdiPlusLoaderObjOutput = Join-Path $outputDir "GdiPlusLoader.obj"
$glBackendObjOutput = Join-Path $outputDir "GlBackend.obj"
$hwCObjOutput = Join-Path $outputDir "hardware.obj"
$cpuAsmObjOutput = Join-Path $outputDir "cpu.obj"

New-Item -ItemType Directory -Force $outputDir | Out-Null
# --- Locate Visual Studio Build Tools vcvarsall.bat ---
$vcvarsPathCache = Join-Path $outputDir "vcvarsall.path"
$vcvarsEnvCache = Join-Path $outputDir "vcvars.env"
$vcvarsall = $null
if (Test-Path $vcvarsPathCache) {
  $cachedVcvars = (Get-Content $vcvarsPathCache -Raw).Trim()
  if ($cachedVcvars -and (Test-Path $cachedVcvars)) { $vcvarsall = $cachedVcvars }
}
if (-not $vcvarsall) {
  $vswhere = $null
  if (${env:ProgramFiles(x86)}) { $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe" }
  if ($vswhere -and (Test-Path $vswhere)) {
    $vcvarsall = (& $vswhere -latest -products * -find "VC\Auxiliary\Build\vcvarsall.bat" | Select-Object -First 1)
    if ($vcvarsall) { $vcvarsall = $vcvarsall.Trim() }
  }
}
if (-not $vcvarsall) {
  foreach ($candidate in @(
    "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvarsall.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvarsall.bat",
    "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat",
    "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat",
    "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvarsall.bat"
  )) {
    if (Test-Path $candidate) { $vcvarsall = $candidate; break }
  }
}
if (-not $vcvarsall) {
  $vcvarsall = Get-ChildItem "C:\Program Files (x86)\Microsoft Visual Studio" -Recurse -Filter "vcvarsall.bat" -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -like "*BuildTools*" -or $_.FullName -like "*Community*" -or $_.FullName -like "*Professional*" -or $_.FullName -like "*Enterprise*" } |
    Select-Object -First 1 -ExpandProperty FullName
}
if (-not $vcvarsall) { throw "vcvarsall.bat not found. Install Visual Studio Build Tools." }
Write-Host "Using vcvarsall: $vcvarsall"

function Test-ClOnPath {
  foreach ($p in ($env:Path -split ";")) {
    if ($p -and (Test-Path (Join-Path $p "cl.exe"))) { return $true }
  }
  return $false
}
function Set-VcvarsPair([string]$key, [string]$value) {
  if ($key -notmatch '^[A-Za-z_][A-Za-z0-9_()]*$') { return }
  [System.Environment]::SetEnvironmentVariable($key, $value, "Process")
}
$envRestored = $false
if (Test-Path $vcvarsEnvCache) {
  $envLines = @(Get-Content $vcvarsEnvCache)
  if ($envLines.Count -gt 1 -and $envLines[0] -eq "SOURCE=$vcvarsall") {
    foreach ($line in ($envLines | Select-Object -Skip 1)) {
      $eq = $line.IndexOf("=")
      if ($eq -lt 1) { continue }
      Set-VcvarsPair $line.Substring(0, $eq) $line.Substring($eq + 1)
    }
    if (Test-ClOnPath) {
      $envRestored = $true
      Write-Host "Restored cached vcvars environment"
    }
  }
}
if (-not $envRestored) {
  $vcvarsTmpBat = Join-Path $env:TEMP ("monix_vcvars_" + [guid]::NewGuid().ToString("N") + ".bat")
  try {
    [System.IO.File]::WriteAllText($vcvarsTmpBat, "@echo off`r`ncall `"$vcvarsall`" x64 >nul`r`nif errorlevel 1 exit /b 1`r`nset`r`n", (New-Object Text.UTF8Encoding($false)))
    $vcvarsOut = & cmd.exe /c $vcvarsTmpBat
    if ($LASTEXITCODE -ne 0) { throw "vcvarsall.bat failed with exit code $LASTEXITCODE" }
  } finally {
    Remove-Item $vcvarsTmpBat -Force -ErrorAction SilentlyContinue
  }
  $vcvarsPairs = [ordered]@{}
  foreach ($line in $vcvarsOut) {
    $eq = $line.IndexOf("=")
    if ($eq -lt 1) { continue }
    $key = $line.Substring(0, $eq)
    $val = $line.Substring($eq + 1)
    if ($key -notmatch '^[A-Za-z_][A-Za-z0-9_()]*$') { continue }
    Set-VcvarsPair $key $val
    $vcvarsPairs[$key] = $val
  }
  if (-not (Test-ClOnPath)) { throw "vcvarsall.bat ran but cl.exe is not on PATH" }
  $vcvarsCacheLines = [System.Collections.Generic.List[string]]::new()
  $vcvarsCacheLines.Add("SOURCE=$vcvarsall")
  foreach ($key in $vcvarsPairs.Keys) { $vcvarsCacheLines.Add("$key=$($vcvarsPairs[$key])") }
  [System.IO.File]::WriteAllLines($vcvarsEnvCache, $vcvarsCacheLines, (New-Object Text.UTF8Encoding($false)))
  [System.IO.File]::WriteAllText($vcvarsPathCache, $vcvarsall, (New-Object Text.UTF8Encoding($false)))
}
$zigInc = Join-Path $root "tools\zig-dist\zig-x86_64-windows-0.16.0\lib\libc\include\any-windows-any"
$env:INCLUDE = "$env:INCLUDE;$zigInc"
$env:VSLANG = "1033"

# --- Locate Windows SDK for rc.exe ---
$sdkBase = "C:\Program Files (x86)\Windows Kits\10\Include"
$sdkVer = Get-ChildItem $sdkBase -Directory -ErrorAction SilentlyContinue |
  Sort-Object Name -Descending | Select-Object -First 1 -ExpandProperty Name
if (-not $sdkVer) { throw "Windows SDK not found." }
$sdkInc = Join-Path $sdkBase $sdkVer
$sdkBin = "C:\Program Files (x86)\Windows Kits\10\bin\$sdkVer"
Write-Host "Using Windows SDK: $sdkVer"

# --- Compile resources with rc.exe ---
$rcExe = Join-Path $sdkBin "x64\rc.exe"
$resCompiled = $false
$resUpToDate = $false
if ((Test-Path $rcExe) -and (Test-Path $resOutput)) {
  $resTime = (Get-Item $resOutput).LastWriteTimeUtc
  $rcInputs = @($resourceFile, $icoFile)
  $rcInputs += @(Get-ChildItem -Path ($appSourceRoot) -File | Where-Object { $_.Extension -in ".h", ".rc", ".ico" } | ForEach-Object { $_.FullName })
  $resUpToDate = $true
  foreach ($rcInput in $rcInputs) {
    if (-not (Test-Path $rcInput)) { continue }
    if ((Get-Item $rcInput).LastWriteTimeUtc -gt $resTime) { $resUpToDate = $false; break }
  }
}
if ($resUpToDate) {
  Write-Host "Resources up to date"
  $resCompiled = $true
} else {
  Write-Host "Compiling resources..."
  if (Test-Path $rcExe) {
    & $rcExe /I "$sdkInc\um" /I "$sdkInc\shared" /fo $resOutput $resourceFile
    if ($LASTEXITCODE -eq 0) {
      $resCompiled = $true
    } else {
      Write-Host "Warning: rc.exe failed, continuing without resources"
      $resOutput = ""
    }
  } else {
    Write-Host "Warning: rc.exe not found, continuing without resources"
    $resOutput = ""
  }
}

# --- Build the compile+link commands via vcvarsall ---
$linkArgsStr = "/subsystem:windows /entry:wWinMainCRTStartup /map:""$outputDir\Monix.map"" /out:""$output"" ""$objOutput"" ""$monixAppObjOutput"" ""$cliParserObjOutput"" ""$pipelineTestsObjOutput"" ""$runtimeTestsObjOutput"" ""$crashHandlerObjOutput"" ""$vulkanRendererObjOutput"" ""$rendererVkObjOutput"" ""$settingsRegistryObjOutput"" ""$settingDefsObjOutput"" ""$settingPresentationObjOutput"" ""$settingWriterObjOutput"" ""$settingReaderObjOutput"" ""$textUtilsObjOutput"" ""$collectorsObjOutput"" ""$kernelDiagObjOutput"" ""$loginObjOutput"" ""$monixKernelObjOutput"" ""$kernelDisplayObjOutput"" ""$bootUpObjOutput"" ""$bootUpDisplayObjOutput"" ""$gdiPlusLoaderObjOutput"" ""$glBackendObjOutput"" ""$hwCObjOutput"" ""$cpuAsmObjOutput"""
if ($resCompiled -and (Test-Path $resOutput)) {
  $linkArgsStr += " ""$resOutput"""
}
$linkArgsStr += " user32.lib gdi32.lib psapi.lib comdlg32.lib shell32.lib shlwapi.lib iphlpapi.lib ws2_32.lib ole32.lib opengl32.lib uuid.lib winmm.lib kernel32.lib ntdll.lib setupapi.lib bcrypt.lib wintrust.lib crypt32.lib advapi32.lib wevtapi.lib powrprof.lib gdiplus.lib pdh.lib winhttp.lib dbghelp.lib"
# Ultra Logger .obj files
$ulObjFiles = @()
$coreDirs = @("events", "eventbus", "validation", "collectors", "security", "integration", "platform", "universal")
$coreCppDiscovered = 0
foreach ($d in $coreDirs) {
  $cppFiles = Get-ChildItem -Path (Join-Path $projectRoot "src\core\$d") -Filter "*.cpp" -Recurse
  $coreCppDiscovered += @($cppFiles).Count
  foreach ($f in $cppFiles) {
    $ulObjFiles += "`"$outputDir\$($f.BaseName).obj`""
  }
}
# Test .obj files
$testDirs = @("events", "eventbus", "validation", "universal")
$testsDiscovered = 0
foreach ($d in $testDirs) {
  $testFiles = Get-ChildItem -Path (Join-Path $projectRoot "tests\core\$d") -Filter "*Tests.cpp" -Recurse
  $testsDiscovered += @($testFiles).Count
  foreach ($f in $testFiles) {
    $ulObjFiles += "`"$outputDir\$($f.BaseName).obj`""
  }
}
$collectorTestDirs = Get-ChildItem -Path (Join-Path $projectRoot "tests\core\collectors") -Directory
foreach ($td in $collectorTestDirs) {
  $testFiles = Get-ChildItem -Path $td.FullName -Filter "*Tests.cpp" -Recurse
  $testsDiscovered += @($testFiles).Count
  foreach ($f in $testFiles) {
    $ulObjFiles += "`"$outputDir\$($f.BaseName).obj`""
  }
}
$collectorRootTests = Get-ChildItem -Path (Join-Path $projectRoot "tests\core\collectors") -Filter "*Tests.cpp" -File
$testsDiscovered += @($collectorRootTests).Count
foreach ($f in $collectorRootTests) {
  $ulObjFiles += "`"$outputDir\$($f.BaseName).obj`""
}
$ulObjFiles += "`"$outputDir\KernelSelfTest.obj`""
foreach ($obj in $ulObjFiles) {
  $linkArgsStr += " $obj"
}
$vkObjFiles = @()
Get-ChildItem -Path $vkSourceDir -Recurse -Filter "*.cpp" | ForEach-Object {
  $vkObj = Join-Path $outputDir ("vk_" + $_.BaseName + ".obj")
  $vkObjFiles += "`"$vkObj`""
  $linkArgsStr += " `"$vkObj`""
}

# Collect scattered MonixApp method .cpp files â€” matching exactly what batch compiles
$nativeObjFiles = @()
$nativeCpps = @()
# src\native\app (recursive; skip CliParser.cpp since it's compiled separately)
Get-ChildItem -Path (Join-Path $appSourceRoot "app") -Filter "*.cpp" -Recurse | Where-Object { $_.Name -ne "CliParser.cpp" } | ForEach-Object { $nativeCpps += $_ }
# platform\win32 (recursive)
Get-ChildItem -Path (Join-Path $appSourceRoot "platform\win32") -Filter "*.cpp" -Recurse | ForEach-Object { $nativeCpps += $_ }
# logging (root only)
Get-ChildItem -Path (Join-Path $appSourceRoot "logging") -Filter "*.cpp" | ForEach-Object { $nativeCpps += $_ }
# logging\sound, logging\notify, logging\history, logging\export
Get-ChildItem -Path (Join-Path $appSourceRoot "logging\sound") -Filter "*.cpp" | ForEach-Object { $nativeCpps += $_ }
Get-ChildItem -Path (Join-Path $appSourceRoot "logging\notify") -Filter "*.cpp" | ForEach-Object { $nativeCpps += $_ }
Get-ChildItem -Path (Join-Path $appSourceRoot "logging\history") -Filter "*.cpp" | ForEach-Object { $nativeCpps += $_ }
Get-ChildItem -Path (Join-Path $appSourceRoot "logging\export") -Filter "*.cpp" | ForEach-Object { $nativeCpps += $_ }
# telemetry\runtime\TelemetryThread.cpp only
$nativeCpps += Get-Item (Join-Path $appSourceRoot "telemetry\runtime\TelemetryThread.cpp")
# ui (root only - render panels compiled explicitly below)
Get-ChildItem -Path (Join-Path $appSourceRoot "ui") -Filter "*.cpp" | Where-Object { $_.Name -ne "ShaderBrowserPanel.cpp" } | ForEach-Object { $nativeCpps += $_ }
# theme implementations moved under themes and are compiled as native units too
Get-ChildItem -Path (Join-Path $appSourceRoot "themes") -Filter "*.cpp" -Recurse | ForEach-Object { $nativeCpps += $_ }
# settings (SettingHelpers etc.)
Get-ChildItem -Path (Join-Path $appSourceRoot "settings") -Filter "*.cpp" -Recurse | Where-Object { $_.Name -ne "SettingDefs.cpp" -and $_.Name -ne "SettingPresentation.cpp" -and $_.Name -ne "SettingWriter.cpp" -and $_.Name -ne "SettingReader.cpp" -and $_.Name -ne "SettingsRegistry.cpp" } | ForEach-Object { $nativeCpps += $_ }
# scram\ScramEngine.cpp + scram\rules
$nativeCpps += Get-Item (Join-Path $appSourceRoot "scram\ScramEngine.cpp")
Get-ChildItem -Path (Join-Path $appSourceRoot "scram\rules") -Filter "*.cpp" -Recurse | ForEach-Object { $nativeCpps += $_ }
# updater\AutoUpdater.cpp
$nativeCpps += Get-Item (Join-Path $appSourceRoot "updater\AutoUpdater.cpp")
foreach ($f in $nativeCpps) {
  $nativeObj = Join-Path $outputDir ("native_" + $f.BaseName + ".obj")
  $nativeObjFiles += "`"$nativeObj`""
  $linkArgsStr += " `"$nativeObj`""
}
# Also add explicitly compiled files
$extraObjFiles = @("native_AppWindowProc","native_GlslpPresetParser","native_NetworkCollectors","native_SchedulerCollector","native_OsKernelCollector","native_ReliabilityCollector","native_SecurityCollector","native_PowerCollector","native_ThermalCollector","native_LhmClient","native_HardwareBoardCollector","native_FilesystemCollector","native_RegistryCollector","native_AudioCollector","native_GpuDisplayCollector","native_ReferenceSeeder","native_SnapshotPoller","native_SnapshotConsumer","native_CrashHandling","native_EntityTracker","native_CorrelationEngine","native_StateStore","native_WindowsEventLogCollector")
foreach ($name in $extraObjFiles) {
  $linkArgsStr += " `"$outputDir\$name.obj`""
}
# Add all ui/render .obj files (compiled by for /r in bat)
Get-ChildItem -Path (Join-Path $appSourceRoot "ui\render") -Filter "*.cpp" -Recurse | ForEach-Object {
  $linkArgsStr += " `"$outputDir\native_$($_.BaseName).obj`""
}

# Build collector subdirectory /I flags for recursive compilation
$collectorSubInc = ""
$collectorSubDirs = Get-ChildItem -Path (Join-Path $projectRoot "src\core\collectors") -Directory
foreach ($sd in $collectorSubDirs) {
  $collectorSubInc += " /I`"$($sd.FullName)`""
}

$coreCppOnDisk = @(Get-ChildItem -Path (Join-Path $projectRoot "src\core") -Filter "*.cpp" -Recurse)
if ($coreCppDiscovered -ne $coreCppOnDisk.Count) {
  throw "Discovery mismatch: $coreCppDiscovered of $($coreCppOnDisk.Count) src\core .cpp files selected for build"
}
$testsOnDisk = @(Get-ChildItem -Path (Join-Path $projectRoot "tests\core") -Filter "*Tests.cpp" -Recurse)
if ($testsDiscovered -ne $testsOnDisk.Count) {
  throw "Discovery mismatch: $testsDiscovered of $($testsOnDisk.Count) tests\core *Tests.cpp files selected for build"
}

# --- Build engine: incremental + parallel compilation ---
$units = [System.Collections.Generic.List[object]]::new()

function Add-Unit {
  param([string]$Src, [string]$Obj, [string]$Flags)
  $Flags = "$Flags$script:tpFlags"
  $units.Add([pscustomobject]@{
    Src  = $Src
    Obj  = $Obj
    Flags = $Flags
    Args = "$Flags /c `"$Src`" /Fo:`"$Obj`" /showIncludes"
    Exe  = "cl.exe"
    Fp   = $null
    TrackDeps = $true
    IsPch = $false
    PchPath = $null
  })
}

function Test-PchDep {
  param($Deps, [string]$Leaf)
  foreach ($d in $Deps) {
    if ([System.IO.Path]::GetFileName($d) -ieq $Leaf) { return $true }
  }
  return $false
}

function Add-Scan {
  param([string]$Dir, [string]$Pattern, [string]$ObjPrefix, [string]$Flags, [bool]$Recurse = $false, [string[]]$ExcludeNames = @())
  $files = if ($Recurse) {
    Get-ChildItem -Path $Dir -Filter $Pattern -File -Recurse
  } else {
    Get-ChildItem -Path $Dir -Filter $Pattern -File
  }
  foreach ($f in $files) {
    if ($ExcludeNames -contains $f.Name) { continue }
    Add-Unit -Src $f.FullName -Obj (Join-Path $outputDir ($ObjPrefix + $f.BaseName + ".obj")) -Flags $Flags
  }
}

$incNative = '/I"' + $appSourceRoot + '"'
$incVk = '/I"' + (Join-Path $appSourceRoot 'renderer_vk') + '"'
$incLogin = '/I"' + (Join-Path $windowsSourceRoot 'login') + '"'
$incSensors = '/I"' + (Join-Path $windowsSourceRoot 'sensors') + '"'
$incProjNative = '/I"' + $supportSourceRoot + '"'
$incTests = '/I"' + $testSourceRoot + '"'

$nativeCommon = "/MT /std:c++20 /O2 /Zm800 /bigobj /EHsc /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX $incNative $incProjNative $incLogin $incSensors /W4"
$nativeWithVk = "/MT /std:c++20 /O2 /Zm800 /bigobj /EHsc /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX $incNative $incProjNative $incVk $incLogin $incSensors /W4"
$nativeSimple = "/MT /std:c++20 /O2 /EHsc /utf-8 $incNative $incProjNative /W4"
$ulSrc = Join-Path $projectRoot "src\core"
$ulTests = Join-Path $projectRoot "tests\core"
$ulInc = "/I`"$ulSrc\events`" /I`"$ulSrc\eventbus`" /I`"$ulSrc\validation`" /I`"$ulSrc\collectors`" /I`"$ulSrc\security`" /I`"$ulSrc\integration`" /I`"$ulSrc\platform`" /I`"$ulSrc\platform\windows`" /I`"$ulSrc`" /I`"$supportSourceRoot\kernel`" $collectorSubInc"
$ulFlags = "/MT /std:c++20 /O2 /EHsc /W4 /DWIN32_LEAN_AND_MEAN /DMONIX_KERNEL_BUILD $ulInc"

# --- Vendored third_party (nlohmann/json, fmt, doctest, stb, spdlog) ---
$thirdPartyDir = Join-Path $root "third_party"
$script:tpFlags = " /I`"$thirdPartyDir`" /I`"$thirdPartyDir\fmt\include`" /D FMT_HEADER_ONLY /D SPDLOG_FMT_EXTERNAL /external:anglebrackets /external:W0 /external:I`"$thirdPartyDir`" /external:I`"$thirdPartyDir\fmt\include`""

$units.Add([pscustomobject]@{ Src = $cpuAsmSource; Obj = $cpuAsmObjOutput; Flags = ""; Args = "/c /Fo `"$cpuAsmObjOutput`" `"$cpuAsmSource`""; Exe = "ml64.exe"; Fp = $null; TrackDeps = $false; IsPch = $false; PchPath = $null })
Add-Unit $hwCSource $hwCObjOutput "/MT /O1 /Zm200 /utf-8 $incSensors /W4"
Add-Unit $source $objOutput "/MT /std:c++20 /O2 /Zm800 /bigobj /EHsc /utf-8 /DUNICODE /D_UNICODE /W4 $incLogin $incSensors $incNative $incVk $incTests"
Add-Unit $settingsRegistrySource $settingsRegistryObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 /W4 $incNative"
Add-Unit $monixAppSource $monixAppObjOutput "/MT /std:c++20 /O2 /Zm800 /bigobj /EHsc /utf-8 /DUNICODE /D_UNICODE $incNative $incLogin $incSensors $incVk /W4"
Add-Unit $cliParserSource $cliParserObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 $incNative /W4"
Add-Unit $pipelineTestsSource $pipelineTestsObjOutput "/MT /std:c++20 /O2 /Zm800 /bigobj /EHsc /utf-8 $incNative /W4"
Add-Unit $runtimeTestsSource $runtimeTestsObjOutput "/MT /std:c++20 /O2 /Zm800 /bigobj /EHsc /utf-8 $incNative $incVk /W4"
$vkScanFlags = "/MT /std:c++20 /O2 /Zm800 /EHsc /utf-8 $incNative $incVk /W4"
Add-Scan $vkSourceDir "*.cpp" "vk_" $vkScanFlags $true
Add-Unit $crashHandlerSource $crashHandlerObjOutput $nativeSimple
Add-Unit $settingDefsSource $settingDefsObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 /W4 $incNative"
Add-Unit $settingPresentationSource $settingPresentationObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 /W4 $incNative"
Add-Unit $settingWriterSource $settingWriterObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 /W4 $incNative"
Add-Unit $settingReaderSource $settingReaderObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 /W4 $incNative"
Add-Unit $textUtilsSource $textUtilsObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 /DWIN32_LEAN_AND_MEAN /W4 $incNative"
Add-Unit $collectorsSource $collectorsObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 /DWIN32_LEAN_AND_MEAN /W4 $incNative"
Add-Unit $kernelDiagSource $kernelDiagObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 /DWIN32_LEAN_AND_MEAN /W4 $incProjNative"
Add-Unit $vulkanRendererSource $vulkanRendererObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 /DUNICODE /D_UNICODE /W4 $incNative"
Add-Unit $rendererVkSource $rendererVkObjOutput "/MT /std:c++20 /O2 /Zm200 /EHsc /utf-8 /DUNICODE /D_UNICODE /W4 $incNative $incVk"
Add-Unit $loginSource $loginObjOutput "/MT /std:c++20 /O2 /Zm200 /EHsc /utf-8 /DUNICODE /D_UNICODE /D MONIX_ARCH_X64 /W4 $incLogin $incSensors"
Add-Unit $monixKernelSource $monixKernelObjOutput "/MT /std:c++20 /O2 /Zm200 /EHsc /utf-8 /DUNICODE /D_UNICODE /D MONIX_ARCH_X64 /W4 $incLogin $incSensors $incNative"
Add-Unit $kernelDisplaySource $kernelDisplayObjOutput "/MT /std:c++20 /O2 /Zm200 /EHsc /utf-8 /DUNICODE /D_UNICODE /W4 $incLogin $incNative $incProjNative"
Add-Unit $bootUpSource $bootUpObjOutput "/MT /std:c++20 /O2 /Zm200 /EHsc /utf-8 /W4 $incLogin"
Add-Unit $bootUpDisplaySource $bootUpDisplayObjOutput "/MT /std:c++20 /O2 /Zm200 /EHsc /utf-8 /DUNICODE /D_UNICODE /W4 $incLogin $incNative $incProjNative"
Add-Unit $gdiPlusLoaderSource $gdiPlusLoaderObjOutput "/MT /std:c++20 /O2 /Zm200 /EHsc /utf-8 /W4 $incLogin"
Add-Unit $glBackendSource $glBackendObjOutput "/MT /std:c++20 /O2 /EHsc /utf-8 $incNative $incVk /W4"

$extraUnits = @(
  @("$appSourceRoot\AppWindowProc.cpp", "native_AppWindowProc", $nativeWithVk),
  @("$appSourceRoot\shader\preset_parser\GlslpPresetParser.cpp", "native_GlslpPresetParser", $nativeWithVk),
  @("$appSourceRoot\telemetry\collectors\network\NetworkCollectors.cpp", "native_NetworkCollectors", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\sys\SchedulerCollector.cpp", "native_SchedulerCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\sys\OsKernelCollector.cpp", "native_OsKernelCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\sys\ReliabilityCollector.cpp", "native_ReliabilityCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\security\SecurityCollector.cpp", "native_SecurityCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\events\WindowsEventLogCollector.cpp", "native_WindowsEventLogCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\power\PowerCollector.cpp", "native_PowerCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\thermal\ThermalCollector.cpp", "native_ThermalCollector", $nativeWithVk),
  @("$appSourceRoot\telemetry\collectors\thermal\LhmClient.cpp", "native_LhmClient", $nativeWithVk),
  @("$appSourceRoot\telemetry\collectors\hw\HardwareBoardCollector.cpp", "native_HardwareBoardCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\fs\FilesystemCollector.cpp", "native_FilesystemCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\fs\RegistryCollector.cpp", "native_RegistryCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\audio\AudioCollector.cpp", "native_AudioCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\collectors\gpu\GpuDisplayCollector.cpp", "native_GpuDisplayCollector", $nativeCommon),
  @("$appSourceRoot\telemetry\snapshot\ReferenceSeeder.cpp", "native_ReferenceSeeder", $nativeCommon),
  @("$appSourceRoot\telemetry\snapshot\SnapshotPoller.cpp", "native_SnapshotPoller", $nativeCommon),
  @("$appSourceRoot\telemetry\snapshot\SnapshotConsumer.cpp", "native_SnapshotConsumer", $nativeCommon),
  @("$appSourceRoot\crash\CrashHandling.cpp", "native_CrashHandling", $nativeSimple),

  @("$appSourceRoot\telemetry\state\EntityTracker.cpp", "native_EntityTracker", $nativeCommon),
  @("$appSourceRoot\telemetry\correlation\CorrelationEngine.cpp", "native_CorrelationEngine", $nativeCommon),
  @("$appSourceRoot\telemetry\state\StateStore.cpp", "native_StateStore", $nativeCommon),
  @("$appSourceRoot\scram\ScramEngine.cpp", "native_ScramEngine", $nativeCommon)
)
foreach ($eu in $extraUnits) {
  Add-Unit $eu[0] (Join-Path $outputDir ($eu[1] + ".obj")) $eu[2]
}
Add-Unit "$appSourceRoot\telemetry\runtime\TelemetryThread.cpp" (Join-Path $outputDir "native_TelemetryThread.obj") "/MT /std:c++20 /O2 /Zm800 /bigobj /EHa /utf-8 /DUNICODE /D_UNICODE /DNOMINMAX $incNative $incLogin $incSensors /W4"

Add-Scan (Join-Path $appSourceRoot "app") "*.cpp" "native_" $nativeCommon $true @("CliParser.cpp")
Add-Scan (Join-Path $appSourceRoot "platform\win32") "*.cpp" "native_" $nativeCommon $true
foreach ($ld in @("logging", "logging\sound", "logging\notify", "logging\history", "logging\export")) {
  Add-Scan (Join-Path $appSourceRoot "$ld") "*.cpp" "native_" $nativeCommon $false
}
Add-Scan (Join-Path $appSourceRoot "ui\render") "*.cpp" "native_" $nativeCommon $true
Add-Scan (Join-Path $appSourceRoot "settings") "*.cpp" "native_" $nativeCommon $true @("SettingDefs.cpp", "SettingPresentation.cpp", "SettingWriter.cpp", "SettingReader.cpp", "SettingsRegistry.cpp")
Add-Scan (Join-Path $appSourceRoot "scram\rules") "*.cpp" "native_" $nativeCommon $true
Add-Scan (Join-Path $appSourceRoot "updater") "*.cpp" "native_" $nativeCommon $true
Add-Scan (Join-Path $appSourceRoot "ui") "*.cpp" "native_" $nativeCommon $false @("ShaderBrowserPanel.cpp")
Add-Scan (Join-Path $appSourceRoot "themes") "*.cpp" "native_" $nativeCommon $true
# Third-party library tests (doctest)
$tpTestsDir = Join-Path $testSourceRoot "thirdparty"
if (Test-Path $tpTestsDir) {
  foreach ($f in (Get-ChildItem -Path $tpTestsDir -Filter "*.cpp" -File)) {
    $linkArgsStr += " `"$outputDir\native_$($f.BaseName).obj`""
  }
  Add-Scan $tpTestsDir "*.cpp" "native_" $nativeCommon $false
}

$coreDirs = @("events", "eventbus", "validation", "collectors", "security", "integration", "platform", "universal")
foreach ($d in $coreDirs) {
  Add-Scan (Join-Path $projectRoot "src\core\$d") "*.cpp" "" $ulFlags $true
}
foreach ($d in @("events", "eventbus", "validation", "universal")) {
  Add-Scan (Join-Path $ulTests $d) "*Tests.cpp" "" $ulFlags $true
}
foreach ($td in (Get-ChildItem -Path (Join-Path $ulTests "collectors") -Directory)) {
  Add-Scan $td.FullName "*Tests.cpp" "" $ulFlags $true
}
Add-Scan (Join-Path $ulTests "collectors") "*Tests.cpp" "" $ulFlags $false
Add-Unit (Join-Path $supportSourceRoot "kernel\KernelSelfTest.cpp") (Join-Path $outputDir "KernelSelfTest.obj") $ulFlags

$depMapPath = Join-Path $outputDir "deps.txt"
$depMap = @{}
if (Test-Path $depMapPath) {
  foreach ($depLine in [System.IO.File]::ReadAllLines($depMapPath)) {
    $bar = $depLine.IndexOf("|")
    if ($bar -lt 1) { continue }
    $depMap[$depLine.Substring(0, $bar)] = $depLine.Substring($bar + 1).Split("|")
  }
}
$pchDir = Join-Path $outputDir "pch"
if (-not (Test-Path $pchDir)) { New-Item -ItemType Directory -Path $pchDir | Out-Null }
$winPchContent = "#ifndef NOMINMAX`r`n#define NOMINMAX`r`n#endif`r`n#include <windows.h>`r`n#include <string>`r`n#include <vector>`r`n#include <memory>`r`n#include <mutex>`r`n#include <atomic>`r`n#include <optional>`r`n#include <functional>`r`n#include <cstdint>`r`n"
$appPchContent = "#include `"MonixApp.hpp`"`r`n"
$pchGroups = @(
  @{ Flags = "$nativeCommon$script:tpFlags"; App = $true },
  @{ Flags = "$nativeWithVk$script:tpFlags"; App = $true },
  @{ Flags = "$nativeCommon$script:tpFlags"; App = $false },
  @{ Flags = "$nativeWithVk$script:tpFlags"; App = $false },
  @{ Flags = "$vkScanFlags$script:tpFlags";  App = $false },
  @{ Flags = "$ulFlags$script:tpFlags";      App = $false }
)
$pchSpecs = [System.Collections.Generic.List[object]]::new()
$specN = 0
$pchForbidWin = @("winsock2.h", "ws2tcpip.h")
foreach ($g in $pchGroups) {
  $specN++
  $key = "p$specN"
  $hPath = Join-Path $pchDir "$key.h"
  $cppPath = Join-Path $pchDir "$key.cpp"
  $pchPath = Join-Path $pchDir "$key.pch"
  $content = if ($g.App) { $appPchContent } else { $winPchContent }
  $cppContent = "#include `"$hPath`"`r`n"
  $pchPairs = [System.Collections.Generic.List[object]]::new()
  $pchPairs.Add(@($hPath, $content))
  $pchPairs.Add(@($cppPath, $cppContent))
  foreach ($pair in $pchPairs) {
    $need = -not (Test-Path $pair[0])
    if (-not $need) { $need = ([System.IO.File]::ReadAllText($pair[0]) -cne $pair[1]) }
    if ($need) { [System.IO.File]::WriteAllText($pair[0], $pair[1], (New-Object Text.UTF8Encoding($false))) }
  }
  $pchSpecs.Add([pscustomobject]@{ Flags = $g.Flags; App = $g.App; H = $hPath; Cpp = $cppPath; Pch = $pchPath; Key = $key })
}
foreach ($spec in $pchSpecs) {
  $builderObj = Join-Path $pchDir "$($spec.Key).obj"
  $units.Add([pscustomobject]@{
    Src  = $spec.Cpp
    Obj  = $builderObj
    Flags = $spec.Flags
    Args = "$($spec.Flags) /Yc`"$($spec.H)`" /Fp`"$($spec.Pch)`" /c `"$($spec.Cpp)`" /Fo:`"$builderObj`" /showIncludes"
    Exe  = "cl.exe"
    Fp   = $null
    TrackDeps = $true
    IsPch = $true
    PchPath = $spec.Pch
  })
  $linkArgsStr += " ""$builderObj"""
}
foreach ($spec in $pchSpecs) {
  $reqLeaf = if ($spec.App) { "MonixApp.hpp" } else { "windows.h" }
  $pchLeaf = [System.IO.Path]::GetFileName($spec.Pch)
  foreach ($u in $units) {
    if ($u.IsPch -or $u.PchPath) { continue }
    if ($u.Flags -cne $spec.Flags) { continue }
    if (-not $depMap.ContainsKey($u.Obj)) { continue }
    $deps = $depMap[$u.Obj]
    if (-not ((Test-PchDep $deps $reqLeaf) -or (Test-PchDep $deps $pchLeaf))) { continue }
    if (-not $spec.App) {
      $skipSpec = $false
      foreach ($b in $pchForbidWin) {
        if (Test-PchDep $deps $b) { $skipSpec = $true; break }
      }
      if ($skipSpec) { continue }
    }
    $u.Flags = $u.Flags + " /Yu`"$($spec.H)`" /FI`"$($spec.H)`" /Fp`"$($spec.Pch)`""
    $u.Args = "$($u.Flags) /c `"$($u.Src)`" /Fo:`"$($u.Obj)`" /showIncludes"
    $u.PchPath = $spec.Pch
  }
}

$unitObjs = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::OrdinalIgnoreCase)
foreach ($u in $units) { [void]$unitObjs.Add($u.Obj) }
$dupObjs = @($units | Group-Object -Property Obj | Where-Object { $_.Count -gt 1 })
if ($dupObjs.Count -gt 0) {
  Write-Host "Warning: $($dupObjs.Count) duplicate obj targets (compiled serially): $($dupObjs.Name -join ', ')"
}
$linkObjs = [regex]::Matches($linkArgsStr, '"([^"]+\.obj)"') | ForEach-Object { $_.Groups[1].Value }
$missingObjs = @($linkObjs | Where-Object { -not $unitObjs.Contains($_) })
if ($missingObjs.Count -gt 0) {
  throw "Build units do not cover link list. Missing compile units for: $($missingObjs -join ', ')"
}
$orphanObjs = @($unitObjs | Where-Object { $linkObjs -notcontains $_ })
if ($orphanObjs.Count -gt 0) {
  throw "Compile units produce objects not referenced by the link list: $($orphanObjs -join ', ')"
}

$sha = [System.Security.Cryptography.SHA1]::Create()
$clCmd = Get-Command cl.exe -ErrorAction Stop
$clMeta = "$($clCmd.Source)|$((Get-Item $clCmd.Source).LastWriteTimeUtc.Ticks)"
$cmdText = $linkArgsStr + "`n" + $vcvarsall + "`n" + $clMeta
$cmdHash = [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($cmdText))).Replace("-", "")
$fpPath = Join-Path $outputDir "incremental.stamp"
$unitFpPath = Join-Path $outputDir "unitfp.txt"
$curFp = $cmdHash
$prevFp = ""
if (Test-Path $fpPath) { $prevFp = (Get-Content $fpPath -Raw).Trim() }
$forceLink = ($prevFp -ne $curFp)
$unitFp = @{}
if (Test-Path $unitFpPath) {
  foreach ($fpLine in [System.IO.File]::ReadAllLines($unitFpPath)) {
    $bar = $fpLine.IndexOf("|")
    if ($bar -lt 1) { continue }
    $unitFp[$fpLine.Substring(0, $bar)] = $fpLine.Substring($bar + 1)
  }
}
foreach ($u in $units) {
  $u.Fp = [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($u.Exe + " " + $u.Args + "`n" + $clMeta))).Replace("-", "")
}
$depPaths = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
foreach ($u in $units) {
  if (-not $u.TrackDeps) { continue }
  if (-not $depMap.ContainsKey($u.Obj)) { continue }
  foreach ($d in $depMap[$u.Obj]) { [void]$depPaths.Add($d) }
}
$depMtimes = @{}
foreach ($d in $depPaths) {
  try { $depMtimes[$d] = (Get-Item -LiteralPath $d -ErrorAction Stop).LastWriteTimeUtc.Ticks } catch { $depMtimes[$d] = -1 }
}
$stale = [System.Collections.Generic.List[object]]::new()
foreach ($u in $units) {
  if ($unitFp[$u.Obj] -ne $u.Fp) { $stale.Add($u); continue }
  $oi = Get-Item -LiteralPath $u.Obj -ErrorAction SilentlyContinue
  if (-not $oi) { $stale.Add($u); continue }
  $si = Get-Item -LiteralPath $u.Src -ErrorAction SilentlyContinue
  if (-not $si) { $stale.Add($u); continue }
  if ($si.LastWriteTimeUtc -gt $oi.LastWriteTimeUtc) { $stale.Add($u); continue }
  if (-not $u.TrackDeps) { continue }
  if (-not $depMap.ContainsKey($u.Obj)) { $stale.Add($u); continue }
  $objTicks = $oi.LastWriteTimeUtc.Ticks
  foreach ($d in $depMap[$u.Obj]) {
    $mt = $depMtimes[$d]
    if ($null -eq $mt -or $mt -lt 0 -or $mt -gt $objTicks) { $stale.Add($u); break }
  }
}
Write-Host "Build plan: $($stale.Count) stale of $($units.Count) units$(if ($stale.Count -eq $units.Count) { ' (full rebuild)' })"

$script:compiledCount = 0
$script:warningCount = 0
$script:newDeps = @{}

function Invoke-UnitPool {
  param([object[]]$List, [int]$MaxJobs)
  $queue = New-Object 'System.Collections.Generic.Queue[object]'
  foreach ($u in $List) { $queue.Enqueue($u) }
  $running = [System.Collections.Generic.List[object]]::new()
  $failed = @()
  $firstFailOutput = $null
  while ($queue.Count -gt 0 -or $running.Count -gt 0) {
    if ($firstFailOutput -ne $null -and $running.Count -eq 0) { break }
    while ($firstFailOutput -eq $null -and $running.Count -lt $MaxJobs -and $queue.Count -gt 0) {
      $u = $queue.Dequeue()
      $psi = New-Object System.Diagnostics.ProcessStartInfo
      $psi.FileName = $u.Exe
      $psi.Arguments = $u.Args
      $psi.WorkingDirectory = $root
      $psi.UseShellExecute = $false
      $psi.RedirectStandardOutput = $true
      $psi.RedirectStandardError = $true
      $psi.CreateNoWindow = $true
      $p = [System.Diagnostics.Process]::Start($psi)
      $running.Add([pscustomobject]@{
        U = $u; P = $p
        SO = $p.StandardOutput.ReadToEndAsync()
        SE = $p.StandardError.ReadToEndAsync()
        W = [System.Diagnostics.Stopwatch]::StartNew()
      })
    }
    for ($i = $running.Count - 1; $i -ge 0; $i--) {
      $r = $running[$i]
      if (-not $r.P.HasExited) { continue }
      $r.W.Stop()
      $out = $r.SO.Result + "`n" + $r.SE.Result
      if ($r.P.ExitCode -ne 0) {
        $failed += $r.U.Src
        if ($firstFailOutput -eq $null) {
          $firstFailOutput = "FAILED: $($r.U.Src)`n$out"
        }
      } else {
        $script:compiledCount++
        $depHits = $null
        if ($r.U.TrackDeps) { $depHits = [System.Collections.Generic.List[string]]::new() }
        foreach ($line in ($out -split "`r?`n")) {
          if ($line -match "(?i)(?:note:\s*including file:|nota:\s*inclu\S*\s+del archivo:|nota:\s*incluyendo archivo:)\s*(.+?)\s*$") {
            if ($null -ne $depHits) { $depHits.Add($Matches[1].Trim()) }
            continue
          }
          if ($line -match "(?i)\b(?:warning|aviso)\s+[A-Za-z]*\d+") {
            $script:warningCount++
            Write-Host "    WARNING $(Split-Path $r.U.Src -Leaf): $($line.Trim())"
          }
        }
        if ($null -ne $depHits) {
          if ($r.U.PchPath) { $depHits.Add($r.U.PchPath) }
          $script:newDeps[$r.U.Obj] = $depHits
        }
        Write-Host ("  [{0,6:N1}s] {1}" -f $r.W.Elapsed.TotalSeconds, (Split-Path $r.U.Src -Leaf))
      }
      $running.RemoveAt($i)
    }
    if ($running.Count -gt 0) { Start-Sleep -Milliseconds 15 }
  }
  if ($failed.Count -gt 0) { Write-Host ($firstFailOutput) }
  return $failed
}

$maxJobs = [Math]::Min([Environment]::ProcessorCount, 14)
if ($env:MONIX_BUILD_JOBS) { $maxJobs = [Math]::Max(1, [int]$env:MONIX_BUILD_JOBS) }

$failedUnits = @()
$pchUnits = @($stale | Where-Object { $_.IsPch })
if ($pchUnits.Count -gt 0) {
  Write-Host "Building $($pchUnits.Count) precompiled headers..."
  $failedUnits += Invoke-UnitPool -List $pchUnits -MaxJobs $pchUnits.Count
  if ($failedUnits.Count -eq 0) {
    foreach ($u in $units) {
      if ($u.IsPch -or -not $u.PchPath) { continue }
      if ($stale.Contains($u)) { continue }
      $pi = Get-Item -LiteralPath $u.PchPath -ErrorAction SilentlyContinue
      $oi = Get-Item -LiteralPath $u.Obj -ErrorAction SilentlyContinue
      if ($null -ne $pi -and $null -ne $oi -and $pi.LastWriteTimeUtc -gt $oi.LastWriteTimeUtc) { $stale.Add($u) }
    }
  }
}
$dups = @($stale | Where-Object { -not $_.IsPch -and $dupObjs.Name -contains $_.Obj })
$regular = @($stale | Where-Object { -not $_.IsPch -and $dupObjs.Name -notcontains $_.Obj })
if ($failedUnits.Count -eq 0 -and $regular.Count -gt 0) {
  Write-Host "Compiling $($regular.Count) units with $maxJobs parallel jobs..."
  $failedUnits += Invoke-UnitPool -List $regular -MaxJobs $maxJobs
}
if ($failedUnits.Count -eq 0 -and $dups.Count -gt 0) {
  Write-Host "Compiling $($dups.Count) duplicate-target units serially..."
  $failedUnits += Invoke-UnitPool -List $dups -MaxJobs 1
}
if ($newDeps.Count -gt 0) {
  foreach ($k in $newDeps.Keys) { $depMap[$k] = $newDeps[$k] }
  $depSb = [System.Text.StringBuilder]::new()
  foreach ($u in $units) {
    if (-not $u.TrackDeps) { continue }
    if (-not $depMap.ContainsKey($u.Obj)) { continue }
    [void]$depSb.Append($u.Obj)
    foreach ($d in $depMap[$u.Obj]) { [void]$depSb.Append("|"); [void]$depSb.Append($d) }
    [void]$depSb.Append("`r`n")
  }
  [System.IO.File]::WriteAllText($depMapPath, $depSb.ToString(), (New-Object Text.UTF8Encoding($false)))
}
if ($failedUnits.Count -gt 0) { throw "Build failed compiling: $($failedUnits -join ', ')" }

$missingBeforeLink = @($linkObjs | Where-Object { -not (Test-Path $_) })
if ($missingBeforeLink.Count -gt 0) {
  throw "Missing objects before link: $($missingBeforeLink -join ', ')"
}
if ($compiledCount -gt 0) {
  $fpSb = [System.Text.StringBuilder]::new()
  foreach ($u in $units) {
    [void]$fpSb.Append($u.Obj)
    [void]$fpSb.Append("|")
    [void]$fpSb.Append($u.Fp)
    [void]$fpSb.Append("`r`n")
  }
  [System.IO.File]::WriteAllText($unitFpPath, $fpSb.ToString(), (New-Object Text.UTF8Encoding($false)))
}

$relinked = $false
$exeStale = $false
if (Test-Path -LiteralPath $output) {
  $exeTimeUtc = (Get-Item -LiteralPath $output).LastWriteTimeUtc
  foreach ($o in $linkObjs) {
    $oInfo = Get-Item -LiteralPath $o -ErrorAction SilentlyContinue
    if ($null -ne $oInfo -and $oInfo.LastWriteTimeUtc -gt $exeTimeUtc) { $exeStale = $true; break }
  }
}
if ($compiledCount -gt 0 -or $forceLink -or -not (Test-Path -LiteralPath $output) -or $exeStale) {
  Write-Host "Linking with static CRT..."
  $linkExe = (Get-Command link.exe -ErrorAction Stop).Source
  $linkRsp = Join-Path $outputDir "link.rsp"
  [System.IO.File]::WriteAllText($linkRsp, $linkArgsStr, (New-Object Text.UTF8Encoding($false)))
  $linkPsi = New-Object System.Diagnostics.ProcessStartInfo
  $linkPsi.FileName = $linkExe
  $linkPsi.Arguments = "@`"$linkRsp`""
  $linkPsi.WorkingDirectory = $root
  $linkPsi.UseShellExecute = $false
  $linkPsi.RedirectStandardOutput = $true
  $linkPsi.RedirectStandardError = $true
  $linkPsi.CreateNoWindow = $true
  $linkP = [System.Diagnostics.Process]::Start($linkPsi)
  $linkOut = $linkP.StandardOutput.ReadToEnd() + "`n" + $linkP.StandardError.ReadToEnd()
  $linkP.WaitForExit()
  if ($linkP.ExitCode -ne 0) {
    Write-Host $linkOut
    throw "Link failed with exit code $($linkP.ExitCode)"
  }
  foreach ($line in ($linkOut -split "`r?`n")) {
    if ($line -match "(?i)\b(?:warning|aviso)\s+[A-Za-z]*\d+") {
      $script:warningCount++
      Write-Host "    WARNING $($line.Trim())"
    }
  }
  $relinked = $true
}

[System.IO.File]::WriteAllText($fpPath, $curFp, (New-Object Text.UTF8Encoding($false)))
if ($compiledCount -eq 0 -and -not $relinked) {
  Write-Host "Build succeeded (up to date, $($units.Count) units verified, $warningCount warnings)"
} else {
  Write-Host "Build succeeded ($compiledCount units compiled, $warningCount warnings)"
}

# --- Apply icon ---
$iconStamped = $false
if ($relinked) {
  if (Test-Path $rcedit) {
    Write-Host "Applying embedded icon with rcedit..."
    & $rcedit $output --set-icon $icoFile
    if ($LASTEXITCODE -ne 0) {
      Write-Host "Warning: rcedit failed to stamp ico.ico into the executable"
    } else {
      $iconStamped = $true
    }
  } else {
    Write-Host "Warning: rcedit not found, skipping post-build icon stamping"
  }
}

# --- Copy fonts to build directory ---
$fontsSrcDir = Join-Path $root "fonts"
$fontsDstDir = Join-Path $outputDir "fonts"
if (Test-Path $fontsSrcDir) {
  New-Item -ItemType Directory -Force $fontsDstDir | Out-Null
  $sourceFontFiles = @(Get-ChildItem -Path $fontsSrcDir -Filter "*.ttf" -File)
  $sourceFontNames = @($sourceFontFiles | ForEach-Object { $_.Name })
  foreach ($staleFont in (Get-ChildItem -Path $fontsDstDir -Filter "*.ttf" -File -ErrorAction SilentlyContinue)) {
    if ($staleFont.Name -notin $sourceFontNames) {
      Remove-Item -LiteralPath $staleFont.FullName -Force
      Write-Host "Removed obsolete build font: $($staleFont.Name)"
    }
  }
  $fontsCopied = $false
  foreach ($fontFile in $sourceFontFiles) {
    $fontDst = Join-Path $fontsDstDir $fontFile.Name
    if ((-not (Test-Path $fontDst)) -or ($fontFile.LastWriteTimeUtc -gt (Get-Item $fontDst).LastWriteTimeUtc)) {
      Copy-Item $fontFile.FullName $fontDst -Force
      $fontsCopied = $true
    }
  }
  if ($fontsCopied) { Write-Host "Copied fonts to $fontsDstDir" }
}

# --- Build hardware temperature helper (Monix.Hw.exe) ---
$cscPath = Join-Path $env:WINDIR "Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$libsDir = Join-Path $root "libs"
$lhmDeps = @(
  @{ Id = "librehardwaremonitorlib"; Ver = "0.9.6"; From = "runtimes\win-x64\lib\net472"; Out = "LibreHardwareMonitorLib.dll" },
  @{ Id = "hidsharp"; Ver = "2.6.4"; From = "lib\netstandard2.0"; Out = "HidSharp.dll" },
  @{ Id = "diskinfotoolkit"; Ver = "1.1.2"; From = "lib\net472"; Out = "DiskInfoToolkit.dll" },
  @{ Id = "ramspdtoolkit-ndd"; Ver = "1.4.2"; From = "lib\net472"; Out = "RAMSPDToolkit-NDD.dll" },
  @{ Id = "blacksharp.core"; Ver = "1.0.7"; From = "lib\net472"; Out = "BlackSharp.Core.dll" },
  @{ Id = "system.memory"; Ver = "4.6.3"; From = "lib\netstandard2.0"; Out = "System.Memory.dll" },
  @{ Id = "system.buffers"; Ver = "4.6.1"; From = "lib\net462"; Out = "System.Buffers.dll" },
  @{ Id = "system.numerics.vectors"; Ver = "4.6.1"; From = "lib\net462"; Out = "System.Numerics.Vectors.dll" },
  @{ Id = "system.runtime.compilerservices.unsafe"; Ver = "6.1.2"; From = "lib\net462"; Out = "System.Runtime.CompilerServices.Unsafe.dll" }
)
New-Item -ItemType Directory -Force $libsDir | Out-Null
foreach ($dep in $lhmDeps) {
  $dest = Join-Path $libsDir $dep.Out
  if (Test-Path $dest) { continue }
  $zipPath = Join-Path $env:TEMP ("monix_" + $dep.Id + ".zip")
  $extractDir = Join-Path $env:TEMP ("monix_" + $dep.Id + "_x")
  try {
    $url = "https://api.nuget.org/v3-flatcontainer/" + $dep.Id + "/" + $dep.Ver + "/" + $dep.Id + "." + $dep.Ver + ".nupkg"
    Invoke-WebRequest -Uri $url -OutFile $zipPath -UseBasicParsing -TimeoutSec 60
    if (Test-Path $extractDir) { Remove-Item $extractDir -Recurse -Force }
    Expand-Archive -Path $zipPath -DestinationPath $extractDir -Force
    $src = Join-Path $extractDir ($dep.From + "\" + $dep.Out)
    if (-not (Test-Path $src)) { throw "not found in package: $($dep.From)\$($dep.Out)" }
    Copy-Item $src $dest -Force
    Write-Host "Fetched $($dep.Id) $($dep.Ver)"
  } catch {
    Write-Host "Warning: could not fetch $($dep.Id) $($dep.Ver): $($_.Exception.Message)"
  } finally {
    if (Test-Path $extractDir) { Remove-Item $extractDir -Recurse -Force -ErrorAction SilentlyContinue }
    if (Test-Path $zipPath) { Remove-Item $zipPath -Force -ErrorAction SilentlyContinue }
  }
}
$lhmDllPath = Join-Path $libsDir "LibreHardwareMonitorLib.dll"
$helperExe = Join-Path $outputDir "Monix.Hw.exe"
$hwMonitorSrc = Join-Path $windowsSourceRoot "hardware\HwMonitor.cs"
$hwNeedsBuild = -not (Test-Path $helperExe)
if (-not $hwNeedsBuild) {
  $helperTime = (Get-Item $helperExe).LastWriteTimeUtc
  if ((Test-Path $hwMonitorSrc) -and ((Get-Item $hwMonitorSrc).LastWriteTimeUtc -gt $helperTime)) { $hwNeedsBuild = $true }
  if ((Test-Path $lhmDllPath) -and ((Get-Item $lhmDllPath).LastWriteTimeUtc -gt $helperTime)) { $hwNeedsBuild = $true }
}
if ($hwNeedsBuild -and (Test-Path $cscPath) -and (Test-Path $lhmDllPath)) {
  & $cscPath /nologo /optimize+ /target:exe /out:"$helperExe" /r:"$lhmDllPath" (Join-Path $windowsSourceRoot "hardware\HwMonitor.cs")
  if ($LASTEXITCODE -eq 0) {
    Copy-Item (Join-Path $root "helper\Monix.Hw.exe.config") $outputDir -Force
    foreach ($dep in $lhmDeps) {
      $d = Join-Path $libsDir $dep.Out
      if (Test-Path $d) { Copy-Item $d $outputDir -Force }
    }
    Write-Host "Built Monix.Hw.exe (hardware temperature helper)"
  } else {
    Write-Host "Warning: Monix.Hw.exe compile failed; temperatures will use WMI fallback"
  }
} else {
  if (-not (Test-Path $cscPath) -or -not (Test-Path $lhmDllPath)) {
    Write-Host "Warning: csc.exe or LibreHardwareMonitorLib.dll missing; hardware helper skipped (WMI fallback)"
  }
}

Write-Host "Built $output ($([math]::Round((Get-Item $output).Length / 1024))KB)"
if ($iconStamped) {
  Write-Host "Icon embedded successfully"
}
