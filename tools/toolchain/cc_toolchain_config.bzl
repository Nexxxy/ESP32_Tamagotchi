"""cc_toolchain_config fuer den Xtensa-gcc 8.4.0 (esp-2021r2-patch5) aus PlatformIO.

Benutzt von dem BUILD.bazel, das esp_toolchain.bzl im Toolchain-Repo erzeugt; die
Werkzeugpfade sind relativ zu diesem Repo (bin/... sind Junctions auf
ESP_TOOLCHAIN_DIR).

Grundsaetze:
- "no_legacy_features": Bazel fuegt keine eigenen Standard-Features hinzu (z. B.
  -frandom-seed, -fPIC, -gsplit-dwarf, Reproduzierbarkeits-Defines). Jedes Flag auf
  der Kommandozeile kommt aus einem Feature in dieser Datei.
- Die Reihenfolge der Features in _features() ist die Reihenfolge auf der
  Kommandozeile.
- Compile-Flags exakt wie im PlatformIO-Referenzbuild (tools/ref-pio/flags/
  compile_core_c.txt, compile_core_cpp.txt), in derselben Reihenfolge, immer
  gesetzt: -c fastbuild/dbg/opt aendert nichts (keine dbg/opt/fastbuild-Features).
- Nicht hier: Defines (-D) und Include-Pfade (-I); die kommen von den Bibliotheken.
  -DPLATFORMIO wird nie gesetzt (E17). Keine Datums-Redaktion (__DATE__/__TIME__).
- __FILE__ wie PlatformIO (E16): Bazel uebergibt Quellen und -I-Pfade relativ zum
  Execroot (libs/arduino_esp32/cores/esp32/Esp.cpp), PlatformIO absolut im Framework
  (C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32/cores/esp32/
  Esp.cpp). Das Feature esp32_macro_prefix_map bildet die Repo-Ordner der Libs
  (_FRAMEWORK_PREFIX_MAP) per -fmacro-prefix-map auf <framework_dir>/... ab, fuer
  jede Compile-Aktion (auch Abhaengige wie src/main.cpp, die SDK-Header einbinden).
  Eigene Quellen (src/, h/) passen auf keinen Praefix und bleiben relativ. DWARF
  bleibt unveraendert (dafuer waere -ffile-prefix-map noetig; nicht gesetzt).
  framework_dir kommt aus ESP_FRAMEWORK_DIR (esp_toolchain.bzl), steht also nicht in
  eingecheckten Dateien.
- Ergebnis der Befehlszeile (C, ohne copts/Defines/Includes):
    xtensa-esp32-elf-gcc -o <obj> -c <Referenz-Flags> -MD -MF <d>
        -fmacro-prefix-map=<repo-ordner>/=<framework>/<ordner>/ (4x) <src>
  Abweichungen zur Referenz: -MD -MF <d> statt -MMD (Bazel braucht die .d-Datei an
  festem Ort und auch die System-Header darin; ohne Wirkung auf das Objekt) und die
  zusaetzlichen -fmacro-prefix-map (nur __FILE__, s. oben).
"""

load("@rules_cc//cc:action_names.bzl", "ACTION_NAMES")
load(
    "@rules_cc//cc:cc_toolchain_config_lib.bzl",
    "action_config",
    "feature",
    "flag_group",
    "flag_set",
    "tool",
    "tool_path",
    "variable_with_value",
)
load("@rules_cc//cc:defs.bzl", "CcToolchainConfigInfo")
load("@rules_cc//cc/common:cc_common.bzl", "cc_common")

_TARGET = "xtensa-esp32-elf"

def _bin(name):
    return "bin/%s-%s.exe" % (_TARGET, name)

# Compiler und Werkzeuge (relativ zum Paket des cc_toolchain = Wurzel des Toolchain-Repos).
_GCC = _bin("gcc")
_GXX = _bin("g++")
_GCC_AR = _bin("gcc-ar")

# --- Flags aus dem PlatformIO-Referenzbuild (Reihenfolge wie dort) ----------------

# Gemeinsamer Anfang (C und C++).
_COMMON_HEAD = ["-Wno-frame-address"]

# Sprachspezifisch, folgt direkt auf _COMMON_HEAD.
_CXX_LANG = ["-std=gnu++11", "-fexceptions", "-fno-rtti"]
_C_LANG = ["-std=gnu99", "-Wno-old-style-declaration"]

# Gemeinsamer Rest (C und C++).
_COMMON_TAIL = [
    "-Os",
    "-mlongcalls",
    "-ffunction-sections",
    "-fdata-sections",
    "-Wno-error=unused-function",
    "-Wno-error=unused-variable",
    "-Wno-error=deprecated-declarations",
    "-Wno-unused-parameter",
    "-Wno-sign-compare",
    "-ggdb",
    "-freorder-blocks",
    "-Wwrite-strings",
    "-fstack-protector",
    "-fstrict-volatile-bitfields",
    "-Wno-error=unused-but-set-variable",
    "-fno-jump-tables",
    "-fno-tree-switch-conversion",
]

