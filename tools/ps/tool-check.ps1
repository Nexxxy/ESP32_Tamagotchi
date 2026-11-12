# Gegenproben ueber die Versionsausgabe der Werkzeuge (setup.ps1, tools/ps/esp-env.ps1).
# Laden per Dot-Source:  . (Join-Path $RepoRoot 'tools\ps\tool-check.ps1')
# Nur schnelle Versionsabfragen, keine Hashes. Lauffaehig unter PS 5.1 und PS 7.

# Ruft ein externes Programm auf und liefert Exit-Code und Ausgabezeilen (stdout+stderr).
# EAP voruebergehend 'Continue', weil PS 5.1 stderr-Zeilen sonst als Fehler wirft.
function Invoke-Tool {
    param(
        [Parameter(Mandatory = $true)][string]$FilePath,
        [string[]]$Arguments = @()
    )
    $oldEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $out = & $FilePath @Arguments 2>&1 | ForEach-Object { "$_" }
        $code = $LASTEXITCODE
    }
    finally {
        $ErrorActionPreference = $oldEap
    }
    return [pscustomobject]@{
        ExitCode = $code
        Lines    = @($out)
    }
}

function Assert-ToolOutput {
    param([string]$What, $Result, [string[]]$Patterns)
    $text = ($Result.Lines -join "`n")
    if ($Result.ExitCode -ne 0) {
        throw ("{0}: Exit-Code {1}. Ausgabe: {2}" -f $What, $Result.ExitCode, $text)
    }
    foreach ($p in $Patterns) {
        if (-not ($text -match $p)) {
            throw ("{0}: Gegenprobe fehlgeschlagen, Muster '{1}' nicht in der Ausgabe: {2}" -f $What, $p, $text)
        }
    }
}

# "bazel --version" (reiner Client-Aufruf, startet keinen Server) gegen die erwartete
# Version. Liefert $null bei Erfolg, sonst eine Begruendung.
function Test-BazelVersion {
    param([Parameter(Mandatory = $true)][string]$Path, [Parameter(Mandatory = $true)][string]$Version)
    $r = Invoke-Tool -FilePath $Path -Arguments @('--version')
    $first = ''
    if ($r.Lines.Count -gt 0) { $first = $r.Lines[0].Trim() }
    if (($r.ExitCode -ne 0) -or ($first -cne "bazel $Version")) {
        return ("'bazel --version' liefert '{0}' (Exit {1}), erwartet 'bazel {2}'" -f $first, $r.ExitCode, $Version)
    }
    return $null
}

# "xtensa-esp32-elf-gcc --version" gegen gcc_version und gcc_build aus tools/pio-pins.yaml.
# Wirft bei Abweichung; liefert sonst die erste Ausgabezeile.
function Assert-GccVersion {
    param([Parameter(Mandatory = $true)][string]$Gcc, [Parameter(Mandatory = $true)][hashtable]$Pins)
    $r = Invoke-Tool -FilePath $Gcc -Arguments @('--version')
    Assert-ToolOutput -What 'xtensa-esp32-elf-gcc --version' -Result $r -Patterns @(
        ('(?<![0-9.])' + [regex]::Escape($Pins['gcc_version']) + '(?![0-9.])'),
        [regex]::Escape($Pins['gcc_build']))
    return $r.Lines[0].Trim()
}

# "python --version" gegen python_version aus tools/pio-pins.yaml. Wirft bei Abweichung.
function Assert-PythonVersion {
    param([Parameter(Mandatory = $true)][string]$Python, [Parameter(Mandatory = $true)][hashtable]$Pins)
    $r = Invoke-Tool -FilePath $Python -Arguments @('--version')
    Assert-ToolOutput -What 'python --version (penv)' -Result $r -Patterns @('^Python ' + [regex]::Escape($Pins['python_version']) + '\s*$')
}
