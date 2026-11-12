"""Link-Regel fuer die ESP32-Firmware (ELF + Map), Link-Zeile wie PlatformIO.

esp32_link
    Linkt die Objekte der eigenen cc_library-Ziele (deps) mit dem Arduino-Core und dem
    vorkompilierten SDK zu <name>.elf und schreibt die Link-Map <name>.map. Statt
    cc_binary, weil cc_binary die user_link_flags (die SDK-Gruppe) VOR die Objekte und
    Archive stellt und das Core-Archiv ausserhalb der Gruppe liesse (E26).

    Die Regel baut die Befehlszeile selbst, in der Reihenfolge der Referenz
    (tools/ref-pio/flags/link.txt, link_breakdown.txt):

        g++ -o <name>.elf -mlongcalls -Wno-frame-address -Wl,--cref -Wl,--gc-sections
            -fno-rtti -fno-lto                                  (1) Toolchain + --cref
            -Wl,--wrap=... -Wl,--undefined=... -T <skript> ...  (2) IdfLinkInfo.head_flags
            -u <idf-1> -u <deps...> -u <idf-2> ...              (3) -u-Liste, s. unten
            -Wl,-Map=<name>.map                                 (4)
            <objekte der deps>                                  (5) z. B. src/_objs/app/main.o
            -L<sdk>/lib -L<sdk>/ld -L<sdk>/dio_qspi             (6) IdfLinkInfo.search_flags
            -Wl,--start-group <archive> -l... -Wl,--end-group   (7) Core-Archiv + lib_flags

    (1) Treiber (g++) und Basis-Flags kommen aus der cc_toolchain (Aktion
        c++-link-executable: Feature output_execpath_flags und esp32_link_flags); ohne
        weitere Link-Variablen liefert sie genau "-o <elf>" plus die Basis-Flags, nichts
        steht doppelt. -Wl,--cref setzt die Regel direkt vor -Wl,--gc-sections (Position
        der Referenz); fehlt -Wl,--gc-sections in der Toolchain, bricht die Analyse ab.
    (3) Die -u der Abhaengigen (Arduino-Core: linkopts -Wl,-u,_Z5setupv -Wl,-u,_Z4loopv)
        werden als "-u <symbol>" HINTER das erste -u des SDK gestellt
        (ld_include_hli_vectors_bt), also an Stelle 2/3 der -u-Liste wie in der Referenz.
        Andere linkopts als -u werden abgewiesen (Analyse-Fehler), damit nichts still an
        einer falschen Stelle landet.
    (5) Objekte statt Archiv: Von den DIREKTEN deps (eigene cc_library, z. B. //src:app)
        nimmt die Regel LibraryToLink.objects (die .o der Compile-Aktionen), wie PlatformIO
        src/main.cpp.o direkt auf die Zeile stellt. Hat ein direktes dep keine Objekte
        (z. B. cc_import), geht sein Archiv in die Gruppe.
    (7) Alle statischen Archive der uebrigen (transitiven) deps, in der Reihenfolge von
        CcInfo.linking_context.linker_inputs (Abhaengige vor Abhaengigkeiten), z. B.
        libFrameworkArduino.a, dann die 433 -l des SDK woertlich (mit Dubletten).

    Eingesammelt wird ueber CcInfo (Objekte, Archive, linkopts, additional_inputs) und
    den Provider IdfLinkInfo des SDK-Ziels (Attribut sdk, Standard //libs/pIO-IDF:sdk).
    Den linker_input des SDK (Owner = sdk) ueberspringt die Regel, seine Flags kommen
    einzeln aus IdfLinkInfo; fehlt er in den deps, bricht die Analyse ab.

    Eingaben der Aktion: Objekte, Archive, alle SDK-Archive und Linker-Skripte
    (IdfLinkInfo.inputs), additional_inputs der deps, Dateien der cc_toolchain.
    Param-Datei (@datei, Format shell) nur, falls Bazel die Zeile fuer zu lang haelt
    (use_always = False); im Normalfall steht alles auf der Befehlszeile wie bei PlatformIO.

    Ausgaben: <name>.elf und <name>.map (DefaultInfo), dazu EspFirmwareInfo fuer die
    Image-Regeln (T8).
"""

