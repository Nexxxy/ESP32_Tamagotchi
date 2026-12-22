# HIL runner: executes usecases (tools/ps/usecase-format.ps1) on the board, only through a monitor object (test-hil-monitor.ps1, or the
# fake of test-hil-fake.ps1). Load by dot-sourcing after those files; test.ps1 -Hil calls Invoke-HilRun. Works with PowerShell 7 and 5.1.
#
# Each usecase starts clean: "wake", "save erase all", "dbgmon reset" (not "reboot": it would write the life again), "boot: ready",
# "game: load none", grade Normal, "alive on". The semantics follow tools/pcsim/script.h; the differences of the board:
#   - "press"/"hold" are virtual buttons (">M", ">L+R 5.2s"). A sleeping board is woken by "wake" first; a press that would have woken it
#     does nothing else (as with a real button). Letting go counts as with a real button too: a "hold" of a single key gives its press
#     when it ends (src/core/input/virtual_buttons.h), a combination gives none.
#   - "expect log ... within" gets 3 s more for the way over the monitor. "expect nolog ... for" never: its window ends in board time
#     (device_ms of the lines) where the one of the simulator ends, so the delay of the queries does not lengthen it. Waiting only queries
#     the monitor; unlike a sent line that does not keep the board awake.
#   - "restart after <time>": the board is left alone (from 20 s on it falls asleep, the time counts from there), then reset; at most 5 min.
#   - "state" is compared character by character with the point of the same name of the simulator report (if comparable).
#   - "shot" is skipped.

$script:HilReserveMs = 3000         # added to "within" and to the wait for an answer of the console
$script:HilReplyMs = 3000           # a console command answers within this time
$script:HilBootMs = 30000           # the first boot lines after a reset (the time sync may block)
$script:HilPollMs = 100             # pause between two queries while waiting (a query takes its own time on top)
$script:HilWakeReplyMs = 700        # "wake": longest wait for its answer (none comes if the whole line was lost to the wake)
$script:HilWakeAfterMs = 18000      # this long without a serial line: send "wake" first (the board sleeps after 20 s)
$script:HilSleepMs = 20000          # idle time of the board until it sleeps (APP_IDLE_TIMEOUT_S)
$script:HilMaxRestartMs = 300000    # longest "restart after" on the board

# ---- failures --------------------------------------------------------------------------------------

function Stop-HilUsecase {
    param([string]$Expected, [string]$Reason)
    throw [pscustomobject]@{ Kind = 'fail'; Expected = $Expected; Reason = $Reason }
}

# The board or the monitor is lost: the whole run ends (exit code 2).
function Stop-HilRun {
    param([string]$Reason)
    throw [pscustomobject]@{ Kind = 'abort'; Expected = ''; Reason = $Reason }
}

# '' if the monitor is reachable and the board of the project is connected, else why not.
function Get-HilBoardProblem {
    param($Ctx)
    $hs = & $Ctx.Mon.Handshake $Ctx.Mon
    if ($null -eq $hs) { return 'kein debugMonitor erreichbar' }
    if ($hs.Board -cne 'own') { return "Board nicht dieses Projekts (board: $($hs.Board))" }
    if ($hs.State -cne 'connected') { return "Port nicht verbunden (state: $($hs.State))" }
    return ''
}

function Assert-HilBoard {
    param($Ctx)
    $problem = Get-HilBoardProblem $Ctx
    if ($problem -ne '') { Stop-HilRun $problem }
}

# A failed call of the monitor: the run ends if the board or the monitor is gone, else only the usecase.
function Stop-HilMonitorError {
    param($Ctx, [string]$What, $ErrorRecord)
    Assert-HilBoard $Ctx
    Stop-HilUsecase $What "Monitor: $($ErrorRecord.Exception.Message)"
}

# ---- lines of the board ----------------------------------------------------------------------------

function Get-HilNow {
    param($Ctx)
    return (& $Ctx.Mon.Now $Ctx.Mon)
}

function Start-HilSleep {
    param($Ctx, [int64]$Ms)
    if ($Ms -gt 0) { & $Ctx.Mon.Sleep $Ctx.Mon ([int]$Ms) }
}

