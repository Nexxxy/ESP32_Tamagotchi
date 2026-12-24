<#
.SYNOPSIS
    All tests: the unit tests and the usecases in the simulator (SIL); with -Hil on the board (HIL).

.DESCRIPTION
    The calls:
      test.ps1                      PC, fast (during development): build, unit tests, all usecases in the simulator
      test.ps1 -Tools               the same plus the checks of the test tool itself
      test.ps1 -All                 the same as -Tools
      test.ps1 -Usecase <pattern>   only the matching usecases in the simulator (no unit tests)
      test.ps1 -Hil                 board, short (during development): only the usecase "board", before it only its run in the simulator
                                    as the reference
      test.ps1 -Hil -Usecase <p>    board: only the matching usecases, in the same way
      test.ps1 -Hil -All            the final run: everything on the PC (tool checks included), then all usecases on the board

    The PC run:
      1  builds //tools/pcsim:tamasim, //tools/fw:test, //tools/fw:catalog and //tools/sim:test (".\bz.ps1 build ...")
      2  runs the unit tests (tools/fw:test, tools/sim:test) and shows the graphics order list (tools/fw:catalog, informs only)
      3  only with -Tools or -All, the checks of the test tool: the format check of the usecase reader (tests/format): the canonical form
         of "tamasim --check" (*.expected), the parse errors (*.error: exit code 2 and the messages), small runs that show that checks can
         fail (*.result: "exit <n>" and "contains <text>" lines on stderr and the report; "\t" stands for a tab), the same result of the
         reader of the board (usecase-format.ps1) for every file of tests/format and every usecase, and the self test of the runner of the
         board (test-hil-selftest.ps1, fake monitor, no board)
      4  runs all usecases tests/usecases/uc_*.txt and the example tools/pcsim/scripts/smoke.txt (result name "smoke") in the simulator,
         several at a time (at most half of the logical processors, at most 8)

    Every usecase has its own folder _build/tests/<name>/ (name without "uc_") with log.txt (the serial log), err.txt, report.txt (the
    result, see tools/pcsim/main.cpp; it holds the "state" points for the comparison on the device), the save data and the screenshots.

    With -Hil the usecases run in the simulator first and then, only if green there (or "only hil"; "only sil" never), one after another
    on the board through the debugMonitor (test-hil.ps1). Their log.txt and report.txt are in _build/tests/<name>/hil/. -Hil SENDS to the
    board (the board gets reset and its save data erased): the debugMonitor must run and the board of this project must be attached
    (board: own).

    Without -Hil nothing is sent to a board and no COM port is opened.

    Exit code: 0 = passed (skipped usecases count as passed), 1 = a test failed, the build failed or no usecase matches,
    2 = -Hil: the debugMonitor or the board is not ready or was lost.

.PARAMETER Usecase
    Patterns (with wildcards) of the usecases to run, with or without "uc_": -Usecase refusal,daycare*

.PARAMETER Hil
    Run on the board after the simulator.

.PARAMETER All
    Everything: with -Hil the whole PC run and every usecase (except "only sil") on the board; without -Hil the same as -Tools.

.PARAMETER Tools
    Also the checks of the test tool itself (format, parity of the two readers, self test of the runner of the board).

.PARAMETER TimeoutS
    Real time limit per usecase in seconds; it only ends a process that hangs. Default 180.

.EXAMPLE
    .\tools\ps\test.ps1
.EXAMPLE
    .\tools\ps\test.ps1 -Usecase refusal
.EXAMPLE
    .\tools\ps\test.ps1 -Hil
.EXAMPLE
    .\tools\ps\test.ps1 -Hil -All
#>
[CmdletBinding()]
param(
    [string[]]$Usecase = @(),
    [switch]$Hil,
    [switch]$All,
    [switch]$Tools,
    [int]$TimeoutS = 180
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'usecase-format.ps1')
. (Join-Path $PSScriptRoot 'test-hil-monitor.ps1')
. (Join-Path $PSScriptRoot 'test-hil.ps1')

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$outRoot = Join-Path $repoRoot '_build\tests'
$usecaseDir = Join-Path $repoRoot 'tests\usecases'
$formatDir = Join-Path $repoRoot 'tests\format'
$sim = Join-Path $repoRoot 'bazel-bin\tools\pcsim\tamasim.exe'
$smoke = 'tools/pcsim/scripts/smoke.txt'   # the example with screenshots; part of the full run, simulator only
$maxJobs = [Math]::Max(1, [Math]::Min(8, [int][Math]::Floor([Environment]::ProcessorCount / 2)))

