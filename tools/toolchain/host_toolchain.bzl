"""Repo-Regel host_toolchain: MSYS2-GCC (PC-Compiler) als Bazel-Repo.

Ablauf (laeuft bei jedem Fetch, also beim ersten Build, der ein PC-Programm braucht,
und nach jeder Aenderung einer beobachteten Eingabe):

1. Umgebung des Compilers aus HOST_CC_DIR lesen (z. B. <MSYS2>\\ucrt64; gesetzt von
   bz.ps1/start_env.ps1 aus .env.local.ps1, ermittelt von setup.ps1).
   repository_ctx.getenv meldet die Variable als Eingabe an: ein anderer Wert laesst
   die Regel neu laufen. HOST_CC_BIN ist immer HOST_CC_DIR\\bin.
2. Mindestversion und Maschine aus tools/host-pins.yaml (flaches YAML) pruefen:
   "g++ -dumpmachine" = gcc_machine, Hauptversion aus "g++ --version" >= gcc_min_major.
   Jede Abweichung bricht laut ab (fail).
3. Eingebaute Include-Ordner ueber "g++ -E -v" bzw. "gcc -E -v" ermitteln (absolut,
   ".." aufgeloest; nicht hart kodiert).
4. Repo erzeugen: BUILD.bazel (Vorlage host_toolchain_repo.BUILD.tpl) mit der
   Toolchain-Konfiguration (//tools/toolchain:host_cc_toolchain_config.bzl) und dem
   cc_toolchain, dazu toolchain_stamp.txt.

Anders als esp_toolchain verlinkt diese Regel die Compiler-Ordner NICHT ins Repo:
MSYS2-GCC leitet sein Sysroot aus dem Namen des Elternordners ab (bin/../../ucrt64),
ueber Junctions im Repo zeigte es ins Leere; ausserdem liegen in <MSYS2>\\ucrt64 je nach
installierten Paketen zehntausende Dateien. Die Konfiguration nutzt darum absolute
Pfade (nur im erzeugten BUILD.bazel unter _build, nicht in eingecheckten Dateien).

Neubau nach einem Compiler-Update (pacman): Die Regel beobachtet g++.exe, gcc.exe,
cc1plus.exe, cc1.exe, as.exe, ld.exe und include/_mingw_mac.h (repository_ctx.watch
bzw. read mit watch). Aendert sich eine davon, laeuft die Regel neu und schreibt
toolchain_stamp.txt (Versionszeilen von GCC, binutils und den MinGW-Headern). Der
Stempel ist Eingabe jeder Compile- und Link-Aktion, die Aktionen laufen dann neu.
"""

_PINS_KEY_MIN_MAJOR = "gcc_min_major"
_PINS_KEY_MACHINE = "gcc_machine"

def _fail(msg):
    fail("\n[host_toolchain] FEHLER: " + msg + "\n")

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

def _first_line(text):
    return text.replace("\r\n", "\n").split("\n")[0].strip()

def _run(rctx, env, args, what):
    res = rctx.execute(args, environment = env)
    if res.return_code != 0:
        _fail("%s fehlgeschlagen (Exit %d):\n%s\n%s" % (what, res.return_code, res.stdout, res.stderr))
    return res

def _parse_major(version_line):
    """Hauptversion aus der ersten Zeile von 'g++ --version' (letztes Wort, z. B. 16.2.0)."""
    words = version_line.split(" ")
    last = words[-1] if words else ""
    major = last.partition(".")[0]
    if major == "" or not major.isdigit():
        return None, last
    return int(major), last