# The pending line a reply belongs to: the newest one sent before it; older ones have lost their answer.
function Get-HilPending {
    param($Ctx, [int64]$LineId)
    for ($i = $Ctx.Pending.Count - 1; $i -ge 0; $i--) {
        if ($Ctx.Pending[$i].Id -lt $LineId) { return $i }
    }
    return -1
}

# Takes the new lines of the board over; then checks them for warnings (if the checks are on).
function Update-HilLines {
    param($Ctx)
    try {
        $records = @(& $Ctx.Mon.Lines $Ctx.Mon $Ctx.Cursor)
    } catch {
        Stop-HilMonitorError $Ctx 'lines' $_
    }
    foreach ($rec in $records) {
        $Ctx.Cursor = $rec.id
        $text = $rec.text.TrimEnd("`r")
        $Ctx.Log.Add(('#{0} {1} {2} {3}' -f $rec.id, $rec.source, $rec.level, $text))
        if ($rec.source -cne 'device') { continue }
        $ms = if ($null -ne $rec.device_ms) { [int64]$rec.device_ms } else { [int64]-1 }
        $line = [pscustomobject]@{ Id = $rec.id; Text = $text; Level = $rec.level; Hidden = $false; Ms = $ms }
        if ($text -cmatch '^power: sleep') { $Ctx.Asleep = $true }
        elseif ($text -cmatch '^power: wake after .*\(timer\)') { }   # a waking timer: it sleeps again, without a new line
        elseif ($text -cmatch '^(power: wake|#NEXLOG BOOT|boot: ready)') { $Ctx.Asleep = $false }
        if ($text -cmatch '^> (ok|err)') {
            $at = Get-HilPending $Ctx $line.Id
            if ($at -ge 0) {
                $sent = $Ctx.Pending[$at]
                $line.Hidden = $sent.Hide
                $sent.Reply = $line
                $Ctx.Pending.RemoveRange(0, $at + 1)
            }
        } elseif ($text -cmatch '^command: (press|hold) ') {
            # the echo of a virtual button: the simulator has none for its keys
            $at = Get-HilPending $Ctx $line.Id
            if ($at -ge 0 -and $Ctx.Pending[$at].Button) { $line.Hidden = $true }
        }
        $Ctx.Lines.Add($line)
    }
    if ($Ctx.Checking) { Test-HilWarnings $Ctx }
}

function Test-HilWarnings {
    param($Ctx)
    while ($Ctx.Scanned -lt $Ctx.Lines.Count) {
        $line = $Ctx.Lines[$Ctx.Scanned]
        $Ctx.Scanned++
        if ($line.Level -ne 'warn' -and $line.Level -ne 'error') { continue }
        $allowed = $false
        foreach ($op in $Ctx.Uc.Ops) {
            if ($op.Kind -ceq 'allow_log' -and $op.Regex.IsMatch($line.Text)) { $allowed = $true }
        }
        if (-not $allowed) { Stop-HilUsecase 'no warning and no error in the log' "$($line.Level.ToLowerInvariant()): $($line.Text)" }
    }
}

# Queries until the condition holds or the deadline has passed (one query is always done after it); returns the last result.
function Wait-HilCondition {
    param($Ctx, [scriptblock]$Condition, [int64]$Deadline)
    $polled = $false
    $final = $false
    while ($true) {
        if (& $Condition) { return $true }
        if ($final) { return $false }
        $now = Get-HilNow $Ctx
        if ($polled -and $now -lt $Deadline) {
            Start-HilSleep $Ctx ([Math]::Min($script:HilPollMs, $Deadline - $now))
            $now = Get-HilNow $Ctx
        }
        if ($now -ge $Deadline) { $final = $true }
        Update-HilLines $Ctx
        $polled = $true
    }
}

