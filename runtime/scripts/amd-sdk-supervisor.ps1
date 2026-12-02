$ErrorActionPreference = 'Continue'
$SampleExe = 'C:\Program Files\AMD\RyzenMasterMonitoringSDK\RyzenMasterMonitoringSampleApp\bin-prebuilt\AMDRyzenMasterMonitoringSampleApp.exe'
$OutputDirectory = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\build\wpf\telemetry\amd'))
$StatusLog = Join-Path $OutputDirectory 'amd-sdk-supervisor.log'
$SampleWindow = [TimeSpan]::FromMinutes(720)
$StartupTimeout = [TimeSpan]::FromSeconds(60)
$MaximumStall = [TimeSpan]::FromSeconds(30)
$Retention = [TimeSpan]::FromDays(7)
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null

function Write-Status([string]$Message) {
    try {
        Add-Content -LiteralPath $StatusLog -Encoding UTF8 -Value ("{0:o} {1}" -f [DateTimeOffset]::Now, $Message)
    } catch {}
}

function Stop-OrphanedSdkSamples {
    try {
        $samples = @(Get-CimInstance Win32_Process -Filter "Name='AMDRyzenMasterMonitoringSampleApp.exe'" -ErrorAction Stop)
        foreach ($sample in $samples) {
            if ($sample.ProcessId -eq $PID) {
                continue
            }

            $parent = Get-CimInstance Win32_Process -Filter "ProcessId=$($sample.ParentProcessId)" -ErrorAction SilentlyContinue
            $orphaned = $null -eq $parent

            if ($null -ne $parent) {
                try {
                    $sampleStartUtc = ([DateTime]$sample.CreationDate).ToUniversalTime()
                    $parentStartUtc = ([DateTime]$parent.CreationDate).ToUniversalTime()
                    $orphaned = $parentStartUtc -gt $sampleStartUtc
                } catch {
                    $orphaned = $false
                }
            }

            if ($orphaned) {
                try {
                    Stop-Process -Id ([int]$sample.ProcessId) -Force -ErrorAction Stop
                    Write-Status "Stopped orphaned AMD SDK sample PID=$($sample.ProcessId); former parent PID=$($sample.ParentProcessId)."
                } catch {
                    Write-Status "WARNING: could not stop orphaned AMD SDK sample PID=$($sample.ProcessId): $($_.Exception.Message)"
                }
            }
        }
    } catch {
        Write-Status "WARNING: could not inspect AMD SDK sample process tree: $($_.Exception.Message)"
    }
}

function Remove-ExpiredCaptureFiles {
    $cutoffUtc = [DateTime]::UtcNow.Subtract($Retention)
    foreach ($pattern in @(
        'RMSDK_Parameter_log_MonixCPU_*.csv',
        'sdk-*.stdout.log',
        'sdk-*.stderr.log'
    )) {
        try {
            Get-ChildItem -LiteralPath $OutputDirectory -Filter $pattern -File -ErrorAction SilentlyContinue |
                Where-Object { $_.LastWriteTimeUtc -lt $cutoffUtc } |
                Remove-Item -Force -ErrorAction SilentlyContinue
        } catch {
            Write-Status "WARNING: capture-file retention failed for pattern ${pattern}: $($_.Exception.Message)"
        }
    }
}

if (-not (Test-Path -LiteralPath $SampleExe -PathType Leaf)) {
    Write-Status "ERROR: AMD SDK sample not found: $SampleExe"
    exit 20
}