def _builtin_include_dirs(rctx, env, driver, lang):
    """Liest die Suchliste '#include <...>' aus 'gcc -E -v' (absolut, normalisiert)."""
    empty = "_probe_empty." + ("cpp" if lang == "c++" else "c")
    rctx.file(empty, "")
    res = rctx.execute([driver, "-E", "-x", lang, "-v", str(rctx.path(empty))], environment = env)
    rctx.delete(empty)
    if res.return_code != 0:
        _fail("'%s -E -x %s -v' fehlgeschlagen (Exit %d):\n%s" % (driver, lang, res.return_code, res.stderr))
    dirs = []
    inside = False
    for line in res.stderr.replace("\r\n", "\n").split("\n"):
        if line.startswith("#include <...> search starts here:"):
            inside = True
            continue
        if line.startswith("End of search list."):
            break
        if inside and line.startswith(" "):
            dirs.append(_norm_path(line.strip()))
    if not dirs:
        _fail("'%s -E -x %s -v' lieferte keine Include-Ordner:\n%s" % (driver, lang, res.stderr))
    return dirs

def _mingw_headers_version(rctx, cc_dir):
    """Version der MinGW-w64-Header aus include/_mingw_mac.h (beobachtet)."""
    path = rctx.path(cc_dir + "/include/_mingw_mac.h")
    if not path.exists:
        return "unbekannt (include/_mingw_mac.h fehlt)"
    text = rctx.read(path, watch = "yes")
    values = {}
    for line in text.replace("\r\n", "\n").split("\n"):
        words = [w for w in line.strip().split(" ") if w != ""]
        if len(words) == 3 and words[0] == "#define" and words[1] in [
            "__MINGW64_VERSION_MAJOR",
            "__MINGW64_VERSION_MINOR",
            "__MINGW64_VERSION_BUGFIX",
        ]:
            values[words[1]] = words[2]
    return "%s.%s.%s" % (
        values.get("__MINGW64_VERSION_MAJOR", "?"),
        values.get("__MINGW64_VERSION_MINOR", "?"),
        values.get("__MINGW64_VERSION_BUGFIX", "?"),
    )

