<#
.SYNOPSIS
    PoC 2 test on the device: egg, hatching, action menu, status view, display off and light sleep with the
    catch-up of the pet after the wake, until the ghost, reset; checks every step against the log of the board.

.DESCRIPTION
    Drives the running firmware through the serial commands (">R", ">M", ">L+R 5s", "wake", see src/commands.h) and
    checks the answers in the log, only through the debugMonitor (tools\ps\dbgmon.ps1). The script itself does not
    open a COM port. It SENDS to the board (send, mark): run it yourself, with the debugMonitor running and the
    board of this project attached (board: own). The test takes about 5 minutes (the pet needs 167.1 s from the egg
    to the ghost; with -SkipGhost about 2 minutes).

    The pet timeline (src/core/pet/pet.cpp): egg 5000 ms, hatching 2100 ms, then 16 entries of 10000 ms (baby,
    child, teen, adult normal, tired, hungry, sick, bored, dirty, sleeping, eating, bath, medicine, refuse,
    evolution, grand), then the ghost. The expected picture at any time since the start of the pet is worked out
    from that table (Get-PetAt); times closer than ToleranceMs to a change accept both pictures.

    Steps (each prints OK or FEHLER with its duration):
      0  handshake (monitor reachable, board own and connected), mark "test poc2 start"
      1  reboot (skipped with -NoReboot) -> "game: PoC 2 started, screen=EGG_CAT idle=<n> s" (n = idle time)
      2  eggs once round (>R x3), >M -> "ui: M -> ROOM pet=CAT_EGG" (time zero of the pet)
      3  hatching 5000 ms and the baby 7100 ms after time zero ("game: pet=... screen=ROOM")
      4  action menu: open, round with R, back with L, entry (no effect), BACK
      5  the pet runs on in the menu: open the menu shortly before the next change, "game: pet=... screen=MENU_PLAY"
      6  status view: >L -> STATUS, >R -> ROOM
      7  idle: "ui: idle -> DISPLAY_OFF" and "power: sleep (idle n s)", n seconds after the last press
      8  asleep for -SleepWaitS seconds, "wake" over the serial port -> "power: wake after .. s (uart)",
         "game: catch-up .. s, .. steps -> <picture> (<state>)" (picture checked against the time since time zero),
         "ui: wake -> ROOM"
      9  asleep again, wait until 3 s after the end of the timeline, "wake": the catch-up must give CAT_GHOST
         (skipped with -SkipGhost)
     10  reset: >L+R 5s -> "ui: L+R 5s -> EGG_CAT (reset)" (skipped with -SkipGhost: the pet is not at its end), eggs once round
     11  no warn/error lines of the board since the start mark

    Every wait starts after the id of the last consumed line (wait --after), so there are no races.
    The wait for a pattern fails at once if the board logs an error line (--fail-on-error).

    Exit code: 0 = PASS, 1 = FAIL (a step failed), 2 = monitor not reachable or board not own/connected.

.PARAMETER NoReboot
    Skip the reboot (step 1). The firmware must show the egg selection EGG_CAT (no pet) then, else abort. The idle
    time is not in the log then: it is taken from -IdleS.

.PARAMETER IdleS
    Idle time of the firmware in seconds (APP_IDLE_TIMEOUT_S), only used with -NoReboot. Default 20.

.PARAMETER SleepWaitS
    Seconds the device stays asleep before the first wake (step 8). Default 30.

.PARAMETER SkipGhost
    Skip steps 9 and 10 (the long wait until the ghost and the reset).

.PARAMETER BootTimeoutS
    Seconds to wait for the start line after the reboot (the first time sync may block). Default 20.

.PARAMETER StepTimeoutS
    Seconds to wait for the answer to a command. Default 3.

.PARAMETER ToleranceMs
    Allowed deviation of the board time stamps from the timeline of the pet (hatching, changes, catch-up). Default 150.

.PARAMETER IdleToleranceMs
    Allowed deviation of the idle time and of the hold time. Default 500.

.PARAMETER ClockToleranceMs
    Allowed deviation between the time stamps of the board and the clock of this computer over the sleep (a check that
    the time stamps of the board go on during the light sleep). Default 3000.

