<#
.SYNOPSIS
    PoC 4 test on the device: the pet is cared for with the three buttons (virtual buttons over the serial console). The result
    pictures, the refusals with their symbols, the lamp, the buttons that do nothing during a result picture and the state of
    the game core are checked against the log of the board and against the PC simulator.

.DESCRIPTION
    Drives the running firmware through the serial commands (">M", ">R", ">L" of src/commands.cpp for the buttons, "time warp",
    "set", "get" of the game console of src/core/console) and checks the answers in the log, only through the debugMonitor
    (tools\ps\dbgmon.ps1). The script itself does not open a COM port. It SENDS to the board (send, mark): run it yourself,
    with the debugMonitor running and the board of this project attached (board: own). The test takes about 4 minutes.

    The game clock stands still (factor 0) from the start of the life, every game minute is by command ("time warp"): the
    numbers do not depend on the real time. The results run in real time: the pet walks to the room of the action (playing:
    Playroom, feeding: Kitchen, cleaning: Utility, bathing: Bathroom, medicine: Sickroom; a refused action takes place in the
    same room, in the egg and for the lamp it stays in Home), the result
    (5 s, a refusal 2 s) starts when the pet has arrived there ("game: arrived current_room=<room>"), then the pet walks home.
    The walk has no fixed length (a few seconds, visu decides): the script waits up to -WalkTimeoutS for it and measures the
    result from the arrival line.
    The life starts at the constants of h/app_config.h (APP_GAME_START_CLOCK 10:00, APP_GAME_SEED 1; both must be fixed
    values, the simulator replay needs them).

    A virtual button is an immediate press (no release): the rule "a single press counts on release, not in a grip with a
    second button" (F10) belongs to the real buttons; it is covered by the PC simulator (tools\pcsim\scripts\poc4.txt) and the
    tests of //tools/fw:test.

    Feeding goes through the food menu (PoC 5): M on Feed opens it on the meal ("ui: M -> MENU_FOOD_MEAL"), a second M feeds
    ("ui: M -> MENU_FOOD_MEAL -> ROOM"). The action menu has seven entries since PoC 5 (Play, Feed, Clean, Bath, Medicine, Daycare,
    Back); this test uses the first five. The day care, the cake and the night are in test-poc5.ps1.

    Every press of a button (also one that does nothing on the screen) is a look at the pet: the firmware calls
    Console::act(blick) first, then the screen machine. The action of a menu entry or of R is Console::act, the same code as
    the console command "act ...". The simulator therefore gets the same life as a replay: "act blick" for every press, then
    the "act ..." of the action (refused actions too: before the first game minute and in the egg the simulator answers
    "> err act: ..." and nothing changes, as on the board). With the balance of the device (schema defaults) a look changes no
    value of the core (the protection "allein" is off), so the comparison cannot see it: the test counts the debug lines
    "game: look" of the board instead (debug level is compiled in, __LOG_LEVEL_DEBUG of libs/NexLogMonitor): none while the
    pet is an egg (the action "blick" is refused there), one per press after the hatching, an ignored press included.

    Steps (each prints OK or FEHLER with its duration):
      0  handshake (monitor reachable, board own and connected), mark "test poc4 start"
      1  "wake" first (the board may be in light sleep), then reboot (skipped with -NoReboot), eggs once round, >M ->
         "game: life start species=cat seed=<n> clock=<hh:mm> ..."; "time speed 0" (the game stands still)
      2  before the first game minute: feeding is refused with the cross ("game: act=feed refused=no_minute symbol=cross",
         "ui: result -> RESULT"); a button during the picture does nothing; the picture is 2 s long ("ui: result end -> ROOM");
         R (the lamp) is refused the same way
      3  the egg after the first game minute: feeding refused (egg, cross), the lamp at noon goes off and on again with R
         ("game: act=light_toggle done ...", "game: lamp=off|on"; the lamp is a state of the room, no result picture)
      4  hatching ("time warp 3"): CAT_EGG_HATCH, then CAT_BABY_NORMAL when its animation is done (about 2.1 s); no "game: look" so far (the presses in the
         egg were no looks); checkpoint against the simulator
      5  refusals with symbols: feeding when full (full), playing with low fitness (tired), cleaning without a heap (no heap),
         bathing a clean pet (clean), medicine for a healthy pet (no symbol); each walks to the room of the action and shows
         PET_REFUSE there for 2 s (from the arrival), a button during the picture does nothing, then the pet walks home; playing
         without a refusal: the pet walks to the Playroom
         ("game: current_room=playroom"), a button during the walk does nothing, 5 s from "game: arrived current_room=playroom",
         PET_HAPPY (the pet plays), then the pet walks home
      6  hungry (satiety 40), feeding: the walk to the Kitchen, PET_EATING 5 s from the arrival, a button during it does nothing,
         afterwards the room WITHOUT the hungry picture (the picture follows the current values); the lamp at noon off and on
         again with R (no picture)
      7  "time warp 70": a heap lies; the values are set to 100; cleaning takes the heap away: the pet walks to the Utility room
         ("game: act=clean_all done ...", "game: poo=0", "game: current_room=utility"), the heap is still drawn while the pet
         leaves (debug line "game: poo to visu=0 shown_room=utility": visu is told only when Home is no longer drawn), 5 s from
         the arrival, PET_NORMAL stays (cleaning has no picture of its own)
      8  bathing a dirty pet: the walk to the Bathroom, PET_BATH 5 s; medicine for a sick pet: the walk to the Sickroom,
         PET_MEDICINE 5 s, given again at once it is refused (the medicine still works: the clock)
      8b a sleeping pet (nap: a meal, "time warp 80" for a heap, fitness 20, "time warp 2"): cleaning takes the heap away and WAKES
         the pet ("woke=1", costs fitness 5 and fun 3): CAT_BABY_NORMAL, the walk to the Utility room, 5 s from the arrival; a new
         nap without a heap: cleaning is refused ("symbol=none"), shows nothing and the pet sleeps on; feeding a full pet is
         refused but wakes it ("woke=1"): PET_REFUSE with the symbol full, then CAT_BABY_NORMAL; checkpoints with the simulator
      9  "time speed 1" (the board runs at factor 1 again); the number of "game: look" lines equals the number of presses
         since the hatching; no warn/error lines of the board since the start mark

    Checkpoints (steps 4, 5, 6, 7, 8): the state of the board ("get", exact numbers) must equal, bit for bit, the answer of
    "pflege_sim --console" (built with bz, schema defaults = the balance of the device, no --config) fed with the replay of the
    life so far: "start seed=<n> stufe=normal uhr=<hh:mm>", the "set" and "time warp" commands and the "act ..." lines of the
    presses.

    Every wait starts after the id of the last consumed line (wait --after), so there are no races. The wait for a pattern
    fails at once if the board logs an error line (--fail-on-error). A press during a result picture must leave a debug
    line "ui: <key> ignored in RESULT" and no change of the screen.

    -SimOnly runs the whole scenario without a board and without the debugMonitor: nothing is sent, no log is read; the
    simulator half runs (it builds and starts the simulator), every checkpoint prints the simulator's answers and checks them
    for the values the scenario expects (for example the heap and the stage). It shows that the replay is consistent.

    Exit code: 0 = PASS, 1 = FAIL (a step failed), 2 = monitor not reachable or board not own/connected.

