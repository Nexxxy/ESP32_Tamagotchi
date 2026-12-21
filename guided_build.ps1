<#
.SYNOPSIS
    Gefuehrte Einrichtung und erster Build: Setup -> Umgebung -> Build -> Flash -> Pruefung.

.DESCRIPTION
    Interaktiver Ablauf fuer den ersten Start auf einem neuen Rechner. Das Skript
    orchestriert nur die vorhandenen Skripte und dupliziert deren Logik nicht:
      0. Vorbedingungen: PlatformIO-Home (PLATFORMIO_CORE_DIR oder ~/.platformio) mit
         penv\Scripts\python.exe und pio.exe. Fehlt es: Meldung und Abbruch.
      1. Setup: setup.ps1 als Kindprozess (gleiche PowerShell-Edition), Exit-Code wird
         ausgewertet. -Msys2Root, -DbgmonRoot und -WlanStatus werden durchgereicht.
      2. Umgebung: start_env.ps1 wird in einem Kindprozess per Dot-Source geladen und
         geprueft (die Sitzung des Aufrufers bleibt unveraendert).
         Ist die Umgebung dieses Repos in der Sitzung schon aktiv (ESP_ENV_ACTIVE zeigt auf
         die Repo-Wurzel), entfallen Schritt 1 und 2 (ausser mit -ForceSetup). Ist die
         Umgebung eines anderen Repos aktiv, bricht das Skript mit Hinweis ab (deactivate-esp).
      3. Build: .\bz.ps1 build //... (Firmware, Images und PC-Programme; Dauer wird angezeigt).
      4. Flash: Port bestimmen (-Port, sonst ESP_PORT aus .env.local.ps1, sonst ESP_PORT
         der Sitzung, sonst Erkennung per tools\ps\esp-port.ps1, die nur die
         Windows-Geraeteliste liest, zuletzt der wirksame Port des Projekts im debugMonitor:
         fester Port oder der Port, an dem der Monitor das Board des Projekts gefunden hat;
         der Handshake meldet ihn als "port", die Herkunft als "port_pinned"). Laeuft der
         debugMonitor, wird sein Handshake
         (GET /api/handshake mit der Projekt-id aus .dbgmon.json) ausgewertet: Gehoert das
         Board einem anderen Projekt ("other"), wird nicht zum Flashen angeboten (das
         Flash-Ziel verweigert mit Exit 5). Immer zuerst der Trockenlauf
         "bz run //src:flash '--' --dry-run" (zeigt auch, welcher Weg gewaehlt wuerde),
         danach die ausdrueckliche Frage "Jetzt flashen? [j/N]" (Standard: nein).
         Das Flash-Ziel waehlt den Weg selbst: Laeuft ein debugMonitor, der ueber den
         Daemon flashen kann (Projekt bekannt, Projekt-Objekt des Handshakes mit Schluessel
         "flash"), flasht der Daemon mit seinem eigenen esptool (Fortschritt in der Konsole
         und in der Web-UI; danach startet der Daemon das Board neu). Sonst gibt der
         debugMonitor den Port frei und das Flash-Ziel flasht mit eigenem esptool (Flash-Hook).
         Dieses Skript schickt selbst nie etwas an den Daemon.
      5. Pruefung (optional, nur nach echtem Flash): Ist der debugMonitor erreichbar,
         wartet das Skript per GET /api/wait bis zu 90 s auf die Firmware-Zeile
         "boot: ready" (fail_on_error, nur Zeilen nach dem Flash; Startpunkt ist die letzte
         Zeilen-id vor dem Flash) und zeigt bei Fehlschlag die letzten Warnungen/Fehler.
         Es nutzt keine Marker des Flash-Wegs, gilt also fuer beide Wege. Ohne Monitor nur
         ein Hinweis auf "bz run //src:monitor".
      6. Zusammenfassung: Schritt / Ergebnis / Dauer / Hinweis und naechste Befehle.

    Vor jedem Schritt zeigt das Skript die genaue Befehlszeile und fragt
    [J]a / [s]ueberspringen / [a]bbrechen. Schlaegt ein Schritt fehl:
    [w]iederholen / [s]ueberspringen / [A]bbrechen. Abhaengige Folgeschritte (z. B.
    Flash nach fehlgeschlagenem Build) werden mit Begruendung uebersprungen.

    Das Skript startet nie den debugMonitor und ruft von dessen API nur lesende
    Endpunkte auf (/api/handshake, /api/lines, /api/wait). Es ruft weder die dbgmon-CLI
    noch den Wrapper tools\ps\dbgmon.ps1 auf (der kommt nur als Hinweistext fuer den Nutzer
    vor, z. B. "init", "identify", "assign", "lib check"). Es oeffnet selbst keinen
    COM-Port; das tut nur das Flash-Ziel nach ausdruecklicher Bestaetigung.
    Installiert nichts global.

    Exit-Code: 0, wenn kein Schritt fehlgeschlagen ist und nicht abgebrochen wurde,
    sonst 1.

.PARAMETER Port
    Serieller Port des Boards fuer den Flash-Schritt (COMn). Hat Vorrang vor ESP_PORT
    und der automatischen Erkennung.

.PARAMETER Msys2Root
    Wird an setup.ps1 durchgereicht (Wurzel der MSYS2-Installation bzw. deren Umgebung, z. B.
    C:\msys64\ucrt64). MSYS2-GCC ist die Toolchain fuer die PC-Programme (Simulator, Tests);
    ohne sie bricht setup.ps1 ab und "bz build //..." baut nicht. Ohne Angabe sucht
    setup.ps1 selbst (MSYS2_ROOT, Registry, PATH, <Laufwerk>:\msys64).

.PARAMETER DbgmonRoot
    Wird an setup.ps1 durchgereicht: Ordner des debugMonitors (optional; Standard ist der
    Ordner "debugMonitor" neben diesem Repo). setup.ps1 haelt ihn als DBGMON_ROOT fest, damit
    tools\ps\dbgmon.ps1 die CLI findet.

.PARAMETER WlanStatus
    Wird an setup.ps1 durchgereicht: WLAN-Schalter dieses Rechners (enabled, disabled, auch 1
    oder 0; landet als APP_WLAN_STATUS in .env.local.ps1). Ohne Angabe bleibt der vorhandene
    Wert, sonst gilt enabled. Eine Aenderung baut die Firmware neu.

.PARAMETER SkipSetup
    Schritt 1 (setup.ps1) auslassen, z. B. wenn der Rechner schon eingerichtet ist.

.PARAMETER ForceSetup
    Wird das Skript aus einer bereits aktivierten Umgebung dieses Repos gestartet (start_env.ps1
    hat ESP_ENV_ACTIVE auf die Repo-Wurzel gesetzt), entfallen Schritt 1 (Setup) und Schritt 2
    (Umgebungspruefung). -ForceSetup fuehrt beide trotzdem aus, z. B. um setup.ps1 in der
    aktiven Umgebung zu wiederholen (Pins, -Update-Stand). -SkipSetup gilt weiter.

.PARAMETER NoFlash
    Schritte 4 und 5 (Flash und Pruefung) auslassen.

.PARAMETER Auto
    Keine Rueckfragen: jede Frage nimmt ihren Standard, ein fehlgeschlagener Schritt
    bricht ab. Der Flash-Schritt ist dann immer nur der Trockenlauf, die Pruefung
    entfaellt.

.EXAMPLE
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\guided_build.ps1
.EXAMPLE
    pwsh -NoProfile -File .\guided_build.ps1 -Port COM3
.EXAMPLE
    pwsh -NoProfile -File .\guided_build.ps1 -Msys2Root D:\tools\msys64 -WlanStatus disabled
.EXAMPLE
    .\guided_build.ps1 -Auto -SkipSetup