load("@rules_cc//cc:action_names.bzl", "ACTION_NAMES")
load("@rules_cc//cc:find_cc_toolchain.bzl", "find_cpp_toolchain", "use_cc_toolchain")
load("@rules_cc//cc/common:cc_common.bzl", "cc_common")
load("@rules_cc//cc/common:cc_info.bzl", "CcInfo")
load("//tools/idf:idf.bzl", "IdfLinkInfo")

EspFirmwareInfo = provider(
    doc = "Ergebnis von esp32_link (Eingabe fuer die Image-Regeln).",
    fields = {
        "elf": "File: gelinktes ELF.",
        "map": "File: Link-Map (-Wl,-Map, mit --cref).",
    },
)

_CREF = "-Wl,--cref"
_GC_SECTIONS = "-Wl,--gc-sections"
_WL_U = "-Wl,-u,"

def _undefined_symbols(flags, owner):
    """Symbole aus linkopts der Form -Wl,-u,<sym> oder -u <sym>; alles andere ist ein Fehler."""
    syms = []
    expect_symbol = False
    for f in flags:
        if expect_symbol:
            syms.append(f)
            expect_symbol = False
        elif f == "-u":
            expect_symbol = True
        elif f.startswith(_WL_U) and "," not in f[len(_WL_U):]:
            syms.append(f[len(_WL_U):])
        else:
            fail("esp32_link: linkopt %r von %s wird nicht unterstuetzt (nur -Wl,-u,<symbol> bzw. -u <symbol>)." % (f, owner))
    if expect_symbol:
        fail("esp32_link: -u ohne Symbol in den linkopts von %s." % owner)
    return syms

def _insert_undefined(head_flags, symbols):
    """Fuegt "-u <sym>" hinter das erste "-u <x>"-Paar der SDK-Flags ein (Referenz: Stelle 2/3)."""
    if not symbols:
        return list(head_flags)
    extra = []
    for s in symbols:
        extra.extend(["-u", s])
    for i in range(len(head_flags) - 1):
        if head_flags[i] == "-u":
            return head_flags[:i + 2] + extra + head_flags[i + 2:]
    fail("esp32_link: IdfLinkInfo.head_flags enthaelt kein -u; Position der -u der deps unklar.")

def _base_flags(cc_toolchain, feature_configuration, elf):
    """-o <elf> plus Basis-Flags der Toolchain, mit -Wl,--cref vor -Wl,--gc-sections."""
    variables = cc_common.create_link_variables(
        cc_toolchain = cc_toolchain,
        feature_configuration = feature_configuration,
        output_file = elf.path,
        is_using_linker = True,
    )
    base = cc_common.get_memory_inefficient_command_line(
        feature_configuration = feature_configuration,
        action_name = ACTION_NAMES.cpp_link_executable,
        variables = variables,
    )
    if _CREF in base:
        fail("esp32_link: %s steht schon in den Link-Flags der Toolchain." % _CREF)
    if _GC_SECTIONS not in base:
        fail("esp32_link: %s fehlt in den Link-Flags der Toolchain (Position fuer %s)." % (_GC_SECTIONS, _CREF))
    i = base.index(_GC_SECTIONS)
    env = cc_common.get_environment_variables(
        feature_configuration = feature_configuration,
        action_name = ACTION_NAMES.cpp_link_executable,
        variables = variables,
    )
    return base[:i] + [_CREF] + base[i:], env

