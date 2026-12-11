<#
.SYNOPSIS
    Startet den Pflege-Simulator: baut pflege_sim.exe und startet den lokalen Server
    (nur 127.0.0.1), der die Seite ausliefert und die Rechnungen an pflege_sim.exe gibt.

.DESCRIPTION
    Die Seite pflege_sim.html rechnet nicht selbst: "Simulieren" schickt die Konfiguration
    per POST /run an den Server (sim_server.py), der pflege_sim.exe aufruft und dessen
    JSON zurueckgibt. Ueber http:// liest die Seite beim Start ausserdem sim-config.yml aus
    demselben Ordner und die Regler aus sim_schema.json.

    Das Skript
      1. baut mit .\bz.ps1 die Ziele //tools/sim:pflege_sim und
         //tools/sim/schema:sim_schema_json (bz laedt die Projekt-Umgebung selbst, falls
         sie nicht aktiv ist; mit -NoBuild entfaellt das Bauen);
      2. ermittelt die Pfade der Ausgaben mit "bz cquery --output=files" und
         "bz info execution_root";
      3. sucht Python: zuerst das Python der Projekt-Umgebung aus PlatformIO
         (%PLATFORMIO_CORE_DIR% bzw. ~\.platformio\penv\Scripts\python.exe),
         sonst "python" im PATH;
      4. waehlt einen freien Port ab -Port (Standard 8765);
      5. startet "python sim_server.py --port <port> --root <ordner> --exe <exe> --schema <json>";
      6. oeffnet http://127.0.0.1:<port>/pflege_sim.html im Standardbrowser;
      7. laeuft, bis Strg+C gedrueckt wird, und beendet den Server dann sauber.

    Es wird nichts installiert. Lauffaehig unter PowerShell 7 und Windows PowerShell 5.1.

.PARAMETER Port
    Erster Port, der probiert wird (Standard 8765). Ist er belegt, wird der naechste
    freie bis Port+50 genommen.

.PARAMETER Root
    Ordner, den der Server ausliefert (Standard: der Ordner dieses Skripts,
    tools\html-helper).

.PARAMETER NoBrowser
    Browser nicht oeffnen (nur Server starten).

.PARAMETER NoBuild
    Nicht bauen, nur die vorhandenen Ausgaben verwenden (schneller Neustart).

.EXAMPLE
    pwsh -NoProfile -File tools\html-helper\pflege_sim.ps1
    powershell -NoProfile -ExecutionPolicy Bypass -File tools\html-helper\pflege_sim.ps1 -Port 9000
    pwsh -NoProfile -File tools\html-helper\pflege_sim.ps1 -NoBrowser -NoBuild
