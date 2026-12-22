<#
.SYNOPSIS
    Test of the HIL runner (test-hil.ps1) against a fake monitor: no board, no debugMonitor, virtual time.

.DESCRIPTION
    Writes small usecases to _build/tests/hil-selftest and runs them against test-hil-fake.ps1: a green run, a wrong state, a missing
    line, a warning, a failure that does not stop the next usecase, a lost board (exit code 2), the clean-up, a sleeping board,
    "restart after", counts across a restart, "where" and "expect nolog".

    Exit code: 0 = passed, 1 = failed. Nothing is sent to a board.
#>
[CmdletBinding()]
param()

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'usecase-format.ps1')
. (Join-Path $PSScriptRoot 'test-hil.ps1')
. (Join-Path $PSScriptRoot 'test-hil-fake.ps1')

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$work = Join-Path $repoRoot '_build\tests\hil-selftest'
if (Test-Path -LiteralPath $work) { Remove-Item -LiteralPath $work -Recurse -Force }
$null = New-Item -ItemType Directory -Force -Path (Join-Path $work 'start')

$utf8 = New-Object System.Text.UTF8Encoding $false
[System.IO.File]::WriteAllLines((Join-Path $work 'start\egg.txt'), [string[]]@('press M', 'expect log ^game: life start'), $utf8)

$script:Bad = 0
$script:Total = 0

function Assert-Self {
    param([string]$What, [bool]$Ok, [string]$Detail = '')
    $script:Total++
    if ($Ok) { return }
    $script:Bad++
    Write-Host "FEHLER  $What $Detail" -ForegroundColor Red
}

# Writes the usecase, runs the items; returns { Code; Results }.
function New-Item2 {
    param([string]$Name, [string[]]$Text, [string[]]$SilReport = @())
    $path = Join-Path $work "uc_$Name.txt"
    [System.IO.File]::WriteAllLines($path, [string[]](@("usecase $Name", 'covers x') + $Text), $utf8)
    $read = Read-Usecase -Path $path -Root $repoRoot
    if ($null -eq $read.Uc) { throw $read.Error }
    $report = ''
    if ($SilReport.Count -gt 0) {
        $report = Join-Path $work "$Name.sil.txt"
        [System.IO.File]::WriteAllLines($report, [string[]]$SilReport, $utf8)
    }
    return [pscustomobject]@{ Name = $Name; Uc = $read.Uc; OutDir = (Join-Path $work "$Name\hil"); SilReport = $report }
}

function Invoke-Self {
    param($Monitor, [object[]]$Items)
    $results = New-Object System.Collections.Generic.List[object]
    $code = Invoke-HilRun -Monitor $Monitor -Items $Items -OnResult { param($r) $results.Add($r) }
    return [pscustomobject]@{ Code = $code; Results = $results }
}

function Get-Reasons {
    param($Run)
    return (@($Run.Results | ForEach-Object { "[$($_.Name): $($_.Result) $($_.Line) $($_.Reason)]" }) -join ' ')
}

$state = '> ok min=3 hp=0x1.4p+6'
$lifeRules = @{
    '>M'  = @('ui: M -> ROOM', 'game: life start species=cat seed=1')
    'get' = @($state)
}
$green = New-Item2 'green' @(
    'use egg', 'step one', 'cmd time speed 0', 'cmd_err act nonsense', 'press L', 'expect log ^ui: L ignored where n >= 5 within 2s',
    'expect nolog ^ui: R', 'expect nolog boom for 2s', 'wait 1s', 'hold L+R 5.2s', 'state after', 'shot x.bmp', 'expect count 1 ^boot: ready',
    'expect count 0 ^command: press'
) @("state`tafter`t1`t$state", "comparable`t1")