# "-File test.ps1 -Usecase a,b" hands over one string.
$patterns = @($Usecase | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne '' })

$script:Failures = 0
$script:Passed = 0
$script:Skipped = 0
$script:SilStatus = @{}   # usecase name -> ok | skipped | failed

# ---- processes -------------------------------------------------------------------------------------

function Get-QuotedArg {
    param([string]$Text)
    return '"' + $Text.TrimEnd('\') + '"'
}

# An empty folder for one run.
function New-RunDir {
    param([string]$Name)
    $dir = Join-Path $outRoot $Name
    if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
    $null = New-Item -ItemType Directory -Force -Path $dir
    return $dir
}

# Arguments of a headless run of the simulator with everything in the folder of the run.
function Get-RunArgs {
    param([string]$Script, [string]$Dir)
    return @('--headless', '--script', (Get-QuotedArg $Script), '--save', (Get-QuotedArg (Join-Path $Dir 'save.txt')),
        '--state-dir', (Get-QuotedArg $Dir), '--out', (Get-QuotedArg $Dir), '--report', (Get-QuotedArg (Join-Path $Dir 'report.txt')))
}

# Runs the jobs (Name, Dir, Exe, Arguments, Done = script block called with the finished job), at most $maxJobs at a time.
function Invoke-TestProcesses {
    param([object[]]$Jobs)
    $pending = New-Object System.Collections.Generic.Queue[object]
    foreach ($job in $Jobs) { $pending.Enqueue($job) }
    $running = New-Object System.Collections.Generic.List[object]
    while ($pending.Count -gt 0 -or $running.Count -gt 0) {
        while ($pending.Count -gt 0 -and $running.Count -lt $maxJobs) {
            $job = $pending.Dequeue()
            $start = @{
                FilePath = $job.Exe; WorkingDirectory = $repoRoot; NoNewWindow = $true; PassThru = $true
                RedirectStandardOutput = (Join-Path $job.Dir 'log.txt'); RedirectStandardError = (Join-Path $job.Dir 'err.txt')
            }
            if ($job.Arguments.Count -gt 0) { $start.ArgumentList = ($job.Arguments -join ' ') }
            $job.Clock = [System.Diagnostics.Stopwatch]::StartNew()
            $job.Process = Start-Process @start
            $null = $job.Process.Handle   # without the handle Windows PowerShell 5.1 loses the exit code
            $running.Add($job)
        }
        for ($i = $running.Count - 1; $i -ge 0; $i--) {
            $job = $running[$i]
            if (-not $job.Process.HasExited) {
                if ($job.Clock.Elapsed.TotalSeconds -le $TimeoutS) { continue }
                # A part after a restart is in a job object of this process and ends with it.
                Stop-Process -Id $job.Process.Id -Force -ErrorAction SilentlyContinue
                $job.TimedOut = $true
            }
            $job.Process.WaitForExit()
            $job.Clock.Stop()
            $running.RemoveAt($i)
            & $job.Done $job
        }
        if ($running.Count -gt 0) { Start-Sleep -Milliseconds 50 }
    }
}

function New-TestJob {
    param([string]$Name, [string]$Dir, [string]$Exe, [string[]]$Arguments, [scriptblock]$Done, $Data = $null)
    return [pscustomobject]@{ Name = $Name; Dir = $Dir; Exe = $Exe; Arguments = $Arguments; Done = $Done; Data = $Data;
        Clock = $null; Process = $null; TimedOut = $false }
}

# ---- results ---------------------------------------------------------------------------------------

function Write-TestResult {
    param([string]$Status, [string]$Name, [double]$Seconds, [string[]]$Details = @())
    $color = @{ 'OK' = 'Green'; 'FEHLER' = 'Red'; 'uebersprungen' = 'Yellow' }[$Status]
    Write-Host ('{0,-13} {1}  ({2:0.0} s)' -f $Status, $Name, $Seconds) -ForegroundColor $color
    foreach ($line in $Details) { Write-Host ('              ' + $line) }
    if ($Status -eq 'OK') { $script:Passed++ } elseif ($Status -eq 'FEHLER') { $script:Failures++ } else { $script:Skipped++ }
}

function Read-TextLines {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path)) { return @() }
    return @(Get-Content -LiteralPath $Path -Encoding UTF8)
}