# "<field>=<number>" in the line, the number compared with the one of the condition (whereHolds of the simulator).
function Test-HilWhere {
    param([string]$Text, $Op)
    $key = $Op.Field + '='
    $culture = [System.Globalization.CultureInfo]::InvariantCulture
    $wanted = [double]0
    if (-not [double]::TryParse($Op.Number, [System.Globalization.NumberStyles]::Float, $culture, [ref]$wanted)) { return $false }
    $ordinal = [System.StringComparison]::Ordinal
    for ($at = $Text.IndexOf($key, $ordinal); $at -ge 0; $at = $Text.IndexOf($key, $at + 1, $ordinal)) {
        if ($at -gt 0 -and ([string]$Text[$at - 1]) -cmatch '[A-Za-z0-9_]') { continue }
        $m = [regex]::Match($Text.Substring($at + $key.Length), '^-?[0-9]+(\.[0-9]+)?')
        if (-not $m.Success) { continue }
        $end = $at + $key.Length + $m.Length
        if ($end -lt $Text.Length -and ([string]$Text[$end]) -cmatch '[A-Za-z0-9_:]') { continue }
        $value = [double]::Parse($m.Value, $culture)
        $holds = switch ($Op.WhereOp) { '<=' { $value -le $wanted } '>=' { $value -ge $wanted } default { $value -eq $wanted } }
        if ($holds) { return $true }
    }
    return $false
}

# The board time at which the simulator would be now, -1 = not known: the first line after the last input plus the pause of the input,
# moved on by the lines the expects have waited for, "wait" and "for".
function Get-HilBoardNow {
    param($Ctx)
    if ($Ctx.BoardNow -lt 0 -and $Ctx.InputId -ge 0) {
        foreach ($line in $Ctx.Lines) {
            if ($line.Id -gt $Ctx.InputId -and $line.Ms -ge 0) {
                $Ctx.BoardNow = $line.Ms + $Ctx.InputPause
                break
            }
        }
    }
    return $Ctx.BoardNow
}

function Set-HilInput {
    param($Ctx, [int64]$Id, [int64]$PauseMs)
    $Ctx.Mark = $Id
    $Ctx.InputId = $Id
    $Ctx.InputPause = $PauseMs
    $Ctx.BoardNow = [int64]-1
}

# The first visible line since the last input that matches (not after the board time UntilMs, -1 = any), or $null.
function Find-HilLine {
    param($Ctx, $Op, [int64]$UntilMs = -1)
    foreach ($line in $Ctx.Lines) {
        if ($line.Id -le $Ctx.Mark -or $line.Hidden) { continue }
        if ($UntilMs -ge 0 -and $line.Ms -gt $UntilMs) { continue }
        if ($Op.Regex.IsMatch($line.Text) -and ($Op.Field -eq '' -or (Test-HilWhere $line.Text $Op))) { return $line }
    }
    return $null
}

# ---- sending ---------------------------------------------------------------------------------------

function Send-HilLine {
    param($Ctx, [string]$Text, [switch]$Button, [switch]$Hide)
    if ($Text.Contains('"')) { Stop-HilUsecase $Text 'a line with a double quote cannot be sent to the board' }
    $Ctx.Touched = $true   # also a send that failed half way may have reached the board
    try {
        $id = & $Ctx.Mon.Send $Ctx.Mon $Text
    } catch {
        Stop-HilMonitorError $Ctx $Text $_
    }
    $sent = [pscustomobject]@{ Id = [int64]$id; Button = [bool]$Button; Hide = [bool]$Hide; Reply = $null }
    $Ctx.Pending.Add($sent)
    $Ctx.LastSend = Get-HilNow $Ctx
    return $sent
}

# Sends "wake" and goes on as soon as any answer is there, at the latest after HilWakeReplyMs; the answer may be lost or cut.
function Send-HilWake {
    param($Ctx)
    $sent = Send-HilLine $Ctx 'wake' -Hide
    $null = Wait-HilCondition $Ctx { $null -ne $sent.Reply } ((Get-HilNow $Ctx) + $script:HilWakeReplyMs)
    $Ctx.Pending.Clear()
    return $sent
}

