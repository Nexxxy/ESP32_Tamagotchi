# Gemeinsame Logik der ESP32-Shell-Umgebung (start_env.ps1, bz.ps1).
# Laden per Dot-Source:  . (Join-Path $RepoRoot 'tools\ps\esp-env.ps1')
#
# Enable-EspEnvironment laedt .env.local.ps1 (von setup.ps1 erzeugt), prueft die
# Pins billig (Manifest-Versionen und schnelle Versionsabfragen, keine Hashes),
# prueft den PC-Compiler (HOST_CC_*, Mindestversion aus tools/host-pins.yaml),
# stellt PATH-Eintraege voran, haengt HOST_CC_BIN hinten an und setzt die
# Marker-Variable ESP_ENV_ACTIVE.
# Schlaegt etwas fehl, wird der vorherige Zustand wiederhergestellt und eine
# Ausnahme mit deutscher Meldung geworfen. Restore-EspEnvironment macht die
# Aktivierung rueckgaengig. Prompt und deactivate-esp gehoeren zu start_env.ps1.
# Lauffaehig unter Windows PowerShell 5.1 und PowerShell 7.

$__espLibDir = Split-Path -Parent $MyInvocation.MyCommand.Definition
. (Join-Path $__espLibDir 'flat-yaml.ps1')
. (Join-Path $__espLibDir 'pio-pkg.ps1')
. (Join-Path $__espLibDir 'tool-check.ps1')
. (Join-Path $__espLibDir 'host-gcc.ps1')
. (Join-Path $__espLibDir 'uv-env.ps1')
Remove-Variable -Name __espLibDir

# Variablen, die .env.local.ps1 setzen muss (Pfad muss existieren).
# HOST_CC_DIR/HOST_CC_BIN: PC-Compiler (MSYS2-GCC, tools/ps/host-gcc.ps1).
$EspEnvRequiredVars = @(
    'ESP_PIO_HOME', 'ESP_PLATFORM_DIR', 'ESP_TOOLCHAIN_DIR', 'ESP_TOOLCHAIN_BIN',
    'ESP_FRAMEWORK_DIR', 'ESP_ESPTOOL', 'ESP_PYTHON', 'ESP_PIO_EXE', 'ESP_BAZEL_EXE',
    'HOST_CC_DIR', 'HOST_CC_BIN')