#>
[CmdletBinding()]
param(
    [ValidatePattern('^((?i)COM[0-9]+)?$')]
    [string]$Port = '',
    [string]$Msys2Root = '',
    [string]$DbgmonRoot = '',
    [ValidateSet('', 'enabled', 'disabled', '1', '0')]
    [string]$WlanStatus = '',
    [switch]$SkipSetup,
    [switch]$ForceSetup,
    [switch]$NoFlash,
    [switch]$Auto
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$RepoRoot = $PSScriptRoot
$SetupScript = Join-Path $RepoRoot 'setup.ps1'
$StartEnvScript = Join-Path $RepoRoot 'start_env.ps1'
$BzScript = Join-Path $RepoRoot 'bz.ps1'
$EnvLocalFile = Join-Path $RepoRoot '.env.local.ps1'
$DbgmonFile = Join-Path $RepoRoot '.dbgmon.json'
. (Join-Path $RepoRoot 'tools\ps\esp-port.ps1')

# Fixed firmware log line "boot: ready in <n> ms" (src/app.cpp, end of boot()): the contract "boot finished".
$BootReadyPattern = 'boot: ready'
$BootReadyWaitSeconds = 90
# debugMonitor version this script knows (REST contract, CLAUDE.md "Serielle Logs mitlesen"); sent as ?version= to the handshake.
$DbgmonKnownVersion = '0.6.4'
# Wrapper command as TEXT for hints to the user only: this script never runs dbgmon, the wrapper or uv.
$DbgmonWrapperCmd = '.\tools\ps\dbgmon.ps1'
$ExitDeviceOwned = 5  # exit code of the flash target (and dbgmon) for 409 device_owned
$StepOrder = @('Setup', 'Umgebung', 'Build', 'Flash-Trockenlauf', 'Flash', 'Pruefung')

$script:Results = New-Object System.Collections.Generic.List[object]
$script:Aborted = $false
$script:StepNote = ''
$script:EnvActive = $false       # the environment of THIS repo is already active in the session (ESP_ENV_ACTIVE)
$script:EnvActiveOther = $null   # ESP_ENV_ACTIVE points to another repo (path), else $null
$script:NoRetry = $false  # set by a step action: a repeat makes no sense (e.g. flash refused with device_owned)
$script:VerifyAfter = -1
$script:FlashedPort = $null
$script:SelectedPort = $null
$script:PortBeforeSetup = $null

# ---------------------------------------------------------------------------
# Ausgabe
# ---------------------------------------------------------------------------

function Write-GStep {
    param([string]$Message)
    Write-Host ''
    Write-Host "[guided] $Message" -ForegroundColor Cyan
}

function Write-GInfo {
    param([string]$Message)
    Write-Host "[guided] $Message"
}

function Write-GHint {
    param([string]$Message)
    Write-Host "[guided] $Message" -ForegroundColor Yellow
}

function Write-GError {
    param([string]$Message)
    Write-Host "[guided] FEHLER: $Message" -ForegroundColor Red
}

function Write-GOk {
    param([string]$Message)
    Write-Host "[guided] $Message" -ForegroundColor Green
}

function Format-Duration {
    param([TimeSpan]$Span)
    if ($Span.TotalSeconds -lt 60) {
        return ('{0:0.0} s' -f $Span.TotalSeconds)
    }
    return ('{0} min {1:00} s' -f [int][Math]::Floor($Span.TotalMinutes), $Span.Seconds)
}

function Add-Result {
    param([string]$Step, [string]$Result, [string]$Note = '', $Duration = $null)
    $text = ''
    if ($null -ne $Duration) { $text = Format-Duration $Duration }
    $script:Results.Add([pscustomobject]@{
            Step     = $Step
            Result   = $Result
            Duration = $text
            Note     = $Note
        })
}

# Markiert Schritte als uebersprungen (Folgeschritte eines fehlgeschlagenen Schritts).
function Skip-Steps {
    param([string[]]$Steps, [string]$Reason)
    foreach ($s in $Steps) {
        Write-GHint "$s uebersprungen: $Reason"
        Add-Result -Step $s -Result 'uebersprungen' -Note $Reason
    }
}

# ---------------------------------------------------------------------------
# Rueckfragen
# ---------------------------------------------------------------------------

# Fragt nach einer Taste aus $Keys; leere Eingabe = $Default. Mit -Auto immer $Default.
function Read-Choice {
    param([string]$Question, [string[]]$Keys, [string]$Default)
    if ($Auto) {
        Write-Host ("[guided] {0} -> {1} (-Auto)" -f $Question, $Default)
        return $Default
    }
    while ($true) {
        $answer = Read-Host ("[guided] " + $Question)
        if ($null -eq $answer) { $answer = '' }
        $answer = $answer.Trim().ToLowerInvariant()
        if ($answer -eq '') { return $Default }
        $c = $answer.Substring(0, 1)
        if ($c -eq 'y') { $c = 'j' }
        if ($Keys -contains $c) { return $c }
        Write-GHint ("Bitte eine der Tasten {0} eingeben (Enter = {1})." -f ($Keys -join '/'), $Default)
    }
}

# Fuehrt einen Schritt gefuehrt aus: Befehlszeilen zeigen, fragen, ausfuehren, bei Fehler
# [w]iederholen / [s]ueberspringen / [A]bbrechen. $Action liefert als letzten Wert $true
# (Erfolg) oder $false und darf $script:StepNote fuer die Zusammenfassung setzen.
# Liefert 'ok', 'skip', 'fail' oder 'abort'. Lokale Variablen tragen das Praefix gs,
# damit sie keine Variablen verdecken, die $Action aus dem Aufrufer liest.
function Invoke-GuidedStep {
    param(
        [string]$Name,
        [string[]]$CommandLines,
        [scriptblock]$Action,
        [string]$Question = 'Ausfuehren? [J]a / [s]ueberspringen / [a]bbrechen',
        [string[]]$Keys = @('j', 's', 'a'),
        [string]$Default = 'j',
        [string]$SkipNote = 'vom Nutzer uebersprungen'
    )
    foreach ($gsLine in @($CommandLines)) {
        Write-Host "[guided]   > $gsLine" -ForegroundColor White
    }
    $gsChoice = Read-Choice -Question $Question -Keys $Keys -Default $Default
    if ($gsChoice -eq 'a') {
        Add-Result -Step $Name -Result 'abgebrochen' -Note 'vom Nutzer abgebrochen'
        $script:Aborted = $true
        return 'abort'
    }
    if ($gsChoice -ne 'j') {
        Add-Result -Step $Name -Result 'uebersprungen' -Note $SkipNote
        return 'skip'
    }

    $gsWatch = [System.Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        $script:StepNote = ''
        $script:NoRetry = $false
        $gsOk = $false
        try {
            $gsOut = @(& $Action)
            if ($gsOut.Count -gt 0) {
                $gsLast = $gsOut[$gsOut.Count - 1]
                $gsOk = (($gsLast -is [bool]) -and $gsLast)
            }
        }
        catch {
            Write-GError ("Schritt {0}: {1}" -f $Name, $_.Exception.Message)
            if ($script:StepNote -eq '') { $script:StepNote = $_.Exception.Message }
            $gsOk = $false
        }
        if ($gsOk) {
            $gsWatch.Stop()
            Write-GOk ("{0}: ok ({1})" -f $Name, (Format-Duration $gsWatch.Elapsed))
            Add-Result -Step $Name -Result 'ok' -Note $script:StepNote -Duration $gsWatch.Elapsed
            return 'ok'
        }
        $gsMsg = "Schritt $Name fehlgeschlagen."
        if ($script:StepNote -ne '') { $gsMsg += ' ' + $script:StepNote }
        Write-GError $gsMsg
        if ($script:NoRetry) {
            $gsChoice = Read-Choice -Question '[s]ueberspringen / [A]bbrechen (ein Wiederholen waere sinnlos)' -Keys @('s', 'a') -Default 'a'
        }
        else {
            $gsChoice = Read-Choice -Question '[w]iederholen / [s]ueberspringen / [A]bbrechen' -Keys @('w', 's', 'a') -Default 'a'
        }
        if ($gsChoice -eq 'w') {
            Write-GInfo "Wiederhole: $Name"
            continue
        }
        $gsWatch.Stop()
        Add-Result -Step $Name -Result 'Fehler' -Note $script:StepNote -Duration $gsWatch.Elapsed
        if ($gsChoice -eq 's') { return 'fail' }
        $script:Aborted = $true
        return 'abort'
    }
}

# ---------------------------------------------------------------------------
# Prozesse
# ---------------------------------------------------------------------------

# Same normalisation as Get-EspPathKey in tools/ps/esp-env.ps1 (full path, no trailing backslash, lower case).
function Get-RepoPathKey {
    param([string]$Path)
    if ([string]::IsNullOrWhiteSpace($Path)) { return '' }
    try {
        return [System.IO.Path]::GetFullPath($Path.Trim()).TrimEnd('\').ToLowerInvariant()
    }
    catch {
        return $Path.Trim().TrimEnd('\').ToLowerInvariant()
    }
}

# start_env.ps1 sets ESP_ENV_ACTIVE to the repo root; a child started with "pwsh -File" inherits it.
# Active only if it is set AND points to this repo.
function Test-EnvironmentActive {
    $marker = [string]$env:ESP_ENV_ACTIVE
    if ($marker.Trim() -eq '') { return }
    if ((Get-RepoPathKey $marker) -eq (Get-RepoPathKey $RepoRoot)) {
        $script:EnvActive = $true
    }
    else {
        $script:EnvActiveOther = $marker
    }
}

# PowerShell der gleichen Edition wie der Aufrufer (fuer Kindprozesse).
function Get-PowerShellExe {
    $name = 'powershell.exe'
    if ($PSVersionTable.PSEdition -eq 'Core') { $name = 'pwsh.exe' }
    $candidate = Join-Path $PSHOME $name
    if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
    return (Get-Process -Id $PID).Path
}

# Ein Argument nach den MSVCRT-Regeln fuer eine Prozess-Kommandozeile quoten.
function ConvertTo-ProcessArgument {
    param([string]$Arg)
    if ($Arg -eq '') { return '""' }
    if (-not ($Arg -match '[\s"]')) { return $Arg }
    $e = [regex]::Replace($Arg, '(\\*)"', [System.Text.RegularExpressions.MatchEvaluator] {
            param($m)
            return ($m.Groups[1].Value * 2) + '\"'
        })
    $e = [regex]::Replace($e, '(\\+)$', [System.Text.RegularExpressions.MatchEvaluator] {
            param($m)
            return $m.Groups[1].Value * 2
        })
    return '"' + $e + '"'
}

function Format-CommandLine {
    param([string]$FilePath, [string[]]$Arguments)
    $parts = @(ConvertTo-ProcessArgument $FilePath)
    foreach ($a in @($Arguments)) { $parts += (ConvertTo-ProcessArgument $a) }
    return ($parts -join ' ')
}

# Startet einen Kindprozess in derselben Konsole (Farben bleiben erhalten) und liefert
# dessen Exit-Code. Wartet nur auf den Prozess selbst, nicht auf von ihm gestartete
# Hintergrundprozesse (z. B. den Bazel-Server).
function Invoke-ChildProcess {
    param([string]$FilePath, [string[]]$Arguments)
    $argLine = (@($Arguments) | ForEach-Object { ConvertTo-ProcessArgument $_ }) -join ' '
    $p = Start-Process -FilePath $FilePath -ArgumentList $argLine -WorkingDirectory $RepoRoot -NoNewWindow -PassThru
    $null = $p.Handle  # Handle festhalten, sonst ist ExitCode nach dem Ende leer
    $p.WaitForExit()
    return [int]$p.ExitCode
}

# bz.ps1 in dieser Sitzung aufrufen (bz aktiviert die Umgebung selbst und stellt sie
# danach wieder her). Liefert den Exit-Code von Bazel. StrictMode aus wie beim
# normalen Aufruf von bz aus einer Sitzung.
function Invoke-Bz {
    param([string[]]$BzArgs)
    Set-StrictMode -Off
    $ErrorActionPreference = 'Continue'
    $global:LASTEXITCODE = 1
    & $BzScript @BzArgs | Out-Host
    return [int]$global:LASTEXITCODE
}

function Format-BzCommand {
    param([string[]]$BzArgs)
    $parts = @('.\bz.ps1')
    foreach ($a in $BzArgs) {
        if ($a -eq '--') { $parts += "'--'" } else { $parts += $a }
    }
    return ($parts -join ' ')
}

# ---------------------------------------------------------------------------
# debugMonitor (nur lesend)
# ---------------------------------------------------------------------------

function Get-JsonValue {
    param($Object, [string]$Name)
    if ($null -eq $Object) { return $null }
    $p = $Object.PSObject.Properties[$Name]
    if ($null -eq $p) { return $null }
    return $p.Value
}

# Basis-URL wie beim Flash-Hook: DBGMON_URL, sonst http://127.0.0.1:3333; 'off' = $null.
function Get-DbgmonBaseUrl {
    $u = [string]$env:DBGMON_URL
    if ($u.Trim() -eq '') { return 'http://127.0.0.1:3333' }
    if ($u.Trim() -ieq 'off') { return $null }
    return $u.Trim().TrimEnd('/')
}

function Invoke-DbgmonGet {
    param([string]$BaseUrl, [string]$PathAndQuery, [int]$TimeoutSec)
    $oldProgress = $ProgressPreference
    $ProgressPreference = 'SilentlyContinue'
    try {
        return Invoke-RestMethod -Uri ($BaseUrl + $PathAndQuery) -Method Get -TimeoutSec $TimeoutSec -UseBasicParsing
    }
    finally {
        $ProgressPreference = $oldProgress
    }
}

# Projekt aus .dbgmon.json (id, name) oder $null.
function Get-DbgmonProjectFile {
    if (-not (Test-Path -LiteralPath $DbgmonFile -PathType Leaf)) { return $null }
    try {
        $j = [System.IO.File]::ReadAllText($DbgmonFile) | ConvertFrom-Json
    }
    catch {
        return $null
    }
    $id = [string](Get-JsonValue $j 'id')
    if ($id -eq '') { return $null }
    return [pscustomobject]@{ Id = $id; Name = [string](Get-JsonValue $j 'name') }
}

# HTTP status of a failed Invoke-RestMethod call (Windows PowerShell 5.1: WebException, PowerShell 7:
# HttpResponseException); 0 = no HTTP response at all (monitor not reachable).
function Get-HttpErrorStatus {
    param($ErrorRecord)
    try {
        $resp = $ErrorRecord.Exception.Response
        if ($null -eq $resp) { return 0 }
        return [int]$resp.StatusCode
    }
    catch {
        return 0
    }
}

# State of the debugMonitor from GET /api/handshake?version=<known>&project=<id from .dbgmon.json> (read-only).
# Reachable, project (Project* fields, Board own/other/unknown/null, BoardOwner), version flags (SpecChanged, Breaking)
# and Hints (yellow lines about version, project file, unknown project). Never throws.
# ProjectPort is the EFFECTIVE port of the project (since debugMonitor 0.6.3: the pinned port, else the port where the assigned board
# is plugged in right now, else empty); ProjectPortPinned says where it comes from ($true pinned, $false found, $null unknown).
function Get-DbgmonInfo {
    $info = [pscustomobject]@{
        Reachable         = $false
        BaseUrl           = $null
        Version           = $null
        SpecChanged       = $false
        Breaking          = $false
        DocsEntry         = $null
        ProjectKnown      = $false
        ProjectId         = $null
        ProjectName       = $null
        ProjectPort       = $null
        ProjectPortPinned = $null
        ProjectState      = $null
        DaemonFlash       = $false
        Board             = $null
        BoardOwner        = $null
        Hints             = @()
    }
    $hints = New-Object System.Collections.Generic.List[string]
    $base = Get-DbgmonBaseUrl
    if ($null -eq $base) {
        $hints.Add('debugMonitor abgeschaltet (DBGMON_URL=off).')
        $info.Hints = @($hints)
        return $info
    }
    $info.BaseUrl = $base
    $file = Get-DbgmonProjectFile
    $query = '?version=' + [uri]::EscapeDataString($DbgmonKnownVersion)
    if ($null -ne $file) { $query += '&project=' + [uri]::EscapeDataString($file.Id) }

    $hs = $null
    $retryWithoutProject = $false
    try {
        $hs = Invoke-DbgmonGet -BaseUrl $base -PathAndQuery ('/api/handshake' + $query) -TimeoutSec 2
    }
    catch {
        $httpStatus = Get-HttpErrorStatus $_
        if (($httpStatus -eq 404) -and ($null -ne $file)) {
            $retryWithoutProject = $true  # 404 not_found: the project is unknown to the monitor
        }
        elseif ($httpStatus -ne 0) {
            $info.Reachable = $true
            $hints.Add("debugMonitor antwortet auf /api/handshake mit HTTP $httpStatus.")
            $info.Hints = @($hints)
            return $info
        }
        else {
            $hints.Add("debugMonitor unter $base nicht erreichbar.")
            $info.Hints = @($hints)
            return $info
        }
    }
    if ($retryWithoutProject) {
        $msg = ("Projekt '{0}' (id {1} aus .dbgmon.json) ist dem debugMonitor unbekannt. " +
            "Einrichten (vom Nutzer auszufuehren): {2} init (optional --port COMx legt einen festen Port fest)") `
            -f $file.Name, $file.Id, $DbgmonWrapperCmd
        $hints.Add($msg)
        try {
            $hs = Invoke-DbgmonGet -BaseUrl $base -PathAndQuery ('/api/handshake?version=' + [uri]::EscapeDataString($DbgmonKnownVersion)) `
                -TimeoutSec 2
        }
        catch {
            $hints.Add("debugMonitor unter $base nicht mehr erreichbar.")
            $info.Hints = @($hints)
            return $info
        }
    }

    $info.Reachable = $true
    $info.Version = [string](Get-JsonValue $hs 'version')
    $info.SpecChanged = ((Get-JsonValue $hs 'spec_changed') -eq $true)
    $info.Breaking = ((Get-JsonValue $hs 'breaking') -eq $true)
    $info.DocsEntry = Get-JsonValue (Get-JsonValue $hs 'docs') 'entry'
    if ($info.SpecChanged) {
        $entry = ''
        if (-not [string]::IsNullOrEmpty([string]$info.DocsEntry)) { $entry = " (docs.entry: $($info.DocsEntry))" }
        $msg = ("debugMonitor meldet Version {0}, dieses Skript kennt {1} (spec_changed): vor weiterer Nutzung die Spec neu lesen{2} " +
            "und CLAUDE.md/dieses Skript anpassen. Lib-Kopie pruefen (vom Nutzer auszufuehren): {3} lib check libs/NexLogMonitor") `
            -f $info.Version, $DbgmonKnownVersion, $entry, $DbgmonWrapperCmd
        $hints.Add($msg)
    }
    if ($info.Breaking) {
        $hints.Add('Die Versionen sind nicht kompatibel (breaking): die Pruefung per REST wird uebersprungen, bis dieses Skript angepasst ist.')
    }
    $proj = Get-JsonValue $hs 'project'
    if ($null -ne $proj) {
        $info.ProjectKnown = $true
        $info.ProjectId = [string](Get-JsonValue $proj 'id')
        $info.ProjectName = [string](Get-JsonValue $proj 'name')
        $info.ProjectPort = [string](Get-JsonValue $proj 'port')
        $pinned = Get-JsonValue $proj 'port_pinned'
        if ($null -ne $pinned) { $info.ProjectPortPinned = ($pinned -eq $true) }
        $info.ProjectState = [string](Get-JsonValue $proj 'state')
        # The project object carries the key "flash" (null or a FlashJob) iff the daemon can flash itself; the version is not used.
        $info.DaemonFlash = ($null -ne $proj.PSObject.Properties['flash'])
        $info.Board = Get-JsonValue $proj 'board'
        $owner = Get-JsonValue $proj 'board_owner'
        if ($null -ne $owner) { $info.BoardOwner = [string](Get-JsonValue $owner 'name') }
    }
    elseif ($null -eq $file) {
        $hints.Add(("Keine gueltige .dbgmon.json im Repo. Anlegen (vom Nutzer auszufuehren): {0} init " +
                "(optional --port COMx legt einen festen Port fest)") -f $DbgmonWrapperCmd)
    }
    $info.Hints = @($hints)
    return $info
}

# Port of the project as text with its origin: "COM3 (fest)" (pinned), "COM5 (gefunden)" (board found at an automatic port),
# "COM5" (origin unknown, older monitor) or "(keiner)".
function Format-ProjectPort {
    param($Info)
    if ([string]::IsNullOrEmpty($Info.ProjectPort)) { return '(keiner)' }
    if ($Info.ProjectPortPinned -eq $true) { return ('{0} (fest)' -f $Info.ProjectPort) }
    if ($Info.ProjectPortPinned -eq $false) { return ('{0} (gefunden)' -f $Info.ProjectPort) }
    return $Info.ProjectPort
}

# Prints what the handshake said: monitor/project line, hints, and the board state (own/other/unknown/null)
# from the project's point of view. $FlashPort (optional) is the port of the flash; if it differs from the
# effective port of the project in the monitor, the board statement is marked as referring to the other port.
function Show-DbgmonInfo {
    param($Info, [string]$FlashPort = '')
    if (-not $Info.Reachable) {
        foreach ($h in $Info.Hints) { Write-GHint $h }
        return
    }
    $proj = 'Projekt unbekannt'
    if ($Info.ProjectKnown) {
        $proj = ("Projekt {0}, Zustand {1}, Port {2}" -f $Info.ProjectName, $Info.ProjectState, (Format-ProjectPort $Info))
    }
    Write-GInfo ("debugMonitor {0} erreichbar unter {1}; {2}." -f $Info.Version, $Info.BaseUrl, $proj)
    foreach ($h in $Info.Hints) { Write-GHint $h }
    if (-not $Info.ProjectKnown) { return }

    $scope = ''
    if (($FlashPort -ne '') -and (-not [string]::IsNullOrEmpty($Info.ProjectPort)) -and ($Info.ProjectPort -ine $FlashPort)) {
        $scope = " (gilt fuer den wirksamen Port {0} des Projekts im debugMonitor, nicht fuer {1})" -f $Info.ProjectPort, $FlashPort
    }
    switch ([string]$Info.Board) {
        'own' { Write-GOk ("Board am Port gehoert diesem Projekt (own){0}." -f $scope) }
        'other' {
            $owner = $Info.BoardOwner
            if ([string]::IsNullOrEmpty($owner)) { $owner = 'einem anderen Projekt' }
            Write-Host ("[guided] ACHTUNG: Board gehoert Projekt {0}{1} - das Flash-Ziel verweigert das Flashen (Exit {2}, device_owned)." -f
                $owner, $scope, $ExitDeviceOwned) -ForegroundColor Red
            Write-GHint 'Nicht flashen; die Zuordnung des Boards mit dem Nutzer klaeren. Dieses Projekt bekommt von dem Board keine Zeilen.'
        }
        'unknown' {
            Write-GHint ("Board ist noch keinem Projekt zugeordnet{0}. Ein Flash ueber 'bz run //src:flash' traegt es bei diesem Projekt ein." -f $scope)
            Write-GHint ("Alternativ (vom Nutzer auszufuehren): {0} identify, danach {0} assign." -f $DbgmonWrapperCmd)
        }
        default {
            Write-GHint 'Das Projekt hat im debugMonitor keinen wirksamen Port (board: null): kein fester Port, kein Board des Projekts verbunden.'
            Write-GHint (("Abhilfe: das Board anstecken (der debugMonitor findet es an jedem Port) oder (vom Nutzer auszufuehren) " +
                    "einen festen Port setzen: {0} project set <name> --port COMx") -f $DbgmonWrapperCmd)
        }
    }
}

# Board of the project belongs to another project AND that statement is valid for the flash port.
# ProjectPort is the effective port (pinned or found), so the comparison holds for both kinds; without an effective port there is no
# board statement ('other' cannot occur), a flash port without a monitor port is treated as "valid" (conservative).
function Test-BoardBlocksFlash {
    param($Info, [string]$FlashPort)
    if ((-not $Info.Reachable) -or ($Info.Board -ne 'other')) { return $false }
    if (($FlashPort -eq '') -or [string]::IsNullOrEmpty($Info.ProjectPort)) { return $true }
    return ($Info.ProjectPort -ieq $FlashPort)
}

function Get-ProjectQuery {
    param($Info)
    return '?project=' + [uri]::EscapeDataString($Info.ProjectId)
}

# Letzte Warnungen/Fehler der laufenden Sitzung zeigen.
function Show-DbgmonWarnLines {
    param($Info)
    try {
        $r = Invoke-DbgmonGet -BaseUrl $Info.BaseUrl -PathAndQuery ('/api/lines' + (Get-ProjectQuery $Info) + '&session=current&level=warn&last=20') -TimeoutSec 5
    }
    catch {
        Write-GHint "Warnungen/Fehler nicht abrufbar: $($_.Exception.Message)"
        return
    }
    $lines = @(Get-JsonValue $r 'lines' | Where-Object { $null -ne $_ })
    if ($lines.Count -eq 0) {
        Write-GInfo 'Keine Warnungen/Fehler in der laufenden Sitzung.'
        return
    }
    Write-GInfo "Letzte Warnungen/Fehler der laufenden Sitzung ($($lines.Count)):"
    foreach ($l in $lines) {
        $level = [string](Get-JsonValue $l 'level')
        $color = 'Yellow'
        if ($level -eq 'error') { $color = 'Red' }
        Write-Host ("           [{0}] {1}" -f $level, (Get-JsonValue $l 'text')) -ForegroundColor $color
    }
}

# Hoechste vergebene Zeilen-id (Cursor fuer /api/wait), -1 wenn nicht bestimmbar.
function Get-DbgmonLastId {
    param($Info)
    try {
        $r = Invoke-DbgmonGet -BaseUrl $Info.BaseUrl -PathAndQuery ('/api/lines' + (Get-ProjectQuery $Info) + '&last=1') -TimeoutSec 5
        $lid = Get-JsonValue $r 'last_id'
        if ($null -ne $lid) { return [long]$lid }
    }
    catch {
        Write-GHint "Zeilen-Cursor des debugMonitors nicht lesbar: $($_.Exception.Message)"
    }
    return [long]-1
}

# Path and query of the GET /api/wait call for the line "boot: ready" (project by id, only lines after the cursor).
function Get-BootReadyWaitPath {
    param($Info)
    $q = (Get-ProjectQuery $Info) +
    '&pattern=' + [uri]::EscapeDataString($BootReadyPattern) +
    '&timeout=' + $BootReadyWaitSeconds + '&fail_on_error=true'
    if ($script:VerifyAfter -ge 0) { $q += '&after=' + $script:VerifyAfter }
    return '/api/wait' + $q
}

# Waits via /api/wait for the firmware line "boot: ready". Returns $true on match.
function Wait-BootReady {
    param($Info)
    Write-GInfo ("Warte bis zu {0} s auf '{1}' (Projekt {2}) ..." -f $BootReadyWaitSeconds, $BootReadyPattern, $Info.ProjectName)
    try {
        $r = Invoke-DbgmonGet -BaseUrl $Info.BaseUrl -PathAndQuery (Get-BootReadyWaitPath $Info) -TimeoutSec ($BootReadyWaitSeconds + 20)
    }
    catch {
        $script:StepNote = "Abfrage /api/wait fehlgeschlagen: $($_.Exception.Message)"
        return $false
    }
    $lid = Get-JsonValue $r 'last_id'
    if ($null -ne $lid) { $script:VerifyAfter = [long]$lid }  # ein "w"iederholen liest nur Neues
    $result = [string](Get-JsonValue $r 'result')
    $line = Get-JsonValue $r 'line'
    $lineText = [string](Get-JsonValue $line 'text')
    switch ($result) {
        'match' {
            Write-GOk "Board meldet: $lineText"
            $script:StepNote = $BootReadyPattern
            return $true
        }
        'fail' {
            Write-GError "Fehlerzeile vom Board: $lineText"
            $script:StepNote = "Fehlerzeile: $lineText"
            Show-DbgmonWarnLines -Info $Info
            return $false
        }
        'timeout' {
            $script:StepNote = "kein '$BootReadyPattern' innerhalb $BootReadyWaitSeconds s"
            Show-DbgmonWarnLines -Info $Info
            return $false
        }
        default {
            $script:StepNote = "unerwartete Antwort von /api/wait: '$result'"
            return $false
        }
    }
}

# ---------------------------------------------------------------------------
# Port
# ---------------------------------------------------------------------------

function Get-EnvLocalPort {
    if (-not (Test-Path -LiteralPath $EnvLocalFile -PathType Leaf)) { return $null }
    $text = [System.IO.File]::ReadAllText($EnvLocalFile)
    $m = [regex]::Match($text, '(?m)^\s*\$env:ESP_PORT\s*=\s*''([^'']*)''')
    if ($m.Success -and ($m.Groups[1].Value.Trim() -ne '')) {
        return $m.Groups[1].Value.Trim().ToUpperInvariant()
    }
    return $null
}

function Test-ComPortName {
    param([string]$Value)
    return ($Value -match '^(?i)COM[0-9]+$')
}

function Find-EspPortSafe {
    try {
        return (Find-EspSerialPort)
    }
    catch {
        Write-GHint "Windows-Geraeteliste nicht lesbar: $($_.Exception.Message)"
        return $null
    }
}

# Bestimmt den Flash-Port. Liefert ein Objekt mit Port ('COMn' oder $null) und Source; Source 'skip' = ueberspringen.
# Last resort is the EFFECTIVE port of the project in the debugMonitor (pinned or found, text in Source). The flash target needs
# an explicit --port (it never guesses), so that port is passed on as --port.
function Select-FlashPort {
    param($MonitorInfo)
    $chosen = $null
    $source = ''
    if ($Port -ne '') {
        $chosen = $Port.ToUpperInvariant(); $source = 'Parameter -Port'
    }
    else {
        $fromFile = Get-EnvLocalPort
        if ($null -ne $fromFile) {
            $chosen = $fromFile; $source = 'ESP_PORT aus .env.local.ps1'
        }
        elseif (-not [string]::IsNullOrWhiteSpace($env:ESP_PORT)) {
            $chosen = $env:ESP_PORT.Trim().ToUpperInvariant(); $source = 'ESP_PORT der Sitzung'
        }
    }

    if ($null -ne $chosen) {
        # Nur ein Hinweis, falls der vorgegebene Port nicht zu den erkannten Adaptern passt.
        $found = Find-EspPortSafe
        if ($null -ne $found) {
            $ports = @($found.Candidates | ForEach-Object { $_.Port })
            if ($ports.Count -eq 0) {
                Write-GHint 'Hinweis: kein CH340-/CP210x-Adapter in der Windows-Geraeteliste (Board nicht angeschlossen oder anderer USB-UART-Chip).'
            }
            elseif (-not ($ports -contains $chosen)) {
                Write-GHint ("{0} gehoert zu keinem erkannten Adapter (erkannt: {1}). Ggf. mit -Port korrigieren oder setup.ps1 erneut ausfuehren." -f $chosen, ($ports -join ', '))
            }
        }
        return [pscustomobject]@{ Port = $chosen; Source = $source }
    }

    Write-GInfo 'Kein Port vorgegeben; suche CH340-/CP210x-Adapter (nur Windows-Geraeteliste, kein Portzugriff).'
    $found = Find-EspPortSafe
    if (($null -ne $found) -and ($found.Status -eq 'Eins')) {
        return [pscustomobject]@{ Port = $found.Port; Source = ("erkannt: '{0}'" -f $found.Candidates[0].Name) }
    }

    $monPort = $null
    $monText = ''    # "COM5 (gefunden)" / "COM3 (fest)"
    $monSource = ''  # source text for the chosen port
    if (($null -ne $MonitorInfo) -and $MonitorInfo.Reachable -and ($null -ne $MonitorInfo.ProjectId) -and
        (-not [string]::IsNullOrEmpty($MonitorInfo.ProjectPort))) {
        $monPort = $MonitorInfo.ProjectPort.Trim().ToUpperInvariant()
        $monText = Format-ProjectPort $MonitorInfo
        $monSource = 'wirksamer Port des debugMonitor-Projekts'
        if ($MonitorInfo.ProjectPortPinned -eq $true) { $monSource += ', fest' }
        elseif ($MonitorInfo.ProjectPortPinned -eq $false) { $monSource += ', vom Monitor gefunden' }
    }

    if (($null -ne $found) -and ($found.Status -eq 'Mehrere')) {
        $cands = @($found.Candidates)
        Write-GHint "$($cands.Count) Adapter gefunden:"
        for ($i = 0; $i -lt $cands.Count; $i++) {
            Write-Host ("           [{0}] {1}  '{2}'" -f ($i + 1), $cands[$i].Port, $cands[$i].Name)
        }
        if ($Auto) {
            Write-GInfo "Nehme den ersten (-Auto): $($cands[0].Port)"
            return [pscustomobject]@{ Port = $cands[0].Port; Source = 'erster von mehreren Adaptern (-Auto)' }
        }
        while ($true) {
            $answer = Read-Host '[guided] Port waehlen: Nummer (Enter = 1), COMn oder [s]ueberspringen'
            if ($null -eq $answer) { $answer = '' }
            $answer = $answer.Trim()
            if ($answer -eq '') { $answer = '1' }
            if ($answer -ieq 's') { return [pscustomobject]@{ Port = $null; Source = 'skip' } }
            if (Test-ComPortName $answer) {
                return [pscustomobject]@{ Port = $answer.ToUpperInvariant(); Source = 'eingegeben' }
            }
            $n = 0
            if ([int]::TryParse($answer, [ref]$n) -and ($n -ge 1) -and ($n -le $cands.Count)) {
                return [pscustomobject]@{ Port = $cands[$n - 1].Port; Source = ("ausgewaehlt: '{0}'" -f $cands[$n - 1].Name) }
            }
            Write-GHint 'Ungueltige Eingabe.'
        }
    }

    Write-GHint 'Kein CH340-/CP210x-Adapter mit COM-Port gefunden (Board angeschlossen? Treiber installiert?).'
    if ($null -ne $script:PortBeforeSetup) {
        Write-GHint ("Vor dem Setup stand ESP_PORT = {0} in .env.local.ps1." -f $script:PortBeforeSetup)
    }
    if ($null -ne $monPort) {
        Write-GInfo ("Der debugMonitor hat fuer das Projekt '{0}' den wirksamen Port {1}." -f $MonitorInfo.ProjectName, $monText)
    }
    if ($Auto) {
        if ($null -ne $script:PortBeforeSetup) {
            return [pscustomobject]@{ Port = $script:PortBeforeSetup; Source = 'bisheriges ESP_PORT (vor dem Setup, -Auto)' }
        }
        if ($null -ne $monPort) {
            return [pscustomobject]@{ Port = $monPort; Source = $monSource }
        }
        return [pscustomobject]@{ Port = $null; Source = 'skip' }
    }
    $prompt = '[guided] Port eingeben (z. B. COM3) oder [s]ueberspringen'
    if ($null -ne $script:PortBeforeSetup) {
        $prompt = ('[guided] Port eingeben (Enter = {0}, bisheriges ESP_PORT) oder [s]ueberspringen' -f $script:PortBeforeSetup)
    }
    elseif ($null -ne $monPort) {
        $prompt = ('[guided] Port eingeben (z. B. COM3), Enter = {0}, wirksamer Port des debugMonitor-Projekts, [s]ueberspringen' -f $monText)
    }
    while ($true) {
        $answer = Read-Host $prompt
        if ($null -eq $answer) { $answer = '' }
        $answer = $answer.Trim()
        if (($answer -eq '') -and ($null -ne $script:PortBeforeSetup)) {
            return [pscustomobject]@{ Port = $script:PortBeforeSetup; Source = 'bisheriges ESP_PORT (vor dem Setup)' }
        }
        if (($answer -eq '') -and ($null -ne $monPort)) {
            return [pscustomobject]@{ Port = $monPort; Source = $monSource }
        }
        if ($answer -ieq 's') { return [pscustomobject]@{ Port = $null; Source = 'skip' } }
        if (Test-ComPortName $answer) {
            return [pscustomobject]@{ Port = $answer.ToUpperInvariant(); Source = 'eingegeben' }
        }
        Write-GHint 'Ungueltige Eingabe (erwartet: COMn oder s).'
    }
}

# ---------------------------------------------------------------------------
# Schritte
# ---------------------------------------------------------------------------

function Show-Header {
    param([string]$PsExe)
    $mode = 'interaktiv'
    if ($Auto) { $mode = '-Auto (keine Rueckfragen, Flash nur als Trockenlauf, keine Pruefung)' }
    Write-Host '[guided] Gefuehrte Einrichtung und erster Build (ESP32 NodeMCU)' -ForegroundColor Cyan
    Write-GInfo "Repo:       $RepoRoot"
    Write-GInfo ("PowerShell: {0} ({1}), Kindprozesse: {2}" -f $PSVersionTable.PSVersion, $PSVersionTable.PSEdition, $PsExe)
    Write-GInfo "Modus:      $mode"
    if ($script:EnvActive) { Write-GInfo "Umgebung:   dieses Repos bereits aktiv (ESP_ENV_ACTIVE = $env:ESP_ENV_ACTIVE)" }
    Write-GInfo 'Schritte:'
    Write-GInfo '  0. Vorbedingungen  PlatformIO-Home mit penv (python.exe, pio.exe)'
    Write-GInfo '  1. Setup           setup.ps1 (Bazel, Pins, MSYS2-GCC, SDK-Kopie, COM-Port, vendor\, uv)'
    Write-GInfo '  2. Umgebung        start_env.ps1 pruefen (im Kindprozess)'
    Write-GInfo '  3. Build           .\bz.ps1 build //... (Firmware und PC-Programme)'
    Write-GInfo "  4. Flash           Handshake mit dem debugMonitor, Trockenlauf, dann auf Nachfrage .\bz.ps1 run //src:flash"
    Write-GInfo "  5. Pruefung        debugMonitor: warten auf '$BootReadyPattern' (optional)"
    Write-GInfo 'Vor jedem Schritt wird die Befehlszeile gezeigt und nachgefragt.'
}

function Test-Preconditions {
    Write-GStep '0/5 Vorbedingungen'
    foreach ($f in @($SetupScript, $StartEnvScript, $BzScript)) {
        if (-not (Test-Path -LiteralPath $f -PathType Leaf)) {
            Write-GError "Skript fehlt: $f"
            return $false
        }
    }
    $pioHome = $env:PLATFORMIO_CORE_DIR
    $pioSource = 'PLATFORMIO_CORE_DIR'
    if ([string]::IsNullOrWhiteSpace($pioHome)) {
        $pioHome = Join-Path $env:USERPROFILE '.platformio'
        $pioSource = 'Standard'
    }
    $missing = @()
    if (-not (Test-Path -LiteralPath $pioHome -PathType Container)) {
        $missing += "PlatformIO-Home $pioHome"
    }
    else {
        foreach ($exe in @('penv\Scripts\python.exe', 'penv\Scripts\pio.exe')) {
            $p = Join-Path $pioHome $exe
            if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { $missing += $p }
        }
    }
    if ($missing.Count -gt 0) {
        Write-GError ("PlatformIO fehlt oder ist unvollstaendig: {0}" -f ($missing -join '; '))
        Write-GHint 'PlatformIO installieren (z. B. die VS-Code-Erweiterung "PlatformIO IDE"; sie legt ~/.platformio mit penv an),'
        Write-GHint 'VS Code einmal starten, bis die Installation fertig ist, dann dieses Skript erneut ausfuehren.'
        Write-GHint 'Abweichender Ort: Umgebungsvariable PLATFORMIO_CORE_DIR setzen. Dieses Skript installiert nichts selbst.'
        return $false
    }
    Write-GOk "PlatformIO-Home ok ($pioSource): $pioHome"
    return $true
}

function Invoke-SetupStep {
    param([string]$PsExe)
    Write-GStep '1/5 Setup (setup.ps1)'
    if ($SkipSetup) {
        Write-GHint 'Uebersprungen (-SkipSetup).'
        Add-Result -Step 'Setup' -Result 'uebersprungen' -Note '-SkipSetup'
        return 'skip'
    }
    if ($script:EnvActive -and (-not $ForceSetup)) {
        Write-GInfo ("Umgebung bereits aktiv ({0}) - Setup und Umgebungspruefung entfallen (erzwingen mit -ForceSetup)." -f $env:ESP_ENV_ACTIVE)
        Add-Result -Step 'Setup' -Result 'uebersprungen' -Note 'Umgebung aktiv'
        return 'skip'
    }
    Write-GInfo 'setup.ps1 ist idempotent (mehrfach ausfuehrbar) und'
    Write-GInfo '  - laedt/prueft das portable Bazel nach tools\bazel (SHA-256 gepinnt),'
    Write-GInfo '  - prueft die PlatformIO-Pakete gegen tools\pio-pins.yaml, installiert fehlende nach,'
    Write-GInfo '  - sucht den PC-Compiler MSYS2-GCC (Pflicht: Simulator und Tests; ohne ihn baut //... nicht),'
    Write-GInfo '  - erkennt den COM-Port des Boards (ESP_PORT) und den debugMonitor-Ordner (optional, DBGMON_ROOT),'
    Write-GInfo '  - schreibt .env.local.ps1 (u. a. HOST_CC_*, APP_WLAN_STATUS), legt die SDK-Kopie libs\pIO-IDF an,'
    Write-GInfo '  - vendort die Bazel-Abhaengigkeiten nach vendor\ (startet den Bazel-Server),'
    Write-GInfo '  - laedt uv samt gepinntem Python nach tools\uv (Analyse-Skripte unter helper\analysis).'
    Write-GInfo 'Beim ersten Lauf braucht es Netz (Bazel, ggf. pio-Pakete, uv und Python, ca. 80 MB fuer vendor\).'
    Write-GHint 'MSYS2 (UCRT64, GCC mind. 13) muss installiert sein; liegt es nicht an einem ueblichen Ort: -Msys2Root <Ordner>.'
    $question = 'Ausfuehren? [J]a / [s]ueberspringen / [a]bbrechen'
    if (Test-Path -LiteralPath $EnvLocalFile -PathType Leaf) {
        Write-GHint 'Bereits eingerichtet (.env.local.ps1 vorhanden). Ein erneuter Lauf prueft alles noch einmal.'
        $question = 'Erneut pruefen? [J]a / [s]ueberspringen / [a]bbrechen'
    }
    Write-GHint 'Board jetzt per USB anschliessen, damit setup.ps1 den COM-Port erkennt (ESP_PORT).'
    Write-GHint 'Ohne Board laeuft setup.ps1 trotzdem; der Port wird dann beim Flashen bestimmt.'
    $setupArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $SetupScript)
    if ($Msys2Root -ne '') { $setupArgs += @('-Msys2Root', $Msys2Root) }
    if ($DbgmonRoot -ne '') { $setupArgs += @('-DbgmonRoot', $DbgmonRoot) }
    if ($WlanStatus -ne '') { $setupArgs += @('-WlanStatus', $WlanStatus) }
    $portBefore = Get-EnvLocalPort
    $r = Invoke-GuidedStep -Name 'Setup' -Question $question `
        -CommandLines @(Format-CommandLine $PsExe $setupArgs) `
        -Action {
        $code = Invoke-ChildProcess -FilePath $PsExe -Arguments $setupArgs
        if ($code -ne 0) { $script:StepNote = "setup.ps1 endete mit Exit $code (Meldung oben)" }
        return ($code -eq 0)
    }
    # setup.ps1 schreibt ESP_PORT nur bei genau einem erkannten Adapter; ohne Board faellt
    # ein vorher gesetzter Port weg. Darauf hinweisen und ihn beim Flashen vorschlagen.
    if (($null -ne $portBefore) -and ($null -eq (Get-EnvLocalPort))) {
        $script:PortBeforeSetup = $portBefore
        Write-GHint ("setup.ps1 hat ESP_PORT ({0}) aus .env.local.ps1 entfernt, weil kein Adapter erkannt wurde." -f $portBefore)
        Write-GHint 'Board anschliessen und setup.ps1 erneut ausfuehren, oder beim Flashen den Port angeben (-Port).'
    }
    return $r
}

function Test-EspEnvironmentChild {
    param([string]$PsExe, [string]$Command)
    $oldEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $out = @(& $PsExe -NoProfile -ExecutionPolicy Bypass -Command $Command 2>&1)
        $code = $LASTEXITCODE
    }
    finally {
        $ErrorActionPreference = $oldEap
    }
    $active = $false
    $failed = $false
    foreach ($o in $out) {
        $t = [string]$o
        if ($t.StartsWith('#< CLIXML') -or $t.StartsWith('<Objs')) { continue }
        $color = 'Gray'
        if ($t -match 'FEHLER|NICHT aktiviert') { $failed = $true; $color = 'Red' }
        elseif ($t -match 'Umgebung aktiv') { $active = $true }
        Write-Host "           $t" -ForegroundColor $color
    }
    if (($code -ne 0) -or $failed -or (-not $active)) {
        $script:StepNote = 'start_env.ps1 hat die Umgebung nicht aktiviert (Meldung oben; ggf. setup.ps1 ausfuehren)'
        return $false
    }
    $script:StepNote = 'start_env.ps1 laesst sich aktivieren'
    return $true
}

function Invoke-EnvStep {
    param([string]$PsExe)
    Write-GStep '2/5 Umgebung pruefen (start_env.ps1)'
    if ($script:EnvActive -and (-not $ForceSetup)) {
        Write-GInfo 'Umgebung bereits aktiv - Umgebungspruefung entfaellt.'
        Add-Result -Step 'Umgebung' -Result 'uebersprungen' -Note 'Umgebung aktiv'
        return 'skip'
    }
    Write-GInfo 'start_env.ps1 laedt .env.local.ps1 und prueft die Pins (Xtensa-gcc, Python, Bazel, PC-Compiler HOST_CC_*, uv).'
    Write-GInfo 'Die Pruefung laeuft in einem Kindprozess; diese Sitzung bleibt unveraendert.'
    $lit = "'" + $StartEnvScript.Replace("'", "''") + "'"
    $cmd = 'Remove-Item Env:ESP_ENV_ACTIVE -ErrorAction SilentlyContinue; . ' + $lit +
    '; if ([string]::IsNullOrEmpty($env:ESP_ENV_ACTIVE)) { exit 1 }; exit 0'
    return (Invoke-GuidedStep -Name 'Umgebung' `
            -CommandLines @(Format-CommandLine $PsExe @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-Command', $cmd)) `
            -Action { Test-EspEnvironmentChild -PsExe $PsExe -Command $cmd })
}

function Invoke-BuildStep {
    Write-GStep '3/5 Build (bz build //...)'
    Write-GInfo 'Baut alle Ziele (Firmware, Images und PC-Programme). Der erste Build dauert einige Minuten.'
    $bzArgs = @('build', '//...')
    $r = Invoke-GuidedStep -Name 'Build' -CommandLines @(Format-BzCommand $bzArgs) -Action {
        $code = Invoke-Bz -BzArgs $bzArgs
        if ($code -ne 0) {
            $script:StepNote = "Bazel endete mit Exit $code"
            return $false
        }
        $script:StepNote = 'Images unter bazel-bin\src\image\'
        return $true
    }
    if ($r -eq 'ok') {
        $imageDir = Join-Path $RepoRoot 'bazel-bin\src\image'
        Write-GInfo "Images: $imageDir"
        if (Test-Path -LiteralPath $imageDir -PathType Container) {
            Get-ChildItem -LiteralPath $imageDir -File | ForEach-Object {
                Write-Host ("           {0,-16} {1,9} Bytes" -f $_.Name, $_.Length)
            }
        }
    }
    return $r
}

# Liefert 'ok' (geflasht), 'dry' (nur Trockenlauf), 'skip', 'fail' oder 'abort'.
function Invoke-FlashStep {
    Write-GStep '4/5 Flash (bz run //src:flash)'
    if ($NoFlash) {
        Write-GHint 'Uebersprungen (-NoFlash).'
        Add-Result -Step 'Flash-Trockenlauf' -Result 'uebersprungen' -Note '-NoFlash'
        Add-Result -Step 'Flash' -Result 'uebersprungen' -Note '-NoFlash'
        return 'skip'
    }
    $mon = Get-DbgmonInfo  # read-only handshake; the monitor is optional
    $sel = Select-FlashPort -MonitorInfo $mon
    if ($sel.Source -eq 'skip') {
        Write-GHint 'Kein Port - Flash uebersprungen. Spaeter: .\bz.ps1 run //src:flash ''--'' --port COMn'
        Add-Result -Step 'Flash-Trockenlauf' -Result 'uebersprungen' -Note 'kein Port bestimmbar'
        Add-Result -Step 'Flash' -Result 'uebersprungen' -Note 'kein Port bestimmbar'
        return 'skip'
    }
    $portArgs = @()
    if ($null -ne $sel.Port) {
        $script:SelectedPort = $sel.Port
        $portArgs = @('--port', $sel.Port)
        Write-GInfo ("Port: {0} ({1})" -f $sel.Port, $sel.Source)
    }
    else {
        Write-GInfo "Port: ohne --port ($($sel.Source))"
    }
    $flashPortText = ''
    if ($null -ne $sel.Port) { $flashPortText = $sel.Port }
    Show-DbgmonInfo -Info $mon -FlashPort $flashPortText
    $boardBlocks = Test-BoardBlocksFlash -Info $mon -FlashPort $flashPortText

    Write-GInfo 'Zuerst der Trockenlauf: zeigt die esptool-Kommandozeile, prueft die Dateien und nennt den Flash-Weg'
    Write-GInfo '(Daemon-Flash oder eigenes esptool mit Port-Freigabe); oeffnet keinen Port. "bz run" baut das Flash-Ziel bei Bedarf selbst.'
    $dryArgs = @('run', '//src:flash', '--', '--dry-run') + $portArgs
    $r = Invoke-GuidedStep -Name 'Flash-Trockenlauf' -CommandLines @(Format-BzCommand $dryArgs) -Action {
        $code = Invoke-Bz -BzArgs $dryArgs
        if ($code -ne 0) {
            $script:StepNote = "Trockenlauf endete mit Exit $code"
            return $false
        }
        return $true
    }
    if ($r -eq 'abort') { return 'abort' }
    if ($r -ne 'ok') {
        Skip-Steps -Steps @('Flash') -Reason 'Trockenlauf nicht erfolgreich'
        return $r
    }

    if ($Auto) {
        Write-GHint 'Echtes Flashen entfaellt mit -Auto (nur Trockenlauf).'
        Add-Result -Step 'Flash' -Result 'uebersprungen' -Note '-Auto: nur Trockenlauf'
        return 'dry'
    }

    if ($boardBlocks) {
        Write-GError ("Flash nicht angeboten: Das Board gehoert Projekt {0}; das Flash-Ziel wuerde mit Exit {1} (device_owned) verweigern." -f
            $mon.BoardOwner, $ExitDeviceOwned)
        Write-GHint 'Zuordnung zuerst mit dem Nutzer klaeren, dann dieses Skript erneut starten.'
        Add-Result -Step 'Flash' -Result 'uebersprungen' -Note ("Board gehoert Projekt {0} (device_owned)" -f $mon.BoardOwner)
        return 'dry'
    }

    Write-GInfo 'Jetzt kann das Board geflasht werden:'
    Write-GHint 'Ein offenes "bz run //src:monitor" im miniterm-Modus vorher schliessen (es belegt den Port).'
    if ($mon.Reachable) {
        if ($mon.DaemonFlash -and $mon.ProjectKnown) {
            Write-GInfo 'debugMonitor laeuft und kann flashen: Der Daemon flasht selbst mit seinem eigenen esptool (Fortschritt in der Konsole und in der Web-UI) und startet das Board danach neu.'
            Write-GInfo 'Schlaegt der Daemon-Flash nicht an, geht es mit Port-Freigabe und eigenem esptool weiter; erzwingen: --local.'
        }
        else {
            Write-GInfo 'debugMonitor laeuft: Das Flash-Ziel laesst den Port freigeben, flasht mit eigenem esptool und holt den Port danach zurueck (Flash-Hook).'
        }
        if ($mon.Board -eq 'other') {
            Write-GHint 'Das Board-Urteil gilt fuer einen anderen Port als den zu flashenden; das Flash-Ziel entscheidet beim Flash selbst (Exit 5).'
        }
    }
    else {
        Write-GInfo 'debugMonitor laeuft nicht (optional; ohne ihn entfaellt die automatische Pruefung).'
    }
    $flashArgs = @('run', '//src:flash')
    if ($portArgs.Count -gt 0) { $flashArgs += @('--') + $portArgs }
    $script:VerifyAfter = -1
    $r = Invoke-GuidedStep -Name 'Flash' -CommandLines @(Format-BzCommand $flashArgs) `
        -Question 'Jetzt flashen? [j/N]' -Keys @('j', 'n') -Default 'n' -SkipNote 'nicht geflasht (nur Trockenlauf)' `
        -Action {
        if ($mon.Reachable -and ($null -ne $mon.ProjectId)) {
            # Cursor vor dem Flashen, damit die Pruefung nur Zeilen nach dem Neustart sieht.
            $script:VerifyAfter = Get-DbgmonLastId -Info $mon
        }
        $code = Invoke-Bz -BzArgs $flashArgs
        if ($code -eq $ExitDeviceOwned) {
            # 409 device_owned: the board is registered only for other projects; nothing was flashed.
            $script:NoRetry = $true
            $script:StepNote = "nicht geflasht: Board gehoert einem anderen Projekt des debugMonitors (device_owned, Exit $code)"
            Write-GHint 'Nicht wiederholen: Die Zuordnung des Boards zuerst mit dem Nutzer klaeren.'
            Write-GHint ("Ein Flash trotzdem nur mit ausdruecklicher Zustimmung des Nutzers: " +
                ".\bz.ps1 run //src:flash '--' --force-flash (ordnet das Board diesem Projekt zusaetzlich zu).")
            return $false
        }
        if ($code -ne 0) {
            $script:StepNote = "Flash endete mit Exit $code"
            return $false
        }
        $script:StepNote = 'geflasht'
        if ($null -ne $sel.Port) { $script:StepNote = "geflasht ($($sel.Port))" }
        return $true
    }
    if ($r -eq 'ok') {
        $script:FlashedPort = $sel.Port
        return 'ok'
    }
    if ($r -eq 'skip') { return 'dry' }
    return $r
}

function Invoke-VerifyStep {
    Write-GStep '5/5 Pruefung (debugMonitor)'
    $expect = "Erwartet: die Firmware-Zeile '$BootReadyPattern in <n> ms' (Ende von boot())."
    $flashPort = ''
    if ($null -ne $script:FlashedPort) { $flashPort = $script:FlashedPort }
    $mon = Get-DbgmonInfo
    if (-not $mon.Reachable) {
        foreach ($h in $mon.Hints) { Write-GHint $h }
        Write-GHint 'Ausgabe selbst ansehen (der debugMonitor wird hier nie gestartet):  .\bz.ps1 run //src:monitor (ohne Monitor: miniterm)'
        Write-GHint "$expect Beenden mit Strg+]."
        Add-Result -Step 'Pruefung' -Result 'uebersprungen' -Note 'debugMonitor nicht erreichbar'
        return 'skip'
    }
    Show-DbgmonInfo -Info $mon -FlashPort $flashPort
    if (-not $mon.ProjectKnown) {
        Write-GHint "Logs dann im debugMonitor (Web-UI $($mon.BaseUrl)) ansehen. $expect"
        Add-Result -Step 'Pruefung' -Result 'uebersprungen' -Note 'Projekt im debugMonitor unbekannt'
        return 'skip'
    }
    if ($mon.Breaking) {
        Add-Result -Step 'Pruefung' -Result 'uebersprungen' -Note "debugMonitor $($mon.Version) nicht kompatibel zu $DbgmonKnownVersion (breaking)"
        return 'skip'
    }
    if ($mon.Board -eq 'other') {
        Write-GHint "Die Zeilen des Boards gehen an Projekt $($mon.BoardOwner), nicht an dieses. $expect"
        Add-Result -Step 'Pruefung' -Result 'uebersprungen' -Note "Board gehoert Projekt $($mon.BoardOwner)"
        return 'skip'
    }
    if ([string]::IsNullOrEmpty([string]$mon.Board)) {
        Add-Result -Step 'Pruefung' -Result 'uebersprungen' -Note 'Projekt hat im debugMonitor keinen Port'
        return 'skip'
    }
    Write-GInfo "Der debugMonitor liest den Port mit; geprueft wird nur lesend per /api/wait. $expect"
    return (Invoke-GuidedStep -Name 'Pruefung' -CommandLines @("GET $($mon.BaseUrl)$(Get-BootReadyWaitPath $mon)") `
            -Action { Wait-BootReady -Info $mon })
}

function Show-Summary {
    Write-GStep 'Zusammenfassung'
    $rows = New-Object System.Collections.Generic.List[object]
    foreach ($s in $StepOrder) {
        $hit = $null
        foreach ($r in $script:Results) { if ($r.Step -eq $s) { $hit = $r } }
        if ($null -eq $hit) {
            $hit = [pscustomobject]@{ Step = $s; Result = 'nicht ausgefuehrt'; Duration = ''; Note = '' }
        }
        $rows.Add($hit)
    }
    Write-Host ('           {0,-18} {1,-18} {2,-12} {3}' -f 'Schritt', 'Ergebnis', 'Dauer', 'Hinweis')
    Write-Host ('           {0,-18} {1,-18} {2,-12} {3}' -f '-------', '--------', '-----', '-------')
    foreach ($row in $rows) {
        $color = 'Yellow'
        if ($row.Result -eq 'ok') { $color = 'Green' }
        elseif (($row.Result -eq 'Fehler') -or ($row.Result -eq 'abgebrochen')) { $color = 'Red' }
        Write-Host ('           {0,-18} {1,-18} {2,-12} {3}' -f $row.Step, $row.Result, $row.Duration, $row.Note) -ForegroundColor $color
    }
    return $rows
}

function Show-NextSteps {
    param($Rows)
    $byStep = @{}
    foreach ($r in $Rows) { $byStep[$r.Step] = $r.Result }
    Write-GStep 'Naechste Befehle'
    if (($byStep['Setup'] -eq 'Fehler') -or (($byStep['Umgebung'] -eq 'Fehler') -and -not (Test-Path -LiteralPath $EnvLocalFile))) {
        Write-GCommand '.\setup.ps1' 'Einrichtung wiederholen (Meldung oben beachten)'
    }
    # The script never ends the caller's environment; deactivate-esp is only suggested together with activating it.
    if (-not $script:EnvActive) {
        Write-GCommand '. .\start_env.ps1' 'Umgebung in der Sitzung aktivieren (oder VS-Code-Terminalprofil "ESP32 env")'
        Write-GCommand 'deactivate-esp' 'Umgebung wieder beenden'
    }
    if ($byStep['Build'] -ne 'ok') {
        Write-GCommand 'bz build //...' 'alles bauen; Images unter bazel-bin\src\image\'
    }
    if ($byStep['Flash'] -ne 'ok') {
        $p = 'COMn'
        if ($Port -ne '') { $p = $Port.ToUpperInvariant() }
        elseif ($null -ne $script:SelectedPort) { $p = $script:SelectedPort }
        Write-GCommand ("bz run //src:flash '--' --port " + $p) 'Board flashen (Trockenlauf: zusaetzlich --dry-run)'
    }
    Write-GCommand 'bz run //tools/fw:test' 'Fachtests: Scheduler, Tasten-Entprellung, Panel-Geometrie'
    Write-GCommand 'bz run //tools/sim:test' 'Fachtests des Simulators'
    Write-GCommand 'bz run //src:monitor' 'laeuft der debugMonitor: dessen Live-Zeilen (REST); sonst miniterm auf dem Port'
    Write-GCommand ("$DbgmonWrapperCmd wait `"$BootReadyPattern`" --timeout $BootReadyWaitSeconds --fail-on-error") `
        'Pruefung ueber den debugMonitor (wenn er laeuft)'
    Write-GCommand "$DbgmonWrapperCmd tail -n 50" 'letzte Zeilen des Boards'
    Write-GCommand "$DbgmonWrapperCmd lines --session current --level warn" 'Warnungen und Fehler der laufenden Sitzung'
    Write-GCommand "$DbgmonWrapperCmd lib check libs/NexLogMonitor" 'Lib-Kern gegen die Referenz pruefen'
}

function Write-GCommand {
    param([string]$Command, [string]$Description)
    Write-GInfo (("  {0,-64} {1}" -f $Command, $Description).TrimEnd())
}

# ---------------------------------------------------------------------------
# Hauptablauf
# ---------------------------------------------------------------------------

function Invoke-Main {
    $psExe = Get-PowerShellExe
    Test-EnvironmentActive
    Show-Header -PsExe $psExe
    if ($null -ne $script:EnvActiveOther) {
        # bz.ps1 would try to activate this repo on top of the foreign environment; stop instead.
        Write-GError ("In dieser Sitzung ist die Umgebung eines anderen Repos aktiv (ESP_ENV_ACTIVE = {0})." -f $script:EnvActiveOther)
        Write-GHint 'Zuerst "deactivate-esp" ausfuehren (oder eine neue Sitzung starten), dann dieses Skript erneut starten.'
        return 1
    }
    if (-not (Test-Preconditions)) { return 1 }
    $setupParams = (($Msys2Root -ne '') -or ($DbgmonRoot -ne '') -or ($WlanStatus -ne ''))
    if ($SkipSetup -and $setupParams) {
        Write-GHint '-Msys2Root, -DbgmonRoot und -WlanStatus werden ignoriert, weil -SkipSetup gesetzt ist.'
    }
    elseif ($script:EnvActive -and (-not $ForceSetup) -and $setupParams) {
        Write-GHint '-Msys2Root, -DbgmonRoot und -WlanStatus werden ignoriert, weil die Umgebung aktiv ist (Setup erzwingen: -ForceSetup).'
    }

    # 1 Setup
    $setup = Invoke-SetupStep -PsExe $psExe
    if (-not $script:Aborted) {
        if (($setup -eq 'fail') -and -not (Test-Path -LiteralPath $EnvLocalFile -PathType Leaf)) {
            Skip-Steps -Steps @('Umgebung', 'Build', 'Flash-Trockenlauf', 'Flash', 'Pruefung') -Reason 'Setup fehlgeschlagen, .env.local.ps1 fehlt'
        }
        else {
            if ($setup -eq 'fail') { Write-GHint 'Setup fehlgeschlagen, .env.local.ps1 existiert aber - es geht mit dem vorhandenen Stand weiter.' }

            # 2 Umgebung
            $envState = Invoke-EnvStep -PsExe $psExe
            if (-not $script:Aborted) {
                if ($envState -eq 'fail') {
                    Skip-Steps -Steps @('Build', 'Flash-Trockenlauf', 'Flash', 'Pruefung') -Reason 'Umgebung nicht aktivierbar (bz braucht dieselbe Umgebung)'
                }
                else {
                    # 3 Build
                    $build = Invoke-BuildStep
                    if (-not $script:Aborted) {
                        if ($build -eq 'fail') {
                            Skip-Steps -Steps @('Flash-Trockenlauf', 'Flash', 'Pruefung') -Reason 'Build fehlgeschlagen'
                        }
                        else {
                            if ($build -eq 'skip') { Write-GHint 'Build uebersprungen: "bz run //src:flash" baut das Flash-Ziel bei Bedarf selbst.' }

                            # 4 Flash
                            $flash = Invoke-FlashStep
                            if (-not $script:Aborted) {
                                # 5 Pruefung
                                if ($flash -eq 'ok') {
                                    if ($Auto) {
                                        Add-Result -Step 'Pruefung' -Result 'uebersprungen' -Note '-Auto'
                                    }
                                    else {
                                        $null = Invoke-VerifyStep
                                    }
                                }
                                else {
                                    $why = 'nur nach echtem Flash'
                                    if ($NoFlash) { $why = '-NoFlash' }
                                    elseif ($Auto) { $why = '-Auto' }
                                    Add-Result -Step 'Pruefung' -Result 'uebersprungen' -Note $why
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    $rows = Show-Summary
    Show-NextSteps -Rows $rows
    $failed = @($rows | Where-Object { $_.Result -eq 'Fehler' }).Count
    if ($script:Aborted) {
        Write-GError 'Ablauf abgebrochen.'
        return 1
    }
    if ($failed -gt 0) {
        Write-GError "$failed Schritt(e) fehlgeschlagen."
        return 1
    }
    Write-GOk 'Fertig, kein Schritt fehlgeschlagen.'
    return 0
}

try {
    $exitCode = Invoke-Main
}
catch {
    Write-GError $_.Exception.Message
    $exitCode = 1
}
exit $exitCode
