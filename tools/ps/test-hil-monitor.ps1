# The monitor of the HIL runner over tools/ps/dbgmon.ps1 (the only way to the board). Load by dot-sourcing.
# A monitor is an object with the script blocks below; test-hil-fake.ps1 offers the same set for tests without a board.
#   Handshake($m)      -> { Board, State, SpecChanged, Breaking } or $null (no monitor)
#   Mark($m, text)     -> line id
#   Send($m, text)     -> line id of the sent line; throws if not sent
#   Reset($m)          resets the board (nothing is saved by the firmware); throws
#   Lines($m, afterId) -> records { id, level, text, source, device_ms (board time or $null) } with id > afterId, oldest first; throws
#   Now($m)            -> milliseconds
#   Sleep($m, ms)

$script:HilDbgmonKnownVersion = '0.6.4'   # the version of the debugMonitor the runner was written against (handshake --known)
$script:HilDbgmon = Join-Path $PSScriptRoot 'dbgmon.ps1'
$script:HilMaxLines = 10000               # the most "lines" returns; fewer arrive between two polls by far

# Runs dbgmon.ps1; returns Code, Out (stdout lines) and Err (stderr lines).
function Invoke-HilDbg {
    param([string[]]$DbgArgs)
    $prev = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $global:LASTEXITCODE = 0
        $all = @(& $script:HilDbgmon @DbgArgs 2>&1)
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

# dbgmon call that must succeed; returns the stdout lines.
function Invoke-HilDbgChecked {
    param([string[]]$DbgArgs)
    $r = Invoke-HilDbg $DbgArgs
    if ($r.Code -ne 0) {
        $msg = (($r.Err + $r.Out) -join ' ').Trim()
        throw ('dbgmon {0}: exit {1}: {2}' -f $DbgArgs[0], $r.Code, $msg)
    }
    return $r.Out
}

# The objects of the JSON lines of dbgmon (ASCII: non-ASCII characters come as escapes).
function ConvertFrom-HilJson {
    param([string[]]$Lines)
    $json = @($Lines | Where-Object { $_ -ne $null -and $_.TrimStart().StartsWith('{') })
    if ($json.Count -eq 0) { return }
    $parsed = ConvertFrom-Json -InputObject ('[' + ($json -join ',') + ']')
    foreach ($o in $parsed) { $o }
}

# Property of a parsed JSON object or $null (StrictMode safe).
function Get-HilProp {
    param($Object, [string]$Name)
    if ($null -eq $Object) { return $null }
    $p = $Object.PSObject.Properties[$Name]
    if ($null -eq $p) { return $null }
    return $p.Value
}

# Line id of the answer of "send" / "mark".
function Get-HilSentId {
    param([string[]]$Out)
    $o = @(ConvertFrom-HilJson $Out)
    if ($o.Count -eq 0) { throw 'dbgmon: no JSON answer' }
    $line = Get-HilProp $o[0] 'line'
    if ($null -eq $line) { $line = $o[0] }
    $id = Get-HilProp $line 'id'
    if ($null -eq $id) { throw 'dbgmon: answer without line id' }
    return [int64]$id
}

function New-DbgmonMonitor {
    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    return [pscustomobject]@{
        Watch     = $watch
        Handshake = {
            param($m)
            $r = Invoke-HilDbg @('handshake', '--known', $script:HilDbgmonKnownVersion, '--json')
            if ($r.Code -ne 0) { return $null }
            $o = @(ConvertFrom-HilJson $r.Out)
            if ($o.Count -eq 0) { return $null }
            $project = Get-HilProp $o[0] 'project'
            return [pscustomobject]@{
                Board = [string](Get-HilProp $project 'board'); State = [string](Get-HilProp $project 'state')
                SpecChanged = [bool](Get-HilProp $o[0] 'spec_changed'); Breaking = [bool](Get-HilProp $o[0] 'breaking')
            }
        }
        Mark      = { param($m, $text) return (Get-HilSentId (Invoke-HilDbgChecked @('mark', '--json', $text))) }
        Send      = { param($m, $text) return (Get-HilSentId (Invoke-HilDbgChecked @('send', '--json', $text))) }
        Reset     = { param($m) $null = Invoke-HilDbgChecked @('reset') }
        Lines     = {
            param($m, $afterId)
            $out = Invoke-HilDbgChecked @('lines', '--json', '--after', [string]$afterId, '--last', [string]$script:HilMaxLines)
            $records = @(ConvertFrom-HilJson $out)
            if ($records.Count -ge $script:HilMaxLines) { throw 'dbgmon lines: more lines than one query returns, lines are lost' }
            foreach ($rec in $records) {
                [pscustomobject]@{
                    id = [int64](Get-HilProp $rec 'id'); level = [string](Get-HilProp $rec 'level')
                    text = [string](Get-HilProp $rec 'text'); source = [string](Get-HilProp $rec 'source'); device_ms = (Get-HilProp $rec 'device_ms')
                }
            }
        }
        Now       = { param($m) return [int64]$m.Watch.ElapsedMilliseconds }
        Sleep     = { param($m, $ms) if ($ms -gt 0) { Start-Sleep -Milliseconds $ms } }
    }
}