# green run, state equal
$rules = $lifeRules.Clone()
$rules['>L'] = @('ui: L ignored n=3', @{ text = 'ui: L ignored n=7'; after = 1500 })
$rules['act nonsense'] = @('> err act: unknown')
$fake = New-FakeMonitor -Rules $rules
$run = Invoke-Self $fake @($green)
Assert-Self 'green run: exit 0' ($run.Code -eq 0) (Get-Reasons $run)
Assert-Self 'green run: virtual buttons' ($fake.Sent.Contains('>L+R 5.2s') -and $fake.Sent.Contains('>M'))
$n = $fake.Sent.Count
Assert-Self 'clean-up at the end' (($fake.Sent[($n - 4)..($n - 1)] -join '|') -eq 'wake|time speed 1|save erase all|<reset>') ($fake.Sent -join '|')
Assert-Self 'start sequence' (($fake.Sent[0..3] -join '|') -eq 'wake|save erase all|<reset>|alive on') ($fake.Sent[0..3] -join '|')
Assert-Self 'log file written' (Test-Path -LiteralPath (Join-Path $work 'green\hil\log.txt'))

# wrong state
$rules = $rules.Clone()
$rules['get'] = @('> ok min=3 hp=0x1.5p+6')
$run = Invoke-Self (New-FakeMonitor -Rules $rules) @($green)
Assert-Self 'wrong state: exit 1' ($run.Code -eq 1) (Get-Reasons $run)
Assert-Self 'wrong state: reason' ($run.Results[0].Reason.StartsWith('state differs') -and $run.Results[0].Step -eq 'one') (Get-Reasons $run)

# missing line, and the second usecase still runs; the within reserve
$missing = New-Item2 'missing' @('press M', 'expect log ^never within 4s')
$late = New-Item2 'late' @('press M', 'expect log ^late within 1s')
$rules = $lifeRules.Clone()
$rules['>M'] = @(@{ text = 'late line'; after = 3500 })
$fake = New-FakeMonitor -Rules $rules
$run = Invoke-Self $fake @($missing, $late)
Assert-Self 'missing line: exit 1' ($run.Code -eq 1) (Get-Reasons $run)
Assert-Self 'missing line: reason and line' ($run.Results[0].Reason -eq 'expected log line did not appear' -and
    $run.Results[0].Line -eq 4) (Get-Reasons $run)
Assert-Self 'the second usecase runs, 3 s reserve' ($run.Results.Count -eq 2 -and $run.Results[1].Result -eq 'ok') (Get-Reasons $run)

# warning in the log
$rules = $lifeRules.Clone()
$rules['>M'] = @(@{ text = 'game: save failed (life start)'; level = 'warn' }, 'game: life start')
$run = Invoke-Self (New-FakeMonitor -Rules $rules) @((New-Item2 'warning' @('use egg', 'wait 1s')),
    (New-Item2 'allowed' @('allow log ^game: save failed', 'use egg')))
Assert-Self 'warning: fails' ($run.Results[0].Reason -eq 'warn: game: save failed (life start)') (Get-Reasons $run)
Assert-Self 'allow log' ($run.Results[1].Result -eq 'ok') (Get-Reasons $run)

# board lost: exit code 2, no further usecase, nothing more sent
$rules = @{ '>M' = @(@{ board = 'other' }) }
$fake = New-FakeMonitor -Rules $rules
$run = Invoke-Self $fake @((New-Item2 'lost' @('press M', 'expect log ^x')), (New-Item2 'never' @('press M')))
Assert-Self 'board lost: exit 2' ($run.Code -eq 2) (Get-Reasons $run)
Assert-Self 'board lost: one usecase, nothing after it' ($run.Results.Count -eq 1 -and
    $fake.Sent[$fake.Sent.Count - 1] -eq '>M') ($fake.Sent -join '|')

# board not of this project: nothing is sent
foreach ($case in @(@{ Board = 'other'; State = 'connected' }, @{ Board = 'own'; State = 'released' })) {
    $fake = New-FakeMonitor -Board $case.Board -State $case.State
    $run = Invoke-Self $fake @($missing)
    Assert-Self "board $($case.Board)/$($case.State): exit 2, nothing sent" ($run.Code -eq 2 -and $fake.Sent.Count -eq 0) ($fake.Sent -join '|')
}

# a sleeping board: "wake" in front of a command; a press only wakes it
$rules = $lifeRules.Clone()
$fake = New-FakeMonitor -Rules $rules
$run = Invoke-Self $fake @((New-Item2 'sleep' @('wait 30s', 'expect log ^power: sleep', 'press M',
        'expect log ^power: wake', 'expect nolog ^ui: M for 1s',
                'wait 30s', 'cmd time speed 0', 'expect log ^> ok time speed 0')))