# The lines of report.txt as string arrays (split at the tabs).
function Read-ReportFile {
    param([string]$Path)
    foreach ($line in (Read-TextLines $Path)) { , ($line -split "`t") }
}

# ---- usecases --------------------------------------------------------------------------------------

$onUsecaseDone = {
    param($job)
    $seconds = $job.Clock.Elapsed.TotalSeconds
    $log = 'Log: ' + (Join-Path $job.Dir 'log.txt')
    $script:SilStatus[$job.Name] = 'failed'
    if ($job.TimedOut) {
        Write-TestResult 'FEHLER' $job.Name $seconds @("Zeitgrenze von $TimeoutS s ueberschritten, Prozess beendet", $log)
        return
    }
    $code = $job.Process.ExitCode
    if ($code -eq 0) { $script:SilStatus[$job.Name] = 'ok'; Write-TestResult 'OK' $job.Name $seconds; return }
    if ($code -eq 5) { $script:SilStatus[$job.Name] = 'skipped';
        Write-TestResult 'uebersprungen' $job.Name $seconds @('nur am Board (only hil)'); return }
    $report = @(Read-ReportFile (Join-Path $job.Dir 'report.txt'))
    $fail = @($report | Where-Object { $_[0] -eq 'fail' -and $_.Count -ge 6 })
    if ($fail.Count -gt 0) {
        $f = $fail[0]
        $details = @("Schritt:  $($f[3])", "Stelle:   $($f[1]):$($f[2])", "Erwartet: $($f[4])", "Grund:    $($f[5])", $log)
    } else {
        $details = @("Exit-Code $code") + @(Read-TextLines (Join-Path $job.Dir 'err.txt') | Select-Object -Last 5) + @($log)
    }
    Write-TestResult 'FEHLER' $job.Name $seconds $details
}

# ---- format check ----------------------------------------------------------------------------------

$onFormatDone = {
    param($job)
    $seconds = $job.Clock.Elapsed.TotalSeconds
    $problems = New-Object System.Collections.Generic.List[string]
    $code = if ($job.TimedOut) { -1 } else { $job.Process.ExitCode }
    $stdout = @(Read-TextLines (Join-Path $job.Dir 'log.txt'))
    $stderr = @(Read-TextLines (Join-Path $job.Dir 'err.txt'))
    switch ($job.Data.Kind) {
        'expected' {
            $wanted = @(Read-TextLines $job.Data.File)
            if ($code -ne 0) { $problems.Add("Exit-Code $code statt 0: $($stderr -join ' ')") }
            $count = [Math]::Max($wanted.Count, $stdout.Count)
            for ($i = 0; $i -lt $count; $i++) {
                $w = if ($i -lt $wanted.Count) { $wanted[$i] } else { '(nichts)' }
                $g = if ($i -lt $stdout.Count) { $stdout[$i] } else { '(nichts)' }
                if ($w -cne $g) { $problems.Add("Zeile $($i + 1): erwartet '$w', bekommen '$g'"); break }
            }
        }
        'error' {
            if ($code -ne 2) { $problems.Add("Exit-Code $code statt 2") }
            $text = $stderr -join "`n"
            foreach ($w in @(Read-TextLines $job.Data.File | Where-Object { $_ -ne '' })) {
                if (-not $text.Contains($w)) { $problems.Add("Meldung fehlt: $w (bekommen: $text)") }
            }
        }
        'result' {
            $text = ($stderr + @(Read-TextLines (Join-Path $job.Dir 'report.txt'))) -join "`n"
            foreach ($line in @(Read-TextLines $job.Data.File | Where-Object { $_ -ne '' })) {
                if ($line.StartsWith('exit ')) {
                    if ($code -ne [int]$line.Substring(5)) { $problems.Add("Exit-Code $code statt $($line.Substring(5))") }
                } elseif ($line.StartsWith('contains ')) {
                    $w = $line.Substring(9).Replace('\t', "`t")
                    if (-not $text.Contains($w)) { $problems.Add("fehlt: $($line.Substring(9))") }
                }
            }
        }
    }
    if ($problems.Count -eq 0) { Write-TestResult 'OK' $job.Name $seconds; return }
    Write-TestResult 'FEHLER' $job.Name $seconds (@($problems) + @("Ausgabe: $($job.Dir)"))
}

