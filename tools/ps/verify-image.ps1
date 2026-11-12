<#
.SYNOPSIS
    Vergleicht die Images von //src:image mit der PlatformIO-Referenz (T8).

.DESCRIPTION
    Prueft die vier Dateien, die "bz build //src:image" erzeugt
    (Standard: <Repo>\bazel-bin\src\image):

    - bootloader.bin, partitions.bin, boot_app0.bin: SHA-256 und Groesse muessen
      exakt den Referenzwerten in tools\ref-pio\artifacts\sha256.txt entsprechen
      (erster Block, proj1). Diese Dateien sind pfadunabhaengig.
    - firmware.bin: maskierter Vergleich gegen
      tools\ref-pio\artifacts\firmware_masked_sha256.txt. Vor dem Hashen werden die
      65 vom ELF-Hash abhaengigen Bytes auf 0 gesetzt: [0xb0,0xd0) (SHA-256 des ELF,
      esptool --elf-sha256-offset 0xb0) und die letzten 33 Bytes (Pruefsummenbyte plus
      angehaengter Image-Hash; bei 267552 Byte [0x414ff,0x41520)).

    Der maskierte Firmware-Hash gilt nur fuer einen Build mit dem Framework-Pfad der
    Referenz (C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32;
    __FILE__-Strings im Image, E16) und mit dem Referenz-Sketch als src/main.cpp.
    Weicht nur firmware.bin ab, meldet das Skript darum eine Warnung mit Hinweis und
    endet mit Exit 0; mit -Strict ist das ein Fehler (Exit 1).

    Exit-Code: 0 = alles gleich (oder nur firmware.bin abweichend, ohne -Strict);
               1 = bootloader/partitions/boot_app0 abweichend, Datei fehlt,
                   Referenzdatei unlesbar, oder (mit -Strict) firmware.bin abweichend.

    Das Skript liest nur; es schreibt nichts. Lauffaehig unter Windows PowerShell 5.1
    und PowerShell 7.

.PARAMETER BinDir
    Ordner mit bootloader.bin, partitions.bin, boot_app0.bin und firmware.bin.
    Standard: <Repo>\bazel-bin\src\image.

.PARAMETER Strict
    Abweichung von firmware.bin ist ein Fehler (Exit 1) statt einer Warnung.

.EXAMPLE
    bz build //src:image
    pwsh -NoProfile -File tools\ps\verify-image.ps1
    powershell -NoProfile -ExecutionPolicy Bypass -File tools\ps\verify-image.ps1 -Strict
#>
[CmdletBinding()]
param(
    [string]$BinDir = '',
    [switch]$Strict
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2.0

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if ([string]::IsNullOrEmpty($BinDir)) {
    $BinDir = Join-Path $repoRoot 'bazel-bin\src\image'
}
$refFile = Join-Path $repoRoot 'tools\ref-pio\artifacts\sha256.txt'
$maskedFile = Join-Path $repoRoot 'tools\ref-pio\artifacts\firmware_masked_sha256.txt'

# Bytes, die vom ELF-Hash abhaengen (s. firmware_masked_sha256.txt).
$elfHashStart = 0xb0
$elfHashEnd = 0xd0
$tailLength = 33

function Write-Msg {
    param([string]$Level, [string]$Text)
    $color = 'Gray'
    if ($Level -eq 'OK') { $color = 'Green' }
    elseif ($Level -eq 'WARNUNG') { $color = 'Yellow' }
    elseif ($Level -eq 'FEHLER') { $color = 'Red' }
    Write-Host ('[verify-image] {0,-7} {1}' -f $Level, $Text) -ForegroundColor $color
}

function Get-Sha256Hex {
    param([byte[]]$Bytes)
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $hash = $sha.ComputeHash($Bytes)
    }
    finally {
        $sha.Dispose()
    }
    return (($hash | ForEach-Object { $_.ToString('x2') }) -join '')
}

# Liest "sha256  bytes  name  source"-Zeilen; erste Zeile je Name gewinnt.
function Read-RefHashes {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "Referenzdatei fehlt: $Path"
    }
    $table = @{}
    foreach ($line in [System.IO.File]::ReadAllLines($Path)) {
        $m = [regex]::Match($line, '^\s*([0-9a-fA-F]{64})\s+([0-9]+)\s+(\S+)')
        if (-not $m.Success) { continue }
        $name = $m.Groups[3].Value
        if ($table.ContainsKey($name)) { continue }
        $table[$name] = [pscustomobject]@{
            Sha256 = $m.Groups[1].Value.ToLowerInvariant()
            Size   = [long]$m.Groups[2].Value
        }
    }
    return $table
}

function Read-ImageFile {
    param([string]$Name)
    $p = Join-Path $BinDir $Name
    if (-not (Test-Path -LiteralPath $p -PathType Leaf)) {
        return $null
    }
    return , [System.IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $p).ProviderPath)
}

$errors = 0
$warnings = 0

