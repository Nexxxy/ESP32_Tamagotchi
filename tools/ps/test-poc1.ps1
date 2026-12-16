<#
.SYNOPSIS
    PoC 1 test on the device: walks through the eggs, picks the cat egg, waits until the pet is a ghost,
    resets, walks through the eggs again; checks every step against the log of the board.

.DESCRIPTION
    Drives the running firmware through the serial button commands (">R", ">M", ">L+R 5s", see
    src/commands.h) and checks the answers in the log, only through the debugMonitor (tools\ps\dbgmon.ps1).
    The script itself does not open a COM port. It SENDS to the board (send, mark): run it yourself, with
    the debugMonitor running and the board of this project attached (board: own).

    Steps (each prints OK or FEHLER with its duration):
      0  handshake (monitor reachable, board own and connected), mark "test poc1 start"
      1  reboot (skipped with -NoReboot, then the screen must be EGG_CAT) -> "game: PoC 1 started, screen=EGG_CAT"
      2  eggs once round: >R x3 -> EGG_DOG, EGG_OWL, EGG_CAT
      3  >M -> ROOM pet=CAT_EGG
      4  the 17 ticks of the pet script (pet.cpp kScript) up to CAT_GHOST, text exact, 5000 ms +- ToleranceMs apart
      5  >L+R 5s -> EGG_CAT (reset), 5000 ms +- ToleranceMs after the command
      6  eggs once round again
      7  no warn/error lines of the board since the start mark

    Every wait starts after the id of the last consumed line (wait --after), so there are no races.
    The wait for a pattern fails at once if the board logs an error line (--fail-on-error).

    Exit code: 0 = PASS, 1 = FAIL (a step failed), 2 = monitor not reachable or board not own/connected.

.PARAMETER NoReboot
    Skip the reboot (step 1). The firmware must show the egg selection EGG_CAT (no pet) then, else abort.

.PARAMETER TickTimeoutS
    Seconds to wait for each tick of the pet (the game tick is 5 s). Default 8.

.PARAMETER BootTimeoutS
    Seconds to wait for the start line after the reboot (the first time sync may block). Default 20.

.PARAMETER StepTimeoutS
    Seconds to wait for the answer to a button command. Default 3.

.PARAMETER ToleranceMs
    Allowed deviation of the board time stamps from 5000 ms (tick distance, hold time). Default 100.

.EXAMPLE
    .\tools\ps\test-poc1.ps1
.EXAMPLE
    .\tools\ps\test-poc1.ps1 -NoReboot -ToleranceMs 200
#>
[CmdletBinding()]
param(
    [switch]$NoReboot,
    [double]$TickTimeoutS = 8,
    [double]$BootTimeoutS = 20,
    [double]$StepTimeoutS = 3,
    [int]$ToleranceMs = 100
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$script:Dbgmon = Join-Path $PSScriptRoot 'dbgmon.ps1'
$script:Cursor = [int64]0       # id of the last consumed line: waits start after it
$script:StartId = [int64]0      # id of the start mark
$script:Failed = $false
$script:StepCount = 0

# ---- calling dbgmon ------------------------------------------------------------------------------

# Runs dbgmon.ps1 with the arguments; returns Code, Out (stdout lines) and Err (stderr lines).
function Invoke-Dbg {
    param([string[]]$DbgArgs)
    $prev = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $global:LASTEXITCODE = 0
        $all = @(& $script:Dbgmon @DbgArgs 2>&1)
        $code = $global:LASTEXITCODE
    } finally {
        $ErrorActionPreference = $prev
    }
    $out = New-Object System.Collections.Generic.List[string]
    $err = New-Object System.Collections.Generic.List[string]
    foreach ($item in $all) {
        if ($item -is [System.Management.Automation.ErrorRecord]) { $err.Add([string]$item) } else { $out.Add([string]$item) }
    }
    if ($null -eq $code) { $code = 0 }
    return [pscustomobject]@{ Code = [int]$code; Out = $out.ToArray(); Err = $err.ToArray() }
}

# Property of a parsed JSON object or $null (StrictMode safe).
function Get-Prop {
    param($Object, [string]$Name)
    if ($null -eq $Object) { return $null }
    $p = $Object.PSObject.Properties[$Name]
    if ($null -eq $p) { return $null }
    return $p.Value
}

