# debugMonitor finden und seine CLI (dbgmon) aufrufen, fuer setup.ps1 und tools/ps/dbgmon.ps1.
# Laden per Dot-Source:  . (Join-Path $RepoRoot 'tools\ps\dbgmon-env.ps1')
#
# Der debugMonitor ist ein eigenes Projekt (Standard: D:\projekte\arduino\debugMonitor, also
# neben diesem Repo) mit eigener Python-Umgebung (<Wurzel>\.venv). Er ist optional: Build und
# Flash funktionieren ohne ihn. Lauffaehig unter Windows PowerShell 5.1 und PowerShell 7, auch
# mit Set-StrictMode -Version Latest.
#
# Wurzel (DBGMON_ROOT), in dieser Reihenfolge:
#   1. Parameter -DbgmonRoot von setup.ps1 (bzw. -Explicit hier),
#   2. Umgebungsvariable DBGMON_ROOT (setup.ps1 schreibt sie nach .env.local.ps1),
#   3. der Ordner "debugMonitor" neben diesem Repo (<Repo>\..\debugMonitor).
# Eine Wurzel gilt, wenn <Wurzel>\.venv\Scripts\dbgmon.exe existiert (bevorzugt) oder
# <Wurzel> ein uv-Projekt mit src\dbgmon ist (Rueckfall: "uv run --project <Wurzel> dbgmon").
#
# dbgmon laeuft NIE mit den UV_*-Variablen dieses Repos (start_env.ps1: UV_PYTHON_PREFERENCE=
# only-managed, UV_PYTHON_INSTALL_DIR usw.): uv koennte sonst die venv des debugMonitors mit dem
# falschen Python neu bauen. Invoke-Dbgmon entfernt sie fuer die Dauer des Aufrufs.

# Pfad der CLI in der venv der Wurzel oder $null.
function Get-DbgmonExePath {
    param([string]$Root)
    if ([string]::IsNullOrWhiteSpace($Root)) { return $null }
    $exe = Join-Path $Root '.venv\Scripts\dbgmon.exe'
    if (Test-Path -LiteralPath $exe -PathType Leaf) { return $exe }
    return $null
}

# Ist $Root ein brauchbarer debugMonitor-Ordner?
function Test-DbgmonRoot {
    param([string]$Root)
    if ([string]::IsNullOrWhiteSpace($Root)) { return $false }
    if (-not (Test-Path -LiteralPath $Root -PathType Container)) { return $false }
    if ($null -ne (Get-DbgmonExePath -Root $Root)) { return $true }
    return ((Test-Path -LiteralPath (Join-Path $Root 'pyproject.toml') -PathType Leaf) -and
            (Test-Path -LiteralPath (Join-Path $Root 'src\dbgmon') -PathType Container))
}

# Sucht die Wurzel (Reihenfolge oben). Liefert @{ Root; Source } oder $null.
# Ein angegebener, aber unbrauchbarer Kandidat wird uebersprungen; Gruende stehen in
# $script:DbgmonRootRejected (fuer Hinweise in setup.ps1).
function Find-DbgmonRoot {
    param([string]$Explicit, [Parameter(Mandatory = $true)][string]$RepoRoot)
    $script:DbgmonRootRejected = @()
    $sibling = Join-Path (Split-Path -Parent $RepoRoot) 'debugMonitor'
    $candidates = @(
        @{ Path = $Explicit; Source = 'Parameter -DbgmonRoot' },
        @{ Path = $env:DBGMON_ROOT; Source = 'Umgebungsvariable DBGMON_ROOT' },
        @{ Path = $sibling; Source = 'Ordner neben dem Repo' }
    )
    foreach ($c in $candidates) {
        if ([string]::IsNullOrWhiteSpace($c.Path)) { continue }
        if (Test-DbgmonRoot -Root $c.Path) {
            return [pscustomobject]@{ Root = (Get-Item -LiteralPath $c.Path).FullName.TrimEnd('\'); Source = $c.Source }
        }
        $script:DbgmonRootRejected += ("{0}: {1}" -f $c.Source, $c.Path)
    }
    return $null
}

# Adresse des Daemons: DBGMON_URL, sonst http://127.0.0.1:3333 (ohne abschliessenden /).
function Get-DbgmonUrl {
    $url = $env:DBGMON_URL
    if ([string]::IsNullOrWhiteSpace($url)) { $url = 'http://127.0.0.1:3333' }
    return $url.Trim().TrimEnd('/')
}

# docs.root aus GET /api/handshake des laufenden Daemons oder $null (nicht erreichbar,
# DBGMON_URL=off, unerwartete Antwort). Nur lesend, 2 s.
function Get-DbgmonRootFromHandshake {
    $url = Get-DbgmonUrl
    if ($url.ToLowerInvariant() -eq 'off') { return $null }
    try {
        $answer = Invoke-RestMethod -Uri ($url + '/api/handshake') -Method Get -TimeoutSec 2 -ErrorAction Stop
    }
    catch {
        return $null
    }
    if ($null -eq $answer) { return $null }
    $docs = $answer.PSObject.Properties['docs']
    if ($null -eq $docs -or $null -eq $docs.Value) { return $null }
    $root = $docs.Value.PSObject.Properties['root']
    if ($null -eq $root -or [string]::IsNullOrWhiteSpace([string]$root.Value)) { return $null }
    return [string]$root.Value
}

# Startet dbgmon ohne UV_*-Variablen; der Exit-Code steht danach in $LASTEXITCODE. Die
# Ausgabe geht durch (Konsole bzw. Pipeline des Aufrufers). Das Arbeitsverzeichnis bleibt unveraendert
# (dbgmon sucht .dbgmon.json ab dort). Ist die Standardausgabe umgeleitet, setzt es
# PYTHONIOENCODING=utf-8 (sonst scheitern Umlaute in Pipes), sofern nicht schon gesetzt.
function Invoke-Dbgmon {
    param([Parameter(Mandatory = $true)][string]$Root, [string[]]$Arguments = @())
    $exe = Get-DbgmonExePath -Root $Root
    $uv = $null
    if ($null -eq $exe) {
        $cmd = Get-Command -Name 'uv' -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($null -eq $cmd) {
            throw "Weder $Root\.venv\Scripts\dbgmon.exe noch uv gefunden. Im debugMonitor-Ordner einrichten (siehe dessen Doku) oder uv in den PATH legen."
        }
        $uv = $cmd.Source
    }
    $saved = @{}
    foreach ($item in @(Get-ChildItem -Path 'Env:' | Where-Object { $_.Name -like 'UV_*' })) {
        $saved[$item.Name] = $item.Value
        Remove-Item -LiteralPath ('Env:' + $item.Name)
    }
    $hadEncoding = Test-Path -LiteralPath 'Env:PYTHONIOENCODING'
    if ((-not $hadEncoding) -and [Console]::IsOutputRedirected) {
        $env:PYTHONIOENCODING = 'utf-8'
    }
    try {
        if ($null -ne $exe) {
            & $exe @Arguments
        }
        else {
            & $uv run --project $Root dbgmon @Arguments
        }
        # Kein Rueckgabewert: Die Funktion gibt die Ausgabe von dbgmon durch; den Exit-Code
        # liest der Aufrufer danach aus $LASTEXITCODE.
    }
    finally {
        foreach ($name in $saved.Keys) {
            Set-Item -LiteralPath ('Env:' + $name) -Value $saved[$name]
        }
        if ((-not $hadEncoding) -and (Test-Path -LiteralPath 'Env:PYTHONIOENCODING')) {
            Remove-Item -LiteralPath 'Env:PYTHONIOENCODING'
        }
    }
}