# A board that has been left alone sleeps and loses the first characters of a line: "wake" first. Returns the sent line if the board was
# asleep (a press that would have woken it has no other effect), else $null.
function Confirm-HilAwake {
    param($Ctx)
    if (-not $Ctx.Asleep -and (Get-HilNow $Ctx) - $Ctx.LastSend -lt 15000) { return $null }
    Update-HilLines $Ctx
    $wasAsleep = $Ctx.Asleep
    if (-not $wasAsleep -and (Get-HilNow $Ctx) - $Ctx.LastSend -lt $script:HilWakeAfterMs) { return $null }
    $sent = Send-HilWake $Ctx   # the answer may be lost or cut ("> err command ...")
    foreach ($line in $Ctx.Lines) {
        if ($line.Id -gt $sent.Id -and $line.Text -cmatch '^(> (ok wake|err command)|command: (wake|unknown line))') { $line.Hidden = $true }
    }
    $Ctx.Asleep = $false
    if ($wasAsleep) { return $sent }
    return $null
}

# Sends a console line and waits for its answer; returns the answer line.
function Invoke-HilCommand {
    param($Ctx, [string]$Text, [switch]$Hide)
    $sent = Send-HilLine $Ctx $Text -Hide:$Hide
    $deadline = (Get-HilNow $Ctx) + $script:HilReplyMs + $script:HilReserveMs
    if (-not (Wait-HilCondition $Ctx { $null -ne $sent.Reply } $deadline)) {
        Assert-HilBoard $Ctx
        Stop-HilUsecase $Text 'no answer from the console'
    }
    return $sent
}

# "alive on": the answer may be "> err" or lost.
function Enable-HilAlive {
    param($Ctx)
    $sent = Send-HilLine $Ctx 'alive on' -Hide
    $deadline = (Get-HilNow $Ctx) + $script:HilReplyMs + $script:HilReserveMs
    $null = Wait-HilCondition $Ctx { $null -ne $sent.Reply } $deadline
}

# Id of the boot marker after the line id, 0 = none yet.
function Get-HilBootId {
    param($Ctx, [int64]$After)
    for ($i = $Ctx.Lines.Count - 1; $i -ge 0; $i--) {
        $line = $Ctx.Lines[$i]
        if ($line.Id -le $After) { break }
        if ($line.Text -cmatch '#NEXLOG BOOT') { return $line.Id }
    }
    return [int64]0
}

# Resets the board (the power cut: nothing is saved) and waits for "boot: ready"; returns the id of the mark in front of the boot. Lines
# of the old run that still came after the mark are dropped (the simulator ends the part before).
function Reset-HilBoard {
    param($Ctx, [string]$Label)
    Update-HilLines $Ctx
    $Ctx.Checking = $false
    try {
        $mark = & $Ctx.Mon.Mark $Ctx.Mon "hil $($Ctx.Name): $Label"
        $Ctx.Touched = $true
        & $Ctx.Mon.Reset $Ctx.Mon
    } catch {
        Stop-HilMonitorError $Ctx 'reset' $_
    }
    $Ctx.Pending.Clear()
    $Ctx.Asleep = $false
    $Ctx.LastSend = Get-HilNow $Ctx
    # the boot begins with the marker of the logger: a "boot: ready" in front of it belongs to the old run
    $booted = Wait-HilCondition $Ctx {
        $boot = Get-HilBootId $Ctx $mark
        $boot -gt 0 -and @($Ctx.Lines | Where-Object { $_.Id -gt $boot -and $_.Text -cmatch '^boot: ready' }).Count -gt 0
    } ((Get-HilNow $Ctx) + $script:HilBootMs)
    if (-not $booted) {
        Assert-HilBoard $Ctx
        Stop-HilUsecase 'boot: ready' 'start check: line missing after the boot (#NEXLOG BOOT, boot: ready)'
    }
    $boot = Get-HilBootId $Ctx $mark
    $null = $Ctx.Lines.RemoveAll([Predicate[object]] { param($l) $l.Id -gt $mark -and $l.Id -lt $boot })
    $Ctx.Scanned = @($Ctx.Lines | Where-Object { $_.Id -le $mark }).Count
    $Ctx.Checking = $true
    Test-HilWarnings $Ctx
    return [int64]$mark
}

