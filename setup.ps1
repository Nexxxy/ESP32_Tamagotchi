<#
.SYNOPSIS
    Richtet den Rechner fuer den Bazel-Build ein (Werkzeuge und SDK-Kopie).

.DESCRIPTION
    Idempotent. Schritte:
      1. Bazel-Pins lesen (.bazelversion, tools/bazel-pins.yaml) und abgleichen.
      2. Portables Bazel nach tools/bazel/bazel.exe laden (SHA-256 gepinnt) oder
         ein vorhandenes pruefen (Hash und "bazel --version").
      3. PlatformIO-Home und penv pruefen (python.exe, pio.exe).
      4. Gepinnte PlatformIO-Pakete aus tools/pio-pins.yaml ueber die Version in
         package.json/platform.json finden (nie ueber Ordnernamen); fehlende per
         "pio pkg install -g --skip-dependencies" nachinstallieren.
      5. Gegenproben: gcc --version, esptool.py version, python --version, pio --version.
      6. PC-Compiler (MSYS2-GCC, tools/ps/host-gcc.ps1) fuer PC-Programme (Simulator,
         Tests) suchen: -Msys2Root bzw. MSYS2_ROOT, sonst Registry (Deinstallations-
         Eintrag MSYS2), g++/gcc im PATH (in ucrt64\bin bzw. mingw64\bin),
         <Laufwerk>:\msys64; je MSYS2-Ordner bevorzugt ucrt64, sonst mingw64. Pruefen:
         g++ -dumpmachine = x86_64-w64-mingw32, Hauptversion >= gcc_min_major aus
         tools/host-pins.yaml, Testprogramm statisch bauen und ohne MSYS2 im PATH
         ausfuehren. Ergebnis: HOST_CC_DIR (z. B. <MSYS2>\ucrt64) und HOST_CC_BIN.
         Fehlt der Compiler, bricht setup.ps1 mit Anleitung ab (.env.local.ps1 bleibt).
      7. COM-Port erkennen (tools/ps/esp-port.ps1): genau eine angeschlossene CH340-
         USB-UART-Bridge (VID 1A86, PID 7523) -> ESP_PORT = ihr COM-Port (fuer
         "bz run //src:flash" und "//src:monitor"). Bei keinem oder mehreren Geraeten
         kein ESP_PORT, nur ein Hinweis (beim Flashen dann --port COMn angeben). Liest
         nur die Geraeteliste von Windows, oeffnet keinen Port. ESP_PORT ist optional.
     7b. debugMonitor (optional, tools/ps/dbgmon-env.ps1): Ordner des debugMonitors suchen
         (-DbgmonRoot, sonst DBGMON_ROOT, sonst der Ordner "debugMonitor" neben diesem Repo;
         Standard D:\projekte\arduino\debugMonitor) und als DBGMON_ROOT festhalten, wenn
         <Ordner>\.venv\Scripts\dbgmon.exe existiert (oder ein uv-Projekt mit src\dbgmon).
         Fehlt er, nur ein Hinweis, kein Abbruch (Build und Flash laufen ohne ihn).
         Aufruf von dbgmon danach ueber tools\ps\dbgmon.ps1. Startet nichts, fragt nichts ab.
      8. .env.local.ps1 (pc-spezifische Pfade ESP_* und HOST_CC_*, ggf. ESP_PORT und
         DBGMON_ROOT, dazu APP_WLAN_STATUS) schreiben, nur wenn sich der Inhalt aendert.
         APP_WLAN_STATUS (enabled/disabled) ist der WLAN-Schalter dieses Rechners: gilt
         -WlanStatus, sonst der vorhandene Wert der Datei, sonst enabled.
      9. SDK-Kopie libs/pIO-IDF (tools/ps/idf-sdk.ps1): Teilmenge von
         <Framework>/tools/sdk/esp32 (include, lib, ld, dio_qspi, bootloader_dio_40m.elf,
         sdkconfig). Ohne -Update: gegen die Lockfiles VERSION.yaml/SHA256SUMS pruefen,
         fehlende oder abweichende Dateien aus der (vorher geprueften) Quelle ergaenzen.
         Mit -Update: Teilmenge abgleichen, Ueberzaehliges loeschen, Lockfiles neu schreiben.
     10. Bazel-Abhaengigkeiten vendoren (tools/ps/bazel-vendor.ps1): "bz vendor //..."
         legt die Fremd-Repos aus dem Bazel Central Registry (rules_cc, platforms, ...)
         und die Registry-Dateien unter vendor/ ab (git-ignoriert, ca. 80 MB, .bazelrc:
         --vendor_dir=vendor); danach baut Bazel ohne Netz. Eingecheckt ist nur
         vendor/VENDOR.bazel; sie legt fest, was nicht vendort wird (Pflicht, sonst
         kaemen die PlatformIO-Repos ins Repo). Ist vendor/ aktuell, laedt Bazel nichts und
         aendert keine Datei; sonst laedt es Fehlendes in der gelockten Version nach
         (Netz noetig). Ohne -Update mit --lockfile_mode=error: passt MODULE.bazel.lock
         nicht zu MODULE.bazel, bricht der Schritt mit Hinweis auf -Update ab.
     11. uv und Analyse-Projekt (tools/ps/uv-env.ps1): portables uv laut tools/uv-pins.yaml
         nach tools/uv/ laden (ZIP, SHA-256 gepinnt, Gegenprobe "uv --version"), das
         gepinnte Python (python_version, exakt mit Patch) projektlokal nach
         tools/uv/python installieren (kein System-Python, keine Registry-Eintraege) und
         "uv sync" fuer helper/analysis ausfuehren (venv helper/analysis/.venv, nur
         Standardbibliothek). Ohne -Update mit --locked: passt helper/analysis/uv.lock
         nicht zu pyproject.toml, bricht der Schritt mit Hinweis auf -Update ab.
         Gegenprobe: Python-Version im Projekt-venv. Netz nur beim ersten Lauf.

    Startet in Schritt 10 den Bazel-Server (ueber bz). Fuehrt nie "pio upgrade",
    "pio pkg update" oder "pio system prune" aus; installiert nichts in MSYS2 und
    nichts global (uv, Python und Cache liegen in tools/uv/).