# Parses the JSON output of dbgmon (one object per line, or one object); returns the objects.
function ConvertFrom-DbgJson {
    param([string[]]$Lines)
    $objects = New-Object System.Collections.Generic.List[object]
    foreach ($l in $Lines) {
        if ([string]::IsNullOrWhiteSpace($l)) { continue }
        try { $objects.Add(($l | ConvertFrom-Json)) } catch { }
    }
    return $objects.ToArray()
}

function Format-Failure {
    param($Result)
    $msg = ($Result.Err -join ' ').Trim()
    if ($msg -eq '') { $msg = ($Result.Out -join ' ').Trim() }
    return ('dbgmon exit {0}: {1}' -f $Result.Code, $msg)
}

# Regex that matches exactly this text.
function Get-ExactRegex {
    param([string]$Text)
    return '^' + [regex]::Escape($Text) + '$'
}

# Writes a marker into the history; returns its line id.
function Add-Mark {
    param([string]$Text)
    $r = Invoke-Dbg @('mark', '--json', $Text)
    if ($r.Code -ne 0) { throw (Format-Failure $r) }
    $o = @(ConvertFrom-DbgJson $r.Out)
    if ($o.Count -eq 0) { throw 'mark: no JSON answer' }
    $line = Get-Prop $o[0] 'line'
    if ($null -eq $line) { $line = $o[0] }
    $id = Get-Prop $line 'id'
    if ($null -eq $id) { throw 'mark: answer without line id' }
    return [int64]$id
}

# Sends text to the board; the next waits start after the line of the sent text.
function Send-Board {
    param([string]$Text)
    $r = Invoke-Dbg @('send', '--json', $Text)
    if ($r.Code -ne 0) { throw ('send "{0}": {1}' -f $Text, (Format-Failure $r)) }
    $o = @(ConvertFrom-DbgJson $r.Out)
    if ($o.Count -eq 0) { throw 'send: no JSON answer' }
    $line = Get-Prop $o[0] 'line'
    if ($null -eq $line) { $line = $o[0] }
    $id = Get-Prop $line 'id'
    if ($null -eq $id) { throw 'send: answer without line id' }
    $script:Cursor = [int64]$id
}

# Waits for the first line after the cursor whose text matches Pattern (regex); moves the cursor to it.
# Returns the line (id, text, device_ms, ...). Throws on timeout, error line or a dbgmon problem.
function Wait-Line {
    param([string]$Pattern, [double]$TimeoutS)
    $t = $TimeoutS.ToString('0.0##', [System.Globalization.CultureInfo]::InvariantCulture)
    $r = Invoke-Dbg @('wait', '--json', '--fail-on-error', '--after', [string]$script:Cursor, '--timeout', $t, $Pattern)
    $o = @(ConvertFrom-DbgJson $r.Out)
    $result = $null
    if ($o.Count -gt 0) { $result = Get-Prop $o[0] 'result' }
    if ($null -eq $result) {
        if ($r.Code -eq 0) { throw 'wait: answer without result' }
        throw (Format-Failure $r)
    }
    $line = Get-Prop $o[0] 'line'
    if ($result -eq 'timeout') { throw ('timeout after {0} s waiting for /{1}/' -f $t, $Pattern) }
    if ($result -eq 'fail') {
        $text = if ($null -ne $line) { Get-Prop $line 'text' } else { '?' }
        throw ('error line of the board while waiting for /{0}/: {1}' -f $Pattern, $text)
    }
    if ($result -ne 'match' -or $null -eq $line) { throw ('wait: unexpected result "{0}"' -f $result) }
    $script:Cursor = [int64](Get-Prop $line 'id')
    return $line
}

# Board time stamp of a line in ms, or $null.
function Get-DeviceMs {
    param($Line)
    $v = Get-Prop $Line 'device_ms'
    if ($null -eq $v -or "$v" -eq '') { return $null }
    return [int64]$v
}

# ---- steps ---------------------------------------------------------------------------------------

# Runs a step: prints OK or FEHLER with the duration. After a failed step the following ones are skipped.
function Invoke-Step {
    param([string]$Name, [scriptblock]$Body)
    if ($script:Failed) { return }
    $script:StepCount++
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    try {
        & $Body
        $sw.Stop()
        Write-Host ('  OK      {0} ({1} ms)' -f $Name, $sw.ElapsedMilliseconds) -ForegroundColor Green
    } catch {
        $sw.Stop()
        $script:Failed = $true
        Write-Host ('  FEHLER  {0} ({1} ms)' -f $Name, $sw.ElapsedMilliseconds) -ForegroundColor Red
        Write-Host ('          {0}' -f $_.Exception.Message) -ForegroundColor Red
    }
}

