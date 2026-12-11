# PC-Compiler (MSYS2-GCC) finden und pruefen (setup.ps1, tools/ps/esp-env.ps1).
# Laden per Dot-Source:  . (Join-Path $RepoRoot 'tools\ps\host-gcc.ps1')
# Braucht tools\ps\flat-yaml.ps1 und tools\ps\tool-check.ps1 (vorher laden).
#
# Begriffe:
#   MSYS2-Ordner  Installationsordner von MSYS2 (z. B. C:\msys64), enthaelt die
#                 Umgebungen ucrt64, mingw64, clang64, ... und usr\bin (MSYS-Werkzeuge).
#   HOST_CC_DIR   eine MinGW-w64-Umgebung darin (bevorzugt ucrt64, sonst mingw64);
#                 HOST_CC_BIN = HOST_CC_DIR\bin mit g++.exe, gcc.exe, ar.exe und den DLLs,
#                 die cc1plus.exe (liegt in lib\gcc\...) zum Laufen braucht.
#
# Suche (Find-HostGcc), in dieser Reihenfolge:
#   1. Parameter -Msys2Root (setup.ps1) bzw. Umgebungsvariable MSYS2_ROOT. Ausdruecklich
#      angegeben: passt der Ordner nicht, ist das ein Fehler (keine stille Weitersuche).
#      Angegeben werden darf der MSYS2-Ordner oder direkt die Umgebung (...\ucrt64).
#   2. Deinstallations-Eintraege der Registry (HKCU, HKLM, HKLM\WOW6432Node) mit
#      DisplayName "MSYS2": InstallLocation.
#   3. g++.exe/gcc.exe im PATH, die in einem ucrt64\bin bzw. mingw64\bin liegen.
#   4. <Laufwerk>:\msys64 auf allen bereiten lokalen Laufwerken (fest, Wechseldatentraeger;
#      Netz- und CD-Laufwerke nicht, die koennen beim Zugriff lange haengen).
# Je MSYS2-Ordner zuerst ucrt64, dann mingw64; der erste geeignete gewinnt.
#
# Geprueft (Assert-HostGcc, auch beim Aktivieren der Umgebung): g++.exe, gcc.exe, ar.exe
# vorhanden, "g++ -dumpmachine" = gcc_machine und Hauptversion >= gcc_min_major aus
# tools/host-pins.yaml. Nur in setup.ps1 zusaetzlich (Test-HostGccCompile): ein
# Testprogramm statisch bauen und ohne MSYS2 im PATH ausfuehren.
# Lauffaehig unter Windows PowerShell 5.1 und PowerShell 7, Meldungen nur ASCII.

# Bevorzugte Umgebungen in einem MSYS2-Ordner (Reihenfolge = Vorrang).
$HostGccEnvNames = @('ucrt64', 'mingw64')

# Anleitung, die jede Fehlermeldung der Suche abschliesst (eigene Zeilen).
$HostGccHelp = "`n" + (@(
        '  Abhilfe:',
        '  - MSYS2 installieren (https://www.msys2.org), dann in der Shell "MSYS2 UCRT64":',
        '      pacman -S mingw-w64-ucrt-x86_64-gcc',
        '  - MSYS2 an einem anderen Ort: .\setup.ps1 -Msys2Root <MSYS2-Ordner>',
        '    (oder Umgebungsvariable MSYS2_ROOT setzen)',
        '  - Compiler zu alt: in MSYS2 "pacman -Syu"'
    ) -join "`n")

