$ErrorActionPreference = 'Continue'
$SampleExe = 'C:\Program Files\AMD\RyzenMasterMonitoringSDK\RyzenMasterMonitoringSampleApp\bin-prebuilt\AMDRyzenMasterMonitoringSampleApp.exe'
$OutputDirectory = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\build\wpf\telemetry\amd'))
$StatusLog = Join-Path $OutputDirectory 'amd-sdk-supervisor.log'
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null

function Write-Status([string]$Message) {
    try {
        Add-Content -LiteralPath $StatusLog -Encoding UTF8 -Value ("{0:o} {1}" -f [DateTimeOffset]::Now, $Message)
    } catch {}
}

if (-not (Test-Path -LiteralPath $SampleExe -PathType Leaf)) {
    Write-Status "ERROR: AMD SDK sample not found: $SampleExe"
    exit 20
}

Write-Status "AMD Ryzen Master SDK CSV supervisor started; sampling interval=1s; sample window=720m."
while ($true) {
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $stdout = Join-Path $OutputDirectory "sdk-$stamp.stdout.log"
    $stderr = Join-Path $OutputDirectory "sdk-$stamp.stderr.log"
    $process = $null
    try {
        Get-ChildItem -LiteralPath $OutputDirectory -Filter 'RMSDK_Parameter_log_MonixCPU_*.csv' -File -ErrorAction SilentlyContinue |
            Where-Object { $_.LastWriteTimeUtc -lt [DateTime]::UtcNow.AddDays(-7) } |
            Remove-Item -Force -ErrorAction SilentlyContinue

        $process = Start-Process -FilePath $SampleExe -ArgumentList '-L 720 1 MonixCPU' -WorkingDirectory $OutputDirectory -WindowStyle Hidden -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
        Write-Status "Started official AMD SDK CSV logger PID=$($process.Id)."
        $lastProgress = [DateTime]::UtcNow
        $lastFileWrite = [DateTime]::MinValue
        $startupDeadline = [DateTime]::UtcNow.AddSeconds(60)
        $stalled = $false

        while ($true) {
            Start-Sleep -Seconds 2
            $process.Refresh()
            if ($process.HasExited) { break }

            $latest = Get-ChildItem -LiteralPath $OutputDirectory -Filter 'RMSDK_Parameter_log_MonixCPU_*.csv' -File -ErrorAction SilentlyContinue |
                Sort-Object LastWriteTimeUtc -Descending |
                Select-Object -First 1

            if ($latest -and $latest.LastWriteTimeUtc -gt $lastFileWrite) {
                $lastFileWrite = $latest.LastWriteTimeUtc
                $lastProgress = [DateTime]::UtcNow
            }

            if ([DateTime]::UtcNow -gt $startupDeadline -and [DateTime]::UtcNow - $lastProgress -gt [TimeSpan]::FromSeconds(30)) {
                Write-Status "ERROR: AMD SDK CSV has not advanced for 30 seconds; restarting sample PID=$($process.Id)."
                Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
                $stalled = $true
                break
            }
        }

        $process.Refresh()
        if ($process.HasExited) {
            Write-Status "AMD SDK CSV logger exited with code $($process.ExitCode)."
        } elseif ($stalled) {
            Write-Status "AMD SDK CSV logger restarted after stale output."
        }
    } catch {
        Write-Status "ERROR: $($_.Exception.GetType().Name): $($_.Exception.Message)"
        if ($process -and -not $process.HasExited) {
            Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
        }
    }

    Start-Sleep -Seconds 5
}
