<#
.SYNOPSIS
    PoC 3 test on the device: the game core runs on the ESP32 behind the serial console. The replies of the board are compared
    with the PC simulator, the picture of the pet follows the core, the game clock runs at real time x factor, the catch-up
    after the light sleep, the ending and the reset; checks every step against the log of the board.

.DESCRIPTION
    Drives the running firmware through the serial commands (the game console of src/core/console, the firmware commands of
    src/commands.h, ">R", ">M", ">L+R 6s", ">M 6s", "time speed", "wake") and checks the answers in the log, only through the
    debugMonitor (tools\ps\dbgmon.ps1). The script itself does not open a COM port. It SENDS to the board (send, mark): run it
    yourself, with the debugMonitor running and the board of this project attached (board: own). The test takes about 3 minutes.

    The game time is real time x factor (factor 1 after the boot). The test pauses it (factor 0) for the comparison and the
    picture checks, so that no real-time minute disturbs the numbers; the checks of the clock and of the sleep use factors 60
    and 12. The life starts at the constants of h/app_config.h (APP_GAME_START_CLOCK 10:00, APP_GAME_SEED 1).

    Steps (each prints OK or FEHLER with its duration):
      0  handshake (monitor reachable, board own and connected), mark "test poc3 start"
      1  "wake" first (the board may be in light sleep and loses the first characters of a line: "> ok wake" or "power: wake
         after .. s (uart)"), then "save erase" and a reset of the board by dbgmon (skipped with -NoReboot; the grade must be
         Normal) -> "game: level=0 (default|stored)", "game: load none", "game: PoC 3 started, screen=EGG_CAT idle=<n> s speed=1 start=<hh:mm> seed=<n>"
      2  eggs once round (>R x3), >M -> "ui: M -> ROOM pet=CAT_EGG" and "game: life start species=cat seed=1 clock=10:00 speed=1"
      3  "time speed 0" (the game stands still), "time speed" shows it, a bad value is an error, an unknown command gets
         "> err command: unbekannt (<n> Zeichen)" without an echo, "help" ends with the firmware lines
      4  comparison with the simulator: the SAME command list goes to the board (one command after the other, each answer
         awaited) and to the PC simulator "pflege_sim --console" (built with bz, schema defaults = the balance of the device,
         no --config); all reply lines ("> ok ..." and "> err ...") must be identical, bit for bit (fmt exakt). The "start" of
         the list restarts the life on the board: "game: life start ... by=console"
      5  the picture follows the core (clock stands still): hatching -> CAT_EGG_HATCH, then CAT_BABY_NORMAL 2.1 s later;
         satiety 10 -> CAT_BABY_HUNGRY; satiety 100 -> CAT_BABY_NORMAL; lamp off at night -> "game: lamp=off",
         CAT_BABY_SLEEPING and "game: window -> night" (window by the game clock)
      6  real time with a factor: "time speed 60", about 5 s later the game minute has advanced by the elapsed seconds (+-1.6),
         the "alive" line shows the game values; then "time speed 12" (one game minute per 5 s)
      7  idle: "ui: idle -> DISPLAY_OFF" and "power: sleep (idle n s)", n seconds after the last serial line; asleep for
         -SleepWaitS seconds, "wake" over the serial port -> "power: wake after .. s (uart)", "game: catch-up .. s, <n> min
         -> <picture> (<state>)" with n = seconds / 5 (+-2), "ui: wake -> ROOM"
      7b real time + catch-up against the simulator: the state-changing console commands sent since the last "start" (the
         life of the night step: start, time warp, act, set; recorded by Send-Command) and the game minute after the last of
         them are remembered. After the wake the board gets "fmt exakt", "get", "fmt dez"; its "get" reply (min=M) must equal,
         bit for bit, the last reply of the simulator fed with "fmt exakt", the recorded commands, "time warp <M - minute>"
         and "get". The real-time minutes (factor 60/12) and the catch-up use the same core step as "time warp", so the core
         state must be identical. M must be greater than the recorded minute, else the real-time path did not run.
      8  ending: "time warp 7d" without care -> "game: pet=CAT_GHOST (PET_DEAD_GHOST)"; >L+R 6s -> "ui: reset confirm"; >M 6s -> "ui: M 6s -> EGG_CAT (reset)"
         6 s after the command; eggs once round
      8b "time speed 1" -> "game: speed=1", "> ok speed=1": the board is left at factor 1 (not at 12). If a run aborts after
         a "time speed <n>", the script sends "time speed 1" best effort at the end (after "wake"; never hides the error)
      9  no warn/error lines of the board since the start mark (the "> err" replies are info lines)

    Every wait starts after the id of the last consumed line (wait --after), so there are no races. The wait for a pattern
    fails at once if the board logs an error line (--fail-on-error).

    -SimOnly runs only the simulator half (no board, no debugMonitor): it builds and starts the simulator, prints the replies to
    the command list of step 4 and checks that every command got exactly one reply line. It also runs the simulator call of
    step 7b with a fixed history (the night step, then 5 minutes): "get" must show min=75 and be the same for "time warp 5"
    and for "time warp 2" + "time warp 3".

    Exit code: 0 = PASS, 1 = FAIL (a step failed), 2 = monitor not reachable or board not own/connected.