# Sends a button command and waits for the "ui:" answer line; returns the line.
function Test-Button {
    param([string]$Command, [string]$Expected)
    Send-Board $Command
    return (Wait-Line (Get-ExactRegex $Expected) $StepTimeoutS)
}

# The eggs once round: R, R, R from the cat egg (dog, owl, cat).
function Test-EggsRound {
    Test-Button '>R' 'ui: R -> EGG_DOG' | Out-Null
    Test-Button '>R' 'ui: R -> EGG_OWL' | Out-Null
    Test-Button '>R' 'ui: R -> EGG_CAT' | Out-Null
}

# Expected "ui: tick" texts of the pet script (kScript in src/core/pet/pet.cpp, picture names and state names).
function Get-ExpectedTicks {
    $ticks = New-Object System.Collections.Generic.List[string]
    foreach ($stage in 'BABY', 'CHILD', 'TEEN') { $ticks.Add(('CAT_{0}_NORMAL (PET_NORMAL)' -f $stage)) }
    foreach ($state in 'NORMAL', 'TIRED', 'HUNGRY', 'SICK', 'BORED', 'DIRTY', 'SLEEPING', 'EATING', 'BATH', 'MEDICINE', 'REFUSE', 'EVOLUTION') {
        $ticks.Add(('CAT_ADULT_{0} (PET_{0})' -f $state))
    }
    $ticks.Add('CAT_GRAND_NORMAL (PET_NORMAL)')
    $ticks.Add('CAT_GHOST (PET_DEAD_GHOST)')
    return $ticks.ToArray()
}

# Checks that the board time between two lines is expectedMs +- ToleranceMs (skipped without time stamps).
function Assert-Distance {
    param([string]$What, $From, $To, [int]$ExpectedMs)
    $a = Get-DeviceMs $From
    $b = Get-DeviceMs $To
    if ($null -eq $a -or $null -eq $b) {
        Write-Host ('          (no board time stamp: distance of {0} not checked)' -f $What) -ForegroundColor Yellow
        return
    }
    $d = $b - $a
    if ([math]::Abs($d - $ExpectedMs) -gt $ToleranceMs) {
        throw ('{0}: {1} ms apart, expected {2} +- {3} ms' -f $What, $d, $ExpectedMs, $ToleranceMs)
    }
}

# ---- main ----------------------------------------------------------------------------------------

