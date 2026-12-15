<#
.SYNOPSIS
    Gefuehrte Einrichtung und erster Build: Setup -> Umgebung -> Build -> Flash -> Pruefung.

.DESCRIPTION
    Interaktiver Ablauf fuer den ersten Start auf einem neuen Rechner. Das Skript
    orchestriert nur die vorhandenen Skripte und dupliziert deren Logik nicht:
      0. Vorbedingungen: PlatformIO-Home (PLATFORMIO_CORE_DIR oder ~/.platformio) mit
         penv\Scripts\python.exe und pio.exe. Fehlt es: Meldung und Abbruch.
      1. Setup: setup.ps1 als Kindprozess (gleiche PowerShell-Edition), Exit-Code wird
         ausgewertet. -Msys2Root wird durchgereicht.
      2. Umgebung: start_env.ps1 wird in einem Kindprozess per Dot-Source geladen und
         geprueft (die Sitzung des Aufrufers bleibt unveraendert).
      3. Build: .\bz.ps1 build //... (Dauer wird angezeigt).
      4. Flash: Port bestimmen (-Port, sonst ESP_PORT aus .env.local.ps1, sonst ESP_PORT
         der Sitzung, sonst Erkennung per tools\ps\esp-port.ps1, die nur die
         Windows-Geraeteliste liest). Immer zuerst der Trockenlauf
         "bz run //src:flash '--' --dry-run", danach die ausdrueckliche Frage
         "Jetzt flashen? [j/N]" (Standard: nein).
      5. Pruefung (optional, nur nach echtem Flash): Ist der debugMonitor erreichbar,
         wartet das Skript per GET /api/wait bis zu 90 s auf "Hardware-Test beendet"
         (fail_on_error) und zeigt bei Fehlschlag die letzten Warnungen/Fehler.
         Sonst nur ein Hinweis auf "bz run //src:monitor".
      6. Zusammenfassung: Schritt / Ergebnis / Dauer / Hinweis und naechste Befehle.

    Vor jedem Schritt zeigt das Skript die genaue Befehlszeile und fragt
    [J]a / [s]ueberspringen / [a]bbrechen. Schlaegt ein Schritt fehl:
    [w]iederholen / [s]ueberspringen / [A]bbrechen. Abhaengige Folgeschritte (z. B.
    Flash nach fehlgeschlagenem Build) werden mit Begruendung uebersprungen.

    Das Skript startet nie den debugMonitor und ruft von dessen API nur lesende
    Endpunkte auf (/api/status, /api/lines, /api/wait). Es oeffnet selbst keinen
    COM-Port; das tut nur das Flash-Ziel nach ausdruecklicher Bestaetigung.
    Installiert nichts global.

    Exit-Code: 0, wenn kein Schritt fehlgeschlagen ist und nicht abgebrochen wurde,
    sonst 1.

.PARAMETER Port
    Serieller Port des Boards fuer den Flash-Schritt (COMn). Hat Vorrang vor ESP_PORT
    und der automatischen Erkennung.

.PARAMETER Msys2Root
    Wird an setup.ps1 durchgereicht (Wurzel der MSYS2-Installation, nur fuer den
    Emulator noetig).

.PARAMETER SkipSetup
    Schritt 1 (setup.ps1) auslassen, z. B. wenn der Rechner schon eingerichtet ist.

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
    .\guided_build.ps1 -Auto -SkipSetup