def _esp32_link_impl(ctx):
    cc_toolchain = find_cpp_toolchain(ctx)
    feature_configuration = cc_common.configure_features(
        ctx = ctx,
        cc_toolchain = cc_toolchain,
        requested_features = ctx.features,
        unsupported_features = ctx.disabled_features,
    )
    idf = ctx.attr.sdk[IdfLinkInfo]
    sdk_label = ctx.attr.sdk.label
    direct = {d.label: True for d in ctx.attr.deps}

    elf = ctx.actions.declare_file(ctx.label.name + ".elf")
    link_map = ctx.actions.declare_file(ctx.label.name + ".map")

    objects = []
    archives = []
    undefined = []
    extra_inputs = []
    found_sdk = False
    cc_info = cc_common.merge_cc_infos(cc_infos = [d[CcInfo] for d in ctx.attr.deps])
    for li in cc_info.linking_context.linker_inputs.to_list():
        if li.owner == sdk_label:
            found_sdk = True
            continue
        # additional_inputs ist je nach rules_cc-Version Liste oder depset.
        if type(li.additional_inputs) == "depset":
            extra_inputs.append(li.additional_inputs)
        else:
            extra_inputs.append(depset(li.additional_inputs))
        undefined.extend(_undefined_symbols(li.user_link_flags, li.owner))
        for lib in li.libraries:
            objs = lib.objects or lib.pic_objects
            archive = lib.static_library or lib.pic_static_library
            if li.owner in direct and objs:
                objects.extend(objs)
            elif archive:
                archives.append(archive)
            else:
                fail("esp32_link: %s liefert weder Objekte noch ein statisches Archiv." % li.owner)
    if not found_sdk:
        fail("esp32_link: %s ist keine (transitive) Abhaengigkeit der deps; der Core haengt normalerweise daran." % sdk_label)
    if not objects:
        fail("esp32_link: die deps liefern keine Objekte (eigene cc_library mit srcs erwartet).")

    base, env = _base_flags(cc_toolchain, feature_configuration, elf)

    args = ctx.actions.args()
    args.add_all(base)
    args.add_all(_insert_undefined(idf.head_flags, undefined))
    args.add("-Wl,-Map=" + link_map.path)
    args.add_all(objects)
    args.add_all(idf.search_flags)
    args.add("-Wl,--start-group")
    args.add_all(archives)
    args.add_all(idf.lib_flags)
    args.add("-Wl,--end-group")
    args.use_param_file("@%s", use_always = False)
    args.set_param_file_format("shell")

    ctx.actions.run(
        executable = cc_common.get_tool_for_action(
            feature_configuration = feature_configuration,
            action_name = ACTION_NAMES.cpp_link_executable,
        ),
        arguments = [args],
        inputs = depset(
            objects + archives,
            transitive = [idf.inputs, cc_toolchain.all_files] + extra_inputs,
        ),
        outputs = [elf, link_map],
        env = env,
        mnemonic = "Esp32Link",
        progress_message = "Linke ESP32-Firmware %{output}",
    )

    return [
        DefaultInfo(files = depset([elf, link_map])),
        EspFirmwareInfo(elf = elf, map = link_map),
    ]

esp32_link = rule(
    implementation = _esp32_link_impl,
    doc = "Linkt eigene Objekte + Arduino-Core + SDK zu <name>.elf/<name>.map, Link-Zeile wie PlatformIO.",
    attrs = {
        "deps": attr.label_list(
            providers = [CcInfo],
            mandatory = True,
            doc = "Eigene cc_library-Ziele: ihre Objekte stehen direkt auf der Zeile, ihre transitiven Archive in der Gruppe.",
        ),
        "sdk": attr.label(
            default = "//libs/pIO-IDF:sdk",
            providers = [IdfLinkInfo],
            doc = "SDK-Ziel mit IdfLinkInfo (-T, --wrap, -u, -L, -l).",
        ),
    },
    toolchains = use_cc_toolchain(),
    fragments = ["cpp"],
    provides = [EspFirmwareInfo],
)
