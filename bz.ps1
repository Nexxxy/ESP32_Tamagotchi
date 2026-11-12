<#
.SYNOPSIS
    Bazel-Wrapper fuer dieses Repo:  bz <bazel-befehl> [argumente...]

.DESCRIPTION
    Ruft das portable Bazel (ESP_BAZEL_EXE aus .env.local.ps1) mit den
    Startup-Parametern --output_user_root=<Repo>\_build und
    --host_jvm_args=-Djava.io.tmpdir=<Repo>\_build\tmp auf und reicht alle
    Argumente unveraendert durch. Der Exit-Code von Bazel wird zurueckgegeben.

    Ist die Umgebung (start_env.ps1) nicht aktiv, laedt bz sie selbst - leise,
    ohne Prompt-Aenderung, mit derselben Pin-Pruefung - und stellt danach PATH
    und Variablen des Aufrufers wieder her.

    Liegt das aktuelle Verzeichnis ausserhalb des Repos, laeuft Bazel in der
    Repo-Wurzel; innerhalb bleibt es beim aktuellen Verzeichnis (relative Labels).

    Argumentuebergabe:
    - Aufruf aus einer PowerShell-Sitzung (bz ...): Ein nacktes "--" verschluckt
      PowerShell beim Skriptaufruf. Fuer "bazel run ... -- <args>" das Trennzeichen
      quoten:  bz run //x '--' --port COM3
    - Ein nacktes a,b macht PowerShell zur Liste; bz fuegt sie wieder mit "," zusammen
      (--define=a,b kommt als ein Argument an).
    - Start per "pwsh|powershell -File bz.ps1 ...": PowerShell zerlegt dabei Argumente
      der Form -name:wert (aus --flag=C:\pfad wird "--flag=C" und "\pfad"). bz nimmt
      die Argumente in diesem Fall unveraendert aus der Prozess-Kommandozeile.
    - Windows PowerShell 5.1 gibt eingebettete doppelte Anfuehrungszeichen nicht
      korrekt an Programme weiter; bz maskiert sie dort selbst. Grenze unter 5.1:
      Leerraum, der nur innerhalb eingebetteter Anfuehrungszeichen steht
      (z. B. --copt=-DSTR="a b"), kommt zerlegt an. Unter PowerShell 7 geht es.

.EXAMPLE
    bz version
    pwsh -NoProfile -File D:\pfad\zum\repo\bz.ps1 build //src:firmware
#>

$bzRepoRoot = $PSScriptRoot
. (Join-Path $bzRepoRoot 'tools\ps\esp-env.ps1')
$bzRepoRoot = Get-EspFullPath -Path $bzRepoRoot

$bzSnapshot = $null
if ((Get-EspPathKey ([string]$env:ESP_ENV_ACTIVE)) -ne (Get-EspPathKey $bzRepoRoot)) {
    try {
        $bzActivation = Enable-EspEnvironment -RepoRoot $bzRepoRoot
        $bzSnapshot = $bzActivation.Snapshot
    }
    catch {
        Write-Host ("[bz] FEHLER: {0}" -f $_.Exception.Message) -ForegroundColor Red
        exit 1
    }
}

# Rohargumente bei Start per "-File <dieses Skript>": PowerShell hat $args dann schon
# an Doppelpunkten zerlegt (s. oben). Die Prozess-Kommandozeile (.NET, MSVCRT-Regeln)
# ist unverfaelscht. $null, wenn bz nicht so gestartet wurde (Aufruf in einer Sitzung).
function Get-BzFileModeArgs {
    param([string]$Self)
    $cl = [System.Environment]::GetCommandLineArgs()
    for ($i = 2; $i -lt $cl.Length; $i++) {
        if (-not ($cl[$i - 1] -match '^[-/](f|fi|fil|file)$')) { continue }
        try {
            $full = [System.IO.Path]::GetFullPath($cl[$i])
        }
        catch {
            continue
        }
        if ($full -ne $Self) { continue }
        $rest = New-Object System.Collections.Generic.List[string]
        for ($j = $i + 1; $j -lt $cl.Length; $j++) { $rest.Add($cl[$j]) }
        return , $rest
    }
    return $null
}

# Windows PowerShell 5.1 (Legacy-Uebergabe an Programme) setzt eingebettete " nicht um
# und quotet nur bei Leerraum. Darum " (samt davorstehender Backslashes) nach den
# MSVCRT-Regeln maskieren; bei Leerraum auch abschliessende Backslashes verdoppeln.
function ConvertTo-BzLegacyArg {
    param([string]$Arg)
    $e = [regex]::Replace($Arg, '(\\*)"', [System.Text.RegularExpressions.MatchEvaluator] {
            param($m)
            return ($m.Groups[1].Value * 2) + '\"'
        })
    if (($e -match '\s') -and ($e -match '\\+$')) {
        $e = [regex]::Replace($e, '(\\+)$', [System.Text.RegularExpressions.MatchEvaluator] {
                param($m)
                return $m.Groups[1].Value * 2
            })
    }
    return $e
}

$bzArgs = Get-BzFileModeArgs -Self $PSCommandPath
if ($null -eq $bzArgs) {
    # Aufruf in einer Sitzung: PowerShell macht aus einem nackten a,b ein Array.
    $bzArgs = New-Object System.Collections.Generic.List[string]
    foreach ($a in $args) {
        if (($a -is [System.Collections.IList]) -and -not ($a -is [string])) {
            $bzArgs.Add((@($a) -join ','))
        }
        else {
            $bzArgs.Add([string]$a)
        }
    }
}
$bzLegacy = $true
$bzPassing = Get-Variable -Name PSNativeCommandArgumentPassing -ValueOnly -ErrorAction SilentlyContinue
if (($null -ne $bzPassing) -and ([string]$bzPassing -ne 'Legacy')) { $bzLegacy = $false }
if ($bzLegacy) {
    for ($k = 0; $k -lt $bzArgs.Count; $k++) { $bzArgs[$k] = ConvertTo-BzLegacyArg -Arg $bzArgs[$k] }
}
$bzOutputRoot = Join-Path $bzRepoRoot '_build'
# Der Bazel-Server entpackt bei jedem Start windows_jni.dll nach java.io.tmpdir
# (Standard %TEMP%, Ordner bazel-jni.<zufall>) und raeumt sie nicht weg. Darum nach _build\tmp.
$bzTmp = Join-Path $bzOutputRoot 'tmp'
if (-not (Test-Path -LiteralPath $bzTmp -PathType Container)) {
    New-Item -ItemType Directory -Path $bzTmp -Force | Out-Null
}
$bzStartup = @(
    ('--output_user_root=' + $bzOutputRoot),
    ('--host_jvm_args=-Djava.io.tmpdir=' + $bzTmp))

$bzCode = 1
$bzPushed = $false
try {
    $cwd = (Get-Location).ProviderPath
    $inside = $false
    if ($null -ne $cwd) {
        $cwdKey = (Get-EspPathKey $cwd) + '\'
        $inside = $cwdKey.StartsWith((Get-EspPathKey $bzRepoRoot) + '\')
    }
    if (-not $inside) {
        Push-Location -LiteralPath $bzRepoRoot
        $bzPushed = $true
    }
    $bzArray = $bzArgs.ToArray()
    & $env:ESP_BAZEL_EXE @bzStartup @bzArray
    $bzCode = $LASTEXITCODE
}
finally {
    if ($bzPushed) { Pop-Location }
    if ($null -ne $bzSnapshot) { Restore-EspEnvironment -Snapshot $bzSnapshot }
}
exit $bzCode
