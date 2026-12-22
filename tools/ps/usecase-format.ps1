# Reader of the usecase format, the PowerShell twin of tools/pcsim/usecase_parse.cpp (the format: header of tools/pcsim/script.h).
# Load by dot-sourcing. Works with Windows PowerShell 5.1 and PowerShell 7, also with Set-StrictMode -Version Latest.
# Both readers must give the same canonical form and the same error messages; test.ps1 (stage "Format") compares them.

$script:UcDefaultWithinMs = 2000   # "expect log" without "within"
$script:UcBlanks = [char[]]@(' ', "`t", "`r", "`n")

function Get-UcTrimmed {
    param([string]$Text)
    return $Text.Trim($script:UcBlanks)
}

# First word (up to a blank) and the trimmed rest.
function Split-UcWord {
    param([string]$Text)
    $at = $Text.IndexOfAny([char[]]@(' ', "`t"))
    if ($at -lt 0) { return @($Text, '') }
    return @($Text.Substring(0, $at), (Get-UcTrimmed $Text.Substring($at)))
}

# A line without its comment, trimmed: "#" as the first non-blank makes the whole line a comment, " # " inside ends it.
function Get-UcStrippedLine {
    param([string]$Raw)
    $line = $Raw.Replace("`t", ' ')
    $body = $line.TrimStart(' ')
    if ($body.Length -eq 0 -or $body[0] -eq '#') { return '' }
    $comment = $line.IndexOf(' # ', [System.StringComparison]::Ordinal)
    if ($comment -ge 0) { $line = $line.Substring(0, $comment) }
    return (Get-UcTrimmed $line)
}

function Test-UcWord {
    param([string]$Text)
    return ($Text -cmatch '^[A-Za-z0-9_\-]+\z')
}

# "2s", "0.5s", "300ms", "2" -> milliseconds; -1 = not a time.
function ConvertTo-UcMs {
    param([string]$Text)
    $m = [regex]::Match($Text, '^(\+?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?|-0+(?:\.0*)?)(s|ms)?\z')
    if (-not $m.Success) { return [int64]-1 }
    $value = [double]::Parse($m.Groups[1].Value, [System.Globalization.CultureInfo]::InvariantCulture)
    if ($m.Groups[2].Value -cne 'ms') { $value = $value * 1000.0 }
    return [int64][Math]::Floor($value + 0.5)
}

# "L", "m+r", "L+M+R" -> bit mask (1 = L, 2 = M, 4 = R); -1 = not keys.
function ConvertTo-UcKeys {
    param([string]$Text)
    if ($Text.Length % 2 -ne 1) { return -1 }
    $mask = 0
    for ($i = 0; $i -lt $Text.Length; $i++) {
        if ($i % 2 -eq 1) {
            if ($Text[$i] -ne '+') { return -1 }
            continue
        }
        $bit = switch ([string]$Text[$i]) { 'L' { 1 } 'M' { 2 } 'R' { 4 } default { 0 } }
        if ($bit -eq 0 -or ($mask -band $bit) -ne 0) { return -1 }
        $mask = $mask -bor $bit
    }
    return $mask
}

function ConvertTo-UcKeyText {
    param([int]$Mask)
    $names = New-Object System.Collections.Generic.List[string]
    if ($Mask -band 1) { $names.Add('L') }
    if ($Mask -band 2) { $names.Add('M') }
    if ($Mask -band 4) { $names.Add('R') }
    return ($names -join '+')
}

