# SDK-Kopie libs/pIO-IDF (setup.ps1, Schritt 7).
# Laden per Dot-Source NACH flat-yaml.ps1 und pio-pkg.ps1:
#   . (Join-Path $RepoRoot 'tools\ps\idf-sdk.ps1')
#
# Teilmenge (fest, nur ESP32 mit Flash-Modus dio), relativ zu <Framework>/tools/sdk/esp32:
#   include/, lib/, ld/, dio_qspi/   komplett
#   bin/bootloader_dio_40m.elf
#   sdkconfig
# Das Ziel spiegelt die Quelle: libs/pIO-IDF/<relativer Pfad>.
#
# Lockfiles im Ziel (eingecheckt, Quelle der Wahrheit):
#   VERSION.yaml  flaches YAML (flat-yaml.ps1): Herkunft der Kopie.
#   SHA256SUMS    sha256sum-Format "<64 hex klein><2 Leerzeichen><Pfad mit />",
#                 ordinal nach Pfad sortiert, ueber alle kopierten Dateien.
# Nicht zur Kopie gehoeren (und werden nie geloescht): VERSION.yaml, SHA256SUMS,
# BUILD.bazel, .gitignore auf oberster Ebene des Ziels.
#
# Sync-IdfSdk:
#   ohne -Update  Kopie gegen SHA256SUMS pruefen; fehlende/abweichende Dateien aus der
#                 Quelle neu kopieren (Quelle vorher gegen SHA256SUMS pruefen, danach
#                 erneut pruefen). Fehlende Lockfiles oder abweichende Herkunft: Fehler.
#   mit -Update   Teilmenge aus der Quelle kopieren/aktualisieren, nicht mehr dazu
#                 gehoerende Dateien im Ziel loeschen, Lockfiles neu schreiben.
# Binaergetreu (File.Copy), keine Aenderung an Zeilenenden oder BOM.
# Lauffaehig unter Windows PowerShell 5.1 und PowerShell 7, Meldungen nur ASCII.

$IdfSubtree = 'tools/sdk/esp32'
$IdfFlashVariant = 'dio_qspi'
$IdfCopyDirs = @('include', 'lib', 'ld', 'dio_qspi')
$IdfCopyFiles = @('bin/bootloader_dio_40m.elf', 'sdkconfig')
$IdfCopiedText = 'include/ lib/ ld/ dio_qspi/ bin/bootloader_dio_40m.elf sdkconfig'
$IdfKeepFiles = @('VERSION.yaml', 'SHA256SUMS', 'BUILD.bazel', '.gitignore')
$IdfVersionKeys = @('source', 'arduino_core', 'esp_idf', 'subtree', 'flash_variant', 'toolchain', 'copied')
# Dateinamen, die in Bazel ein (Sub-)Paket bzw. Repo begruenden und Globs abschneiden.
$IdfBazelMarkers = @('BUILD', 'BUILD.bazel', 'WORKSPACE', 'WORKSPACE.bazel', 'MODULE.bazel', 'REPO.bazel')

function Write-IdfStep {
    param([string]$Message)
    Write-Host "[setup] SDK: $Message"
}

function Format-IdfSeconds {
    param([System.Diagnostics.Stopwatch]$Watch)
    return [string]::Format([System.Globalization.CultureInfo]::InvariantCulture, '{0:0.0} s', $Watch.Elapsed.TotalSeconds)
}

function Format-IdfMB {
    param([long]$Bytes)
    return [string]::Format([System.Globalization.CultureInfo]::InvariantCulture, '{0:0.0} MB', ($Bytes / 1MB))
}

