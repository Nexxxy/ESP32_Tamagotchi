<#
.SYNOPSIS
    Ruft die CLI des debugMonitors (dbgmon) mit der Umgebung des debugMonitors auf.

.DESCRIPTION
    Aufrufhilfe fuer dbgmon im ESP32-Repo. Alle Argumente gehen unveraendert an dbgmon;
    der Exit-Code ist der von dbgmon (3 = Daemon nicht erreichbar, 5 = Board gehoert einem
    anderen Projekt, siehe debugMonitor docs\spec\spec_cli.md). Das Arbeitsverzeichnis
    bleibt das des Aufrufers, dbgmon findet dort die Projekt-Datei .dbgmon.json (aus dem
    Repo-Ordner aufrufen; dann braucht es kein -p).

    Warum ein Wrapper: Die Umgebung dieses Repos (start_env.ps1) setzt UV_PYTHON_PREFERENCE=
    only-managed, UV_PYTHON_INSTALL_DIR usw. "uv run --project <debugMonitor>" koennte damit die
    venv des debugMonitors neu bauen. Der Wrapper startet dbgmon darum direkt aus
    <debugMonitor>\.venv\Scripts\dbgmon.exe und entfernt fuer den Aufruf alle UV_*-Variablen.
    Fehlt die exe, faellt er auf "uv run --project <debugMonitor> dbgmon" zurueck (ebenfalls
    ohne UV_*).

    Ort des debugMonitors, in dieser Reihenfolge:
      1. Umgebungsvariable DBGMON_ROOT (setup.ps1 schreibt sie nach .env.local.ps1, wenn es den
         debugMonitor findet),
      2. "docs.root" der Antwort von GET /api/handshake des laufenden Daemons
         (DBGMON_URL, sonst http://127.0.0.1:3333),
      3. der Ordner "debugMonitor" neben diesem Repo.

    Die Argumente werden nicht von PowerShell ausgewertet (kein param-Block). Ein nacktes --
    (z. B. "dbgmon flash -- <befehl>") als '--' quoten.

    Besonderer Aufruf: "--which" zeigt den gefundenen debugMonitor-Ordner und die Quelle und
    beendet sich mit 0 (ohne dbgmon zu starten).

    Wirkt aufs Board oder den Port (flash, reset, identify, assign, device set, send,
    acquire/release, init, clear): nur der Nutzer bzw. mit seiner ausdruecklichen Freigabe,
    siehe CLAUDE.md. Lesen ist erlaubt (handshake, status, tail, lines, wait, mark).

.EXAMPLE
    .\tools\ps\dbgmon.ps1 handshake --known 0.5.0
.EXAMPLE
    .\tools\ps\dbgmon.ps1 status
.EXAMPLE
    .\tools\ps\dbgmon.ps1 lines --session current --level warn
.EXAMPLE
    .\tools\ps\dbgmon.ps1 lib check libs/NexLogMonitor
#>
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
. (Join-Path $PSScriptRoot 'dbgmon-env.ps1')

$root = $null
$source = $null
if (Test-DbgmonRoot -Root $env:DBGMON_ROOT) {
    $root = $env:DBGMON_ROOT.TrimEnd('\')
    $source = 'Umgebungsvariable DBGMON_ROOT'
}
if ($null -eq $root) {
    $fromDaemon = Get-DbgmonRootFromHandshake
    if ((-not [string]::IsNullOrWhiteSpace($fromDaemon)) -and (Test-DbgmonRoot -Root $fromDaemon)) {
        $root = $fromDaemon.TrimEnd('\')
        $source = 'docs.root aus dem Handshake des Daemons'
    }
}
if ($null -eq $root) {
    $found = Find-DbgmonRoot -RepoRoot $repoRoot
    if ($null -ne $found) {
        $root = $found.Root
        $source = $found.Source
    }
}
if ($null -eq $root) {
    [Console]::Error.WriteLine('[dbgmon] FEHLER: debugMonitor nicht gefunden. Weder DBGMON_ROOT (setup.ps1 -DbgmonRoot <Ordner>) noch ein laufender Daemon (docs.root) noch der Ordner neben dem Repo liefern einen brauchbaren Ordner (mit .venv\Scripts\dbgmon.exe).')
    exit 127
}

if (($args.Count -ge 1) -and ($args[0] -eq '--which')) {
    Write-Output ("{0} ({1})" -f $root, $source)
    exit 0
}

$ErrorActionPreference = 'Continue'
$global:LASTEXITCODE = 0
Invoke-Dbgmon -Root $root -Arguments ([string[]]$args)
$code = $LASTEXITCODE
if ($null -eq $code) { $code = 0 }
exit $code