.PARAMETER NoReboot
    Skip "save erase" and the reset of the board (step 1). The firmware must show the egg selection EGG_CAT (no pet) then, else abort. The idle time, the
    start time and the seed are not in the log then: they are taken from -IdleS, -ExpectClock and -ExpectSeed.

.PARAMETER IdleS
    Idle time of the firmware in seconds (APP_IDLE_TIMEOUT_S), only used with -NoReboot. Default 20.

.PARAMETER ExpectClock
    Start time of the game clock of the firmware (APP_GAME_START_CLOCK), only used with -NoReboot. Default 10:00.

.PARAMETER ExpectSeed
    Seed of the firmware (APP_GAME_SEED), only used with -NoReboot. Default 1.

.PARAMETER SleepWaitS
    Seconds the device stays asleep before the wake (step 7). Default 30.

.PARAMETER BootTimeoutS
    Seconds to wait for the start lines after the reset of the board (the first time sync may block). Default 20.

.PARAMETER StepTimeoutS
    Seconds to wait for the answer to a command. Default 3.

.PARAMETER OverlayToleranceMs
    Allowed deviation of the board time stamps from the length of the hatching picture (2100 ms). Default 600.

.PARAMETER IdleToleranceMs
    Allowed deviation of the idle time and of the hold time. Default 500.

.PARAMETER ClockToleranceMs
    Allowed deviation between the time stamps of the board and the clock of this computer over the sleep (a check that
    the time stamps of the board go on during the light sleep). Default 3000.

.PARAMETER SimExe
    The simulator program. Default: bazel-bin\tools\sim\pflege_sim.exe after ".\bz.ps1 build //tools/sim:pflege_sim" (the
    script builds it when -SimExe is not given).

.PARAMETER SimOnly
    Only the simulator half, see above.

.EXAMPLE
    .\tools\ps\test-poc3.ps1
.EXAMPLE
    .\tools\ps\test-poc3.ps1 -SimOnly
