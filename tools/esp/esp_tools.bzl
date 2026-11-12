"""Repo-Regel esp_tools: Python, esptool.py und Framework-Dateien fuer die Image-Regeln.

Stellt die Werkzeuge bereit, mit denen PlatformIO die Images erzeugt (T8,
tools/ref-pio/flags/esptool_elf2image.txt, bootloader_cmd.txt, partitions_cmd.txt):

    python esptool.py --chip esp32 elf2image ...      (bootloader.bin, firmware.bin)
    python gen_esp32part.py -q default.csv ...        (partitions.bin)
    boot_app0.bin                                     (fertige Datei, nur kopiert)

Ablauf (laeuft bei jedem Fetch, also beim ersten Build und nach jeder Aenderung
einer beobachteten Eingabe):

1. Pfade aus den Umgebungsvariablen lesen (gesetzt von bz.ps1/start_env.ps1 aus
   .env.local.ps1, geschrieben von setup.ps1). repository_ctx.getenv meldet jede
   Variable als Eingabe an: ein anderer Wert laesst die Regel neu laufen.
     ESP_PYTHON         Python aus ~/.platformio/penv (E5)
     ESP_ESPTOOL        esptool.py im Paket tool-esptoolpy (E1)
     ESP_FRAMEWORK_DIR  framework-arduinoespressif32 (E30: boot_app0.bin, default.csv
                        und gen_esp32part.py werden nicht gevendort)
2. Pins aus tools/pio-pins.yaml lesen (Label-Attribut, beobachtet; flaches YAML wie
   setup.ps1). Massgeblich:
     esptoolpy       "<owner>/<name>@<version>" -> name/version der package.json neben
                     esptool.py
     framework       "<owner>/<name>@<version>" -> name/version der package.json in
                     ESP_FRAMEWORK_DIR
     esptool_version Gegenprobe "python esptool.py version" (eine Zeile == Pin)
     python_version  Gegenprobe "python --version" (== "Python <pin>")
   Die Versionen stehen damit nur in der Pin-Datei, nicht zusaetzlich hier. Jede
   Abweichung und jede fehlende Datei bricht laut ab (fail), der Build startet nicht.
3. Repo erzeugen (Windows: Ordner = Junction, einzelne Datei = Kopie, Befund T2 b):
     esptool.py         Kopie (beobachtet: eine Aenderung laesst die Regel neu laufen)
     esptool/           Junction auf das Python-Paket esptool neben esptool.py
                        (esptool.py importiert es aus seinem eigenen Ordner)
     gen_esp32part.py   Kopie von <Framework>/tools/gen_esp32part.py (beobachtet)
     partitions/        Junction auf <Framework>/tools/partitions (default.csv,
                        boot_app0.bin und die anderen Tabellen des Frameworks)
     defs.bzl           PYTHON = absoluter Pfad aus ESP_PYTHON
     BUILD.bazel        aus esp_tools_repo.BUILD.tpl: Ziel :tools (EspToolsInfo) und
                        exports_files fuer partitions/*.csv und partitions/boot_app0.bin
   Der Python-Pfad (mit Benutzername) steht nur in defs.bzl/BUILD.bazel unter _build,
   nicht in eingecheckten Dateien und nicht in MODULE.bazel.lock.

Nicht von Bazel verfolgt: die Python-Installation selbst und die Pakete in der penv
(z. B. pyserial, das esptool importiert). Sie sind ueber python_version und
esptool_version gegengeprueft, nicht gehasht (E11).

Hinweis: Unter <output_base>\\external liegen danach Junctions auf PlatformIO-Ordner.
_build nur ueber "bz clean --expunge" loeschen, nie rekursiv.
"""

_PINS_KEY_ESPTOOLPY = "esptoolpy"
_PINS_KEY_FRAMEWORK = "framework"
_PINS_KEY_ESPTOOL_VERSION = "esptool_version"
_PINS_KEY_PYTHON_VERSION = "python_version"

# Dateien im Framework (relativ zu ESP_FRAMEWORK_DIR), die die Image-Regeln brauchen.
_FW_GEN_PART = "tools/gen_esp32part.py"
_FW_PARTITIONS = "tools/partitions"
_FW_REQUIRED = [
    _FW_GEN_PART,
    _FW_PARTITIONS + "/default.csv",
    _FW_PARTITIONS + "/boot_app0.bin",
]

def _fail(msg):
    fail("\n[esp_tools] FEHLER: " + msg + "\n")