# The clean start of a usecase: no save data, grade Normal, a fresh boot, "alive on".
function Start-HilBoard {
    param($Ctx)
    try {
        $Ctx.Cursor = [int64](& $Ctx.Mon.Mark $Ctx.Mon "hil $($Ctx.Name): start")
    } catch {
        Stop-HilMonitorError $Ctx 'mark' $_
    }
    $Ctx.LastSend = Get-HilNow $Ctx
    $null = Send-HilWake $Ctx
    $erase = Invoke-HilCommand $Ctx 'save erase all' -Hide
    if ($erase.Reply.Text -cnotmatch '^> ok') { Stop-HilUsecase 'save erase all' "start: $($erase.Reply.Text)" }
    $mark = Reset-HilBoard $Ctx 'start reset'
    $null = $Ctx.Lines.RemoveAll([Predicate[object]] { param($l) $l.Id -le $mark })
    $Ctx.Scanned = 0
    Test-HilWarnings $Ctx
    foreach ($wanted in @('game: load none', 'game: level=0 (default)')) {
        if (@($Ctx.Lines | Where-Object { $_.Text.StartsWith($wanted, [System.StringComparison]::Ordinal) }).Count -eq 0) {
            Stop-HilUsecase $wanted 'start check: line missing after the boot'
        }
    }
    Enable-HilAlive $Ctx
}

# ---- instructions ----------------------------------------------------------------------------------

function Invoke-HilOp {
    param($Ctx, $Op)
    $start = Get-HilNow $Ctx
    switch -CaseSensitive ($Op.Kind) {
        { $_ -ceq 'press' -or $_ -ceq 'hold' } {
            $isPress = $Op.Kind -ceq 'press'
            $holdMs = [int64]0
            if (-not $isPress) { $holdMs = $Op.Ms }
            # no answer is awaited: a press to a sleeping board is lost on the way
            $woken = Confirm-HilAwake $Ctx
            if ($null -ne $woken) {
                $pause = if ($isPress) { 300 } else { 500 }
                Set-HilInput $Ctx $woken.Id $pause
                Start-HilSleep $Ctx $pause
                return
            }
            $line = '>' + (ConvertTo-UcKeyText $Op.Keys)
            if (-not $isPress) { $line += ' ' + ($holdMs / 1000.0).ToString('0.###', [System.Globalization.CultureInfo]::InvariantCulture) + 's' }
            $sent = Send-HilLine $Ctx $line -Button -Hide
            # the pauses of the contract: 150 ms down + 300 ms, resp. the hold + 500 ms
            $pause = if ($isPress) { 450 } else { $holdMs + 500 }
            Set-HilInput $Ctx $sent.Id $pause
            Start-HilSleep $Ctx $pause
        }
        { $_ -ceq 'cmd' -or $_ -ceq 'cmd_err' } {
            $null = Confirm-HilAwake $Ctx
            $sent = Send-HilLine $Ctx $Op.Text
            Set-HilInput $Ctx $sent.Id 0
            $deadline = (Get-HilNow $Ctx) + $script:HilReplyMs + $script:HilReserveMs
            if (-not (Wait-HilCondition $Ctx { $null -ne $sent.Reply } $deadline)) {
                Assert-HilBoard $Ctx
                Stop-HilUsecase $Op.Text 'no answer from the console'
            }
            $isError = $sent.Reply.Text.StartsWith('> err', [System.StringComparison]::Ordinal)
            if ($isError -ne ($Op.Kind -ceq 'cmd_err')) {
                $why = if ($isError) { 'the console refused: ' } else { 'the console accepted, > err expected: ' }
                Stop-HilUsecase $Op.Text ($why + $sent.Reply.Text)
            }
        }
        'wait' {
            Start-HilSleep $Ctx $Op.Ms
            if ((Get-HilBoardNow $Ctx) -ge 0) { $Ctx.BoardNow += $Op.Ms }
        }
        'expect_log' {
            $expected = $Op.Text
            if ($Op.Field -ne '') { $expected += " where $($Op.Field) $($Op.WhereOp) $($Op.Number)" }
            if (-not (Wait-HilCondition $Ctx { $null -ne (Find-HilLine $Ctx $Op) } ($start + $Op.Ms + $script:HilReserveMs))) {
                Assert-HilBoard $Ctx
                Stop-HilUsecase $expected 'expected log line did not appear'
            }
            $found = (Find-HilLine $Ctx $Op).Ms
            if ($found -ge 0) { $Ctx.BoardNow = [Math]::Max((Get-HilBoardNow $Ctx), $found) }
        }
        'expect_nolog' {
            $from = if ($Op.Ms -gt 0) { Get-HilBoardNow $Ctx } else { [int64]-1 }
            $until = if ($from -ge 0) { $from + $Op.Ms } else { [int64]-1 }
            if (Wait-HilCondition $Ctx { $null -ne (Find-HilLine $Ctx $Op $until) } ($start + $Op.Ms)) {
                Stop-HilUsecase $Op.Text "a log line matches that must not: $((Find-HilLine $Ctx $Op $until).Text)"
            }
            Assert-HilBoard $Ctx   # no line because there is no board would prove nothing
            if ($until -ge 0) { $Ctx.BoardNow = $until }
        }
        'state' {
            $null = Confirm-HilAwake $Ctx
            $state = ''
            foreach ($command in @('fmt exakt', 'get', 'fmt dez')) {
                $sent = Invoke-HilCommand $Ctx $command -Hide
                if ($sent.Reply.Text.StartsWith('> err', [System.StringComparison]::Ordinal)) {
                    Stop-HilUsecase $Op.Text "state: $($sent.Reply.Text)" }
                if ($command -ceq 'get') { $state = $sent.Reply.Text }
            }
            $Ctx.States.Add([pscustomobject]@{ Name = $Op.Text; Line = $state })
            if ($Ctx.SilStates.ContainsKey($Op.Text)) {
                $sil = $Ctx.SilStates[$Op.Text]
                if ($sil.Comparable -and $sil.Line -cne $state) {
                    Stop-HilUsecase "state $($Op.Text) (SIL): $($sil.Line)" "state differs, board: $state"
                }
            }
        }
        'restart' {
            if ($Op.After) {
                # from the idle time on the board sleeps and saves: the time of "after" counts from that save
                if ($Op.Ms -ge $script:HilSleepMs -and -not $Ctx.Asleep) {
                    $null = Wait-HilCondition $Ctx { $Ctx.Asleep } ((Get-HilNow $Ctx) + $script:HilSleepMs + 10000)
                }
                Start-HilSleep $Ctx $Op.Ms
            }
            Set-HilInput $Ctx (Reset-HilBoard $Ctx 'restart') 0
            Enable-HilAlive $Ctx
        }
        default { }   # usecase, covers, only, step, expect_count, allow_log, shot
    }
}