#>
[CmdletBinding()]
param(
    [switch]$NoReboot,
    [int]$IdleS = 20,
    [string]$ExpectClock = '10:00',
    [string]$ExpectSeed = '1',
    [double]$SleepWaitS = 30,
    [double]$BootTimeoutS = 20,
    [double]$StepTimeoutS = 3,
    [int]$OverlayToleranceMs = 600,
    [int]$IdleToleranceMs = 500,
    [int]$ClockToleranceMs = 3000,
    [string]$SimExe = '',
    [switch]$SimOnly
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$script:Dbgmon = Join-Path $PSScriptRoot 'dbgmon.ps1'
$script:DbgmonKnownVersion = '0.6.4'   # the version of the debugMonitor this script was written against (handshake --known)
$script:Cursor = [int64]0       # id of the last consumed line: waits start after it
$script:StartId = [int64]0      # id of the start mark
$script:LastLine = $null        # last line returned by Wait-Line
$script:Failed = $false
$script:StepCount = 0
$script:BoardTouched = $false   # something was sent to the board (the cleanup must not run before)
$script:SpeedChanged = $false   # a "time speed <n>" was sent and not yet reset to factor 1 (see Reset-BoardSpeed)
# The state-changing console commands sent to the board since the last "start" (filled by Send-Command): the history of the
# life that the simulator replays for the comparison after the catch-up (step 7b). Read-only commands are not in it.
$script:LifeCmds = New-Object System.Collections.Generic.List[string]
$script:LifeSnapshot = @()      # copy of LifeCmds at the end of the night step (the life used for the real-time comparison)
$script:LifeMin = -1            # game minute of the board after the last command of LifeSnapshot (lockstep: the clock stood still)

# The command list of step 4: the same for the board and the simulator. It starts the life explicitly (the board restarts its
# life, "by=console") and runs it through hatching, play, feeding (a heap appears), a nap, bathing, illness, the night sleep
# (light off), waking, and death without care. Commands with a different answer on the board (info: evt on; B_L: no buttons in
# the simulator; get <balance parameter>) are not in it. Every command has exactly one reply line.
$script:CompareCommands = @(
    'fmt exakt',
    'start seed=1 stufe=normal uhr=10:00',
    'time warp 40',
    'get',
    'time',
    'time warp 3h',
    'act spielen',
    'get',
    'time warp 2h',
    'act fuettern',
    'time warp 30',
    'get',
    'time warp 2h',
    'get',
    'act baden',
    'time warp 4h',
    'get',
    'time warp 3h',
    'act licht_aus',
    'time warp 6h',
    'get',
    'time',
    'act wecken',
    'act licht_an',
    'time run 20',
    'time warp 1d',
    'get',
    'act blick',
    'time warp 1',
    'get nope',
    'fmt dez'
)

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

# Resets the board (dbgmon reset: an RTS pulse; the firmware saves nothing then). The mark is the cursor, the waits that follow start after it.
function Reset-Board {
    $script:BoardTouched = $true
    $script:Cursor = Add-Mark 'test poc3: dbgmon reset'
    $r = Invoke-Dbg @('reset')
    if ($r.Code -ne 0) { throw ('reset: {0}' -f (Format-Failure $r)) }
}

# Sends text to the board; the next waits start after the line of the sent text.
function Send-Board {
    param([string]$Text)
    $script:BoardTouched = $true
    if ($Text -match '^time speed \d') { $script:SpeedChanged = $true }   # reset to $false only when "speed=1" is confirmed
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

# Board time stamp of a line; throws if the line has none (the test cannot work without).
function Get-RequiredDeviceMs {
    param($Line, [string]$What)
    $v = Get-DeviceMs $Line
    if ($null -eq $v) { throw ('no board time stamp on the line of {0}' -f $What) }
    return $v
}

# Records (lines) after a line id whose text matches Regex (the query of dbgmon "lines"), for checks that must not depend on
# the order of other lines.
function Get-LinesAfter {
    param([int64]$AfterId, [string]$Regex)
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
    param([string]$Exe, [string[]]$Commands = $script:CompareCommands)
    $all = @(Invoke-SimConsole $Exe $Commands)
    $replies = @($all | Where-Object { $_.StartsWith('> ') })
    if ($replies.Count -ne $Commands.Count) {
        throw ('the simulator gave {0} reply lines for {1} commands' -f $replies.Count, $Commands.Count)
    }
    return $replies
}

# The "get" reply (exact format) of the simulator after a life history and "time warp <WarpMin>": the history is the list of
# state-changing commands since the "start" (the "start" line itself is the first one).
function Get-SimGetAfter {
    param([string]$Exe, [string[]]$History, [int]$WarpMin)
    $commands = @('fmt exakt') + @($History) + @(('time warp {0}' -f $WarpMin), 'get')
    $replies = @(Get-SimReplies $Exe $commands)
    return $replies[$replies.Count - 1]
}

# Best effort at the end of a run: the board back to the game clock factor 1 (after "time speed <n>"), also if a step failed
# half way. Never throws (it must not hide the error of the run); does nothing if the board was not touched or never had a
# changed factor.
function Reset-BoardSpeed {
    if (-not $script:BoardTouched -or -not $script:SpeedChanged) { return }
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

# Sends a command and waits for its reply line ("> ok ..." or "> err ..."); returns the text of the reply. The line of the
# reply is $script:LastLine. A reply to an earlier command that is still on its way would be taken for this one: the callers
# wait for the other lines of a command before the next one.
function Send-Command {
    param([string]$Command, [double]$TimeoutS = $StepTimeoutS)
    Send-Board $Command
    $line = Wait-Line '^> (ok|err)( |$)' $TimeoutS
    Add-LifeCommand $Command
    return (Get-LineText $line)
}

# Records a state-changing console command for the history of the life ("start" begins a new one); others are ignored.
function Add-LifeCommand {
    param([string]$Command)
    if ($Command -match '^start( |$)') { $script:LifeCmds.Clear() }
    if ($Command -match '^(start|set|act)( |$)|^time (warp|run)( |$)') { $script:LifeCmds.Add($Command) }
}

# Sends a button command and waits for the answer line (exact text); returns the line.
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

# Throws unless the text matches the regex.
function Assert-Match {
    param([string]$What, [string]$Text, [string]$Regex)
    if ($Text -notmatch $Regex) { throw ('{0}: "{1}" does not match /{2}/' -f $What, $Text, $Regex) }
}

# Game minute of a "> ok min=<m> tag=.. uhr=.." reply (the console command "time").
function Get-GameMinute {
    param([string]$Reply)
    $m = [regex]::Match($Reply, '^> ok min=(-?\d+) tag=\d+ uhr=\d\d:\d\d$')
    if (-not $m.Success) { throw ('"time" reply not readable: {0}' -f $Reply) }
    return [int]$m.Groups[1].Value
}

# A mark after everything the board has said so far: the next waits start behind it (stray lines of an earlier command, for
# example the answer to the rest of the line that woke the device, must not be taken for the answer to the next command).
function Set-CursorBehindStrays {
    param([string]$Text)
    $script:Cursor = Add-Mark $Text
}

# ---- main ----------------------------------------------------------------------------------------

$swAll = [System.Diagnostics.Stopwatch]::StartNew()
Push-Location -LiteralPath $repoRoot
try {
    if ($SimOnly) {
        Write-Host 'PoC 3 test, simulator half only (no board)' -ForegroundColor Cyan
        $exe = Get-SimExe
        $replies = @(Get-SimReplies $exe)
        for ($i = 0; $i -lt $script:CompareCommands.Count; $i++) {
            Write-Host ('  {0,-40} {1}' -f $script:CompareCommands[$i], $replies[$i])
        }
        Write-Host ('  {0} commands, {0} reply lines' -f $script:CompareCommands.Count) -ForegroundColor Green
        # the simulator call of step 7b with a fixed history (the night step) and M - lastLockstepMin = 5: "get" must show min=75
        # and be the same when the 5 minutes come as one warp or as two (2 + 3)
        $night = @('start seed=1 stufe=normal uhr=21:00', 'time warp 40', 'act licht_aus', 'time warp 31')
        $one = Get-SimGetAfter $exe $night 5
        $two = Get-SimGetAfter $exe ($night + 'time warp 2') 3
        Write-Host ('  night history + "time warp 5": {0}' -f $one)
        if ($one -notmatch '^> ok min=75 ') { throw ('"get" after the night history and 5 minutes: min=75 expected: {0}' -f $one) }
        if ($one -cne $two) { throw ('"time warp 5" and "time warp 2" + "time warp 3" differ:' + "`n  $one`n  $two") }
        Write-Host '  "time warp 5" equals "time warp 2" + "time warp 3"' -ForegroundColor Green
        exit 0
    }

    Write-Host 'PoC 3 test: game core on the device, comparison with the simulator, pictures, game clock, sleep, ending' -ForegroundColor Cyan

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

    # The simulator is built before anything is sent: a build problem should not stop the test half way.
    $simExe = Get-SimExe

    $script:StartId = Add-Mark 'test poc3 start'
    $script:Cursor = $script:StartId

    # 1. defined start; idle time, start time and seed of the firmware come from the start line
    $script:IdleS = $IdleS
    $script:ExpClock = $ExpectClock
    $script:ExpSeed = $ExpectSeed
    # The board may be in light sleep: the first characters of a line only wake it and are lost. "wake" first, so the
    # next command arrives in full (awake: "> ok wake", asleep: "power: wake after .. s (uart)").
    Invoke-Step 'start: wake the board ("> ok wake" or "power: wake after .. s (uart)")' {
        Send-Board 'wake'
        Wait-Line '^(> ok wake|power: wake after \d+\.\d s \(uart\))$' 5 | Out-Null
        Start-Sleep -Milliseconds 500
    }
    if ($NoReboot) {
        Invoke-Step ('start: screen EGG_CAT without a pet (no reboot), idle {0} s, start {1}, seed {2} from the parameters' -f $IdleS, $ExpectClock, $ExpectSeed) {
            Wait-Line '^alive #\d+ .*screen=EGG_CAT pet=-( |$)' 4 | Out-Null
        }
    } else {
        # PoC 6: a "reboot" saves the running life and the next boot loads it (no egg selection): erase the save data and reset the
        # board by dbgmon instead; the grade must be Normal (as in test-poc4; a life on another grade would not match the simulator)
        Invoke-Step 'start: "save erase", reset of the board, "game: load none", "game: PoC 3 started, screen=EGG_CAT idle=<n> s speed=1 start=<hh:mm> seed=<n>"' {
            Send-Board 'save erase'
            Wait-Line '^> ok save erase$' $StepTimeoutS | Out-Null
            Reset-Board
            Wait-Line '^game: level=0 \((default|stored)\)$' $BootTimeoutS | Out-Null
            Wait-Line '^game: load none$' $BootTimeoutS | Out-Null
            $line = Wait-Line '^game: PoC 3 started, screen=EGG_CAT idle=\d+ s speed=1 start=\S+ seed=\S+$' $BootTimeoutS
            $m = [regex]::Match((Get-LineText $line), 'idle=(\d+) s speed=1 start=(\S+) seed=(\S+)$')
            $script:IdleS = [int]$m.Groups[1].Value
            $script:ExpClock = $m.Groups[2].Value
            $script:ExpSeed = $m.Groups[3].Value
            Write-Host ('          idle time {0} s, start {1}, seed {2}' -f $script:IdleS, $script:ExpClock, $script:ExpSeed)
        }
    }

    # 2. eggs once round, pick the cat egg: the life starts
    Invoke-Step 'eggs once round (>R x3: DOG, OWL, CAT)' { Test-EggsRound }
    Invoke-Step 'cat egg: >M -> ROOM pet=CAT_EGG, "game: life start ..." with the seed and the start time of the firmware' {
        Test-Button '>M' 'ui: M -> ROOM pet=CAT_EGG' | Out-Null
        $line = Wait-Line '^game: life start species=cat seed=\S+ clock=\d\d:\d\d speed=\d+$' $StepTimeoutS
        $text = Get-LineText $line
        if ($script:ExpSeed -ne 'hw') { Assert-Match 'life start seed' $text ('seed=' + [regex]::Escape($script:ExpSeed) + ' ') }
        if ($script:ExpClock -ne 'local') { Assert-Match 'life start clock' $text ('clock=' + [regex]::Escape($script:ExpClock) + ' ') }
    }

    # 3. the game stands still; the firmware commands answer
    Invoke-Step '"time speed 0": "game: speed=0", "> ok speed=0"; "time speed" shows it; a bad value is an error' {
        Send-Board 'time speed 0'
        Wait-Line (Get-ExactRegex 'game: speed=0') $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex '> ok speed=0') $StepTimeoutS | Out-Null
        $r = Send-Command 'time speed'
        if ($r -cne '> ok speed=0') { throw ('"time speed": {0}' -f $r) }
        $r = Send-Command 'time speed 1441'
        Assert-Match '"time speed 1441"' $r '^> err time: '
        $r = Send-Command 'time speed x'
        Assert-Match '"time speed x"' $r '^> err time: '
        $r = Send-Command 'time speed'
        if ($r -cne '> ok speed=0') { throw ('"time speed" after the errors: {0}' -f $r) }
    }
    Invoke-Step 'an unknown command gets "> err command: unbekannt (<n> Zeichen)" without an echo; "help" lists the firmware commands' {
        $r = Send-Command 'xyzzyx secret'
        if ($r -cne '> err command: unbekannt (13 Zeichen)') { throw ('unknown command: {0}' -f $r) }
        Send-Board 'help'
        Wait-Line '^time speed \[n\] ' $StepTimeoutS | Out-Null
        Wait-Line '^#end$' $StepTimeoutS | Out-Null
        Wait-Line '^> ok$' $StepTimeoutS | Out-Null
        $r = Send-Command 'wake'
        if ($r -cne '> ok wake') { throw ('wake: {0}' -f $r) }
    }

    # 4. the same commands to the board and to the simulator: the replies must be identical
    $script:SimReplies = @()
    $script:BoardReplies = New-Object System.Collections.Generic.List[string]
    Invoke-Step ('comparison: {0} commands to the simulator ({1})' -f $script:CompareCommands.Count, (Split-Path -Leaf $simExe)) {
        $script:SimReplies = @(Get-SimReplies $simExe)
    }
    Invoke-Step ('comparison: the same {0} commands to the board, one after the other' -f $script:CompareCommands.Count) {
        foreach ($cmd in $script:CompareCommands) {
            $script:BoardReplies.Add((Send-Command $cmd 5))
            if ($cmd.StartsWith('start ')) {
                # the console started the life: the firmware restarts the pet and logs it
                Wait-Line (Get-ExactRegex 'game: life start species=cat seed=1 clock=10:00 speed=0 by=console') $StepTimeoutS | Out-Null
            }
        }
    }
    Invoke-Step 'comparison: all reply lines of the board are identical to the simulator, bit for bit' {
        $bad = New-Object System.Collections.Generic.List[string]
        for ($i = 0; $i -lt $script:CompareCommands.Count; $i++) {
            if ($script:BoardReplies[$i] -cne $script:SimReplies[$i]) {
                $bad.Add(("command {0} ""{1}""`n          board: {2}`n          sim:   {3}" -f ($i + 1), $script:CompareCommands[$i], $script:BoardReplies[$i], $script:SimReplies[$i]))
            }
        }
        if ($bad.Count -gt 0) { throw ("{0} of {1} replies differ:`n          {2}" -f $bad.Count, $script:CompareCommands.Count, ($bad -join "`n          ")) }
    }

    # 5. the picture follows the core (the game clock stands still: every game minute is by command)
    Invoke-Step 'hatching: start, "time warp 40" -> CAT_EGG_HATCH, 2.1 s later CAT_BABY_NORMAL' {
        Send-Command 'start seed=1 stufe=normal uhr=10:00' | Out-Null
        Wait-Line (Get-ExactRegex 'game: life start species=cat seed=1 clock=10:00 speed=0 by=console') $StepTimeoutS | Out-Null
        $r = Send-Command 'time warp 40'
        Assert-Match '"time warp 40"' $r '^> ok stop=ziel lief=40 min=39 '
        $hatch = Wait-Line '^game: pet=CAT_EGG_HATCH \(PET_EGG_HATCH\) min=39 clock=10:39$' $StepTimeoutS
        $baby = Wait-Line '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=39 clock=10:39$' 4
        Assert-Distance 'hatching picture' $hatch $baby 2100 $OverlayToleranceMs
    }
    # The picture follows the current values (since PoC 4): a "set" shows the deficit at once, in the same minute; one minute later it stays.
    Invoke-Step 'hungry: satiety 10 -> CAT_BABY_HUNGRY at once; satiety 100 -> CAT_BABY_NORMAL at once' {
        $r = Send-Command 'set satt 10'
        if ($r -cne '> ok satt=10') { throw ('set satt 10: {0}' -f $r) }
        Wait-Line '^game: pet=CAT_BABY_HUNGRY \(PET_HUNGRY\) min=39 clock=10:39$' $StepTimeoutS | Out-Null
        Send-Command 'time warp 1' | Out-Null
        Send-Command 'set satt 100' | Out-Null
        Wait-Line '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=40 clock=10:40$' $StepTimeoutS | Out-Null
    }
    Invoke-Step 'night: start at 21:00, lamp off, 30 minutes -> "game: lamp=off", CAT_BABY_SLEEPING, "game: window -> night"' {
        Send-Command 'start seed=1 stufe=normal uhr=21:00' | Out-Null
        $startId = [int64](Get-Prop $script:LastLine 'id')
        Wait-Line (Get-ExactRegex 'game: life start species=cat seed=1 clock=21:00 speed=0 by=console') $StepTimeoutS | Out-Null
        Send-Command 'time warp 40' | Out-Null
        Wait-Line '^game: pet=CAT_EGG_HATCH \(PET_EGG_HATCH\) min=39 clock=21:39$' $StepTimeoutS | Out-Null
        Wait-Line '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=39 clock=21:39$' 4 | Out-Null
        $r = Send-Command 'act licht_aus'
        Assert-Match 'act licht_aus' $r '^> ok act=licht_aus '
        Wait-Line '^game: lamp=off min=39$' $StepTimeoutS | Out-Null
        Send-Command 'time warp 31' | Out-Null
        Wait-Line '^game: pet=CAT_BABY_SLEEPING \(PET_SLEEPING\) min=\d+ clock=\d\d:\d\d$' $StepTimeoutS | Out-Null
        # the window follows the game clock (22:10 is night): the alive timer sees it within a second. The line can come
        # before the lines waited for above, so ask for it by its id range.
        $night = $null
        for ($i = 0; $i -lt 6 -and $null -eq $night; $i++) {
            $found = @(Get-LinesAfter $startId '^game: window -> night$')
            if ($found.Count -gt 0) { $night = $found[0] } else { Start-Sleep -Milliseconds 500 }
        }
        if ($null -eq $night) { throw 'no "game: window -> night" line after the start at 21:00' }
        # this life (start, warps, acts) is replayed by the simulator after the catch-up (step 7b); the clock stands still, so
        # the game minute now is the minute of the last command
        $script:LifeSnapshot = @($script:LifeCmds)
        $script:LifeMin = Get-GameMinute (Send-Command 'time')
        Write-Host ('          life recorded: {0} commands, game minute {1}' -f $script:LifeSnapshot.Count, $script:LifeMin)
    }

    # 6. real time with a factor
    Invoke-Step '"time speed 60": about 5 s later the game minute has advanced by the elapsed seconds; the "alive" line shows the values' {
        $m0 = Get-GameMinute (Send-Command 'time')
        $sw = [System.Diagnostics.Stopwatch]::StartNew()
        $set = Send-Command 'time speed 60'
        if ($set -cne '> ok speed=60') { throw ('time speed 60: {0}' -f $set) }
        $setLine = $script:LastLine
        Start-Sleep -Milliseconds 5000
        $m1 = Get-GameMinute (Send-Command 'time')
        $sw.Stop()
        $a = Get-DeviceMs $setLine
        $b = Get-DeviceMs $script:LastLine
        $elapsedS = if ($null -ne $a -and $null -ne $b) { ($b - $a) / 1000.0 } else { $sw.Elapsed.TotalSeconds }
        $delta = $m1 - $m0
        Write-Host ('          game minutes advanced: {0} in {1:0.0} s' -f $delta, $elapsedS)
        if ([math]::Abs($delta - $elapsedS) -gt 1.6 -or $delta -lt 3) {
            throw ('game minutes advanced: {0}, expected {1:0.0} +- 1.6 for {1:0.0} s at factor 60' -f $delta, $elapsedS)
        }
        Wait-Line '^alive #\d+ .* min=\d+ clock=\d\d:\d\d speed=60 hp=\d+ satt=\d+ fit=\d+ spass=\d+ hyg=\d+ poo=\d+' 3 | Out-Null
        $r = Send-Command 'time speed 12'
        if ($r -cne '> ok speed=12') { throw ('time speed 12: {0}' -f $r) }
    }

    # 7. idle, sleep, wake over the serial port, catch-up
    $script:SleepLine = $null
    Invoke-Step 'idle: "ui: idle -> DISPLAY_OFF" and "power: sleep (idle n s)" after the idle time (the serial line counts)' {
        $lastCommand = $script:LastLine
        $idleLine = Wait-Line (Get-ExactRegex 'ui: idle -> DISPLAY_OFF') ($script:IdleS + 6)
        Assert-Distance 'idle time' $lastCommand $idleLine ($script:IdleS * 1000) $IdleToleranceMs
        $script:SleepLine = Wait-Line (Get-ExactRegex ('power: sleep (idle {0} s)' -f $script:IdleS)) $StepTimeoutS
    }
    Invoke-Step ('sleep {0} s, "wake" over the serial port: power: wake, game: catch-up (minutes by the time asleep), ui: wake -> ROOM' -f $SleepWaitS) {
        $watch = [System.Diagnostics.Stopwatch]::StartNew()
        Start-Sleep -Milliseconds ([int]($SleepWaitS * 1000))
        Send-Board 'wake'
        $wakeLine = Wait-Line '^power: wake after \d+\.\d s \(uart\)$' ($StepTimeoutS + 3)
        $catchLine = Wait-Line '^game: catch-up \d+\.\d s, \d+ min -> \S+ \(\S+\)$' $StepTimeoutS
        $m = [regex]::Match((Get-LineText $catchLine), '^game: catch-up (\d+\.\d) s, (\d+) min -> (\S+) \((\S+)\)$')
        if (-not $m.Success) { throw ('catch-up line not readable: {0}' -f (Get-LineText $catchLine)) }
        $secs = [double]::Parse($m.Groups[1].Value, [System.Globalization.CultureInfo]::InvariantCulture)
        $minutes = [int]$m.Groups[2].Value
        # factor 12: one game minute per 5 s; the last minute before the sleep may be up to 5 s old
        $expected = $secs / 5.0
        Write-Host ('          asleep {0:0.0} s: {1} game minutes (expected {2:0.0} +- 2) -> {3} ({4})' -f $secs, $minutes, $expected, $m.Groups[3].Value, $m.Groups[4].Value)
        if ([math]::Abs($minutes - $expected) -gt 2) {
            throw ('catch-up: {0} game minutes for {1:0.0} s at factor 12, expected {2:0.0} +- 2' -f $minutes, $secs, $expected)
        }
        # the time stamps of the board must go on during the sleep: compare with the clock of this computer
        $hostElapsed = $watch.ElapsedMilliseconds
        $slept = (Get-RequiredDeviceMs $wakeLine 'the wake') - (Get-RequiredDeviceMs $script:SleepLine 'the sleep')
        if ([math]::Abs($slept - $hostElapsed) -gt $ClockToleranceMs) {
            throw ('board time asleep: {0} ms, clock of this computer: {1} ms (more than {2} ms apart: do the time stamps of the board stop in the light sleep?)' -f $slept, $hostElapsed, $ClockToleranceMs)
        }
        Wait-Line (Get-ExactRegex 'ui: wake -> ROOM') $StepTimeoutS | Out-Null
        # the rest of the line that woke the device ("ke") may have got an answer of its own: step behind it
        Start-Sleep -Milliseconds 400
        Set-CursorBehindStrays 'test poc3 after wake'
    }

    # 7b. the real-time minutes and the catch-up go through the same core step as "time warp": the simulator, fed with the recorded
    # history of the life and "time warp <n>" for the minutes that came on top, must give the same "get" line
    Invoke-Step 'real time + catch-up: board "get" after the wake equals the simulator (same history, "time warp <n>")' {
        if ($script:LifeSnapshot.Count -eq 0 -or $script:LifeMin -lt 0) { throw 'no life history recorded (the night step did not finish)' }
        $r = Send-Command 'fmt exakt'
        Assert-Match '"fmt exakt"' $r '^> ok'
        $boardGet = Send-Command 'get'
        $r = Send-Command 'fmt dez'
        Assert-Match '"fmt dez"' $r '^> ok'
        $m = [regex]::Match($boardGet, '^> ok min=(-?\d+) ')
        if (-not $m.Success) { throw ('"get" reply of the board not readable: {0}' -f $boardGet) }
        $boardMin = [int]$m.Groups[1].Value
        $warp = $boardMin - $script:LifeMin
        Write-Host ('          M = {0} (board after the wake), last lockstep minute {1}: n = {2} minutes of real time + catch-up' `
                -f $boardMin, $script:LifeMin, $warp)
        if ($warp -le 0) {
            throw ('the board is at game minute {0}, not after the lockstep minute {1}: the real-time path did not run' -f $boardMin, $script:LifeMin)
        }
        $simGet = Get-SimGetAfter $simExe $script:LifeSnapshot $warp
        if ($boardGet -cne $simGet) {
            $head = '"get" differs after {0} commands and "time warp {1}":' -f $script:LifeSnapshot.Count, $warp
            throw ($head + "`n          board: $boardGet`n          sim:   $simGet")
        }
    }

    # 8. the ending: death without care, the ghost, the reset
    Invoke-Step 'ending: "time warp 7d" without care -> "> ok stop=tod", "game: pet=CAT_GHOST (PET_DEAD_GHOST)"' {
        $r = Send-Command 'time warp 7d' 5
        Assert-Match 'time warp 7d' $r '^> ok stop=tod '
        Wait-Line '^game: pet=CAT_GHOST \(PET_DEAD_GHOST\) min=\d+ clock=\d\d:\d\d$' $StepTimeoutS | Out-Null
    }
    Invoke-Step 'reset: >L+R 6s asks, >M 6s -> EGG_CAT (reset), 6 s after the command' {
        Send-Board '>L+R 6s'
        Wait-Line (Get-ExactRegex 'ui: reset confirm') (6 + $StepTimeoutS) | Out-Null
        Send-Board '>M 6s'
        $cmdLine = Wait-Line (Get-ExactRegex 'command: hold M 6000 ms') $StepTimeoutS
        $resetLine = Wait-Line (Get-ExactRegex 'ui: M 6s -> EGG_CAT (reset)') (6 + $StepTimeoutS)
        Assert-Distance 'hold' $cmdLine $resetLine 6000 $IdleToleranceMs
    }
    Invoke-Step 'eggs once round again (>R x3: DOG, OWL, CAT)' { Test-EggsRound }

    # 8b. leave the board at the game clock factor 1 (the test left it at 12)
    Invoke-Step '"time speed 1": "game: speed=1", "> ok speed=1" (the board runs at factor 1 again)' {
        Send-Board 'time speed 1'
        Wait-Line (Get-ExactRegex 'game: speed=1') $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex '> ok speed=1') $StepTimeoutS | Out-Null
        $script:SpeedChanged = $false
    }

    # 9. no warnings or errors of the board since the start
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