.PARAMETER NoReboot
    Skip the clean start (step 1: "save erase" and a reset of the board). The firmware must show the egg selection EGG_CAT (no pet) then, else abort.

.PARAMETER BootTimeoutS
    Seconds to wait for the start line after the reboot (the first time sync may block). Default 20.

.PARAMETER StepTimeoutS
    Seconds to wait for the answer to a command. Default 3.

.PARAMETER OverlayToleranceMs
    Allowed deviation of the board time stamps from the length of a result (2000 ms refusal, 5000 ms eating, bath, medicine,
    playing and cleaning, measured from the line "game: arrived current_room=<room>" to "ui: result end -> ROOM") and of the
    hatching picture (about 2100 ms: the animation of the picture decides, visu::petImageDone()). Default 600.

.PARAMETER WalkTimeoutS
    Seconds to wait for the walk of the pet to a room (until "game: arrived current_room=<room>") and for the walk home after a
    result. visu has no fixed length for it (a few seconds; a slow or small pet takes longer; visu gives up after 12 s). Default 15.

.PARAMETER SimExe
    The simulator program. Default: bazel-bin\tools\sim\pflege_sim.exe after ".\bz.ps1 build //tools/sim:pflege_sim" (the
    script builds it when -SimExe is not given).

.PARAMETER SimOnly
    Only the simulator half, see above.