function Get-FormatJobs {
    foreach ($file in @(Get-ChildItem -LiteralPath $formatDir -Filter '*.txt' -File | Sort-Object Name)) {
        $base = Join-Path $formatDir $file.BaseName
        $kind = @('expected', 'error', 'result' | Where-Object { Test-Path -LiteralPath "$base.$_" })
        $name = 'format/' + $file.BaseName
        if ($kind.Count -ne 1) {
            Write-TestResult 'FEHLER' $name 0 @('genau eine Datei .expected, .error oder .result daneben noetig')
            continue
        }
        $dir = New-RunDir $name
        $rel = 'tests/format/' + $file.Name
        $arguments = if ($kind[0] -eq 'result') { Get-RunArgs $rel $dir } else { @('--check', '--script', (Get-QuotedArg $rel)) }
        New-TestJob $name $dir $sim $arguments $onFormatDone ([pscustomobject]@{ Kind = $kind[0]; File = "$base.$($kind[0])" })
    }
}

# ---- the two readers of the usecase format -----------------------------------------------------------

# "tamasim --check" and Read-Usecase (the reader of the board) must give the same canonical form resp. the same message.
$onParityDone = {
    param($job)
    $seconds = $job.Clock.Elapsed.TotalSeconds
    $code = if ($job.TimedOut) { -1 } else { $job.Process.ExitCode }
    $stdout = @(Read-TextLines (Join-Path $job.Dir 'log.txt'))
    $stderr = @(Read-TextLines (Join-Path $job.Dir 'err.txt'))
    $problems = New-Object System.Collections.Generic.List[string]
    try {
        $read = Read-Usecase -Path $job.Data -Root $repoRoot
        if ($code -eq 0 -and $null -ne $read.Uc) {
            $mine = @(Get-UcCanonicalLines $read.Uc)
            $count = [Math]::Max($mine.Count, $stdout.Count)
            for ($i = 0; $i -lt $count; $i++) {
                $s = if ($i -lt $stdout.Count) { $stdout[$i] } else { '(nichts)' }
                $m = if ($i -lt $mine.Count) { $mine[$i] } else { '(nichts)' }
                if ($s -cne $m) { $problems.Add("Zeile $($i + 1): tamasim '$s', PowerShell '$m'"); break }
            }
        } elseif ($code -eq 2 -and $null -eq $read.Uc) {
            if ($stderr -cnotcontains "tamasim: $($read.Error)") {
                $problems.Add("Meldung: tamasim '$($stderr -join ' ')', PowerShell '$($read.Error)'")
            }
        } else {
            $mine = if ($null -ne $read.Uc) { 'gelesen' } else { $read.Error }
            $problems.Add("tamasim Exit-Code $code ($($stderr -join ' ')), PowerShell: $mine")
        }
    } catch {
        $problems.Add("PowerShell-Leser: $($_.Exception.Message)")
    }
    if ($problems.Count -eq 0) { Write-TestResult 'OK' $job.Name $seconds; return }
    Write-TestResult 'FEHLER' $job.Name $seconds (@($problems) + @("Datei: $($job.Data)"))
}

function Get-ParityJobs {
    param([object[]]$Files, [string]$Prefix)
    foreach ($file in $Files) {
        $name = 'parity/' + $file.BaseName
        $rel = $Prefix + $file.Name
        New-TestJob $name (New-RunDir $name) $sim @('--check', '--script', (Get-QuotedArg $rel)) $onParityDone $rel
    }
}

# ---- board -------------------------------------------------------------------------------------------

$onHilResult = {
    param($r)
    $name = 'hil/' + $r.Name
    if ($r.Result -ceq 'ok') { Write-TestResult 'OK' $name $r.Seconds; return }
    Write-TestResult 'FEHLER' $name $r.Seconds @("Schritt:  $($r.Step)", "Stelle:   $($r.File):$($r.Line)", "Erwartet: $($r.Expected)",
        "Grund:    $($r.Reason)", "Log: $($r.Log)")
}

