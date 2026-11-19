[CmdletBinding()]
param(
  [ValidateSet('Quick','Full','Extended','Hardware','Release')]
  [string]$Level = 'Quick',
  [ValidateRange(1,20)]
  [int]$Repeat = 1,
  [ValidateSet('All','Core','Legacy','Vulkan','Hardware')]
  [string[]]$Category = @('All'),
  [switch]$NoBuild,
  [string]$Executable,
  [string]$ReportRoot
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
trap {
  Write-Output ('QA_FATAL=' + $_.Exception.GetType().FullName + ': ' + $_.Exception.Message)
  Write-Output ('QA_POSITION=' + $_.InvocationInfo.PositionMessage)
  Write-Output ('QA_STACK=' + $_.ScriptStackTrace)
  exit 1
}

$repoRoot = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$buildScript = Join-Path $repoRoot 'runtime\build.ps1'
if (-not $Executable) { $Executable = Join-Path $repoRoot 'runtime\build\Monix.exe' }
if (-not $ReportRoot) { $ReportRoot = Join-Path $repoRoot 'runtime\qa\reports' }

$runId = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$runDirectory = Join-Path $ReportRoot $runId
$null = New-Item -ItemType Directory -Force -Path $runDirectory

$script:Records = New-Object 'System.Collections.Generic.List[object]'
$script:ProcessRuns = New-Object 'System.Collections.Generic.List[object]'
$script:RunStart = [DateTimeOffset]::Now

function Add-QARecord {
  param(
    [string]$Id,
    [string]$Name,
    [string]$CategoryName,
    [ValidateSet('PASS','FAIL','SKIPPED','BLOCKED','ERROR')]
    [string]$Status,
    [double]$DurationMs = 0,
    [string]$Detail = '',
    [string]$Source = '',
    [int]$Iteration = 1
  )
  $script:Records.Add([pscustomobject][ordered]@{
    id = $Id
    name = $Name
    category = $CategoryName
    status = $Status
    durationMs = [Math]::Round($DurationMs, 3)
    detail = $Detail
    source = $Source
    iteration = $Iteration
  }) | Out-Null
}

function Invoke-QAProcess {
  param(
    [string]$FilePath,
    [string]$Arguments,
    [string]$WorkingDirectory,
    [string]$StdOutPath,
    [string]$StdErrPath
  )
  $psi = New-Object System.Diagnostics.ProcessStartInfo
  $psi.FileName = $FilePath
  $psi.Arguments = $Arguments
  $psi.WorkingDirectory = $WorkingDirectory
  $psi.UseShellExecute = $false
  $psi.CreateNoWindow = $true
  $psi.RedirectStandardOutput = $true
  $psi.RedirectStandardError = $true

  $process = New-Object System.Diagnostics.Process
  $process.StartInfo = $psi
  $watch = [System.Diagnostics.Stopwatch]::StartNew()
  if (-not $process.Start()) { throw "Could not start process: $FilePath $Arguments" }
  $stdoutTask = $process.StandardOutput.ReadToEndAsync()
  $stderrTask = $process.StandardError.ReadToEndAsync()

  # Sample this child process while it is alive. PeakWorkingSet64 returned zero
  # after exit on this host, so post-exit zero is not treated as a measurement.
  $peakWorkingSet = 0L
  $workingSetSampleCount = 0
  $workingSetSampleIntervalMs = 50
  $resourceMetricsError = $null
  while (-not $process.WaitForExit($workingSetSampleIntervalMs)) {
    try {
      $process.Refresh()
      $sampleBytes = [long]$process.WorkingSet64
      if ($sampleBytes -gt $peakWorkingSet) {
        $peakWorkingSet = $sampleBytes
      }
      $workingSetSampleCount++
    } catch {
      if (-not $resourceMetricsError) {
        $resourceMetricsError = $_.Exception.Message
      }
    }
  }
  $process.WaitForExit()
  $watch.Stop()

  $stdout = $stdoutTask.Result
  $stderr = $stderrTask.Result
  [System.IO.File]::WriteAllText($StdOutPath, $stdout, (New-Object System.Text.UTF8Encoding($false)))
  [System.IO.File]::WriteAllText($StdErrPath, $stderr, (New-Object System.Text.UTF8Encoding($false)))

  $processorSeconds = $null
  try {
    $processorSeconds = [Math]::Round($process.TotalProcessorTime.TotalSeconds, 3)
  } catch {
    if (-not $resourceMetricsError) {
      $resourceMetricsError = $_.Exception.Message
    }
  }
  $resourceMetricsStatus = if ($workingSetSampleCount -gt 0 -and $peakWorkingSet -gt 0) { 'MEASURED' } else { 'UNAVAILABLE' }
  if ($resourceMetricsStatus -eq 'UNAVAILABLE' -and -not $resourceMetricsError) {
    $resourceMetricsError = 'No nonzero working-set sample was returned while the process was running.'
  }
  if ($resourceMetricsStatus -eq 'UNAVAILABLE') {
    $peakWorkingSet = $null
  }

  return [pscustomobject]@{
    file = $FilePath
    arguments = $Arguments
    exitCode = $process.ExitCode
    durationMs = [Math]::Round($watch.Elapsed.TotalMilliseconds, 3)
    peakWorkingSetBytes = $peakWorkingSet
    workingSetSampleIntervalMs = $workingSetSampleIntervalMs
    workingSetSampleCount = $workingSetSampleCount
    processorSeconds = $processorSeconds
    resourceMetricsStatus = $resourceMetricsStatus
    resourceMetricsError = $resourceMetricsError
    stdout = $stdout
    stderr = $stderr
    stdoutPath = $StdOutPath
    stderrPath = $StdErrPath
  }
}

function Add-CoreResults {
  param([object]$Run,[int]$Iteration)
  $casePattern = '(?m)^MONIX_QA_CASE\|([^|]+)\|(PASS|FAIL|SKIPPED|BLOCKED|ERROR)\|(\d+)\|(.*)$'
  $caseMatches = [regex]::Matches($Run.stdout, $casePattern)
  foreach ($match in $caseMatches) {
    Add-QARecord -Id $match.Groups[1].Value -Name $match.Groups[1].Value -CategoryName 'NativeCore' -Status $match.Groups[2].Value -DurationMs ([double]$match.Groups[3].Value / 1000.0) -Detail $match.Groups[4].Value -Source '--test-core' -Iteration $Iteration
  }

  $summary = [regex]::Match($Run.stdout, '(?m)^MONIX_QA_SUMMARY\|(\d+)\|(\d+)\|(\d+)\|(\d+)\|(\d+)\|(\d+)\|(\d+)\r?$')
  if (-not $summary.Success) {
    Add-QARecord -Id "harness.core.summary.$Iteration" -Name 'Native core summary parse' -CategoryName 'TestHarness' -Status 'ERROR' -Detail 'MONIX_QA_SUMMARY was not emitted.' -Source '--test-core' -Iteration $Iteration
  } else {
    $counts = @{
      total = [int]$summary.Groups[1].Value
      pass = [int]$summary.Groups[2].Value
      fail = [int]$summary.Groups[3].Value
      skipped = [int]$summary.Groups[4].Value
      blocked = [int]$summary.Groups[5].Value
      error = [int]$summary.Groups[6].Value
    }
    $statusTotal = $counts.pass + $counts.fail + $counts.skipped + $counts.blocked + $counts.error
    if ($counts.total -ne $statusTotal -or $counts.total -ne $caseMatches.Count) {
      Add-QARecord -Id "harness.core.reconciliation.$Iteration" -Name 'Native core result reconciliation' -CategoryName 'TestHarness' -Status 'ERROR' -Detail "Runner total=$($counts.total); statuses total=$statusTotal; case records=$($caseMatches.Count)." -Source '--test-core' -Iteration $Iteration
    }
  }

  $hasFailureRecord = @($caseMatches | Where-Object { $_.Groups[2].Value -in @('FAIL','BLOCKED','ERROR') }).Count -gt 0
  if ($Run.exitCode -ne 0 -and -not $hasFailureRecord) {
    Add-QARecord -Id "process.core.exit.$Iteration" -Name 'Native core process exit' -CategoryName 'TestHarness' -Status 'ERROR' -Detail "Process exited with code $($Run.exitCode) without a corresponding failing case record." -Source '--test-core' -Iteration $Iteration
  }
}

function Add-LegacyResults {
  param([object]$Run,[int]$Iteration)
  $legacyCaseLines = [regex]::Matches($Run.stdout, '(?m)^\s*\[(PASS|FAIL)\]\s+(.+?)\s*\r?$')
  $legacyCaseIndex = 0
  foreach ($match in $legacyCaseLines) {
    $legacyCaseIndex++
    $caseStatus = $match.Groups[1].Value
    $caseName = $match.Groups[2].Value.Trim()
    Add-QARecord -Id "legacy.case.$legacyCaseIndex" -Name $caseName -CategoryName 'LegacyRegression' -Status $caseStatus -Detail 'Reported by the existing compilation-pipeline or MegaDrive test case runner.' -Source '--test' -Iteration $Iteration
  }

  $summaryMatches = [regex]::Matches($Run.stdout, '(?m)^=== Test Summary: (\d+) passed, (\d+) failed, (\d+) total ===\r?$')
  $summaryIndex = 0
  $summaryPassedTotal = 0
  $summaryFailedTotal = 0
  foreach ($match in $summaryMatches) {
    $summaryIndex++
    $passed = [int]$match.Groups[1].Value
    $failed = [int]$match.Groups[2].Value
    $total = [int]$match.Groups[3].Value
    $summaryPassedTotal += $passed
    $summaryFailedTotal += $failed
    $status = if ($failed -gt 0 -or $passed + $failed -ne $total) { 'FAIL' } else { 'PASS' }
    Add-QARecord -Id "legacy.summary.$summaryIndex" -Name "Existing test suite summary $summaryIndex" -CategoryName 'LegacyRegression' -Status $status -Detail "$passed passed, $failed failed, $total total; existing test runner aggregate." -Source '--test' -Iteration $Iteration
  }
  if ($summaryMatches.Count -eq 0) {
    Add-QARecord -Id "harness.legacy.summary.$Iteration" -Name 'Legacy suite summary parse' -CategoryName 'TestHarness' -Status 'ERROR' -Detail 'No existing Test Summary line was found.' -Source '--test' -Iteration $Iteration
  } elseif ($legacyCaseLines.Count -ne ($summaryPassedTotal + $summaryFailedTotal) -or
            @($legacyCaseLines | Where-Object { $_.Groups[1].Value -eq 'PASS' }).Count -ne $summaryPassedTotal -or
            @($legacyCaseLines | Where-Object { $_.Groups[1].Value -eq 'FAIL' }).Count -ne $summaryFailedTotal) {
    Add-QARecord -Id "harness.legacy.cases.$Iteration" -Name 'Legacy individual case reconciliation' -CategoryName 'TestHarness' -Status 'ERROR' -Detail "Summary totals=$($summaryPassedTotal + $summaryFailedTotal); individual case lines=$($legacyCaseLines.Count). PASS summary=$summaryPassedTotal; FAIL summary=$summaryFailedTotal." -Source '--test' -Iteration $Iteration
  }

  $shaderSummary = [regex]::Match($Run.stdout, '(?m)^=== Compilation Summary: (\d+) PASS, (\d+) FAIL, (\d+) total ===\r?$')
  if ($shaderSummary.Success) {
    $shaderPassed = [int]$shaderSummary.Groups[1].Value
    $shaderFailed = [int]$shaderSummary.Groups[2].Value
    $shaderTotal = [int]$shaderSummary.Groups[3].Value
    $shaderLines = [regex]::Matches($Run.stdout, '(?m)^\[\s*\d+\]\s+(.+?)\s+PASS\s*\r?$')
    $shaderFailLines = [regex]::Matches($Run.stdout, '(?m)^\[\s*\d+\]\s+(.+?)\s+FAIL\s*\r?$')
    foreach ($match in $shaderLines) {
      Add-QARecord -Id ("shader.compile." + $match.Groups[1].Value) -Name $match.Groups[1].Value -CategoryName 'ShaderCompilation' -Status 'PASS' -Detail 'The existing shader compiler reported PASS.' -Source '--test' -Iteration $Iteration
    }
    foreach ($match in $shaderFailLines) {
      Add-QARecord -Id ("shader.compile." + $match.Groups[1].Value) -Name $match.Groups[1].Value -CategoryName 'ShaderCompilation' -Status 'FAIL' -Detail 'The existing shader compiler reported FAIL.' -Source '--test' -Iteration $Iteration
    }
    if ($shaderPassed + $shaderFailed -ne $shaderTotal -or
        $shaderLines.Count -ne $shaderPassed -or
        $shaderFailLines.Count -ne $shaderFailed) {
      Add-QARecord -Id "shader.summary.$Iteration" -Name 'Shader compilation summary reconciliation' -CategoryName 'TestHarness' -Status 'ERROR' -Detail "Summary=$shaderPassed PASS/$shaderFailed FAIL/$shaderTotal total; individual PASS lines=$($shaderLines.Count); individual FAIL lines=$($shaderFailLines.Count)." -Source '--test' -Iteration $Iteration
    }
  } else {
    Add-QARecord -Id "harness.shader.summary.$Iteration" -Name 'Shader compilation summary parse' -CategoryName 'TestHarness' -Status 'ERROR' -Detail 'Shader Compilation Summary was not found.' -Source '--test' -Iteration $Iteration
  }

  $doctest = [regex]::Match($Run.stdout, '(?m)^\[doctest\] test cases:\s*(\d+)\s*\|\s*(\d+) passed\s*\|\s*(\d+) failed\s*\|\s*(\d+) skipped\r?$')
  if ($doctest.Success) {
    $total = [int]$doctest.Groups[1].Value
    $passed = [int]$doctest.Groups[2].Value
    $failed = [int]$doctest.Groups[3].Value
    $skipped = [int]$doctest.Groups[4].Value
    $status = if ($failed -gt 0 -or $passed + $failed + $skipped -ne $total) { 'FAIL' } else { 'PASS' }
    Add-QARecord -Id 'doctest.cases' -Name 'doctest test cases' -CategoryName 'UnitAndRegression' -Status $status -Detail "$passed passed, $failed failed, $skipped skipped, $total total; doctest aggregate." -Source '--test' -Iteration $Iteration

    $assertions = [regex]::Match($Run.stdout, '(?m)^\[doctest\] assertions:\s*(\d+)\s*\|\s*(\d+) passed\s*\|\s*(\d+) failed\s*\|?\s*\r?$')
    if ($assertions.Success) {
      $assertionTotal = [int]$assertions.Groups[1].Value
      $assertionPass = [int]$assertions.Groups[2].Value
      $assertionFail = [int]$assertions.Groups[3].Value
      $assertionStatus = if ($assertionFail -eq 0 -and $assertionPass -eq $assertionTotal) { 'PASS' } else { 'FAIL' }
      Add-QARecord -Id 'doctest.assertions' -Name 'doctest assertions' -CategoryName 'UnitAndRegression' -Status $assertionStatus -Detail "$assertionPass passed, $assertionFail failed, $assertionTotal total." -Source '--test' -Iteration $Iteration
    } else {
      Add-QARecord -Id "harness.doctest.assertions.$Iteration" -Name 'doctest assertion summary parse' -CategoryName 'TestHarness' -Status 'ERROR' -Detail 'doctest assertion summary was not found.' -Source '--test' -Iteration $Iteration
    }
  } else {
    Add-QARecord -Id "harness.doctest.summary.$Iteration" -Name 'doctest summary parse' -CategoryName 'TestHarness' -Status 'ERROR' -Detail 'doctest test case summary was not found.' -Source '--test' -Iteration $Iteration
  }

  $legacyFailureRecords = @(
    $script:Records |
      Where-Object {
        $_.source -eq '--test' -and
        $_.iteration -eq $Iteration -and
        $_.status -in @('FAIL','ERROR')
      }
  )
  if ($Run.exitCode -ne 0 -and $legacyFailureRecords.Count -eq 0) {
    Add-QARecord -Id "process.legacy.exit.$Iteration" -Name 'Legacy test process exit' -CategoryName 'TestHarness' -Status 'ERROR' -Detail "Process exited with code $($Run.exitCode), but no corresponding FAIL/ERROR result was parsed." -Source '--test' -Iteration $Iteration
  } elseif ($Run.exitCode -eq 0 -and @($legacyFailureRecords | Where-Object { $_.status -eq 'FAIL' }).Count -gt 0) {
    Add-QARecord -Id "process.legacy.exit-mismatch.$Iteration" -Name 'Legacy test process exit/result mismatch' -CategoryName 'TestHarness' -Status 'ERROR' -Detail 'The process returned exit code zero despite one or more parsed failing test results.' -Source '--test' -Iteration $Iteration
  }
}

function Add-VulkanResults {
  param([object]$Run,[int]$Iteration)
  $summary = [regex]::Match($Run.stdout, '(?m)^=== Test Summary: (\d+) passed, (\d+) failed, (\d+) total ===\r?$')
  if ($summary.Success) {
    $passed = [int]$summary.Groups[1].Value
    $failed = [int]$summary.Groups[2].Value
    $total = [int]$summary.Groups[3].Value
    $summaryEnd = $Run.stdout.IndexOf($summary.Value) + $summary.Length
    $summaryTail = $Run.stdout.Substring($summaryEnd)
    $passLines = [regex]::Matches($summaryTail, '(?m)^\s*PASS\s+(.+?)\s*\r?$')
    $failLines = [regex]::Matches($summaryTail, '(?m)^\s*FAIL\s+(.+?)\s*\r?$')

    foreach ($match in $passLines) {
      $caseName = $match.Groups[1].Value.Trim()
      $safeName = $caseName -replace '[^A-Za-z0-9_.-]','_'
      Add-QARecord -Id "vulkan.$safeName" -Name $caseName -CategoryName 'VulkanRendering' -Status 'PASS' -Detail 'Listed as PASS in the existing Vulkan runtime test summary.' -Source '--test-vulkan' -Iteration $Iteration
    }
    foreach ($match in $failLines) {
      $caseName = $match.Groups[1].Value.Trim()
      $safeName = $caseName -replace '[^A-Za-z0-9_.-]','_'
      Add-QARecord -Id "vulkan.$safeName" -Name $caseName -CategoryName 'VulkanRendering' -Status 'FAIL' -Detail 'Listed as FAIL in the existing Vulkan runtime test summary. See raw process log for diagnostics.' -Source '--test-vulkan' -Iteration $Iteration
    }

    if ($passed + $failed -ne $total -or
        $passLines.Count -ne $passed -or
        $failLines.Count -ne $failed) {
      Add-QARecord -Id "vulkan.summary.$Iteration" -Name 'Vulkan summary reconciliation' -CategoryName 'TestHarness' -Status 'ERROR' -Detail "Summary=$passed PASS/$failed FAIL/$total total; individual PASS lines=$($passLines.Count); individual FAIL lines=$($failLines.Count)." -Source '--test-vulkan' -Iteration $Iteration
    }

    if ($Run.exitCode -ne 0 -and $failLines.Count -eq 0) {
      Add-QARecord -Id "process.vulkan.exit.$Iteration" -Name 'Vulkan process exit' -CategoryName 'TestHarness' -Status 'ERROR' -Detail "Process exited with code $($Run.exitCode), but no failing Vulkan test result was parsed." -Source '--test-vulkan' -Iteration $Iteration
    } elseif ($Run.exitCode -eq 0 -and $failLines.Count -gt 0) {
      Add-QARecord -Id "process.vulkan.exit-mismatch.$Iteration" -Name 'Vulkan process exit/result mismatch' -CategoryName 'TestHarness' -Status 'ERROR' -Detail 'The process returned exit code zero despite one or more failing Vulkan test results.' -Source '--test-vulkan' -Iteration $Iteration
    }
  } else {
    Add-QARecord -Id "harness.vulkan.summary.$Iteration" -Name 'Vulkan summary parse' -CategoryName 'TestHarness' -Status 'ERROR' -Detail 'Vulkan Test Summary was not found.' -Source '--test-vulkan' -Iteration $Iteration
    if ($Run.exitCode -ne 0) {
      Add-QARecord -Id "process.vulkan.exit.$Iteration" -Name 'Vulkan process exit' -CategoryName 'TestHarness' -Status 'ERROR' -Detail "Process exited with code $($Run.exitCode) and emitted no parseable Vulkan summary." -Source '--test-vulkan' -Iteration $Iteration
    }
  }

  if ($Run.stdout -match 'No Vulkan validation layer installed') {
    Add-QARecord -Id "vulkan.validation-layer.$Iteration" -Name 'Vulkan validation layer' -CategoryName 'VulkanValidation' -Status 'BLOCKED' -Detail 'No Vulkan validation layer is installed. Vulkan execution ran, but validation-layer diagnostics were unavailable.' -Source '--test-vulkan' -Iteration $Iteration
  }
}

$profileCommands = @{
  Quick = @('Core','Legacy')
  Full = @('Core','Legacy','Vulkan')
  Extended = @('CoreExtended','Legacy','Vulkan')
  Hardware = @('CoreExtended','Legacy','Vulkan')
  Release = @('CoreExtended','Legacy','Vulkan')
}
$plannedCommands = @($profileCommands[$Level])
if (-not ($Category -contains 'All')) {
  $categoryMap = @{
    Core = @('Core','CoreExtended')
    Legacy = @('Legacy')
    Vulkan = @('Vulkan')
    Hardware = @('Legacy')
  }
  $selected = New-Object 'System.Collections.Generic.List[string]'
  foreach ($categoryName in $Category) {
    foreach ($lane in $categoryMap[$categoryName]) {
      if (-not $selected.Contains($lane)) { $selected.Add($lane) }
    }
  }
  $plannedCommands = @($plannedCommands | Where-Object { $selected.Contains($_) })
  if ($plannedCommands.Count -eq 0) { throw "No test lanes selected for category set: $($Category -join ', ')" }
  foreach ($lane in @('Core','Legacy','Vulkan')) {
    if ($lane -notin $plannedCommands) {
      Add-QARecord -Id "selection.$lane" -Name "$lane lane not selected" -CategoryName 'Selection' -Status 'SKIPPED' -Detail "Excluded by -Category selection: $($Category -join ', ')." -Source 'QA orchestrator'
    }
  }
}

$buildOk = $true
if ($NoBuild) {
  Add-QARecord -Id 'build.project' -Name 'Monix project build' -CategoryName 'Build' -Status 'SKIPPED' -Detail 'Build omitted by -NoBuild; the existing executable is used.' -Source 'QA orchestrator'
} else {
  $buildStdOut = Join-Path $runDirectory 'build.stdout.log'
  $buildStdErr = Join-Path $runDirectory 'build.stderr.log'
  $buildArgs = '-NoProfile -ExecutionPolicy Bypass -File "' + $buildScript + '"'
  try {
    $buildRun = Invoke-QAProcess -FilePath (Join-Path $PSHOME 'powershell.exe') -Arguments $buildArgs -WorkingDirectory $repoRoot -StdOutPath $buildStdOut -StdErrPath $buildStdErr
    $buildStatus = if ($buildRun.exitCode -eq 0) { 'PASS' } else { 'FAIL' }
    Add-QARecord -Id 'build.project' -Name 'Monix project build' -CategoryName 'Build' -Status $buildStatus -DurationMs $buildRun.durationMs -Detail "Build exit code=$($buildRun.exitCode). stdout=$buildStdOut; stderr=$buildStdErr." -Source 'runtime/build.ps1'
    $script:ProcessRuns.Add([pscustomobject]@{
      lane='Build'
      iteration=1
      exitCode=$buildRun.exitCode
      durationMs=$buildRun.durationMs
      peakWorkingSetBytes=$buildRun.peakWorkingSetBytes
      workingSetSampleIntervalMs=$buildRun.workingSetSampleIntervalMs
      workingSetSampleCount=$buildRun.workingSetSampleCount
      processorSeconds=$buildRun.processorSeconds
      resourceMetricsStatus=$buildRun.resourceMetricsStatus
      resourceMetricsError=$buildRun.resourceMetricsError
      stdoutPath=$buildRun.stdoutPath
      stderrPath=$buildRun.stderrPath
    }) | Out-Null
    if ($buildRun.exitCode -ne 0) { $buildOk = $false }
  } catch {
    Add-QARecord -Id 'build.project' -Name 'Monix project build' -CategoryName 'Build' -Status 'ERROR' -Detail $_.Exception.Message -Source 'runtime/build.ps1'
    $buildOk = $false
  }
}

if ($buildOk -and -not (Test-Path -LiteralPath $Executable -PathType Leaf)) {
  Add-QARecord -Id 'build.executable-missing' -Name 'Monix executable availability' -CategoryName 'Build' -Status 'ERROR' -Detail "Executable not found: $Executable" -Source 'runtime/build'
  $buildOk = $false
}

$iterationCount = $Repeat
foreach ($lane in $plannedCommands) {
  for ($iteration = 1; $iteration -le $iterationCount; $iteration++) {
    if (-not $buildOk) {
      Add-QARecord -Id "execution.$lane.$iteration" -Name "$lane test lane" -CategoryName 'Execution' -Status 'SKIPPED' -Detail 'Not started because the build or executable validation failed.' -Source 'QA orchestrator' -Iteration $iteration
      continue
    }

    $argument = switch ($lane) {
      'Core' { '--test-core' }
      'CoreExtended' { '--test-core-extended' }
      'Legacy' { '--test' }
      'Vulkan' { '--test-vulkan' }
      default { throw "Unknown test lane: $lane" }
    }
    $safeLane = $lane.ToLowerInvariant()
    $stdoutPath = Join-Path $runDirectory "$safeLane-$iteration.stdout.log"
    $stderrPath = Join-Path $runDirectory "$safeLane-$iteration.stderr.log"
    try {
      $run = Invoke-QAProcess -FilePath $Executable -Arguments $argument -WorkingDirectory (Split-Path $Executable -Parent) -StdOutPath $stdoutPath -StdErrPath $stderrPath
      $script:ProcessRuns.Add([pscustomobject]@{
        lane=$lane
        iteration=$iteration
        exitCode=$run.exitCode
        durationMs=$run.durationMs
        peakWorkingSetBytes=$run.peakWorkingSetBytes
        workingSetSampleIntervalMs=$run.workingSetSampleIntervalMs
        workingSetSampleCount=$run.workingSetSampleCount
        processorSeconds=$run.processorSeconds
        resourceMetricsStatus=$run.resourceMetricsStatus
        resourceMetricsError=$run.resourceMetricsError
        stdoutPath=$run.stdoutPath
        stderrPath=$run.stderrPath
      }) | Out-Null

      switch ($lane) {
        'Core' { Add-CoreResults -Run $run -Iteration $iteration }
        'CoreExtended' { Add-CoreResults -Run $run -Iteration $iteration }
        'Legacy' { Add-LegacyResults -Run $run -Iteration $iteration }
        'Vulkan' { Add-VulkanResults -Run $run -Iteration $iteration }
      }

      $laneRecords = @($script:Records | Where-Object { $_.source -eq $argument -and $_.iteration -eq $iteration })
      $laneHasFailure = @($laneRecords | Where-Object { $_.status -in @('FAIL','ERROR','BLOCKED') }).Count -gt 0
      if ($run.exitCode -ne 0 -and -not $laneHasFailure) {
        Add-QARecord -Id "process.$safeLane.exit.$iteration" -Name "$lane process exit" -CategoryName 'TestHarness' -Status 'ERROR' -Detail "Exit code $($run.exitCode); no matching failed or blocked result was parsed." -Source $argument -Iteration $iteration
      }
    } catch {
      Add-QARecord -Id "process.$safeLane.launch.$iteration" -Name "$lane process launch" -CategoryName 'TestHarness' -Status 'ERROR' -Detail $_.Exception.Message -Source $argument -Iteration $iteration
    }
  }
}

if (-not $buildOk) {
  foreach ($lane in $plannedCommands) {
    Add-QARecord -Id "execution.$lane.blocked" -Name "$lane test lane unavailable" -CategoryName 'Execution' -Status 'BLOCKED' -Detail 'The executable could not be built or validated.' -Source 'QA orchestrator'
  }
}

if ($Repeat -gt 1) {
  $repeated = @(
    $script:Records |
      Where-Object { $_.iteration -ge 1 -and $_.source -in @('--test-core', '--test', '--test-vulkan') } |
      Group-Object { "$($_.source)|$($_.id)" }
  )
  $flakyGroupsChecked = 0
  $flakyChanges = 0
  foreach ($group in $repeated) {
    if ($group.Count -lt 2) { continue }
    $flakyGroupsChecked++
    $states = @($group.Group | Select-Object -ExpandProperty status -Unique)
    if ($states.Count -gt 1) {
      $flakyChanges++
      Add-QARecord -Id ("flaky." + $group.Name) -Name ("Flaky result: " + $group.Name) -CategoryName 'FlakyTestDetection' -Status 'FAIL' -Detail ("Status changed between repetitions: " + ($states -join ', ')) -Source 'Repeated execution'
    }
  }
  if ($flakyGroupsChecked -gt 0) {
    $flakyStatus = if ($flakyChanges -eq 0) { 'PASS' } else { 'FAIL' }
    Add-QARecord -Id "flaky.consistency.$runId" -Name "Flaky test consistency across $Repeat repetitions" -CategoryName 'FlakyTestDetection' -Status $flakyStatus -Detail "Compared $flakyGroupsChecked stable test identities across $Repeat repetitions; status-changing identities=$flakyChanges." -Source 'Repeated execution'
  } else {
    Add-QARecord -Id "flaky.consistency.$runId" -Name 'Flaky test consistency' -CategoryName 'FlakyTestDetection' -Status 'ERROR' -Detail 'Repeat was greater than one, but no stable test identities could be compared.' -Source 'Repeated execution'
  }
}

$legacyExecuted = @($script:ProcessRuns | Where-Object { $_.lane -eq 'Legacy' -and $_.exitCode -eq 0 }).Count -gt 0
$hardwareSelected = (
  $plannedCommands -contains 'Legacy' -and
  ($Level -in @('Hardware','Release') -or $Category -contains 'Hardware')
)
$extendedValidationSelected = (
  $plannedCommands -contains 'CoreExtended' -and
  ($Level -in @('Extended','Hardware','Release') -or $Category -contains 'Core')
)
$systemValidationSelected = (
  $plannedCommands -contains 'Vulkan' -and
  $Level -in @('Full','Extended','Hardware','Release') -and
  $Category -contains 'All'
)
$coverageValidationSelected = (
  $systemValidationSelected -or $extendedValidationSelected -or $hardwareSelected
)

if ($plannedCommands -contains 'Legacy') {
  if ($legacyExecuted) {
    Add-QARecord -Id 'hardware.cpu-cpuid-asm' -Name 'CPU identification and feature assembly tests' -CategoryName 'Hardware' -Status 'PASS' -Detail 'The SensorAsmTests translation unit ran inside the successful doctest process. Its assertions compare Monix CPU identification fields with raw CPUID/XGETBV values on this host.' -Source 'tests/windows/thirdparty/SensorAsmTests.cpp'
  } else {
    Add-QARecord -Id 'hardware.cpu-cpuid-asm' -Name 'CPU identification and feature assembly tests' -CategoryName 'Hardware' -Status 'BLOCKED' -Detail 'The Legacy/doctest process did not complete successfully; CPU assembly verification cannot be credited.' -Source 'tests/windows/thirdparty/SensorAsmTests.cpp'
  }
} else {
  Add-QARecord -Id 'hardware.cpu-cpuid-asm' -Name 'CPU identification and feature assembly tests' -CategoryName 'Hardware' -Status 'SKIPPED' -Detail 'The Legacy/doctest lane that contains SensorAsmTests was not selected.' -Source 'Profile selection'
}

$uiStatus = if ($systemValidationSelected) { 'BLOCKED' } else { 'SKIPPED' }
$uiDetail = if ($systemValidationSelected) {
  'No UI Automation driver or stable UI test harness is integrated. CLI and subsystem tests do not substitute for real navigation, control interaction, configuration persistence, and close/reopen workflows.'
} else {
  'Not selected by this profile/category; no UI end-to-end result is claimed.'
}
Add-QARecord -Id 'qa.ui-e2e' -Name 'Windows UI end-to-end automation' -CategoryName 'EndToEnd' -Status $uiStatus -Detail $uiDetail -Source 'Coverage audit'

$soakStatus = if ($extendedValidationSelected) { 'BLOCKED' } else { 'SKIPPED' }
$soakDetail = if ($extendedValidationSelected) {
  'No heap profiler, leak instrumentation, or sustained soak harness is configured. Functional resource lifecycle tests are not proof of leak freedom.'
} else {
  'Long-duration memory/leak soak is not part of the selected profile/category.'
}
Add-QARecord -Id 'qa.memory-leak-soak' -Name 'Long-duration memory leak and soak verification' -CategoryName 'Memory' -Status $soakStatus -Detail $soakDetail -Source 'Coverage audit'

$advancedStatus = if ($extendedValidationSelected) { 'BLOCKED' } else { 'SKIPPED' }
$advancedDetail = if ($extendedValidationSelected) {
  'No property-based generator, fuzz target/corpus, or source mutation engine is integrated; no property, fuzz, or mutation score is claimed.'
} else {
  'Property-based, fuzz, and mutation campaigns are not part of the selected profile/category.'
}
Add-QARecord -Id 'qa.property-based' -Name 'Property-based testing' -CategoryName 'AdvancedTesting' -Status $advancedStatus -Detail $advancedDetail -Source 'Coverage audit'
Add-QARecord -Id 'qa.fuzz' -Name 'Fuzz testing' -CategoryName 'AdvancedTesting' -Status $advancedStatus -Detail $advancedDetail -Source 'Coverage audit'
Add-QARecord -Id 'qa.mutation' -Name 'Mutation testing' -CategoryName 'AdvancedTesting' -Status $advancedStatus -Detail $advancedDetail -Source 'Coverage audit'

$coverageStatus = if ($coverageValidationSelected) { 'BLOCKED' } else { 'SKIPPED' }
$coverageDetail = if ($coverageValidationSelected) {
  'The current MSVC build has no coverage instrumentation enabled. Coverage is unmeasured; no percentage is inferred from source or test counts.'
} else {
  'Coverage instrumentation is not part of the selected development profile; no coverage percentage is claimed.'
}
Add-QARecord -Id 'qa.coverage' -Name 'Source code coverage measurement' -CategoryName 'Coverage' -Status $coverageStatus -Detail $coverageDetail -Source 'Build configuration audit'

$compatibilityStatus = if ($hardwareSelected) { 'BLOCKED' } else { 'SKIPPED' }
$compatibilityDetail = if ($hardwareSelected) {
  'Only the connected Windows host is available. Other Windows releases, architectures, GPUs, DPI settings, drivers, and hardware combinations have not been exercised.'
} else {
  'Multi-version Windows and hardware compatibility is not part of the selected profile/category.'
}
Add-QARecord -Id 'qa.compatibility-matrix' -Name 'Windows and hardware compatibility matrix' -CategoryName 'Compatibility' -Status $compatibilityStatus -Detail $compatibilityDetail -Source 'Environment limitation'

if ($hardwareSelected) {
  Add-QARecord -Id 'qa.hardware-live-sensors' -Name 'Live CPU/RAM/GPU/disk/thermal sensor cross-check' -CategoryName 'Hardware' -Status 'BLOCKED' -Detail 'CPUID assembly checks ran, but no end-to-end Monix hardware sensor snapshot was compared with independent Windows/provider readings. Temperatures, GPU telemetry, disk throughput, and unavailable-sensor states are not claimed as verified.' -Source 'Coverage audit'
} else {
  Add-QARecord -Id 'qa.hardware-live-sensors' -Name 'Live hardware sensor verification' -CategoryName 'Hardware' -Status 'SKIPPED' -Detail 'Live CPU/RAM/GPU/disk/thermal sensor cross-check is not part of the selected profile/category.' -Source 'Profile selection'
}
if ($plannedCommands -notcontains 'Vulkan') {
  Add-QARecord -Id 'qa.vulkan-validation' -Name 'Vulkan runtime and validation-layer tests' -CategoryName 'Vulkan' -Status 'SKIPPED' -Detail 'The Vulkan lane was not selected by this profile/category filter.' -Source 'Profile selection'
}

$counts = [ordered]@{ PASS=0; FAIL=0; SKIPPED=0; BLOCKED=0; ERROR=0 }
foreach ($record in $script:Records) { $counts[$record.status]++ }
$overallStatus = if (($counts.FAIL + $counts.ERROR + $counts.BLOCKED) -gt 0) { 'FAIL' } else { 'PASS' }
$ended = [DateTimeOffset]::Now
$durationMs = [Math]::Round(($ended - $script:RunStart).TotalMilliseconds, 3)

$coreCaseRecords = @($script:Records | Where-Object { $_.category -eq 'NativeCore' })
$shaderCaseRecords = @($script:Records | Where-Object { $_.category -eq 'ShaderCompilation' })
$vulkanCaseRecords = @($script:Records | Where-Object { $_.category -eq 'VulkanRendering' })
$legacyCaseRecords = @($script:Records | Where-Object { $_.category -eq 'LegacyRegression' -or $_.category -eq 'UnitAndRegression' })

$report = [ordered]@{
  schemaVersion = 1
  runId = $runId
  level = $Level
  selectedCategories = @($Category)
  repeatCount = $Repeat
  overallStatus = $overallStatus
  startedAt = $script:RunStart.ToString('o')
  completedAt = $ended.ToString('o')
  durationMs = $durationMs
  environment = [ordered]@{
    computerName = $env:COMPUTERNAME
    operatingSystem = [Environment]::OSVersion.VersionString
    powershellVersion = $PSVersionTable.PSVersion.ToString()
    processArchitecture = [Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture.ToString()
    executable = $Executable
  }
  counts = $counts
  observedCaseRecords = $script:Records.Count
  nativeCoreCaseRecords = $coreCaseRecords.Count
  shaderCaseRecords = $shaderCaseRecords.Count
  vulkanCaseRecords = $vulkanCaseRecords.Count
  legacyResultRecords = $legacyCaseRecords.Count
  processRuns = $script:ProcessRuns.ToArray()
  results = $script:Records.ToArray()
  limitations = @(
    'BLOCKED results are incomplete verification, never PASS.',
    'Coverage is unmeasured because compiler instrumentation was not enabled.',
    'Hardware CPUID tests do not prove temperature, GPU, disk, or sensor telemetry accuracy.',
    'End-to-end UI automation, fuzzing, property-based tests, mutation tests, and memory leak soak are not integrated.'
  )
}

$jsonPath = Join-Path $runDirectory 'Monix-QA.json'
$xmlPath = Join-Path $runDirectory 'Monix-QA.junit.xml'
$summaryPath = Join-Path $runDirectory 'summary.txt'
$json = $report | ConvertTo-Json -Depth 12
[System.IO.File]::WriteAllText($jsonPath, $json, (New-Object System.Text.UTF8Encoding($false)))

$xml = New-Object System.Xml.XmlDocument
$declaration = $xml.CreateXmlDeclaration('1.0','utf-8',$null)
$null = $xml.AppendChild($declaration)
$suite = $xml.CreateElement('testsuite')
$suite.SetAttribute('name','Monix Quality Assurance')
$suite.SetAttribute('tests',[string]$script:Records.Count)
$suite.SetAttribute('failures',[string]$counts.FAIL)
$suite.SetAttribute('errors',[string]$counts.ERROR)
$suite.SetAttribute('skipped',[string]($counts.SKIPPED + $counts.BLOCKED))
$suite.SetAttribute('time',([double]$durationMs / 1000.0).ToString('0.000000',[Globalization.CultureInfo]::InvariantCulture))
$suite.SetAttribute('timestamp',$script:RunStart.ToString('yyyy-MM-ddTHH:mm:ssK'))
$null = $xml.AppendChild($suite)

$properties = $xml.CreateElement('properties')
foreach ($entry in @(
  @{name='runId';value=$runId},
  @{name='level';value=$Level},
  @{name='overallStatus';value=$overallStatus},
  @{name='computerName';value=$env:COMPUTERNAME},
  @{name='executable';value=$Executable}
)) {
  $property = $xml.CreateElement('property')
  $property.SetAttribute('name',[string]$entry.name)
  $property.SetAttribute('value',[string]$entry.value)
  $null = $properties.AppendChild($property)
}
$null = $suite.AppendChild($properties)

foreach ($record in $script:Records) {
  $testcase = $xml.CreateElement('testcase')
  $testcase.SetAttribute('classname',[string]$record.category)
  $testcase.SetAttribute('name',[string]$record.name)
  $testcase.SetAttribute('time',([double]$record.durationMs / 1000.0).ToString('0.000000',[Globalization.CultureInfo]::InvariantCulture))

  if ($record.status -eq 'FAIL') {
    $node = $xml.CreateElement('failure')
    $node.SetAttribute('type','AssertionFailure')
    $node.SetAttribute('message',[string]$record.detail)
    $node.InnerText = [string]$record.detail
    $null = $testcase.AppendChild($node)
  } elseif ($record.status -eq 'ERROR') {
    $node = $xml.CreateElement('error')
    $node.SetAttribute('type','ExecutionError')
    $node.SetAttribute('message',[string]$record.detail)
    $node.InnerText = [string]$record.detail
    $null = $testcase.AppendChild($node)
  } elseif ($record.status -eq 'SKIPPED' -or $record.status -eq 'BLOCKED') {
    $node = $xml.CreateElement('skipped')
    $node.SetAttribute('message',($record.status + ': ' + [string]$record.detail))
    $null = $testcase.AppendChild($node)
  }
  $null = $suite.AppendChild($testcase)
}

$settings = New-Object System.Xml.XmlWriterSettings
$settings.Indent = $true
$settings.Encoding = New-Object System.Text.UTF8Encoding($false)
$writer = [System.Xml.XmlWriter]::Create($xmlPath,$settings)
try { $xml.Save($writer) } finally { $writer.Dispose() }

$summaryLines = @(
  "Monix QA run: $runId"
  "Profile: $Level"
  "Overall: $overallStatus"
  "Duration: $durationMs ms"
  "PASS: $($counts.PASS)"
  "FAIL: $($counts.FAIL)"
  "SKIPPED: $($counts.SKIPPED)"
  "BLOCKED: $($counts.BLOCKED)"
  "ERROR: $($counts.ERROR)"
  "Native core case records: $($coreCaseRecords.Count)"
  "Shader case records: $($shaderCaseRecords.Count)"
  "Vulkan case records: $($vulkanCaseRecords.Count)"
  "Legacy result records: $($legacyCaseRecords.Count)"
  "JSON: $jsonPath"
  "JUnit XML: $xmlPath"
)
[System.IO.File]::WriteAllLines($summaryPath,$summaryLines,(New-Object System.Text.UTF8Encoding($false)))

$historyPath = Join-Path $ReportRoot 'history.json'
$history = @()
if (Test-Path -LiteralPath $historyPath) {
  try {
    $existingHistory = Get-Content -LiteralPath $historyPath -Raw | ConvertFrom-Json
    if ($null -ne $existingHistory) { $history = @($existingHistory) }
  } catch { $history = @() }
}
$historyEntry = [pscustomobject]@{
  runId = $runId
  level = $Level
  status = $overallStatus
  completedAt = $ended.ToString('o')
  durationMs = $durationMs
  counts = $counts
  report = $jsonPath
}
$history = @($history + $historyEntry | Select-Object -Last 100)
[System.IO.File]::WriteAllText($historyPath,($history | ConvertTo-Json -Depth 8),(New-Object System.Text.UTF8Encoding($false)))

Write-Output "MONIX_QA_RUN=$runId"
Write-Output "MONIX_QA_LEVEL=$Level"
Write-Output "MONIX_QA_STATUS=$overallStatus"
Write-Output "MONIX_QA_PASS=$($counts.PASS) FAIL=$($counts.FAIL) SKIPPED=$($counts.SKIPPED) BLOCKED=$($counts.BLOCKED) ERROR=$($counts.ERROR)"
Write-Output "MONIX_QA_JSON=$jsonPath"
Write-Output "MONIX_QA_JUNIT=$xmlPath"
Write-Output "MONIX_QA_SUMMARY=$summaryPath"

if (($counts.FAIL + $counts.ERROR + $counts.BLOCKED) -gt 0) { exit 1 }
exit 0
