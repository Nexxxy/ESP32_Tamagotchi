# Bazel-Abhaengigkeiten vendoren (setup.ps1, Schritt 10).
# Laden per Dot-Source:  . (Join-Path $RepoRoot 'tools\ps\bazel-vendor.ps1')
#
# vendor/ (git-ignoriert, ca. 80 MB) enthaelt die Fremd-Repos aus dem Bazel Central
# Registry und die Registry-Dateien (vendor/_registries); .bazelrc setzt
# "common --vendor_dir=vendor". Nur vendor/VENDOR.bazel ist eingecheckt; sie legt fest,
# was nicht vendort wird.
#
# Sync-BazelVendor ruft "bz vendor //..." in einem eigenen PowerShell-Prozess auf
# (dieselbe PowerShell wie setup.ps1). Bazel vergleicht jedes vendorte Repo ueber seine
# Marker-Datei (vendor/@<repo>.marker) mit der Definition aus MODULE.bazel.lock und
# laedt nur, was fehlt oder veraltet ist. Ist alles aktuell, laedt Bazel nichts und
# aendert keine Datei.
#   ohne -Update  zusaetzlich --lockfile_mode=error: MODULE.bazel.lock darf sich nicht
#                 aendern. Passt sie nicht zu MODULE.bazel, bricht der Schritt ab
#                 (Hinweis auf -Update). Fehlende/veraltete Repos laedt Bazel in der
#                 gelockten Version nach (Netz noetig).
#   mit -Update   --lockfile_mode=update: Bazel darf MODULE.bazel.lock aktualisieren
#                 (nach einer Aenderung an MODULE.bazel) und vendort die geaenderten
#                 Repos neu (Netz noetig). Nicht mehr benoetigte Dateien (alte
#                 Registry-Dateien, weggefallene Repos) entfernt Bazel nicht; vendor/
#                 ist git-ignoriert, im git diff erscheint davon nichts.
# Vorher und nachher wird der Stand von vendor/ (Pfad, Groesse, Zeitstempel; ohne die
# Junction vendor/bazel-external) und der SHA-256 von MODULE.bazel.lock verglichen und
# gemeldet.
# Startet den Bazel-Server (bz). Lauffaehig unter Windows PowerShell 5.1 und
# PowerShell 7, Meldungen nur ASCII.

function Write-VendorStep {
    param([string]$Message)
    Write-Host "[setup] vendor: $Message"
}

# Dateien unter $Dir als Tabelle "relativer Pfad -> Groesse|Zeitstempel". Junctions und
# Symlinks (vendor/bazel-external zeigt in den Output-Root) werden nicht betreten.
function Get-VendorState {
    param([Parameter(Mandatory = $true)][string]$Dir)
    $state = New-Object 'System.Collections.Generic.Dictionary[string,string]' ([System.StringComparer]::OrdinalIgnoreCase)
    if (-not (Test-Path -LiteralPath $Dir -PathType Container)) { return , $state }
    $root = [System.IO.Path]::GetFullPath($Dir).TrimEnd('\')
    $stack = New-Object 'System.Collections.Generic.Stack[System.IO.DirectoryInfo]'
    $stack.Push((New-Object System.IO.DirectoryInfo($root)))
    while ($stack.Count -gt 0) {
        $d = $stack.Pop()
        foreach ($e in $d.GetFileSystemInfos()) {
            if (($e.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0) { continue }
            if ($e -is [System.IO.DirectoryInfo]) {
                $stack.Push($e)
            }
            else {
                $state[$e.FullName.Substring($root.Length + 1)] = ('{0}|{1}' -f $e.Length, $e.LastWriteTimeUtc.Ticks)
            }
        }
    }
    return , $state
}

function Compare-VendorState {
    param($Before, $After)
    $added = 0; $changed = 0; $removed = 0
    foreach ($k in $After.Keys) {
        if (-not $Before.ContainsKey($k)) { $added++ }
        elseif ($Before[$k] -ne $After[$k]) { $changed++ }
    }
    foreach ($k in $Before.Keys) {
        if (-not $After.ContainsKey($k)) { $removed++ }
    }
    return [pscustomobject]@{ Added = $added; Changed = $changed; Removed = $removed }
}

function Get-VendorFileHash {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return '' }
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

# Fuehrt "bz vendor //..." aus, zeigt die Ausgabe eingerueckt und liefert Exit-Code und Zeilen.
function Invoke-BzVendor {
    param([string]$RepoRoot, [switch]$Update)
    $psExe = [System.Diagnostics.Process]::GetCurrentProcess().MainModule.FileName
    $bz = Join-Path $RepoRoot 'bz.ps1'
    $bzArgs = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $bz, 'vendor', '//...')
    # Ausdruecklich in beiden Faellen, damit eine spaetere Vorgabe in .bazelrc nicht stoert.
    if ($Update) { $bzArgs += '--lockfile_mode=update' }
    else { $bzArgs += '--lockfile_mode=error' }
    Write-VendorStep ("bz {0}" -f (($bzArgs | Select-Object -Skip 5) -join ' '))
    $lines = New-Object System.Collections.Generic.List[string]
    $oldEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        & $psExe @bzArgs 2>&1 | ForEach-Object {
            $line = "$_"
            $lines.Add($line)
            Write-Host "  $line"
        }
        $code = $LASTEXITCODE
    }
    finally {
        $ErrorActionPreference = $oldEap
    }
    return [pscustomobject]@{ ExitCode = $code; Lines = $lines }
}

