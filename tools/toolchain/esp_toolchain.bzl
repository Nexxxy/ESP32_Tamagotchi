"""Repo-Regel esp_toolchain: Xtensa-gcc aus PlatformIO als Bazel-Repo.

Ablauf (laeuft bei jedem Fetch, also beim ersten Build und nach jeder Aenderung
einer beobachteten Eingabe):

1. Pfad der Toolchain aus der Umgebungsvariable ESP_TOOLCHAIN_DIR lesen
   (gesetzt von bz.ps1/start_env.ps1 aus .env.local.ps1). repository_ctx.getenv
   meldet die Variable als Eingabe an: ein anderer Wert laesst die Regel neu laufen.
2. Pins aus tools/pio-pins.yaml lesen (flaches YAML, wie setup.ps1). Massgeblich:
   - toolchain:   "<owner>/<name>@<version>"  -> name und version der package.json
   - gcc_version, gcc_build: Gegenprobe ueber "gcc --version"
   Die Version steht damit nur in der Pin-Datei, nicht zusaetzlich hier.
3. package.json der Toolchain lesen (beobachtet: eine Aenderung laesst die Regel neu
   laufen) und name/version exakt gegen den Pin pruefen; gcc --version pruefen.
   Jede Abweichung bricht laut ab (fail), der Build startet dann nicht.
4. Repo erzeugen: die Toolchain-Ordner bin, lib, libexec, xtensa-esp32-elf als
   Verweise (unter Windows Junctions) auf ESP_TOOLCHAIN_DIR, dazu ein BUILD.bazel mit
   Dateigruppen, der Toolchain-Konfiguration (//tools/toolchain:cc_toolchain_config.bzl)
   und dem cc_toolchain. Die eingebauten Include-Ordner ermittelt die Regel ueber
   "gcc -E -v" (nicht hart kodiert).
5. Framework-Pfad fuer __FILE__ (E16): ESP_FRAMEWORK_DIR lesen (ebenfalls per
   repository_ctx.getenv, also beobachtet: ein anderer Wert laesst die Regel neu
   laufen), auf "/" umrechnen und als framework_dir an die Toolchain-Konfiguration
   geben. Die Konfiguration bildet damit die Quellpfade der Libs im Repo per
   -fmacro-prefix-map auf die PlatformIO-Pfade ab. Der Pfad (mit Benutzername) steht
   nur im erzeugten BUILD.bazel unter _build, nicht in eingecheckten Dateien.

Hinweis: Unter <output_base>\\external liegen danach Junctions auf die
PlatformIO-Toolchain. _build nur ueber "bz clean --expunge" loeschen, nie rekursiv.
"""

_PINS_KEY_TOOLCHAIN = "toolchain"
_PINS_KEY_GCC_VERSION = "gcc_version"
_PINS_KEY_GCC_BUILD = "gcc_build"

# Ordner der Toolchain, die ins Repo verlinkt werden (share: nur Doku, nicht noetig).
_LINKED_DIRS = ["bin", "lib", "libexec", "xtensa-esp32-elf"]

_TARGET = "xtensa-esp32-elf"

def _fail(msg):
    fail("\n[esp_toolchain] FEHLER: " + msg + "\n")

def _parse_flat_yaml(text, origin):
    """Mini-Parser fuer flaches YAML (key: "value"), wie tools/ps/flat-yaml.ps1."""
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

def _norm_path(path):
    """Vereinheitlicht auf '/' und loest '.' und '..' auf (rein textuell)."""
    parts = []
    for p in path.replace("\\", "/").split("/"):
        if p == "" or p == ".":
            if not parts and p == "":
                parts.append("")
            continue
        if p == ".." and parts and parts[-1] not in ["", ".."]:
            parts.pop()
        else:
            parts.append(p)
    return "/".join(parts)

def _builtin_include_dirs(rctx, gcc_driver, tc_dir, lang):
    """Liest die Suchliste '#include <...>' aus 'gcc -E -v' und gibt sie relativ zu tc_dir zurueck."""
    empty = "_probe_empty." + ("cpp" if lang == "c++" else "c")
    rctx.file(empty, "")
    res = rctx.execute([gcc_driver, "-E", "-x", lang, "-v", str(rctx.path(empty))])
    rctx.delete(empty)
    if res.return_code != 0:
        _fail("'%s -E -v' fehlgeschlagen (Exit %d):\n%s" % (gcc_driver, res.return_code, res.stderr))
    dirs = []
    inside = False
    root = _norm_path(tc_dir).lower() + "/"
    for line in res.stderr.replace("\r\n", "\n").split("\n"):
        if line.startswith("#include <...> search starts here:"):
            inside = True
            continue
        if line.startswith("End of search list."):
            break
        if inside and line.startswith(" "):
            norm = _norm_path(line.strip())
            if not norm.lower().startswith(root):
                _fail("Include-Ordner '%s' liegt nicht unter ESP_TOOLCHAIN_DIR (%s)" % (line.strip(), tc_dir))
            dirs.append(norm[len(root):])
    if not dirs:
        _fail("'%s -E -v' lieferte keine Include-Ordner:\n%s" % (gcc_driver, res.stderr))
    return dirs