def _parse_flat_yaml(text, origin):
    """Mini-Parser fuer flaches YAML (key: "value"), wie tools/ps/flat-yaml.ps1.

    Gleiche Logik wie in tools/toolchain/esp_toolchain.bzl (private Funktionen lassen
    sich nicht laden).
    """
    result = {}
    lines = text.replace("\r\n", "\n").split("\n")
    for idx, line in enumerate(lines):
        stripped = line.strip()
        if stripped == "" or stripped.startswith("#"):
            continue
        key, sep, rest = stripped.partition(":")
        key = key.strip()
        rest = rest.strip()
        valid_key = key != "" and all([c.isalnum() or c == "_" for c in key.elems()])
        if not sep or not valid_key or len(rest) < 2 or not rest.startswith("\"") or not rest.endswith("\""):
            _fail("%s, Zeile %d: ungueltige Zeile (erwartet: key: \"value\"): %s" % (origin, idx + 1, stripped))
        if key in result:
            _fail("%s, Zeile %d: doppelter Schluessel '%s'" % (origin, idx + 1, key))
        result[key] = rest[1:-1]
    return result

def _require(pins, key, origin):
    value = pins.get(key, "")
    if value.strip() == "":
        _fail("%s: Pflichtschluessel '%s' fehlt oder ist leer" % (origin, key))
    return value

def _split_pio_spec(spec, origin):
    """'<owner>/<name>@<version>' -> (name, version)."""
    owner_name, sep, version = spec.partition("@")
    owner, sep2, name = owner_name.partition("/")
    if not sep or not sep2 or owner == "" or name == "" or version == "" or "@" in version:
        _fail("%s: ungueltige pio-Spezifikation '%s' (erwartet: <owner>/<name>@<version>)" % (origin, spec))
    return name, version

def _getenv_path(rctx, name):
    """Liest eine Pfad-Variable (beobachtet), ohne abschliessende Trenner."""
    value = rctx.getenv(name)
    if value == None or value.strip() == "":
        _fail(("%s ist nicht gesetzt. Bazel nur ueber 'bz' aufrufen (bz.ps1 laedt " +
               ".env.local.ps1); fehlt die Datei, zuerst setup.ps1 ausfuehren.") % name)
    value = value.strip().rstrip("\\/")
    if "\"" in value:
        _fail("%s enthaelt ein unzulaessiges Zeichen (\"): %s" % (name, value))
    return value

def _check_package(rctx, pkg_dir, pins, key, origin, env_name):
    """name/version der package.json in pkg_dir gegen den Pin <key> pruefen."""
    pin_name, pin_version = _split_pio_spec(_require(pins, key, origin), origin)
    manifest_path = rctx.path(pkg_dir + "/package.json")
    if not manifest_path.exists:
        _fail("package.json fehlt in %s (%s). setup.ps1 erneut ausfuehren." % (pkg_dir, env_name))
    manifest = json.decode(rctx.read(manifest_path, watch = "yes"))
    m_name = manifest.get("name", "")
    m_version = manifest.get("version", "")
    if m_name != pin_name or m_version != pin_version:
        _fail(("Paket-Version passt nicht zum Pin.\n" +
               "  package.json: %s@%s (%s)\n" +
               "  Pin (%s, '%s'): %s@%s\n" +
               "  %s bzw. Pin pruefen, setup.ps1 erneut ausfuehren.") %
              (m_name, m_version, manifest_path, origin, key, pin_name, pin_version, env_name))
    return pin_version

def _output_lines(res):
    return [l.strip() for l in (res.stdout + "\n" + res.stderr).replace("\r\n", "\n").split("\n")]