.PARAMETER Msys2Root
    MSYS2-Ordner (z. B. C:\msys64) oder direkt dessen Umgebung (z. B. C:\msys64\ucrt64)
    fuer den PC-Compiler (Schritt 6). Ohne Angabe gilt die Umgebungsvariable MSYS2_ROOT,
    sonst wird gesucht. Ein angegebener Ordner ohne geeigneten GCC ist ein Fehler.

.PARAMETER Update
    SDK-Kopie aus dem gepinnten Framework neu abgleichen und die Lockfiles
    libs/pIO-IDF/VERSION.yaml und SHA256SUMS neu erzeugen (nach einer Pin-Aenderung).
    Ausserdem darf "bz vendor" MODULE.bazel.lock aktualisieren und vendor/ neu
    vendoren (nach einer Aenderung an MODULE.bazel). MODULE.bazel.lock einchecken;
    vendor/ ist git-ignoriert und wird nicht eingecheckt. Ausserdem darf "uv sync"
    helper/analysis/uv.lock aktualisieren (nach einer Aenderung an pyproject.toml).

.PARAMETER DbgmonRoot
    Ordner des debugMonitors (Schritt 7b), z. B. D:\projekte\arduino\debugMonitor. Ohne
    Angabe gilt die Umgebungsvariable DBGMON_ROOT, sonst der Ordner "debugMonitor" neben
    diesem Repo. Ein unbrauchbarer Ordner ist nur ein Hinweis, kein Fehler.

.PARAMETER WlanStatus
    WLAN switch of this machine (enabled, disabled, also 1 or 0; written to .env.local.ps1 as
    APP_WLAN_STATUS, step 8). WLAN is only used to fetch the NTP time when the RTC is missing
    or invalid, and for "time ntp". Without the parameter the value already in .env.local.ps1
    is kept; without any value it is enabled.

.EXAMPLE
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\setup.ps1
.EXAMPLE
    pwsh -NoProfile -File .\setup.ps1 -Update
.EXAMPLE
    pwsh -NoProfile -File .\setup.ps1 -Msys2Root D:\tools\msys64
.EXAMPLE
    pwsh -NoProfile -File .\setup.ps1 -DbgmonRoot D:\tools\debugMonitor