# Uebersetzt einen Fehlschlag von "bz vendor" in eine Meldung mit Ursache und Abhilfe.
function Get-VendorFailureMessage {
    param($Result, [switch]$Update)
    $text = ($Result.Lines -join "`n")
    $errors = @($Result.Lines | Where-Object { $_ -match '^\s*(ERROR|FATAL)' } | Select-Object -First 4)
    $detail = ''
    if ($errors.Count -gt 0) { $detail = ' Bazel: ' + (($errors | ForEach-Object { $_.Trim() }) -join ' | ') }
    if ((-not $Update) -and ($text -match 'lockfile_mode|MODULE\.bazel\.lock')) {
        return ("MODULE.bazel.lock passt nicht zu MODULE.bazel (Exit {0}). Eine Aenderung an MODULE.bazel bewusst uebernehmen mit: setup.ps1 -Update (aktualisiert Lockdatei und vendor/, Netz noetig).{1}" -f $Result.ExitCode, $detail)
    }
    if ($text -match '(?i)download|unknown ?host|connect|proxy|timed? ?out|fetch|registry|network|unreachable') {
        return ("bz vendor fehlgeschlagen (Exit {0}): kein Netz und vendor/ unvollstaendig oder veraltet. Bazel muss Fehlendes aus dem Netz laden; vendor/ ist git-ignoriert und nicht in git, es hilft nur setup.ps1 mit Netz erneut auszufuehren.{1}" -f $Result.ExitCode, $detail)
    }
    return ("bz vendor fehlgeschlagen (Exit {0}).{1}" -f $Result.ExitCode, $detail)
}

function Sync-BazelVendor {
    param([Parameter(Mandatory = $true)][string]$RepoRoot, [switch]$Update)
    $vendorDir = Join-Path $RepoRoot 'vendor'
    $vendorCfg = Join-Path $vendorDir 'VENDOR.bazel'
    if (-not (Test-Path -LiteralPath $vendorCfg -PathType Leaf)) {
        throw ("vendor\VENDOR.bazel fehlt: {0}. Die Datei ist eingecheckt und haelt die rechnerabhaengigen Repos (PlatformIO-Pfade) aus vendor/ heraus; aus git wiederherstellen, erst dann setup.ps1 erneut ausfuehren." -f $vendorCfg)
    }
    $lockFile = Join-Path $RepoRoot 'MODULE.bazel.lock'
    $lockBefore = Get-VendorFileHash -Path $lockFile
    $before = Get-VendorState -Dir $vendorDir

    $result = Invoke-BzVendor -RepoRoot $RepoRoot -Update:$Update
    if ($result.ExitCode -ne 0) {
        throw (Get-VendorFailureMessage -Result $result -Update:$Update)
    }

    $after = Get-VendorState -Dir $vendorDir
    $diff = Compare-VendorState -Before $before -After $after
    $lockAfter = Get-VendorFileHash -Path $lockFile
    $lockState = 'unveraendert'
    if ($lockBefore -ne $lockAfter) {
        $lockState = 'GEAENDERT (MODULE.bazel.lock einchecken)'
    }
    if (($diff.Added + $diff.Changed + $diff.Removed) -eq 0) {
        $state = 'unveraendert'
    }
    else {
        $state = 'aktualisiert'
        Write-VendorStep ("vendor/ geaendert: {0} neu, {1} geaendert, {2} entfernt (git-ignoriert, nichts einzuchecken)" -f $diff.Added, $diff.Changed, $diff.Removed)
    }
    Write-VendorStep ("vendor/ {0} ({1} Dateien), MODULE.bazel.lock {2}" -f $state, $after.Count, $lockState)
    return [pscustomobject]@{ State = $state; Files = $after.Count; LockChanged = ($lockBefore -ne $lockAfter) }
}
