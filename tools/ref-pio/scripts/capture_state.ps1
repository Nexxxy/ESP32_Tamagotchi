param(
    [Parameter(Mandatory)][string]$Tag,
    [Parameter(Mandatory)][string]$OutDir,
    [string]$PioHome = $(if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { Join-Path $env:USERPROFILE '.platformio' })
)
# Captures the PlatformIO system state (packages/platforms folders + pio pkg list --global)
# Usage: .\capture_state.ps1 -Tag before -OutDir <dir> [-PioHome <PlatformIO home>]
# Writes <OutDir>\dirs_<Tag>.txt and <OutDir>\pkg_list_global_<Tag>.txt
$ErrorActionPreference = 'Stop'
$out = $OutDir
$pio = Join-Path $PioHome 'penv\Scripts\pio.exe'
$home_pio = $PioHome
New-Item -ItemType Directory -Force $out | Out-Null

$lines = foreach ($sub in 'packages', 'platforms') {
    Get-ChildItem (Join-Path $home_pio $sub) -Directory | Sort-Object Name | ForEach-Object {
        $ver = ''
        foreach ($m in 'package.json', 'platform.json') {
            $p = Join-Path $_.FullName $m
            if (Test-Path $p) { $ver = (Get-Content $p -Raw | ConvertFrom-Json).version; break }
        }
        "{0}/{1}`tversion={2}`tmtime={3:o}" -f $sub, $_.Name, $ver, $_.LastWriteTimeUtc
    }
}
$lines | Set-Content -Encoding utf8 (Join-Path $out "dirs_$Tag.txt")

& $pio pkg list --global 2>&1 | Set-Content -Encoding utf8 (Join-Path $out "pkg_list_global_$Tag.txt")
"exit=$LASTEXITCODE" | Add-Content -Encoding utf8 (Join-Path $out "pkg_list_global_$Tag.txt")
Write-Output "captured $Tag"