# ---- main ------------------------------------------------------------------------------------------

$usecases = @(Get-ChildItem -LiteralPath $usecaseDir -Filter 'uc_*.txt' -File | Sort-Object Name)
if ($patterns.Count -gt 0) {
    foreach ($pattern in $patterns) {
        if (@($usecases | Where-Object { $_.BaseName -like $pattern -or $_.BaseName.Substring(3) -like $pattern }).Count -eq 0) {
            Write-Host "[test] FEHLER: kein Usecase passt zu '$pattern' (in $usecaseDir)" -ForegroundColor Red
            exit 1
        }
    }
    $usecases = @($usecases | Where-Object {
            $file = $_
            @($patterns | Where-Object { $file.BaseName -like $_ -or $file.BaseName.Substring(3) -like $_ }).Count -gt 0
        })
}

# -Hil without -All and -Usecase: only the short board usecase
if ($Hil -and -not $All -and $patterns.Count -eq 0) {
    $usecases = @($usecases | Where-Object { $_.BaseName -ceq 'uc_board' })
    if ($usecases.Count -eq 0) {
        Write-Host "[test] FEHLER: uc_board.txt fehlt in $usecaseDir" -ForegroundColor Red
        exit 1
    }
}
$fullRun = $patterns.Count -eq 0 -and (-not $Hil -or $All)   # unit tests and the example smoke
$toolChecks = $Tools -or $All

$total = [System.Diagnostics.Stopwatch]::StartNew()
$targets = @('//tools/pcsim:tamasim')
if ($fullRun) { $targets += @('//tools/fw:test', '//tools/fw:catalog', '//tools/sim:test') }
& (Join-Path $repoRoot 'bz.ps1') build @targets
if ($LASTEXITCODE -ne 0) {
    Write-Host '[test] FEHLER: der Build ist fehlgeschlagen' -ForegroundColor Red
    exit 1
}

if ($fullRun) {
    Write-Host ''
    Write-Host '== Unittests =='
    $onUnitDone = {
        param($job)
        $seconds = $job.Clock.Elapsed.TotalSeconds
        if (-not $job.TimedOut -and $job.Process.ExitCode -eq 0) { Write-TestResult 'OK' $job.Name $seconds; return }
        $bad = @(Read-TextLines (Join-Path $job.Dir 'log.txt') | Where-Object { $_ -cmatch 'FAIL|fail:|FEHL' } | Select-Object -First 10)
        Write-TestResult 'FEHLER' $job.Name $seconds ($bad + @('Log: ' + (Join-Path $job.Dir 'log.txt')))
    }
    foreach ($unit in @('fw', 'sim')) {
        $job = New-TestJob "unit/$unit" (New-RunDir "unit/$unit") (Join-Path $repoRoot "bazel-bin\tools\$unit\test.exe") @() $onUnitDone
        Invoke-TestProcesses @($job)
    }
    # the order list of the graphics: the names without a graphic are shown, they are no failure
    $onCatalogDone = {
        param($job)
        $seconds = $job.Clock.Elapsed.TotalSeconds
        $status = if (-not $job.TimedOut -and $job.Process.ExitCode -eq 0) { 'OK' } else { 'FEHLER' }
        Write-TestResult $status $job.Name $seconds @(Read-TextLines (Join-Path $job.Dir 'log.txt'))
    }
    $catalog = Join-Path $repoRoot 'bazel-bin\tools\fw\catalog.exe'
    Invoke-TestProcesses @(New-TestJob 'info/catalog' (New-RunDir 'info/catalog') $catalog @() $onCatalogDone)
}