def _esp_tools_impl(rctx):
    python = _getenv_path(rctx, "ESP_PYTHON")
    esptool = _getenv_path(rctx, "ESP_ESPTOOL")
    fw_dir = _getenv_path(rctx, "ESP_FRAMEWORK_DIR")

    pins_origin = str(rctx.attr.pins)
    pins = _parse_flat_yaml(rctx.read(rctx.attr.pins), pins_origin)
    esptool_version = _require(pins, _PINS_KEY_ESPTOOL_VERSION, pins_origin)
    python_version = _require(pins, _PINS_KEY_PYTHON_VERSION, pins_origin)

    # Python: Datei vorhanden, "python --version" == "Python <pin>".
    if not rctx.path(python).exists:
        _fail("ESP_PYTHON zeigt auf keine Datei: %s. setup.ps1 erneut ausfuehren." % python)
    res = rctx.execute([python, "--version"])
    got = [l for l in _output_lines(res) if l != ""]
    expected = "Python " + python_version
    if res.return_code != 0 or expected not in got:
        _fail(("python --version passt nicht zum Pin (erwartet '%s'):\n" +
               "  ESP_PYTHON: %s\n  Ausgabe (Exit %d): %s\n  Pin: %s, '%s'") %
              (expected, python, res.return_code, " | ".join(got), pins_origin, _PINS_KEY_PYTHON_VERSION))

    # esptool.py: Paket tool-esptoolpy (package.json neben esptool.py) und Selbstauskunft.
    esptool_path = rctx.path(esptool)
    if not esptool_path.exists or esptool_path.is_dir:
        _fail("ESP_ESPTOOL zeigt auf keine Datei: %s. setup.ps1 erneut ausfuehren." % esptool)
    esptool_dir = str(esptool_path.dirname)
    _check_package(rctx, esptool_dir, pins, _PINS_KEY_ESPTOOLPY, pins_origin, "ESP_ESPTOOL")
    esptool_pkg = rctx.path(esptool_dir + "/esptool")
    if not esptool_pkg.exists or not esptool_pkg.is_dir:
        _fail("Python-Paket 'esptool' fehlt neben esptool.py: %s" % esptool_pkg)
    res = rctx.execute([python, esptool, "version"])
    got = [l for l in _output_lines(res) if l != ""]
    if res.return_code != 0 or esptool_version not in got:
        _fail(("'esptool.py version' passt nicht zum Pin (erwartet eine Zeile '%s'):\n" +
               "  ESP_ESPTOOL: %s\n  Ausgabe (Exit %d): %s\n  Pin: %s, '%s'") %
              (esptool_version, esptool, res.return_code, " | ".join(got), pins_origin, _PINS_KEY_ESPTOOL_VERSION))

    # Framework: Version und die Dateien fuer bootloader/partitions/boot_app0.
    fw_path = rctx.path(fw_dir)
    if not fw_path.exists or not fw_path.is_dir:
        _fail("ESP_FRAMEWORK_DIR zeigt auf keinen Ordner: %s. setup.ps1 erneut ausfuehren." % fw_dir)
    _check_package(rctx, fw_dir, pins, _PINS_KEY_FRAMEWORK, pins_origin, "ESP_FRAMEWORK_DIR")
    missing = [f for f in _FW_REQUIRED if not rctx.path(fw_dir + "/" + f).exists]
    if missing:
        _fail(("Im Framework fehlen Dateien fuer die Image-Regeln:\n  %s\n" +
               "  ESP_FRAMEWORK_DIR: %s\n  Framework-Installation pruefen, setup.ps1 erneut ausfuehren.") %
              ("\n  ".join(missing), fw_dir))

    # Repo-Inhalt. Einzelne Dateien werden unter Windows kopiert; rctx.watch laesst die
    # Regel neu laufen, wenn sich das Original aendert. Ordner werden Junctions.
    rctx.symlink(esptool_path, "esptool.py")
    rctx.watch(esptool_path)
    rctx.symlink(esptool_pkg, "esptool")
    gen_part = rctx.path(fw_dir + "/" + _FW_GEN_PART)
    rctx.symlink(gen_part, "gen_esp32part.py")
    rctx.watch(gen_part)
    rctx.symlink(rctx.path(fw_dir + "/" + _FW_PARTITIONS), "partitions")

    rctx.file(
        "defs.bzl",
        ("# Erzeugt von //tools/esp:esp_tools.bzl - nicht von Hand aendern.\n" +
         "# Python aus ESP_PYTHON (penv), geprueft gegen tools/pio-pins.yaml (%s).\n" +
         "PYTHON = %s\n") % (python_version, json.encode(python)),
        executable = False,
    )
    rctx.template(
        "BUILD.bazel",
        rctx.attr._build_tpl,
        substitutions = {
            "%{image_bzl}": str(rctx.attr._image_bzl),
            "%{esptool_version}": esptool_version,
            "%{python_version}": python_version,
        },
        executable = False,
    )
    rctx.file("REPO.bazel", "")

esp_tools = repository_rule(
    implementation = _esp_tools_impl,
    attrs = {
        "pins": attr.label(
            default = Label("//:tools/pio-pins.yaml"),
            allow_single_file = True,
            doc = "Pin-Datei (flaches YAML) mit esptoolpy, framework, esptool_version, python_version.",
        ),
        "_build_tpl": attr.label(default = Label("//tools/esp:esp_tools_repo.BUILD.tpl")),
        "_image_bzl": attr.label(default = Label("//tools/esp:image.bzl")),
    },
    doc = "Stellt Python, esptool.py und die Framework-Dateien fuer die Image-Regeln bereit.",
)
