"""Regeln fuer das vorkompilierte ESP-IDF-SDK in libs/pIO-IDF.

Benutzt von libs/pIO-IDF/BUILD.bazel. Die SDK-Daten (Include-Reihenfolge, Link-Flags,
-l-Liste) stehen dort; hier steht nur die Mechanik.

idf_headers
    Liefert Header als CcInfo mit Include-Pfaden, die als -I auf der Befehlszeile
    landen (Toolchain-Feature include_paths), in der Reihenfolge des Attributs
    include_dirs. Grund: cc_library(includes = ...) erzeugt -isystem (Warnungen in
    Headern unterdrueckt, andere Suchreihenfolge), die PlatformIO-Referenz uebergibt
    die Pfade aber als -I. Bazel haengt keine bazel-out-Varianten der Pfade an (die
    Header sind Quelldateien).
    Benutzt fuer die SDK-Header (libs/pIO-IDF:idf_headers) und, verallgemeinert, fuer
    die Header des Arduino-Cores (libs/arduino_esp32:core_headers):
      deps     CcInfo, deren -I VOR die eigenen include_dirs kommen (Reihenfolge der
               Referenz: erst die 194 SDK-Pfade, dann cores/esp32, variants/...).
               Bazel setzt die Include-Pfade einer Regel sonst VOR die ihrer
               Abhaengigkeiten; hier steht die Reihenfolge fest im eigenen Kontext.
               Weitere Felder der deps (Header, Defines, Link-Kontext) werden
               zusammengefuehrt.
      defines  -D-Werte in dieser Reihenfolge, woertlich (keine Shell-Zerlegung wie
               bei cc_library.defines), gelten auch fuer alle Abhaengigen.

idf_link
    Liefert die IDF-weiten Link-Flags als CcInfo (user_link_flags eines einzigen
    linker_input, Reihenfolge und Dubletten bleiben erhalten) und deklariert alle
    Archive und Linker-Skripte als Link-Eingaben (additional_inputs). Reihenfolge der
    Flags (wie tools/ref-pio/flags/link.txt):
        -Wl,--wrap=...  -Wl,--undefined=...  -T <skript> ...  -u <symbol> ...
        -L<lib-ordner> ...  -Wl,--start-group -l<name> ... -Wl,--end-group
    Zusaetzlich IdfLinkInfo mit denselben Teilen einzeln, damit T7 die Link-Zeile
    selbst zusammensetzen kann (z. B. das Core-Archiv in die Gruppe stellen).

Beide Regeln pruefen in der Analyse, dass die SDK-Kopie zu den Listen passt (jeder
Include-Ordner enthaelt Header, jedes -T-Skript liegt in einem -L-Ordner, jedes -l
loest auf ein Archiv in einem -L-Ordner oder eine benannte Toolchain-Bibliothek auf).
Fehlt die Kopie (frischer Klon ohne setup.ps1), endet die Analyse mit einem Hinweis
auf setup.ps1.
"""

load("@rules_cc//cc/common:cc_common.bzl", "cc_common")
load("@rules_cc//cc/common:cc_info.bzl", "CcInfo")

IdfLinkInfo = provider(
    doc = "IDF-weite Link-Flags, einzeln (Reihenfolge wie in der PlatformIO-Referenz).",
    fields = {
        "head_flags": "Liste: --wrap, --undefined, -T <skript>, -u <symbol> (in dieser Reihenfolge).",
        "search_flags": "Liste: -L<ordner> (exec-root-relativ), Reihenfolge der Referenz.",
        "lib_flags": "Liste: -l<name>, woertlich mit Dubletten (ohne Gruppenklammern).",
        "group_flags": "Liste: -Wl,--start-group + lib_flags + -Wl,--end-group.",
        "inputs": "depset: alle Archive und Linker-Skripte des SDK.",
    },
)

_SETUP_HINT = "SDK-Kopie fehlt oder ist unvollstaendig: setup.ps1 ausfuehren (prueft und ergaenzt libs/pIO-IDF)."

def _pkg_dir(ctx, rel = ""):
    """Exec-root-relativer Pfad eines Ordners im Paket der Regel."""
    parts = [p for p in [ctx.label.workspace_root, ctx.label.package, rel] if p]
    return "/".join(parts)

def _parent_dirs(files):
    """Menge (dict) aller Ordner, die eine der Dateien enthalten (rekursiv nach oben)."""
    dirs = {}
    for f in files:
        d = f.dirname
        for _ in range(64):
            if not d or d in dirs:
                break
            dirs[d] = True
            idx = d.rfind("/")
            d = d[:idx] if idx > 0 else ""
    return dirs

def _idf_headers_impl(ctx):
    dirs = [_pkg_dir(ctx, d) for d in ctx.attr.include_dirs]
    seen = {}
    for d in dirs:
        if d in seen:
            fail("include_dirs: doppelter Eintrag %s" % d)
        seen[d] = True
    have = _parent_dirs(ctx.files.hdrs)
    empty = [d for d in dirs if d not in have]
    if empty:
        fail("%s Include-Ordner ohne deklarierte Header (%d): %s" % (
            ctx.attr.missing_hint or _SETUP_HINT,
            len(empty),
            ", ".join(empty[:5]),
        ))

    # -I der deps zuerst (in ihrer Reihenfolge, ohne Dubletten), dann die eigenen.
    dep_infos = [d[CcInfo] for d in ctx.attr.deps]
    ordered = []
    for info in dep_infos:
        for d in info.compilation_context.includes.to_list():
            if d not in seen and d not in ordered:
                ordered.append(d)
    compilation_context = cc_common.create_compilation_context(
        headers = depset(ctx.files.hdrs),
        includes = depset(ordered + dirs),
        defines = depset(ctx.attr.defines),
    )

    # Zusammenfuehren mit den deps: die Include-Liste der deps ist ein Praefix der
    # eigenen, die Reihenfolge bleibt also bei jeder Zusammenfuehrung gleich.
    return [
        cc_common.merge_cc_infos(
            direct_cc_infos = [CcInfo(compilation_context = compilation_context)],
            cc_infos = dep_infos,
        ),
        DefaultInfo(files = depset()),
    ]