#>
[CmdletBinding()]
param(
    [switch]$Update,
    [string]$Msys2Root,
    [string]$DbgmonRoot,
    [ValidateSet('enabled', 'disabled', '1', '0')]
    [string]$WlanStatus
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$RepoRoot = $PSScriptRoot
. (Join-Path $RepoRoot 'tools\ps\flat-yaml.ps1')
. (Join-Path $RepoRoot 'tools\ps\pio-pkg.ps1')
. (Join-Path $RepoRoot 'tools\ps\tool-check.ps1')
. (Join-Path $RepoRoot 'tools\ps\idf-sdk.ps1')
. (Join-Path $RepoRoot 'tools\ps\esp-port.ps1')
. (Join-Path $RepoRoot 'tools\ps\bazel-vendor.ps1')
. (Join-Path $RepoRoot 'tools\ps\host-gcc.ps1')
. (Join-Path $RepoRoot 'tools\ps\uv-env.ps1')
. (Join-Path $RepoRoot 'tools\ps\dbgmon-env.ps1')

# ---------------------------------------------------------------------------
# Hilfsfunktionen
# ---------------------------------------------------------------------------

function Write-Step {
    param([string]$Message)
    Write-Host "[setup] $Message"
}

# Invoke-Tool, Assert-ToolOutput, Test-BazelVersion, Assert-GccVersion und
# Assert-PythonVersion liegen in tools\ps\tool-check.ps1 (gemeinsam mit start_env.ps1).

function Get-Sha256 {
    param([Parameter(Mandatory = $true)][string]$Path)
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

# Read-JsonFile, Get-JsonProperty, Split-PioSpec, Test-PioPackageDir und
# Find-PioPackage liegen in tools\ps\pio-pkg.ps1 (gemeinsam mit start_env.ps1).

function Assert-Path {
    param([string]$Path, [string]$What, [switch]$Directory)
    $type = 'Leaf'
    if ($Directory) { $type = 'Container' }
    if (-not (Test-Path -LiteralPath $Path -PathType $type)) {
        throw "$What nicht gefunden: $Path"
    }
}

# Prueft eine bazel.exe: Hash und Ausgabe von "bazel --version" (reiner Client-Aufruf).
# Liefert $null bei Erfolg, sonst eine Begruendung.
function Test-BazelBinary {
    param([string]$Path, [string]$Sha256, [string]$Version)
    $actual = Get-Sha256 -Path $Path
    if ($actual -ne $Sha256) {
        return "SHA-256 weicht ab (ist $actual, Pin $Sha256)"
    }
    return (Test-BazelVersion -Path $Path -Version $Version)
}

# Schreibt eine Textdatei nur, wenn sich der Inhalt aendert. ASCII-Inhalt ohne BOM;
# enthaelt der Inhalt Nicht-ASCII (z. B. Umlaut im Benutzernamen), UTF-8 mit BOM,
# damit Windows PowerShell 5.1 die Datei korrekt liest. Liefert $true, wenn geschrieben.
function Write-FileIfChanged {
    param([string]$Path, [string]$Content)
    $isAscii = $true
    foreach ($ch in $Content.ToCharArray()) {
        if ([int]$ch -gt 127) { $isAscii = $false; break }
    }
    $encoding = New-Object System.Text.UTF8Encoding($false)
    $preamble = [byte[]]@()
    if (-not $isAscii) { $preamble = [byte[]](0xEF, 0xBB, 0xBF) }
    $bytes = [byte[]]($preamble + $encoding.GetBytes($Content))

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

function ConvertTo-PsLiteral {
    param([string]$Value)
    return "'" + $Value.Replace("'", "''") + "'"
}

# Normalises a WLAN switch value (enabled/disabled/1/0, case-insensitive, blanks ignored)
# to 'enabled' or 'disabled'. Returns $null for anything else.
function ConvertTo-WlanStatus {
    param([string]$Value)
    if ($null -eq $Value) { return $null }
    switch ($Value.Trim().ToLowerInvariant()) {
        { $_ -eq 'enabled' -or $_ -eq '1' } { return 'enabled' }
        { $_ -eq 'disabled' -or $_ -eq '0' } { return 'disabled' }
        default { return $null }
    }
}

# Value of APP_WLAN_STATUS (per-machine WLAN switch, read by tools/config/local_config.bzl):
# 1. explicit -WlanStatus, 2. the value already in .env.local.ps1 (kept across setup runs),
# 3. 'enabled'. An unusable value in the file is reported and replaced by 'enabled'.
function Resolve-WlanStatus {
    param([string]$Explicit, [string]$EnvFile)
    if (-not [string]::IsNullOrWhiteSpace($Explicit)) {
        $status = ConvertTo-WlanStatus -Value $Explicit
        if ($null -eq $status) { throw "Invalid -WlanStatus '$Explicit' (allowed: enabled, disabled, 1, 0)" }
        return $status
    }
    if (Test-Path -LiteralPath $EnvFile -PathType Leaf) {
        foreach ($line in [System.IO.File]::ReadAllLines($EnvFile)) {
            $m = [regex]::Match($line, '^\s*\$env:APP_WLAN_STATUS\s*=\s*(?:''([^'']*)''|"([^"]*)"|(\S+))\s*(?:#.*)?$')
            if (-not $m.Success) { continue }
            $raw = $m.Groups[1].Value + $m.Groups[2].Value + $m.Groups[3].Value
            $status = ConvertTo-WlanStatus -Value $raw
            if ($null -ne $status) { return $status }
            $msg = "[setup] WARNING: APP_WLAN_STATUS '$raw' in .env.local.ps1 is invalid (allowed: enabled, disabled, 1, 0); using 'enabled'."
            Write-Host $msg -ForegroundColor Yellow
        }
    }
    return 'enabled'
}

# ---------------------------------------------------------------------------
# Schritte
# ---------------------------------------------------------------------------

function Get-BazelPins {
    $pinPath = Join-Path $RepoRoot 'tools\bazel-pins.yaml'
    $pins = Read-FlatYaml -Path $pinPath
    Assert-FlatYamlKeys -Table $pins -Keys @('bazel_version', 'bazel_sha256', 'bazel_url_template') -Path $pinPath

    $versionFile = Join-Path $RepoRoot '.bazelversion'
    Assert-Path -Path $versionFile -What '.bazelversion'
    $raw = [System.IO.File]::ReadAllText($versionFile).Trim()
    if (-not ($raw -match '^[0-9A-Za-z.\-]+$')) {
        throw ".bazelversion muss genau eine Versionszeile enthalten, gefunden: '$raw'"
    }
    if ($raw -cne $pins['bazel_version']) {
        throw (".bazelversion ({0}) und bazel_version in {1} ({2}) stimmen nicht ueberein" -f $raw, $pinPath, $pins['bazel_version'])
    }
    $sha = $pins['bazel_sha256'].ToLowerInvariant()
    if (-not ($sha -match '^[0-9a-f]{64}$')) {
        throw "bazel_sha256 in $pinPath ist kein SHA-256-Hexwert: '$($pins['bazel_sha256'])'"
    }
    return [pscustomobject]@{
        Version = $raw
        Sha256  = $sha
        Url     = $pins['bazel_url_template'].Replace('{version}', $raw)
    }
}

function Install-Bazel {
    param($Pins)
    $bazelDir = Join-Path $RepoRoot 'tools\bazel'
    $bazelExe = Join-Path $bazelDir 'bazel.exe'

    if (Test-Path -LiteralPath $bazelExe -PathType Leaf) {
        $problem = Test-BazelBinary -Path $bazelExe -Sha256 $Pins.Sha256 -Version $Pins.Version
        if ($null -eq $problem) {
            Write-Step "Bazel $($Pins.Version) vorhanden und geprueft (SHA-256, --version): $bazelExe"
            return [pscustomobject]@{ Path = $bazelExe; Downloaded = $false }
        }
        if ((Get-Sha256 -Path $bazelExe) -eq $Pins.Sha256) {
            # Hash stimmt, Version nicht: Neuladen hilft nicht, die Pins widersprechen sich.
            throw "tools\bazel\bazel.exe passt zum Hash-Pin, aber: $problem. Pins in tools\bazel-pins.yaml pruefen."
        }
        Write-Step "Vorhandene bazel.exe verworfen: $problem"
        Remove-Item -LiteralPath $bazelExe -Force
    }

    if (-not (Test-Path -LiteralPath $bazelDir -PathType Container)) {
        New-Item -ItemType Directory -Path $bazelDir | Out-Null
    }
    $tmp = Join-Path $bazelDir 'bazel-download.tmp.exe'
    if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Force }

    Write-Step "Lade Bazel $($Pins.Version): $($Pins.Url)"
    $oldProgress = $ProgressPreference
    try {
        # PS 5.1: TLS 1.2 erzwingen; Fortschrittsbalken aus (sonst extrem langsam).
        [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
        $ProgressPreference = 'SilentlyContinue'
        try {
            Invoke-WebRequest -Uri $Pins.Url -OutFile $tmp -UseBasicParsing
        }
        catch {
            throw "Download von $($Pins.Url) fehlgeschlagen: $($_.Exception.Message)"
        }
        $ProgressPreference = $oldProgress

        $actual = Get-Sha256 -Path $tmp
        if ($actual -ne $Pins.Sha256) {
            throw ("SHA-256 der geladenen Bazel-Datei weicht ab: ist {0}, Pin {1}. Nichts installiert." -f $actual, $Pins.Sha256)
        }
        Write-Step "SHA-256 der Bazel-Datei stimmt mit dem Pin ueberein"
        $problem = Test-BazelBinary -Path $tmp -Sha256 $Pins.Sha256 -Version $Pins.Version
        if ($null -ne $problem) {
            throw "Geladene Bazel-Datei ungueltig: $problem. Nichts installiert."
        }
        Move-Item -LiteralPath $tmp -Destination $bazelExe -Force
    }
    finally {
        $ProgressPreference = $oldProgress
        if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Force }
    }
    Write-Step "Bazel $($Pins.Version) installiert: $bazelExe"
    return [pscustomobject]@{ Path = $bazelExe; Downloaded = $true }
}

# Setzt die UV_*-Variablen (tools/ps/uv-env.ps1) im Prozess, damit uv nur in tools\uv
# arbeitet (Python, Cache, Tools) und kein System-Python benutzt.
function Set-UvProcessEnv {
    $vars = Get-UvEnvVars -RepoRoot $RepoRoot
    foreach ($name in $vars.Keys) {
        Set-Item -LiteralPath ('env:' + $name) -Value ([string]$vars[$name])
    }
}

# Ruft uv auf (Ausgabe direkt auf die Konsole). Wirft bei Exit-Code ungleich 0.
function Invoke-UvStep {
    param([string]$Uv, [string[]]$Arguments, [string]$What)
    $oldEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        & $Uv @Arguments 2>&1 | ForEach-Object { Write-Host "[uv] $_" }
        $code = $LASTEXITCODE
    }
    finally {
        $ErrorActionPreference = $oldEap
    }
    if ($code -ne 0) {
        throw "$What fehlgeschlagen (Exit $code): uv $($Arguments -join ' ')"
    }
}

# Portables uv nach tools\uv laden (ZIP, SHA-256 gepinnt) oder ein vorhandenes pruefen.
function Install-Uv {
    param($Pins)
    $uvDir = Join-Path $RepoRoot 'tools\uv'
    $uvExe = Join-Path $uvDir 'uv.exe'

    if (Test-Path -LiteralPath $uvExe -PathType Leaf) {
        $problem = Test-UvVersion -Path $uvExe -Version $Pins.Version
        if ($null -eq $problem) {
            Write-Step "uv $($Pins.Version) vorhanden und geprueft (--version): $uvExe"
            return [pscustomobject]@{ Path = $uvExe; Downloaded = $false }
        }
        Write-Step "Vorhandene uv.exe verworfen: $problem"
        Remove-Item -LiteralPath $uvExe -Force
    }

    if (-not (Test-Path -LiteralPath $uvDir -PathType Container)) {
        New-Item -ItemType Directory -Path $uvDir | Out-Null
    }
    $tmpZip = Join-Path $uvDir 'uv-download.tmp.zip'
    $tmpDir = Join-Path $uvDir 'uv-extract.tmp'
    foreach ($p in @($tmpZip, $tmpDir)) {
        if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force }
    }

    Write-Step "Lade uv $($Pins.Version): $($Pins.Url)"
    $oldProgress = $ProgressPreference
    try {
        [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
        $ProgressPreference = 'SilentlyContinue'
        try {
            Invoke-WebRequest -Uri $Pins.Url -OutFile $tmpZip -UseBasicParsing
        }
        catch {
            throw "Download von $($Pins.Url) fehlgeschlagen: $($_.Exception.Message)"
        }

        $actual = Get-Sha256 -Path $tmpZip
        if ($actual -ne $Pins.Sha256) {
            throw ("SHA-256 der geladenen uv-ZIP weicht ab: ist {0}, Pin {1}. Nichts installiert." -f $actual, $Pins.Sha256)
        }
        Write-Step "SHA-256 der uv-ZIP stimmt mit dem Pin ueberein"

        Expand-Archive -LiteralPath $tmpZip -DestinationPath $tmpDir -Force
        foreach ($name in @('uv.exe', 'uvx.exe', 'uvw.exe')) {
            $src = Join-Path $tmpDir $name
            if (Test-Path -LiteralPath $src -PathType Leaf) {
                Copy-Item -LiteralPath $src -Destination (Join-Path $uvDir $name) -Force
            }
        }
        if (-not (Test-Path -LiteralPath $uvExe -PathType Leaf)) {
            throw "uv.exe fehlt in der geladenen ZIP ($($Pins.Url))"
        }
        $problem = Test-UvVersion -Path $uvExe -Version $Pins.Version
        if ($null -ne $problem) {
            Remove-Item -LiteralPath $uvExe -Force
            throw "Geladene uv.exe ungueltig: $problem. Nichts installiert."
        }
    }
    finally {
        $ProgressPreference = $oldProgress
        foreach ($p in @($tmpZip, $tmpDir)) {
            if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force }
        }
    }
    Write-Step "uv $($Pins.Version) installiert: $uvExe"
    return [pscustomobject]@{ Path = $uvExe; Downloaded = $true }
}