$swAll = [System.Diagnostics.Stopwatch]::StartNew()
Push-Location -LiteralPath $repoRoot
try {
    Write-Host 'PoC 1 test: eggs, cat egg, until ghost, reset, eggs' -ForegroundColor Cyan

    # 0. handshake: monitor reachable, board of this project attached
    $hs = Invoke-Dbg @('handshake', '--known', '0.6.0', '--json')
    if ($hs.Code -eq 3) {
        Write-Host 'Kein debugMonitor erreichbar (Exit 3). Monitor starten und Board anstecken, dann erneut aufrufen.' -ForegroundColor Red
        exit 2
    }
    if ($hs.Code -ne 0) {
        Write-Host ('handshake fehlgeschlagen: ' + (Format-Failure $hs)) -ForegroundColor Red
        exit 2
    }
    $hsObj = @(ConvertFrom-DbgJson $hs.Out)
    $project = if ($hsObj.Count -gt 0) { Get-Prop $hsObj[0] 'project' } else { $null }
    if ($hsObj.Count -gt 0 -and (Get-Prop $hsObj[0] 'spec_changed') -eq $true) {
        Write-Host 'Achtung: Version des debugMonitors geaendert (spec_changed). Spec und CLAUDE.md pruefen.' -ForegroundColor Yellow
    }
    if ($null -eq $project) {
        Write-Host 'Handshake ohne Projekt: .dbgmon.json nicht gefunden (aus dem Repo-Ordner aufrufen).' -ForegroundColor Red
        exit 2
    }
    $board = Get-Prop $project 'board'
    $state = Get-Prop $project 'state'
    if ($board -ne 'own') {
        Write-Host ('Board ist nicht dieses Projekts (board: {0}). Abbruch, nichts gesendet.' -f $board) -ForegroundColor Red
        exit 2
    }
    if ($state -ne 'connected') {
        Write-Host ('Port nicht verbunden (state: {0}). Abbruch, nichts gesendet.' -f $state) -ForegroundColor Red
        exit 2
    }
    Write-Host ('  Projekt {0}, board: {1}, state: {2}' -f (Get-Prop $project 'name'), $board, $state)

    $script:StartId = Add-Mark 'test poc1 start'
    $script:Cursor = $script:StartId

    # 1. defined start
    if ($NoReboot) {
        Invoke-Step 'start: screen EGG_CAT without a pet (no reboot)' {
            Wait-Line '^alive #\d+ .*screen=EGG_CAT pet=-( |$)' 4 | Out-Null
        }
    } else {
        Invoke-Step 'start: reboot, "game: PoC 1 started, screen=EGG_CAT"' {
            Send-Board 'reboot'
            Wait-Line (Get-ExactRegex 'game: PoC 1 started, screen=EGG_CAT') $BootTimeoutS | Out-Null
        }
    }

    # 2. eggs once round
    Invoke-Step 'eggs once round (>R x3: DOG, OWL, CAT)' { Test-EggsRound }

    # 3. pick the cat egg
    $script:RoomLine = $null
    Invoke-Step 'cat egg: >M -> ROOM pet=CAT_EGG' {
        $script:RoomLine = Test-Button '>M' 'ui: M -> ROOM pet=CAT_EGG'
    }

    # 4. wait for the ghost: the ticks, text exact and 5000 ms apart
    $expected = @(Get-ExpectedTicks)
    $script:LastTick = $script:RoomLine
    $previous = $script:RoomLine
    for ($i = 0; $i -lt $expected.Count; $i++) {
        $want = 'ui: tick pet=' + $expected[$i]
        $name = ('tick {0}/{1}: {2}' -f ($i + 1), $expected.Count, $expected[$i])
        Invoke-Step $name {
            $line = Wait-Line '^ui: tick pet=' $TickTimeoutS
            $got = ([string](Get-Prop $line 'text')).Trim()
            if ($got -cne $want) { throw ('expected "{0}", got "{1}"' -f $want, $got) }
            Assert-Distance 'tick' $previous $line 5000
            $script:LastTick = $line
        }
        $previous = $script:LastTick
    }

    # 5. reset: L+R held for 5 s
    Invoke-Step 'reset: >L+R 5s -> EGG_CAT (reset), 5 s after the command' {
        Send-Board '>L+R 5s'
        $cmdLine = Wait-Line (Get-ExactRegex 'command: hold L+R 5000 ms') $StepTimeoutS
        $resetLine = Wait-Line (Get-ExactRegex 'ui: L+R 5s -> EGG_CAT (reset)') (5 + $StepTimeoutS)
        Assert-Distance 'hold' $cmdLine $resetLine 5000
    }

    # 6. eggs once round again
    Invoke-Step 'eggs once round again (>R x3: DOG, OWL, CAT)' { Test-EggsRound }

    # 7. no warnings or errors of the board since the start
    Invoke-Step 'no warn/error lines of the board since the start' {
        $r = Invoke-Dbg @('lines', '--json', '--after', [string]$script:StartId, '--level', 'warn', '--last', '1000')
        if ($r.Code -ne 0) { throw (Format-Failure $r) }
        $bad = New-Object System.Collections.Generic.List[string]
        foreach ($o in @(ConvertFrom-DbgJson $r.Out)) {
            $records = Get-Prop $o 'lines'
            if ($null -eq $records) { $records = @($o) }
            foreach ($rec in @($records)) {
                if ((Get-Prop $rec 'source') -eq 'system') { continue }
                $bad.Add(('#{0} {1} {2}' -f (Get-Prop $rec 'id'), ([string](Get-Prop $rec 'level')).ToUpper(), (Get-Prop $rec 'text')))
            }
        }
        if ($bad.Count -gt 0) { throw ("{0} warn/error line(s):`n          {1}" -f $bad.Count, ($bad -join "`n          ")) }
    }
} catch {
    $script:Failed = $true
    Write-Host ('FEHLER  {0}' -f $_.Exception.Message) -ForegroundColor Red
} finally {
    Pop-Location
}

$swAll.Stop()
$seconds = [math]::Round($swAll.Elapsed.TotalSeconds, 1)
if ($script:Failed) {
    Write-Host ('FAIL ({0} s)' -f $seconds) -ForegroundColor Red
    exit 1
}
Write-Host ('PASS ({0} s, {1} steps)' -f $seconds, $script:StepCount) -ForegroundColor Green
exit 0
