$ErrorActionPreference = 'Stop'
$SampleExe = 'C:\Program Files\AMD\RyzenMasterMonitoringSDK\RyzenMasterMonitoringSampleApp\bin-prebuilt\AMDRyzenMasterMonitoringSampleApp.exe'
$OutputDirectory = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\build\wpf\telemetry\amd'))
$LiveFile = Join-Path $OutputDirectory 'amd-cpu-live.json'
$StatusLog = Join-Path $OutputDirectory 'amd-sdk-supervisor.log'
$StopFile = Join-Path $OutputDirectory 'stop-amd-sdk-supervisor'
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null

function Write-Status([string]$Message) {
    try { Add-Content -LiteralPath $StatusLog -Encoding UTF8 -Value ("{0:o} {1}" -f [DateTimeOffset]::Now, $Message) } catch {}
}

function Get-SdkNumber([string]$Text, [string]$Pattern) {
    $match = [regex]::Match($Text, $Pattern, [Text.RegularExpressions.RegexOptions]::IgnoreCase -bor [Text.RegularExpressions.RegexOptions]::Multiline)
    if (-not $match.Success) { return $null }
    $value = 0.0
    if ([double]::TryParse($match.Groups[1].Value, [Globalization.NumberStyles]::Float, [Globalization.CultureInfo]::InvariantCulture, [ref]$value) -and -not [double]::IsNaN($value) -and -not [double]::IsInfinity($value) -and $value -ge 0) {
        return $value
    }
    return $null
}

function Get-Parameter([string]$Text, [string]$Label, [string]$Unit) {
    $labelPattern = [regex]::Escape($Label)
    $unitPattern = [regex]::Escape($Unit)
    $pattern = "(?m)^\s*GetCPUParameters\s+.*?$labelPattern\s*:\s*(-?\d+(?:\.\d+)?)\s+$unitPattern\s*$"
    return Get-SdkNumber $Text $pattern
}

if (-not (Test-Path -LiteralPath $SampleExe -PathType Leaf)) {
    Write-Status "ERROR: AMD SDK sample not found: $SampleExe"
    exit 20
}

Remove-Item -LiteralPath $StopFile -Force -ErrorAction SilentlyContinue
Write-Status 'AMD Ryzen Master SDK direct sampler started; official SDK sample; minimum interval=1s.'
$lastStatusUtc = [DateTimeOffset]::MinValue
$sampleCount = 0