function Get-IdfFullDir {
    param([string]$Path)
    return [System.IO.Path]::GetFullPath($Path).TrimEnd('\', '/')
}

function ConvertTo-IdfNativePath {
    param([string]$Root, [string]$Rel)
    return (Join-Path $Root ($Rel.Replace('/', '\')))
}

# SHA-256 einer Datei als 64 Hex-Zeichen (klein). $Hasher: wiederverwendetes SHA256-Objekt.
function Get-IdfFileHash {
    param([string]$Path, $Hasher)
    $fs = [System.IO.File]::OpenRead($Path)
    try {
        $bytes = $Hasher.ComputeHash($fs)
    }
    finally {
        $fs.Dispose()
    }
    return ([System.BitConverter]::ToString($bytes)).Replace('-', '').ToLowerInvariant()
}

# Alle Dateien unter $Root\$StartRel (rekursiv) als relative Pfade mit / (relativ zu $Root).
# Bricht bei Links/Junctions ab (sie gehoeren weder in die Quelle noch ins Ziel).
function Get-IdfFilesBelow {
    param([string]$Root, [string]$StartRel = '')
    $result = New-Object System.Collections.Generic.List[string]
    $start = $Root
    if ($StartRel -ne '') { $start = ConvertTo-IdfNativePath -Root $Root -Rel $StartRel }
    $stack = New-Object System.Collections.Generic.Stack[string]
    $stack.Push($start)
    while ($stack.Count -gt 0) {
        $dir = New-Object System.IO.DirectoryInfo($stack.Pop())
        foreach ($e in $dir.GetFileSystemInfos()) {
            if (($e.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw "Link/Junction nicht erlaubt: $($e.FullName)"
            }
            if (($e.Attributes -band [System.IO.FileAttributes]::Directory) -ne 0) {
                $stack.Push($e.FullName)
            }
            else {
                $result.Add($e.FullName.Substring($Root.Length + 1).Replace('\', '/'))
            }
        }
    }
    $arr = $result.ToArray()
    [System.Array]::Sort($arr, [System.StringComparer]::Ordinal)
    return , $arr
}

# Relative Pfade der Teilmenge in der Quelle (<Framework>\tools\sdk\esp32), ordinal sortiert.
function Get-IdfSourceFiles {
    param([string]$SdkRoot)
    $list = New-Object System.Collections.Generic.List[string]
    foreach ($d in $IdfCopyDirs) {
        $dir = ConvertTo-IdfNativePath -Root $SdkRoot -Rel $d
        if (-not (Test-Path -LiteralPath $dir -PathType Container)) {
            throw "Ordner der SDK-Teilmenge fehlt in der Quelle: $dir"
        }
        foreach ($rel in (Get-IdfFilesBelow -Root $SdkRoot -StartRel $d)) { $list.Add($rel) }
    }
    foreach ($f in $IdfCopyFiles) {
        $p = ConvertTo-IdfNativePath -Root $SdkRoot -Rel $f
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) {
            throw "Datei der SDK-Teilmenge fehlt in der Quelle: $p"
        }
        $list.Add($f)
    }
    $arr = $list.ToArray()
    [System.Array]::Sort($arr, [System.StringComparer]::Ordinal)
    foreach ($rel in $arr) {
        if ($IdfKeepFiles -contains $rel) {
            throw "Quelle enthaelt eine Datei mit reserviertem Namen auf oberster Ebene: $rel"
        }
    }
    return , $arr
}

# Liest SHA256SUMS. Liefert ein Dictionary relativer Pfad -> Hash (Reihenfolge der Datei).
function Read-IdfSums {
    param([string]$Path)
    $lines = [System.IO.File]::ReadAllLines($Path, [System.Text.Encoding]::ASCII)
    $table = New-Object 'System.Collections.Generic.Dictionary[string,string]' ([System.StringComparer]::OrdinalIgnoreCase)
    for ($i = 0; $i -lt $lines.Length; $i++) {
        $line = $lines[$i]
        if ($line -eq '') { continue }
        $m = [regex]::Match($line, '^([0-9a-f]{64})  ([^\\:*?"<>|]+)$')
        if (-not $m.Success) {
            throw ("{0}, Zeile {1}: ungueltige Zeile (erwartet: <sha256>  <pfad>): {2}" -f $Path, ($i + 1), $line)
        }
        $rel = $m.Groups[2].Value
        if ($rel.StartsWith('/') -or ($rel -match '(^|/)\.\.?(/|$)')) {
            throw ("{0}, Zeile {1}: unzulaessiger Pfad '{2}'" -f $Path, ($i + 1), $rel)
        }
        if ($table.ContainsKey($rel)) {
            throw ("{0}, Zeile {1}: Pfad doppelt: {2}" -f $Path, ($i + 1), $rel)
        }
        $table.Add($rel, $m.Groups[1].Value)
    }
    if ($table.Count -eq 0) { throw "$Path ist leer" }
    return , $table
}

# Schreibt eine ASCII-Textdatei (LF, ohne BOM) nur, wenn sich der Inhalt aendert.
# Liefert $true, wenn geschrieben wurde.
function Write-IdfTextFile {
    param([string]$Path, [string]$Content)
    foreach ($ch in $Content.ToCharArray()) {
        if ([int]$ch -gt 127) { throw "Interner Fehler: Nicht-ASCII-Inhalt fuer $Path" }
    }
    $bytes = [System.Text.Encoding]::ASCII.GetBytes($Content)
    if (Test-Path -LiteralPath $Path -PathType Leaf) {
        $old = [System.IO.File]::ReadAllBytes($Path)
        if ($old.Length -eq $bytes.Length) {
            $same = $true
            for ($i = 0; $i -lt $old.Length; $i++) {
                if ($old[$i] -ne $bytes[$i]) { $same = $false; break }
            }
            if ($same) { return $false }
        }
    }
    [System.IO.File]::WriteAllBytes($Path, $bytes)
    return $true
}

# Prueft den Framework-Ordner gegen den Pin (package.json name/version, .piopm owner).
function Assert-IdfFrameworkPin {
    param([string]$FrameworkDir, [string]$Spec)
    $pin = Split-PioSpec -Spec $Spec
    $problem = Test-PioPackageDir -Dir $FrameworkDir -Pin $pin -ManifestName 'package.json'
    if ($null -ne $problem) {
        throw "Framework passt nicht zum Pin 'framework' ($Spec): $problem"
    }
}

# Versionen aus der Quelle: Arduino-Core (esp_arduino_version.h), ESP-IDF (tools/sdk/versions.txt).
function Get-IdfSourceVersions {
    param([string]$FrameworkDir)
    $hdr = Join-Path $FrameworkDir 'cores\esp32\esp_arduino_version.h'
    if (-not (Test-Path -LiteralPath $hdr -PathType Leaf)) { throw "Nicht gefunden: $hdr" }
    $text = [System.IO.File]::ReadAllText($hdr)
    $parts = @()
    foreach ($n in 'MAJOR', 'MINOR', 'PATCH') {
        $m = [regex]::Match($text, '(?m)^\s*#define\s+ESP_ARDUINO_VERSION_' + $n + '\s+([0-9]+)\s*$')
        if (-not $m.Success) { throw "ESP_ARDUINO_VERSION_$n nicht gefunden in $hdr" }
        $parts += $m.Groups[1].Value
    }
    $vt = Join-Path $FrameworkDir 'tools\sdk\versions.txt'
    if (-not (Test-Path -LiteralPath $vt -PathType Leaf)) { throw "Nicht gefunden: $vt" }
    $idf = $null
    foreach ($line in [System.IO.File]::ReadAllLines($vt)) {
        $m = [regex]::Match($line, '^esp-idf:\s*(\S.*?)\s*$')
        if ($m.Success) { $idf = $m.Groups[1].Value; break }
    }
    if ($null -eq $idf) { throw "Zeile 'esp-idf:' nicht gefunden in $vt" }
    if ($idf -match '[^\x20-\x7e]|"') { throw "Unerwartete Zeichen in der esp-idf-Version: $idf" }
    return [pscustomobject]@{
        ArduinoCore = ($parts -join '.')
        EspIdf      = $idf
    }
}

# Erwarteter Inhalt von VERSION.yaml (geordnet).
function Get-IdfExpectedVersion {
    param([hashtable]$Pins, $SourceVersions)
    $v = [ordered]@{}
    $v['source'] = $Pins['framework']
    $v['arduino_core'] = $SourceVersions.ArduinoCore
    $v['esp_idf'] = $SourceVersions.EspIdf
    $v['subtree'] = $IdfSubtree
    $v['flash_variant'] = $IdfFlashVariant
    $v['toolchain'] = $Pins['toolchain']
    $v['copied'] = $IdfCopiedText
    return $v
}

function Format-IdfVersionYaml {
    param($Expected)
    $lines = New-Object System.Collections.Generic.List[string]
    $lines.Add('# Herkunft der SDK-Kopie in libs/pIO-IDF (Lockfile, eingecheckt).')
    $lines.Add('# Erzeugt von "setup.ps1 -Update" - nicht von Hand aendern; Pruefsummen in SHA256SUMS.')
    $lines.Add('# Flaches YAML: nur key: "value" und #-Kommentare (tools/ps/flat-yaml.ps1).')
    $lines.Add('# source/toolchain: Pins aus tools/pio-pins.yaml; arduino_core aus')
    $lines.Add('# cores/esp32/esp_arduino_version.h, esp_idf aus tools/sdk/versions.txt.')
    $lines.Add('# copied: kopierte Teilmenge, relativ zu <Framework>/<subtree>.')
    foreach ($k in $Expected.Keys) {
        $lines.Add(('{0}: "{1}"' -f $k, $Expected[$k]))
    }
    return (($lines -join "`n") + "`n")
}

# Kopiert eine Datei binaergetreu (ueberschreibt, legt Ordner an).
function Copy-IdfFile {
    param([string]$From, [string]$To)
    $dir = Split-Path -Parent $To
    if (-not (Test-Path -LiteralPath $dir -PathType Container)) {
        [void][System.IO.Directory]::CreateDirectory($dir)
    }
    if (Test-Path -LiteralPath $To -PathType Leaf) {
        [System.IO.File]::SetAttributes($To, [System.IO.FileAttributes]::Normal)
    }
    [System.IO.File]::Copy($From, $To, $true)
    # Schreibschutz aus der Quelle nicht uebernehmen (sonst scheitert das naechste Ueberschreiben).
    $attr = [System.IO.File]::GetAttributes($To)
    if (($attr -band [System.IO.FileAttributes]::ReadOnly) -ne 0) {
        [System.IO.File]::SetAttributes($To, ($attr -bxor [System.IO.FileAttributes]::ReadOnly))
    }
}

function Format-IdfList {
    param([string[]]$Items, [int]$Max = 5)
    $shown = @($Items | Select-Object -First $Max)
    $text = $shown -join ', '
    if ($Items.Count -gt $Max) { $text += (', ... (insgesamt {0})' -f $Items.Count) }
    return $text
}

# Dateien im Ziel, die nicht zur Kopie gehoeren und keine reservierten Dateien sind.
function Get-IdfExtraFiles {
    param([string]$TargetDir, $Known)
    $extra = New-Object System.Collections.Generic.List[string]
    foreach ($rel in (Get-IdfFilesBelow -Root $TargetDir)) {
        if ($IdfKeepFiles -contains $rel) { continue }
        if (-not $Known.Contains($rel)) { $extra.Add($rel) }
    }
    return , $extra.ToArray()
}

function Remove-IdfEmptyDirs {
    param([string]$Root)
    $dirs = @(Get-ChildItem -LiteralPath $Root -Recurse -Directory -Force | Sort-Object { $_.FullName.Length } -Descending)
    $n = 0
    foreach ($d in $dirs) {
        if (@(Get-ChildItem -LiteralPath $d.FullName -Force).Count -eq 0) {
            Remove-Item -LiteralPath $d.FullName -Force
            $n++
        }
    }
    return $n
}

# Prueft die Lockfile-Herkunft gegen die erwarteten Werte. Wirft mit Hinweis auf -Update.
function Assert-IdfVersionFile {
    param([string]$Path, $Expected)
    $actual = Read-FlatYaml -Path $Path
    Assert-FlatYamlKeys -Table $actual -Keys $IdfVersionKeys -Path $Path
    $diffs = @()
    foreach ($k in $Expected.Keys) {
        if ([string]$actual[$k] -cne [string]$Expected[$k]) {
            $diffs += ("{0} = '{1}', erwartet '{2}'" -f $k, $actual[$k], $Expected[$k])
        }
    }
    foreach ($k in $actual.Keys) {
        if (-not $Expected.Contains($k)) { $diffs += "unbekannter Schluessel '$k'" }
    }
    if ($diffs.Count -gt 0) {
        throw ("{0} passt nicht zu Pins/Quelle: {1}. Bei gewollter Versionsaenderung die Lockfiles mit 'setup.ps1 -Update' neu erzeugen." -f $Path, ($diffs -join '; '))
    }
}

# Hauptfunktion. Liefert ein Objekt mit State (unveraendert|repariert|aktualisiert), Files, Bytes.
function Sync-IdfSdk {
    param(
        [Parameter(Mandatory = $true)][string]$FrameworkDir,
        [Parameter(Mandatory = $true)][string]$TargetDir,
        [Parameter(Mandatory = $true)][hashtable]$Pins,
        [switch]$Update
    )
    $FrameworkDir = Get-IdfFullDir $FrameworkDir
    $TargetDir = Get-IdfFullDir $TargetDir
    $sdkRoot = ConvertTo-IdfNativePath -Root $FrameworkDir -Rel $IdfSubtree
    $versionPath = Join-Path $TargetDir 'VERSION.yaml'
    $sumsPath = Join-Path $TargetDir 'SHA256SUMS'
    $hasher = [System.Security.Cryptography.SHA256]::Create()
    try {
        if ($Update) {
            return (Update-IdfSdk -FrameworkDir $FrameworkDir -SdkRoot $sdkRoot -TargetDir $TargetDir -Pins $Pins -Hasher $hasher -VersionPath $versionPath -SumsPath $sumsPath)
        }
        return (Test-IdfSdkCopy -FrameworkDir $FrameworkDir -SdkRoot $sdkRoot -TargetDir $TargetDir -Pins $Pins -Hasher $hasher -VersionPath $versionPath -SumsPath $sumsPath)
    }
    finally {
        $hasher.Dispose()
    }
}

# Normaler Lauf: pruefen, bei Bedarf reparieren.
function Test-IdfSdkCopy {
    param($FrameworkDir, $SdkRoot, $TargetDir, $Pins, $Hasher, $VersionPath, $SumsPath)

    $haveVersion = Test-Path -LiteralPath $VersionPath -PathType Leaf
    $haveSums = Test-Path -LiteralPath $SumsPath -PathType Leaf
    if (-not ($haveVersion -and $haveSums)) {
        throw ("Lockfiles fehlen in {0} (VERSION.yaml: {1}, SHA256SUMS: {2}). Mit 'setup.ps1 -Update' erzeugen." -f $TargetDir, $haveVersion, $haveSums)
    }
    $expected = Get-IdfExpectedVersion -Pins $Pins -SourceVersions (Get-IdfSourceVersions -FrameworkDir $FrameworkDir)
    Assert-IdfVersionFile -Path $VersionPath -Expected $expected
    Write-IdfStep ("VERSION.yaml passt zu den Pins (source {0}, ESP-IDF {1}, Arduino-Core {2})" -f $expected['source'], $expected['esp_idf'], $expected['arduino_core'])

    $sums = Read-IdfSums -Path $SumsPath
    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    $missing = New-Object System.Collections.Generic.List[string]
    $bad = New-Object System.Collections.Generic.List[string]
    [long]$bytes = 0
    foreach ($rel in $sums.Keys) {
        $p = ConvertTo-IdfNativePath -Root $TargetDir -Rel $rel
        if (-not [System.IO.File]::Exists($p)) { $missing.Add($rel); continue }
        $bytes += (New-Object System.IO.FileInfo($p)).Length
        if ((Get-IdfFileHash -Path $p -Hasher $Hasher) -cne $sums[$rel]) { $bad.Add($rel) }
    }
    $watch.Stop()
    Write-IdfStep ("Pruefung gegen SHA256SUMS: {0} Dateien, {1} gehasht in {2}; fehlend {3}, abweichend {4}" -f $sums.Count, (Format-IdfMB $bytes), (Format-IdfSeconds $watch), $missing.Count, $bad.Count)

    if (Test-Path -LiteralPath $TargetDir -PathType Container) {
        $known = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::OrdinalIgnoreCase)
        foreach ($k in $sums.Keys) { [void]$known.Add($k) }
        $extra = Get-IdfExtraFiles -TargetDir $TargetDir -Known $known
        if ($extra.Count -gt 0) {
            Write-IdfStep ("WARNUNG: {0} Datei(en) im Ziel stehen nicht in SHA256SUMS (bleiben liegen; 'setup.ps1 -Update' entfernt sie): {1}" -f $extra.Count, (Format-IdfList -Items $extra))
        }
    }

    $todo = @($missing.ToArray()) + @($bad.ToArray())
    if ($todo.Count -eq 0) {
        Write-IdfStep "unveraendert: $TargetDir"
        return [pscustomobject]@{ State = 'unveraendert'; Files = $sums.Count; Bytes = $bytes }
    }
    if ($bad.Count -gt 0) { Write-IdfStep ("abweichend: {0}" -f (Format-IdfList -Items $bad.ToArray())) }
    if ($missing.Count -gt 0) { Write-IdfStep ("fehlend: {0}" -f (Format-IdfList -Items $missing.ToArray())) }

    # Quelle pruefen, bevor irgendetwas ueberschrieben wird.
    Assert-IdfFrameworkPin -FrameworkDir $FrameworkDir -Spec $Pins['framework']
    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    $srcBad = New-Object System.Collections.Generic.List[string]
    [long]$srcBytes = 0
    foreach ($rel in $todo) {
        $p = ConvertTo-IdfNativePath -Root $SdkRoot -Rel $rel
        if (-not [System.IO.File]::Exists($p)) { $srcBad.Add("$rel (fehlt)"); continue }
        $srcBytes += (New-Object System.IO.FileInfo($p)).Length
        if ((Get-IdfFileHash -Path $p -Hasher $Hasher) -cne $sums[$rel]) { $srcBad.Add($rel) }
    }
    $watch.Stop()
    Write-IdfStep ("Quelle geprueft: {0} Dateien, {1} in {2}; abweichend {3}" -f $todo.Count, (Format-IdfMB $srcBytes), (Format-IdfSeconds $watch), $srcBad.Count)
    if ($srcBad.Count -gt 0) {
        throw ("Die Quelle {0} weicht in {1} Datei(en) von SHA256SUMS ab: {2}. Nichts kopiert. Passt das Framework nicht mehr zu den Lockfiles, mit 'setup.ps1 -Update' neu erzeugen." -f $SdkRoot, $srcBad.Count, (Format-IdfList -Items $srcBad.ToArray()))
    }

    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    foreach ($rel in $todo) {
        Copy-IdfFile -From (ConvertTo-IdfNativePath -Root $SdkRoot -Rel $rel) -To (ConvertTo-IdfNativePath -Root $TargetDir -Rel $rel)
    }
    $watch.Stop()
    Write-IdfStep ("{0} Datei(en) kopiert ({1}) in {2}" -f $todo.Count, (Format-IdfMB $srcBytes), (Format-IdfSeconds $watch))

    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    $still = New-Object System.Collections.Generic.List[string]
    foreach ($rel in $todo) {
        $p = ConvertTo-IdfNativePath -Root $TargetDir -Rel $rel
        if ((-not [System.IO.File]::Exists($p)) -or ((Get-IdfFileHash -Path $p -Hasher $Hasher) -cne $sums[$rel])) { $still.Add($rel) }
    }
    $watch.Stop()
    if ($still.Count -gt 0) {
        throw ("Nach dem Kopieren weichen {0} Datei(en) weiter von SHA256SUMS ab: {1}" -f $still.Count, (Format-IdfList -Items $still.ToArray()))
    }
    Write-IdfStep ("repariert und erneut geprueft ({0} Dateien in {1}): {2}" -f $todo.Count, (Format-IdfSeconds $watch), $TargetDir)
    return [pscustomobject]@{ State = 'repariert'; Files = $sums.Count; Bytes = $bytes + $srcBytes }
}

# -Update: Teilmenge kopieren/aktualisieren, Stale-Dateien loeschen, Lockfiles schreiben.
function Update-IdfSdk {
    param($FrameworkDir, $SdkRoot, $TargetDir, $Pins, $Hasher, $VersionPath, $SumsPath)

    Assert-IdfFrameworkPin -FrameworkDir $FrameworkDir -Spec $Pins['framework']
    $expected = Get-IdfExpectedVersion -Pins $Pins -SourceVersions (Get-IdfSourceVersions -FrameworkDir $FrameworkDir)
    Write-IdfStep ("Update aus {0} (source {1}, ESP-IDF {2}, Arduino-Core {3})" -f $SdkRoot, $expected['source'], $expected['esp_idf'], $expected['arduino_core'])

    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    $files = Get-IdfSourceFiles -SdkRoot $SdkRoot
    $markers = @($files | Where-Object { $IdfBazelMarkers -contains ($_.Split('/')[-1]) })
    if ($markers.Count -gt 0) {
        Write-IdfStep ("WARNUNG: Bazel-Paketdateien in der Quelle (schneiden Globs ab): {0}" -f ($markers -join ', '))
    }
    $srcHash = New-Object 'System.Collections.Generic.Dictionary[string,string]' ([System.StringComparer]::OrdinalIgnoreCase)
    [long]$bytes = 0
    foreach ($rel in $files) {
        $p = ConvertTo-IdfNativePath -Root $SdkRoot -Rel $rel
        $bytes += (New-Object System.IO.FileInfo($p)).Length
        $srcHash.Add($rel, (Get-IdfFileHash -Path $p -Hasher $Hasher))
    }
    $watch.Stop()
    Write-IdfStep ("Quelle gehasht: {0} Dateien, {1} in {2}" -f $files.Count, (Format-IdfMB $bytes), (Format-IdfSeconds $watch))

    if (-not (Test-Path -LiteralPath $TargetDir -PathType Container)) {
        [void][System.IO.Directory]::CreateDirectory($TargetDir)
    }

    # Kopieren, wo das Ziel fehlt oder abweicht.
    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    $copied = New-Object System.Collections.Generic.List[string]
    [long]$copiedBytes = 0
    foreach ($rel in $files) {
        $to = ConvertTo-IdfNativePath -Root $TargetDir -Rel $rel
        if ([System.IO.File]::Exists($to) -and ((Get-IdfFileHash -Path $to -Hasher $Hasher) -ceq $srcHash[$rel])) { continue }
        $from = ConvertTo-IdfNativePath -Root $SdkRoot -Rel $rel
        Copy-IdfFile -From $from -To $to
        $copied.Add($rel)
        $copiedBytes += (New-Object System.IO.FileInfo($to)).Length
    }
    $watch.Stop()
    Write-IdfStep ("Ziel abgeglichen in {0}: {1} Datei(en) kopiert ({2}), {3} unveraendert" -f (Format-IdfSeconds $watch), $copied.Count, (Format-IdfMB $copiedBytes), ($files.Count - $copied.Count))

    # Stale-Dateien entfernen.
    $known = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::OrdinalIgnoreCase)
    foreach ($rel in $files) { [void]$known.Add($rel) }
    $stale = Get-IdfExtraFiles -TargetDir $TargetDir -Known $known
    foreach ($rel in $stale) {
        $p = ConvertTo-IdfNativePath -Root $TargetDir -Rel $rel
        [System.IO.File]::SetAttributes($p, [System.IO.FileAttributes]::Normal)
        [System.IO.File]::Delete($p)
    }
    $emptyDirs = Remove-IdfEmptyDirs -Root $TargetDir
    if ($stale.Count -gt 0) {
        Write-IdfStep ("entfernt (gehoeren nicht mehr zur Teilmenge): {0} Datei(en), {1} leere Ordner: {2}" -f $stale.Count, $emptyDirs, (Format-IdfList -Items $stale))
    }

    # Kopierte Dateien nachpruefen.
    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    foreach ($rel in $copied) {
        $p = ConvertTo-IdfNativePath -Root $TargetDir -Rel $rel
        if ((Get-IdfFileHash -Path $p -Hasher $Hasher) -cne $srcHash[$rel]) {
            throw "Kopie weicht von der Quelle ab: $p"
        }
    }
    $watch.Stop()
    if ($copied.Count -gt 0) {
        Write-IdfStep ("{0} kopierte Datei(en) nachgeprueft in {1}" -f $copied.Count, (Format-IdfSeconds $watch))
    }

    # Lockfiles.
    $sb = New-Object System.Text.StringBuilder
    foreach ($rel in $files) {
        [void]$sb.Append($srcHash[$rel]).Append('  ').Append($rel).Append("`n")
    }
    $sumsWritten = Write-IdfTextFile -Path $SumsPath -Content $sb.ToString()
    $versionWritten = Write-IdfTextFile -Path $VersionPath -Content (Format-IdfVersionYaml -Expected $expected)
    $state = 'unveraendert'
    if ($copied.Count -gt 0 -or $stale.Count -gt 0 -or $sumsWritten -or $versionWritten) { $state = 'aktualisiert' }
    Write-IdfStep ("Lockfiles: SHA256SUMS {0}, VERSION.yaml {1}; Kopie {2}: {3} Dateien, {4}" -f
        $(if ($sumsWritten) { 'geschrieben' } else { 'unveraendert' }),
        $(if ($versionWritten) { 'geschrieben' } else { 'unveraendert' }),
        $state, $files.Count, (Format-IdfMB $bytes))
    return [pscustomobject]@{ State = $state; Files = $files.Count; Bytes = $bytes }
}
