# Portables uv (Python-Paketmanager) fuer die Analyse-Skripte unter helper/analysis/.
# Laden per Dot-Source:  . (Join-Path $RepoRoot 'tools\ps\uv-env.ps1')
# Gemeinsam genutzt von setup.ps1 (Install-Uv, Sync-UvProject) und tools/ps/esp-env.ps1
# (Get-UvEnvVars, Test-UvVersion). Setzt tool-check.ps1 (Invoke-Tool) und flat-yaml.ps1 voraus.
# Alles liegt projektlokal unter tools/uv/ (git-ignoriert): uv.exe, verwaltetes Python,
# Cache. Nichts wird global installiert, kein System-Python wird benutzt.
# Lauffaehig unter Windows PowerShell 5.1 und PowerShell 7.

# Pins aus tools/uv-pins.yaml, geprueft und normalisiert.
function Read-UvPins {
    param([Parameter(Mandatory = $true)][string]$RepoRoot)
    $pinPath = Join-Path $RepoRoot 'tools\uv-pins.yaml'
    $pins = Read-FlatYaml -Path $pinPath
    Assert-FlatYamlKeys -Table $pins -Keys @('uv_version', 'uv_sha256', 'uv_url_template', 'python_version') -Path $pinPath
    $sha = $pins['uv_sha256'].ToLowerInvariant()
    if (-not ($sha -match '^[0-9a-f]{64}$')) {
        throw "uv_sha256 in $pinPath ist kein SHA-256-Hexwert: '$($pins['uv_sha256'])'"
    }
    if (-not ($pins['uv_version'] -match '^[0-9]+\.[0-9]+\.[0-9]+$')) {
        throw "uv_version in $pinPath ist keine Version x.y.z: '$($pins['uv_version'])'"
    }
    if (-not ($pins['python_version'] -match '^[0-9]+\.[0-9]+\.[0-9]+$')) {
        throw "python_version in $pinPath muss exakt mit Patch angegeben sein (x.y.z): '$($pins['python_version'])'"
    }
    return [pscustomobject]@{
        Version       = $pins['uv_version']
        Sha256        = $sha
        Url           = $pins['uv_url_template'].Replace('{version}', $pins['uv_version'])
        PythonVersion = $pins['python_version']
        PinPath       = $pinPath
    }
}

# Umgebungsvariablen, die uv in den Projektordner lenken (Wert = Pfad bzw. Text).
# UV_NO_CONFIG: keine uv.toml des Benutzers (Reproduzierbarkeit).
# UV_PYTHON_PREFERENCE=only-managed: nur von uv verwaltetes Python (kein System-Python).
# UV_PYTHON_INSTALL_BIN/_REGISTRY=0: keine Python-Verknuepfung im Benutzerprofil, kein
# Eintrag in der Windows-Registry (PEP 514).
function Get-UvEnvVars {
    param([Parameter(Mandatory = $true)][string]$RepoRoot)
    $uvDir = Join-Path $RepoRoot 'tools\uv'
    $vars = [ordered]@{
        UV_PYTHON_INSTALL_DIR      = (Join-Path $uvDir 'python')
        UV_CACHE_DIR               = (Join-Path $uvDir 'cache')
        UV_TOOL_DIR                = (Join-Path $uvDir 'tools')
        UV_PYTHON_PREFERENCE       = 'only-managed'
        UV_PYTHON_INSTALL_BIN      = '0'
        UV_PYTHON_INSTALL_REGISTRY = '0'
        UV_NO_CONFIG               = '1'
    }
    return $vars
}

# "uv --version" gegen die erwartete Version. Liefert $null bei Erfolg, sonst eine Begruendung.
function Test-UvVersion {
    param([Parameter(Mandatory = $true)][string]$Path, [Parameter(Mandatory = $true)][string]$Version)
    $r = Invoke-Tool -FilePath $Path -Arguments @('--version')
    $first = ''
    if ($r.Lines.Count -gt 0) { $first = $r.Lines[0].Trim() }
    if (($r.ExitCode -ne 0) -or (-not ($first -match ('^uv ' + [regex]::Escape($Version) + '(\s|$)')))) {
        return ("'uv --version' liefert '{0}' (Exit {1}), erwartet 'uv {2}'" -f $first, $r.ExitCode, $Version)
    }
    return $null
}