# .NET accepts a few things std::regex (ECMAScript) refuses: "(?<", "(?i)" and friends, and a "{" that is no quantifier.
function Test-UcRegexSyntax {
    param([string]$Pattern)
    $inClass = $false
    for ($i = 0; $i -lt $Pattern.Length; $i++) {
        $c = $Pattern[$i]
        if ($c -eq '\') { $i++; continue }
        if ($inClass) {
            if ($c -eq ']') { $inClass = $false }
            continue
        }
        if ($c -eq '[') {
            $inClass = $true
        } elseif ($c -eq '(' -and $i + 1 -lt $Pattern.Length -and $Pattern[$i + 1] -eq '?') {
            if ($i + 2 -ge $Pattern.Length -or ':=!'.IndexOf($Pattern[$i + 2]) -lt 0) { return $false }
        } elseif ($c -eq '{') {
            if ($Pattern.Substring($i) -cnotmatch '^\{[0-9]+(,[0-9]*)?\}') { return $false }
        }
    }
    return $true
}

# The regex object or $null.
function New-UcRegex {
    param([string]$Pattern)
    if ($Pattern -eq '' -or -not (Test-UcRegexSyntax $Pattern)) { return $null }
    try {
        return (New-Object System.Text.RegularExpressions.Regex -ArgumentList $Pattern, ([System.Text.RegularExpressions.RegexOptions]::ECMAScript))
    } catch {
        return $null
    }
}

# Takes " <keyword> <time>" off the end of the spec: State 0 = not there (the keyword is part of the regex), 1 = taken, -1 = a bad time.
function Get-UcTimeSuffix {
    param([string]$Spec, [string]$Keyword)
    $result = [pscustomobject]@{ State = 0; Spec = $Spec; Ms = [int64]0 }
    $key = " $Keyword "
    $at = $Spec.LastIndexOf($key, [System.StringComparison]::Ordinal)
    if ($at -lt 0) { return $result }
    $rest = Get-UcTrimmed $Spec.Substring($at + $key.Length)
    if ($rest -eq '' -or $rest.IndexOfAny([char[]]@(' ', "`t")) -ge 0 -or $rest[0] -lt '0' -or $rest[0] -gt '9') { return $result }
    $ms = ConvertTo-UcMs $rest
    if ($ms -lt 0) { $result.State = -1; return $result }
    $result.State = 1
    $result.Ms = $ms
    $result.Spec = Get-UcTrimmed $Spec.Substring(0, $at)
    return $result
}

# Takes " where <field> <op> <number>" off the end of the spec: State 0 = not there, 1 = taken, -1 = a bad condition.
function Get-UcWhereSuffix {
    param([string]$Spec)
    $result = [pscustomobject]@{ State = 0; Spec = $Spec; Field = ''; Op = ''; Number = '' }
    $at = $Spec.LastIndexOf(' where ', [System.StringComparison]::Ordinal)
    if ($at -lt 0) { return $result }
    $first = Split-UcWord (Get-UcTrimmed $Spec.Substring($at + 7))
    $second = Split-UcWord $first[1]
    $field = $first[0]
    $relation = $second[0]
    $number = $second[1]
    if ($relation -eq '' -or $relation -cnotmatch '^[<>=!]+\z') { return $result }
    $numberForm = '^[+-]?(([0-9]+(\.[0-9]*)?|\.[0-9]+)([eE][+-]?[0-9]+)?|0[xX][0-9a-fA-F]+|[iI][nN][fF]([iI][nN][iI][tT][yY])?|[nN][aA][nN])\z'
    if (-not (Test-UcWord $field) -or @('<=', '>=', '==') -cnotcontains $relation -or $number -cnotmatch $numberForm) {
        $result.State = -1
        return $result
    }
    $result.State = 1
    $result.Field = $field
    $result.Op = $relation
    $result.Number = $number
    $result.Spec = Get-UcTrimmed $Spec.Substring(0, $at)
    return $result
}

function New-UcOp {
    param([string]$Kind, [string]$File, [int]$Line, [int]$Step, [string]$Text)
    return [pscustomobject]@{
        Kind = $Kind; File = $File; Line = $Line; Step = $Step; Text = $Text
        Keys = 0; Ms = [int64]0; After = $false; Count = [uint32]0; Field = ''; WhereOp = ''; Number = ''; Regex = $null
    }
}

# Reads one file (the usecase or a start file) into the parser state; false with the message in $State.Error.
function Read-UcSource {
    param($State, [string]$Path, [bool]$IsStart)
    $full = if ([System.IO.Path]::IsPathRooted($Path)) { $Path } else { Join-Path $State.Root $Path }
    if (-not (Test-Path -LiteralPath $full -PathType Leaf)) {
        $State.Error = "${Path}: cannot read the file"
        return $false
    }
    # .NET takes the BOM off and reads UTF-8, also under Windows PowerShell 5.1
    $raw = [System.IO.File]::ReadAllLines($full, [System.Text.Encoding]::UTF8)
    for ($i = 0; $i -lt $raw.Length; $i++) {
        $line = Get-UcStrippedLine $raw[$i]
        if ($line -ne '' -and -not (Add-UcLine $State $line $Path ($i + 1) $IsStart)) { return $false }
    }
    return $true
}

# One instruction; false with the message in $State.Error.
function Add-UcLine {
    param($State, [string]$Line, [string]$File, [int]$LineNo, [bool]$IsStart)
    $uc = $State.Uc
    $words = Split-UcWord $Line
    $cmd = $words[0]
    $rest = $words[1]
    $op = New-UcOp '' $File $LineNo $State.Step $rest
    $why = ''
    if ($IsStart -and @('usecase', 'covers', 'only') -ccontains $cmd) {
        $why = "$cmd is not allowed in a start file"
    } elseif (-not $IsStart -and $uc.Ops.Count -eq 0 -and $cmd -cne 'usecase') {
        $why = 'a usecase file starts with "usecase <title>"'
    } else {
        switch -CaseSensitive ($cmd) {
            'usecase' {
                if ($uc.Ops.Count -gt 0) { $why = 'usecase must be the first instruction and stand once' }
                elseif ($rest -eq '') { $why = 'usecase needs a title' }
                else { $op.Kind = 'usecase'; $uc.Title = $rest }
            }
            'covers' {
                if ($rest -eq '') { $why = 'covers needs a reference' }
                else { $op.Kind = 'covers'; $uc.Covers.Add($rest) }
            }
            'only' {
                if ($rest -cne 'sil' -and $rest -cne 'hil') { $why = 'only sil|hil' }
                elseif ($uc.Only -ne '') { $why = 'only may stand once' }
                else { $op.Kind = 'only'; $uc.Only = $rest }
            }
            'use' {
                if ($IsStart) { $why = 'use is not allowed in a start file' }
                elseif (-not (Test-UcWord $rest)) { $why = 'use needs the name of a start file' }
                else {
                    $startFile = $State.Dir + '/start/' + $rest + '.txt'
                    $full = if ([System.IO.Path]::IsPathRooted($startFile)) { $startFile } else { Join-Path $State.Root $startFile }
                    if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { $why = 'start file not found' }
                    else { return (Read-UcSource $State $startFile $true) }
                }
            }
            'step' {
                if ($rest -eq '') { $why = 'step needs a text' }
                else {
                    $State.Step++
                    $op.Kind = 'step'
                    $op.Step = $State.Step
                    $uc.Steps.Add($rest)
                }
            }
            { $_ -ceq 'press' -or $_ -ceq 'hold' } {
                $parts = Split-UcWord $rest
                $mask = ConvertTo-UcKeys $parts[0]
                if ($mask -lt 0) { $why = 'keys must be L, M, R or a combination like L+R' }
                elseif ($cmd -ceq 'press' -and $parts[1] -ne '') { $why = 'press takes only the keys' }
                else {
                    $op.Kind = $cmd
                    $op.Keys = $mask
                    if ($cmd -ceq 'hold') {
                        $ms = ConvertTo-UcMs $parts[1]
                        if ($ms -lt 0) { $why = 'hold needs keys and a time' } else { $op.Ms = $ms }
                    }
                }
            }
            { $_ -ceq 'cmd' -or $_ -ceq 'cmd_err' } {
                $word = (Split-UcWord $rest)[0]
                if ($rest -eq '') { $why = "$cmd needs a console line" }
                elseif ($word -ceq 'reboot' -or $word -ceq 'panic') { $why = "use restart instead of $word" }
                else { $op.Kind = $cmd }
            }
            'wait' {
                $ms = ConvertTo-UcMs $rest
                if ($ms -lt 0) { $why = 'wait needs a time (2s, 300ms)' } else { $op.Kind = 'wait'; $op.Ms = $ms }
            }
            'expect' { $why = Add-UcExpect $op $rest }
            'allow' {
                $parts = Split-UcWord $rest
                $regex = if ($parts[0] -ceq 'log') { New-UcRegex $parts[1] } else { $null }
                if ($null -eq $regex) { $why = 'allow log <regex>' }
                else { $op.Kind = 'allow_log'; $op.Text = $parts[1]; $op.Regex = $regex }
            }
            'state' {
                if (-not (Test-UcWord $rest)) { $why = 'state needs a name (letters, digits, _ and -)' }
                else {
                    foreach ($other in $uc.Ops) {
                        if ($other.Kind -ceq 'state' -and $other.Text -ceq $rest) { $why = 'state name used twice' }
                    }
                    $op.Kind = 'state'
                }
            }
            'restart' {
                $op.Kind = 'restart'
                if ($rest -ne '') {
                    $parts = Split-UcWord $rest
                    $ms = if ($parts[0] -ceq 'after') { ConvertTo-UcMs $parts[1] } else { -1 }
                    if ($ms -lt 0) { $why = 'restart [after <time>]' } else { $op.Ms = $ms; $op.After = $true }
                }
            }
            'shot' {
                if ($rest -eq '') { $why = 'shot needs a file name' } else { $op.Kind = 'shot' }
            }
            default { $why = 'unknown command' }
        }
    }
    if ($why -ne '') {
        $State.Error = "${File}:${LineNo}: ${why}: $Line"
        return $false
    }
    $uc.Ops.Add($op)
    return $true
}

# "expect log|nolog|count": fills the op; returns the reason of a bad line or ''.
function Add-UcExpect {
    param($Op, [string]$Rest)
    $parts = Split-UcWord $Rest
    $what = $parts[0]
    $spec = $parts[1]
    if ($what -ceq 'log') {
        $Op.Kind = 'expect_log'
        $Op.Ms = $script:UcDefaultWithinMs
        $within = Get-UcTimeSuffix $spec 'within'
        if ($within.State -lt 0) { return 'bad time after within' }
        if ($within.State -gt 0) { $Op.Ms = $within.Ms }
        $where = Get-UcWhereSuffix $within.Spec
        if ($where.State -lt 0) { return 'where <field> <=|>=|== <number>' }
        $Op.Field = $where.Field
        $Op.WhereOp = $where.Op
        $Op.Number = $where.Number
        $for = Get-UcTimeSuffix $where.Spec 'for'
        if ($for.State -ne 0) { return 'expect log takes where and within, not for' }
        $pattern = $for.Spec
    } elseif ($what -ceq 'nolog') {
        $Op.Kind = 'expect_nolog'
        $for = Get-UcTimeSuffix $spec 'for'
        if ($for.State -lt 0) { return 'bad time after for' }
        if ($for.State -gt 0) { $Op.Ms = $for.Ms }
        $within = Get-UcTimeSuffix $for.Spec 'within'
        if ($within.State -ne 0) { return 'expect nolog takes for, not within' }
        $where = Get-UcWhereSuffix $within.Spec
        if ($where.State -ne 0) { return 'expect nolog takes no where' }
        $pattern = $where.Spec
    } elseif ($what -ceq 'count') {
        $Op.Kind = 'expect_count'
        $count = Split-UcWord $spec
        $n = [uint64]0
        if ($count[0] -cnotmatch '^[0-9]+\z' -or -not [uint64]::TryParse($count[0], [ref]$n)) { return 'expect count <n> <regex>' }
        $Op.Count = [uint32]($n % 4294967296)
        $pattern = $count[1]
    } else {
        return 'expect log|nolog|count'
    }
    $regex = New-UcRegex $pattern
    if ($null -eq $regex) { return 'expect needs a valid regular expression' }
    $Op.Text = $pattern
    $Op.Regex = $regex
    return ''
}

# Reads a usecase file with its start files. Path: as named in messages (relative paths are relative to Root).
# Returns { Uc (or $null), Error ('' or "file:line: reason: text") }.
function Read-Usecase {
    param([string]$Path, [string]$Root)
    $uc = [pscustomobject]@{
        Title = ''; Covers = (New-Object System.Collections.Generic.List[string]); Only = ''
        Steps = (New-Object System.Collections.Generic.List[string]); Ops = (New-Object System.Collections.Generic.List[object])
    }
    $cut = $Path.LastIndexOfAny([char[]]@('/', '\'))
    $dir = if ($cut -lt 0) { '.' } else { $Path.Substring(0, $cut) }
    $state = [pscustomobject]@{ Uc = $uc; Error = ''; Dir = $dir; Root = $Root; Step = -1 }
    if (-not (Read-UcSource $state $Path $false)) { return [pscustomobject]@{ Uc = $null; Error = $state.Error } }
    if ($uc.Ops.Count -eq 0) {
        return [pscustomobject]@{ Uc = $null; Error = "${Path}:1: a usecase file starts with `"usecase <title>`"" }
    }
    if ($uc.Covers.Count -eq 0) { return [pscustomobject]@{ Uc = $null; Error = "${Path}:1: at least one covers is needed" } }
    return [pscustomobject]@{ Uc = $uc; Error = '' }
}

# The lines of the canonical form (what "tamasim --check" prints).
function Get-UcCanonicalLines {
    param($Uc)
    foreach ($op in $Uc.Ops) {
        $fields = switch -CaseSensitive ($op.Kind) {
            'press' { @('press', (ConvertTo-UcKeyText $op.Keys)) }
            'hold' { @('hold', (ConvertTo-UcKeyText $op.Keys), [string]$op.Ms) }
            'wait' { @('wait', [string]$op.Ms) }
            'expect_log' {
                $f = @('expect_log', $op.Text, [string]$op.Ms)
                if ($op.Field -ne '') { $f += @($op.Field, $op.WhereOp, $op.Number) }
                $f
            }
            'expect_nolog' { @('expect_nolog', $op.Text, [string]$op.Ms) }
            'expect_count' { @('expect_count', [string]$op.Count, $op.Text) }
            'restart' { if ($op.After) { @('restart', [string]$op.Ms) } else { @('restart') } }
            default { @($op.Kind, $op.Text) }
        }
        @($fields) -join "`t"
    }
}