def _host_toolchain_impl(rctx):
    cc_dir = rctx.getenv("HOST_CC_DIR")
    if cc_dir == None or cc_dir.strip() == "":
        _fail("HOST_CC_DIR ist nicht gesetzt. Bazel nur ueber 'bz' aufrufen " +
              "(bz.ps1 laedt .env.local.ps1); fehlt der Eintrag, setup.ps1 erneut ausfuehren " +
              "(findet MSYS2, sonst -Msys2Root <MSYS2-Ordner> angeben).")
    cc_dir = _norm_path(cc_dir.strip()).rstrip("/")
    if "\"" in cc_dir:
        _fail("HOST_CC_DIR enthaelt ein unzulaessiges Zeichen (\"): %s" % cc_dir)
    cc_path = rctx.path(cc_dir)
    if not cc_path.exists or not cc_path.is_dir:
        _fail("HOST_CC_DIR zeigt auf keinen Ordner: %s. setup.ps1 erneut ausfuehren." % cc_dir)
    bin_dir = cc_dir + "/bin"

    # Pins (Label-Attribut: Bazel beobachtet die Datei, eine Aenderung fuehrt zum Neu-Fetch).
    pins_origin = str(rctx.attr.pins)
    pins = _parse_flat_yaml(rctx.read(rctx.attr.pins), pins_origin)
    min_major_text = _require(pins, _PINS_KEY_MIN_MAJOR, pins_origin)
    if not min_major_text.isdigit():
        _fail("%s: %s ist keine Ganzzahl: '%s'" % (pins_origin, _PINS_KEY_MIN_MAJOR, min_major_text))
    min_major = int(min_major_text)
    machine_pin = _require(pins, _PINS_KEY_MACHINE, pins_origin)

    tools = {}
    for name in ["gcc", "g++", "ar", "as", "ld", "nm", "objcopy", "objdump", "strip", "cpp"]:
        p = rctx.path(bin_dir + "/" + name + ".exe")
        if not p.exists:
            _fail("%s.exe fehlt in %s (GCC bzw. binutils der Umgebung nicht installiert). " % (name, bin_dir) +
                  "In MSYS2: pacman -S mingw-w64-ucrt-x86_64-gcc")
        tools[name] = bin_dir + "/" + name + ".exe"

    # cc1plus/cc1 (in lib/gcc/...) laden DLLs aus bin: in den PATH der Aufrufe.
    env = {"PATH": bin_dir.replace("/", "\\")}

    res = _run(rctx, env, [tools["g++"], "-dumpmachine"], "g++ -dumpmachine")
    machine = _first_line(res.stdout)
    if machine != machine_pin:
        _fail("g++ -dumpmachine liefert '%s', erwartet '%s' (%s). HOST_CC_DIR pruefen, setup.ps1 erneut ausfuehren." %
              (machine, machine_pin, pins_origin))
    res = _run(rctx, env, [tools["g++"], "--version"], "g++ --version")
    gcc_line = _first_line(res.stdout)
    major, version = _parse_major(gcc_line)
    if major == None:
        _fail("Version nicht auswertbar: '%s'" % gcc_line)
    if major < min_major:
        _fail("GCC %s ist zu alt, Mindestversion %d (%s in %s). In MSYS2: pacman -Syu" %
              (version, min_major, _PINS_KEY_MIN_MAJOR, pins_origin))
    res = _run(rctx, env, [tools["ld"], "--version"], "ld --version")
    ld_line = _first_line(res.stdout)

    # Compiler-Dateien beobachten (Neu-Fetch nach einem Update, s. Kopf).
    res = _run(rctx, env, [tools["g++"], "-print-prog-name=cc1plus"], "g++ -print-prog-name=cc1plus")
    cc1plus = _norm_path(_first_line(res.stdout))
    res = _run(rctx, env, [tools["gcc"], "-print-prog-name=cc1"], "gcc -print-prog-name=cc1")
    cc1 = _norm_path(_first_line(res.stdout))
    for p in [tools["g++"], tools["gcc"], tools["as"], tools["ld"], cc1plus, cc1]:
        if not rctx.path(p).exists:
            _fail("Compiler-Datei fehlt: %s" % p)
        rctx.watch(p)
    headers_version = _mingw_headers_version(rctx, cc_dir)

    cxx_dirs = _builtin_include_dirs(rctx, env, tools["g++"], "c++")
    c_dirs = _builtin_include_dirs(rctx, env, tools["gcc"], "c")
    include_dirs = []
    for d in cxx_dirs + c_dirs:
        if d not in include_dirs:
            include_dirs.append(d)

    rctx.file("toolchain_stamp.txt", "\n".join([
        "# Erzeugt von //tools/toolchain:host_toolchain.bzl. Eingabe jeder Compile- und",
        "# Link-Aktion: aendert sich der Compiler, aendert sich diese Datei.",
        "HOST_CC_DIR: " + cc_dir,
        "g++ --version: " + gcc_line,
        "ld --version: " + ld_line,
        "MinGW-w64-Header: " + headers_version,
        "",
    ]))

    rctx.template(
        "BUILD.bazel",
        rctx.attr._build_tpl,
        substitutions = {
            "%{config_bzl}": str(rctx.attr._config_bzl),
            "%{gcc_version_line}": gcc_line.replace("\n", " "),
            "%{ld_version_line}": ld_line.replace("\n", " "),
            "%{headers_version}": headers_version,
            "%{cc_dir}": repr(cc_dir),
            "%{bin_dir_windows}": repr(bin_dir.replace("/", "\\")),
            "%{include_dirs}": "\n".join(["        %s," % repr(d) for d in include_dirs]),
        },
        executable = False,
    )
    rctx.file("REPO.bazel", "")

host_toolchain = repository_rule(
    implementation = _host_toolchain_impl,
    attrs = {
        "pins": attr.label(
            default = Label("//:tools/host-pins.yaml"),
            allow_single_file = True,
            doc = "Pin-Datei (flaches YAML) mit gcc_min_major und gcc_machine.",
        ),
        "_build_tpl": attr.label(default = Label("//tools/toolchain:host_toolchain_repo.BUILD.tpl")),
        "_config_bzl": attr.label(default = Label("//tools/toolchain:host_cc_toolchain_config.bzl")),
    },
    doc = "Stellt den MSYS2-GCC aus HOST_CC_DIR als Bazel-Repo bereit (PC-Programme).",
)