.EXAMPLE
    .\tools\ps\test-poc2.ps1
.EXAMPLE
    .\tools\ps\test-poc2.ps1 -SkipGhost -SleepWaitS 20
#>
[CmdletBinding()]
param(
    [switch]$NoReboot,
    [int]$IdleS = 20,
    [double]$SleepWaitS = 30,
    [switch]$SkipGhost,
    [double]$BootTimeoutS = 20,
    [double]$StepTimeoutS = 3,
    [int]$ToleranceMs = 150,
    [int]$IdleToleranceMs = 500,
    [int]$ClockToleranceMs = 3000
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$script:Dbgmon = Join-Path $PSScriptRoot 'dbgmon.ps1'
$script:Cursor = [int64]0       # id of the last consumed line: waits start after it
$script:StartId = [int64]0      # id of the start mark
$script:LastLine = $null        # last line returned by Wait-Line
$script:Failed = $false
$script:StepCount = 0

# Pet timeline (src/core/pet/pet.h, pet.cpp), milliseconds since the pet was started.
$script:EggMs = 5000
$script:HatchMs = 2100
$script:GrowMs = 10000
$script:GrowStates = @(
    @('BABY', 'NORMAL'), @('CHILD', 'NORMAL'), @('TEEN', 'NORMAL'),
    @('ADULT', 'NORMAL'), @('ADULT', 'TIRED'), @('ADULT', 'HUNGRY'), @('ADULT', 'SICK'), @('ADULT', 'BORED'), @('ADULT', 'DIRTY'),
    @('ADULT', 'SLEEPING'), @('ADULT', 'EATING'), @('ADULT', 'BATH'), @('ADULT', 'MEDICINE'), @('ADULT', 'REFUSE'), @('ADULT', 'EVOLUTION'),
    @('GRAND', 'NORMAL')
)
$script:TimeToEndMs = $script:EggMs + $script:HatchMs + $script:GrowStates.Count * $script:GrowMs   # 167100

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
    $script:LastLine = $line
    return $line
}

# Text of a line, trimmed.
function Get-LineText {
    param($Line)
    return ([string](Get-Prop $Line 'text')).Trim()
}

# Board time stamp of a line in ms, or $null.
function Get-DeviceMs {
    param($Line)
    $v = Get-Prop $Line 'device_ms'
    if ($null -eq $v -or "$v" -eq '') { return $null }
    return [int64]$v
}

# Board time stamp of a line; throws if the line has none (the test cannot work without).
function Get-RequiredDeviceMs {
    param($Line, [string]$What)
    $v = Get-DeviceMs $Line
    if ($null -eq $v) { throw ('no board time stamp on the line of {0}' -f $What) }
    return $v
}

# ---- the pet timeline ----------------------------------------------------------------------------

# Picture name and state name of the pet ms after its start: @{ Image = 'CAT_ADULT_SICK'; State = 'PET_SICK' }.
function Get-PetAt {
    param([int64]$Ms)
    if ($Ms -lt $script:EggMs) { return [pscustomobject]@{ Image = 'CAT_EGG'; State = 'PET_EGG' } }
    if ($Ms -lt $script:EggMs + $script:HatchMs) { return [pscustomobject]@{ Image = 'CAT_EGG_HATCH'; State = 'PET_EGG_HATCH' } }
    $k = [int][math]::Floor(($Ms - $script:EggMs - $script:HatchMs) / $script:GrowMs)
    if ($k -ge $script:GrowStates.Count) { return [pscustomobject]@{ Image = 'CAT_GHOST'; State = 'PET_DEAD_GHOST' } }
    $e = $script:GrowStates[$k]
    return [pscustomobject]@{ Image = ('CAT_{0}_{1}' -f $e[0], $e[1]); State = ('PET_{0}' -f $e[1]) }
}

# "CAT_ADULT_SICK (PET_SICK)" of the pictures that are right ms after the start (two of them near a change).
function Get-AcceptableTexts {
    param([int64]$Ms, [int]$Tol)
    $texts = New-Object System.Collections.Generic.List[string]
    foreach ($m in @(([math]::Max([int64]0, $Ms - $Tol)), ($Ms + $Tol))) {
        $p = Get-PetAt $m
        $t = '{0} ({1})' -f $p.Image, $p.State
        if (-not $texts.Contains($t)) { $texts.Add($t) }
    }
    return $texts.ToArray()
}