#>
[CmdletBinding()]
param(
    [ValidatePattern('^((?i)COM[0-9]+)?$')]
    [string]$Port = '',
    [string]$Msys2Root = '',
    [switch]$SkipSetup,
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

$HwTestDonePattern = 'Hardware-Test beendet'
$HwTestWaitSeconds = 90
$StepOrder = @('Setup', 'Umgebung', 'Build', 'Flash-Trockenlauf', 'Flash', 'Pruefung')

$script:Results = New-Object System.Collections.Generic.List[object]
$script:Aborted = $false
$script:StepNote = ''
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
        $gsChoice = Read-Choice -Question '[w]iederholen / [s]ueberspringen / [A]bbrechen' -Keys @('w', 's', 'a') -Default 'a'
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

# Zustand des debugMonitors: erreichbar? welches Projekt (aus .dbgmon.json, sonst das
# Projekt mit dem Flash-Port)? Ruft nur GET /api/status auf.
function Get-DbgmonInfo {
    param([string]$FlashPort = '')
    $info = [pscustomobject]@{
        Reachable   = $false
        BaseUrl     = $null
        ProjectId   = $null
        ProjectName = $null
        ProjectPort = $null
        Message     = ''
    }
    $base = Get-DbgmonBaseUrl
    if ($null -eq $base) {
        $info.Message = 'debugMonitor abgeschaltet (DBGMON_URL=off).'
        return $info
    }
    $info.BaseUrl = $base
    try {
        $status = Invoke-DbgmonGet -BaseUrl $base -PathAndQuery '/api/status' -TimeoutSec 2
    }
    catch {
        $info.Message = "debugMonitor unter $base nicht erreichbar."
        return $info
    }
    $info.Reachable = $true
    $projects = @(Get-JsonValue $status 'projects' | Where-Object { $null -ne $_ })
    $file = Get-DbgmonProjectFile
    $match = $null
    if ($null -ne $file) {
        foreach ($p in $projects) {
            if ([string](Get-JsonValue $p 'id') -eq $file.Id) { $match = $p; break }
        }
        if ($null -eq $match) {
            $info.Message = ("Projekt '{0}' (id {1} aus .dbgmon.json) ist dem debugMonitor unbekannt. Einrichten (vom Nutzer auszufuehren): uv run --project D:\projekte\arduino\debugMonitor dbgmon init --port COMx" -f $file.Name, $file.Id)
        }
    }
    else {
        $info.Message = '.dbgmon.json fehlt oder ist ungueltig.'
    }
    if (($null -eq $match) -and ($FlashPort -ne '')) {
        foreach ($p in $projects) {
            if ([string](Get-JsonValue $p 'port') -ieq $FlashPort) { $match = $p; break }
        }
        if ($null -ne $match) {
            $info.Message += (" Benutze stattdessen das debugMonitor-Projekt '{0}' am Port {1}." -f (Get-JsonValue $match 'name'), $FlashPort)
        }
    }
    if ($null -ne $match) {
        $info.ProjectId = [string](Get-JsonValue $match 'id')
        $info.ProjectName = [string](Get-JsonValue $match 'name')
        $info.ProjectPort = [string](Get-JsonValue $match 'port')
    }
    return $info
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

# Wartet per /api/wait auf "Hardware-Test beendet". Liefert $true bei match.
function Wait-HardwareTest {
    param($Info)
    $q = (Get-ProjectQuery $Info) +
    '&pattern=' + [uri]::EscapeDataString($HwTestDonePattern) +
    '&timeout=' + $HwTestWaitSeconds + '&fail_on_error=true'
    if ($script:VerifyAfter -ge 0) { $q += '&after=' + $script:VerifyAfter }
    Write-GInfo ("Warte bis zu {0} s auf '{1}' (Projekt {2}) ..." -f $HwTestWaitSeconds, $HwTestDonePattern, $Info.ProjectName)
    try {
        $r = Invoke-DbgmonGet -BaseUrl $Info.BaseUrl -PathAndQuery ('/api/wait' + $q) -TimeoutSec ($HwTestWaitSeconds + 20)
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
            $script:StepNote = 'Hardware-Test beendet'
            return $true
        }
        'fail' {
            Write-GError "Fehlerzeile vom Board: $lineText"
            $script:StepNote = "Fehlerzeile: $lineText"
            Show-DbgmonWarnLines -Info $Info
            return $false
        }
        'timeout' {
            $script:StepNote = "kein '$HwTestDonePattern' innerhalb $HwTestWaitSeconds s"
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

# Bestimmt den Flash-Port. Liefert ein Objekt mit Port ('COMn' oder $null = ohne --port,
# dann gilt der Port des debugMonitor-Projekts) und Source; Source 'skip' = ueberspringen.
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
    if (($null -ne $MonitorInfo) -and $MonitorInfo.Reachable -and ($null -ne $MonitorInfo.ProjectId) -and
        (-not [string]::IsNullOrEmpty($MonitorInfo.ProjectPort))) {
        $monPort = $MonitorInfo.ProjectPort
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
        Write-GInfo ("Der debugMonitor kennt fuer das Projekt '{0}' den Port {1}; das Flash-Ziel nimmt ihn ohne --port." -f $MonitorInfo.ProjectName, $monPort)
    }
    if ($Auto) {
        if ($null -ne $script:PortBeforeSetup) {
            return [pscustomobject]@{ Port = $script:PortBeforeSetup; Source = 'bisheriges ESP_PORT (vor dem Setup, -Auto)' }
        }
        if ($null -ne $monPort) {
            return [pscustomobject]@{ Port = $null; Source = "Port des debugMonitor-Projekts ($monPort)" }
        }
        return [pscustomobject]@{ Port = $null; Source = 'skip' }
    }
    $prompt = '[guided] Port eingeben (z. B. COM3) oder [s]ueberspringen'
    if ($null -ne $script:PortBeforeSetup) {
        $prompt = ('[guided] Port eingeben (Enter = {0}, bisheriges ESP_PORT) oder [s]ueberspringen' -f $script:PortBeforeSetup)
    }
    elseif ($null -ne $monPort) {
        $prompt = '[guided] Port eingeben (z. B. COM3), Enter = Port des debugMonitor-Projekts, [s]ueberspringen'
    }
    while ($true) {
        $answer = Read-Host $prompt
        if ($null -eq $answer) { $answer = '' }
        $answer = $answer.Trim()
        if (($answer -eq '') -and ($null -ne $script:PortBeforeSetup)) {
            return [pscustomobject]@{ Port = $script:PortBeforeSetup; Source = 'bisheriges ESP_PORT (vor dem Setup)' }
        }
        if (($answer -eq '') -and ($null -ne $monPort)) {
            return [pscustomobject]@{ Port = $null; Source = "Port des debugMonitor-Projekts ($monPort)" }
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
    Write-GInfo 'Schritte:'
    Write-GInfo '  0. Vorbedingungen  PlatformIO-Home mit penv (python.exe, pio.exe)'
    Write-GInfo '  1. Setup           setup.ps1 (Bazel, Pins, SDK-Kopie, COM-Port, vendor\)'
    Write-GInfo '  2. Umgebung        start_env.ps1 pruefen (im Kindprozess)'
    Write-GInfo '  3. Build           .\bz.ps1 build //...'
    Write-GInfo "  4. Flash           Trockenlauf, dann auf Nachfrage .\bz.ps1 run //src:flash"
    Write-GInfo "  5. Pruefung        debugMonitor: warten auf '$HwTestDonePattern' (optional)"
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
    Write-GInfo 'setup.ps1 ist idempotent (mehrfach ausfuehrbar) und'
    Write-GInfo '  - laedt/prueft das portable Bazel nach tools\bazel (SHA-256 gepinnt),'
    Write-GInfo '  - prueft die PlatformIO-Pakete gegen tools\pio-pins.yaml, installiert fehlende nach,'
    Write-GInfo '  - erkennt den COM-Port des Boards (ESP_PORT) und optional MSYS2 fuer den Emulator,'
    Write-GInfo '  - schreibt .env.local.ps1, legt die SDK-Kopie libs\pIO-IDF an,'
    Write-GInfo '  - vendort die Bazel-Abhaengigkeiten nach vendor\ (startet den Bazel-Server).'
    Write-GInfo 'Beim ersten Lauf braucht es Netz (Bazel, ggf. pio-Pakete, ca. 80 MB fuer vendor\).'
    $question = 'Ausfuehren? [J]a / [s]ueberspringen / [a]bbrechen'
    if (Test-Path -LiteralPath $EnvLocalFile -PathType Leaf) {
        Write-GHint 'Bereits eingerichtet (.env.local.ps1 vorhanden). Ein erneuter Lauf prueft alles noch einmal.'
        $question = 'Erneut pruefen? [J]a / [s]ueberspringen / [a]bbrechen'
    }
    Write-GHint 'Board jetzt per USB anschliessen, damit setup.ps1 den COM-Port erkennt (ESP_PORT).'
    Write-GHint 'Ohne Board laeuft setup.ps1 trotzdem; der Port wird dann beim Flashen bestimmt.'
    $setupArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $SetupScript)
    if ($Msys2Root -ne '') { $setupArgs += @('-Msys2Root', $Msys2Root) }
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
    Write-GInfo 'start_env.ps1 laedt .env.local.ps1 und prueft die Pins (gcc, Python, Bazel).'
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
    Write-GInfo 'Baut alle Ziele (Firmware und Images). Der erste Build dauert einige Minuten.'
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
    $mon = Get-DbgmonInfo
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
        $mon = Get-DbgmonInfo -FlashPort $sel.Port
    }
    else {
        Write-GInfo "Port: ohne --port ($($sel.Source))"
    }

    Write-GInfo 'Zuerst der Trockenlauf: zeigt die esptool-Kommandozeile und prueft die Dateien,'
    Write-GInfo 'oeffnet keinen Port. "bz run" baut das Flash-Ziel bei Bedarf selbst.'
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

    Write-GInfo 'Jetzt kann das Board geflasht werden:'
    Write-GHint 'Ein offenes "bz run //src:monitor" vorher schliessen (es belegt den Port).'
    if ($mon.Reachable) {
        Write-GInfo 'debugMonitor laeuft: Der Flash-Hook gibt den Port selbst frei und holt ihn danach zurueck.'
        if ($mon.Message -ne '') { Write-GHint $mon.Message }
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
    $expect = "Erwartet: 'ESP32 Hardware-Test - Logger aktiv' ... '$HwTestDonePattern'."
    $flashPort = ''
    if ($null -ne $script:FlashedPort) { $flashPort = $script:FlashedPort }
    $mon = Get-DbgmonInfo -FlashPort $flashPort
    if (-not $mon.Reachable) {
        Write-GHint $mon.Message
        Write-GHint 'Ausgabe selbst ansehen (der debugMonitor wird hier nie gestartet):  .\bz.ps1 run //src:monitor'
        Write-GHint "$expect Beenden mit Strg+]."
        Add-Result -Step 'Pruefung' -Result 'uebersprungen' -Note 'debugMonitor nicht erreichbar'
        return 'skip'
    }
    if ($null -eq $mon.ProjectId) {
        Write-GHint $mon.Message
        Write-GHint "Logs dann im debugMonitor (Web-UI $($mon.BaseUrl)) ansehen. $expect"
        Add-Result -Step 'Pruefung' -Result 'uebersprungen' -Note 'Projekt im debugMonitor unbekannt'
        return 'skip'
    }
    if ($mon.Message -ne '') { Write-GHint $mon.Message }
    Write-GInfo "Der debugMonitor liest den Port mit; geprueft wird nur lesend per /api/wait. $expect"
    $q = '/api/wait?project=' + $mon.ProjectName + '&pattern=' + $HwTestDonePattern + '&timeout=' + $HwTestWaitSeconds + '&fail_on_error=true'
    if ($script:VerifyAfter -ge 0) { $q += '&after=' + $script:VerifyAfter }
    return (Invoke-GuidedStep -Name 'Pruefung' -CommandLines @("GET $($mon.BaseUrl)$q") `
            -Action { Wait-HardwareTest -Info $mon })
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
    Write-GCommand '. .\start_env.ps1' 'Umgebung in der Sitzung aktivieren (oder VS-Code-Terminalprofil "ESP32 env")'
    Write-GCommand 'deactivate-esp' 'Umgebung wieder beenden'
    if ($byStep['Build'] -ne 'ok') {
        Write-GCommand 'bz build //...' 'alles bauen; Images unter bazel-bin\src\image\'
    }
    if ($byStep['Flash'] -ne 'ok') {
        $p = 'COMn'
        if ($Port -ne '') { $p = $Port.ToUpperInvariant() }
        elseif ($null -ne $script:SelectedPort) { $p = $script:SelectedPort }
        Write-GCommand ("bz run //src:flash '--' --port " + $p) 'Board flashen (Trockenlauf: zusaetzlich --dry-run)'
    }
    Write-GCommand 'bz run //src:monitor' 'serieller Monitor (nicht zusammen mit dem debugMonitor)'
    Write-GCommand ("uv run --project D:\projekte\arduino\debugMonitor dbgmon wait `"$HwTestDonePattern`" --timeout 90 --fail-on-error") ''
    Write-GCommand '' 'Pruefung ueber den debugMonitor (im Repo ausfuehren, wenn er laeuft)'
}

function Write-GCommand {
    param([string]$Command, [string]$Description)
    Write-GInfo (("  {0,-38} {1}" -f $Command, $Description).TrimEnd())
}

# ---------------------------------------------------------------------------
# Hauptablauf
# ---------------------------------------------------------------------------

function Invoke-Main {
    $psExe = Get-PowerShellExe
    Show-Header -PsExe $psExe
    if (-not (Test-Preconditions)) { return 1 }
    if ($SkipSetup -and ($Msys2Root -ne '')) {
        Write-GHint '-Msys2Root wird ignoriert, weil -SkipSetup gesetzt ist.'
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