function Test-HilCounts {
    param($Ctx)
    $counts = @($Ctx.Uc.Ops | Where-Object { $_.Kind -ceq 'expect_count' })
    if ($counts.Count -gt 0) { Start-HilSleep $Ctx 1000 }   # lines on their way
    Update-HilLines $Ctx
    foreach ($op in $counts) {
        $n = @($Ctx.Lines | Where-Object { -not $_.Hidden -and $op.Regex.IsMatch($_.Text) }).Count
        if ($n -ne $op.Count) {
            $Ctx.Current = $op
            Stop-HilUsecase "$($op.Count) x $($op.Text)" "counted $n matching lines"
        }
    }
}

# The state points of the simulator report: name -> { Comparable, Line }.
function Read-HilSilStates {
    param([string]$Report)
    $states = New-Object System.Collections.Hashtable ([System.StringComparer]::Ordinal)
    if ($Report -ne '' -and (Test-Path -LiteralPath $Report)) {
        foreach ($line in [System.IO.File]::ReadAllLines($Report, [System.Text.Encoding]::UTF8)) {
            $p = $line.Split([char]"`t", 4)
            if ($p.Count -eq 4 -and $p[0] -ceq 'state') { $states[$p[1]] = [pscustomobject]@{ Comparable = ($p[2] -ceq '1'); Line = $p[3] } }
        }
    }
    return $states
}