# The first change of the pet after Ms (time since its start), or $null after the last one.
function Get-NextChangeAfter {
    param([int64]$Ms)
    $t = [int64]$script:EggMs
    if ($Ms -lt $t) { return $t }
    $t += $script:HatchMs
    if ($Ms -lt $t) { return $t }
    for ($i = 0; $i -lt $script:GrowStates.Count; $i++) {
        $t += $script:GrowMs
        if ($Ms -lt $t) { return $t }
    }
    return $null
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

# Sends a command and waits for the answer line (exact text); returns the line.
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

# Checks that the board time between two lines is expectedMs +- Tol (skipped without time stamps).
function Assert-Distance {
    param([string]$What, $From, $To, [int64]$ExpectedMs, [int]$Tol)
    $a = Get-DeviceMs $From
    $b = Get-DeviceMs $To
    if ($null -eq $a -or $null -eq $b) {
        Write-Host ('          (no board time stamp: distance of {0} not checked)' -f $What) -ForegroundColor Yellow
        return
    }
    $d = $b - $a
    if ([math]::Abs($d - $ExpectedMs) -gt $Tol) {
        throw ('{0}: {1} ms apart, expected {2} +- {3} ms' -f $What, $d, $ExpectedMs, $Tol)
    }
}

# Wakes the sleeping device with the line "wake" over the serial port (its first characters are lost) and checks the
# wake and the catch-up. Returns the catch-up line. ExpectGhost: the picture must be the ghost.
function Invoke-WakeCheck {
    param($SleepLine, [bool]$ExpectGhost)
    Send-Board 'wake'
    $wakeLine = Wait-Line '^power: wake after \d+\.\d s \(uart\)$' ($StepTimeoutS + 3)
    $catchLine = Wait-Line '^game: catch-up \d+\.\d s, \d+ steps -> \S+ \(\S+\)$' $StepTimeoutS
    $m = [regex]::Match((Get-LineText $catchLine), '^game: catch-up (\d+\.\d) s, (\d+) steps -> (\S+) \((\S+)\)$')
    if (-not $m.Success) { throw ('catch-up line not readable: {0}' -f (Get-LineText $catchLine)) }
    $got = '{0} ({1})' -f $m.Groups[3].Value, $m.Groups[4].Value

    # The time stamps of the board must go on during the sleep: compare with the clock of this computer.
    $elapsed = (Get-RequiredDeviceMs $catchLine 'the catch-up') - $script:T0Ms
    $hostElapsed = $script:T0Watch.ElapsedMilliseconds
    if ([math]::Abs($elapsed - $hostElapsed) -gt $ClockToleranceMs) {
        throw ('board time since the start of the pet: {0} ms, clock of this computer: {1} ms (more than {2} ms apart: ' +
               'do the time stamps of the board stop in the light sleep?)') -f $elapsed, $hostElapsed, $ClockToleranceMs
    }
    # "wake after" is the time since the start of the sleep.
    $wm = [regex]::Match((Get-LineText $wakeLine), '^power: wake after (\d+\.\d) s')
    $slept = (Get-RequiredDeviceMs $wakeLine 'the wake') - (Get-RequiredDeviceMs $SleepLine 'the sleep')
    $reported = [double]::Parse($wm.Groups[1].Value, [System.Globalization.CultureInfo]::InvariantCulture) * 1000
    if ([math]::Abs($slept - $reported) -gt 1000) {
        throw ('wake after {0} s, but the board time stamps are {1} ms apart' -f $wm.Groups[1].Value, $slept)
    }

    $ok = @(Get-AcceptableTexts $elapsed $ToleranceMs)
    if ($ExpectGhost) {
        if ($got -cne 'CAT_GHOST (PET_DEAD_GHOST)') {
            throw ('expected CAT_GHOST (PET_DEAD_GHOST), got "{0}" ({1} ms after the start of the pet)' -f $got, $elapsed)
        }
    } elseif ($ok -cnotcontains $got) {
        throw ('catch-up gives "{0}", expected {1} for {2} ms after the start of the pet' -f $got, ($ok -join ' or '), $elapsed)
    }
    Wait-Line (Get-ExactRegex 'ui: wake -> ROOM') $StepTimeoutS | Out-Null
    return $catchLine
}

# ---- main ----------------------------------------------------------------------------------------

$swAll = [System.Diagnostics.Stopwatch]::StartNew()
Push-Location -LiteralPath $repoRoot
try {
    Write-Host 'PoC 2 test: egg, hatching, menu, status, light sleep with catch-up, ghost, reset' -ForegroundColor Cyan

    # 0. handshake: monitor reachable, board of this project attached
    $hs = Invoke-Dbg @('handshake', '--known', '0.6.2', '--json')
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

    $script:StartId = Add-Mark 'test poc2 start'
    $script:Cursor = $script:StartId

    # 1. defined start; the idle time of the firmware comes from the start line
    $script:IdleS = $IdleS
    if ($NoReboot) {
        Invoke-Step ('start: screen EGG_CAT without a pet (no reboot), idle time {0} s from -IdleS' -f $IdleS) {
            Wait-Line '^alive #\d+ .*screen=EGG_CAT pet=-( |$)' 4 | Out-Null
        }
    } else {
        Invoke-Step 'start: reboot, "game: PoC 2 started, screen=EGG_CAT idle=<n> s"' {
            Send-Board 'reboot'
            $line = Wait-Line '^game: PoC 2 started, screen=EGG_CAT idle=\d+ s$' $BootTimeoutS
            $m = [regex]::Match((Get-LineText $line), 'idle=(\d+) s$')
            $script:IdleS = [int]$m.Groups[1].Value
            Write-Host ('          idle time of the firmware: {0} s' -f $script:IdleS)
        }
    }

    # 2. eggs once round, pick the cat egg: time zero of the pet
    Invoke-Step 'eggs once round (>R x3: DOG, OWL, CAT)' { Test-EggsRound }
    $script:T0Line = $null
    $script:T0Ms = [int64]0
    $script:T0Watch = [System.Diagnostics.Stopwatch]::StartNew()
    Invoke-Step 'cat egg: >M -> ROOM pet=CAT_EGG (time zero of the pet)' {
        $script:T0Line = Test-Button '>M' 'ui: M -> ROOM pet=CAT_EGG'
        $script:T0Ms = Get-RequiredDeviceMs $script:T0Line 'the start of the pet'
        $script:T0Watch = [System.Diagnostics.Stopwatch]::StartNew()
    }

    # 3. hatching after 5000 ms, the baby after 7100 ms
    Invoke-Step 'hatching: CAT_EGG_HATCH 5000 ms after the start' {
        $line = Wait-Line (Get-ExactRegex 'game: pet=CAT_EGG_HATCH (PET_EGG_HATCH) screen=ROOM') 8
        Assert-Distance 'hatching' $script:T0Line $line 5000 $ToleranceMs
    }
    Invoke-Step 'baby: CAT_BABY_NORMAL 7100 ms after the start' {
        $line = Wait-Line (Get-ExactRegex 'game: pet=CAT_BABY_NORMAL (PET_NORMAL) screen=ROOM') 6
        Assert-Distance 'baby' $script:T0Line $line 7100 $ToleranceMs
    }

    # 4. action menu: open, round with R, back with L, entry without effect, BACK
    Invoke-Step 'action menu: open, once round with R, L back, entry without effect, BACK' {
        Test-Button '>M' 'ui: M -> MENU_PLAY' | Out-Null
        foreach ($e in 'FEED', 'CLEAN', 'BATH', 'MEDICINE', 'BACK', 'PLAY') {
            Test-Button '>R' ('ui: R -> MENU_' + $e) | Out-Null
        }
        Test-Button '>L' 'ui: L -> MENU_BACK' | Out-Null
        Test-Button '>L' 'ui: L -> MENU_MEDICINE' | Out-Null
        Test-Button '>M' 'ui: M -> MENU_MEDICINE (no effect) -> ROOM' | Out-Null
        Test-Button '>M' 'ui: M -> MENU_PLAY' | Out-Null
        Test-Button '>L' 'ui: L -> MENU_BACK' | Out-Null
        Test-Button '>M' 'ui: M -> ROOM' | Out-Null
    }

    # 5. the pet runs on in the menu: open the menu shortly before the next change and wait for it there
    Invoke-Step 'the pet runs on in the menu: next change with screen=MENU_PLAY' {
        $now = (Get-RequiredDeviceMs $script:LastLine 'the last answer') - $script:T0Ms
        $next = Get-NextChangeAfter ($now + 1500)
        if ($null -eq $next) { throw 'no change of the pet ahead' }
        $p = Get-PetAt $next
        Test-Button '>M' 'ui: M -> MENU_PLAY' | Out-Null
        $want = 'game: pet={0} ({1}) screen=MENU_PLAY' -f $p.Image, $p.State
        $line = Wait-Line (Get-ExactRegex $want) (($next - $now) / 1000 + 4)
        Assert-Distance 'change in the menu' $script:T0Line $line $next $ToleranceMs
        Test-Button '>M' 'ui: M -> MENU_PLAY (no effect) -> ROOM' | Out-Null
    }

    # 6. status view and back
    Invoke-Step 'status view: >L -> STATUS, >R -> ROOM' {
        Test-Button '>L' 'ui: L -> STATUS' | Out-Null
        Test-Button '>R' 'ui: R -> ROOM' | Out-Null
    }
    $script:LastPressLine = $script:LastLine

    # 7. idle: the display goes off and the device sleeps, idle time after the last press
    $script:SleepLine = $null
    Invoke-Step 'idle: "ui: idle -> DISPLAY_OFF" and "power: sleep (idle n s)" after the idle time' {
        $idleLine = Wait-Line (Get-ExactRegex 'ui: idle -> DISPLAY_OFF') ($script:IdleS + 6)
        Assert-Distance 'idle time' $script:LastPressLine $idleLine ($script:IdleS * 1000) $IdleToleranceMs
        $script:SleepLine = Wait-Line (Get-ExactRegex ('power: sleep (idle {0} s)' -f $script:IdleS)) $StepTimeoutS
    }

    # 8. asleep for a while, wake over the serial port, catch-up
    $script:CatchLine = $null
    Invoke-Step ('sleep {0} s, "wake" over the serial port: power: wake, game: catch-up (picture by the time), ui: wake -> ROOM' -f $SleepWaitS) {
        Start-Sleep -Milliseconds ([int]($SleepWaitS * 1000))
        $script:CatchLine = Invoke-WakeCheck $script:SleepLine $false
    }

    if (-not $SkipGhost) {
        # 9. asleep again until after the end of the timeline, wake, the ghost
        Invoke-Step 'asleep again until 3 s after the end of the timeline, "wake": CAT_GHOST' {
            $sleep2 = Wait-Line (Get-ExactRegex ('power: sleep (idle {0} s)' -f $script:IdleS)) ($script:IdleS + 6)
            $nowMs = (Get-RequiredDeviceMs $sleep2 'the second sleep') - $script:T0Ms
            $waitMs = $script:TimeToEndMs + 3000 - $nowMs
            if ($waitMs -gt 0) {
                Write-Host ('          waiting {0} s (the pet is at {1} ms of {2})' -f [math]::Round($waitMs / 1000, 1), $nowMs, $script:TimeToEndMs)
                Start-Sleep -Milliseconds ([int]$waitMs)
            }
            Invoke-WakeCheck $sleep2 $true | Out-Null
        }

        # 10. reset, eggs once round
        Invoke-Step 'reset: >L+R 5s -> EGG_CAT (reset), 5 s after the command' {
            Send-Board '>L+R 5s'
            $cmdLine = Wait-Line (Get-ExactRegex 'command: hold L+R 5000 ms') $StepTimeoutS
            $resetLine = Wait-Line (Get-ExactRegex 'ui: L+R 5s -> EGG_CAT (reset)') (5 + $StepTimeoutS)
            Assert-Distance 'hold' $cmdLine $resetLine 5000 $IdleToleranceMs
        }
        Invoke-Step 'eggs once round again (>R x3: DOG, OWL, CAT)' { Test-EggsRound }
    }

    # 11. no warnings or errors of the board since the start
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