Assert-Self 'sleeping board' ($run.Code -eq 0) (Get-Reasons $run)
Assert-Self 'sleeping board: the press only wakes' (-not $fake.Sent.Contains('>M')) ($fake.Sent -join '|')

# restart after: the sleep first, counts across the restart, lines of the old run dropped
$rules = @{ straggler = @('boot: ready straggler'); 'boot#2' = @('game: level=0 (default)', 'game: load ok off=1 min', 'boot: ready in 500 ms') }
$fake = New-FakeMonitor -Rules $rules
$run = Invoke-Self $fake @((New-Item2 'restart' @('restart after 60s', 'expect log ^game: load ok off=1 min',
        'expect count 3 ^boot: ready', 'expect count 0 straggler', 'restart')))
Assert-Self 'restart after' ($run.Code -eq 0) (Get-Reasons $run)
$resetAt = @(for ($i = 0; $i -lt $fake.Sent.Count; $i++) { if ($fake.Sent[$i] -eq '<reset>') { $fake.SentAt[$i] } })
Assert-Self 'restart after: 20 s until the sleep plus 60 s' ($resetAt[1] - $resetAt[0] -ge 80000) "$($resetAt -join ',')"

# too long "restart after": a clear message, nothing sent
$fake = New-FakeMonitor
$run = Invoke-Self $fake @((New-Item2 'long' @('restart after 3600s')))
Assert-Self 'restart after 3600s: refused before anything is sent' ($run.Code -eq 1 -and $fake.Sent.Count -eq 0) (Get-Reasons $run)

# nolog for, count
$rules = @{ '>M' = @(@{ text = 'oops'; after = 2000 }) }
$run = Invoke-Self (New-FakeMonitor -Rules $rules) @((New-Item2 'nolog' @('press M', 'expect nolog oops for 3s')),
    (New-Item2 'count' @('press M', 'expect count 2 ^boot: ready')),
    (New-Item2 'starterr' @('wait 1s')))
Assert-Self 'nolog for' ($run.Results[0].Reason.StartsWith('a log line matches that must not')) (Get-Reasons $run)
Assert-Self 'count' ($run.Results[1].Reason -eq 'counted 1 matching lines') (Get-Reasons $run)
$run = Invoke-Self (New-FakeMonitor -Rules @{ boot = @('game: level=4 (stored)', 'game: load none', 'boot: ready') }) @($missing)
Assert-Self 'start check: grade' ($run.Results[0].Step -eq '(Start)' -and $run.Results[0].Expected -eq 'game: level=0 (default)') (Get-Reasons $run)

# "expect nolog ... for" ends in board time: a line right after the window does not count, however long the queries take
$rules = @{ '>M' = @('game: arrived', @{ text = 'ui: result end'; after = 4600 }) }
$run = Invoke-Self (New-FakeMonitor -Rules $rules) @((New-Item2 'window' @('press M', 'expect log ^game: arrived',
        'expect nolog ^ui: result end for 4s', 'expect log ^ui: result end')))
Assert-Self 'nolog for: the window ends in board time' ($run.Code -eq 0) (Get-Reasons $run)

# a press whose line is lost needs no answer
$rules = @{ '>M' = @(@{ text = '> err command unbekannt (1 Zeichen)' }) }
$run = Invoke-Self (New-FakeMonitor -Rules $rules) @((New-Item2 'lostpress' @('press M', 'cmd time speed 0', 'expect log ^> ok time speed 0')))
Assert-Self 'press: no answer required' ($run.Code -eq 0) (Get-Reasons $run)

# "where": the number of the same line
$op = [pscustomobject]@{ Field = 'hp'; WhereOp = '>='; Number = '59' }
Assert-Self 'where holds' (Test-HilWhere 'alive hp=60.5 x' $op)
Assert-Self 'where: no plain number, other field' (-not (Test-HilWhere 'xhp=99 hp=09:12 hp=10' $op))

if ($script:Bad -gt 0) {
    Write-Host "[hil-selftest] FEHLER: $($script:Bad) von $($script:Total) Pruefungen" -ForegroundColor Red
    exit 1
}
Write-Host "[hil-selftest] OK: $($script:Total) Pruefungen" -ForegroundColor Green
exit 0
