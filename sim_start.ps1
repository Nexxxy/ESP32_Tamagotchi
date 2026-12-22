<#
.SYNOPSIS
    Starts the PC simulator (tamasim) with the chosen pet detail level.

.DESCRIPTION
    Asks for the detail level of the pet drawing (1..6, Enter = 3) and runs
    .\bz.ps1 run //tools/pcsim:tamasim --//libs/LUXEL:pet_detail=<level>

.PARAMETER Detail
    Detail level 1..6; skips the question.

.EXAMPLE
    .\sim_start.ps1
    .\sim_start.ps1 -Detail 6
#>
param(
    [ValidateRange(1, 6)]
    [int]$Detail
)

$defaultDetail = 3

if (-not $PSBoundParameters.ContainsKey('Detail')) {
    while ($true) {
        $answer = ([string](Read-Host "Detailstufe 1-6 (Enter = $defaultDetail)")).Trim()
        if ($answer -eq '') { $answer = [string]$defaultDetail }
        if ($answer -match '^[1-6]$') { break }
        Write-Host "Bitte eine Zahl von 1 bis 6 eingeben." -ForegroundColor Yellow
    }
    $Detail = [int]$answer
}

& (Join-Path $PSScriptRoot 'bz.ps1') run //tools/pcsim:tamasim "--//libs/LUXEL:pet_detail=$Detail"
exit $LASTEXITCODE
