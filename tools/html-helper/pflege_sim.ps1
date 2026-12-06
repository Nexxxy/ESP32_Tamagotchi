<#
.SYNOPSIS
    Startet den Pflege-Simulator ueber einen lokalen HTTP-Server (nur 127.0.0.1).

.DESCRIPTION
    Ueber http:// liest pflege_sim.html beim Start die Datei sim-config.yml aus
    demselben Ordner (per file:// geht das nicht; dann gelten die Standardwerte).

    Das Skript
      1. sucht Python: zuerst das Python der Projekt-Umgebung aus PlatformIO
         (%PLATFORMIO_CORE_DIR% bzw. ~\.platformio\penv\Scripts\python.exe),
         sonst "python" im PATH;
      2. waehlt einen freien Port ab -Port (Standard 8765);
      3. startet "python -m http.server <port> --bind 127.0.0.1 --directory <ordner>";
      4. oeffnet http://127.0.0.1:<port>/pflege_sim.html im Standardbrowser;
      5. laeuft, bis Strg+C gedrueckt wird, und beendet den Server dann sauber.

    Es wird nichts installiert. Lauffaehig unter PowerShell 7 und Windows PowerShell 5.1.

.PARAMETER Port
    Erster Port, der probiert wird (Standard 8765). Ist er belegt, wird der naechste
    freie bis Port+50 genommen.

.PARAMETER Root
    Ordner, den der Server ausliefert (Standard: der Ordner dieses Skripts,
    tools\html-helper).

.PARAMETER NoBrowser
    Browser nicht oeffnen (nur Server starten).

.EXAMPLE
    pwsh -NoProfile -File tools\html-helper\pflege_sim.ps1
    powershell -NoProfile -ExecutionPolicy Bypass -File tools\html-helper\pflege_sim.ps1 -Port 9000
#>
[CmdletBinding()]
param(
    [ValidateRange(1024, 65485)]
    [int]$Port = 8765,
    [string]$Root = '',
    [switch]$NoBrowser
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 2.0

$BindHost = '127.0.0.1'
$Page = 'pflege_sim.html'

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

if (-not $Root) { $Root = $PSScriptRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if (-not (Test-Path -LiteralPath (Join-Path $Root $Page) -PathType Leaf)) {
    throw "$Page fehlt in $Root"
}

$python = Find-Python
$free = $null
for ($p = $Port; $p -le $Port + 50; $p++) {
    if (Test-PortFree $p) { $free = $p; break }
}
if (-not $free) { throw "Kein freier Port zwischen $Port und $($Port + 50) auf $BindHost." }

$url = "http://${BindHost}:$free/$Page"
# In Anfuehrungszeichen: abschliessende Backslashes verdoppeln (z. B. D:\ oder ...\html-helper\),
# sonst maskiert der letzte Backslash das schliessende Anfuehrungszeichen fuer Python
$rootArg = $Root -replace '(\\+)$', '$1$1'
$serverArgs = @('-m', 'http.server', "$free", '--bind', $BindHost, '--directory', "`"$rootArg`"")
Write-Host "Python:  $python"
Write-Host "Ordner:  $Root"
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
    if (-not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        $null = $proc.WaitForExit(5000)
    }
    Write-Host 'Server beendet.'
}