function Get-HostGccPathKey {
    param([string]$Path)
    return $Path.Trim().TrimEnd('\').ToLowerInvariant()
}

# tools/host-pins.yaml lesen. Liefert MinMajor (int) und Machine.
function Read-HostPins {
    param([Parameter(Mandatory = $true)][string]$RepoRoot)
    $path = Join-Path $RepoRoot 'tools\host-pins.yaml'
    $pins = Read-FlatYaml -Path $path
    Assert-FlatYamlKeys -Table $pins -Keys @('gcc_min_major', 'gcc_machine') -Path $path
    $min = 0
    if (-not [int]::TryParse($pins['gcc_min_major'], [ref]$min) -or $min -lt 1) {
        throw "gcc_min_major in $path ist keine positive Ganzzahl: '$($pins['gcc_min_major'])'"
    }
    return [pscustomobject]@{
        MinMajor = $min
        Machine  = $pins['gcc_machine']
        Path     = $path
    }
}

# Prueft eine Umgebung (z. B. <msys2>\ucrt64). Liefert ein Info-Objekt; wirft mit
# Begruendung, wenn etwas fehlt oder nicht passt. Schnell (zwei Versionsabfragen).
function Assert-HostGcc {
    param([Parameter(Mandatory = $true)][string]$CcDir, [Parameter(Mandatory = $true)]$Pins)
    if (-not (Test-Path -LiteralPath $CcDir -PathType Container)) {
        throw "Ordner fehlt: $CcDir"
    }
    $ccDirFull = [System.IO.Path]::GetFullPath($CcDir).TrimEnd('\')
    $bin = Join-Path $ccDirFull 'bin'
    foreach ($exe in @('g++.exe', 'gcc.exe', 'ar.exe')) {
        $p = Join-Path $bin $exe
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) {
            throw "$exe fehlt in $bin (GCC-Paket der Umgebung nicht installiert)"
        }
    }
    $gxx = Join-Path $bin 'g++.exe'

    $r = Invoke-Tool -FilePath $gxx -Arguments @('-dumpmachine')
    $machine = ''
    if ($r.Lines.Count -gt 0) { $machine = $r.Lines[0].Trim() }
    if (($r.ExitCode -ne 0) -or ($machine -cne $Pins.Machine)) {
        throw ("'g++ -dumpmachine' liefert '{0}' (Exit {1}), erwartet '{2}': {3}" -f $machine, $r.ExitCode, $Pins.Machine, $gxx)
    }

    $r = Invoke-Tool -FilePath $gxx -Arguments @('--version')
    $line = ''
    if ($r.Lines.Count -gt 0) { $line = $r.Lines[0].Trim() }
    $m = [regex]::Match($line, '(?<![0-9.])([0-9]+)\.([0-9]+)(\.[0-9]+)?\s*$')
    if (($r.ExitCode -ne 0) -or (-not $m.Success)) {
        throw ("'g++ --version' nicht auswertbar (Exit {0}): '{1}' ({2})" -f $r.ExitCode, $line, $gxx)
    }
    $major = [int]$m.Groups[1].Value
    $version = $m.Value.Trim()
    if ($major -lt $Pins.MinMajor) {
        throw ("GCC {0} ist zu alt, Mindestversion {1} (gcc_min_major in {2}): {3}" -f $version, $Pins.MinMajor, $Pins.Path, $gxx)
    }
    return [pscustomobject]@{
        Dir         = $ccDirFull
        Bin         = $bin
        Gxx         = $gxx
        Machine     = $machine
        Version     = $version
        Major       = $major
        VersionLine = $line
    }
}

# Baut ein Testprogramm statisch (wie die Bazel-Toolchain) in einem eigenen Temp-Ordner
# und fuehrt es ohne die MSYS2-Umgebung im PATH aus. Wirft bei Fehlern.
function Test-HostGccCompile {
    param([Parameter(Mandatory = $true)]$Info)
    $tmp = Join-Path ([System.IO.Path]::GetTempPath()) ('esp-host-gcc-' + [System.Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $tmp | Out-Null
    $oldPath = $env:PATH
    try {
        $src = Join-Path $tmp 'probe.cpp'
        $exe = Join-Path $tmp 'probe.exe'
        $code = @(
            '#include <cstdio>',
            '#include <numeric>',
            '#include <vector>',
            'int main() {',
            '    std::vector<int> v(10);',
            '    std::iota(v.begin(), v.end(), 1);',
            '    std::printf("host-gcc ok %d\n", std::accumulate(v.begin(), v.end(), 0));',
            '    return 0;',
            '}'
        ) -join "`n"
        [System.IO.File]::WriteAllText($src, $code + "`n", (New-Object System.Text.UTF8Encoding($false)))

        # cc1plus.exe liegt in lib\gcc\... und laedt DLLs aus HOST_CC_BIN: Ordner voranstellen.
        $env:PATH = $Info.Bin + ';' + $oldPath
        $r = Invoke-Tool -FilePath $Info.Gxx -Arguments @(
            '-std=gnu++17', '-O2', '-ffp-contract=off',
            '-static', '-static-libgcc', '-static-libstdc++',
            '-o', $exe, $src)
        if (($r.ExitCode -ne 0) -or -not (Test-Path -LiteralPath $exe -PathType Leaf)) {
            throw ("Testprogramm baut nicht (Exit {0}): {1}" -f $r.ExitCode, ($r.Lines -join ' | '))
        }

        # Ausfuehren ohne HOST_CC_BIN und ohne andere MinGW-Ordner im PATH: nur System32.
        $sysRoot = $env:SystemRoot
        if ([string]::IsNullOrEmpty($sysRoot)) { $sysRoot = Split-Path -Parent ([System.Environment]::SystemDirectory) }
        $env:PATH = (Join-Path $sysRoot 'System32') + ';' + $sysRoot
        $r = Invoke-Tool -FilePath $exe
        $out = ($r.Lines -join "`n").Trim()
        if (($r.ExitCode -ne 0) -or ($out -cne 'host-gcc ok 55')) {
            throw ("Testprogramm laeuft nicht ohne MSYS2 im PATH (Exit {0}, Ausgabe '{1}'); statisches Linken pruefen" -f $r.ExitCode, $out)
        }
    }
    finally {
        $env:PATH = $oldPath
        Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
    }
}

# MSYS2-Ordner aus den Deinstallations-Eintraegen der Registry.
function Get-Msys2RegistryRoots {
    $keys = @(
        'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall',
        'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall',
        'HKLM:\Software\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall')
    $roots = @()
    foreach ($k in $keys) {
        if (-not (Test-Path -LiteralPath $k)) { continue }
        foreach ($sub in @(Get-ChildItem -LiteralPath $k -ErrorAction SilentlyContinue)) {
            $p = Get-ItemProperty -LiteralPath $sub.PSPath -ErrorAction SilentlyContinue
            if ($null -eq $p) { continue }
            $nameProp = $p.PSObject.Properties['DisplayName']
            $locProp = $p.PSObject.Properties['InstallLocation']
            if (($null -eq $nameProp) -or ($null -eq $locProp)) { continue }
            if (-not ([string]$nameProp.Value -match '^MSYS2(\s|$)')) { continue }
            $loc = ([string]$locProp.Value).Trim().Trim('"')
            if ($loc.Length -gt 0) { $roots += $loc }
        }
    }
    return , $roots
}

# MSYS2-Ordner aus g++.exe/gcc.exe im PATH, sofern sie in <root>\ucrt64\bin bzw.
# <root>\mingw64\bin liegen.
function Get-Msys2PathRoots {
    $roots = @()
    if ([string]::IsNullOrEmpty($env:PATH)) { return , $roots }
    foreach ($entry in $env:PATH.Split(';')) {
        $dir = $entry.Trim().Trim('"')
        if ($dir.Length -eq 0) { continue }
        $hit = $false
        foreach ($exe in @('g++.exe', 'gcc.exe')) {
            if (Test-Path -LiteralPath (Join-Path $dir $exe) -PathType Leaf) { $hit = $true; break }
        }
        if (-not $hit) { continue }
        $full = [System.IO.Path]::GetFullPath($dir).TrimEnd('\')
        if ((Split-Path -Leaf $full) -ne 'bin') { continue }
        $envDir = Split-Path -Parent $full
        if ($HostGccEnvNames -notcontains (Split-Path -Leaf $envDir).ToLowerInvariant()) { continue }
        $roots += (Split-Path -Parent $envDir)
    }
    return , $roots
}

# <Laufwerk>:\msys64 auf bereiten lokalen Laufwerken.
function Get-Msys2DriveRoots {
    $roots = @()
    foreach ($d in [System.IO.DriveInfo]::GetDrives()) {
        if (($d.DriveType -ne [System.IO.DriveType]::Fixed) -and ($d.DriveType -ne [System.IO.DriveType]::Removable)) { continue }
        $ready = $false
        try { $ready = $d.IsReady } catch { $ready = $false }
        if (-not $ready) { continue }
        $root = Join-Path $d.RootDirectory.FullName 'msys64'
        if (Test-Path -LiteralPath $root -PathType Container) { $roots += $root }
    }
    return , $roots
}

# Umgebungen eines angegebenen Ordners: entweder ist er selbst eine Umgebung (bin\g++.exe)
# oder ein MSYS2-Ordner (ucrt64, mingw64 darin, in dieser Reihenfolge).
function Get-HostGccEnvDirs {
    param([string]$Root)
    if (Test-Path -LiteralPath (Join-Path $Root 'bin\g++.exe') -PathType Leaf) {
        return , @($Root)
    }
    $dirs = @()
    foreach ($n in $HostGccEnvNames) { $dirs += (Join-Path $Root $n) }
    return , $dirs
}

# Sucht den PC-Compiler (Reihenfolge s. Kopf). Liefert das Info-Objekt von Assert-HostGcc
# plus Source (Fundstelle) und Root; wirft mit Anleitung, wenn nichts passt.
function Find-HostGcc {
    param([string]$Msys2Root, [Parameter(Mandatory = $true)]$Pins)

    # 1. Ausdruecklich angegeben: nur dieser Ordner.
    $explicit = $null
    $explicitWhat = ''
    if (-not [string]::IsNullOrWhiteSpace($Msys2Root)) {
        $explicit = $Msys2Root.Trim().Trim('"')
        $explicitWhat = 'Parameter -Msys2Root'
    }
    elseif (-not [string]::IsNullOrWhiteSpace($env:MSYS2_ROOT)) {
        $explicit = $env:MSYS2_ROOT.Trim().Trim('"')
        $explicitWhat = 'Umgebungsvariable MSYS2_ROOT'
    }
    if ($null -ne $explicit) {
        if (-not (Test-Path -LiteralPath $explicit -PathType Container)) {
            throw ("PC-Compiler: {0} zeigt auf keinen Ordner: '{1}'.{2}" -f $explicitWhat, $explicit, $HostGccHelp)
        }
        $explicit = [System.IO.Path]::GetFullPath($explicit).TrimEnd('\')
        $reasons = @()
        foreach ($dir in (Get-HostGccEnvDirs -Root $explicit)) {
            try {
                $info = Assert-HostGcc -CcDir $dir -Pins $Pins
                $info | Add-Member -NotePropertyName Source -NotePropertyValue $explicitWhat
                $info | Add-Member -NotePropertyName Root -NotePropertyValue $explicit
                return $info
            }
            catch {
                $reasons += ('{0}: {1}' -f $dir, $_.Exception.Message)
            }
        }
        throw ("PC-Compiler: kein geeigneter MSYS2-GCC in '{0}' ({1}). Geprueft:`n    - {2}{3}" -f $explicit, $explicitWhat, ($reasons -join "`n    - "), $HostGccHelp)
    }

    # 2.-4. Automatische Suche.
    $candidates = New-Object System.Collections.Generic.List[object]
    $seen = @{}
    $sources = @(
        @{ What = 'Registry (Deinstallations-Eintrag MSYS2)'; Roots = (Get-Msys2RegistryRoots) },
        @{ What = 'PATH (g++/gcc in ucrt64\bin bzw. mingw64\bin)'; Roots = (Get-Msys2PathRoots) },
        @{ What = 'Laufwerke (<Laufwerk>:\msys64)'; Roots = (Get-Msys2DriveRoots) })
    foreach ($s in $sources) {
        foreach ($r in @($s.Roots)) {
            if (-not (Test-Path -LiteralPath $r -PathType Container)) { continue }
            $full = [System.IO.Path]::GetFullPath($r).TrimEnd('\')
            $key = Get-HostGccPathKey $full
            if ($seen.ContainsKey($key)) { continue }
            $seen[$key] = $true
            $candidates.Add([pscustomobject]@{ Source = $s.What; Root = $full })
        }
    }

    $reasons = @()
    foreach ($c in $candidates) {
        foreach ($dir in (Get-HostGccEnvDirs -Root $c.Root)) {
            if (-not (Test-Path -LiteralPath $dir -PathType Container)) { continue }
            try {
                $info = Assert-HostGcc -CcDir $dir -Pins $Pins
                $info | Add-Member -NotePropertyName Source -NotePropertyValue $c.Source
                $info | Add-Member -NotePropertyName Root -NotePropertyValue $c.Root
                return $info
            }
            catch {
                $reasons += ('{0}: {1}' -f $dir, $_.Exception.Message)
            }
        }
    }
    if ($candidates.Count -eq 0) {
        throw ("PC-Compiler: kein MSYS2 gefunden (Registry, PATH, <Laufwerk>:\msys64 durchsucht).{0}" -f $HostGccHelp)
    }
    $found = ($candidates | ForEach-Object { $_.Root }) -join ', '
    if ($reasons.Count -eq 0) {
        $reasons = @('keine Umgebung ucrt64 oder mingw64 vorhanden')
    }
    throw ("PC-Compiler: MSYS2 gefunden ({0}), aber kein geeigneter GCC. Geprueft:`n    - {1}{2}" -f $found, ($reasons -join "`n    - "), $HostGccHelp)
}