#>
[CmdletBinding()]
param(
    [ValidateRange(1024, 65485)]
    [int]$Port = 8765,
    [string]$Root = '',
    [switch]$NoBrowser,
    [switch]$NoBuild
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2.0

$BindHost = '127.0.0.1'
$Page = 'pflege_sim.html'
$ExeTarget = '//tools/sim:pflege_sim'
$SchemaTarget = '//tools/sim/schema:sim_schema_json'

function Find-Python {
    $pioHome = $env:PLATFORMIO_CORE_DIR
    if (-not $pioHome) {
        $userHome = if ($env:USERPROFILE) { $env:USERPROFILE } else { $HOME }
        $pioHome = Join-Path $userHome '.platformio'
    }
    $penv = Join-Path $pioHome 'penv\Scripts\python.exe'
    if (Test-Path -LiteralPath $penv -PathType Leaf) { return $penv }
    $cmd = Get-Command python -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($cmd) {
        # Der Store-Platzhalter (WindowsApps\python.exe) startet kein Python: Version abfragen.
        # Unter Windows PowerShell 5.1 wird stderr eines nativen Programms mit 2>&1 bei
        # ErrorActionPreference 'Stop' zum Abbruch -> hier lokal 'Continue'.
        $ok = $false
        $eap = $ErrorActionPreference
        try {
            $ErrorActionPreference = 'Continue'
            $null = & $cmd.Source --version 2>&1
            $ok = ($LASTEXITCODE -eq 0)
        } catch {
            $ok = $false
        } finally {
            $ErrorActionPreference = $eap
        }
        if ($ok) { return $cmd.Source }
    }
    throw "Kein Python gefunden: weder $penv noch 'python' im PATH. Einmal .\setup.ps1 ausfuehren."
}

function Test-PortFree([int]$p) {
    $listener = $null
    try {
        $listener = New-Object System.Net.Sockets.TcpListener ([System.Net.IPAddress]::Parse($BindHost)), $p
        $listener.Start()
        return $true
    } catch {
        return $false
    } finally {
        if ($listener) { $listener.Stop() }
    }
}

function Test-ServerUp([string]$url) {
    try {
        $req = [System.Net.WebRequest]::Create($url)
        $req.Method = 'HEAD'
        $req.Timeout = 1000
        $resp = $req.GetResponse()
        $resp.Close()
        return $true
    } catch {
        return $false
    }
}

# bz.ps1 aufrufen; Bazel-Meldungen (stderr) gehen direkt auf die Konsole. -Capture: stdout
# als Zeilen zurueckgeben (stderr verworfen). Wirft bei Exit-Code ungleich 0.
function Invoke-Bz {
    param([string[]]$BzArgs, [switch]$Capture)
    $eap = $ErrorActionPreference
    $out = $null
    try {
        # Unter Windows PowerShell 5.1 bricht stderr eines nativen Programms bei 'Stop' ab
        $ErrorActionPreference = 'Continue'
        if ($Capture) {
            $out = @(& $script:Bz @BzArgs 2>$null | ForEach-Object { [string]$_ })
        } else {
            & $script:Bz @BzArgs
        }
        $code = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $eap
    }
    if ($code -ne 0) { throw "bz $($BzArgs -join ' ') fehlgeschlagen (Exit-Code $code)." }
    return $out
}

# Argument fuer die Prozess-Kommandozeile (MSVCRT-Regeln): in Anfuehrungszeichen, abschliessende
# Backslashes verdoppeln (z. B. D:\ oder ...\html-helper\), sonst maskiert der letzte Backslash
# das schliessende Anfuehrungszeichen fuer Python.
function ConvertTo-QuotedArg([string]$s) {
    return '"' + ($s -replace '(\\+)$', '$1$1') + '"'
}

if (-not $Root) { $Root = $PSScriptRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if (-not (Test-Path -LiteralPath (Join-Path $Root $Page) -PathType Leaf)) {
    throw "$Page fehlt in $Root"
}
$serverScript = Join-Path $PSScriptRoot 'sim_server.py'
if (-not (Test-Path -LiteralPath $serverScript -PathType Leaf)) { throw "sim_server.py fehlt in $PSScriptRoot" }
$repoRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..')).Path
$script:Bz = Join-Path $repoRoot 'bz.ps1'
if (-not (Test-Path -LiteralPath $script:Bz -PathType Leaf)) { throw "bz.ps1 fehlt in $repoRoot" }

# 1. bauen, 2. Pfade der Ausgaben (host_binary legt pflege_sim.exe in der Standard-Konfiguration
#    ab, auch wenn das Programm selbst per Uebergang fuer x86 gebaut wird; cquery nennt den Pfad
#    relativ zur execution root)
Push-Location $repoRoot
try {
    if (-not $NoBuild) {
        Write-Host "Baue $ExeTarget und $SchemaTarget ..."
        $null = Invoke-Bz -BzArgs @('build', $ExeTarget, $SchemaTarget)
    }
    $files = Invoke-Bz -BzArgs @('cquery', '--output=files', "$ExeTarget + $SchemaTarget") -Capture
    $execRoot = (Invoke-Bz -BzArgs @('info', 'execution_root') -Capture | Where-Object { $_.Trim() } | Select-Object -Last 1)
} finally {
    Pop-Location
}
if (-not $execRoot) { throw 'bz info execution_root lieferte keinen Pfad.' }
$execRoot = $execRoot.Trim()
function Resolve-Output([string]$pattern, [string]$what) {
    $rel = @($files | Where-Object { $_.Trim() -match $pattern } | Select-Object -First 1)
    if (-not $rel -or -not $rel[0]) { throw "Ausgabe $what nicht gefunden (bz cquery --output=files)." }
    $p = Join-Path $execRoot ($rel[0].Trim() -replace '/', '\')
    if (-not (Test-Path -LiteralPath $p -PathType Leaf)) {
        throw "$what fehlt: $p - ohne -NoBuild starten bzw. .\bz.ps1 build $ExeTarget $SchemaTarget."
    }
    return [System.IO.Path]::GetFullPath($p)
}
$exe = Resolve-Output '(^|/)pflege_sim\.exe$' 'pflege_sim.exe'
$schema = Resolve-Output '(^|/)sim_schema\.json$' 'sim_schema.json'

$python = Find-Python
$free = $null
for ($p = $Port; $p -le $Port + 50; $p++) {
    if (Test-PortFree $p) { $free = $p; break }
}
if (-not $free) { throw "Kein freier Port zwischen $Port und $($Port + 50) auf $BindHost." }

$url = "http://${BindHost}:$free/$Page"
$serverArgs = @(
    (ConvertTo-QuotedArg $serverScript), '--port', "$free", '--root', (ConvertTo-QuotedArg $Root),
    '--exe', (ConvertTo-QuotedArg $exe), '--schema', (ConvertTo-QuotedArg $schema)
)
Write-Host "Python:  $python"
Write-Host "Ordner:  $Root"
Write-Host "Rechner: $exe"
Write-Host "Schema:  $schema"
Write-Host "Adresse: $url"

$proc = Start-Process -FilePath $python -ArgumentList $serverArgs -NoNewWindow -PassThru
try {
    $up = $false
    for ($i = 0; $i -lt 50 -and -not $up; $i++) {
        if ($proc.HasExited) { throw "Der Server hat sich sofort beendet (Exit-Code $($proc.ExitCode))." }
        Start-Sleep -Milliseconds 200
        $up = Test-ServerUp $url
    }
    if (-not $up) { throw "Der Server antwortet nicht unter $url." }
    if (-not $NoBrowser) { Start-Process $url }
    Write-Host 'Server laeuft. Beenden mit Strg+C.'
    while (-not $proc.HasExited) { Start-Sleep -Milliseconds 500 }
} finally {
    # Das venv-Python (penv\Scripts\python.exe) ist ein Starter, der das eigentliche Python als
    # Kindprozess startet: beide beenden (Kinder zuerst), falls Strg+C sie nicht schon beendet hat
    $kids = @()
    try {
        $kids = @(Get-CimInstance Win32_Process -Filter "ParentProcessId=$($proc.Id)" -ErrorAction Stop |
            Where-Object { $_.Name -like 'python*' })
    } catch {
        $kids = @()
    }
    foreach ($k in $kids) { Stop-Process -Id $k.ProcessId -Force -ErrorAction SilentlyContinue }
    if (-not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        $null = $proc.WaitForExit(5000)
    }
    Write-Host 'Server beendet.'
}
