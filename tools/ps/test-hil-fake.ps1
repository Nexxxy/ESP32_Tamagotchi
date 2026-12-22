# A fake monitor for tests of the HIL runner without a board (test-hil-selftest.ps1): the same script blocks as New-DbgmonMonitor
# (test-hil-monitor.ps1) over a simulated list of lines and a virtual clock, so waiting costs no time.
#
# Rules: command -> items the board logs for it. An item is a text, or a hashtable { text; level (default info); after (ms, default 0);
# board (the new "board" of the handshake from then on) }. A command without a "> ..." item gets "> ok <command>" appended; a virtual
# button gets its "command: ..." echo and "> ok" in front. The key "boot" (and "boot#2" for the second reset, ...) holds the boot lines.
# The board falls asleep 20 s after the last line it got; the first line that wakes it is lost (answered "> err command ...").

$script:FakeBootLines = @('game: level=0 (default)', 'game: load none', 'boot: ready in 500 ms')

function Add-FakeLine {
    param($Mon, [string]$Text, [string]$Level = 'info', [string]$Source = 'device', [int64]$DeviceMs = -1)
    $Mon.NextId++
    if ($DeviceMs -lt 0) { $DeviceMs = $Mon.Clock }
    $Mon.Records.Add([pscustomobject]@{ id = [int64]$Mon.NextId; level = $Level; text = $Text; source = $Source; device_ms = $DeviceMs })
    return [int64]$Mon.NextId
}

function Add-FakeItem {
    param($Mon, $Item, [string]$Source = 'device')
    if ($Item -is [string]) { $Item = @{ text = $Item } }
    $Mon.Queue.Add([pscustomobject]@{
            Due = $Mon.Clock + $(if ($Item.ContainsKey('after')) { $Item.after } else { 0 })
            Text = $(if ($Item.ContainsKey('text')) { $Item.text } else { '' })
            Level = $(if ($Item.ContainsKey('level')) { $Item.level } else { 'info' })
            Board = $(if ($Item.ContainsKey('board')) { $Item.board } else { '' })
        })
}

# Releases what is due and the sleep of the idle board.
function Update-FakeClock {
    param($Mon)
    for ($i = 0; $i -lt $Mon.Queue.Count; $i++) {
        $q = $Mon.Queue[$i]
        if ($q.Due -gt $Mon.Clock) { continue }
        $Mon.Queue.RemoveAt($i)
        $i--
        if ($q.Board -ne '') { $Mon.Board = $q.Board }
        if ($q.Text -ne '') { $null = Add-FakeLine $Mon $q.Text $q.Level 'device' $q.Due }
    }
    if (-not $Mon.Asleep -and $Mon.Clock - $Mon.Activity -ge 20000) {
        $Mon.Asleep = $true
        $null = Add-FakeLine $Mon 'game: save sleep min=3 stamp=1'
        $null = Add-FakeLine $Mon 'power: sleep (idle 20 s)'
    }
}

function New-FakeMonitor {
    param([hashtable]$Rules = @{}, [string]$Board = 'own', [string]$State = 'connected')
    return [pscustomobject]@{
        Rules = $Rules; Board = $Board; State = $State; Clock = [int64]0; NextId = [int64]100; Activity = [int64]0; Asleep = $false
        Boots = 0; Records = (New-Object System.Collections.Generic.List[object]); Queue = (New-Object System.Collections.Generic.List[object])
        Sent = (New-Object System.Collections.Generic.List[string]); SentAt = (New-Object System.Collections.Generic.List[int64])
        Handshake = {
            param($m)
            Update-FakeClock $m
            return [pscustomobject]@{ Board = $m.Board; State = $m.State; SpecChanged = $false; Breaking = $false }
        }
        Mark      = { param($m, $text) return (Add-FakeLine $m $text 'info' 'host') }
        Send      = {
            param($m, $text)
            Update-FakeClock $m
            if ($m.Board -ne 'own') { throw "port_not_connected (board: $($m.Board))" }
            $id = Add-FakeLine $m $text 'info' 'host'
            $m.Sent.Add($text)
            $m.SentAt.Add($m.Clock)
            $m.Activity = $m.Clock
            if ($m.Asleep) {
                $m.Asleep = $false
                $null = Add-FakeLine $m 'power: wake after 30.0 s (uart)'
                $null = Add-FakeLine $m '> err command unbekannt (2 Zeichen)'
                return $id
            }
            $items = @()
            if ($m.Rules.ContainsKey($text)) { $items = @($m.Rules[$text]) }
            if ($text.StartsWith('>')) {
                $keys = ($text.Substring(1) -split ' ')[0]
                Add-FakeItem $m $(if ($text.Contains(' ')) { "command: hold $keys" } else { "command: press $keys" })
                Add-FakeItem $m '> ok'
            }
            foreach ($item in $items) { Add-FakeItem $m $item }
            $hasReply = @($items | Where-Object { $t = if ($_ -is [string]) { $_ } else { $_.text }; "$t".StartsWith('> ') }).Count -gt 0
            if (-not $hasReply -and -not $text.StartsWith('>')) { Add-FakeItem $m "> ok $text" }
            Update-FakeClock $m
            return $id
        }
        Reset     = {
            param($m)
            $m.Boots++
            $m.Queue.Clear()
            $m.Asleep = $false
            $m.Activity = $m.Clock
            $m.Sent.Add('<reset>')
            $m.SentAt.Add($m.Clock)
            if ($m.Rules.ContainsKey('straggler')) { foreach ($item in @($m.Rules['straggler'])) { $null = Add-FakeLine $m $item } }
            $null = Add-FakeLine $m 'rst:0x1 (POWERON_RESET)' ''
            $null = Add-FakeLine $m '#NEXLOG BOOT reason=poweron' ''
            $key = "boot#$($m.Boots)"
            $lines = $script:FakeBootLines
            if ($m.Rules.ContainsKey($key)) { $lines = $m.Rules[$key] } elseif ($m.Rules.ContainsKey('boot')) { $lines = $m.Rules['boot'] }
            foreach ($item in @($lines)) {
                if ($item -is [string]) { $item = @{ text = $item; after = 500 } }
                Add-FakeItem $m $item
            }
        }
        Lines     = {
            param($m, $afterId)
            Update-FakeClock $m
            if ($m.State -ne 'connected') { throw 'port_not_connected' }
            $m.Clock += 200   # what a query of dbgmon costs
            foreach ($rec in $m.Records) { if ($rec.id -gt $afterId) { $rec } }
        }
        Now       = { param($m) return $m.Clock }
        Sleep     = {
            param($m, $ms)
            # in steps: the board may fall asleep while the runner waits
            $until = $m.Clock + $ms
            while ($m.Clock -lt $until) {
                $m.Clock = [Math]::Min($until, $m.Clock + 1000)
                Update-FakeClock $m
            }
        }
    }
}
