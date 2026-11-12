<#
.SYNOPSIS
    Vendoring des Arduino-Cores (arduino-esp32) nach libs/arduino_esp32: pruefen oder aktualisieren.

.DESCRIPTION
    Der Arduino-Core liegt vollstaendig und eingecheckt im Repo (Original-Struktur):
      <Framework>/cores/esp32           -> libs/arduino_esp32/cores/esp32
      <Framework>/variants/nodemcu-32s  -> libs/arduino_esp32/variants/nodemcu-32s
    <Framework> ist das PlatformIO-Paket framework-arduinoespressif32 (Pin "framework"
    in tools/pio-pins.yaml), sein Pfad steht als ESP_FRAMEWORK_DIR in .env.local.ps1
    (von setup.ps1 erzeugt; die Datei wird nur gelesen, nicht ausgefuehrt).

    Das Skript wird NUR bewusst von Hand aufgerufen, nie von setup.ps1. Der Core wird
    nie automatisch aktualisiert.

    Ohne Parameter (Pruefmodus, schreibt nichts):
      - Kopie gegen libs/arduino_esp32/SHA256SUMS pruefen (fehlende oder abweichende
        Dateien: Fehler; Dateien, die nicht in der Liste stehen: Warnung).
      - VENDOR.md gegen den aus Kopie und Pins erwarteten Inhalt pruefen.
      - Ist das Framework vorhanden: zusaetzlich die Quelle gegen die Hashliste pruefen
        (abweichend, fehlend, zusaetzlich). Fehlt es, wird das gemeldet und nur die
        Kopie geprueft.
      Exit 0 = alles passt (Warnungen moeglich), Exit 1 = Abweichung oder Fehler.

    Mit -Update:
      - Frameworkversion (package.json name/version, .piopm owner) gegen den Pin
        "framework" pruefen; bei Abweichung Abbruch, ohne etwas zu schreiben.
      - Beide Ordner VOLLSTAENDIG kopieren (alle Dateien rekursiv, binaergetreu, auch
        Header, AUTHORS, LICENSE), Dateien im Ziel, die es in der Quelle nicht mehr
        gibt, loeschen (samt leerer Ordner).
      - libs/arduino_esp32/SHA256SUMS (sha256sum-Format, ordinal nach Pfad sortiert,
        nur ueber die kopierten Dateien) und libs/arduino_esp32/VENDOR.md neu
        schreiben, jeweils nur, wenn sich der Inhalt aendert (zweiter Lauf: keine
        Aenderung).
      Nicht angefasst: libs/arduino_esp32/BUILD.bazel (von uns, nicht Upstream) und
      alles ausserhalb der beiden Ordner.

    Lauffaehig unter Windows PowerShell 5.1 und PowerShell 7, Meldungen nur ASCII.
    Benutzt tools/ps/flat-yaml.ps1, pio-pkg.ps1 und die allgemeinen Datei-Helfer aus
    tools/ps/idf-sdk.ps1 (Hash, Dateiliste, Kopie, SHA256SUMS lesen, Textdatei schreiben).

.PARAMETER Update
    Kopie und Lockfiles (SHA256SUMS, VENDOR.md) aus dem gepinnten Framework erneuern.

.EXAMPLE
    pwsh -NoProfile -File .\tools\ps\vendor-arduino.ps1
