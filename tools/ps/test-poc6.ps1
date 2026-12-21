<#
.SYNOPSIS
    PoC 6 test on the device: the save data of the life (restart with "reboot" and by a reset of the board), the off time (real and
    by the console "time off"), a stage change that waits until the room is shown, the hidden difficulty ring (all five entries),
    the grade Easy (six entries in the action menu, no day care) and the reset (cancel and done), all with the three buttons
    (virtual buttons over the serial console), checked against the log of the board and against the PC simulator.

.DESCRIPTION
    Drives the running firmware through the serial commands (">M", ">R", ">L", ">L+R 5.2s", ">M 6.2s" of src/commands.cpp for the buttons,
    "time warp", "time off", "set", "get", "act", "save", "reboot" of the game console of src/core/console) and checks the answers in the
    log, only through the debugMonitor (tools\ps\dbgmon.ps1). The script itself does not open a COM port. It SENDS to the board
    (send, reset, mark): run it yourself, with the debugMonitor running and the board of this project attached (board: own). The
    test takes about 5 minutes (the real off time of step 7 waits -OffWaitS seconds, default 160).

    The save data of a life persist in the flash (namespace "game", key "save"; the level chosen last in the key "level"): the start
    is clean ("save erase", then a reset of the board by dbgmon: the command "reboot" would write the running life again), the end
    leaves the board without save data and with the grade Normal chosen (test-poc4/5 expect that). The first life starts at the
    constants of h/app_config.h (APP_GAME_START_CLOCK 10:00, APP_GAME_SEED 1; both must be fixed values, the simulator replay needs
    them) with the grade the ring chose (Easy: the replay says "start seed=1 stufe=leicht uhr=10:00").

    The game clock stands still (factor 0) from the start of the life, every game minute is by command ("time warp"): the numbers do not
    depend on the real time. After every boot of the board it runs at factor 1 again: the test sends "time speed 0" at once.

    Steps (each prints OK or FEHLER with its duration):
      0  handshake (monitor reachable, board own and connected), mark "test poc6 start"
      1  clean start: "wake", "save erase", reset of the board (dbgmon reset): "game: load none", the egg selection
      2  the ring: on the cat egg nothing; on the owl egg ">L+R 5.2s" opens it on Normal; L and R go round (Easy, Back, Easy, Normal, Hard,
         Ultra, Back: all five entries), M on Back leaves it ("ui: M -> EGG_OWL", no "ui: difficulty"); opened again, M on Easy takes it
         over ("ui: difficulty easy", "game: level=4 chosen")
      3  the owl egg >M: "game: life start ..." and "game: save life start" (written at the start), "info": schwierigkeit=leicht,
         "time speed 0"; hatching; the action menu of Easy has six entries (Play, Feed, Clean, Bath, Medicine, Back; no day care);
         "act abgabe": "keine Betreuung auf Leicht"; checkpoint
      4  "reboot": "game: save reboot", then "game: load ok off=0 ... species=owl level=4 stage=1 min=4", the room (not the egg
         selection); "get" after the restart equals the one before (bit for bit); checkpoint
      5  the real off time: "save now", the display goes off ("game: save sleep"), -OffWaitS s, dbgmon reset (no save by the command):
         "game: load ok off=<n> min (run <n>)" with n from 2 to 3 minutes; checkpoint with the replay "time off <n>m"
      6  "time off 3h" by the console: the event "aus" ("#evt <min> aus dauer=180 ..."), the answer "stop=aus lief=180", the game minute
         and HP stay, satiety, fun and hygiene sank; checkpoint with the same command in the simulator
      7  a stage change waits: the Status view (L), "time warp 1450" over the end of the baby stage: "game: evolution pending stage=2
         shown=1", the picture of the pet stays on the baby (the alive line), no "evolution start"; L back to the room: "game: evolution
         start (evolution) stage=2" once, then the child; checkpoint
      8  a stage change waits through a restart: the Status view, "time warp 1450" three times (the values set to 100 before each) over
         the end of the child stage: "game: evolution pending stage=3 shown=2"; "reboot": "game: load ok ... stage=3", "game: evolution
         pending stage=3 shown=2" (from the save data), the room: "game: evolution start (evolution) stage=3" once; checkpoint
      9  the reset question given up: ">L+R 6.2s" asks ("ui: reset confirm"), ">M" (a press, not held) gives it up ("ui: reset cancelled
         button"), the pet is still there (the alive line in the room)
     10  the reset: ">L+R 6.2s", ">M 6.2s": "ui: M 6s -> EGG_CAT (reset)", "ui: reset done", "game: save erased (reset)", the egg selection;
         the grade stays: the ring opens on Easy; Normal is chosen again ("game: level=0 chosen"); "reboot": "game: load none" (the reset
         erased the life), "game: level=0 (stored)"
     11  no warn/error lines of the board since the start

    Checkpoints: the state of the board ("get", exact numbers) must equal, bit for bit, the answer of "pflege_sim --console" (built with
    bz, schema defaults = the balance of the device) fed with the replay of the life so far: "start seed=<n> stufe=leicht uhr=<hh:mm>",
    the "set", "time warp", "time off" and "act ..." commands, and the "act blick" lines of the presses of the buttons. The restart
    keeps the state (the snapshot of the console), so the replay goes on over the "reboot" without a change.

    Every wait starts after the id of the last consumed line (wait --after), so there are no races. The wait for a pattern fails at
    once if the board logs an error line (--fail-on-error).

    -SimOnly runs the scenario without a board and without the debugMonitor: nothing is sent, no log is read, no wait; every
    checkpoint prints the simulator's answers and checks them for the values the scenario expects (the stages, no day care on
    Easy). Then it runs the PC simulator (tamasim) twice with tools/pcsim/scripts/poc6.txt and poc6_load.txt: a new start of the
    simulator finds the save data of the first (the same save and the same checks of the log as on the device, the 3 hours between
    the two starts are the off time).

    Exit code: 0 = PASS, 1 = FAIL (a step failed), 2 = monitor not reachable or board not own/connected.