# Gepinntes Python projektlokal installieren (tools\uv\python) und das Analyse-Projekt
# (helper\analysis) synchronisieren (venv helper\analysis\.venv). Ohne -Update mit --locked:
# passt uv.lock nicht zu pyproject.toml, bricht der Schritt mit Hinweis auf -Update ab.
function Sync-UvProject {
    param($Pins, [string]$UvExe, [switch]$Update)
    Set-UvProcessEnv
    $projectDir = Join-Path $RepoRoot 'helper\analysis'
    Assert-Path -Path (Join-Path $projectDir 'pyproject.toml') -What 'helper\analysis\pyproject.toml'

    $pyFile = Join-Path $projectDir '.python-version'
    Assert-Path -Path $pyFile -What 'helper\analysis\.python-version'
    $pyRaw = [System.IO.File]::ReadAllText($pyFile).Trim()
    if ($pyRaw -cne $Pins.PythonVersion) {
        throw ("helper\analysis\.python-version ({0}) und python_version in {1} ({2}) stimmen nicht ueberein" -f $pyRaw, $Pins.PinPath, $Pins.PythonVersion)
    }

    Write-Step "Python $($Pins.PythonVersion) projektlokal installieren (uv python install, nach tools\uv\python)"
    Invoke-UvStep -Uv $UvExe -What 'Python-Installation' -Arguments @('python', 'install', $Pins.PythonVersion, '--no-bin', '--no-registry')

    $syncArgs = @('sync', '--project', $projectDir, '--python', $Pins.PythonVersion)
    if ((-not $Update) -and (Test-Path -LiteralPath (Join-Path $projectDir 'uv.lock') -PathType Leaf)) { $syncArgs += '--locked' }
    Write-Step "Analyse-Projekt synchronisieren: uv $($syncArgs -join ' ')"
    Invoke-UvStep -Uv $UvExe -What 'uv sync' -Arguments $syncArgs

    # Gegenprobe: Python-Version im Projekt-venv.
    $r = Invoke-Tool -FilePath $UvExe -Arguments @('run', '--project', $projectDir, '--no-sync', 'python', '--version')
    Assert-ToolOutput -What 'uv run python --version (Analyse-Projekt)' -Result $r -Patterns @('^Python ' + [regex]::Escape($Pins.PythonVersion) + '\s*$')
    Write-Step "Analyse-Projekt-Python $($Pins.PythonVersion) bestaetigt"
}

