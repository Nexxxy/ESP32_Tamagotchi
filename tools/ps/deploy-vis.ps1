<#
.SYNOPSIS
    Deploys a delivery of the pet rendering library (vis.zip) to libs/NexPetVM.

.DESCRIPTION
    Extracts the zip into a temporary folder, locates the package root (the folder that holds
    API.md, exactly one) and inside it the library folder (the one with library.json), checks
    everything and only then replaces libs/NexPetVM completely (files removed upstream
    disappear):

        libs/NexPetVM/*.cpp, library.json, NexPetVM/*.h    library, unchanged
        libs/NexPetVM/examples/, API.md, VERSION.txt       from the package root
        libs/NexPetVM/BUILD.bazel                          from tools/ps/vis-build.bazel.tpl

    The package's own BUILD.bazel is not used (it loads rules this repo does not have).
    Runs under Windows PowerShell 5.1 and PowerShell 7.

.PARAMETER Zip
    The delivery. Default: <repo>\vis.zip.

.EXAMPLE
    .\tools\ps\deploy-vis.ps1
.EXAMPLE
    .\tools\ps\deploy-vis.ps1 -Zip D:\downloads\vis.zip
#>
[CmdletBinding()]
param(
    [string]$Zip
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$targetDir = Join-Path $repoRoot 'libs\NexPetVM'
$templateFile = Join-Path $PSScriptRoot 'vis-build.bazel.tpl'
if (-not $Zip) { $Zip = Join-Path $repoRoot 'vis.zip' }

function Write-VisLine {
    param([string]$Text, [string]$Color)
    if ($Color) { Write-Host ("[deploy-vis] {0}" -f $Text) -ForegroundColor $Color }
    else { Write-Host ("[deploy-vis] {0}" -f $Text) }
}

# File content without CR, so a checkout with converted line endings does not count as a change.
function Get-VisText {
    param([string]$Path)
    return ([System.IO.File]::ReadAllText($Path)).Replace("`r", '')
}

function Get-VisVersion {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return '(none)' }
    return (((Get-VisText $Path).Trim()) -replace "`n", ' | ')
}

# Extracts entry by entry and refuses entries that would leave the destination folder.
function Expand-VisZip {
    param([string]$ZipPath, [string]$Destination)
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $root = [System.IO.Path]::GetFullPath($Destination).TrimEnd('\') + '\'
    $archive = [System.IO.Compression.ZipFile]::OpenRead($ZipPath)
    try {
        foreach ($entry in $archive.Entries) {
            $name = $entry.FullName.Replace('/', '\')
            $full = [System.IO.Path]::GetFullPath((Join-Path $Destination $name))
            if (-not $full.StartsWith($root, [System.StringComparison]::OrdinalIgnoreCase)) {
                throw "zip entry leaves the destination folder: $($entry.FullName)"
            }
            if ($name.EndsWith('\')) {
                [void][System.IO.Directory]::CreateDirectory($full)
                continue
            }
            [void][System.IO.Directory]::CreateDirectory([System.IO.Path]::GetDirectoryName($full))
            [System.IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $full, $true)
        }
    }
    finally {
        $archive.Dispose()
    }
}

$tempDir = $null
$exitCode = 0
try {
    if (-not (Test-Path -LiteralPath (Join-Path $repoRoot 'MODULE.bazel') -PathType Leaf)) { throw "not the repo root: $repoRoot" }
    if (-not (Test-Path -LiteralPath $templateFile -PathType Leaf)) { throw "template missing: $templateFile" }
    if (-not (Test-Path -LiteralPath $Zip -PathType Leaf)) { throw "zip not found: $Zip" }
    $zipFull = (Resolve-Path -LiteralPath $Zip).ProviderPath

    $tempDir = Join-Path ([System.IO.Path]::GetTempPath()) ('deploy-vis-' + [System.Guid]::NewGuid().ToString('N'))
    $unpacked = Join-Path $tempDir 'zip'
    $staging = Join-Path $tempDir 'staging'
    [void][System.IO.Directory]::CreateDirectory($unpacked)
    [void][System.IO.Directory]::CreateDirectory($staging)
    Expand-VisZip -ZipPath $zipFull -Destination $unpacked

    # ---- Validate the package before the repo is touched --------------------------------
    $apiFiles = @(Get-ChildItem -LiteralPath $unpacked -Recurse -File -Filter 'API.md')
    if ($apiFiles.Count -ne 1) { throw "expected exactly one API.md in the zip, found $($apiFiles.Count)" }
    $packageRoot = $apiFiles[0].Directory.FullName

    $libraryFiles = @(Get-ChildItem -LiteralPath $packageRoot -Recurse -File -Filter 'library.json')
    if ($libraryFiles.Count -ne 1) { throw "expected exactly one library.json in the package, found $($libraryFiles.Count)" }
    $libDir = $libraryFiles[0].Directory.FullName

    $sources = @(Get-ChildItem -LiteralPath $libDir -File -Filter '*.cpp')
    if ($sources.Count -eq 0) { throw "no *.cpp files in the library folder" }
    $headerDir = Join-Path $libDir 'NexPetVM'
    if (-not (Test-Path -LiteralPath (Join-Path $headerDir 'Creature.h') -PathType Leaf)) { throw "header NexPetVM/Creature.h missing" }
    $headers = @(Get-ChildItem -LiteralPath $headerDir -File -Filter '*.h')
    foreach ($relative in @('VERSION.txt', 'examples\pet_blit.h')) {
        if (-not (Test-Path -LiteralPath (Join-Path $packageRoot $relative) -PathType Leaf)) { throw "package file missing: $relative" }
    }

    # ---- Assemble the new folder ----------------------------------------------------------
    foreach ($file in $sources) { Copy-Item -LiteralPath $file.FullName -Destination $staging }
    Copy-Item -LiteralPath $libraryFiles[0].FullName -Destination $staging
    $stagingHeaders = Join-Path $staging 'NexPetVM'
    [void][System.IO.Directory]::CreateDirectory($stagingHeaders)
    foreach ($file in $headers) { Copy-Item -LiteralPath $file.FullName -Destination $stagingHeaders }
    Copy-Item -LiteralPath (Join-Path $packageRoot 'examples') -Destination (Join-Path $staging 'examples') -Recurse
    Copy-Item -LiteralPath $apiFiles[0].FullName -Destination $staging
    Copy-Item -LiteralPath (Join-Path $packageRoot 'VERSION.txt') -Destination $staging
    Copy-Item -LiteralPath $templateFile -Destination (Join-Path $staging 'BUILD.bazel')

    # ---- Compare with the deployed version, then replace it -------------------------------
    $oldVersion = Get-VisVersion (Join-Path $targetDir 'VERSION.txt')
    $newVersion = Get-VisVersion (Join-Path $staging 'VERSION.txt')
    $oldApi = Join-Path $targetDir 'API.md'
    $apiState = 'new'
    if (Test-Path -LiteralPath $oldApi -PathType Leaf) {
        if ((Get-VisText $oldApi) -ceq (Get-VisText (Join-Path $staging 'API.md'))) { $apiState = 'same' }
        else { $apiState = 'changed' }
    }

    if (Test-Path -LiteralPath $targetDir) { Remove-Item -LiteralPath $targetDir -Recurse -Force }
    Copy-Item -LiteralPath $staging -Destination $targetDir -Recurse

    Write-VisLine ("source:  {0}" -f $zipFull)
    Write-VisLine ("target:  {0} ({1} sources, {2} headers)" -f $targetDir, $sources.Count, $headers.Count)
    Write-VisLine ("old version: {0}" -f $oldVersion)
    Write-VisLine ("new version: {0}" -f $newVersion)
    if ($apiState -eq 'changed') { Write-VisLine "API.md CHANGED: check whether the wrapper (src/visu/visu.cpp) needs an update." 'Yellow' }
    elseif ($apiState -eq 'same') { Write-VisLine "API.md unchanged." }
    else { Write-VisLine "API.md: first deployment." }
    Write-VisLine "next step: .\bz.ps1 build //..." 'Green'
}
catch {
    Write-VisLine ("ERROR: {0}" -f $_.Exception.Message) 'Red'
    $exitCode = 1
}
finally {
    if ($tempDir -and (Test-Path -LiteralPath $tempDir)) { Remove-Item -LiteralPath $tempDir -Recurse -Force -ErrorAction SilentlyContinue }
}
exit $exitCode
