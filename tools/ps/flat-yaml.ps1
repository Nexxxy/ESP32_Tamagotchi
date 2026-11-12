# Mini-Parser fuer flache YAML-Pin-Dateien (tools/pio-pins.yaml, tools/bazel-pins.yaml, ...).
# Laden per Dot-Source:  . (Join-Path $PSScriptRoot 'tools\ps\flat-yaml.ps1')
#
# Erlaubtes Format (sonst Fehler mit Zeilennummer):
#   - Leerzeilen
#   - Kommentarzeilen, die (nach optionalen Leerzeichen) mit # beginnen
#   - Zuweisungen der Form   key: "value"   (key aus A-Z, a-z, 0-9, _)
# Keine Verschachtelung, keine Listen, keine Kommentare hinter dem Wert,
# keine Escape-Sequenzen im Wert. Doppelte Schluessel sind ein Fehler.
# Lauffaehig unter Windows PowerShell 5.1 und PowerShell 7.

function Read-FlatYaml {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [string]$Path
    )

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "Pin-Datei nicht gefunden: $Path"
    }
    # .NET braucht einen absoluten Pfad (sein aktuelles Verzeichnis ist nicht das von PowerShell).
    $fullPath = (Resolve-Path -LiteralPath $Path).ProviderPath
    $lines = [System.IO.File]::ReadAllLines($fullPath, [System.Text.Encoding]::UTF8)

    $result = @{}
    $lineNumbers = @{}
    for ($i = 0; $i -lt $lines.Length; $i++) {
        $lineNo = $i + 1
        $line = $lines[$i]
        if ($i -eq 0 -and $line.Length -gt 0 -and $line[0] -eq [char]0xFEFF) {
            $line = $line.Substring(1)
        }
        if ($line -match '^\s*$') { continue }
        if ($line -match '^\s*#') { continue }

        $m = [regex]::Match($line, '^\s*([A-Za-z0-9_]+)\s*:\s*"(.*)"\s*$')
        if (-not $m.Success) {
            throw ("{0}, Zeile {1}: ungueltige Zeile (erwartet: key: ""value""): {2}" -f $fullPath, $lineNo, $line.Trim())
        }
        $key = $m.Groups[1].Value
        $value = $m.Groups[2].Value
        if ($result.ContainsKey($key)) {
            throw ("{0}, Zeile {1}: doppelter Schluessel '{2}' (zuerst in Zeile {3})" -f $fullPath, $lineNo, $key, $lineNumbers[$key])
        }
        $result[$key] = $value
        $lineNumbers[$key] = $lineNo
    }
    return $result
}

# Prueft, dass alle Pflichtschluessel vorhanden und nicht leer sind.
function Assert-FlatYamlKeys {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [hashtable]$Table,
        [Parameter(Mandatory = $true)]
        [string[]]$Keys,
        [Parameter(Mandatory = $true)]
        [string]$Path
    )

    foreach ($key in $Keys) {
        if (-not $Table.ContainsKey($key)) {
            throw ("{0}: Pflichtschluessel '{1}' fehlt" -f $Path, $key)
        }
        if ([string]::IsNullOrWhiteSpace([string]$Table[$key])) {
            throw ("{0}: Pflichtschluessel '{1}' ist leer" -f $Path, $key)
        }
    }
}