C_COMPILE_FLAGS = _COMMON_HEAD + _C_LANG + _COMMON_TAIL
CXX_COMPILE_FLAGS = _COMMON_HEAD + _CXX_LANG + _COMMON_TAIL

# __FILE__-Abbildung (E16): Ordner im Repo (relativ zum Execroot, wie Bazel sie dem
# Compiler gibt) -> Ordner relativ zum PlatformIO-Framework (framework_dir).
# Abgedeckt sind alle Ordner, aus denen Quellen oder Header mit __FILE__ ins Objekt
# gelangen koennen: Core und Variante (libs/arduino_esp32) sowie die SDK-Header
# (libs/pIO-IDF, z. B. hal/gpio_ll.h ueber assert()). Die Praefixe ueberschneiden
# sich nicht; jeder endet auf "/", damit nur ganze Ordnernamen passen.
_FRAMEWORK_PREFIX_MAP = [
    ("libs/arduino_esp32/cores/esp32/", "cores/esp32/"),
    ("libs/arduino_esp32/variants/nodemcu-32s/", "variants/nodemcu-32s/"),
    ("libs/pIO-IDF/include/", "tools/sdk/esp32/include/"),
    ("libs/pIO-IDF/dio_qspi/include/", "tools/sdk/esp32/dio_qspi/include/"),
]

def macro_prefix_map_flags(framework_dir):
    """-fmacro-prefix-map-Flags fuer _FRAMEWORK_PREFIX_MAP mit dem Framework-Pfad (mit "/")."""
    return [
        "-fmacro-prefix-map=%s=%s/%s" % (repo_dir, framework_dir, fw_dir)
        for repo_dir, fw_dir in _FRAMEWORK_PREFIX_MAP
    ]

# Gemeinsame Link-Flags der Referenz (tools/ref-pio/flags/link.txt) ohne -Wl,--cref
# und -Wl,-Map. Projektspezifisches (-T, --wrap, -u, Libs/Gruppen) kommt mit SDK und
# Firmware (T5/T7) ueber linkopts.
LINK_FLAGS = [
    "-mlongcalls",
    "-Wno-frame-address",
    "-Wl,--gc-sections",
    "-fno-rtti",
    "-fno-lto",
]

# Archiv: wie die Referenz gcc-ar mit "rc", dazu "s" statt des getrennten gcc-ranlib
# (Bazel kennt nur einen Aufruf pro Archiv). Dieses ar arbeitet ohne Option
# deterministisch ("D" ist laut --help Standard).
ARCHIVER_FLAGS = ["rcs"]

# --- Aktionsgruppen ----------------------------------------------------------------

_C_COMPILE = [ACTION_NAMES.c_compile]
_CXX_COMPILE = [ACTION_NAMES.cpp_compile]
_ASM = [ACTION_NAMES.assemble, ACTION_NAMES.preprocess_assemble]
_ALL_COMPILE = _C_COMPILE + _CXX_COMPILE + _ASM
_PREPROCESSING = _C_COMPILE + _CXX_COMPILE + [ACTION_NAMES.preprocess_assemble]
_LINK_EXE = [ACTION_NAMES.cpp_link_executable]
_ARCHIVE = [ACTION_NAMES.cpp_link_static_library]

def _action_configs():
    def ac(action, path):
        return action_config(action_name = action, enabled = True, tools = [tool(path = path)])

    return [
        ac(ACTION_NAMES.c_compile, _GCC),
        ac(ACTION_NAMES.cpp_compile, _GXX),
        ac(ACTION_NAMES.assemble, _GCC),
        ac(ACTION_NAMES.preprocess_assemble, _GCC),
        ac(ACTION_NAMES.cpp_link_executable, _GXX),
        ac(ACTION_NAMES.cpp_link_static_library, _GCC_AR),
        action_config(
            action_name = ACTION_NAMES.strip,
            enabled = True,
            tools = [tool(path = _bin("strip"))],
            flag_sets = [flag_set(flag_groups = [
                flag_group(flags = ["-S", "-p", "-o", "%{output_file}"]),
                flag_group(flags = ["%{stripopts}"], iterate_over = "stripopts"),
                flag_group(flags = ["%{input_file}"]),
            ])],
        ),
    ]