def _esp_toolchain_impl(rctx):
    tc_dir = rctx.getenv("ESP_TOOLCHAIN_DIR")
    if tc_dir == None or tc_dir.strip() == "":
        _fail("ESP_TOOLCHAIN_DIR ist nicht gesetzt. Bazel nur ueber 'bz' aufrufen " +
              "(bz.ps1 laedt .env.local.ps1); fehlt die Datei, zuerst setup.ps1 ausfuehren.")
    tc_dir = tc_dir.strip().rstrip("\\/")

    # Pins (Label-Attribut: Bazel beobachtet die Datei, eine Aenderung fuehrt zum Neu-Fetch).
    pins_origin = str(rctx.attr.pins)
    pins = _parse_flat_yaml(rctx.read(rctx.attr.pins), pins_origin)
    pin_name, pin_version = _split_pio_spec(_require(pins, _PINS_KEY_TOOLCHAIN, pins_origin), pins_origin)
    gcc_version = _require(pins, _PINS_KEY_GCC_VERSION, pins_origin)
    gcc_build = _require(pins, _PINS_KEY_GCC_BUILD, pins_origin)

    tc_path = rctx.path(tc_dir)
    if not tc_path.exists or not tc_path.is_dir:
        _fail("ESP_TOOLCHAIN_DIR zeigt auf keinen Ordner: %s. setup.ps1 erneut ausfuehren." % tc_dir)
    manifest_path = rctx.path(tc_dir + "/package.json")
    if not manifest_path.exists:
        _fail("package.json fehlt in %s. setup.ps1 erneut ausfuehren." % tc_dir)
    manifest = json.decode(rctx.read(manifest_path, watch = "yes"))
    m_name = manifest.get("name", "")
    m_version = manifest.get("version", "")
    if m_name != pin_name or m_version != pin_version:
        _fail(("Toolchain-Version passt nicht zum Pin.\n" +
               "  package.json: %s@%s (%s)\n" +
               "  Pin (%s, '%s'): %s@%s\n" +
               "  ESP_TOOLCHAIN_DIR bzw. Pin pruefen, setup.ps1 erneut ausfuehren.") %
              (m_name, m_version, manifest_path, pins_origin, _PINS_KEY_TOOLCHAIN, pin_name, pin_version))

    # Gegenprobe ueber den Compiler selbst.
    gcc = tc_dir + "/bin/" + _TARGET + "-gcc.exe"
    if not rctx.path(gcc).exists:
        _fail("Compiler fehlt: %s" % gcc)
    res = rctx.execute([gcc, "--version"])
    first_line = res.stdout.replace("\r\n", "\n").split("\n")[0].strip()
    expected = "(crosstool-NG %s) %s" % (gcc_build, gcc_version)
    if res.return_code != 0 or expected not in first_line:
        _fail("gcc --version passt nicht zu den Pins (erwartet '%s'):\n  %s\n  Ausgabe: %s" %
              (expected, gcc, first_line or res.stderr))

    # Toolchain-Ordner verlinken (Windows: Junctions, s. Befund T2 b).
    for d in _LINKED_DIRS:
        src = rctx.path(tc_dir + "/" + d)
        if not src.exists:
            _fail("Ordner fehlt in der Toolchain: %s" % src)
        rctx.symlink(src, d)

    # Framework-Pfad fuer -fmacro-prefix-map (Schreibweise wie PlatformIO: "/" als Trenner,
    # Laufwerk und Gross-/Kleinschreibung unveraendert aus ESP_FRAMEWORK_DIR).
    fw_dir = rctx.getenv("ESP_FRAMEWORK_DIR")
    if fw_dir == None or fw_dir.strip() == "":
        _fail("ESP_FRAMEWORK_DIR ist nicht gesetzt. Bazel nur ueber 'bz' aufrufen " +
              "(bz.ps1 laedt .env.local.ps1); fehlt die Datei, zuerst setup.ps1 ausfuehren.")
    fw_dir = fw_dir.strip().replace("\\", "/").rstrip("/")
    if "\"" in fw_dir or "=" in fw_dir:
        _fail("ESP_FRAMEWORK_DIR enthaelt ein unzulaessiges Zeichen (\" oder =): %s" % fw_dir)
    fw_path = rctx.path(fw_dir)
    if not fw_path.exists or not fw_path.is_dir:
        _fail("ESP_FRAMEWORK_DIR zeigt auf keinen Ordner: %s. setup.ps1 erneut ausfuehren." % fw_dir)

    c_dirs = _builtin_include_dirs(rctx, gcc, tc_dir, "c")
    cxx_dirs = _builtin_include_dirs(rctx, gcc, tc_dir, "c++")
    include_dirs = []
    for d in cxx_dirs + c_dirs:
        if d not in include_dirs:
            include_dirs.append(d)

    gcc_lib = "lib/gcc/%s/%s" % (_TARGET, gcc_version)
    rctx.template(
        "BUILD.bazel",
        rctx.attr._build_tpl,
        substitutions = {
            "%{config_bzl}": str(rctx.attr._config_bzl),
            "%{toolchain_version}": pin_version,
            "%{gcc_version_line}": first_line.replace("\"", "'"),
            "%{include_dirs}": "\n".join(["        \"%s\"," % d for d in include_dirs]),
            "%{gcc_lib}": gcc_lib,
            "%{framework_dir}": fw_dir,
        },
        executable = False,
    )
    rctx.file("REPO.bazel", "")

esp_toolchain = repository_rule(
    implementation = _esp_toolchain_impl,
    attrs = {
        "pins": attr.label(
            default = Label("//:tools/pio-pins.yaml"),
            allow_single_file = True,
            doc = "Pin-Datei (flaches YAML) mit toolchain, gcc_version, gcc_build.",
        ),
        "_build_tpl": attr.label(default = Label("//tools/toolchain:toolchain_repo.BUILD.tpl")),
        "_config_bzl": attr.label(default = Label("//tools/toolchain:cc_toolchain_config.bzl")),
    },
    doc = "Stellt den gepinnten Xtensa-gcc aus ESP_TOOLCHAIN_DIR als Bazel-Repo bereit.",
)
