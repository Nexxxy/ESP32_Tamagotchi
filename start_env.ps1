<#
.SYNOPSIS
    Aktiviert die ESP32-Build-Umgebung in der aktuellen PowerShell (aehnlich einem Python-venv).

.DESCRIPTION
    Muss per Dot-Source geladen werden, sonst bleiben Prompt und Funktionen nicht
    in der Sitzung:
        . .\start_env.ps1

    - laedt .env.local.ps1 (von setup.ps1 erzeugt, PC-spezifische Pfade ESP_* und
      HOST_CC_*)
    - prueft die Pins billig: Manifest-Versionen von platform, toolchain, framework
      und esptoolpy gegen tools\pio-pins.yaml, dazu gcc --version, python --version
      und bazel --version (keine Hashes); PC-Compiler (MSYS2-GCC in HOST_CC_DIR):
      g++ -dumpmachine und Mindestversion aus tools\host-pins.yaml; bei Abweichung
      laute Meldung, die Umgebung wird dann NICHT aktiviert
    - stellt PATH voran: System32 (cmd.exe vor der Datei "cmd" aus MSYS2),
      Repo-Wurzel (Befehl bz), ESP_TOOLCHAIN_BIN
      (tools\bazel bewusst nicht: Bazel nur ueber bz, sonst Standard-Output-Root
      im Benutzerprofil)
    - uv (tools\uv\uv.exe, von setup.ps1 geladen): prueft "uv --version" gegen
      tools\uv-pins.yaml, setzt UV_PYTHON_INSTALL_DIR, UV_CACHE_DIR, UV_TOOL_DIR
      (alle unter tools\uv), UV_PYTHON_PREFERENCE=only-managed u. a. und stellt
      tools\uv in den PATH (Analyse-Skripte unter helper\analysis)
    - haengt HOST_CC_BIN (g++/gcc des PC-Compilers) HINTEN an den PATH, damit es
      keine Windows-Programme und nicht die Xtensa-Toolchain verdeckt
    - Prompt-Prefix "(esp32) ", Kurzinfo beim Laden
    - deactivate-esp stellt PATH, Prompt und Variablen wieder her

    Doppeltes Laden aendert nichts (Marker ESP_ENV_ACTIVE plus Sitzungszustand).
    Beendet nie die Shell (kein exit). Lauffaehig unter PS 5.1 und PS 7.
#>

& {
    param([string]$InvocationName, [string]$ScriptRoot)
    Set-StrictMode -Version Latest
    $ErrorActionPreference = 'Stop'

    if ($InvocationName -ne '.') {
        Write-Host '[esp32] start_env.ps1 muss per Dot-Source geladen werden:  . .\start_env.ps1' -ForegroundColor Yellow
        Write-Host '[esp32] Umgebung NICHT aktiviert.' -ForegroundColor Yellow
        return
    }

    . (Join-Path $ScriptRoot 'tools\ps\esp-env.ps1')
    $repoRoot = Get-EspFullPath -Path $ScriptRoot

    $existing = Get-Variable -Name EspEnvState -Scope Global -ValueOnly -ErrorAction SilentlyContinue
    if ($null -ne $existing) {
        if ((Get-EspPathKey $existing.RepoRoot) -eq (Get-EspPathKey $repoRoot)) {
            Write-Host '[esp32] Umgebung ist bereits aktiv (beenden mit deactivate-esp).'
        }
        else {
            Write-Host ("[esp32] FEHLER: Eine andere ESP32-Umgebung ist aktiv ({0}). Zuerst deactivate-esp ausfuehren." -f $existing.RepoRoot) -ForegroundColor Red
        }
        return
    }

    try {
        $result = Enable-EspEnvironment -RepoRoot $repoRoot
    }
    catch {
        Write-Host ("[esp32] FEHLER: {0}" -f $_.Exception.Message) -ForegroundColor Red
        Write-Host '[esp32] Umgebung NICHT aktiviert.' -ForegroundColor Red
        return
    }

    $global:EspEnvState = [pscustomobject]@{
        RepoRoot  = $result.RepoRoot
        Snapshot  = $result.Snapshot
        Restore   = ${function:Restore-EspEnvironment}
        OldPrompt = ${function:prompt}
    }

    function global:prompt {
        $state = Get-Variable -Name EspEnvState -Scope Global -ValueOnly -ErrorAction SilentlyContinue
        $inner = $null
        if (($null -ne $state) -and ($null -ne $state.OldPrompt)) {
            $inner = & $state.OldPrompt
        }
        if ($null -eq $inner) {
            $inner = 'PS ' + $ExecutionContext.SessionState.Path.CurrentLocation + ('>' * ($NestedPromptLevel + 1)) + ' '
        }
        return ('(esp32) ' + (@($inner) -join ''))
    }

    function global:deactivate-esp {
        $state = Get-Variable -Name EspEnvState -Scope Global -ValueOnly -ErrorAction SilentlyContinue
        if ($null -eq $state) {
            Write-Host '[esp32] Keine aktive Umgebung.'
            return
        }
        & $state.Restore -Snapshot $state.Snapshot
        if ($null -ne $state.OldPrompt) {
            Set-Item -Path function:global:prompt -Value $state.OldPrompt
        }
        Remove-Variable -Name EspEnvState -Scope Global
        # -LiteralPath function:\ findet die globale Funktion; -Path function:global:...
        # entfernt sie nicht (still, ohne Fehler).
        Remove-Item -LiteralPath 'function:\deactivate-esp'
        Write-Host '[esp32] Umgebung deaktiviert.'
    }

    Write-Host ("[esp32] Umgebung aktiv: Bazel {0} | {1} | PC-Compiler GCC {2} | Plattform esp32" -f $result.BazelVersion, $result.GccVersionLine, $result.HostGccVersion)
    if ($null -ne $result.UvVersion) {
        Write-Host ("[esp32] uv {0} aktiv (projektlokales Python, Analyse-Skripte: uv run --project helper/analysis helper/analysis/<skript>.py)." -f $result.UvVersion)
    }
    else {
        Write-Host '[esp32] uv fehlt (Analyse-Skripte): setup.ps1 ausfuehren, dann die Umgebung neu laden.' -ForegroundColor Yellow
    }
    Write-Host '[esp32] Bauen mit "bz <befehl>" (Bazel nur ueber bz), beenden mit "deactivate-esp".'
} $MyInvocation.InvocationName $PSScriptRoot