def _features(prefix_map_flags):
    # Reihenfolge = Reihenfolge auf der Kommandozeile.
    return [
        feature(name = "no_legacy_features"),
        # Param-Dateien (@datei) mit gcc-Quoting schreiben.
        feature(name = "gcc_quoting_for_param_files", enabled = True),

        # Compile: -o <obj> -c  (wie die Referenz: "-o ... -c" vor den Flags).
        feature(
            name = "compiler_output_flags",
            enabled = True,
            flag_sets = [flag_set(actions = _ALL_COMPILE, flag_groups = [
                flag_group(flags = ["-S"], expand_if_available = "output_assembly_file"),
                flag_group(flags = ["-E"], expand_if_available = "output_preprocess_file"),
                flag_group(flags = ["-o", "%{output_file}"], expand_if_available = "output_file"),
                flag_group(
                    expand_if_not_available = "output_assembly_file",
                    flag_groups = [flag_group(
                        flags = ["-c"],
                        expand_if_not_available = "output_preprocess_file",
                    )],
                ),
            ])],
        ),

        # Referenz-Flags, getrennt nach Sprache.
        feature(
            name = "esp32_compile_flags",
            enabled = True,
            flag_sets = [
                flag_set(actions = _C_COMPILE, flag_groups = [flag_group(flags = C_COMPILE_FLAGS)]),
                flag_set(actions = _CXX_COMPILE, flag_groups = [flag_group(flags = CXX_COMPILE_FLAGS)]),
            ],
        ),

        # Abhaengigkeitsdatei fuer Bazels Header-Pruefung (Referenz: -MMD).
        feature(
            name = "dependency_file",
            enabled = True,
            flag_sets = [flag_set(actions = _PREPROCESSING, flag_groups = [flag_group(
                flags = ["-MD", "-MF", "%{dependency_file}"],
                expand_if_available = "dependency_file",
            )])],
        ),

        # __FILE__ der Libs wie PlatformIO (E16), hinter den Referenz-Flags und -MD -MF.
        feature(
            name = "esp32_macro_prefix_map",
            enabled = True,
            flag_sets = [flag_set(actions = _PREPROCESSING, flag_groups = [flag_group(
                flags = prefix_map_flags,
            )])],
        ),

        # copts, --copt, --conlyopt, --cxxopt (nach den Referenz-Flags: spaetere gewinnen).
        feature(
            name = "user_compile_flags",
            enabled = True,
            flag_sets = [flag_set(actions = _ALL_COMPILE, flag_groups = [flag_group(
                flags = ["%{user_compile_flags}"],
                iterate_over = "user_compile_flags",
                expand_if_available = "user_compile_flags",
            )])],
        ),

        # defines/local_defines der Bibliotheken.
        feature(
            name = "preprocessor_defines",
            enabled = True,
            flag_sets = [flag_set(actions = _PREPROCESSING, flag_groups = [flag_group(
                flags = ["-D%{preprocessor_defines}"],
                iterate_over = "preprocessor_defines",
            )])],
        ),

        # Include-Pfade der Bibliotheken.
        feature(
            name = "include_paths",
            enabled = True,
            flag_sets = [flag_set(actions = _PREPROCESSING, flag_groups = [
                flag_group(flags = ["-iquote", "%{quote_include_paths}"], iterate_over = "quote_include_paths"),
                flag_group(flags = ["-I%{include_paths}"], iterate_over = "include_paths"),
                flag_group(flags = ["-isystem", "%{system_include_paths}"], iterate_over = "system_include_paths"),
            ])],
        ),
        feature(
            name = "external_include_paths",
            flag_sets = [flag_set(actions = _PREPROCESSING, flag_groups = [flag_group(
                flags = ["-isystem", "%{external_include_paths}"],
                iterate_over = "external_include_paths",
                expand_if_available = "external_include_paths",
            )])],
        ),

        # Quelldatei zuletzt (wie die Referenz).
        feature(
            name = "compiler_input_flags",
            enabled = True,
            flag_sets = [flag_set(actions = _ALL_COMPILE, flag_groups = [flag_group(
                flags = ["%{source_file}"],
                expand_if_available = "source_file",
            )])],
        ),

        # Link: -o <elf> <Basis-Flags> <linkopts> -L... <Objekte/Archive> [@param]
        feature(
            name = "output_execpath_flags",
            enabled = True,
            flag_sets = [flag_set(actions = _LINK_EXE, flag_groups = [flag_group(
                flags = ["-o", "%{output_execpath}"],
                expand_if_available = "output_execpath",
            )])],
        ),
        feature(
            name = "esp32_link_flags",
            enabled = True,
            flag_sets = [flag_set(actions = _LINK_EXE, flag_groups = [flag_group(flags = LINK_FLAGS)])],
        ),
        feature(
            name = "user_link_flags",
            enabled = True,
            flag_sets = [flag_set(actions = _LINK_EXE, flag_groups = [flag_group(
                flags = ["%{user_link_flags}"],
                iterate_over = "user_link_flags",
                expand_if_available = "user_link_flags",
            )])],
        ),
        feature(
            name = "library_search_directories",
            enabled = True,
            flag_sets = [flag_set(actions = _LINK_EXE, flag_groups = [flag_group(
                flags = ["-L%{library_search_directories}"],
                iterate_over = "library_search_directories",
                expand_if_available = "library_search_directories",
            )])],
        ),
        feature(
            name = "libraries_to_link",
            enabled = True,
            flag_sets = [flag_set(actions = _LINK_EXE, flag_groups = [flag_group(
                iterate_over = "libraries_to_link",
                expand_if_available = "libraries_to_link",
                flag_groups = _libraries_to_link_groups(),
            )])],
        ),
        feature(
            name = "linker_param_file",
            enabled = True,
            flag_sets = [flag_set(actions = _LINK_EXE + _ARCHIVE, flag_groups = [flag_group(
                flags = ["@%{linker_param_file}"],
                expand_if_available = "linker_param_file",
            )])],
        ),

        # Archiv: gcc-ar rcs <archiv> <objekte...>
        feature(
            name = "archiver_flags",
            enabled = True,
            flag_sets = [flag_set(actions = _ARCHIVE, flag_groups = [
                flag_group(
                    flags = ARCHIVER_FLAGS + ["%{output_execpath}"],
                    expand_if_available = "output_execpath",
                ),
                flag_group(
                    iterate_over = "libraries_to_link",
                    expand_if_available = "libraries_to_link",
                    flag_groups = [
                        flag_group(
                            flags = ["%{libraries_to_link.name}"],
                            expand_if_equal = variable_with_value(name = "libraries_to_link.type", value = "object_file"),
                        ),
                        flag_group(
                            flags = ["%{libraries_to_link.object_files}"],
                            iterate_over = "libraries_to_link.object_files",
                            expand_if_equal = variable_with_value(name = "libraries_to_link.type", value = "object_file_group"),
                        ),
                    ],
                ),
            ])],
        ),
    ]

