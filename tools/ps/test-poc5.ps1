<#
.SYNOPSIS
    PoC 5 test on the device: the food menu, the cake, the day care (question, scene, lock code, box "remaining time", display off,
    pick-up, end after the maximum duration, end of the life) and the night (lamp off and on, night sleep, feeding and day care at
    night), all with the three buttons (virtual buttons over the serial console), checked against the log of the board and against
    the PC simulator.

.DESCRIPTION
    Drives the running firmware through the serial commands (">M", ">R", ">L", ">L+R 6s", ">M 6s" of src/commands.cpp for the buttons, "time
    warp", "time run", "set", "get", "act" of the game console of src/core/console) and checks the answers in the log, only through
    the debugMonitor (tools\ps\dbgmon.ps1). The script itself does not open a COM port. It SENDS to the board (send, mark): run it
    yourself, with the debugMonitor running and the board of this project attached (board: own). The test takes about 8 minutes
    (plus -NightPauseS three times).

    The game clock stands still (factor 0) from the start of the first life, every game minute is by command ("time warp"): the
    numbers do not depend on the real time. The results run in real time as in PoC 4 (the pet walks to the room of the action, the
    result of 5 s or a refusal of 2 s starts at "game: arrived current_room=<room>"); the box "remaining time" of the day care
    scene is a result of 5 s in Home. A virtual button is an immediate press (no release): the rule "a single press counts on
    release" belongs to the real buttons (PC simulator, tests of //tools/fw:test). The first life starts at the constants of
    h/app_config.h (APP_GAME_START_CLOCK 10:00, APP_GAME_SEED 1; both must be fixed values, the simulator replay needs them); later
    lives start by the console ("start seed=1 stufe=normal uhr=<hh:mm>") or from the egg selection.

    The log lines of the screen machine are what the test checks ("ui: M -> MENU_FOOD_CAKE -> ROOM", "ui: L -> DAYCARE code=1/3",
    ...); what the display shows (food menu, question, lock, door note, box "remaining time") is for the eye (-NightPauseS).
    The pet walks through the door at the hand-over and at the pick-up (a few seconds); the buttons do nothing then ("ui: <key>
    ignored (door walk)"), so the test waits for the end of the walk (the alive line with in_transit=0) before it sends the lock
    code or opens a menu.

    Steps (each prints OK or FEHLER with its duration):
      0  handshake (monitor reachable, board own and connected), mark "test poc5 start"
      1  "wake" first, then reboot (skipped with -NoReboot); the owl from the egg selection (>R, >R, >M), "time speed 0"
      2  the owl hatches (CAT_... is OWL_...), the meal through the food menu (M on Feed opens it on the meal, M feeds): the walk to
         the Kitchen, PET_EATING 5 s from the arrival; the owl dies (no care: "time warp 600" stops at the death), L+R held
         (L+R 6 s: "ui: reset confirm", then M 6 s: "ui: M 6s -> EGG_CAT (reset)" starts the egg selection again)
      3  the dog (>L, >L, >M): hatching, the bone through the food menu, death, L+R held
      4  the cat (>M): the hand-over in the egg is refused (cross); hatching; the food menu (opens on the meal, Back leads to the
         action menu on Feed) and the action menu with seven entries; the meal of the cat
      5  the cake: done (Kitchen); refused: too weak and too full at once (cake_weak first), only too full (full), only too weak
         (cake_weak); it wakes a sleeping pet (a nap: woke=1)
      6  the day care question (No: back to the action menu on Daycare; Yes: hand-over), the scene: a wrong code (L, L) and the
         right code before the minimum duration show the box "remaining time" for 5 s ("game: daycare info=<reason> return_in=<hh:mm>",
         "ui: result -> RESULT", the buttons do nothing, "ui: result end -> DAYCARE"); the first press already wrong; the display
         off in the scene (a started code is forgotten, the waking line does not count: L, R, M after it is a whole code); a press
         while the pet walks out through the door ("ui: L ignored (door walk)", no step of the code) and while it walks in again
         after the pick-up (no action menu); the pick-up after the minimum duration ("game: daycare=out by=buttons")
      7  hand-over and pick-up by the console ("by=console"); the end after the maximum duration ("by=max")
      8  the end of the life in the day care: a new life is handed over again and again (600 minutes each, "by=max") up to the
         planned end (minute 24483); in the day care the pet lives on (no angel), the pick-up ends the day care, the next game minute
         brings the angel
      9  the night: a new life at 20:30, hatching, "game: window -> night"; the lamp off ("game: lamp=off") and -NightPauseS pause 1
         (dark room, pet awake), night sleep (CAT_BABY_SLEEPING), the lamp on again and pause 2 (bright room, pet asleep, wakes
         after a few minutes), feeding at night in the Kitchen, the hand-over of a sleeping pet (no waking: woke=0) and pause 3
         (the day care scene at night), the pick-up at night after the minimum duration (awake; the lamp off: it sleeps again at the
         next game minute), the maximum duration over the night up to the morning ("game: daycare=out by=max", "game: lamp=on",
         "game: window -> day")
     10  "time speed 1" (the board runs at factor 1 again); no warn/error lines of the board since the start mark

    Checkpoints: the state of the board ("get", exact numbers) must equal, bit for bit, the answer of "pflege_sim --console"
    (built with bz, schema defaults = the balance of the device) fed with the replay of the life so far: "start seed=<n>
    stufe=normal uhr=<hh:mm>", the "set", "time warp", "time run" and "act ..." commands, and the "act ..." lines of the presses (a
    press counts as "act blick"; refused actions too: the simulator answers "> err act: ..." and nothing changes, as on the
    board). The look at the pet is no state of the balance of the device (the protection "allein" is off), so unlike PoC 4 this
    test does not count the "game: look" lines.

    Every wait starts after the id of the last consumed line (wait --after), so there are no races. The wait for a pattern fails at
    once if the board logs an error line (--fail-on-error). Some assertions look for a line after another one without caring
    about the order of other lines.

    -NightPauseS <n>: three times in step 9 (lamp off, lamp on again, day care at night) the test stops for n seconds, tells in the
    console what to look at on the display (the room dimmed, the lamp, the sleeping pet, the scene) and sends a harmless line
    ("time") every 10 s, so the display does not go off after 20 s without a press or a line. Without it (0) there is no pause.

    -SimOnly runs the whole scenario without a board and without the debugMonitor: nothing is sent, no log is read, no pause; the
    simulator half runs (it builds and starts the simulator), every checkpoint prints the simulator's answers and checks them for
    the values the scenario expects (for example the day care mode). It shows that the replay is consistent.

    Exit code: 0 = PASS, 1 = FAIL (a step failed), 2 = monitor not reachable or board not own/connected.

.PARAMETER NoReboot
    Skip the clean start (step 1: "save erase" and a reset of the board). The firmware must show the egg selection EGG_CAT (no pet) then, else abort.

.PARAMETER BootTimeoutS
    Seconds to wait for the start line after the reboot (the first time sync may block). Default 20.

.PARAMETER StepTimeoutS
    Seconds to wait for the answer to a command. Default 3.

.PARAMETER OverlayToleranceMs
    Allowed deviation of the board time stamps from the length of a result (2000 ms refusal, 5000 ms eating and the box "remaining
    time", measured from the line "game: arrived current_room=<room>" to "ui: result end -> ...") and of the hatching picture
    (about 2100 ms: the animation of the picture decides, visu::petImageDone()). Default 600.

.PARAMETER WalkTimeoutS
    Seconds to wait for the walk of the pet to a room (until "game: arrived current_room=<room>") and for the walk home after a
    result. visu has no fixed length for it (a few seconds; a slow or small pet takes longer; visu gives up after 12 s). Default 15.

.PARAMETER NightPauseS
    Seconds to stop at the three places of the night (see above). Default 0 (no pause).

.PARAMETER SimExe
    The simulator program. Default: bazel-bin\tools\sim\pflege_sim.exe after ".\bz.ps1 build //tools/sim:pflege_sim" (the
    script builds it when -SimExe is not given).

.PARAMETER SimOnly
    Only the simulator half, see above.

.PARAMETER TraceFile
    Appends one line per command sent to the board ("S <text>") and per awaited log line ("W <regex>") in the order of the
    scenario (with -SimOnly: a way to check the regexes against the log of the PC simulator, which runs the same firmware code).

.EXAMPLE
    .\tools\ps\test-poc5.ps1
.EXAMPLE
    .\tools\ps\test-poc5.ps1 -NightPauseS 40
.EXAMPLE
    .\tools\ps\test-poc5.ps1 -SimOnly
#>
[CmdletBinding()]
param(
    [switch]$NoReboot,
    [double]$BootTimeoutS = 20,
    [double]$StepTimeoutS = 3,
    [int]$OverlayToleranceMs = 600,
    [double]$WalkTimeoutS = 15,
    [int]$NightPauseS = 0,
    [string]$SimExe = '',
    [switch]$SimOnly,
    [string]$TraceFile = ''
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$script:Dbgmon = Join-Path $PSScriptRoot 'dbgmon.ps1'
$script:DbgmonKnownVersion = '0.6.4'   # the version of the debugMonitor this script was written against (handshake --known)
$script:Dry = [bool]$SimOnly            # no board, no debugMonitor: the helpers below send and wait for nothing
$script:Cursor = [int64]0       # id of the last consumed line: waits start after it
$script:StartId = [int64]0      # id of the start mark
$script:LastLine = $null        # last line returned by Wait-Line
$script:ActLine = $null         # the "game: act=..." line of the last Test-ResultPicture
$script:Failed = $false
$script:StepCount = 0
$script:BoardTouched = $false   # something was sent to the board (the cleanup must not run before)
$script:SpeedChanged = $false   # a "time speed <n>" was sent and not yet reset to factor 1 (see Reset-BoardSpeed)
$script:SimExePath = ''         # the simulator program (set in the main part)
# The replay of the life for the simulator: the state-changing console commands sent to the board since the "start" (filled by
# Send-Command) and the "act ..." lines of the presses (filled by Send-Key and the callers), in the order the board got them.
$script:Replay = New-Object System.Collections.Generic.List[string]
# The most important minutes of the scenario (the planned end of the life at the standard balance: "gesamt" = 24483).
$script:HandOverCycles = 40     # hand-overs of 600 minutes (maximum duration) from minute 4 on: 4 + 600 * 40 = 24004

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
    if ($script:Dry) { return [int64]0 }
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
    if ($Text -match '^time speed \d') { $script:SpeedChanged = $true }   # reset to $false only when "speed=1" is confirmed
    if ($TraceFile -ne '') { Add-Content -LiteralPath $TraceFile -Value ('S ' + $Text) }
    if ($script:Dry) { return }
    $script:BoardTouched = $true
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

# Resets the board (dbgmon reset: an RTS pulse; the firmware saves nothing then). The mark is the cursor, the waits that follow start after it.
function Reset-Board {
    if ($TraceFile -ne '') { Add-Content -LiteralPath $TraceFile -Value 'S <dbgmon reset>' }
    if ($script:Dry) { return }
    $script:BoardTouched = $true
    $script:Cursor = Add-Mark 'test poc5: dbgmon reset'
    $r = Invoke-Dbg @('reset')
    if ($r.Code -ne 0) { throw ('reset: {0}' -f (Format-Failure $r)) }
}

# Waits for the first line after the cursor whose text matches Pattern (regex); moves the cursor to it.
# Returns the line (id, text, device_ms, ...). Throws on timeout, error line or a dbgmon problem.
function Wait-Line {
    param([string]$Pattern, [double]$TimeoutS)
    if ($TraceFile -ne '') { Add-Content -LiteralPath $TraceFile -Value ('W ' + $Pattern) }
    if ($script:Dry) {
        $script:LastLine = [pscustomobject]@{ id = 0; text = ''; device_ms = $null }
        return $script:LastLine
    }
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

# Text of a line, trimmed (the text of dbgmon has no level, no time stamp and no ANSI sequences: it is the log message).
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

# Records (lines) after a line id whose text matches Regex (the query of dbgmon "lines"), for checks that must not depend on
# the order of other lines.
function Get-LinesAfter {
    param([int64]$AfterId, [string]$Regex)
    if ($script:Dry) { return @() }
    $r = Invoke-Dbg @('lines', '--json', '--after', [string]$AfterId, '--grep', $Regex, '--last', '200')
    if ($r.Code -ne 0) { throw (Format-Failure $r) }
    $found = New-Object System.Collections.Generic.List[object]
    foreach ($o in @(ConvertFrom-DbgJson $r.Out)) {
        $records = Get-Prop $o 'lines'
        if ($null -eq $records) { $records = @($o) }
        foreach ($rec in @($records)) {
            if ($null -ne (Get-Prop $rec 'id')) { $found.Add($rec) }
        }
    }
    return $found.ToArray()
}

# ---- the simulator ---------------------------------------------------------------------------------

# Builds the simulator (unless -SimExe is given) and returns the path of the program.
function Get-SimExe {
    if ($SimExe -ne '') {
        if (-not (Test-Path -LiteralPath $SimExe)) { throw ('simulator not found: {0}' -f $SimExe) }
        return (Resolve-Path -LiteralPath $SimExe).Path
    }
    $prev = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'   # Bazel writes its progress to stderr
    try {
        $global:LASTEXITCODE = 0
        $log = @(& (Join-Path $repoRoot 'bz.ps1') build //tools/sim:pflege_sim 2>&1)
        $code = $global:LASTEXITCODE
    } finally {
        $ErrorActionPreference = $prev
    }
    if ($code -ne 0) { throw ("building the simulator failed:`n" + (($log | Select-Object -Last 15) -join "`n")) }
    $exe = Join-Path $repoRoot 'bazel-bin\tools\sim\pflege_sim.exe'
    if (-not (Test-Path -LiteralPath $exe)) { throw ('simulator not found after the build: {0}' -f $exe) }
    return $exe
}

# Sends the commands to "pflege_sim --console" (no --config: the schema defaults, the balance of the device); returns the
# lines of the answer, trimmed (replies "> ok ..." / "> err ...", events and blocks).
function Invoke-SimConsole {
    param([string]$Exe, [string[]]$Commands)
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $Exe
    $psi.Arguments = '--console'
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardInput = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $p = [System.Diagnostics.Process]::Start($psi)
    try {
        $p.StandardInput.Write((($Commands -join "`n") + "`n"))
        $p.StandardInput.Close()
        $text = $p.StandardOutput.ReadToEnd()
        $null = $p.StandardError.ReadToEnd()
        $p.WaitForExit()
    } finally {
        if (-not $p.HasExited) { $p.Kill() }
    }
    $lines = New-Object System.Collections.Generic.List[string]
    foreach ($l in ($text -split "`n")) {
        $t = $l.Trim()
        if ($t -ne '') { $lines.Add($t) }
    }
    return $lines.ToArray()
}

# The reply lines of the simulator to the command list: one per command, in order. Throws if a command did not get exactly one.
function Get-SimReplies {
    param([string]$Exe, [string[]]$Commands)
    $all = @(Invoke-SimConsole $Exe $Commands)
    $replies = @($all | Where-Object { $_.StartsWith('> ') })
    if ($replies.Count -ne $Commands.Count) {
        throw ('the simulator gave {0} reply lines for {1} commands' -f $replies.Count, $Commands.Count)
    }
    return $replies
}

# The reply "get" (exact format) of the simulator after the replay.
function Get-SimStateAfter {
    param([string]$Exe, [string[]]$History)
    $commands = @('fmt exakt') + @($History) + @('get')
    $replies = @(Get-SimReplies $Exe $commands)
    return $replies[$replies.Count - 1]
}

# Best effort at the end of a run: the board back to the game clock factor 1 (after "time speed <n>"), also if a step failed
# half way. Never throws (it must not hide the error of the run); does nothing if the board was not touched or never had a
# changed factor.
function Reset-BoardSpeed {
    if ($script:Dry -or -not $script:BoardTouched -or -not $script:SpeedChanged) { return }
    try {
        # a board in light sleep loses the first characters of a line: wake it first (harmless when it is awake)
        Send-Board 'wake'
        Start-Sleep -Milliseconds 700
        Send-Board 'time speed 1'
        Wait-Line '^> ok speed=1$' 4 | Out-Null
        $script:SpeedChanged = $false
        Write-Host '  cleanup: "time speed 1" sent, the board runs at factor 1 again' -ForegroundColor Yellow
    } catch {
        Write-Host ('  cleanup: "time speed 1" not confirmed ({0}); check the factor of the board' -f $_.Exception.Message) -ForegroundColor Yellow
    }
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

# Adds a line to the replay of the life for the simulator.
function Add-Replay {
    param([string]$Line)
    $script:Replay.Add($Line)
}

# Records a state-changing console command for the replay ("start" begins a new one); others are ignored.
function Add-LifeCommand {
    param([string]$Command)
    if ($Command -match '^start( |$)') { $script:Replay.Clear() }
    if ($Command -match '^(start|set|act)( |$)|^time (warp|run)( |$)') { $script:Replay.Add($Command) }
}

# Sends a command and waits for its reply line ("> ok ..." or "> err ..."); returns the text of the reply. The line of the
# reply is $script:LastLine. A reply to an earlier command that is still on its way would be taken for this one: the callers
# wait for the other lines of a command before the next one. The lines that the firmware logs after the reply (the changes of
# the day care, the pictures of the pet) come after it.
function Send-Command {
    param([string]$Command, [double]$TimeoutS = $StepTimeoutS)
    Send-Board $Command
    $line = Wait-Line '^> (ok|err)( |$)' $TimeoutS
    Add-LifeCommand $Command
    if ($script:Dry) { return '> ok' }
    return (Get-LineText $line)
}

# Throws unless the text matches the regex.
function Assert-Match {
    param([string]$What, [string]$Text, [string]$Regex)
    if ($script:Dry -and $Text -eq '> ok') { return }   # -SimOnly: Send-Command has no reply of a board, only the replay is checked
    if ($Text -notmatch $Regex) { throw ('{0}: "{1}" does not match /{2}/' -f $What, $Text, $Regex) }
}

# Checks that the board time between two lines is expectedMs +- Tol (skipped without time stamps).
function Assert-Distance {
    param([string]$What, $From, $To, [int64]$ExpectedMs, [int]$Tol)
    $a = Get-DeviceMs $From
    $b = Get-DeviceMs $To
    if ($null -eq $a -or $null -eq $b) {
        if (-not $script:Dry) { Write-Host ('          (no board time stamp: distance of {0} not checked)' -f $What) -ForegroundColor Yellow }
        return
    }
    $d = $b - $a
    if ([math]::Abs($d - $ExpectedMs) -gt $Tol) {
        throw ('{0}: {1} ms apart, expected {2} +- {3} ms' -f $What, $d, $ExpectedMs, $Tol)
    }
}

# Throws unless a line matching the regex came after the line (not in -SimOnly: no log there).
function Assert-LineAfter {
    param([string]$What, $AfterLine, [string]$Regex)
    if ($script:Dry) { return }
    $found = @(Get-LinesAfter ([int64](Get-Prop $AfterLine 'id')) $Regex)
    if ($found.Count -eq 0) { throw ('{0}: no line /{1}/ after the action' -f $What, $Regex) }
}

# Throws if a line matching the regex came after the id (the board has none).
function Assert-NoLineAfter {
    param([string]$What, $AfterLine, [string]$Regex)
    $found = @(Get-LinesAfter ([int64](Get-Prop $AfterLine 'id')) $Regex)
    if ($found.Count -gt 0) { throw ('{0}: unexpected line "{1}"' -f $What, (Get-LineText $found[0])) }
}

# ---- the buttons ----------------------------------------------------------------------------------

# One virtual press (">M", ">R", ">L"): waits for its "ui:" line (exact text) and returns the line. The firmware counts every press
# as a look at the pet before the screen machine sees it: the replay gets "act blick".
#   FollowKey  a second press that is sent at once after this one, without waiting for a line in between (the walk of the pet through the
#              door lasts only a little over a second: a wait of dbgmon takes a few hundred ms each). The board reads the serial lines
#              one after the other, so the second press arrives during the walk that the first one started. The waits then run in
#              the order of the log from the first press on; the second press is checked with Test-IgnoredKey -Sent.
function Send-Key {
    param([string]$Key, [string]$UiLine, [string]$FollowKey = '')
    Send-Board ('>' + $Key)
    if ($FollowKey -ne '') {
        $script:PairStartId = $script:Cursor   # the line of the first press: the replies of both presses come after it
        Send-Board ('>' + $FollowKey)
        $script:Cursor = $script:PairStartId   # the waits start after the first press, they must not skip its lines
    }
    $line = Wait-Line (Get-ExactRegex $UiLine) $StepTimeoutS
    Add-Replay 'act blick'
    return $line
}

# A press that the screen machine ignores (during a result picture): the debug line "ui: <key> ignored in RESULT" follows it and
# no "ui:" line of a change of the screen. The reply "> ok" of the command is the sync. With -DoorWalk the press comes while the pet
# walks through the door: the app ignores it before the machine ("ui: <key> ignored (door walk)"), the press is still a look.
# With -Sent the press was already sent by Send-Key (-FollowKey): only its lines are checked, the replies "> ok" of both presses
# must be in the log after the first one.
function Test-IgnoredKey {
    param([string]$Key, [switch]$DoorWalk, [switch]$Sent)
    if (-not $Sent) {
        Send-Board ('>' + $Key)
        Wait-Line '^> ok$' $StepTimeoutS | Out-Null
    }
    Add-Replay 'act blick'
    $what = if ($DoorWalk) { 'ignored (door walk)' } else { 'ignored in RESULT' }
    $ignored = Wait-Line (Get-ExactRegex ('ui: ' + $Key + ' ' + $what)) $StepTimeoutS
    if ($Sent -and -not $script:Dry) {
        # the reply of the second press comes before its "ignored" line, the one of the first press before that: both are in the log now
        $replies = @(Get-LinesAfter $script:PairStartId '^> ok$')
        if ($replies.Count -lt 2) { throw ('the two presses: {0} replies "> ok" after the first one, expected 2' -f $replies.Count) }
    }
    Start-Sleep -Milliseconds 400
    Assert-NoLineAfter ('button {0} during a result picture or the walk through the door' -f $Key) $ignored '^ui: (?!result end ).* -> '   # a change of the screen caused by the press (the end of the result picture by its own time is none)
}

# The walk of the pet through the door is over (the alive line says in_transit=0): the buttons work again. Screen: the screen name of
# the alive line (DAYCARE after the hand-over, ROOM after the pick-up), Daycare: 1 or 0 as in its last field.
function Wait-DoorWalkEnd {
    param([string]$Screen, [int]$Daycare)
    Wait-Line ('^alive #\d+ screen={0} .* in_transit=0 .* daycare={1}( |$)' -f $Screen, $Daycare) ($WalkTimeoutS + 3) | Out-Null
}

# The reset: L+R held 6 s asks ("ui: reset confirm"), then M held 6 s within 10 s resets ("ui: M 6s -> EGG_CAT (reset)": the egg
# selection again). The reply "> ok" of each grip comes at once, the log line after its 6 s.
function Send-Reset {
    Send-Board '>L+R 6s'
    Wait-Line '^> ok$' $StepTimeoutS | Out-Null
    Wait-Line (Get-ExactRegex 'ui: reset confirm') 12 | Out-Null
    Send-Board '>M 6s'
    Wait-Line '^> ok$' $StepTimeoutS | Out-Null
    Wait-Line (Get-ExactRegex 'ui: M 6s -> EGG_CAT (reset)') 12 | Out-Null
    if (-not $script:Dry) { Start-Sleep -Milliseconds 500 }
}

# The entry of the food menu chosen with the buttons: M opens the action menu, R moves to Feed, M opens the food menu (on the
# meal), R moves to the cake, M chooses. Item: MEAL or CAKE. Returns the line "ui: M -> MENU_FOOD_<item> -> ROOM". The action
# follows in the log ("game: act=feed|cake ...").
function Select-Food {
    param([string]$Item)
    Send-Key 'M' 'ui: M -> MENU_PLAY' | Out-Null
    Send-Key 'R' 'ui: R -> MENU_FEED' | Out-Null
    Send-Key 'M' 'ui: M -> MENU_FOOD_MEAL' | Out-Null
    if ($Item -eq 'CAKE') { Send-Key 'R' 'ui: R -> MENU_FOOD_CAKE' | Out-Null }
    return (Send-Key 'M' ('ui: M -> MENU_FOOD_' + $Item + ' -> ROOM'))
}

# The day care entry of the action menu: M opens it on Play, L goes to Back, L to Daycare, M asks "Wirklich abgeben?" on No.
function Open-DaycareQuestion {
    Send-Key 'M' 'ui: M -> MENU_PLAY' | Out-Null
    Send-Key 'L' 'ui: L -> MENU_BACK' | Out-Null
    Send-Key 'L' 'ui: L -> MENU_DAYCARE' | Out-Null
    Send-Key 'M' 'ui: M -> MENU_CONFIRM_NO' | Out-Null
}

# The question to Yes: R moves to Yes, M hands over. The action follows in the log ("game: act=daycare_in ...").
function Answer-DaycareYes {
    param([string]$FollowKey = '')   # a press sent at once after the M (during the walk through the door, see Send-Key)
    Send-Key 'R' 'ui: R -> MENU_CONFIRM_YES' | Out-Null
    return (Send-Key 'M' 'ui: M -> MENU_CONFIRM_YES -> ROOM' $FollowKey)
}

# The lock code L, R, M (or a wrong one): Keys are the presses, the last one gives the line of the complete code or of the wrong
# press. Returns the line of the last press. Wrong: the first wrong press ends it ("code=0/3 wrong").
function Send-Code {
    param([string[]]$Keys, [switch]$Wrong, [string]$FollowKey = '')   # FollowKey: a press sent at once after the last one (not with -Wrong)
    $step = 0
    $line = $null
    for ($i = 0; $i -lt $Keys.Count; $i++) {
        $k = $Keys[$i]
        $last = ($i -eq $Keys.Count - 1)
        if ($last -and $Wrong) {
            $line = Send-Key $k ('ui: {0} -> DAYCARE code=0/3 wrong' -f $k)
        } elseif ($last -and -not $Wrong) {
            $line = Send-Key $k ('ui: {0} -> DAYCARE code=3/3 pickup' -f $k) $FollowKey
        } else {
            $step++
            $line = Send-Key $k ('ui: {0} -> DAYCARE code={1}/3' -f $k, $step)
        }
        if (-not $script:Dry) { Start-Sleep -Milliseconds 150 }
    }
    return $line
}

# The result of an action: the lines of the action (in the order of the log: act, picture, "game: current_room=<room>" when the
# pet goes to a room, "ui: result -> RESULT"), an optional press during the result (it does nothing), the arrival of the pet
# in its room ("game: arrived current_room=<room>"), the end of the result and its length from the arrival; for a room other
# than Home the walk back home is waited for (the next step starts with the pet at rest). The line of the action stays in
# $script:ActLine.
#   ActLine    exact text of the "game: act=..." line
#   PetStart   regex of the "game: pet=..." line that shows the picture ('' if the pet shows none: the egg, playing, cleaning)
#   PetEnd     regex of the "game: pet=..." line when the picture is over ('' if there is none)
#   Room       current_room of the result: kitchen for a meal or a cake, also when refused; home for a refusal in the egg (it waits
#              for the arrival when the pet is still walking home)
function Test-ResultPicture {
    param([string]$ActLine, [string]$PetStart, [string]$PetEnd, [int]$PictureMs, [string]$IgnoredKey = '', [string]$Room = 'home')
    $script:ActLine = Wait-Line (Get-ExactRegex $ActLine) $StepTimeoutS
    if ($PetStart -ne '') { Wait-Line $PetStart $StepTimeoutS | Out-Null }
    if ($Room -ne 'home') { Wait-Line (Get-ExactRegex ('game: current_room=' + $Room)) $StepTimeoutS | Out-Null }
    Wait-Line (Get-ExactRegex 'ui: result -> RESULT') $StepTimeoutS | Out-Null
    $arrivedRegex = Get-ExactRegex ('game: arrived current_room=' + $Room)
    if ($Room -eq 'home') {
        # a result in Home: the arrival is at once, or after the walk home when the pet is still on its way
        $arrived = Wait-Line $arrivedRegex ($StepTimeoutS + $WalkTimeoutS)
        if ($IgnoredKey -ne '') { Test-IgnoredKey $IgnoredKey }
    } else {
        if ($IgnoredKey -ne '') { Test-IgnoredKey $IgnoredKey }   # the pet is on its way: the buttons do nothing then either
        $arrived = Wait-Line $arrivedRegex ($StepTimeoutS + $WalkTimeoutS)
    }
    $wait = [math]::Ceiling($PictureMs / 1000.0) + $StepTimeoutS
    if ($PetEnd -ne '') { Wait-Line $PetEnd $wait | Out-Null }
    $end = Wait-Line (Get-ExactRegex 'ui: result end -> ROOM') $wait
    Assert-Distance ('result of {0}' -f $ActLine) $arrived $end $PictureMs $OverlayToleranceMs
    if ($Room -ne 'home') {
        # the walk home runs on the room screen; the alive line says when the pet stands in Home again
        Wait-Line '^alive #\d+ screen=ROOM .* current_room=home shown_room=home in_transit=0 ' ($WalkTimeoutS + 2) | Out-Null
    }
}

# A refused cake: the food menu (cake), the refusal line, the picture of 2 s (head shake in the Kitchen). Min: the game minute of
# the picture line.
function Test-CakeRefusal {
    param([string]$Reason, [string]$Symbol, [int]$Min)
    Select-Food 'CAKE' | Out-Null
    Add-Replay 'act kuchen'
    Test-ResultPicture ('game: act=cake refused={0} symbol={1}' -f $Reason, $Symbol) `
        ('^game: pet=CAT_BABY_REFUSE \(PET_REFUSE\) min={0} clock=\d\d:\d\d$' -f $Min) `
        ('^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min={0} clock=\d\d:\d\d$' -f $Min) 2000 '' 'kitchen'
}

# The box "remaining time" of the day care scene (a result of 5 s in Home, the debug line says the time): the info line with the
# reason and the time (ReturnIn "hh:mm", checked), "ui: result -> RESULT", the arrival in Home, a button during the box does
# nothing, "ui: result end -> DAYCARE" 5 s from the arrival. The line of the info stays in $script:LastLine.
function Test-DaycareBox {
    param([string]$Reason, [string]$ReturnIn)
    Wait-Line (Get-ExactRegex ('game: daycare info={0} return_in={1}' -f $Reason, $ReturnIn)) $StepTimeoutS | Out-Null
    Wait-Line (Get-ExactRegex 'ui: result -> RESULT') $StepTimeoutS | Out-Null
    $arrived = Wait-Line (Get-ExactRegex 'game: arrived current_room=home') ($StepTimeoutS + $WalkTimeoutS)
    Test-IgnoredKey 'M'
    $end = Wait-Line (Get-ExactRegex 'ui: result end -> DAYCARE') (5 + $StepTimeoutS)
    Assert-Distance ('box "remaining time" ({0})' -f $Reason) $arrived $end 5000 $OverlayToleranceMs
}

# The hand-over: the lines after the press on Yes (or the console command): "game: act=daycare_in done woke=0 -> PET_<picture>",
# "game: daycare=in by=<by>", "ui: daycare in -> DAYCARE". The picture the line names is the one the pet has now (asleep: the
# line names PET_NORMAL, the pet is not woken: woke=0). Returns the line of the act.
function Test-DaycareStart {
    param([string]$By, [switch]$FromConsole)
    $act = $null
    if (-not $FromConsole) { $act = Wait-Line '^game: act=daycare_in done woke=0 -> PET_\w+$' $StepTimeoutS }
    $change = Wait-Line (Get-ExactRegex ('game: daycare=in by=' + $By)) $StepTimeoutS
    Wait-Line (Get-ExactRegex 'ui: daycare in -> DAYCARE') $StepTimeoutS | Out-Null
    if ($null -eq $act) { return $change }
    return $act
}

# The pick-up: "game: act=daycare_out done woke=0 -> PET_<picture>" (buttons), "game: daycare=out by=<by>",
# "ui: daycare out -> ROOM".
function Test-DaycareEnd {
    param([string]$By, [switch]$FromConsole)
    if (-not $FromConsole) { Wait-Line '^game: act=daycare_out done woke=0 -> PET_\w+$' $StepTimeoutS | Out-Null }
    $change = Wait-Line (Get-ExactRegex ('game: daycare=out by=' + $By)) $StepTimeoutS
    Wait-Line (Get-ExactRegex 'ui: daycare out -> ROOM') $StepTimeoutS | Out-Null
    return $change
}

# R in the room: the lamp is a state of the room and switches at any time (no refusal, no result picture). LampState: the state
# after the press ('on' or 'off'), SimAct: the replay line that gives the simulator the same state, PetImage: the picture the
# "done" line names (PET_EGG, PET_NORMAL, PET_SLEEPING), Min: the game minute of "game: lamp=... min=<n>".
function Test-LampToggle {
    param([string]$LampState, [string]$SimAct, [string]$PetImage, [int]$Min)
    Send-Key 'R' 'ui: R -> ROOM' | Out-Null
    Add-Replay $SimAct
    $act = Wait-Line (Get-ExactRegex ('game: act=light_toggle done woke=0 -> ' + $PetImage)) $StepTimeoutS
    Wait-Line (Get-ExactRegex ('game: lamp={0} min={1}' -f $LampState, $Min)) $StepTimeoutS | Out-Null
    Start-Sleep -Milliseconds 1500
    Assert-NoLineAfter 'the lamp' $act '^ui: result -> RESULT$'
    Assert-NoLineAfter 'the lamp' $act '^alive #\d+ screen=RESULT'
}

# The state of the board ("get", exact numbers); the format goes back to decimal afterwards.
function Get-BoardState {
    Send-Command 'fmt exakt' | Out-Null
    $get = Send-Command 'get'
    Send-Command 'fmt dez' | Out-Null
    return $get
}

# Checkpoint: the simulator, fed with the replay of the life so far, must give the state of the board bit for bit ("get": stage,
# values, heaps, lamp, illness, mode, the state of the random numbers). The regex checks what the scenario expects of the
# simulator's "get" (the scenario is consistent: stage, mode, heaps).
function Test-Checkpoint {
    param([string]$Name, [string]$GetRegex = '')
    $sim = Get-SimStateAfter $script:SimExePath @($script:Replay)
    Write-Host ('          checkpoint {0} ({1} replay lines): {2}' -f $Name, $script:Replay.Count, ($sim -replace ' (hp|satt|fit|spass|hyg)=\S+', ''))
    if ($GetRegex -ne '') { Assert-Match ('checkpoint {0}: "get" of the simulator' -f $Name) $sim $GetRegex }
    if ($script:Dry) { return }
    $board = Get-BoardState
    if ($board -cne $sim) {
        throw ("checkpoint {0}: the board differs from the simulator after {1} replay lines:`n          board: {2}`n          sim:   {3}" -f
            $Name, $script:Replay.Count, $board, $sim)
    }
}

# The pause of the night scenes: n seconds to look at the display. Says what to look at, sends a harmless line every 10 s (the
# display goes off after 20 s without a press or a line). Without -NightPauseS (0) nothing happens; with -SimOnly nothing is sent.
function Invoke-NightPause {
    param([string]$Number, [string]$LookAt)
    if ($NightPauseS -le 0) { return }
    Write-Host ('          >>> PAUSE {0}/3 ({1} s): {2}' -f $Number, $NightPauseS, $LookAt) -ForegroundColor Magenta
    if ($script:Dry) {
        Write-Host '          (-SimOnly: no pause)' -ForegroundColor Magenta
        return
    }
    Send-Command 'time' | Out-Null
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $next = 10
    while ($sw.Elapsed.TotalSeconds -lt $NightPauseS) {
        Start-Sleep -Milliseconds 500
        if ($sw.Elapsed.TotalSeconds -ge $next) {
            Send-Command 'time' | Out-Null
            $next += 10
        }
    }
    Write-Host '          >>> pause over' -ForegroundColor Magenta
}

# The three buttons of the hatching: the pet of the species hatches ("game: pet=<S>_EGG_HATCH ... min=3"), about 2.1 s later (the animation
# is done: visu::petImageDone()) the baby stands there. Species: CAT, DOG, OWL; Clock "hh:mm" of the game minute 3.
function Test-Hatching {
    param([string]$Species, [string]$Clock)
    $hatch = Wait-Line ('^game: pet={0}_EGG_HATCH \(PET_EGG_HATCH\) min=3 clock={1}$' -f $Species, $Clock) $StepTimeoutS
    $baby = Wait-Line ('^game: pet={0}_BABY_NORMAL \(PET_NORMAL\) min=3 clock={1}$' -f $Species, $Clock) 4
    Assert-Distance 'hatching picture' $hatch $baby 2100 $OverlayToleranceMs
}

# The life of a species ends without care: the values are set low, "time warp 600" stops at the death (the ghost); L+R held
# leads back to the egg selection (EGG_CAT).
function Test-LifeEndsAndReset {
    param([string]$Species, [int]$DeathMin)
    Send-Command 'set hp 5' | Out-Null
    Send-Command 'set satt 0' | Out-Null
    Send-Command 'set hyg 0' | Out-Null
    Send-Command 'set spass 0' | Out-Null
    $r = Send-Command 'time warp 600'
    Assert-Match '"time warp 600" at the death' $r '^> ok stop=tod '
    Wait-Line ('^game: pet={0}_GHOST \(PET_DEAD_GHOST\) min={1} clock=\d\d:\d\d$' -f $Species, $DeathMin) $StepTimeoutS | Out-Null
    Test-Checkpoint ('{0} dead' -f $Species) ('^> ok min={0} stufe=1 modus=0 .* tot=1 ' -f $DeathMin)
    Send-Reset
}

# The line "game: life start species=<s> seed=<n> clock=<hh:mm> speed=<n>[ by=console]" of a life; the replay gets the "start" with
# the seed and the clock of the line (the life of the buttons: the constants of the firmware; -SimOnly: the standard).
function Test-LifeStart {
    param([string]$Species, [string]$DefaultClock, [switch]$ByConsole)
    $tail = if ($ByConsole) { ' by=console' } else { '' }
    $line = Wait-Line ('^game: life start species={0} seed=\S+ clock=\S+ speed=\d+{1}$' -f $Species, $tail) $StepTimeoutS
    $m = [regex]::Match((Get-LineText $line), 'seed=(\S+) clock=(\S+) speed=(\d+)')
    if (-not $script:Dry) {
        if ($m.Groups[1].Value -notmatch '^\d+$' -or $m.Groups[2].Value -notmatch '^\d\d:\d\d$') {
            throw ('the replay needs a fixed seed and start time (APP_GAME_SEED, APP_GAME_START_CLOCK): {0}' -f (Get-LineText $line))
        }
        if (-not $ByConsole) { Add-LifeCommand ('start seed={0} stufe=normal uhr={1}' -f $m.Groups[1].Value, $m.Groups[2].Value) }
        if ($m.Groups[3].Value -ne '0') {
            Send-Board 'time speed 0'
            Wait-Line (Get-ExactRegex 'game: speed=0') $StepTimeoutS | Out-Null
            Wait-Line (Get-ExactRegex '> ok speed=0') $StepTimeoutS | Out-Null
        }
    } elseif (-not $ByConsole) {
        Add-LifeCommand ('start seed=1 stufe=normal uhr={0}' -f $DefaultClock)
    }
    return $line
}

# ---- main ----------------------------------------------------------------------------------------

$swAll = [System.Diagnostics.Stopwatch]::StartNew()
Push-Location -LiteralPath $repoRoot
try {
    if ($script:Dry) {
        Write-Host 'PoC 5 test, simulator half only (no board, nothing is sent)' -ForegroundColor Cyan
    } else {
        Write-Host 'PoC 5 test: food menu, cake, day care and night on the device, comparison with the simulator' -ForegroundColor Cyan

        # 0. handshake: monitor reachable, board of this project attached
        $hs = Invoke-Dbg @('handshake', '--known', $script:DbgmonKnownVersion, '--json')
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
    }

    # The simulator is built before anything is sent: a build problem should not stop the test half way.
    $script:SimExePath = Get-SimExe

    $script:StartId = Add-Mark 'test poc5 start'
    $script:Cursor = $script:StartId

    # 1. defined start: wake, reboot, the owl from the egg selection; the game clock stands still
    Invoke-Step 'start: wake the board ("> ok wake" or "power: wake after .. s (uart)")' {
        Send-Board 'wake'
        Wait-Line '^(> ok wake|power: wake after \d+\.\d s \(uart\))$' 5 | Out-Null
        if (-not $script:Dry) { Start-Sleep -Milliseconds 500 }
    }
    if ($NoReboot) {
        Invoke-Step 'start: screen EGG_CAT without a pet (no reboot)' {
            Wait-Line '^alive #\d+ .*screen=EGG_CAT pet=-( |$)' 4 | Out-Null
        }
    } else {
        # PoC 6: the life of an earlier run would be loaded by a "reboot" (it saves the running life first): erase the save data, reset
        # the board by dbgmon instead; the grade must be Normal (the ring of test-poc6 leaves it so; a life on Easy would not match the replay)
        Invoke-Step 'start: "save erase", reset of the board, "game: load none", "game: PoC <n> started, screen=EGG_CAT ..."' {
            Send-Board 'save erase'
            Wait-Line '^> ok save erase$' $StepTimeoutS | Out-Null
            Reset-Board
            Wait-Line '^game: level=0 \((default|stored)\)$' $BootTimeoutS | Out-Null
            Wait-Line '^game: load none$' $BootTimeoutS | Out-Null
            Wait-Line '^game: PoC \d+ started, screen=EGG_CAT idle=\d+ s speed=1 start=\S+ seed=\S+$' $BootTimeoutS | Out-Null
        }
    }
    Invoke-Step 'the owl: egg selection >R >R, >M: "game: life start species=owl ...", "time speed 0" (the game stands still)' {
        Send-Board '>R'; Wait-Line (Get-ExactRegex 'ui: R -> EGG_DOG') $StepTimeoutS | Out-Null
        Send-Board '>R'; Wait-Line (Get-ExactRegex 'ui: R -> EGG_OWL') $StepTimeoutS | Out-Null
        Send-Board '>M'
        Wait-Line (Get-ExactRegex 'ui: M -> ROOM pet=OWL_EGG') $StepTimeoutS | Out-Null
        Test-LifeStart 'owl' '10:00' | Out-Null   # the first life runs at factor 1: "time speed 0" follows (the later lives keep the factor)
    }

    # 2. the owl: hatching, the meal through the food menu, the end of the life
    Invoke-Step 'the owl hatches ("time warp 4"), the meal through the food menu: walk to the Kitchen, PET_EATING 5 s from the arrival' {
        Send-Command 'time warp 4' | Out-Null
        Test-Hatching 'OWL' '10:03'
        Send-Command 'time warp 1' | Out-Null
        Send-Command 'set satt 50' | Out-Null
        Select-Food 'MEAL' | Out-Null
        Add-Replay 'act fuettern'
        Test-ResultPicture 'game: act=feed done woke=0 -> PET_EATING' '^game: pet=OWL_BABY_EATING \(PET_EATING\) min=4 clock=10:04$' `
            '^game: pet=OWL_BABY_NORMAL \(PET_NORMAL\) min=4 clock=10:04$' 5000 'M' 'kitchen'
        Test-Checkpoint 'owl fed' '^> ok min=4 stufe=1 modus=0 '
    }
    Invoke-Step 'the owl dies (no care, "time warp 600" stops at the death), L+R held: the egg selection again' {
        Test-LifeEndsAndReset 'OWL' 33
    }

    # 3. the dog: hatching, the bone, the end of the life
    Invoke-Step 'the dog: egg selection >L >L, >M: "game: life start species=dog ..."; hatching; the bone through the food menu' {
        Send-Board '>L'; Wait-Line (Get-ExactRegex 'ui: L -> EGG_OWL') $StepTimeoutS | Out-Null
        Send-Board '>L'; Wait-Line (Get-ExactRegex 'ui: L -> EGG_DOG') $StepTimeoutS | Out-Null
        Send-Board '>M'
        Wait-Line (Get-ExactRegex 'ui: M -> ROOM pet=DOG_EGG') $StepTimeoutS | Out-Null
        Test-LifeStart 'dog' '10:00' | Out-Null
        Send-Command 'time warp 4' | Out-Null
        Test-Hatching 'DOG' '10:03'
        Send-Command 'time warp 1' | Out-Null
        Send-Command 'set satt 50' | Out-Null
        Select-Food 'MEAL' | Out-Null
        Add-Replay 'act fuettern'
        Test-ResultPicture 'game: act=feed done woke=0 -> PET_EATING' '^game: pet=DOG_BABY_EATING \(PET_EATING\) min=4 clock=10:04$' `
            '^game: pet=DOG_BABY_NORMAL \(PET_NORMAL\) min=4 clock=10:04$' 5000 '' 'kitchen'
        Test-Checkpoint 'dog fed' '^> ok min=4 stufe=1 modus=0 '
    }
    Invoke-Step 'the dog dies, L+R held: the egg selection again' {
        Test-LifeEndsAndReset 'DOG' 33
    }

    # 4. the cat: the hand-over in the egg, hatching, the food menu and the action menu with seven entries, the meal
    Invoke-Step 'the cat: >M: "game: life start species=cat ..."; the egg (game minute 0): the hand-over is refused (egg, cross)' {
        Send-Board '>M'
        Wait-Line (Get-ExactRegex 'ui: M -> ROOM pet=CAT_EGG') $StepTimeoutS | Out-Null
        Test-LifeStart 'cat' '10:00' | Out-Null
        Send-Command 'time warp 1' | Out-Null
        Open-DaycareQuestion
        $yes = Answer-DaycareYes
        Add-Replay 'act abgabe'
        Test-ResultPicture 'game: act=daycare_in refused=egg symbol=cross' '' '' 2000 '' 'home'
        Assert-NoLineAfter 'hand-over in the egg' $yes '^game: daycare=in '
    }
    Invoke-Step 'the cat hatches ("time warp 3"); checkpoint with the simulator' {
        Send-Command 'time warp 3' | Out-Null
        Test-Hatching 'CAT' '10:03'
        Test-Checkpoint 'cat hatched' '^> ok min=3 stufe=1 modus=0 '
    }
    Invoke-Step 'the food menu: opens on the meal, R cake, R back, R meal, L back, M back to Feed; seven entries; M on Back closes' {
        Send-Command 'time warp 1' | Out-Null
        $first = Send-Key 'M' 'ui: M -> MENU_PLAY'
        Send-Key 'R' 'ui: R -> MENU_FEED' | Out-Null
        Send-Key 'M' 'ui: M -> MENU_FOOD_MEAL' | Out-Null
        Send-Key 'R' 'ui: R -> MENU_FOOD_CAKE' | Out-Null
        Send-Key 'R' 'ui: R -> MENU_FOOD_BACK' | Out-Null
        Send-Key 'R' 'ui: R -> MENU_FOOD_MEAL' | Out-Null
        Send-Key 'L' 'ui: L -> MENU_FOOD_BACK' | Out-Null
        Send-Key 'M' 'ui: M -> MENU_FEED' | Out-Null
        foreach ($item in @('CLEAN', 'BATH', 'MEDICINE', 'DAYCARE', 'BACK', 'PLAY')) {
            Send-Key 'R' ('ui: R -> MENU_' + $item) | Out-Null
        }
        Send-Key 'L' 'ui: L -> MENU_BACK' | Out-Null
        Send-Key 'M' 'ui: M -> ROOM' | Out-Null
        Assert-NoLineAfter 'the menus without an action' $first '^game: act='
    }
    Invoke-Step 'the meal of the cat (satiety 50): walk to the Kitchen, PET_EATING 5 s from the arrival, a button does nothing' {
        Send-Command 'time warp 1' | Out-Null
        Send-Command 'set satt 50' | Out-Null
        Select-Food 'MEAL' | Out-Null
        Add-Replay 'act fuettern'
        Test-ResultPicture 'game: act=feed done woke=0 -> PET_EATING' '^game: pet=CAT_BABY_EATING \(PET_EATING\) min=5 clock=10:05$' `
            '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=5 clock=10:05$' 5000 'L' 'kitchen'
        Test-Checkpoint 'cat fed' '^> ok min=5 stufe=1 modus=0 '
    }

    # 5. the cake
    Invoke-Step 'the cake (satiety 50, HP 100): walk to the Kitchen, PET_EATING 5 s; the cake costs 10 HP' {
        Send-Command 'time warp 1' | Out-Null
        Send-Command 'set satt 50' | Out-Null
        Send-Command 'set hp 100' | Out-Null
        Select-Food 'CAKE' | Out-Null
        Add-Replay 'act kuchen'
        Test-ResultPicture 'game: act=cake done woke=0 -> PET_EATING' '^game: pet=CAT_BABY_EATING \(PET_EATING\) min=6 clock=10:06$' `
            '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=6 clock=10:06$' 5000 '' 'kitchen'
        Test-Checkpoint 'cake' '^> ok min=6 stufe=1 modus=0 '
    }
    Invoke-Step 'the cake refused: too weak and too full at once (HP 50, satiety 100): "cake_weak" (the weakness counts first)' {
        Send-Command 'time warp 1' | Out-Null
        Send-Command 'set hp 50' | Out-Null
        Send-Command 'set satt 100' | Out-Null
        Test-CakeRefusal 'cake_weak' 'weak' 7
        Assert-NoLineAfter 'cake refusal' $script:ActLine '^game: act=cake refused=full'
    }
    Invoke-Step 'the cake refused: only too full (HP 100, satiety 100): "full"' {
        Send-Command 'time warp 1' | Out-Null
        Send-Command 'set hp 100' | Out-Null
        Test-CakeRefusal 'full' 'full' 8
    }
    Invoke-Step 'the cake refused: only too weak (HP 50, satiety 50): "cake_weak"' {
        Send-Command 'time warp 1' | Out-Null
        Send-Command 'set hp 50' | Out-Null
        Send-Command 'set satt 50' | Out-Null
        Test-CakeRefusal 'cake_weak' 'weak' 9
        Test-Checkpoint 'cake refusals' '^> ok min=9 stufe=1 modus=0 '
    }
    Invoke-Step 'the cake wakes a sleeping pet (a nap): done with woke=1, the awake pet walks to the Kitchen and eats' {
        Send-Command 'time warp 1' | Out-Null
        Send-Command 'set hp 100' | Out-Null
        Send-Command 'set satt 50' | Out-Null
        Send-Command 'set fit 20' | Out-Null
        Send-Command 'time run 20 until schlaf' | Out-Null
        Wait-Line '^game: pet=CAT_BABY_SLEEPING \(PET_SLEEPING\) min=\d+ clock=\d\d:\d\d$' $StepTimeoutS | Out-Null
        Test-Checkpoint 'asleep' '^> ok min=\d+ stufe=1 modus=2 '
        Select-Food 'CAKE' | Out-Null
        Add-Replay 'act kuchen'
        Test-ResultPicture 'game: act=cake done woke=1 -> PET_EATING' '^game: pet=CAT_BABY_EATING \(PET_EATING\) min=\d+ clock=\d\d:\d\d$' `
            '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=\d+ clock=\d\d:\d\d$' 5000 '' 'kitchen'
        Test-Checkpoint 'woken by the cake' '^> ok min=\d+ stufe=1 modus=0 '
    }

    # 6. the day care: question, scene, code, box, display off, pick-up
    Invoke-Step 'the day care question: No leads back to the menu on Daycare (nothing handed over); Yes hands over ("daycare=in by=buttons")' {
        Send-Command 'set fit 100' | Out-Null
        Send-Command 'set satt 100' | Out-Null
        Send-Command 'set hp 100' | Out-Null
        Send-Command 'time warp 1' | Out-Null
        Open-DaycareQuestion
        $no = Send-Key 'M' 'ui: M -> MENU_DAYCARE'
        Assert-NoLineAfter 'the question answered with No' $no '^game: (act=daycare|daycare=)'
        Send-Key 'M' 'ui: M -> MENU_CONFIRM_NO' | Out-Null
        # the L follows the M at once (sent without a wait in between): it comes while the pet walks out through the door and does not
        # count for the lock code
        Answer-DaycareYes -FollowKey 'L' | Out-Null
        Add-Replay 'act abgabe'
        Test-DaycareStart 'buttons' | Out-Null
        Test-IgnoredKey 'L' -DoorWalk -Sent
        Wait-DoorWalkEnd 'DAYCARE' 1
        Test-Checkpoint 'handed over' '^> ok min=\d+ stufe=1 modus=3 '
    }
    Invoke-Step 'the scene: a wrong code (L, L: the first wrong press counts at once): the box "remaining time" 10:00, 5 s, buttons do nothing' {
        Send-Code @('L', 'L') -Wrong | Out-Null
        Test-DaycareBox 'wrong_code' '10:00'
    }
    Invoke-Step 'the right code before the minimum duration (one game minute later): refused (daycare_too_short), the box shows 09:59' {
        Send-Command 'time warp 1' | Out-Null
        Send-Code @('L', 'R', 'M') | Out-Null
        Add-Replay 'act abholen'
        Wait-Line (Get-ExactRegex 'game: act=daycare_out refused=daycare_too_short symbol=none') $StepTimeoutS | Out-Null
        Test-DaycareBox 'too_short' '09:59'
        Test-Checkpoint 'too early' '^> ok min=\d+ stufe=1 modus=3 '
    }
    Invoke-Step 'the first press is already wrong (R): the box at once (09:58), the code starts again' {
        Send-Command 'time warp 1' | Out-Null
        Send-Code @('R') -Wrong | Out-Null
        Test-DaycareBox 'wrong_code' '09:58'
    }
    Invoke-Step 'display off in the scene: L (1/3), idle 20 s: DISPLAY_OFF; a serial line wakes (scene, code 0); L, R, M is a whole code (09:57)' {
        Send-Command 'time warp 1' | Out-Null
        Send-Key 'L' 'ui: L -> DAYCARE code=1/3' | Out-Null
        Wait-Line (Get-ExactRegex 'ui: idle -> DISPLAY_OFF') ($BootTimeoutS + 15) | Out-Null
        # the serial line wakes the board from the light sleep (Event::Wake: the scene, the code at 0; the line itself is no press)
        Send-Board 'wake'
        Wait-Line (Get-ExactRegex 'ui: wake -> DAYCARE') 5 | Out-Null
        try { Wait-Line '^> ok wake$' 2 | Out-Null } catch { }   # the reply may have come before the screen line
        if (-not $script:Dry) { Start-Sleep -Milliseconds 800 }   # the first buttons right after a serial wake are not read
        Send-Code @('L', 'R', 'M') | Out-Null
        Add-Replay 'act abholen'
        Wait-Line (Get-ExactRegex 'game: act=daycare_out refused=daycare_too_short symbol=none') $StepTimeoutS | Out-Null
        Test-DaycareBox 'too_short' '09:57'
        Test-Checkpoint 'display off' '^> ok min=\d+ stufe=1 modus=3 '
    }
    Invoke-Step 'after the minimum duration ("time warp 61"): the code picks up: "game: daycare=out by=buttons", the pet stands in the room' {
        Send-Command 'time warp 61' | Out-Null
        # the second M follows the last press of the code at once: it comes while the pet walks in through the door and does not open
        # the action menu
        Send-Code @('L', 'R', 'M') -FollowKey 'M' | Out-Null
        Add-Replay 'act abholen'
        Test-DaycareEnd 'buttons' | Out-Null
        Test-IgnoredKey 'M' -DoorWalk -Sent
        Wait-DoorWalkEnd 'ROOM' 0
        Test-Checkpoint 'picked up' '^> ok min=\d+ stufe=1 modus=0 '
    }

    # 7. hand-over and pick-up by the console, the end after the maximum duration
    Invoke-Step 'by the console: "act abgabe" ("game: daycare=in by=console"), "time warp 61", "act abholen" ("game: daycare=out by=console")' {
        Send-Command 'act abgabe' | Out-Null
        Test-DaycareStart 'console' -FromConsole | Out-Null
        Send-Command 'time warp 61' | Out-Null
        Send-Command 'act abholen' | Out-Null
        Test-DaycareEnd 'console' -FromConsole | Out-Null
        Test-Checkpoint 'console day care' '^> ok min=\d+ stufe=1 modus=0 '
    }
    Invoke-Step 'the end after the maximum duration: "time warp 599" no change, "time warp 1": "daycare=out by=max", the pet stands in the room' {
        Send-Command 'act abgabe' | Out-Null
        Test-DaycareStart 'console' -FromConsole | Out-Null
        $w = $null
        Send-Command 'time warp 599' | Out-Null
        $w = $script:LastLine
        if (-not $script:Dry) { Start-Sleep -Milliseconds 800 }
        Assert-NoLineAfter 'before the maximum duration' $w '^game: daycare=out '
        Send-Command 'time warp 1' | Out-Null
        Test-DaycareEnd 'max' -FromConsole | Out-Null
        Test-Checkpoint 'maximum duration' '^> ok min=\d+ stufe=1 modus=0 '
    }

    # 8. the end of the life in the day care: the angel comes only after the return
    $script:LifeLine = $null
    Invoke-Step 'the end of the life in the day care (1): a new life ("start"), hatching; handed over again and again (40 x 600 min, by=max)' {
        Send-Command 'start seed=1 stufe=normal uhr=10:00' | Out-Null
        $script:LifeLine = Test-LifeStart 'cat' '10:00' -ByConsole
        Send-Command 'time warp 4' | Out-Null
        Test-Hatching 'CAT' '10:03'
        Send-Command 'time warp 1' | Out-Null
        for ($i = 1; $i -le $script:HandOverCycles; $i++) {
            $r = Send-Command 'act abgabe'
            Assert-Match ('hand-over {0}' -f $i) $r '^> ok'
            $r = Send-Command 'time warp 600'
            Assert-Match ('"time warp 600" {0}' -f $i) $r '^> ok stop=ziel lief=600 '
        }
        Wait-Line (Get-ExactRegex 'game: daycare=out by=max') $StepTimeoutS | Out-Null
        Test-Checkpoint 'before the last hand-over' '^> ok min=24004 stufe=5 modus=0 '
    }
    Invoke-Step 'the end of the life in the day care (2): handed over at min 24004, "time warp 480": the end (24483) is past, no angel yet' {
        Send-Command 'act abgabe' | Out-Null
        Test-DaycareStart 'console' -FromConsole | Out-Null
        $r = Send-Command 'time warp 480'
        Assert-Match '"time warp 480"' $r '^> ok stop=ziel lief=480 min=24484 stufe=5 modus=3 '
        Wait-Line '^alive #\d+ screen=DAYCARE pet=\S+ min=24484 .* in_transit=0 .* daycare=1( |$)' ($WalkTimeoutS + 3) | Out-Null   # the walk out is over
        Assert-NoLineAfter 'the angel before the return' $script:LifeLine '^game: pet=CAT_ANGEL'
        Test-Checkpoint 'planned end passed in the day care' '^> ok min=24484 stufe=5 modus=3 .* tot=0 '
    }
    Invoke-Step 'the end of the life in the day care (3): the code picks up; the angel comes with the next game minute ("pet=CAT_ANGEL")' {
        Send-Code @('L', 'R', 'M') | Out-Null
        Add-Replay 'act abholen'
        $out = Test-DaycareEnd 'buttons'
        if (-not $script:Dry) { Start-Sleep -Milliseconds 1200 }
        Assert-NoLineAfter 'the angel before the next game minute' $out '^game: pet=CAT_ANGEL'
        Send-Command 'time warp 1' | Out-Null
        Wait-Line '^game: pet=CAT_ANGEL \(PET_DEAD_ANGEL\) min=24485 clock=\d\d:\d\d$' $StepTimeoutS | Out-Null
        Test-Checkpoint 'the angel' '^> ok min=24485 stufe=5 modus=0 '
    }

    # 9. the night: a new life at 20:30
    $script:NightLife = $null
    Invoke-Step 'the night: a new life at 20:30 ("start"), hatching; "game: window -> night" (the window turns dark)' {
        Send-Command 'start seed=1 stufe=normal uhr=20:30' | Out-Null
        $script:NightLife = Test-LifeStart 'cat' '20:30' -ByConsole
        Send-Command 'time warp 4' | Out-Null
        Test-Hatching 'CAT' '20:33'
        if (-not $script:Dry) { Start-Sleep -Milliseconds 1200 }   # the window follows the clock with the next alive line
        Assert-LineAfter 'the window turns dark' $script:NightLife '^game: window -> night$'
        Test-Checkpoint 'night hatched' '^> ok min=3 stufe=1 modus=0 '
    }
    Invoke-Step 'the lamp off (R) at night: "game: lamp=off min=4", the room is dark; night sleep: CAT_BABY_SLEEPING within a few minutes' {
        Send-Command 'time warp 1' | Out-Null
        Test-LampToggle 'off' 'act licht' 'PET_NORMAL' 4
        Invoke-NightPause '1' 'Home with the lamp OFF at night: the room dimmed and dark, the pet awake, moon and stars in the window'
        Send-Command 'time warp 8' | Out-Null
        Wait-Line '^game: pet=CAT_BABY_SLEEPING \(PET_SLEEPING\) min=12 clock=20:42$' $StepTimeoutS | Out-Null
        Test-Checkpoint 'night sleep' '^> ok min=12 stufe=1 modus=1 '
    }
    Invoke-Step 'the lamp on again (R) while the pet sleeps: "game: lamp=on min=12"; it wakes after a few game minutes ("time warp 4")' {
        Test-LampToggle 'on' 'act licht_an' 'PET_SLEEPING' 12
        Invoke-NightPause '2' 'Home with the lamp ON again at night: the room lit by the lamp cone, the pet still asleep (wakes after a few minutes)'
        Send-Command 'time warp 4' | Out-Null
        Wait-Line '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=16 clock=20:46$' $StepTimeoutS | Out-Null
        Test-Checkpoint 'woken by the lamp' '^> ok min=16 stufe=1 modus=0 '
    }
    Invoke-Step 'feeding at night (satiety 50): the walk to the Kitchen (dimmed), PET_EATING 5 s from the arrival' {
        Send-Command 'set satt 50' | Out-Null
        Select-Food 'MEAL' | Out-Null
        Add-Replay 'act fuettern'
        Test-ResultPicture 'game: act=feed done woke=0 -> PET_EATING' '^game: pet=CAT_BABY_EATING \(PET_EATING\) min=16 clock=20:46$' `
            '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=16 clock=20:46$' 5000 '' 'kitchen'
        Test-Checkpoint 'fed at night' '^> ok min=16 stufe=1 modus=0 '
    }
    Invoke-Step 'a sleeping pet at night (lamp off, "time warp 8") is handed over: no waking (woke=0); the scene at night (pause 3)' {
        Send-Command 'time warp 1' | Out-Null
        Test-LampToggle 'off' 'act licht' 'PET_NORMAL' 17
        Send-Command 'time warp 8' | Out-Null
        $sleep = Wait-Line '^game: pet=CAT_BABY_SLEEPING \(PET_SLEEPING\) min=25 clock=20:55$' $StepTimeoutS
        Test-Checkpoint 'asleep again' '^> ok min=25 stufe=1 modus=1 '
        Open-DaycareQuestion
        Answer-DaycareYes | Out-Null
        Add-Replay 'act abgabe'
        Test-DaycareStart 'buttons' | Out-Null
        Wait-DoorWalkEnd 'DAYCARE' 1
        Assert-NoLineAfter 'the hand-over of a sleeping pet' $sleep '^game: act=daycare_in done woke=1'
        Test-Checkpoint 'handed over asleep' '^> ok min=25 stufe=1 modus=3 '
        Invoke-NightPause '3' 'the day care scene at night (room dimmed, empty, the note on the door, the three dots of the lock)'
    }
    Invoke-Step 'the pick-up at night after the minimum duration: the pet is awake; the lamp is off: it sleeps again at the next game minute' {
        Send-Command 'time warp 61' | Out-Null
        Send-Code @('L', 'R', 'M') | Out-Null
        Add-Replay 'act abholen'
        Test-DaycareEnd 'buttons' | Out-Null
        Wait-DoorWalkEnd 'ROOM' 0
        Test-Checkpoint 'picked up at night' '^> ok min=86 stufe=1 modus=0 '
        Send-Command 'time warp 1' | Out-Null
        Wait-Line '^game: pet=CAT_BABY_SLEEPING \(PET_SLEEPING\) min=87 clock=21:57$' $StepTimeoutS | Out-Null
        Test-Checkpoint 'sleeps again' '^> ok min=87 stufe=1 modus=1 '
    }
    Invoke-Step 'the maximum duration over the night: handed over 22:12, "time warp 600": "daycare=out by=max" at 08:12, lamp on, "window -> day"' {
        Send-Command 'time warp 15' | Out-Null
        Open-DaycareQuestion
        Answer-DaycareYes | Out-Null
        Add-Replay 'act abgabe'
        Test-DaycareStart 'buttons' | Out-Null
        Send-Command 'time warp 600' | Out-Null
        $w = $script:LastLine
        Wait-Line (Get-ExactRegex 'game: daycare=out by=max') $StepTimeoutS | Out-Null
        if (-not $script:Dry) { Start-Sleep -Milliseconds 1800 }   # the lines of the return and the window come in the next loop runs
        Assert-LineAfter 'the pet is back' $w '^ui: daycare out -> ROOM$'
        Assert-LineAfter 'the lamp at 08:00' $w '^game: lamp=on min=702$'
        Assert-LineAfter 'the window turns bright' $w '^game: window -> day$'
        Test-Checkpoint 'morning' '^> ok min=702 stufe=1 modus=0 '
    }

    # 10. leave the board at the game clock factor 1; no warnings or errors of the board since the start
    Invoke-Step '"time speed 1": "game: speed=1", "> ok speed=1" (the board runs at factor 1 again)' {
        Send-Board 'time speed 1'
        Wait-Line (Get-ExactRegex 'game: speed=1') $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex '> ok speed=1') $StepTimeoutS | Out-Null
        $script:SpeedChanged = $false
    }
    Invoke-Step 'no warn/error lines of the board since the start' {
        if ($script:Dry) { return }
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
    Reset-BoardSpeed   # best effort, only after a "time speed <n>" that was not reset (failed run); never throws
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