idf_headers = rule(
    implementation = _idf_headers_impl,
    doc = "Header mit -I-Pfaden (nach denen der deps) in fester Reihenfolge, optional mit Defines.",
    attrs = {
        "defines": attr.string_list(
            doc = "-D-Werte, woertlich und in dieser Reihenfolge; gelten auch fuer Abhaengige.",
        ),
        "deps": attr.label_list(
            providers = [CcInfo],
            doc = "CcInfo, deren -I vor den eigenen include_dirs stehen; wird zusammengefuehrt.",
        ),
        "hdrs": attr.label_list(
            allow_files = True,
            doc = "Alle Header (fuer Bazels Eingaben und die Pruefung der .d-Dateien).",
        ),
        "include_dirs": attr.string_list(
            mandatory = True,
            doc = "Include-Ordner relativ zum Paket, in Befehlszeilen-Reihenfolge.",
        ),
        "missing_hint": attr.string(
            doc = "Hinweis, wenn ein Include-Ordner keine Header hat (Standard: setup.ps1/SDK).",
        ),
    },
    provides = [CcInfo],
)

def _idf_link_impl(ctx):
    lib_dirs = [_pkg_dir(ctx, d) for d in ctx.attr.lib_dirs]

    # Archive nach Ordner, um jedes -l wie der Linker aufzuloesen (erster -L-Ordner gewinnt).
    archives = {}
    for f in ctx.files.archives:
        if not (f.basename.startswith("lib") and f.basename.endswith(".a")):
            fail("archives: kein lib<name>.a: %s" % f.path)
        archives[f.dirname + "/" + f.basename] = f
    missing = []
    for name in ctx.attr.libs:
        found = False
        for d in lib_dirs:
            if (d + "/lib" + name + ".a") in archives:
                found = True
                break
        if not found and name not in ctx.attr.toolchain_libs:
            missing.append(name)
    if missing:
        fail("%s -l ohne Archiv in %s: %s" % (_SETUP_HINT, ", ".join(lib_dirs), ", ".join(sorted({m: True for m in missing}.keys()))))

    scripts = {f.dirname + "/" + f.basename: f for f in ctx.files.linker_scripts}
    for s in ctx.attr.scripts:
        if not [d for d in lib_dirs if (d + "/" + s) in scripts]:
            fail("%s Linker-Skript %s liegt in keinem -L-Ordner (%s)" % (_SETUP_HINT, s, ", ".join(lib_dirs)))

    head = (["-Wl,--wrap=" + s for s in ctx.attr.wrap] +
            ["-Wl,--undefined=" + s for s in ctx.attr.undefined])
    for s in ctx.attr.scripts:
        head.extend(["-T", s])
    for s in ctx.attr.undefined_symbols:
        head.extend(["-u", s])
    search = ["-L" + d for d in lib_dirs]
    libs = ["-l" + name for name in ctx.attr.libs]
    group = ["-Wl,--start-group"] + libs + ["-Wl,--end-group"]

    inputs = depset(ctx.files.archives + ctx.files.linker_scripts)
    linker_input = cc_common.create_linker_input(
        owner = ctx.label,
        user_link_flags = head + search + group,
        additional_inputs = inputs,
    )
    own = CcInfo(linking_context = cc_common.create_linking_context(
        linker_inputs = depset([linker_input]),
    ))
    return [
        cc_common.merge_cc_infos(
            direct_cc_infos = [own],
            cc_infos = [d[CcInfo] for d in ctx.attr.deps],
        ),
        IdfLinkInfo(
            head_flags = head,
            search_flags = search,
            lib_flags = libs,
            group_flags = group,
            inputs = inputs,
        ),
        DefaultInfo(files = depset()),
    ]

idf_link = rule(
    implementation = _idf_link_impl,
    doc = "IDF-weite Link-Flags (wrap, undefined, -T, -u, -L, Gruppe mit -l) plus Archive/Skripte als Eingaben.",
    attrs = {
        "archives": attr.label_list(allow_files = [".a"], doc = "Alle SDK-Archive (lib/, ld/, dio_qspi/)."),
        "deps": attr.label_list(providers = [CcInfo], doc = "Weitere CcInfo (z. B. idf_headers), werden zusammengefuehrt."),
        "lib_dirs": attr.string_list(mandatory = True, doc = "-L-Ordner relativ zum Paket, Reihenfolge der Referenz."),
        "libs": attr.string_list(mandatory = True, doc = "-l-Namen woertlich in Referenz-Reihenfolge, mit Dubletten."),
        "linker_scripts": attr.label_list(allow_files = [".ld"], doc = "Alle Linker-Skripte (Eingaben)."),
        "scripts": attr.string_list(mandatory = True, doc = "-T-Skripte (Dateiname, gesucht in den -L-Ordnern), Reihenfolge der Referenz."),
        "toolchain_libs": attr.string_list(doc = "-l-Namen, die aus der Toolchain kommen (nicht im SDK)."),
        "undefined": attr.string_list(doc = "Symbole fuer -Wl,--undefined=."),
        "undefined_symbols": attr.string_list(doc = "Symbole fuer -u (Referenz-Reihenfolge)."),
        "wrap": attr.string_list(doc = "Symbole fuer -Wl,--wrap=."),
    },
    provides = [CcInfo, IdfLinkInfo],
)