.EXAMPLE
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\ps\vendor-arduino.ps1 -Update
#>
[CmdletBinding()]
param(
    [switch]$Update
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$VendorRepoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..')).TrimEnd('\', '/')
. (Join-Path $PSScriptRoot 'flat-yaml.ps1')
. (Join-Path $PSScriptRoot 'pio-pkg.ps1')
. (Join-Path $PSScriptRoot 'idf-sdk.ps1')

# Kopierte Ordner: relativer Pfad im Framework = relativer Pfad unter libs/arduino_esp32.
$VendorDirs = @('cores/esp32', 'variants/nodemcu-32s')
$VendorTargetRel = 'libs/arduino_esp32'
$VendorUpstream = 'https://github.com/espressif/arduino-esp32'
# Dateinamen, die in Bazel ein (Sub-)Paket bzw. Repo begruenden und Globs abschneiden.
$VendorBazelMarkers = @('BUILD', 'BUILD.bazel', 'WORKSPACE', 'WORKSPACE.bazel', 'MODULE.bazel', 'REPO.bazel')

function Write-Vendor {
    param([string]$Message)
    Write-Host "[vendor-arduino] $Message"
}

# ESP_FRAMEWORK_DIR aus .env.local.ps1 lesen (nur Text, die Datei wird nicht ausgefuehrt,
# damit die Sitzung des Aufrufers unveraendert bleibt). $null, wenn Datei/Eintrag fehlt.
function Get-VendorFrameworkDir {
    $envFile = Join-Path $VendorRepoRoot '.env.local.ps1'
    if (-not (Test-Path -LiteralPath $envFile -PathType Leaf)) { return $null }
    foreach ($line in [System.IO.File]::ReadAllLines($envFile)) {
        $m = [regex]::Match($line, "^\s*\`$env:ESP_FRAMEWORK_DIR\s*=\s*'((?:[^']|'')*)'\s*$")
        if ($m.Success) { return $m.Groups[1].Value.Replace("''", "'") }
    }
    return $null
}

# Alle Dateien der kopierten Ordner unter $Root (relativ zu $Root, mit /), ordinal sortiert.
# Fehlt ein Ordner: Fehler, ausser -AllowMissing (dann wird er uebersprungen).
function Get-VendorFiles {
    param([string]$Root, [switch]$AllowMissing)
    $list = New-Object System.Collections.Generic.List[string]
    foreach ($d in $VendorDirs) {
        $dir = ConvertTo-IdfNativePath -Root $Root -Rel $d
        if (-not (Test-Path -LiteralPath $dir -PathType Container)) {
            if ($AllowMissing) { continue }
            throw "Ordner fehlt: $dir"
        }
        foreach ($rel in (Get-IdfFilesBelow -Root $Root -StartRel $d)) { $list.Add($rel) }
    }
    $arr = $list.ToArray()
    [System.Array]::Sort($arr, [System.StringComparer]::Ordinal)
    return , $arr
}

# Versionen aus einer Core-Kopie (Quelle oder Ziel): esp_arduino_version.h, core_version.h.
function Get-VendorCoreVersions {
    param([string]$Root)
    $hdr = Join-Path $Root 'cores\esp32\esp_arduino_version.h'
    if (-not (Test-Path -LiteralPath $hdr -PathType Leaf)) { throw "Nicht gefunden: $hdr" }
    $text = [System.IO.File]::ReadAllText($hdr)
    $parts = @()
    foreach ($n in 'MAJOR', 'MINOR', 'PATCH') {
        $m = [regex]::Match($text, '(?m)^\s*#define\s+ESP_ARDUINO_VERSION_' + $n + '\s+([0-9]+)\s*$')
        if (-not $m.Success) { throw "ESP_ARDUINO_VERSION_$n nicht gefunden in $hdr" }
        $parts += $m.Groups[1].Value
    }
    $gitVer = '(nicht gefunden)'
    $cv = Join-Path $Root 'cores\esp32\core_version.h'
    if (Test-Path -LiteralPath $cv -PathType Leaf) {
        $m = [regex]::Match([System.IO.File]::ReadAllText($cv), '(?m)^\s*#define\s+ARDUINO_ESP32_GIT_VER\s+(0x[0-9A-Fa-f]+)\s*$')
        if ($m.Success) { $gitVer = $m.Groups[1].Value }
    }
    return [pscustomobject]@{
        Version = ($parts -join '.')
        GitVer  = $gitVer
    }
}

# Lizenzvermerk aus dem Datei-Kopf (erste 60 Zeilen, Kommentarzeichen entfernt,
# Leerraum zusammengefasst). Ergebnis ist eine kurze Klasse, kein Rechtsurteil.
function Get-VendorLicenseClass {
    param([string]$Path)
    $lines = [System.IO.File]::ReadAllLines($Path) | Select-Object -First 60
    $text = (($lines | ForEach-Object { ($_ -replace '^\s*(//+|/?\*+/?|#)?', '') }) -join ' ')
    $text = [regex]::Replace($text, '\s+', ' ')
    $found = @()
    if ($text -match 'GNU Lesser General Public') {
        if ($text -match 'version 2\.1 of the License, or \(at your option\) any later version') {
            $found += 'LGPL-2.1-or-later'
        }
        else {
            $found += 'LGPL (Version nicht erkannt)'
        }
    }
    if ($text -match 'Apache License, Version 2\.0') { $found += 'Apache-2.0' }
    if (($text -match 'MIT License') -or ($text -match 'Permission is hereby granted, free of charge')) { $found += 'MIT' }
    if ($text -match '(?i)public domain') { $found += 'gemeinfrei (public domain)' }
    if ($found.Count -eq 0) { return 'ohne Lizenzvermerk in der Datei' }
    return ($found -join ' + ')
}

# Erwarteter Inhalt von VENDOR.md, abgeleitet aus der Kopie unter $Root und dem Pin
# (ohne Zeitstempel und ohne Rechnerpfade: ein zweiter Lauf ergibt dieselben Bytes).
function Format-VendorMd {
    param([string]$Root, [string[]]$Files, [string]$FrameworkSpec)
    $pin = Split-PioSpec -Spec $FrameworkSpec
    $sha = '(nicht in der Paketversion)'
    $m = [regex]::Match($pin.Version, '\+sha\.([0-9A-Fa-f]+)$')
    if ($m.Success) { $sha = $m.Groups[1].Value }
    $ver = Get-VendorCoreVersions -Root $Root

    [long]$bytes = 0
    $perDir = [ordered]@{}
    foreach ($d in $VendorDirs) { $perDir[$d] = 0 }
    $classes = New-Object 'System.Collections.Generic.SortedDictionary[string,System.Collections.Generic.List[string]]' ([System.StringComparer]::Ordinal)
    foreach ($rel in $Files) {
        $p = ConvertTo-IdfNativePath -Root $Root -Rel $rel
        $bytes += (New-Object System.IO.FileInfo($p)).Length
        foreach ($d in $VendorDirs) {
            if ($rel.StartsWith($d + '/', [System.StringComparison]::Ordinal)) { $perDir[$d] = $perDir[$d] + 1 }
        }
        $cls = Get-VendorLicenseClass -Path $p
        if (-not $classes.ContainsKey($cls)) { $classes.Add($cls, (New-Object System.Collections.Generic.List[string])) }
        $classes[$cls].Add($rel)
    }

    $L = New-Object System.Collections.Generic.List[string]
    $L.Add('# Arduino-Core arduino-esp32 (vendored)')
    $L.Add('')
    $L.Add('Erzeugt von `tools/ps/vendor-arduino.ps1 -Update` - nicht von Hand aendern.')
    $L.Add('')
    $L.Add('**Nicht automatisch aktualisieren.** Ein Update laeuft nur bewusst per')
    $L.Add('`tools/ps/vendor-arduino.ps1 -Update` (nach einer Aenderung des Pins `framework` in')
    $L.Add('`tools/pio-pins.yaml`); `tools/ps/vendor-arduino.ps1` ohne Parameter prueft die Kopie')
    $L.Add('gegen `SHA256SUMS` und schreibt nichts. `setup.ps1` ruft das Skript nie auf.')
    $L.Add('')
    $L.Add('## Herkunft')
    $L.Add('')
    $L.Add('- Upstream: ' + $VendorUpstream)
    $L.Add('- Version (aus `cores/esp32/esp_arduino_version.h`): ' + $ver.Version)
    $L.Add('- `ARDUINO_ESP32_GIT_VER` (aus `cores/esp32/core_version.h`): ' + $ver.GitVer)
    $L.Add('- PlatformIO-Paket (Pin `framework` in `tools/pio-pins.yaml`): `' + $FrameworkSpec + '`')
    $L.Add('- Commit-Hash-Teil der Paketversion (`+sha.<hash>`): ' + $sha)
    $L.Add('')
    $L.Add('## Quellpfade und Umfang')
    $L.Add('')
    $L.Add('`<Framework>` ist der Ordner des PlatformIO-Pakets (`ESP_FRAMEWORK_DIR` in')
    $L.Add('`.env.local.ps1`, von `setup.ps1` erzeugt).')
    $L.Add('')
    foreach ($d in $VendorDirs) {
        $L.Add(('- `<Framework>/{0}` -> `{1}/{0}` ({2} Dateien)' -f $d, $VendorTargetRel, $perDir[$d]))
    }
    $L.Add('')
    $L.Add('Kopiert wird VOLLSTAENDIG: alle Dateien beider Ordner rekursiv und binaergetreu (auch')
    $L.Add('Header, `libb64/AUTHORS` und `libb64/LICENSE`, Zeilenenden unveraendert), insgesamt')
    $L.Add(('{0} Dateien, {1} Byte. Pruefsummen: `SHA256SUMS` (sha256sum-Format, ordinal nach' -f $Files.Count, $bytes))
    $L.Add('Pfad sortiert, nur ueber die kopierten Dateien).')
    $L.Add('')
    $L.Add('Nicht von Upstream: `BUILD.bazel` (Bazel-Definition, von uns), `VENDOR.md` und')
    $L.Add('`SHA256SUMS` (vom Skript erzeugt).')
    $L.Add('')
    $L.Add('## Lizenz')
    $L.Add('')
    $L.Add('Ermittelt aus den Lizenzvermerken in den Datei-Koepfen (erste 60 Zeilen) der Kopie;')
    $L.Add('die Zuordnung ist eine Textsuche, keine rechtliche Bewertung. Eine Lizenzdatei fuer')
    $L.Add('den ganzen Core liegt nicht in den kopierten Ordnern.')
    $L.Add('')
    foreach ($cls in $classes.Keys) {
        $L.Add(('- {0} ({1} Datei(en)):' -f $cls, $classes[$cls].Count))
        foreach ($rel in $classes[$cls]) { $L.Add('  - `' + $rel + '`') }
    }
    # Eigene Lizenz von libb64: Zeilen woertlich aus der Kopie (keine feste Behauptung hier).
    $libb64 = @(
        @{ Rel = 'cores/esp32/libb64/LICENSE'; Pattern = '\S'; Max = 2; What = 'die ersten Zeilen' },
        @{ Rel = 'cores/esp32/libb64/AUTHORS'; Pattern = '@'; Max = 5; What = 'Autor(en)' },
        @{ Rel = 'cores/esp32/libb64/cdecode.c'; Pattern = '(?i)public domain'; Max = 1; What = 'Vermerk' },
        @{ Rel = 'cores/esp32/libb64/cencode.c'; Pattern = '(?i)public domain'; Max = 1; What = 'Vermerk' }
    )
    $quoted = $false
    foreach ($q in $libb64) {
        $p = ConvertTo-IdfNativePath -Root $Root -Rel $q.Rel
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { continue }
        $hits = @([System.IO.File]::ReadAllLines($p) | Where-Object { $_ -match $q.Pattern } | Select-Object -First $q.Max)
        if ($hits.Count -eq 0) { continue }
        if (-not $quoted) {
            $L.Add('')
            $L.Add('libb64 hat eine eigene Lizenzdatei. Woertlich aus der Kopie:')
            $L.Add('')
            $quoted = $true
        }
        $L.Add(('- `{0}`, {1}:' -f $q.Rel, $q.What))
        foreach ($h in $hits) {
            $t = [regex]::Replace($h, '\s+', ' ').Trim().Replace('`', "'")
            $L.Add('  `' + $t + '`')
        }
    }

    $content = ($L -join "`n") + "`n"
    return $content
}

# SHA256SUMS-Inhalt aus einem Dictionary Pfad -> Hash in der Reihenfolge von $Files.
function Format-VendorSums {
    param([string[]]$Files, $Hashes)
    $sb = New-Object System.Text.StringBuilder
    foreach ($rel in $Files) { [void]$sb.Append($Hashes[$rel]).Append('  ').Append($rel).Append("`n") }
    return $sb.ToString()
}

function Assert-VendorFrameworkPin {
    param([string]$FrameworkDir, [string]$Spec)
    $pin = Split-PioSpec -Spec $Spec
    $problem = Test-PioPackageDir -Dir $FrameworkDir -Pin $pin -ManifestName 'package.json'
    if ($null -ne $problem) {
        throw "Framework passt nicht zum Pin 'framework' ($Spec): $problem. Nichts geschrieben."
    }
}

function Invoke-VendorCheck {
    param([string]$TargetDir, [string]$FrameworkDir, [hashtable]$Pins, $Hasher)
    $sumsPath = Join-Path $TargetDir 'SHA256SUMS'
    $mdPath = Join-Path $TargetDir 'VENDOR.md'
    if (-not (Test-Path -LiteralPath $sumsPath -PathType Leaf)) {
        throw "SHA256SUMS fehlt: $sumsPath. Mit 'tools/ps/vendor-arduino.ps1 -Update' erzeugen."
    }
    $sums = Read-IdfSums -Path $sumsPath
    $errors = 0

    # 1) Kopie gegen die Hashliste.
    $missing = New-Object System.Collections.Generic.List[string]
    $bad = New-Object System.Collections.Generic.List[string]
    foreach ($rel in $sums.Keys) {
        $p = ConvertTo-IdfNativePath -Root $TargetDir -Rel $rel
        if (-not [System.IO.File]::Exists($p)) { $missing.Add($rel); continue }
        if ((Get-IdfFileHash -Path $p -Hasher $Hasher) -cne $sums[$rel]) { $bad.Add($rel) }
    }
    $copyFiles = Get-VendorFiles -Root $TargetDir -AllowMissing
    $extra = @($copyFiles | Where-Object { -not $sums.ContainsKey($_) })
    Write-Vendor ("Kopie gegen SHA256SUMS: {0} Eintraege; fehlend {1}, abweichend {2}, nicht in der Liste {3}" -f $sums.Count, $missing.Count, $bad.Count, $extra.Count)
    if ($missing.Count -gt 0) { Write-Vendor ("FEHLER: fehlend: {0}" -f (Format-IdfList -Items $missing.ToArray())); $errors++ }
    if ($bad.Count -gt 0) { Write-Vendor ("FEHLER: abweichend: {0}" -f (Format-IdfList -Items $bad.ToArray())); $errors++ }
    if ($extra.Count -gt 0) {
        Write-Vendor ("WARNUNG: nicht in SHA256SUMS (bleiben liegen; '-Update' entfernt sie): {0}" -f (Format-IdfList -Items $extra))
    }

    # 2) VENDOR.md (aus Kopie und Pin abgeleitet), nur wenn die Kopie vollstaendig ist.
    if (($missing.Count -eq 0) -and ($bad.Count -eq 0)) {
        $listed = @($sums.Keys)
        [System.Array]::Sort($listed, [System.StringComparer]::Ordinal)
        $expectedMd = Format-VendorMd -Root $TargetDir -Files $listed -FrameworkSpec $Pins['framework']
        $actualMd = $null
        if (Test-Path -LiteralPath $mdPath -PathType Leaf) {
            $actualMd = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($mdPath))
        }
        if ($actualMd -cne $expectedMd) {
            Write-Vendor "FEHLER: VENDOR.md fehlt oder passt nicht zu Kopie/Pin ($mdPath). Mit '-Update' neu erzeugen."
            $errors++
        }
        else {
            Write-Vendor 'VENDOR.md passt zu Kopie und Pin'
        }
    }

    # 3) Quelle (falls vorhanden) gegen die Hashliste.
    if (($null -eq $FrameworkDir) -or (-not (Test-Path -LiteralPath $FrameworkDir -PathType Container))) {
        Write-Vendor ("Hinweis: Framework nicht vorhanden ({0}); nur die Kopie geprueft." -f $(if ($FrameworkDir) { $FrameworkDir } else { 'ESP_FRAMEWORK_DIR fehlt in .env.local.ps1' }))
    }
    else {
        $pin = Split-PioSpec -Spec $Pins['framework']
        $problem = Test-PioPackageDir -Dir $FrameworkDir -Pin $pin -ManifestName 'package.json'
        if ($null -ne $problem) { Write-Vendor "Hinweis: Framework passt nicht zum Pin: $problem" }
        $srcFiles = Get-VendorFiles -Root $FrameworkDir -AllowMissing
        $srcSet = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::Ordinal)
        foreach ($rel in $srcFiles) { [void]$srcSet.Add($rel) }
        $srcMissing = New-Object System.Collections.Generic.List[string]
        $srcBad = New-Object System.Collections.Generic.List[string]
        foreach ($rel in $sums.Keys) {
            if (-not $srcSet.Contains($rel)) { $srcMissing.Add($rel); continue }
            $p = ConvertTo-IdfNativePath -Root $FrameworkDir -Rel $rel
            if ((Get-IdfFileHash -Path $p -Hasher $Hasher) -cne $sums[$rel]) { $srcBad.Add($rel) }
        }
        $srcExtra = @($srcFiles | Where-Object { -not $sums.ContainsKey($_) })
        Write-Vendor ("Quelle {0} gegen SHA256SUMS: fehlend {1}, abweichend {2}, zusaetzlich {3}" -f $FrameworkDir, $srcMissing.Count, $srcBad.Count, $srcExtra.Count)
        if (($srcMissing.Count + $srcBad.Count + $srcExtra.Count) -gt 0) {
            if ($srcMissing.Count -gt 0) { Write-Vendor ("FEHLER: in der Quelle fehlend: {0}" -f (Format-IdfList -Items $srcMissing.ToArray())) }
            if ($srcBad.Count -gt 0) { Write-Vendor ("FEHLER: in der Quelle abweichend: {0}" -f (Format-IdfList -Items $srcBad.ToArray())) }
            if ($srcExtra.Count -gt 0) { Write-Vendor ("FEHLER: nur in der Quelle: {0}" -f (Format-IdfList -Items $srcExtra)) }
            Write-Vendor "Die Quelle passt nicht zur Kopie (anderes Framework?). Bei gewollter Versionsaenderung Pin anpassen und '-Update' ausfuehren."
            $errors++
        }
    }

    if ($errors -gt 0) {
        Write-Vendor "ERGEBNIS: NICHT in Ordnung ($errors Befund(e)), nichts geschrieben."
        return 1
    }
    Write-Vendor 'ERGEBNIS: in Ordnung, nichts geschrieben.'
    return 0
}