.PARAMETER TraceFile
    Appends one line per command sent to the board ("S <text>") and per awaited log line ("W <regex>") in the order of the
    scenario (with -SimOnly: a way to check the regexes against the log of the PC simulator, which runs the same firmware code).

.EXAMPLE
    .\tools\ps\test-poc4.ps1
.EXAMPLE
    .\tools\ps\test-poc4.ps1 -SimOnly
#>
[CmdletBinding()]
param(
    [switch]$NoReboot,
    [double]$BootTimeoutS = 20,
    [double]$StepTimeoutS = 3,
    [int]$OverlayToleranceMs = 600,
    [double]$WalkTimeoutS = 15,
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
$script:Hatched = $false        # the pet has hatched: from now on every press is a look (before, the action "blick" is refused)
$script:LookMark = [int64]0     # id of the last line before the first press of the hatched pet
$script:LooksExpected = 0       # presses since then
# The replay of the life for the simulator: the state-changing console commands sent to the board since the "start" (filled by
# Send-Command) and the "act ..." lines of the presses (filled by Send-Key and the callers), in the order the board got them.
$script:Replay = New-Object System.Collections.Generic.List[string]
# The menu entries in ring order (the cursor starts on the first one when the menu opens). Seven entries since PoC 5; the test uses the
# first five, Feed goes through the food menu (see Select-MenuItem).
$script:MenuItems = @('PLAY', 'FEED', 'CLEAN', 'BATH', 'MEDICINE', 'DAYCARE', 'BACK')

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
    $script:Cursor = Add-Mark 'test poc4: dbgmon reset'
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
# wait for the other lines of a command before the next one.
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
function Send-Key {
    param([string]$Key, [string]$UiLine)
    Send-Board ('>' + $Key)
    $line = Wait-Line (Get-ExactRegex $UiLine) $StepTimeoutS
    Add-Replay 'act blick'
    if ($script:Hatched) { $script:LooksExpected++ }
    return $line
}

# A press that the screen machine ignores (during a result picture): the debug line "ui: <key> ignored in RESULT" follows it and
# no "ui:" line of a change of the screen. The reply "> ok" of the command is the sync.
function Test-IgnoredKey {
    param([string]$Key)
    Send-Board ('>' + $Key)
    Wait-Line '^> ok$' $StepTimeoutS | Out-Null
    Add-Replay 'act blick'
    if ($script:Hatched) { $script:LooksExpected++ }
    $ignored = Wait-Line (Get-ExactRegex ('ui: ' + $Key + ' ignored in RESULT')) $StepTimeoutS
    Start-Sleep -Milliseconds 400
    Assert-NoLineAfter ('button {0} during a result picture' -f $Key) $ignored '^ui: (?!result end ).* -> '   # a change of the screen caused by the press (the end of the result picture by its own time is none; the waits of dbgmon take ~1 s)
}

# The number of "game: look" lines since the hatching equals the number of presses since then (every press is a look, also an
# ignored one); before the hatching there is none (the action "blick" is refused in the egg).
function Assert-Looks {
    param([string]$Where)
    if ($script:Dry) { return }
    if (-not $script:Hatched) {
        $n = @(Get-LinesAfter $script:StartId '^game: look$').Count
        if ($n -ne 0) { throw ('{0}: {1} "game: look" line(s) while the pet is an egg, none expected' -f $Where, $n) }
        return
    }
    $n = @(Get-LinesAfter $script:LookMark '^game: look$').Count
    if ($n -ne $script:LooksExpected) {
        throw ('{0}: {1} "game: look" line(s) since the hatching for {2} presses (every press is a look)' -f $Where, $n, $script:LooksExpected)
    }
}

# The entry of the action menu (0 = Play .. 4 = Medicine) chosen with the buttons: M opens the menu, R moves on, M chooses.
# Feed (1) opens the food menu on the meal: a second M feeds ("ui: M -> MENU_FOOD_MEAL -> ROOM"). Returns the line of the choice
# ("ui: M -> MENU_<item> -> ROOM"). The action follows in the log ("game: act=...").
function Select-MenuItem {
    param([int]$Index)
    Send-Key 'M' 'ui: M -> MENU_PLAY' | Out-Null
    for ($i = 1; $i -le $Index; $i++) { Send-Key 'R' ('ui: R -> MENU_' + $script:MenuItems[$i]) | Out-Null }
    if ($Index -eq 1) {
        Send-Key 'M' 'ui: M -> MENU_FOOD_MEAL' | Out-Null
        return (Send-Key 'M' 'ui: M -> MENU_FOOD_MEAL -> ROOM')
    }
    return (Send-Key 'M' ('ui: M -> MENU_' + $script:MenuItems[$Index] + ' -> ROOM'))
}

# The result of an action: the lines of the action (in the order of the log: act, picture, "game: current_room=<room>" when the
# pet goes to a room, "ui: result -> RESULT"), an optional press during the result (it does nothing), the arrival of the pet
# in its room ("game: arrived current_room=<room>"), the end of the result and its length from the arrival; for a room other
# than Home the walk back home is waited for (the next step starts with the pet at rest). The line of the action stays in
# $script:ActLine.
#   ActLine    exact text of the "game: act=..." line
#   PetStart   regex of the "game: pet=..." line that shows the picture ('' if the pet shows none: the egg, playing, cleaning)
#   PetEnd     regex of the "game: pet=..." line when the picture is over ('' if there is none)
#   Room       current_room of the result: playroom, kitchen, utility, bathroom, sickroom (a refusal: the room of the refused
#              action); home for a refusal in the egg or of the lamp (it waits for the arrival when the pet is still walking home)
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

# An action with a refusal: menu entry (or R, Index -1), the refusal line, the picture of 2 s in the room of the action (Home for
# the lamp and in the egg: reasons no_minute, egg).
function Test-Refusal {
    param([int]$Index, [string]$Reason, [string]$Symbol, [string]$SimAct, [string]$PetStart, [string]$PetEnd, [string]$IgnoredKey = '')
    if ($Index -ge 0) {
        Select-MenuItem $Index | Out-Null
        $action = switch ($Index) { 0 { 'play' } 1 { 'feed' } 2 { 'clean_all' } 3 { 'bath' } default { 'medicine' } }
    } else {
        Send-Key 'R' 'ui: R -> ROOM' | Out-Null
        $action = 'light_toggle'
    }
    Add-Replay $SimAct
    $room = 'home'
    if ($Index -ge 0 -and $Reason -notin @('no_minute', 'egg')) {
        $room = @('playroom', 'kitchen', 'utility', 'bathroom', 'sickroom')[$Index]
    }
    Test-ResultPicture ('game: act={0} refused={1} symbol={2}' -f $action, $Reason, $Symbol) $PetStart $PetEnd 2000 $IgnoredKey $room
}

# R in the room: the lamp is a state of the room and switches at any time (no refusal, no result picture). LampState: the state
# after the press ('on' or 'off'), SimAct: the replay line that gives the simulator the same state, PetImage: the picture the
# "done" line names (PET_EGG, PET_NORMAL), Min: the game minute of "game: lamp=... min=<n>".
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
# values, heaps, lamp, illness, the state of the random numbers). The regex checks what the scenario expects of the simulator's
# "get" (the scenario is consistent: stage, heaps). The looks are counted here too.
function Test-Checkpoint {
    param([string]$Name, [string]$GetRegex = '')
    $sim = Get-SimStateAfter $script:SimExePath @($script:Replay)
    Write-Host ('          checkpoint {0} ({1} replay lines): {2}' -f $Name, $script:Replay.Count, ($sim -replace ' (hp|satt|fit|spass|hyg)=\S+', ''))
    if ($GetRegex -ne '') { Assert-Match ('checkpoint {0}: "get" of the simulator' -f $Name) $sim $GetRegex }
    if ($script:Dry) { return }
    $board = Get-BoardState
    if ($board -cne $sim) {
        throw ("checkpoint {0}: the board differs from the simulator after {1} replay lines:`n          board: {2}`n          sim:   {3}" -f $Name, $script:Replay.Count, $board, $sim)
    }
    Assert-Looks ('checkpoint ' + $Name)
}

# The eggs once round: R, R, R from the cat egg (dog, owl, cat).
function Test-EggsRound {
    Send-Board '>R'; Wait-Line (Get-ExactRegex 'ui: R -> EGG_DOG') $StepTimeoutS | Out-Null
    Send-Board '>R'; Wait-Line (Get-ExactRegex 'ui: R -> EGG_OWL') $StepTimeoutS | Out-Null
    Send-Board '>R'; Wait-Line (Get-ExactRegex 'ui: R -> EGG_CAT') $StepTimeoutS | Out-Null
}

# ---- main ----------------------------------------------------------------------------------------

$swAll = [System.Diagnostics.Stopwatch]::StartNew()
Push-Location -LiteralPath $repoRoot
try {
    if ($script:Dry) {
        Write-Host 'PoC 4 test, simulator half only (no board, nothing is sent)' -ForegroundColor Cyan
    } else {
        Write-Host 'PoC 4 test: care with the buttons on the device, result pictures, refusals with symbols, comparison with the simulator' -ForegroundColor Cyan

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

    $script:StartId = Add-Mark 'test poc4 start'
    $script:Cursor = $script:StartId

    # 1. defined start: wake, reboot, eggs, the life starts; the game clock stands still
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
    Invoke-Step 'eggs once round (>R x3), cat egg >M: "game: life start ...", "time speed 0" (the game stands still)' {
        Test-EggsRound
        Send-Board '>M'
        Wait-Line (Get-ExactRegex 'ui: M -> ROOM pet=CAT_EGG') $StepTimeoutS | Out-Null
        $line = Wait-Line '^game: life start species=cat seed=\S+ clock=\S+ speed=\d+$' $StepTimeoutS
        $m = [regex]::Match((Get-LineText $line), 'seed=(\S+) clock=(\S+) speed=')
        if (-not $script:Dry) {
            if ($m.Groups[1].Value -notmatch '^\d+$' -or $m.Groups[2].Value -notmatch '^\d\d:\d\d$') {
                throw ('the replay needs a fixed seed and start time (APP_GAME_SEED, APP_GAME_START_CLOCK): {0}' -f (Get-LineText $line))
            }
            Add-LifeCommand ('start seed={0} stufe=normal uhr={1}' -f $m.Groups[1].Value, $m.Groups[2].Value)
        } else {
            Add-LifeCommand 'start seed=1 stufe=normal uhr=10:00'
        }
        Send-Board 'time speed 0'
        Wait-Line (Get-ExactRegex 'game: speed=0') $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex '> ok speed=0') $StepTimeoutS | Out-Null
    }

    # 2. before the first game minute (minute -1): every action is refused with the cross
    Invoke-Step 'before the first game minute: feeding refused (cross), a button during the picture does nothing, 2 s; the lamp refused (no minute)' {
        Test-Refusal 1 'no_minute' 'cross' 'act fuettern' '' '' 'L'
        Test-Refusal -1 'no_minute' 'cross' 'act licht' '' ''
    }

    # 3. the egg after the first game minute
    Invoke-Step 'the egg (game minute 0): feeding refused (egg, cross); the lamp at noon goes off and on again (a state of the room, no picture)' {
        $r = Send-Command 'time warp 1'
        Assert-Match '"time warp 1"' $r '^> ok'
        Test-Refusal 1 'egg' 'cross' 'act fuettern' '' ''
        Test-LampToggle 'off' 'act licht' 'PET_EGG' 0
        Test-LampToggle 'on' 'act licht_an' 'PET_EGG' 0
    }

    # 4. hatching
    Invoke-Step 'hatching: "time warp 3" -> CAT_EGG_HATCH, about 2.1 s later (the animation is done) CAT_BABY_NORMAL' {
        Send-Command 'time warp 3' | Out-Null
        $hatch = Wait-Line '^game: pet=CAT_EGG_HATCH \(PET_EGG_HATCH\) min=3 clock=10:03$' $StepTimeoutS
        $baby = Wait-Line '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=3 clock=10:03$' 4
        Assert-Distance 'hatching picture' $hatch $baby 2100 $OverlayToleranceMs
        Assert-Looks 'before the hatching'   # the presses in the egg were no looks
        $script:Hatched = $true
        $script:LookMark = [int64](Get-Prop $baby 'id')
        Test-Checkpoint 'hatched' '^> ok min=3 stufe=1 '
    }

    # 5. refusals with symbols (each: head shake 2 s with the symbol of the reason, then the room)
    Invoke-Step 'feeding when full: PET_REFUSE with the symbol full, a button during the picture does nothing, then CAT_BABY_NORMAL' {
        Send-Command 'set satt 100' | Out-Null
        Test-Refusal 1 'full' 'full' 'act fuettern' '^game: pet=CAT_BABY_REFUSE \(PET_REFUSE\) min=3 clock=10:03$' '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=3 clock=10:03$' 'R'
    }
    Invoke-Step 'playing: walk to the Playroom, PET_HAPPY, 5 s from the arrival, a button does nothing; low fitness: refused (tired)' {
        Select-MenuItem 0 | Out-Null
        Add-Replay 'act spielen 1'
        Test-ResultPicture 'game: act=play done woke=0 -> PET_HAPPY' '^game: pet=CAT_BABY_HAPPY \(PET_HAPPY\) min=3 clock=10:03$' '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=3 clock=10:03$' 5000 'M' 'playroom'
        Send-Command 'set fit 10' | Out-Null
        Test-Refusal 0 'play_fitness' 'tired' 'act spielen 1' '^game: pet=CAT_BABY_REFUSE \(PET_REFUSE\) min=3 clock=10:03$' '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=3 clock=10:03$'
        Send-Command 'set fit 100' | Out-Null
    }
    Invoke-Step 'cleaning without a heap: refused (symbol no heap); bathing a clean pet: refused (symbol clean); medicine for a healthy pet: refused (no symbol)' {
        $refuse = '^game: pet=CAT_BABY_REFUSE \(PET_REFUSE\) min=3 clock=10:03$'
        $normal = '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=3 clock=10:03$'
        Test-Refusal 2 'no_poop' 'no_poo' 'act sauber' $refuse $normal
        Test-Refusal 3 'bath_clean' 'clean' 'act baden' $refuse $normal
        Test-Refusal 4 'medicine_not_sick' 'none' 'act medizin' $refuse $normal
        Test-Checkpoint 'refusals' '^> ok min=3 stufe=1 .* haeufchen=0 '
    }

    # 6. hungry, fed: the eating picture, then the room without the hungry picture
    Invoke-Step 'hungry (satiety 40), feeding: walk to the Kitchen, PET_EATING 5 s from the arrival, a button does nothing, then no hungry picture' {
        Send-Command 'set satt 40' | Out-Null
        Wait-Line '^game: pet=CAT_BABY_HUNGRY \(PET_HUNGRY\) min=3 clock=10:03$' $StepTimeoutS | Out-Null
        Select-MenuItem 1 | Out-Null
        Add-Replay 'act fuettern'
        Test-ResultPicture 'game: act=feed done woke=0 -> PET_EATING' '^game: pet=CAT_BABY_EATING \(PET_EATING\) min=3 clock=10:03$' `
            '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=3 clock=10:03$' 5000 'M' 'kitchen'
        $end = $script:LastLine
        Start-Sleep -Milliseconds 1200
        Assert-NoLineAfter 'after eating' $end '^game: pet=CAT_BABY_HUNGRY'
        Test-Checkpoint 'fed' '^> ok min=3 stufe=1 .* haeufchen=0 '
    }
    Invoke-Step 'the lamp at noon with R: goes off and on again (a state of the room, no result picture)' {
        Test-LampToggle 'off' 'act licht' 'PET_NORMAL' 3
        Test-LampToggle 'on' 'act licht_an' 'PET_NORMAL' 3
    }

    # 7. a heap lies; cleaning takes it away: the pet is in the Utility room for it
    Invoke-Step '"time warp 70": a heap ("game: poo=1"); values 100' {
        Send-Command 'time warp 70' | Out-Null
        Wait-Line '^game: poo=1 min=\d+$' $StepTimeoutS | Out-Null
        Send-Command 'set satt 100' | Out-Null
        Send-Command 'set hyg 100' | Out-Null
        Send-Command 'set fit 100' | Out-Null
        Send-Command 'set spass 100' | Out-Null
        Test-Checkpoint 'a heap lies' '^> ok min=73 stufe=1 .* haeufchen=1 '
    }
    Invoke-Step 'cleaning: "act=clean_all done", "poo=0", walk to the Utility room (heap drawn until the pet has left Home), 5 s from the arrival' {
        Select-MenuItem 2 | Out-Null
        Add-Replay 'act sauber'
        Test-ResultPicture 'game: act=clean_all done woke=0 -> PET_NORMAL' '' '' 5000 'L' 'utility'
        Assert-LineAfter 'cleaning' $script:ActLine '^game: poo=0 min=\d+$'
        # the heaps went to visu when Home was no longer drawn (the pet had left), not with the press (debug line of src/app.cpp)
        Assert-LineAfter 'cleaning: heaps handed to visu with the pet out of Home' $script:ActLine '^game: poo to visu=0 shown_room=utility$'
        Test-Checkpoint 'cleaned' '^> ok min=73 stufe=1 .* haeufchen=0 '
    }

    # 8. bathing and medicine with their pictures
    Invoke-Step 'a dirty pet (hygiene 20), bathing: the walk to the Bathroom, PET_BATH 5 s from the arrival, then CAT_BABY_NORMAL' {
        Send-Command 'set hyg 20' | Out-Null
        Wait-Line '^game: pet=CAT_BABY_DIRTY \(PET_DIRTY\) min=73 clock=\d\d:\d\d$' $StepTimeoutS | Out-Null
        Select-MenuItem 3 | Out-Null
        Add-Replay 'act baden'
        Test-ResultPicture 'game: act=bath done woke=0 -> PET_BATH' '^game: pet=CAT_BABY_BATH \(PET_BATH\) min=73 clock=\d\d:\d\d$' `
            '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=73 clock=\d\d:\d\d$' 5000 '' 'bathroom'
        Test-Checkpoint 'bathed' '^> ok min=73 stufe=1 '
    }
    Invoke-Step 'a sick pet (HP 30, one minute), medicine: walk to the Sickroom, PET_MEDICINE 5 s from the arrival; again: refused (clock)' {
        Send-Command 'set hp 30' | Out-Null
        Send-Command 'time warp 1' | Out-Null
        Wait-Line '^game: pet=CAT_BABY_SICK \(PET_SICK\) min=74 clock=\d\d:\d\d$' $StepTimeoutS | Out-Null
        Select-MenuItem 4 | Out-Null
        Add-Replay 'act medizin'
        Test-ResultPicture 'game: act=medicine done woke=0 -> PET_MEDICINE' '^game: pet=CAT_BABY_MEDICINE \(PET_MEDICINE\) min=74 clock=\d\d:\d\d$' `
            '^game: pet=CAT_BABY_SICK \(PET_SICK\) min=74 clock=\d\d:\d\d$' 5000 '' 'sickroom'
        Test-Refusal 4 'medicine_active' 'clock' 'act medizin' '^game: pet=CAT_BABY_REFUSE \(PET_REFUSE\) min=74 clock=\d\d:\d\d$' '^game: pet=CAT_BABY_SICK \(PET_SICK\) min=74 clock=\d\d:\d\d$'
        Test-Checkpoint 'medicine' '^> ok min=74 stufe=1 '
    }

    # 8b. a sleeping pet (nap): an executed cleaning wakes it and shows its result; a refused one does not wake it and shows nothing;
    # a refused feeding wakes it
    Invoke-Step 'a heap lies (a meal, "time warp 80"), the pet tired: "time warp 2" -> CAT_BABY_SLEEPING (nap)' {
        Send-Command 'set hp 100' | Out-Null
        Send-Command 'set hyg 100' | Out-Null
        Send-Command 'set spass 100' | Out-Null
        Send-Command 'set satt 40' | Out-Null
        Send-Command 'act fuettern' | Out-Null
        Send-Command 'time warp 80' | Out-Null
        Send-Command 'set hyg 100' | Out-Null
        Send-Command 'set spass 100' | Out-Null
        Send-Command 'set satt 100' | Out-Null
        Send-Command 'set fit 20' | Out-Null
        Send-Command 'time warp 2' | Out-Null
        Wait-Line '^game: pet=CAT_BABY_SLEEPING \(PET_SLEEPING\) min=\d+ clock=\d\d:\d\d$' $StepTimeoutS | Out-Null
        Test-Checkpoint 'asleep with a heap' '^> ok min=\d+ stufe=1 modus=2 .* haeufchen=1 '
    }
    Invoke-Step 'sleeping: cleaning takes the heap away and wakes the pet (woke=1): CAT_BABY_NORMAL, walk to the Utility room, 5 s from the arrival' {
        Select-MenuItem 2 | Out-Null
        Add-Replay 'act sauber'
        Test-ResultPicture 'game: act=clean_all done woke=1 -> PET_NORMAL' `
            '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=\d+ clock=\d\d:\d\d$' '' 5000 '' 'utility'
        Assert-LineAfter 'cleaning a sleeping pet' $script:ActLine '^game: poo=0 min=\d+$'
        Test-Checkpoint 'cleaned asleep' '^> ok min=\d+ stufe=1 modus=0 .* haeufchen=0 '
    }
    Invoke-Step 'sleeping again (a new nap, no heap): cleaning is refused, nothing is shown, the pet sleeps on (no waking, no cost)' {
        Send-Command 'set hp 100' | Out-Null
        Send-Command 'set hyg 100' | Out-Null
        Send-Command 'set spass 100' | Out-Null
        Send-Command 'set satt 100' | Out-Null
        Send-Command 'set fit 20' | Out-Null
        Send-Command 'time run 20 until schlaf' | Out-Null   # the nap needs a few minutes of rest after the waking
        Wait-Line '^game: pet=CAT_BABY_SLEEPING \(PET_SLEEPING\) min=\d+ clock=\d\d:\d\d$' $StepTimeoutS | Out-Null
        Test-Checkpoint 'asleep without a heap' '^> ok min=\d+ stufe=1 modus=2 .* haeufchen=0 '
        Select-MenuItem 2 | Out-Null
        Add-Replay 'act sauber'
        $refused = Wait-Line (Get-ExactRegex 'game: act=clean_all refused=no_poop symbol=none') $StepTimeoutS
        Start-Sleep -Milliseconds 1500
        Assert-NoLineAfter 'refused cleaning of a sleeping pet' $refused '^ui: result -> RESULT$'
        Assert-NoLineAfter 'refused cleaning of a sleeping pet' $refused '^alive #\d+ screen=RESULT'
        Assert-NoLineAfter 'refused cleaning of a sleeping pet' $refused '^game: pet='
        Test-Checkpoint 'cleaning refused asleep' '^> ok min=\d+ stufe=1 modus=2 .* haeufchen=0 '
    }
    Invoke-Step 'sleeping: feeding a full pet is refused, but it wakes the pet (woke=1): the awake pet shakes its head with the symbol full' {
        Select-MenuItem 1 | Out-Null
        Add-Replay 'act fuettern'
        Test-ResultPicture 'game: act=feed refused=full symbol=full woke=1' '^game: pet=CAT_BABY_REFUSE \(PET_REFUSE\) min=\d+ clock=\d\d:\d\d$' `
            '^game: pet=CAT_BABY_NORMAL \(PET_NORMAL\) min=\d+ clock=\d\d:\d\d$' 2000 '' 'kitchen'
        Test-Checkpoint 'woken by a refusal' '^> ok min=\d+ stufe=1 modus=0 '
    }

    # 9. leave the board at the game clock factor 1; no warnings or errors of the board since the start
    Invoke-Step '"time speed 1": "game: speed=1", "> ok speed=1" (the board runs at factor 1 again)' {
        Send-Board 'time speed 1'
        Wait-Line (Get-ExactRegex 'game: speed=1') $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex '> ok speed=1') $StepTimeoutS | Out-Null
        $script:SpeedChanged = $false
    }
    Invoke-Step 'every press is a look: the "game: look" lines since the hatching equal the presses; none before' {
        Assert-Looks 'end of the test'
        if (-not $script:Dry -and $script:LooksExpected -lt 20) { throw ('only {0} presses counted since the hatching' -f $script:LooksExpected) }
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
