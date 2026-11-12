# Erkennung des seriellen Ports des ESP32-Boards (USB-UART-Bridge CH340) fuer setup.ps1.
# Laden per Dot-Source:  . (Join-Path $RepoRoot 'tools\ps\esp-port.ps1')
#
# Liest nur die Geraeteliste von Windows (CIM-Klasse Win32_PnPEntity); oeffnet keinen
# seriellen Port. Lauffaehig unter Windows PowerShell 5.1 und PowerShell 7, auch mit
# Set-StrictMode -Version Latest.
#
# Find-EspSerialPort nimmt die Geraeteliste als Parameter (Objekte mit DeviceID, Name und
# optional Present), damit sich die Logik mit kuenstlichen Listen pruefen laesst; ohne
# Parameter fragt sie Windows. Regeln:
#   - Kandidat: DeviceID beginnt mit USB\VID_1A86&PID_7523 (CH340), Gross-/Kleinschreibung
#     egal; Geraete mit Present = $false (nicht angeschlossen) zaehlen nicht.
#   - Port: "(COMn)" am Ende des Namens, z. B. "USB-SERIAL CH340 (COM3)". Ein Kandidat
#     ohne "(COMn)" (z. B. Treiber fehlt) kann kein Port sein; er wird nur gemeldet.
#   - Genau ein Kandidat mit Port: Status 'Eins', Port gesetzt. Sonst 'Keins' oder
#     'Mehrere', Port = $null (setup.ps1 schreibt dann kein ESP_PORT; es wird nie geraten).

$EspPortVendorId = '1A86'
$EspPortProductId = '7523'

# DeviceID-Praefix der CH340-Bridge (ohne Platzhalter).
function Get-EspPortIdPrefix {
    return ('USB\VID_{0}&PID_{1}' -f $EspPortVendorId, $EspPortProductId)
}

# Echte Abfrage: alle CH340-Geraete laut Windows (WQL-Filter, \ im LIKE-Muster verdoppelt).
function Get-EspPortDevices {
    $filter = "DeviceID LIKE '{0}%'" -f (Get-EspPortIdPrefix).Replace('\', '\\')
    return @(Get-CimInstance -ClassName Win32_PnPEntity -Filter $filter -ErrorAction Stop)
}

# Eigenschaft lesen, ohne dass StrictMode bei fehlender Eigenschaft abbricht.
function Get-EspPortProperty {
    param($Object, [string]$Name)
    $p = $Object.PSObject.Properties[$Name]
    if ($null -eq $p) { return $null }
    return $p.Value
}

function Find-EspSerialPort {
    [CmdletBinding()]
    param([object[]]$Devices)
    if (-not $PSBoundParameters.ContainsKey('Devices')) {
        $Devices = Get-EspPortDevices
    }
    $prefix = (Get-EspPortIdPrefix).ToUpperInvariant()
    $withPort = New-Object System.Collections.Generic.List[object]
    $withoutPort = New-Object System.Collections.Generic.List[object]
    foreach ($d in @($Devices)) {
        if ($null -eq $d) { continue }
        $id = [string](Get-EspPortProperty -Object $d -Name 'DeviceID')
        $name = [string](Get-EspPortProperty -Object $d -Name 'Name')
        if (-not $id.ToUpperInvariant().StartsWith($prefix)) { continue }
        $present = Get-EspPortProperty -Object $d -Name 'Present'
        if (($null -ne $present) -and ($present -eq $false)) { continue }
        $m = [regex]::Match($name, '\((COM[0-9]+)\)\s*$', 'IgnoreCase')
        $entry = [pscustomobject]@{
            Port     = $null
            Name     = $name
            DeviceID = $id
        }
        if ($m.Success) {
            $entry.Port = $m.Groups[1].Value.ToUpperInvariant()
            $withPort.Add($entry)
        }
        else {
            $withoutPort.Add($entry)
        }
    }
    $status = 'Keins'
    $port = $null
    if ($withPort.Count -eq 1) {
        $status = 'Eins'
        $port = $withPort[0].Port
    }
    elseif ($withPort.Count -gt 1) {
        $status = 'Mehrere'
    }
    return [pscustomobject]@{
        Status      = $status
        Port        = $port
        Candidates  = $withPort.ToArray()
        WithoutPort = $withoutPort.ToArray()
    }
}