if ($toolChecks) {
    Write-Host ''
    Write-Host '== Format =='
    $formatJobs = @(Get-FormatJobs)
    $formatFiles = @(Get-ChildItem -LiteralPath $formatDir -Filter '*.txt' -File | Sort-Object Name)
    $formatJobs += @(Get-ParityJobs $formatFiles 'tests/format/')
    if ($formatJobs.Count -gt 0) { Invoke-TestProcesses $formatJobs }

    Write-Host ''
    Write-Host '== Laeufer am Board (Attrappe) =='
    $onSelfTestDone = {
        param($job)
        $seconds = $job.Clock.Elapsed.TotalSeconds
        if (-not $job.TimedOut -and $job.Process.ExitCode -eq 0) { Write-TestResult 'OK' $job.Name $seconds; return }
        $bad = @(Read-TextLines (Join-Path $job.Dir 'log.txt') | Where-Object { $_ -cmatch 'FEHLER' }) +
            @(Read-TextLines (Join-Path $job.Dir 'err.txt'))
        Write-TestResult 'FEHLER' $job.Name $seconds (@($bad | Select-Object -First 10) + @('Log: ' + (Join-Path $job.Dir 'log.txt')))
    }
    $hostExe = (Get-Process -Id $PID).Path
    $selfTest = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', (Get-QuotedArg (Join-Path $PSScriptRoot 'test-hil-selftest.ps1')))
    Invoke-TestProcesses @(New-TestJob 'hil/selftest' (New-RunDir 'hil-selftest-run') $hostExe $selfTest $onSelfTestDone)

    # the usecases that run: the reader of the board must read them like the simulator
    Write-Host ''
    Write-Host '== Format der Usecases =='
    $parityJobs = @(Get-ParityJobs $usecases 'tests/usecases/')
    if ($fullRun) { $parityJobs += @(Get-ParityJobs @(Get-Item -LiteralPath (Join-Path $repoRoot $smoke)) 'tools/pcsim/scripts/') }
    if ($parityJobs.Count -gt 0) { Invoke-TestProcesses $parityJobs }
}

Write-Host ''
Write-Host "== Usecases im Simulator (bis zu $maxJobs gleichzeitig) =="
$usecaseJobs = @(foreach ($file in $usecases) {
        $name = $file.BaseName.Substring(3)
        $dir = New-RunDir $name
        New-TestJob $name $dir $sim (Get-RunArgs ('tests/usecases/' + $file.Name) $dir) $onUsecaseDone
    })
if ($fullRun) {
    $dir = New-RunDir 'smoke'
    $usecaseJobs += @(New-TestJob 'smoke' $dir $sim (Get-RunArgs $smoke $dir) $onUsecaseDone)
}
if ($usecaseJobs.Count -gt 0) { Invoke-TestProcesses $usecaseJobs }

$hilCode = 0
if ($Hil) {
    Write-Host ''
    Write-Host '== Usecases am Board =='
    $items = @(foreach ($file in $usecases) {
            $name = $file.BaseName.Substring(3)
            $status = if ($script:SilStatus.ContainsKey($name)) { $script:SilStatus[$name] } else { 'failed' }
            if ($status -ceq 'failed') { Write-TestResult 'uebersprungen' "hil/$name" 0 @('im Simulator nicht gruen'); continue }
            $read = Read-Usecase -Path ('tests/usecases/' + $file.Name) -Root $repoRoot
            if ($null -eq $read.Uc) { Write-TestResult 'FEHLER' "hil/$name" 0 @($read.Error); continue }
            if ($read.Uc.Only -ceq 'sil') { Write-TestResult 'uebersprungen' "hil/$name" 0 @('nur im Simulator (only sil)'); continue }
            $report = if ($status -ceq 'ok') { Join-Path $outRoot "$name\report.txt" } else { '' }
            [pscustomobject]@{ Name = $name; Uc = $read.Uc; OutDir = (Join-Path $outRoot "$name\hil"); SilReport = $report }
        })
    if ($items.Count -gt 0) {
        Push-Location -LiteralPath $repoRoot   # dbgmon finds .dbgmon.json in the working folder
        try {
            $hilCode = Invoke-HilRun -Monitor (New-DbgmonMonitor) -Items $items -OnResult $onHilResult
        } finally {
            Pop-Location
        }
    }
}

Write-Host ''
$summary = '{0} OK, {1} FEHLER, {2} uebersprungen in {3:0} s; Ausgaben unter {4}' -f $script:Passed, $script:Failures, $script:Skipped,
    $total.Elapsed.TotalSeconds, $outRoot
if ($hilCode -eq 2) {
    Write-Host "[test] FEHLER (Monitor oder Board nicht bereit): $summary" -ForegroundColor Red
    exit 2
}
if ($script:Failures -gt 0) {
    Write-Host "[test] FEHLER: $summary" -ForegroundColor Red
    exit 1
}
Write-Host "[test] OK: $summary" -ForegroundColor Green
exit 0