Write-Status "AMD Ryzen Master SDK CSV supervisor started; sampling interval=1s; sample window=$($SampleWindow.TotalMinutes)m."
while ($true) {
    Stop-OrphanedSdkSamples
    Remove-ExpiredCaptureFiles

    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $stdout = Join-Path $OutputDirectory "sdk-$stamp.stdout.log"
    $stderr = Join-Path $OutputDirectory "sdk-$stamp.stderr.log"
    $process = $null

    try {
        $process = Start-Process -FilePath $SampleExe -ArgumentList "-L $([int]$SampleWindow.TotalMinutes) 1 MonixCPU" -WorkingDirectory $OutputDirectory -WindowStyle Hidden -PassThru -RedirectStandardOutput $stdout -RedirectStandardError $stderr
        $processStartUtc = $process.StartTime.ToUniversalTime()
        Write-Status "Started official AMD SDK CSV logger PID=$($process.Id); process start UTC=$($processStartUtc.ToString('O'))."

        $lastProgressUtc = $processStartUtc
        $lastFileWriteUtc = [DateTime]::MinValue
        $startupDeadlineUtc = $processStartUtc.Add($StartupTimeout)
        $activeCsv = $null
        $stalled = $false
        $startupFailed = $false

        while ($true) {
            Start-Sleep -Seconds 2
            $process.Refresh()
            if ($process.HasExited) { break }

            if ($null -eq $activeCsv) {
                # Only accept a CSV created by this exact process invocation.
                # A stale CSV from yesterday must not reset the watchdog timer.
                $minimumCreationTimeUtc = $processStartUtc.AddSeconds(-5)
                foreach ($candidatePath in [IO.Directory]::EnumerateFiles($OutputDirectory, 'RMSDK_Parameter_log_MonixCPU_*.csv', [IO.SearchOption]::TopDirectoryOnly)) {
                    try {
                        $candidate = [IO.FileInfo]::new($candidatePath)
                        $candidate.Refresh()
                        if (-not $candidate.Exists -or $candidate.CreationTimeUtc -lt $minimumCreationTimeUtc) {
                            continue
                        }

                        if ($null -eq $activeCsv -or $candidate.LastWriteTimeUtc -gt $activeCsv.LastWriteTimeUtc) {
                            $activeCsv = $candidate
                        }
                    } catch [IO.IOException] {
                    } catch [UnauthorizedAccessException] {
                    }
                }

                if ($null -ne $activeCsv) {
                    $lastFileWriteUtc = $activeCsv.LastWriteTimeUtc
                    $lastProgressUtc = [DateTime]::UtcNow
                    Write-Status "Attached watchdog to current-run CSV $($activeCsv.Name)."
                } elseif ([DateTime]::UtcNow -gt $startupDeadlineUtc) {
                    Write-Status "ERROR: AMD SDK did not create a new CSV within $([int]$StartupTimeout.TotalSeconds)s; restarting sample PID=$($process.Id)."
                    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
                    $startupFailed = $true
                    break
                }

                continue
            }

            try {
                $activeCsv.Refresh()
                if ($activeCsv.Exists -and $activeCsv.LastWriteTimeUtc -gt $lastFileWriteUtc) {
                    $lastFileWriteUtc = $activeCsv.LastWriteTimeUtc
                    $lastProgressUtc = [DateTime]::UtcNow
                }
            } catch [IO.IOException] {
            } catch [UnauthorizedAccessException] {
            }

            if ([DateTime]::UtcNow - $lastProgressUtc -gt $MaximumStall) {
                Write-Status "ERROR: AMD SDK CSV has not advanced for $([int]$MaximumStall.TotalSeconds)s; restarting sample PID=$($process.Id); file=$($activeCsv.FullName)."
                Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
                $stalled = $true
                break
            }
        }

        $process.Refresh()
        if ($process.HasExited) {
            try { $process.WaitForExit() } catch {}
            Write-Status "AMD SDK CSV logger exited with code $($process.ExitCode)."
            if (Test-Path -LiteralPath $stderr -PathType Leaf) {
                $errorText = [IO.File]::ReadAllText($stderr)
                if (-not [string]::IsNullOrWhiteSpace($errorText)) {
                    Write-Status "AMD SDK stderr: $($errorText.Trim())"
                }
            }
        } elseif ($stalled -or $startupFailed) {
            Write-Status "AMD SDK CSV logger restart requested after an unhealthy sample session."
        }
    } catch {
        Write-Status "ERROR: $($_.Exception.GetType().Name): $($_.Exception.Message)"
        if ($null -ne $process) {
            try {
                $process.Refresh()
                if (-not $process.HasExited) {
                    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
                }
            } catch {}
        }
    }

    Start-Sleep -Seconds 5
}