function Write-HilFiles {
    param($Ctx, $Result, [string]$OutDir)
    $utf8 = New-Object System.Text.UTF8Encoding $false
    [System.IO.File]::WriteAllLines((Join-Path $OutDir 'log.txt'), [string[]]$Ctx.Log.ToArray(), $utf8)
    $report = New-Object System.Collections.Generic.List[string]
    $report.Add("title`t$($Ctx.Uc.Title)")
    foreach ($c in $Ctx.Uc.Covers) { $report.Add("covers`t$c") }
    $report.Add("result`t$($Result.Result)")
    if ($Result.Result -ceq 'failed') {
        $fail = "fail`t{0}`t{1}`t{2}`t{3}`t{4}" -f $Result.File, $Result.Line, $Result.Step, $Result.Expected, $Result.Reason
        $report.Add($fail.Replace("`r", ' ').Replace("`n", ' '))
    }
    foreach ($s in $Ctx.States) { $report.Add("state`t$($s.Name)`t1`t$($s.Line)") }
    $report.Add("duration_ms`t$([int64]($Result.Seconds * 1000))")
    [System.IO.File]::WriteAllLines((Join-Path $OutDir 'report.txt'), [string[]]$report.ToArray(), $utf8)
}

# One usecase on the board. Item: { Name; Uc; OutDir; SilReport ('' = none) }. Returns the result; Abort = the run must end.
function Invoke-HilUsecase {
    param($Run, $Item)
    $uc = $Item.Uc
    $ctx = [pscustomobject]@{
        Mon = $Run.Mon; Name = $Item.Name; Uc = $uc; Touched = $false; Cursor = [int64]0; Mark = [int64]0; LastSend = [int64]0
        Asleep = $false; Checking = $false; Scanned = 0; Current = $null; InputId = [int64]-1; InputPause = [int64]0; BoardNow = [int64]-1
        Lines = (New-Object System.Collections.Generic.List[object]); Pending = (New-Object System.Collections.Generic.List[object])
        Log = (New-Object System.Collections.Generic.List[string]); States = (New-Object System.Collections.Generic.List[object])
        SilStates = (Read-HilSilStates $Item.SilReport)
    }
    $result = [pscustomobject]@{ Name = $Item.Name; Result = 'ok'; Abort = $false; Step = ''; File = ''; Line = 0;
        Expected = ''; Reason = ''; Seconds = 0.0; Log = '' }
    $null = New-Item -ItemType Directory -Force -Path $Item.OutDir
    $result.Log = Join-Path $Item.OutDir 'log.txt'
    $started = Get-HilNow $ctx
    $inStart = $false
    try {
        foreach ($op in $uc.Ops) {
            if ($op.Kind -ceq 'restart' -and $op.Ms -gt $script:HilMaxRestartMs) {
                $ctx.Current = $op
                $limit = $script:HilMaxRestartMs / 60000
                Stop-HilUsecase "restart after $([int64]($op.Ms / 1000))s" "am Board hoechstens $limit min (sonst 'only sil')"
            }
        }
        $inStart = $true
        Start-HilBoard $ctx
        $inStart = $false
        foreach ($op in $uc.Ops) {
            $ctx.Current = $op
            Invoke-HilOp $ctx $op
            Test-HilWarnings $ctx
        }
        Test-HilCounts $ctx
    } catch {
        $info = $_.TargetObject
        if ($null -eq $info -or $null -eq $info.PSObject.Properties['Kind']) {
            $where = "$($_.InvocationInfo.ScriptName):$($_.InvocationInfo.ScriptLineNumber)"
            $info = [pscustomobject]@{ Kind = 'fail'; Expected = 'the runner'; Reason = "$($_.Exception.Message) ($where)" }
        }
        $result.Result = 'failed'
        $result.Abort = ($info.Kind -ceq 'abort')
        $result.Expected = $info.Expected
        $result.Reason = $info.Reason
        $op = $ctx.Current
        if ($inStart -or $null -eq $op) {
            $result.Step = '(Start)'
            $result.File = $uc.Ops[0].File
            $result.Line = $uc.Ops[0].Line
        } else {
            $result.File = $op.File
            $result.Line = $op.Line
            $result.Step = if ($op.Step -ge 0) { $uc.Steps[$op.Step] } else { '(before the first step)' }
        }
    } finally {
        if ($ctx.Touched) { $Run.Touched = $true }
    }
    $result.Seconds = ((Get-HilNow $ctx) - $started) / 1000.0
    Write-HilFiles $ctx $result $Item.OutDir
    return $result
}