function Invoke-VendorUpdate {
    param([string]$TargetDir, [string]$FrameworkDir, [hashtable]$Pins, $Hasher)
    if (($null -eq $FrameworkDir) -or (-not (Test-Path -LiteralPath $FrameworkDir -PathType Container))) {
        throw "Framework nicht gefunden (ESP_FRAMEWORK_DIR aus .env.local.ps1: '$FrameworkDir'). Zuerst setup.ps1 ausfuehren."
    }
    $FrameworkDir = Get-IdfFullDir $FrameworkDir
    # Vor jedem Schreiben: Version gegen den Pin.
    Assert-VendorFrameworkPin -FrameworkDir $FrameworkDir -Spec $Pins['framework']
    $ver = Get-VendorCoreVersions -Root $FrameworkDir
    Write-Vendor ("Update aus {0} ({1}, Arduino-Core {2})" -f $FrameworkDir, $Pins['framework'], $ver.Version)

    $files = Get-VendorFiles -Root $FrameworkDir
    $markers = @($files | Where-Object { $VendorBazelMarkers -contains ($_.Split('/')[-1]) })
    if ($markers.Count -gt 0) {
        throw ("Bazel-Paketdateien in der Quelle (wuerden Globs abschneiden): {0}. Nichts geschrieben." -f ($markers -join ', '))
    }
    $srcHash = New-Object 'System.Collections.Generic.Dictionary[string,string]' ([System.StringComparer]::Ordinal)
    [long]$bytes = 0
    foreach ($rel in $files) {
        $p = ConvertTo-IdfNativePath -Root $FrameworkDir -Rel $rel
        $bytes += (New-Object System.IO.FileInfo($p)).Length
        $srcHash.Add($rel, (Get-IdfFileHash -Path $p -Hasher $Hasher))
    }
    Write-Vendor ("Quelle gehasht: {0} Dateien, {1} Byte" -f $files.Count, $bytes)

    if (-not (Test-Path -LiteralPath $TargetDir -PathType Container)) {
        [void][System.IO.Directory]::CreateDirectory($TargetDir)
    }

    # Kopieren, wo das Ziel fehlt oder abweicht.
    $copied = New-Object System.Collections.Generic.List[string]
    foreach ($rel in $files) {
        $to = ConvertTo-IdfNativePath -Root $TargetDir -Rel $rel
        if ([System.IO.File]::Exists($to) -and ((Get-IdfFileHash -Path $to -Hasher $Hasher) -ceq $srcHash[$rel])) { continue }
        Copy-IdfFile -From (ConvertTo-IdfNativePath -Root $FrameworkDir -Rel $rel) -To $to
        $copied.Add($rel)
    }
    Write-Vendor ("Ziel abgeglichen: {0} Datei(en) kopiert, {1} unveraendert" -f $copied.Count, ($files.Count - $copied.Count))

    # Stale-Dateien (nur innerhalb der kopierten Ordner) entfernen.
    $known = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::Ordinal)
    foreach ($rel in $files) { [void]$known.Add($rel) }
    $stale = @((Get-VendorFiles -Root $TargetDir -AllowMissing) | Where-Object { -not $known.Contains($_) })
    foreach ($rel in $stale) {
        $p = ConvertTo-IdfNativePath -Root $TargetDir -Rel $rel
        [System.IO.File]::SetAttributes($p, [System.IO.FileAttributes]::Normal)
        [System.IO.File]::Delete($p)
    }
    $emptyDirs = 0
    foreach ($d in $VendorDirs) {
        $dir = ConvertTo-IdfNativePath -Root $TargetDir -Rel $d
        if (Test-Path -LiteralPath $dir -PathType Container) { $emptyDirs += Remove-IdfEmptyDirs -Root $dir }
    }
    if ($stale.Count -gt 0) {
        Write-Vendor ("entfernt (nicht mehr in der Quelle): {0} Datei(en), {1} leere Ordner: {2}" -f $stale.Count, $emptyDirs, (Format-IdfList -Items $stale))
    }

    # Nachpruefung der ganzen Kopie.
    foreach ($rel in $files) {
        $p = ConvertTo-IdfNativePath -Root $TargetDir -Rel $rel
        if ((Get-IdfFileHash -Path $p -Hasher $Hasher) -cne $srcHash[$rel]) { throw "Kopie weicht von der Quelle ab: $p" }
    }

    $sumsWritten = Write-IdfTextFile -Path (Join-Path $TargetDir 'SHA256SUMS') -Content (Format-VendorSums -Files $files -Hashes $srcHash)
    $mdWritten = Write-IdfTextFile -Path (Join-Path $TargetDir 'VENDOR.md') -Content (Format-VendorMd -Root $TargetDir -Files $files -FrameworkSpec $Pins['framework'])
    $state = 'unveraendert'
    if (($copied.Count -gt 0) -or ($stale.Count -gt 0) -or $sumsWritten -or $mdWritten) { $state = 'aktualisiert' }
    Write-Vendor ("SHA256SUMS {0}, VENDOR.md {1}; Kopie {2}: {3} Dateien, {4} Byte" -f
        $(if ($sumsWritten) { 'geschrieben' } else { 'unveraendert' }),
        $(if ($mdWritten) { 'geschrieben' } else { 'unveraendert' }),
        $state, $files.Count, $bytes)
    return 0
}

$code = 1
$hasher = [System.Security.Cryptography.SHA256]::Create()
try {
    $pinPath = Join-Path $VendorRepoRoot 'tools\pio-pins.yaml'
    $pins = Read-FlatYaml -Path $pinPath
    Assert-FlatYamlKeys -Table $pins -Keys @('framework') -Path $pinPath
    $targetDir = ConvertTo-IdfNativePath -Root $VendorRepoRoot -Rel $VendorTargetRel
    $frameworkDir = Get-VendorFrameworkDir
    if ($Update) {
        $code = Invoke-VendorUpdate -TargetDir $targetDir -FrameworkDir $frameworkDir -Pins $pins -Hasher $hasher
    }
    else {
        $code = Invoke-VendorCheck -TargetDir $targetDir -FrameworkDir $frameworkDir -Pins $pins -Hasher $hasher
    }
}
catch {
    Write-Host ("[vendor-arduino] FEHLER: {0}" -f $_.Exception.Message)
    $code = 1
}
finally {
    $hasher.Dispose()
}
exit $code