function Get-PioEnvironment {
    $pioHome = $env:PLATFORMIO_CORE_DIR
    if ([string]::IsNullOrWhiteSpace($pioHome)) {
        $pioHome = Join-Path $env:USERPROFILE '.platformio'
    }
    Assert-Path -Path $pioHome -What 'PlatformIO-Home' -Directory
    $pioHome = (Resolve-Path -LiteralPath $pioHome).ProviderPath
    $python = Join-Path $pioHome 'penv\Scripts\python.exe'
    $pio = Join-Path $pioHome 'penv\Scripts\pio.exe'
    Assert-Path -Path $python -What 'PlatformIO-Python (penv)'
    Assert-Path -Path $pio -What 'PlatformIO-CLI (penv)'
    Write-Step "PlatformIO-Home: $pioHome"
    return [pscustomobject]@{
        Home   = $pioHome
        Python = $python
        Pio    = $pio
    }
}

# Findet ein gepinntes Paket; fehlt es, wird genau diese Spezifikation per
# "pio pkg install -g --skip-dependencies" nachinstalliert und erneut gesucht.
function Resolve-PioPackage {
    param($PioEnv, [string]$Spec, [ValidateSet('platform', 'tool')][string]$Kind)
    $pin = Split-PioSpec -Spec $Spec
    if ($Kind -eq 'platform') {
        $baseDir = Join-Path $PioEnv.Home 'platforms'
        $manifest = 'platform.json'
        $flag = '-p'
    }
    else {
        $baseDir = Join-Path $PioEnv.Home 'packages'
        $manifest = 'package.json'
        $flag = '-t'
    }

    $dir = Find-PioPackage -BaseDir $baseDir -Pin $pin -ManifestName $manifest
    if ($null -ne $dir) {
        Write-Step "Paket ok: $Spec -> $dir"
        return [pscustomobject]@{ Dir = $dir; Installed = $false }
    }

    Write-Step "Paket fehlt: $Spec. Installiere: pio pkg install -g --skip-dependencies $flag `"$Spec`""
    $oldEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        # Ausgabe direkt auf die Konsole, sonst landet sie im Rueckgabewert der Funktion.
        & $PioEnv.Pio pkg install -g --skip-dependencies $flag $Spec | Out-Host
        $code = $LASTEXITCODE
    }
    finally {
        $ErrorActionPreference = $oldEap
    }
    if ($code -ne 0) {
        throw "pio pkg install fuer $Spec fehlgeschlagen (Exit $code)"
    }
    $dir = Find-PioPackage -BaseDir $baseDir -Pin $pin -ManifestName $manifest
    if ($null -eq $dir) {
        throw "Nach pio pkg install ist $Spec weiterhin nicht unter $baseDir zu finden (Version in $manifest pruefen)"
    }
    Write-Step "Paket installiert: $Spec -> $dir"
    return [pscustomobject]@{ Dir = $dir; Installed = $true }
}

# PC-Compiler (Schritt 6): suchen, pruefen, Testprogramm. Wirft mit Anleitung.
function Get-HostGccForEnv {
    param([string]$Msys2Root)
    $pins = Read-HostPins -RepoRoot $RepoRoot
    $info = Find-HostGcc -Msys2Root $Msys2Root -Pins $pins
    Write-Step "PC-Compiler gefunden ueber $($info.Source): $($info.Dir)"
    Write-Step "PC-Compiler: $($info.VersionLine), $($info.Machine) (Mindestversion $($pins.MinMajor))"
    try {
        Test-HostGccCompile -Info $info
    }
    catch {
        throw ("PC-Compiler {0}: {1}.{2}" -f $info.Dir, $_.Exception.Message, $HostGccHelp)
    }
    Write-Step "PC-Compiler: Testprogramm gebaut (statisch) und ohne MSYS2 im PATH ausgefuehrt"
    return $info
}

# COM-Port des Boards (Schritt 7). Liefert 'COMn' oder $null; meldet das Ergebnis.
# Ein Fehler der Windows-Abfrage bricht setup.ps1 nicht ab (ESP_PORT ist optional).
function Get-EspPortForEnv {
    try {
        $found = Find-EspSerialPort
    }
    catch {
        Write-Host "[setup] WARNUNG: Geraeteliste nicht lesbar ($($_.Exception.Message)); ESP_PORT wird nicht gesetzt." -ForegroundColor Yellow
        return $null
    }
    foreach ($d in $found.WithoutPort) {
        Write-Host "[setup] Hinweis: CH340 ohne COM-Port im Namen ignoriert: '$($d.Name)' ($($d.DeviceID)); Treiber pruefen." -ForegroundColor Yellow
    }
    switch ($found.Status) {
        'Eins' {
            $c = $found.Candidates[0]
            Write-Step "COM-Port: CH340 erkannt, '$($c.Name)' -> ESP_PORT = $($found.Port)"
            return $found.Port
        }
        'Mehrere' {
            $list = ($found.Candidates | ForEach-Object { "$($_.Port) ('$($_.Name)')" }) -join ', '
            Write-Host "[setup] COM-Port: $($found.Candidates.Count) CH340-Adapter gefunden: $list. ESP_PORT wird nicht gesetzt; beim Flashen den Port angeben, z. B.: bz run //src:flash '--' --port $($found.Candidates[0].Port)" -ForegroundColor Yellow
            return $null
        }
        default {
            Write-Host "[setup] COM-Port: kein CH340-Adapter (USB VID 1A86, PID 7523) mit COM-Port gefunden. ESP_PORT wird nicht gesetzt; Board anschliessen und setup.ps1 erneut ausfuehren oder beim Flashen --port COMn angeben." -ForegroundColor Yellow
            return $null
        }
    }
}

# debugMonitor (Schritt 7b, optional): Liefert den Ordner oder $null. Ein unbrauchbarer
# Ordner oder ein fehlender debugMonitor ist nur ein Hinweis, nie ein Abbruch.
function Get-DbgmonRootForEnv {
    param([string]$Explicit)
    $found = $null
    try {
        $found = Find-DbgmonRoot -Explicit $Explicit -RepoRoot $RepoRoot
    }
    catch {
        Write-Host "[setup] Hinweis: debugMonitor-Suche fehlgeschlagen ($($_.Exception.Message)); DBGMON_ROOT wird nicht gesetzt." -ForegroundColor Yellow
        return $null
    }
    foreach ($r in @($script:DbgmonRootRejected)) {
        Write-Host "[setup] Hinweis: debugMonitor-Ordner unbrauchbar (weder .venv\Scripts\dbgmon.exe noch uv-Projekt): $r" -ForegroundColor Yellow
    }
    if ($null -eq $found) {
        Write-Host "[setup] debugMonitor: nicht gefunden (optional). DBGMON_ROOT wird nicht gesetzt; tools\ps\dbgmon.ps1 nutzt dann den laufenden Daemon (docs.root) oder den Ordner neben dem Repo. Ordner angeben: setup.ps1 -DbgmonRoot <Ordner>." -ForegroundColor Yellow
        return $null
    }
    $how = 'dbgmon.exe in .venv'
    if ($null -eq (Get-DbgmonExePath -Root $found.Root)) { $how = 'uv-Projekt, dbgmon per "uv run --project"' }
    Write-Step "debugMonitor: $($found.Root) ($($found.Source); $how) -> DBGMON_ROOT"
    return $found.Root
}

# ---------------------------------------------------------------------------
# Hauptablauf
# ---------------------------------------------------------------------------

function Invoke-Setup {
    Write-Step "Repo: $RepoRoot"

    # 1+2: Bazel
    $bazelPins = Get-BazelPins
    Write-Step "Bazel-Pin: $($bazelPins.Version), SHA-256 $($bazelPins.Sha256)"
    $bazel = Install-Bazel -Pins $bazelPins

    # 3: PlatformIO
    $pioPinPath = Join-Path $RepoRoot 'tools\pio-pins.yaml'
    $pioPins = Read-FlatYaml -Path $pioPinPath
    Assert-FlatYamlKeys -Table $pioPins -Path $pioPinPath -Keys @(
        'platform', 'toolchain', 'framework', 'esptoolpy',
        'gcc_version', 'gcc_build', 'esptool_version', 'python_version', 'pio_core_version')
    Write-Step "PlatformIO-Pins gelesen: $pioPinPath"
    $pioEnv = Get-PioEnvironment

    $r = Invoke-Tool -FilePath $pioEnv.Pio -Arguments @('--version')
    Assert-ToolOutput -What 'pio --version' -Result $r -Patterns @('version\s+' + [regex]::Escape($pioPins['pio_core_version']) + '\s*$')
    Write-Step "PlatformIO Core $($pioPins['pio_core_version']) bestaetigt"

    Assert-PythonVersion -Python $pioEnv.Python -Pins $pioPins
    Write-Step "penv-Python $($pioPins['python_version']) bestaetigt"

    # 4: Pakete
    $platform = Resolve-PioPackage -PioEnv $pioEnv -Spec $pioPins['platform'] -Kind platform
    $toolchain = Resolve-PioPackage -PioEnv $pioEnv -Spec $pioPins['toolchain'] -Kind tool
    $framework = Resolve-PioPackage -PioEnv $pioEnv -Spec $pioPins['framework'] -Kind tool
    $esptoolpy = Resolve-PioPackage -PioEnv $pioEnv -Spec $pioPins['esptoolpy'] -Kind tool

    # 5: Gegenproben
    $toolchainBin = Join-Path $toolchain.Dir 'bin'
    $gcc = Join-Path $toolchainBin 'xtensa-esp32-elf-gcc.exe'
    Assert-Path -Path $gcc -What 'xtensa-esp32-elf-gcc'
    $null = Assert-GccVersion -Gcc $gcc -Pins $pioPins
    Write-Step "gcc $($pioPins['gcc_version']) ($($pioPins['gcc_build'])) bestaetigt"

    $esptool = Join-Path $esptoolpy.Dir 'esptool.py'
    Assert-Path -Path $esptool -What 'esptool.py'
    $r = Invoke-Tool -FilePath $pioEnv.Python -Arguments @($esptool, 'version')
    Assert-ToolOutput -What 'esptool.py version' -Result $r -Patterns @('(?m)^' + [regex]::Escape($pioPins['esptool_version']) + '\s*$')
    Write-Step "esptool.py $($pioPins['esptool_version']) bestaetigt"

    # 6: PC-Compiler (MSYS2-GCC); bricht vor dem Schreiben von .env.local.ps1 ab
    $hostGcc = Get-HostGccForEnv -Msys2Root $Msys2Root

    # 7: COM-Port (optional)
    $espPort = Get-EspPortForEnv

    # 7b: debugMonitor (optional)
    $dbgmonRoot = Get-DbgmonRootForEnv -Explicit $DbgmonRoot

    # 8: .env.local.ps1
    $vars = [ordered]@{
        ESP_PIO_HOME      = $pioEnv.Home
        ESP_PLATFORM_DIR  = $platform.Dir
        ESP_TOOLCHAIN_DIR = $toolchain.Dir
        ESP_TOOLCHAIN_BIN = $toolchainBin
        ESP_FRAMEWORK_DIR = $framework.Dir
        ESP_ESPTOOL       = $esptool
        ESP_PYTHON        = $pioEnv.Python
        ESP_PIO_EXE       = $pioEnv.Pio
        ESP_BAZEL_EXE     = $bazel.Path
        HOST_CC_DIR       = $hostGcc.Dir
        HOST_CC_BIN       = $hostGcc.Bin
    }
    $lines = New-Object System.Collections.Generic.List[string]
    $lines.Add('# Erzeugt von setup.ps1 - nicht von Hand aendern, wird beim naechsten Lauf ueberschrieben.')
    $lines.Add('# PC-spezifische Pfade fuer den Bazel-Build. Laden per Dot-Source (start_env.ps1, bz.ps1).')
    $lines.Add('# Quelle der Versionen: tools/pio-pins.yaml, tools/bazel-pins.yaml, .bazelversion,')
    $lines.Add('# PC-Compiler (HOST_CC_*, MSYS2-GCC): Mindestversion aus tools/host-pins.yaml.')
    foreach ($name in $vars.Keys) {
        $value = [string]$vars[$name]
        if (-not (Test-Path -LiteralPath $value)) {
            throw "Interner Fehler: Pfad fuer $name existiert nicht: $value"
        }
        $lines.Add(('$env:{0} = {1}' -f $name, (ConvertTo-PsLiteral $value)))
    }
    if ($null -ne $espPort) {
        $lines.Add('# Serieller Port des Boards (genau ein CH340 erkannt); optional, --port ueberschreibt.')
        $lines.Add(('$env:ESP_PORT = {0}' -f (ConvertTo-PsLiteral $espPort)))
    }
    if ($null -ne $dbgmonRoot) {
        $lines.Add('# debugMonitor (eigenes Projekt, optional); tools/ps/dbgmon.ps1 startet dbgmon von dort.')
        $lines.Add(('$env:DBGMON_ROOT = {0}' -f (ConvertTo-PsLiteral $dbgmonRoot)))
    }
    $envFile = Join-Path $RepoRoot '.env.local.ps1'
    $wlanStatus = Resolve-WlanStatus -Explicit $WlanStatus -EnvFile $envFile
    Write-Step "WLAN switch: APP_WLAN_STATUS = $wlanStatus"
    $lines.Add('# WLAN switch of this machine: enabled or disabled (also 1/0). WLAN is only used to fetch the NTP time')
    $lines.Add('# when the RTC is missing or invalid, and for "time ntp". Read by tools/config/local_config.bzl;')
    $lines.Add('# a changed value rebuilds the firmware. Unset = enabled.')
    $lines.Add(('$env:APP_WLAN_STATUS = {0}' -f (ConvertTo-PsLiteral $wlanStatus)))
    $content = ($lines -join "`n") + "`n"
    $written = Write-FileIfChanged -Path $envFile -Content $content
    if ($written) {
        Write-Step ".env.local.ps1 geschrieben: $envFile"
    }
    else {
        Write-Step ".env.local.ps1 unveraendert: $envFile"
    }

    # 9: SDK-Kopie libs/pIO-IDF (Quelle = ESP_FRAMEWORK_DIR, oben gegen den Pin geprueft)
    $sdkWatch = [System.Diagnostics.Stopwatch]::StartNew()
    $sdkMode = 'Pruefung'
    if ($Update) { $sdkMode = 'Update' }
    Write-Step "SDK-Kopie ($sdkMode): $($framework.Dir) -> libs\pIO-IDF"
    $sdk = Sync-IdfSdk -FrameworkDir $framework.Dir -TargetDir (Join-Path $RepoRoot 'libs\pIO-IDF') -Pins $pioPins -Update:$Update
    $sdkWatch.Stop()
    Write-Step ("SDK-Schritt fertig in {0}" -f (Format-IdfSeconds $sdkWatch))

    # 10: Bazel-Abhaengigkeiten vendoren (letzter Schritt, braucht .env.local.ps1 fuer bz)
    $vendorWatch = [System.Diagnostics.Stopwatch]::StartNew()
    $vendorMode = 'Pruefung'
    if ($Update) { $vendorMode = 'Update' }
    Write-Step "Bazel-Abhaengigkeiten vendoren ($vendorMode): vendor\"
    $vendor = Sync-BazelVendor -RepoRoot $RepoRoot -Update:$Update
    $vendorWatch.Stop()
    Write-Step ("Vendor-Schritt fertig in {0}" -f (Format-IdfSeconds $vendorWatch))

    # 11: uv, gepinntes Python und Analyse-Projekt (helper\analysis)
    $uvWatch = [System.Diagnostics.Stopwatch]::StartNew()
    $uvPins = Read-UvPins -RepoRoot $RepoRoot
    Write-Step "uv-Pin: $($uvPins.Version), SHA-256 $($uvPins.Sha256), Python $($uvPins.PythonVersion)"
    $uv = Install-Uv -Pins $uvPins
    Sync-UvProject -Pins $uvPins -UvExe $uv.Path -Update:$Update
    $uvWatch.Stop()
    Write-Step ("uv-Schritt fertig in {0}" -f (Format-IdfSeconds $uvWatch))

    # Zusammenfassung
    $installed = @(@($platform, $toolchain, $framework, $esptoolpy) | Where-Object { $_.Installed }).Count
    $bazelState = 'geprueft'
    if ($bazel.Downloaded) { $bazelState = 'neu geladen' }
    $uvState = 'geprueft'
    if ($uv.Downloaded) { $uvState = 'neu geladen' }
    $portState = 'nicht gesetzt'
    if ($null -ne $espPort) { $portState = $espPort }
    $dbgmonState = 'nicht gefunden (optional)'
    if ($null -ne $dbgmonRoot) { $dbgmonState = $dbgmonRoot }
    Write-Step "Fertig. Bazel $($bazelPins.Version) ($bazelState), gcc $($pioPins['gcc_version']), esptool $($pioPins['esptool_version']), Python $($pioPins['python_version']), uv $($uvPins.Version) ($uvState) mit Analyse-Python $($uvPins.PythonVersion), PC-Compiler GCC $($hostGcc.Version) ($($hostGcc.Dir)); nachinstallierte pio-Pakete: $installed; SDK $($sdk.State) ($($sdk.Files) Dateien); ESP_PORT $portState; debugMonitor $dbgmonState; vendor/ $($vendor.State) ($($vendor.Files) Dateien)."
}

try {
    Invoke-Setup
}
catch {
    Write-Host "[setup] FEHLER: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
exit 0