# Sends a line outside of a usecase and waits for an answer of the board that matches, at most TimeoutMs; true if it came.
function Send-HilPlain {
    param($Mon, [string]$Text, [string]$Pattern, [int]$TimeoutMs)
    $id = & $Mon.Send $Mon $Text
    $deadline = (& $Mon.Now $Mon) + $TimeoutMs
    while ($true) {
        if (@(& $Mon.Lines $Mon $id | Where-Object { $_.source -ceq 'device' -and $_.text -cmatch $Pattern }).Count -gt 0) { return $true }
        if ((& $Mon.Now $Mon) -ge $deadline) { return $false }
        & $Mon.Sleep $Mon $script:HilPollMs
    }
}

# The board stays clean: factor 1, no save data, a fresh boot. Never throws.
function Invoke-HilCleanup {
    param($Run)
    if (-not $Run.Touched) { return }
    $mon = $Run.Mon
    try {
        $problem = Get-HilBoardProblem $Run
        if ($problem -ne '') {
            $hint = "Am Board selbst pruefen: 'time speed 1', 'save erase all', Reset."
            Write-Host "[hil] Aufraeumen nicht moeglich: $problem. $hint" -ForegroundColor Yellow
            return
        }
        $null = & $mon.Mark $mon 'hil: cleanup'
        $null = Send-HilPlain $mon 'wake' '^> (ok|err)' $script:HilWakeReplyMs
        $null = Send-HilPlain $mon 'time speed 1' '^> (ok|err)' $script:HilReplyMs
        $confirmed = Send-HilPlain $mon 'save erase all' '^> ok save erase all' $script:HilReplyMs
        & $mon.Reset $mon
        if ($confirmed) {
            Write-Host "[hil] Board aufgeraeumt ('time speed 1', 'save erase all', Reset)"
        } else {
            Write-Host "[hil] Aufraeumen: 'save erase all' nicht bestaetigt, Spielstand am Board pruefen" -ForegroundColor Yellow
        }
    } catch {
        Write-Host "[hil] Aufraeumen fehlgeschlagen: $($_.Exception.Message)" -ForegroundColor Yellow
    }
}

# Runs the items one after another; OnResult gets every result. Returns the exit code: 0 passed, 1 a usecase failed, 2 monitor or board
# not ready or lost.
function Invoke-HilRun {
    param($Monitor, [object[]]$Items, [scriptblock]$OnResult)
    $run = [pscustomobject]@{ Mon = $Monitor; Touched = $false }
    $hs = & $Monitor.Handshake $Monitor
    if ($null -ne $hs -and $hs.SpecChanged) {
        Write-Host '[hil] Achtung: Version des debugMonitors geaendert (spec_changed). Spec und CLAUDE.md pruefen.' -ForegroundColor Yellow
    }
    $problem = Get-HilBoardProblem $run
    if ($problem -eq '' -and $hs.Breaking) { $problem = 'debugMonitor mit inkompatibler Version (breaking)' }
    if ($problem -ne '') {
        Write-Host "[hil] FEHLER: $problem. Nichts gesendet." -ForegroundColor Red
        return 2
    }
    $code = 0
    try {
        foreach ($item in $Items) {
            $result = Invoke-HilUsecase $run $item
            if ($null -ne $OnResult) { $null = & $OnResult $result }
            if ($result.Abort) {
                Write-Host "[hil] Abbruch: $($result.Reason)" -ForegroundColor Red
                $code = 2
                break
            }
            if ($result.Result -cne 'ok') { $code = 1 }
        }
    } finally {
        Invoke-HilCleanup $run   # also after Ctrl+C
    }
    return $code
}