try {
    $ref = Read-RefHashes -Path $refFile
    $masked = Read-RefHashes -Path $maskedFile
    foreach ($n in @('bootloader.bin', 'partitions.bin', 'boot_app0.bin')) {
        if (-not $ref.ContainsKey($n)) { throw "Kein Eintrag fuer $n in $refFile" }
    }
    if (-not $masked.ContainsKey('firmware.bin')) { throw "Kein Eintrag fuer firmware.bin in $maskedFile" }
}
catch {
    Write-Msg 'FEHLER' $_.Exception.Message
    exit 1
}

Write-Msg 'INFO' ("Images: {0}" -f $BinDir)
if (-not (Test-Path -LiteralPath $BinDir -PathType Container)) {
    Write-Msg 'FEHLER' ("Ordner fehlt: {0}. Zuerst 'bz build //src:image' ausfuehren." -f $BinDir)
    exit 1
}

# 1) Pfadunabhaengige Dateien: exakt gleich.
foreach ($n in @('bootloader.bin', 'partitions.bin', 'boot_app0.bin')) {
    $bytes = Read-ImageFile -Name $n
    if ($null -eq $bytes) {
        Write-Msg 'FEHLER' ("{0} fehlt in {1}. Zuerst 'bz build //src:image' ausfuehren." -f $n, $BinDir)
        $errors++
        continue
    }
    $hash = Get-Sha256Hex -Bytes $bytes
    $exp = $ref[$n]
    if (($hash -eq $exp.Sha256) -and ($bytes.Length -eq $exp.Size)) {
        Write-Msg 'OK' ("{0,-15} {1} ({2} Byte) = Referenz" -f $n, $hash, $bytes.Length)
    }
    else {
        Write-Msg 'FEHLER' ("{0,-15} {1} ({2} Byte), Referenz {3} ({4} Byte)" -f $n, $hash, $bytes.Length, $exp.Sha256, $exp.Size)
        $errors++
    }
}

# 2) firmware.bin: maskiert vergleichen.
$fw = Read-ImageFile -Name 'firmware.bin'
if ($null -eq $fw) {
    Write-Msg 'FEHLER' ("firmware.bin fehlt in {0}. Zuerst 'bz build //src:image' ausfuehren." -f $BinDir)
    $errors++
}
else {
    $exp = $masked['firmware.bin']
    $rawHash = Get-Sha256Hex -Bytes $fw
    $mismatch = $null
    if ($fw.Length -ne $exp.Size) {
        $mismatch = ("Groesse {0} Byte, Referenz {1} Byte" -f $fw.Length, $exp.Size)
    }
    elseif ($fw.Length -lt ($elfHashEnd + $tailLength)) {
        $mismatch = ("Datei zu kurz ({0} Byte)" -f $fw.Length)
    }
    else {
        $copy = [byte[]]$fw.Clone()
        for ($i = $elfHashStart; $i -lt $elfHashEnd; $i++) { $copy[$i] = 0 }
        for ($i = $copy.Length - $tailLength; $i -lt $copy.Length; $i++) { $copy[$i] = 0 }
        $mHash = Get-Sha256Hex -Bytes $copy
        if ($mHash -ne $exp.Sha256) {
            $mismatch = ("maskiert {0}, Referenz {1}" -f $mHash, $exp.Sha256)
        }
    }
    $maskText = ("Maske [0x{0:x},0x{1:x}) und [0x{2:x},0x{3:x})" -f $elfHashStart, $elfHashEnd, ($fw.Length - $tailLength), $fw.Length)
    if ($null -eq $mismatch) {
        Write-Msg 'OK' ("{0,-15} maskiert = Referenz ({1} Byte, {2}; roh {3})" -f 'firmware.bin', $fw.Length, $maskText, $rawHash)
    }
    else {
        $level = 'WARNUNG'
        if ($Strict) { $level = 'FEHLER' }
        Write-Msg $level ("{0,-15} weicht ab: {1} (roh {2})" -f 'firmware.bin', $mismatch, $rawHash)
        Write-Msg 'HINWEIS' 'Der maskierte Firmware-Hash gilt nur fuer einen Build mit dem Framework-Pfad'
        Write-Msg 'HINWEIS' 'der Referenz (C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32,'
        Write-Msg 'HINWEIS' '__FILE__-Strings im Image, E16) und dem Referenz-Sketch als src/main.cpp.'
        Write-Msg 'HINWEIS' 'Anderer Pfad oder geaenderte Quellen -> Abweichung erwartet.'
        if ($Strict) { $errors++ } else { $warnings++ }
    }
}

if ($errors -gt 0) {
    Write-Msg 'FEHLER' ("{0} Fehler, {1} Warnung(en)." -f $errors, $warnings)
    exit 1
}
if ($warnings -gt 0) {
    Write-Msg 'WARNUNG' ("0 Fehler, {0} Warnung(en) (mit -Strict waere das ein Fehler)." -f $warnings)
    exit 0
}
Write-Msg 'OK' 'Alle vier Images entsprechen der PlatformIO-Referenz.'
exit 0
