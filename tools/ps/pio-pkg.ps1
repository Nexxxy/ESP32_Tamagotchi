# Hilfsfunktionen fuer gepinnte PlatformIO-Pakete (setup.ps1, tools/ps/esp-env.ps1).
# Laden per Dot-Source:  . (Join-Path $RepoRoot 'tools\ps\pio-pkg.ps1')
#
# Ein Paket wird immer ueber die Version im Manifest (package.json bzw.
# platform.json) erkannt, nie ueber den Ordnernamen. Steht in .piopm ein Owner,
# muss er zum Pin passen.
# Lauffaehig unter Windows PowerShell 5.1 und PowerShell 7.

function Read-JsonFile {
    param([Parameter(Mandatory = $true)][string]$Path)
    return (Get-Content -LiteralPath $Path -Raw -Encoding UTF8 | ConvertFrom-Json)
}

function Get-JsonProperty {
    param($Object, [string]$Name)
    if ($null -eq $Object) { return $null }
    $prop = $Object.PSObject.Properties[$Name]
    if ($null -eq $prop) { return $null }
    return $prop.Value
}

# Zerlegt eine pio-Spezifikation <owner>/<name>@<version>.
function Split-PioSpec {
    param([Parameter(Mandatory = $true)][string]$Spec)
    $m = [regex]::Match($Spec, '^([A-Za-z0-9_.\-]+)/([A-Za-z0-9_.\-]+)@([^\s@]+)$')
    if (-not $m.Success) {
        throw "Ungueltige pio-Spezifikation '$Spec' (erwartet: <owner>/<name>@<version>)"
    }
    return [pscustomobject]@{
        Spec    = $Spec
        Owner   = $m.Groups[1].Value
        Name    = $m.Groups[2].Value
        Version = $m.Groups[3].Value
    }
}

# Prueft genau einen Paketordner gegen einen Pin (Ergebnis von Split-PioSpec):
# Manifest vorhanden und lesbar, name und version exakt gleich, Owner aus .piopm
# (falls vorhanden) gleich. Liefert $null, wenn alles passt, sonst eine Begruendung.
# Billig: liest nur zwei kleine JSON-Dateien, ruft kein Werkzeug auf.
function Test-PioPackageDir {
    param(
        [Parameter(Mandatory = $true)][string]$Dir,
        [Parameter(Mandatory = $true)]$Pin,
        [Parameter(Mandatory = $true)][string]$ManifestName
    )
    if (-not (Test-Path -LiteralPath $Dir -PathType Container)) {
        return "Ordner fehlt: $Dir"
    }
    $manifestPath = Join-Path $Dir $ManifestName
    if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
        return "$ManifestName fehlt in $Dir"
    }
    try {
        $manifest = Read-JsonFile -Path $manifestPath
    }
    catch {
        return ("{0} ist nicht lesbar ({1})" -f $manifestPath, $_.Exception.Message)
    }
    $mName = [string](Get-JsonProperty $manifest 'name')
    $mVersion = [string](Get-JsonProperty $manifest 'version')
    if (($mName -cne $Pin.Name) -or ($mVersion -cne $Pin.Version)) {
        return ("{0} nennt {1}@{2}, Pin ist {3}" -f $manifestPath, $mName, $mVersion, $Pin.Spec)
    }

    $piopmPath = Join-Path $Dir '.piopm'
    if (Test-Path -LiteralPath $piopmPath -PathType Leaf) {
        $owner = $null
        try {
            $piopm = Read-JsonFile -Path $piopmPath
            $owner = [string](Get-JsonProperty (Get-JsonProperty $piopm 'spec') 'owner')
        }
        catch {
            $owner = $null
        }
        if ($owner -and ($owner -ne $Pin.Owner)) {
            return ("{0} nennt Owner '{1}', Pin ist {2}" -f $piopmPath, $owner, $Pin.Spec)
        }
    }
    return $null
}

# Sucht unter $BaseDir alle Ordner <name> und <name>@* und liefert den ersten
# (nach Name sortiert), der Test-PioPackageDir besteht. $null, wenn keiner passt.
# Hinweise (unlesbares Manifest, mehrere Treffer) gehen ueber Write-Host.
function Find-PioPackage {
    param(
        [Parameter(Mandatory = $true)][string]$BaseDir,
        [Parameter(Mandatory = $true)]$Pin,
        [Parameter(Mandatory = $true)][string]$ManifestName
    )
    if (-not (Test-Path -LiteralPath $BaseDir -PathType Container)) { return $null }
    $candidates = @(Get-ChildItem -LiteralPath $BaseDir -Directory | Where-Object {
            ($_.Name -eq $Pin.Name) -or $_.Name.StartsWith($Pin.Name + '@', [System.StringComparison]::OrdinalIgnoreCase)
        } | Sort-Object Name)
    $found = @()
    foreach ($dir in $candidates) {
        $problem = Test-PioPackageDir -Dir $dir.FullName -Pin $Pin -ManifestName $ManifestName
        if ($null -eq $problem) {
            $found += $dir.FullName
        }
        elseif ($problem -like '*nicht lesbar*') {
            Write-Host "[pio-pkg] Hinweis: $problem, uebersprungen"
        }
    }
    if ($found.Count -gt 1) {
        Write-Host ("[pio-pkg] Hinweis: {0} passt auf mehrere Ordner, nehme {1}" -f $Pin.Spec, $found[0])
    }
    if ($found.Count -ge 1) { return $found[0] }
    return $null
}