while (-not (Test-Path -LiteralPath $StopFile)) {
    $cycleStarted = [DateTimeOffset]::UtcNow
    try {
        $text = (& $SampleExe 2>&1 | Out-String -Width 4096)
        $exitCode = $LASTEXITCODE
        if ($exitCode -ne 0) {
            $diagnostic = $text
            if ($diagnostic.Length -gt 1200) { $diagnostic = $diagnostic.Substring(0, 1200) }
            throw "AMD SDK sample exit code $exitCode. $diagnostic"
        }

        $temperature = Get-SdkNumber $text '(?m)^\s*GetCurrentTemperature\s+.*?(-?\d+(?:\.\d+)?)\s+Celsius\s*$'
        $peakSpeed = Get-SdkNumber $text '(?m)^\s*GetPeakSpeed\s+.*?(-?\d+(?:\.\d+)?)\s+MHz\s*$'
        $peakVoltage = Get-SdkNumber $text '(?m)^\s*GetPeakCore\(s\)Voltage\s+.*?(-?\d+(?:\.\d+)?)\s+V\s*$'
        $averageVoltage = Get-SdkNumber $text '(?m)^\s*GetAverageCoreVoltage\s+.*?(-?\d+(?:\.\d+)?)\s+V\s*$'
        $socVoltage = Get-SdkNumber $text '(?m)^\s*GetVDDCR_SOC\s+.*?(-?\d+(?:\.\d+)?)\s+V\s*$'
        $fabricClock = Get-Parameter $text 'Fabric Clock Frequency' 'MHz'
        $fmax = Get-Parameter $text 'Fmax(CPU Clock) frequency' 'MHz'
        $pptLimit = Get-Parameter $text 'PPT Current Limit' 'W'
        $pptCurrent = Get-Parameter $text 'PPT Current Value' 'W'
        $edcLimit = Get-Parameter $text 'EDC(VDD) Current Limit' 'A'
        $edcCurrent = Get-Parameter $text 'EDC(VDD) Current Value' 'A'
        $tdcLimit = Get-Parameter $text 'TDC(VDD) Current Limit' 'A'
        $tdcCurrent = Get-Parameter $text 'TDC(VDD) Current Value' 'A'
        $vddPower = Get-Parameter $text 'VDDCR(VDD) Power' 'W'
        $socPower = Get-Parameter $text 'VDDCR(SOC) Power' 'W'
        $chtcLimit = Get-Parameter $text 'cHTC Limit' 'Celsius'
        $memoryVddio = Get-SdkNumber $text '(?m)^\s*GetMemVDDIO\s+.*?(\d+(?:\.\d+)?)\s+mV\s*$'
        $memoryClock = Get-SdkNumber $text '(?m)^\s*GetCurrentMemClock\s+.*?(\d+(?:\.\d+)?)\s+MHz\s*$'

        $corePattern = '(?m)^\s*(\d+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s*$'
        $coreMatches = [regex]::Matches($text, $corePattern)
        $cores = @(
            foreach ($match in $coreMatches) {
                [ordered]@{
                    Index = [int]$match.Groups[1].Value
                    CurrentFrequencyMHz = [double]::Parse($match.Groups[2].Value, [Globalization.CultureInfo]::InvariantCulture)
                    EffectiveFrequencyMHz = [double]::Parse($match.Groups[3].Value, [Globalization.CultureInfo]::InvariantCulture)
                    C0ResidencyPercent = [double]::Parse($match.Groups[4].Value, [Globalization.CultureInfo]::InvariantCulture)
                    TemperatureC = [double]::Parse($match.Groups[5].Value, [Globalization.CultureInfo]::InvariantCulture)
                }
            }
        )

        if ($null -eq $temperature -or $temperature -le 0 -or $temperature -gt 125 -or $cores.Count -lt 1 -or $cores.Count -gt 64) {
            throw "AMD sample did not return valid package temperature/core rows (temp=$temperature, cores=$($cores.Count))."
        }

        $modeMatch = [regex]::Match($text, '(?m)^\s*GetCurrentOCMode\s+.*?\s(Manual Mode|PBO Mode|Auto Overclocking Mode|ECO Mode|Default_IRM Mode|Default Mode)\.', [Text.RegularExpressions.RegexOptions]::IgnoreCase)
        $mode = if ($modeMatch.Success) { $modeMatch.Groups[1].Value } else { 'N/D' }
        $timestamp = [DateTimeOffset]::Now
        $snapshot = [ordered]@{
            Timestamp = $timestamp.ToString('o')
            PackageTemperatureC = $temperature
            PptLimitWatts = $pptLimit
            PptCurrentWatts = $pptCurrent
            EdcLimitAmps = $edcLimit
            EdcCurrentAmps = $edcCurrent
            TdcLimitAmps = $tdcLimit
            TdcCurrentAmps = $tdcCurrent
            VddPowerWatts = $vddPower
            SocPowerWatts = $socPower
            FmaxMHz = $fmax
            PeakSpeedMHz = $peakSpeed
            PeakCoreVoltageV = $peakVoltage
            AverageCoreVoltageV = $averageVoltage
            SocVoltageV = $socVoltage
            FabricClockMHz = $fabricClock
            ChtcLimitC = $chtcLimit
            OperatingMode = $mode
            Cores = $cores
            FilePath = $SampleExe
            AgeSeconds = 0
            MemoryClockMHz = $memoryClock
            MemoryVddioMillivolts = $memoryVddio
        }

        $json = ConvertTo-Json -InputObject $snapshot -Depth 6 -Compress
        $temporary = "$LiveFile.tmp"
        [IO.File]::WriteAllText($temporary, $json, [Text.UTF8Encoding]::new($false))
        # The live JSON is read with FileShare.Delete by Monix. Remove the old
        # snapshot and move the fully-written temporary file into place; never
        # let the reader observe a partially-written JSON document.
        if (Test-Path -LiteralPath $LiveFile) {
            Remove-Item -LiteralPath $LiveFile -Force -ErrorAction SilentlyContinue
        }
        Move-Item -LiteralPath $temporary -Destination $LiveFile -Force

        $sampleCount++
        if ([DateTimeOffset]::UtcNow - $lastStatusUtc -ge [TimeSpan]::FromSeconds(15)) {
            Write-Status "ONLINE: sample=$sampleCount CPU=$('{0:0.0}' -f $temperature)C peak=$('{0:0}' -f $peakSpeed)MHz PPT=$('{0:0.0}' -f $pptCurrent)W cores=$($cores.Count)."
            $lastStatusUtc = [DateTimeOffset]::UtcNow
        }
    }
    catch {
        $line = $_.InvocationInfo.ScriptLineNumber
        $command = $_.InvocationInfo.Line
        $stack = $_.ScriptStackTrace
        Write-Status "ERROR: $($_.GetType().Name) line=$line command=$command detail=$($_.Exception.Message) stack=$stack"
    }

    $elapsedMilliseconds = ([DateTimeOffset]::UtcNow - $cycleStarted).TotalMilliseconds
    $delay = [Math]::Max(0, [int](1000 - $elapsedMilliseconds))
    if ($delay -gt 0) { Start-Sleep -Milliseconds $delay }
}
Write-Status "AMD Ryzen Master SDK direct sampler stopped. Samples=$sampleCount."