def _libraries_to_link_groups():
    def of_type(t, flags, iterate_over = None):
        return flag_group(
            flags = flags,
            iterate_over = iterate_over,
            expand_if_equal = variable_with_value(name = "libraries_to_link.type", value = t),
        )

    return [
        flag_group(
            flags = ["-Wl,--whole-archive"],
            expand_if_true = "libraries_to_link.is_whole_archive",
            expand_if_equal = variable_with_value(name = "libraries_to_link.type", value = "static_library"),
        ),
        of_type("object_file_group", ["%{libraries_to_link.object_files}"], "libraries_to_link.object_files"),
        of_type("object_file", ["%{libraries_to_link.name}"]),
        of_type("interface_library", ["%{libraries_to_link.name}"]),
        of_type("static_library", ["%{libraries_to_link.name}"]),
        of_type("dynamic_library", ["-l%{libraries_to_link.name}"]),
        of_type("versioned_dynamic_library", ["-l:%{libraries_to_link.name}"]),
        flag_group(
            flags = ["-Wl,--no-whole-archive"],
            expand_if_true = "libraries_to_link.is_whole_archive",
            expand_if_equal = variable_with_value(name = "libraries_to_link.type", value = "static_library"),
        ),
    ]

def _impl(ctx):
    tool_paths = [
        tool_path(name = "gcc", path = _GCC),
        tool_path(name = "cpp", path = _bin("cpp")),
        tool_path(name = "ar", path = _GCC_AR),
        tool_path(name = "ld", path = _bin("ld")),
        tool_path(name = "nm", path = _bin("nm")),
        tool_path(name = "objcopy", path = _bin("objcopy")),
        tool_path(name = "objdump", path = _bin("objdump")),
        tool_path(name = "strip", path = _bin("strip")),
    ]
    return cc_common.create_cc_toolchain_config_info(
        ctx = ctx,
        toolchain_identifier = "xtensa_esp32_gcc",
        compiler = "gcc",
        target_cpu = "xtensa",
        target_libc = "newlib",
        target_system_name = _TARGET,
        abi_version = "unknown",
        abi_libc_version = "unknown",
        cxx_builtin_include_directories = ctx.attr.builtin_include_directories,
        features = _features(macro_prefix_map_flags(ctx.attr.framework_dir)),
        action_configs = _action_configs(),
        tool_paths = tool_paths,
    )

xtensa_cc_toolchain_config = rule(
    implementation = _impl,
    attrs = {
        "builtin_include_directories": attr.string_list(
            mandatory = True,
            doc = "Eingebaute Include-Ordner des gcc, relativ zum Toolchain-Repo.",
        ),
        "framework_dir": attr.string(
            mandatory = True,
            doc = "PlatformIO-Framework-Ordner mit '/' (ESP_FRAMEWORK_DIR), Ziel von -fmacro-prefix-map.",
        ),
    },
    provides = [CcToolchainConfigInfo],
)