.PARAMETER BootTimeoutS
    Seconds to wait for the start lines after a reboot or a reset of the board (the first time sync may block). Default 20.

.PARAMETER StepTimeoutS
    Seconds to wait for the answer to a command. Default 3.

.PARAMETER OffWaitS
    Seconds the board is left alone in step 5 before it is reset (the real off time; the display goes off after 20 s, the stamp of the
    save data is then that of the light sleep). 0 skips the step. Default 160 (the off time is 2 minutes, a window of 2 to 3 is accepted).

.PARAMETER SimExe
    The simulator program of the console. Default: bazel-bin\tools\sim\pflege_sim.exe after ".\bz.ps1 build //tools/sim:pflege_sim" (the
    script builds it when -SimExe is not given).

.PARAMETER SimOnly
    Only the simulator half, see above.

.PARAMETER TraceFile
    Appends one line per command sent to the board ("S <text>") and per awaited log line ("W <regex>") in the order of the scenario.

.EXAMPLE
    .\tools\ps\test-poc6.ps1
.EXAMPLE
    .\tools\ps\test-poc6.ps1 -OffWaitS 0
.EXAMPLE
    .\tools\ps\test-poc6.ps1 -SimOnly
#>
[CmdletBinding()]
param(
    [double]$BootTimeoutS = 20,
    [double]$StepTimeoutS = 3,
    [int]$OffWaitS = 160,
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
$script:Failed = $false
$script:StepCount = 0
$script:BoardTouched = $false   # something was sent to the board (the cleanup must not run before)
$script:SpeedChanged = $false   # a "time speed <n>" was sent and not yet reset to factor 1 (see Reset-BoardSpeed)
$script:SimExePath = ''         # the simulator program (set in the main part)
# The replay of the life for the simulator: the state-changing console commands sent to the board since the "start" (filled by
# Send-Command) and the "act ..." lines of the presses (filled by Send-Key), in the order the board got them.
$script:Replay = New-Object System.Collections.Generic.List[string]
$script:OffMinutes = 2          # the off time of the real wait (read from the log of the board)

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

# Resets the board (dbgmon reset: an RTS pulse, nothing is saved by the firmware: the power cut of a real device). The marker of the history
# line is the cursor, so the waits that follow start after it.
function Reset-Board {
    if ($TraceFile -ne '') { Add-Content -LiteralPath $TraceFile -Value 'S <dbgmon reset>' }
    if ($script:Dry) { return }
    $script:BoardTouched = $true
    $script:Cursor = Add-Mark 'test poc6: dbgmon reset'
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
    if ($Command -match '^(start|set|act)( |$)|^time (warp|run|off)( |$)') { $script:Replay.Add($Command) }
}

# Sends a command and waits for its reply line ("> ok ..." or "> err ..."); returns the text of the reply. The line of the
# reply is $script:LastLine. A reply to an earlier command that is still on its way would be taken for this one: the callers
# wait for the other lines of a command before the next one. The lines that the firmware logs after the reply come after it.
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

# Throws unless a line matching the regex came after the line (not in -SimOnly: no log there).
function Assert-LineAfter {
    param([string]$What, $AfterLine, [string]$Regex)
    if ($script:Dry) { return }
    $found = @(Get-LinesAfter ([int64](Get-Prop $AfterLine 'id')) $Regex)
    if ($found.Count -eq 0) { throw ('{0}: no line /{1}/ after the action' -f $What, $Regex) }
}

# Throws if a line matching the regex came after the line (the board has none).
function Assert-NoLineAfter {
    param([string]$What, $AfterLine, [string]$Regex)
    $found = @(Get-LinesAfter ([int64](Get-Prop $AfterLine 'id')) $Regex)
    if ($found.Count -gt 0) { throw ('{0}: unexpected line "{1}"' -f $What, (Get-LineText $found[0])) }
}

# ---- the buttons ----------------------------------------------------------------------------------

# One virtual press (">M", ">R", ">L"): waits for its "ui:" line (exact text) and returns the line. While a life runs the firmware counts
# every press as a look at the pet before the screen machine sees it: the replay gets "act blick" (NoLook: the egg selection, the ring).
function Send-Key {
    param([string]$Key, [string]$UiLine, [switch]$NoLook)
    Send-Board ('>' + $Key)
    $line = Wait-Line (Get-ExactRegex $UiLine) $StepTimeoutS
    if (-not $NoLook) { Add-Replay 'act blick' }
    return $line
}

# The hold L+R on the owl egg: the ring opens on the grade that is valid now (Grade: the entry "DIFF_<GRADE>" of its first line).
function Open-Ring {
    param([string]$Grade)
    Send-Board '>L+R 5.2s'
    return (Wait-Line (Get-ExactRegex ('ui: L+R 5s -> DIFF_' + $Grade)) 12)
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
# simulator's "get". Returns the "get" of the board ('' with -SimOnly).
function Test-Checkpoint {
    param([string]$Name, [string]$GetRegex = '')
    $sim = Get-SimStateAfter $script:SimExePath @($script:Replay)
    Write-Host ('          checkpoint {0} ({1} replay lines): {2}' -f $Name, $script:Replay.Count, ($sim -replace ' (hp|satt|fit|spass|hyg)=\S+', ''))
    if ($GetRegex -ne '') { Assert-Match ('checkpoint {0}: "get" of the simulator' -f $Name) $sim $GetRegex }
    if ($script:Dry) { return '' }
    $board = Get-BoardState
    if ($board -cne $sim) {
        throw ("checkpoint {0}: the board differs from the simulator after {1} replay lines:`n          board: {2}`n          sim:   {3}" -f
            $Name, $script:Replay.Count, $board, $sim)
    }
    return $board
}

# The three buttons of the hatching: the pet of the species hatches ("game: pet=<S>_EGG_HATCH ... min=3"), about 2.1 s later (the animation
# is done: visu::petImageDone()) the baby stands there. Clock "hh:mm" of the game minute 3.
function Test-Hatching {
    param([string]$Species, [string]$Clock)
    Wait-Line ('^game: pet={0}_EGG_HATCH \(PET_EGG_HATCH\) min=3 clock={1}$' -f $Species, $Clock) $StepTimeoutS | Out-Null
    Wait-Line ('^game: pet={0}_BABY_NORMAL \(PET_NORMAL\) min=3 clock={1}$' -f $Species, $Clock) 4 | Out-Null
}

# "time speed 0" at once after a boot (it runs at factor 1 then): the game minute timer is 60 s away.
function Stop-GameClock {
    Send-Board 'time speed 0'
    Wait-Line (Get-ExactRegex 'game: speed=0') $StepTimeoutS | Out-Null
    Wait-Line (Get-ExactRegex '> ok speed=0') $StepTimeoutS | Out-Null
}

# The lines of the start with a life from the save data, after the board was restarted (by "reboot" or by a reset of the board):
# the level read, "game: load ok off=<n> min (run <n>) ..." (the line is returned), the picture, the room. Rest: regex of the end of the
# load line after "species=owl level=4 ".
function Wait-LoadOk {
    param([string]$Rest, [string]$Off = '\d+')
    Wait-Line (Get-ExactRegex 'game: level=4 (stored)') $BootTimeoutS | Out-Null
    $load = Wait-Line ('^game: load ok off=' + $Off + ' min \(run ' + $Off + '\) species=owl level=4 ' + $Rest + '$') $StepTimeoutS
    Wait-Line '^game: resume pet=OWL_\w+ \(PET_\w+\) speed=1$' $StepTimeoutS | Out-Null
    Wait-Line '^game: PoC \d+ started, screen=ROOM idle=\d+ s speed=1 start=\S+ seed=\S+$' $StepTimeoutS | Out-Null
    return $load
}

# The values of a "get" in decimal format: { hp, satt, spass, hyg, min } from the text of a reply ("> ok ... hp=80 satt=51.2 ...").
function Get-Values {
    param([string]$Reply)
    $v = @{}
    foreach ($name in @('min', 'hp', 'satt', 'spass', 'hyg')) {
        $m = [regex]::Match($Reply, (' {0}=(-?[\d.]+)' -f $name))
        if (-not $m.Success) { throw ('no {0}= in "{1}"' -f $name, $Reply) }
        $v[$name] = [double]::Parse($m.Groups[1].Value, [System.Globalization.CultureInfo]::InvariantCulture)
    }
    return $v
}

# Satiety, fun, hygiene and fitness to 100 (a warp over a long time would starve the pet); the replay gets the same commands.
function Set-Full {
    foreach ($name in @('satt', 'spass', 'hyg', 'fit')) { Send-Command ('set {0} 100' -f $name) | Out-Null }
}

# ---- main ----------------------------------------------------------------------------------------

$swAll = [System.Diagnostics.Stopwatch]::StartNew()
Push-Location -LiteralPath $repoRoot
try {
    if ($script:Dry) {
        Write-Host 'PoC 6 test, simulator half only (no board, nothing is sent)' -ForegroundColor Cyan
    } else {
        Write-Host 'PoC 6 test: save data, off time, the stage change that waits, ring, Easy and reset on the device, comparison with the simulator' -ForegroundColor Cyan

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

    $script:StartId = Add-Mark 'test poc6 start'
    $script:Cursor = $script:StartId

    # 1. clean start: no save data, the egg selection
    Invoke-Step 'start: "save erase", reset of the board: "game: load none", the egg selection EGG_CAT' {
        Send-Board 'wake'
        Wait-Line '^(> ok wake|power: wake after \d+\.\d s \(uart\))$' 5 | Out-Null
        if (-not $script:Dry) { Start-Sleep -Milliseconds 500 }
        Send-Board 'save erase'
        Wait-Line '^> ok save erase$' $StepTimeoutS | Out-Null
        Reset-Board
        Wait-Line '^game: load none$' $BootTimeoutS | Out-Null
        Wait-Line '^game: PoC \d+ started, screen=EGG_CAT idle=\d+ s speed=1 start=\S+ seed=\S+$' $BootTimeoutS | Out-Null
        $script:SpeedChanged = $false   # the board runs at factor 1 after the reset
    }

    # 2. the ring
    Invoke-Step 'the ring: nothing on the cat egg; on the owl egg it opens on Normal; all five entries; Back leaves the grade; Easy is taken over' {
        Send-Board '>L+R 5.2s'
        $nothing = Wait-Line (Get-ExactRegex 'ui: L+R 5s ignored in EGG_CAT') 12
        Assert-NoLineAfter 'the ring on the cat egg' $nothing '^ui: .* -> DIFF_'
        Send-Key 'R' 'ui: R -> EGG_DOG' -NoLook | Out-Null
        Send-Key 'R' 'ui: R -> EGG_OWL' -NoLook | Out-Null
        $opened = Open-Ring 'NORMAL'
        Send-Key 'L' 'ui: L -> DIFF_EASY' -NoLook | Out-Null
        Send-Key 'L' 'ui: L -> DIFF_BACK' -NoLook | Out-Null
        Send-Key 'R' 'ui: R -> DIFF_EASY' -NoLook | Out-Null
        Send-Key 'R' 'ui: R -> DIFF_NORMAL' -NoLook | Out-Null
        Send-Key 'R' 'ui: R -> DIFF_HARD' -NoLook | Out-Null
        Send-Key 'R' 'ui: R -> DIFF_ULTRA' -NoLook | Out-Null
        Send-Key 'R' 'ui: R -> DIFF_BACK' -NoLook | Out-Null
        $back = Send-Key 'M' 'ui: M -> EGG_OWL' -NoLook
        Start-Sleep -Milliseconds 400
        Assert-NoLineAfter 'Back leaves the grade' $opened '^(ui: difficulty |game: level=\d+ chosen)'
        # opened again (still on Normal): L to Easy, M takes it over
        Open-Ring 'NORMAL' | Out-Null
        Send-Key 'L' 'ui: L -> DIFF_EASY' -NoLook | Out-Null
        Send-Key 'M' 'ui: M -> EGG_OWL' -NoLook | Out-Null
        Wait-Line (Get-ExactRegex 'ui: difficulty easy') $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex 'game: level=4 chosen') $StepTimeoutS | Out-Null
    }

    # 3. the life on Easy
    Invoke-Step 'the owl on Easy: "game: life start", "game: save life start", "time speed 0"; hatching; six menu entries, no day care; "act abgabe" refused' {
        Send-Board '>M'
        Wait-Line (Get-ExactRegex 'ui: M -> ROOM pet=OWL_EGG') $StepTimeoutS | Out-Null
        $life = Wait-Line '^game: life start species=owl seed=\S+ clock=\S+ speed=\d+$' $StepTimeoutS
        $m = [regex]::Match((Get-LineText $life), 'seed=(\S+) clock=(\S+) speed=')
        if (-not $script:Dry) {
            if ($m.Groups[1].Value -notmatch '^\d+$' -or $m.Groups[2].Value -notmatch '^\d\d:\d\d$') {
                throw ('the replay needs a fixed seed and start time (APP_GAME_SEED, APP_GAME_START_CLOCK): {0}' -f (Get-LineText $life))
            }
            Add-LifeCommand ('start seed={0} stufe=leicht uhr={1}' -f $m.Groups[1].Value, $m.Groups[2].Value)
        } else {
            Add-LifeCommand 'start seed=1 stufe=leicht uhr=10:00'
        }
        Wait-Line '^game: save life start min=-1 stamp=\d+$' $StepTimeoutS | Out-Null
        Stop-GameClock
        Assert-Match '"info"' (Send-Command 'info') 'schwierigkeit=leicht '
        Send-Command 'time warp 4' | Out-Null
        Test-Hatching 'OWL' '10:03'
        Send-Command 'time warp 1' | Out-Null
        # the action menu: M opens it on Play; R: Feed, Clean, Bath, Medicine, Back, Play again (six entries); L back to Back; M closes it
        $first = Send-Key 'M' 'ui: M -> MENU_PLAY'
        foreach ($item in @('FEED', 'CLEAN', 'BATH', 'MEDICINE', 'BACK', 'PLAY')) { Send-Key 'R' ('ui: R -> MENU_' + $item) | Out-Null }
        Send-Key 'L' 'ui: L -> MENU_BACK' | Out-Null
        Send-Key 'M' 'ui: M -> ROOM' | Out-Null
        Assert-NoLineAfter 'the menu of Easy' $first '^(ui: .* MENU_DAYCARE|game: act=)'
        Assert-Match '"act abgabe" on Easy' (Send-Command 'act abgabe') '^> err act: abgabe: keine Betreuung auf Leicht$'
        Test-Checkpoint 'Easy' '^> ok min=4 stufe=1 modus=0 ' | Out-Null
    }

    # 4. the restart: the life goes on where it was
    Invoke-Step '"reboot": "game: save reboot", "game: load ok off=0 ... min=4", the room; "time speed 0"; "get" equals the one before (bit for bit)' {
        $before = Get-BoardState
        Send-Board 'reboot'
        Wait-Line '^game: save reboot min=4 stamp=\d+$' $StepTimeoutS | Out-Null
        Wait-Line '^> ok reboot$' $StepTimeoutS | Out-Null
        Wait-LoadOk 'stage=1 min=4 clock=10:04' '0' | Out-Null
        $script:SpeedChanged = $false   # the board runs at factor 1 after the restart
        Stop-GameClock
        $after = Test-Checkpoint 'after the reboot' '^> ok min=4 stufe=1 modus=0 '
        if (-not $script:Dry -and $after -cne $before) {
            throw ("the state after the restart differs:`n          before: {0}`n          after:  {1}" -f $before, $after)
        }
    }

    # 5. the off time, real
    if ($OffWaitS -gt 0) {
        Invoke-Step ('the real off time: "save now", {0} s alone (the display goes off: "game: save sleep"), reset of the board: "game: load ok off=2..3"' -f $OffWaitS) {
            Send-Board 'save now'
            $saved = Wait-Line '^game: save command save min=4 stamp=\d+$' $StepTimeoutS
            Wait-Line '^> ok save now$' $StepTimeoutS | Out-Null
            if (-not $script:Dry) {
                Write-Host ('          the board is left alone for {0} s ...' -f $OffWaitS)
                Start-Sleep -Seconds $OffWaitS
            }
            Assert-LineAfter 'the save before the light sleep' $saved '^game: save sleep min=4 '
            Reset-Board
            $load = Wait-LoadOk 'stage=1 min=4 clock=\S+'
            if (-not $script:Dry) {
                $m = [regex]::Match((Get-LineText $load), 'off=(\d+) min \(run (\d+)\)')
                $off = [int]$m.Groups[1].Value
                if ($off -lt 2 -or $off -gt 3 -or [int]$m.Groups[2].Value -ne $off) { throw ('off time {0} min (run {1}), expected 2 or 3' -f $off, $m.Groups[2].Value) }
                $script:OffMinutes = $off
            }
            $script:SpeedChanged = $false
            Stop-GameClock
            Add-LifeCommand ('time off {0}m' -f $script:OffMinutes)
            Test-Checkpoint 'real off time' '^> ok min=4 stufe=1 modus=\d ' | Out-Null
        }
    }

    # 6. the off time by the console
    Invoke-Step '"time off 3h": the event "aus", "stop=aus lief=180", the game minute and HP stay, satiety, fun and hygiene sank' {
        Send-Command 'set hp 80' | Out-Null
        Send-Command 'set satt 100' | Out-Null
        Send-Command 'set spass 100' | Out-Null
        Send-Command 'set hyg 100' | Out-Null
        $get = Send-Command 'get'
        $before = if ($script:Dry) { $null } else { Get-Values $get }
        Send-Board 'time off 3h'
        Wait-Line '^#evt \d+ aus dauer=180 haeufchen=\d+ wach=[01] betreuung_ende=[01]$' $StepTimeoutS | Out-Null
        $reply = Wait-Line '^> ok stop=aus lief=180 min=\d+ stufe=1 ' $StepTimeoutS
        Add-LifeCommand 'time off 3h'
        if (-not $script:Dry) {
            $after = Get-Values (Get-LineText $reply)
            if ($after['min'] -ne $before['min']) { throw ('the game minute moved: {0} -> {1}' -f $before['min'], $after['min']) }
            if ($after['hp'] -ne $before['hp']) { throw ('HP changed: {0} -> {1}' -f $before['hp'], $after['hp']) }
            foreach ($name in @('satt', 'spass', 'hyg')) {
                if (-not ($after[$name] -lt $before[$name])) { throw ('{0} did not sink: {1} -> {2}' -f $name, $before[$name], $after[$name]) }
            }
        }
        Test-Checkpoint 'time off 3h' '^> ok min=4 stufe=1 modus=\d ' | Out-Null
    }

    # 7. a stage change waits for the room
    Invoke-Step 'the Status view, "time warp 1450": "evolution pending stage=2 shown=1", the picture stays on the baby; L to the room: "evolution start" once' {
        $status = Send-Key 'L' 'ui: L -> STATUS'
        Set-Full
        $reply = Send-Command 'time warp 1450'
        Assert-Match '"time warp 1450"' $reply '^> ok stop=ziel lief=1450 min=1454 stufe=2 '
        Wait-Line (Get-ExactRegex 'game: evolution pending stage=2 shown=1') $StepTimeoutS | Out-Null
        Wait-Line '^alive #\d+ screen=STATUS pet=OWL_BABY_\w+ min=1454 ' 3 | Out-Null   # the baby still shows
        Assert-NoLineAfter 'the change waits in the Status view' $status '^game: evolution start '
        Send-Key 'L' 'ui: L -> ROOM' | Out-Null
        Wait-Line (Get-ExactRegex 'game: evolution start (evolution) stage=2') $StepTimeoutS | Out-Null
        Wait-Line '^game: pet=OWL_CHILD_EVOLUTION \(PET_EVOLUTION\) min=1454 clock=\S+$' $StepTimeoutS | Out-Null
        Wait-Line '^game: pet=OWL_CHILD_(?!EVOLUTION)\w+ \(PET_\w+\) min=1454 clock=\S+$' 6 | Out-Null
        Test-Checkpoint 'evolved' '^> ok min=1454 stufe=2 ' | Out-Null
    }

    # 8. a stage change waits through a restart
    Invoke-Step 'the Status view, three times "time warp 1450": "evolution pending stage=3 shown=2"; "reboot": the save data keep it; the room releases it once' {
        $status = Send-Key 'L' 'ui: L -> STATUS'
        for ($i = 1; $i -le 3; $i++) {
            Set-Full
            Send-Command 'time warp 1450' | Out-Null
        }
        Wait-Line (Get-ExactRegex 'game: evolution pending stage=3 shown=2') $StepTimeoutS | Out-Null
        Wait-Line '^alive #\d+ screen=STATUS pet=OWL_CHILD_\w+ min=5804 ' 3 | Out-Null
        $before = Get-BoardState
        Send-Board 'reboot'
        Wait-Line '^game: save reboot min=5804 stamp=\d+$' $StepTimeoutS | Out-Null
        Wait-Line '^> ok reboot$' $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex 'game: level=4 (stored)') $BootTimeoutS | Out-Null
        Wait-Line '^game: load ok off=0 min \(run 0\) species=owl level=4 stage=3 min=5804 clock=\S+$' $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex 'game: evolution pending stage=3 shown=2') $StepTimeoutS | Out-Null
        Wait-Line '^game: resume pet=OWL_CHILD_\w+ \(PET_\w+\) speed=1$' $StepTimeoutS | Out-Null
        Wait-Line '^game: PoC \d+ started, screen=ROOM idle=\d+ s speed=1 start=\S+ seed=\S+$' $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex 'game: evolution start (evolution) stage=3') 4 | Out-Null
        Wait-Line '^game: pet=OWL_\w+_EVOLUTION \(PET_EVOLUTION\) min=5804 clock=\S+$' $StepTimeoutS | Out-Null
        $script:SpeedChanged = $false
        Stop-GameClock
        $after = Test-Checkpoint 'evolved after the restart' '^> ok min=5804 stufe=3 '
        if (-not $script:Dry -and $after -cne $before) { throw ("the state after the restart differs:`n          before: {0}`n          after:  {1}" -f $before, $after) }
    }

    # 9. the reset question given up
    Invoke-Step 'the reset question: ">L+R 6.2s" asks ("ui: reset confirm"), ">M" gives it up ("ui: reset cancelled button"), the pet is still there' {
        Send-Board '>L+R 6.2s'
        $asked = Wait-Line (Get-ExactRegex 'ui: reset confirm') 14
        Start-Sleep -Milliseconds 800   # the virtual hold lasts 0.2 s longer: a press right after it would still belong to the grip
        Send-Board '>M'
        Wait-Line (Get-ExactRegex 'ui: reset cancelled button') $StepTimeoutS | Out-Null
        Wait-Line '^alive #\d+ screen=ROOM pet=OWL_\w+ min=5804 ' 3 | Out-Null
        Assert-NoLineAfter 'the question given up' $asked '^(ui: reset done|game: save erased)'
    }

    # 10. the reset: life and save data gone, the grade stays
    Invoke-Step 'the reset: ">L+R 6.2s", ">M 6.2s": "ui: reset done", "game: save erased (reset)", the egg selection; the grade stays: the ring opens on Easy' {
        Send-Board '>L+R 6.2s'
        Wait-Line (Get-ExactRegex 'ui: reset confirm') 14 | Out-Null
        Start-Sleep -Milliseconds 800   # the virtual hold lasts 0.2 s longer
        Send-Board '>M 6.2s'
        Wait-Line (Get-ExactRegex 'ui: M 6s -> EGG_CAT (reset)') 14 | Out-Null
        Wait-Line (Get-ExactRegex 'ui: reset done') $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex 'game: save erased (reset)') $StepTimeoutS | Out-Null
        Wait-Line '^alive #\d+ screen=EGG_CAT pet=- ' 3 | Out-Null
        Start-Sleep -Milliseconds 500
        Send-Key 'L' 'ui: L -> EGG_OWL' -NoLook | Out-Null
        Open-Ring 'EASY' | Out-Null
        Send-Key 'R' 'ui: R -> DIFF_NORMAL' -NoLook | Out-Null
        Send-Key 'M' 'ui: M -> EGG_OWL' -NoLook | Out-Null
        Wait-Line (Get-ExactRegex 'ui: difficulty normal') $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex 'game: level=0 chosen') $StepTimeoutS | Out-Null
        # the reset erased the life: a restart finds no save data (and keeps the grade, Normal now)
        Send-Board 'reboot'
        Wait-Line '^> ok reboot$' $StepTimeoutS | Out-Null
        Wait-Line (Get-ExactRegex 'game: level=0 (stored)') $BootTimeoutS | Out-Null
        Wait-Line '^game: load none$' $StepTimeoutS | Out-Null
        Wait-Line '^game: PoC \d+ started, screen=EGG_CAT ' $StepTimeoutS | Out-Null
        $script:SpeedChanged = $false   # the board runs at factor 1 after the restart
    }

    # 11. no warnings or errors of the board since the start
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

    # -SimOnly: the PC simulator (tamasim) starts twice with the same save file: the second start finds the life of the first
    if ($script:Dry) {
        Invoke-Step 'tamasim: poc6.txt (the life, Easy, a stage change that waits), then poc6_load.txt 3 hours later (the load, the off time, the change released)' {
            $prev = $ErrorActionPreference
            $ErrorActionPreference = 'Continue'
            try {
                $global:LASTEXITCODE = 0
                $null = @(& (Join-Path $repoRoot 'bz.ps1') build //tools/pcsim:tamasim 2>&1)
                if ($global:LASTEXITCODE -ne 0) { throw 'building tamasim failed' }
                $exe = Join-Path $repoRoot 'bazel-bin\tools\pcsim\tamasim.exe'
                $saveFile = '_build/pcsim/test-poc6.save'
                Remove-Item -LiteralPath (Join-Path $repoRoot $saveFile) -ErrorAction SilentlyContinue
                foreach ($part in @(@('2026-03-02 09:00:00', 'poc6.txt'), @('2026-03-02 12:00:00', 'poc6_load.txt'))) {
                    $global:LASTEXITCODE = 0
                    $log = @(& $exe --headless --utc $part[0] --save $saveFile --script ('tools/pcsim/scripts/' + $part[1]) 2>&1)
                    if ($global:LASTEXITCODE -ne 0) {
                        throw ("tamasim {0} failed (exit {1}):`n{2}" -f $part[1], $global:LASTEXITCODE, (($log | Select-Object -Last 12) -join "`n"))
                    }
                }
            } finally {
                $ErrorActionPreference = $prev
            }
        }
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