# Absoluter Pfad ohne abschliessenden Backslash. Die Gross-/Kleinschreibung bleibt;
# Vergleiche laufen ueber Get-EspPathKey (Bazel normalisiert unter Windows selbst
# auf Kleinbuchstaben, "d:\" aus VS Code und "D:\" ergeben denselben Output-Ordner).
function Get-EspFullPath {
    param([Parameter(Mandatory = $true)][string]$Path)
    return [System.IO.Path]::GetFullPath($Path).TrimEnd('\')
}

function Get-EspPathKey {
    param([string]$Entry)
    return $Entry.Trim().TrimEnd('\').ToLowerInvariant()
}

# Haelt PATH und die Werte der genannten Variablen fest (fehlende als $null).
function Save-EspEnvironment {
    param([string[]]$Names)
    $vars = @{}
    foreach ($n in $Names) {
        $vars[$n] = [System.Environment]::GetEnvironmentVariable($n, 'Process')
    }
    return [pscustomobject]@{
        Path = $env:PATH
        Vars = $vars
    }
}

# Stellt PATH und die festgehaltenen Variablen wieder her; Variablen, die vorher
# nicht gesetzt waren, werden entfernt.
# Ueber das env:-Laufwerk, nicht [Environment]::SetEnvironmentVariable($n, $null):
# PowerShell 7 macht aus $null dort einen Leerstring, die Variable bliebe dann leer stehen.
function Restore-EspEnvironment {
    param([Parameter(Mandatory = $true)]$Snapshot)
    foreach ($n in @($Snapshot.Vars.Keys)) {
        $old = $Snapshot.Vars[$n]
        if ($null -eq $old) {
            Remove-Item -LiteralPath ('env:' + $n) -ErrorAction SilentlyContinue
        }
        else {
            Set-Item -LiteralPath ('env:' + $n) -Value $old
        }
    }
    $env:PATH = $Snapshot.Path
}

# Namen der Variablen, die .env.local.ps1 setzt (aus den Zuweisungen der Datei),
# plus die Pflichtvariablen und die Marker-Variable.
function Get-EspManagedVarNames {
    param([string]$EnvFile)
    $names = @{}
    foreach ($n in $EspEnvRequiredVars) { $names[$n] = $true }
    $names['ESP_ENV_ACTIVE'] = $true
    # uv-Variablen (tools/ps/uv-env.ps1) setzt Enable-EspEnvironment selbst, nicht .env.local.ps1.
    foreach ($n in (Get-UvEnvVars -RepoRoot (Split-Path -Parent $EnvFile)).Keys) { $names[$n] = $true }
    foreach ($line in [System.IO.File]::ReadAllLines($EnvFile)) {
        $m = [regex]::Match($line, '^\s*\$env:([A-Za-z0-9_]+)\s*=')
        if ($m.Success) { $names[$m.Groups[1].Value] = $true }
    }
    return @($names.Keys | Sort-Object)
}

function Assert-EspPackage {
    param([string]$What, [string]$Dir, [string]$Spec, [string]$ManifestName)
    $pin = Split-PioSpec -Spec $Spec
    $problem = Test-PioPackageDir -Dir $Dir -Pin $pin -ManifestName $ManifestName
    if ($null -ne $problem) {
        throw ("Pin-Abweichung bei {0}: {1}. Pins in tools\pio-pins.yaml pruefen bzw. setup.ps1 erneut ausfuehren." -f $What, $problem)
    }
}

# Aktiviert die Umgebung im aktuellen Prozess. Liefert ein Objekt mit
# RepoRoot, Snapshot (fuer Restore-EspEnvironment), BazelVersion, GccVersionLine.
function Enable-EspEnvironment {
    param([Parameter(Mandatory = $true)][string]$RepoRoot)
    $RepoRoot = Get-EspFullPath -Path $RepoRoot

    $envFile = Join-Path $RepoRoot '.env.local.ps1'
    if (-not (Test-Path -LiteralPath $envFile -PathType Leaf)) {
        throw ".env.local.ps1 fehlt ($envFile). Zuerst setup.ps1 ausfuehren."
    }

    $managed = Get-EspManagedVarNames -EnvFile $envFile
    $snapshot = Save-EspEnvironment -Names $managed
    try {
        . $envFile

        foreach ($n in $EspEnvRequiredVars) {
            $v = [System.Environment]::GetEnvironmentVariable($n, 'Process')
            if ([string]::IsNullOrEmpty($v)) {
                throw "$n fehlt in .env.local.ps1. setup.ps1 erneut ausfuehren."
            }
            if (-not (Test-Path -LiteralPath $v)) {
                throw "$n zeigt auf einen fehlenden Pfad: $v. setup.ps1 erneut ausfuehren."
            }
        }

        # Pins: Manifest-Versionen der Pakete, auf die .env.local.ps1 zeigt.
        $pinPath = Join-Path $RepoRoot 'tools\pio-pins.yaml'
        $pins = Read-FlatYaml -Path $pinPath
        Assert-FlatYamlKeys -Table $pins -Path $pinPath -Keys @(
            'platform', 'toolchain', 'framework', 'esptoolpy', 'gcc_version', 'gcc_build', 'python_version')
        Assert-EspPackage -What 'platform' -Dir $env:ESP_PLATFORM_DIR -Spec $pins['platform'] -ManifestName 'platform.json'
        Assert-EspPackage -What 'toolchain' -Dir $env:ESP_TOOLCHAIN_DIR -Spec $pins['toolchain'] -ManifestName 'package.json'
        Assert-EspPackage -What 'framework' -Dir $env:ESP_FRAMEWORK_DIR -Spec $pins['framework'] -ManifestName 'package.json'
        Assert-EspPackage -What 'esptoolpy' -Dir (Split-Path -Parent $env:ESP_ESPTOOL) -Spec $pins['esptoolpy'] -ManifestName 'package.json'

        $expectedBin = Join-Path $env:ESP_TOOLCHAIN_DIR 'bin'
        if ((Get-EspPathKey $env:ESP_TOOLCHAIN_BIN) -ne (Get-EspPathKey $expectedBin)) {
            throw "ESP_TOOLCHAIN_BIN ($env:ESP_TOOLCHAIN_BIN) liegt nicht in ESP_TOOLCHAIN_DIR. setup.ps1 erneut ausfuehren."
        }

        # Schnelle Versionsabfragen (Gegenproben).
        $gcc = Join-Path $env:ESP_TOOLCHAIN_BIN 'xtensa-esp32-elf-gcc.exe'
        if (-not (Test-Path -LiteralPath $gcc -PathType Leaf)) {
            throw "xtensa-esp32-elf-gcc.exe fehlt: $gcc. setup.ps1 erneut ausfuehren."
        }
        $gccLine = Assert-GccVersion -Gcc $gcc -Pins $pins
        Assert-PythonVersion -Python $env:ESP_PYTHON -Pins $pins

        $versionFile = Join-Path $RepoRoot '.bazelversion'
        if (-not (Test-Path -LiteralPath $versionFile -PathType Leaf)) {
            throw ".bazelversion fehlt: $versionFile"
        }
        $bazelVersion = [System.IO.File]::ReadAllText($versionFile).Trim()
        $problem = Test-BazelVersion -Path $env:ESP_BAZEL_EXE -Version $bazelVersion
        if ($null -ne $problem) {
            throw "Bazel passt nicht zu .bazelversion: $problem. setup.ps1 erneut ausfuehren."
        }

        # PC-Compiler (MSYS2-GCC): HOST_CC_BIN = HOST_CC_DIR\bin, Maschine und
        # Mindestversion aus tools\host-pins.yaml (schnell, kein Testprogramm).
        $expectedHostBin = Join-Path $env:HOST_CC_DIR 'bin'
        if ((Get-EspPathKey $env:HOST_CC_BIN) -ne (Get-EspPathKey $expectedHostBin)) {
            throw "HOST_CC_BIN ($env:HOST_CC_BIN) liegt nicht in HOST_CC_DIR. setup.ps1 erneut ausfuehren."
        }
        $hostPins = Read-HostPins -RepoRoot $RepoRoot
        try {
            $hostGcc = Assert-HostGcc -CcDir $env:HOST_CC_DIR -Pins $hostPins
        }
        catch {
            throw ("PC-Compiler (HOST_CC_DIR) ungeeignet: {0}. setup.ps1 erneut ausfuehren (ggf. mit -Msys2Root)." -f $_.Exception.Message)
        }

        # PATH: System32, Repo-Wurzel (bz) und Toolchain-bin voranstellen (in dieser
        # Reihenfolge); bereits vorhandene gleiche Eintraege vorher entfernen (kein
        # doppeltes Verlaengern).
        # System32 zuerst: MSYS2 legt in usr\bin eine Datei "cmd" ohne Endung ab
        # (Bash-Skript). Steht MSYS2 im PATH vor System32, findet die Windows-Shell
        # (ShellExecute, z. B. Start-Process cmd) diese Datei statt cmd.exe und
        # fragt nach einer App zum Oeffnen. Folge: Namen, die es in beiden gibt
        # (find, sort, tar, curl, timeout, ...), loesen in der Sitzung auf die
        # Windows-Programme auf. MSYS2 bleibt im PATH (git, bash, python).
        # tools\bazel kommt absichtlich NICHT in den PATH: ein direktes "bazel ..."
        # wuerde bz umgehen und in den Standard-Output-Root im Benutzerprofil
        # schreiben. Bazel nur ueber bz (nutzt ESP_BAZEL_EXE).
        # HOST_CC_BIN (MSYS2-GCC) kommt dagegen ans ENDE: g++/gcc sind so in der Sitzung
        # aufrufbar, aber die vielen Programme dort (make, python, ...) verdecken weder
        # Windows-Programme noch die Xtensa-Toolchain. Steht der Ordner schon im PATH,
        # bleibt er an seiner Stelle. Bazel braucht ihn nicht im PATH (die Toolchain
        # setzt den PATH ihrer Aktionen selbst).
        $systemRoot = $env:SystemRoot
        if ([string]::IsNullOrEmpty($systemRoot)) {
            $system32 = [System.Environment]::SystemDirectory
        }
        else {
            $system32 = Join-Path $systemRoot 'System32'
        }
        $front = @($system32, $RepoRoot, $env:ESP_TOOLCHAIN_BIN)

        # uv (Analyse-Skripte, tools\uv\uv.exe, von setup.ps1 geladen): Variablen setzen,
        # damit uv nur in tools\uv arbeitet (Python, Cache), und tools\uv in den PATH
        # (vor einem globalen uv). Fehlt uv noch (setup.ps1 nicht neu gelaufen), bleibt
        # die Umgebung ohne uv funktionsfaehig; UvVersion ist dann $null.
        $uvVersion = $null
        $uvDir = Join-Path $RepoRoot 'tools\uv'
        $uvExe = Join-Path $uvDir 'uv.exe'
        if (Test-Path -LiteralPath $uvExe -PathType Leaf) {
            $uvPins = Read-UvPins -RepoRoot $RepoRoot
            $problem = Test-UvVersion -Path $uvExe -Version $uvPins.Version
            if ($null -ne $problem) {
                throw "uv passt nicht zu tools\uv-pins.yaml: $problem. setup.ps1 erneut ausfuehren."
            }
            $uvVars = Get-UvEnvVars -RepoRoot $RepoRoot
            foreach ($n in $uvVars.Keys) {
                Set-Item -LiteralPath ('env:' + $n) -Value ([string]$uvVars[$n])
            }
            $front += $uvDir
            $uvVersion = $uvPins.Version
        }
        $frontKeys = @{}
        foreach ($p in $front) { $frontKeys[(Get-EspPathKey $p)] = $true }
        $rest = @()
        if (-not [string]::IsNullOrEmpty($env:PATH)) {
            foreach ($p in $env:PATH.Split(';')) {
                if ($p.Trim().Length -eq 0) { continue }
                if ($frontKeys.ContainsKey((Get-EspPathKey $p))) { continue }
                $rest += $p
            }
        }
        $hostBinKey = Get-EspPathKey $env:HOST_CC_BIN
        $hasHostBin = $false
        foreach ($p in $rest) {
            if ((Get-EspPathKey $p) -eq $hostBinKey) { $hasHostBin = $true; break }
        }
        $back = @()
        if (-not $hasHostBin) { $back = @($env:HOST_CC_BIN) }
        $env:PATH = (@($front) + $rest + $back) -join ';'
        $env:ESP_ENV_ACTIVE = $RepoRoot
    }
    catch {
        Restore-EspEnvironment -Snapshot $snapshot
        throw
    }

    return [pscustomobject]@{
        RepoRoot       = $RepoRoot
        Snapshot       = $snapshot
        BazelVersion   = $bazelVersion
        GccVersionLine = $gccLine
        HostGccVersion = $hostGcc.Version
        UvVersion      = $uvVersion
    }
}
