"""cc_toolchain_config fuer den PC-Compiler (MSYS2-GCC, x86_64-w64-mingw32).

Benutzt von dem BUILD.bazel, das host_toolchain.bzl im Repo @host_gcc erzeugt. Die
Werkzeugpfade sind absolut (cc_dir = HOST_CC_DIR mit "/"), s. host_toolchain.bzl.

Grundsaetze:
- "no_legacy_features": Bazel fuegt keine eigenen Standard-Features hinzu; jedes Flag
  kommt aus einem Feature in dieser Datei. Reihenfolge der Features = Reihenfolge auf
  der Kommandozeile.
- PATH der Aktionen = HOST_CC_BIN (Feature host_path_env): cc1plus.exe/cc1.exe liegen in
  lib/gcc/... und laden DLLs (libgmp, libisl, libmpc, zlib, ...) aus HOST_CC_BIN. Ohne
  diesen PATH bricht der Compiler ohne Meldung ab. Die Sitzung muss dafuer nichts tun.
- Gleiche Zahlen auf PC und ESP32 (docs: plan_sim): -ffp-contract=off, kein
  -ffast-math. C++ mit -std=gnu++17 (wie der eigene Firmware-Code), C mit -std=gnu17.
- -O2 in jedem Modus ausser dbg (dbg: -O0 -g3), damit der Simulator auch im
  Standardmodus (fastbuild) schnell rechnet. opt setzt zusaetzlich -DNDEBUG.
- Linken statisch (-static -static-libgcc -static-libstdc++): die Programme laufen ohne
  MSYS2 im PATH. Ausfuehrbare Dateien enden auf .exe (artifact_name_pattern).
- Kein "targets_windows": das Feature schaltet DLL-/DEF-Datei-Logik von rules_cc ein,
  die fuer statisch gelinkte Programme nicht gebraucht wird. Keine dynamischen
  Bibliotheken (kein supports_dynamic_linker): cc_library erzeugt nur .a.
"""

load("@rules_cc//cc:action_names.bzl", "ACTION_NAMES")
load(
    "@rules_cc//cc:cc_toolchain_config_lib.bzl",
    "action_config",
    "artifact_name_pattern",
    "env_entry",
    "env_set",
    "feature",
    "flag_group",
    "flag_set",
    "tool",
    "tool_path",
    "variable_with_value",
)
load("@rules_cc//cc:defs.bzl", "CcToolchainConfigInfo")
load("@rules_cc//cc/common:cc_common.bzl", "cc_common")

_TARGET = "x86_64-w64-mingw32"

# --- Flags ---------------------------------------------------------------------------

_COMMON_COMPILE = [
    "-O2",
    "-ffp-contract=off",
    "-Wall",
    "-Wextra",
]
CXX_COMPILE_FLAGS = ["-std=gnu++17"] + _COMMON_COMPILE
C_COMPILE_FLAGS = ["-std=gnu17"] + _COMMON_COMPILE

DBG_COMPILE_FLAGS = ["-O0", "-g3"]
OPT_COMPILE_FLAGS = ["-DNDEBUG"]

LINK_FLAGS = [
    "-static",
    "-static-libgcc",
    "-static-libstdc++",
]
DBG_LINK_FLAGS = ["-g3"]

# Archiv: ar rcsD (D = deterministisch: Zeitstempel/UID 0).
ARCHIVER_FLAGS = ["rcsD"]

# --- Aktionsgruppen ------------------------------------------------------------------

_C_COMPILE = [ACTION_NAMES.c_compile]
_CXX_COMPILE = [ACTION_NAMES.cpp_compile]
_ASM = [ACTION_NAMES.assemble, ACTION_NAMES.preprocess_assemble]
_ALL_COMPILE = _C_COMPILE + _CXX_COMPILE + _ASM
_PREPROCESSING = _C_COMPILE + _CXX_COMPILE + [ACTION_NAMES.preprocess_assemble]
_LINK_EXE = [ACTION_NAMES.cpp_link_executable]
_ARCHIVE = [ACTION_NAMES.cpp_link_static_library]
_STRIP = [ACTION_NAMES.strip]
_ALL_ACTIONS = _ALL_COMPILE + _LINK_EXE + _ARCHIVE + _STRIP

def _action_configs(tools):
    def ac(action, path):
        return action_config(action_name = action, enabled = True, tools = [tool(path = path)])

    return [
        ac(ACTION_NAMES.c_compile, tools["gcc"]),
        ac(ACTION_NAMES.cpp_compile, tools["g++"]),
        ac(ACTION_NAMES.assemble, tools["gcc"]),
        ac(ACTION_NAMES.preprocess_assemble, tools["gcc"]),
        ac(ACTION_NAMES.cpp_link_executable, tools["g++"]),
        ac(ACTION_NAMES.cpp_link_static_library, tools["ar"]),
        action_config(
            action_name = ACTION_NAMES.strip,
            enabled = True,
            tools = [tool(path = tools["strip"])],
            flag_sets = [flag_set(flag_groups = [
                flag_group(flags = ["-S", "-p", "-o", "%{output_file}"]),
                flag_group(flags = ["%{stripopts}"], iterate_over = "stripopts"),
                flag_group(flags = ["%{input_file}"]),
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

def _features(path_env):
    # Reihenfolge = Reihenfolge auf der Kommandozeile.
    return [
        feature(name = "no_legacy_features"),
        # Param-Dateien (@datei) mit gcc-Quoting schreiben.
        feature(name = "gcc_quoting_for_param_files", enabled = True),

        # PATH der Aktionen: HOST_CC_BIN (DLLs von cc1plus/cc1, as, ld).
        feature(
            name = "host_path_env",
            enabled = True,
            env_sets = [env_set(
                actions = _ALL_ACTIONS,
                env_entries = [env_entry(key = "PATH", value = path_env)],
            )],
        ),

        # Compile: -o <obj> -c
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

        # Grund-Flags, getrennt nach Sprache.
        feature(
            name = "host_compile_flags",
            enabled = True,
            flag_sets = [
                flag_set(actions = _C_COMPILE, flag_groups = [flag_group(flags = C_COMPILE_FLAGS)]),
                flag_set(actions = _CXX_COMPILE, flag_groups = [flag_group(flags = CXX_COMPILE_FLAGS)]),
            ],
        ),

        # Kompiliermodi (Bazel schaltet das Feature zu -c dbg/opt/fastbuild selbst ein),
        # hinter den Grund-Flags: spaetere gewinnen, z. B. -O0 nach -O2.
        feature(
            name = "dbg",
            flag_sets = [
                flag_set(actions = _ALL_COMPILE, flag_groups = [flag_group(flags = DBG_COMPILE_FLAGS)]),
                flag_set(actions = _LINK_EXE, flag_groups = [flag_group(flags = DBG_LINK_FLAGS)]),
            ],
        ),
        feature(
            name = "opt",
            flag_sets = [flag_set(actions = _PREPROCESSING, flag_groups = [flag_group(flags = OPT_COMPILE_FLAGS)])],
        ),
        feature(name = "fastbuild"),

        # Abhaengigkeitsdatei fuer Bazels Header-Pruefung.
        feature(
            name = "dependency_file",
            enabled = True,
            flag_sets = [flag_set(actions = _PREPROCESSING, flag_groups = [flag_group(
                flags = ["-MD", "-MF", "%{dependency_file}"],
                expand_if_available = "dependency_file",
            )])],
        ),

        # copts, --copt, --conlyopt, --cxxopt (nach den Grund-Flags: spaetere gewinnen).
        feature(
            name = "user_compile_flags",
            enabled = True,
            flag_sets = [flag_set(actions = _ALL_COMPILE, flag_groups = [flag_group(
                flags = ["%{user_compile_flags}"],
                iterate_over = "user_compile_flags",
                expand_if_available = "user_compile_flags",
            )])],
        ),
        feature(
            name = "preprocessor_defines",
            enabled = True,
            flag_sets = [flag_set(actions = _PREPROCESSING, flag_groups = [flag_group(
                flags = ["-D%{preprocessor_defines}"],
                iterate_over = "preprocessor_defines",
            )])],
        ),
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
        feature(
            name = "compiler_input_flags",
            enabled = True,
            flag_sets = [flag_set(actions = _ALL_COMPILE, flag_groups = [flag_group(
                flags = ["%{source_file}"],
                expand_if_available = "source_file",
            )])],
        ),

        # Link: -o <exe> <statisch> <linkopts> -L... <Objekte/Archive> [@param]
        feature(
            name = "output_execpath_flags",
            enabled = True,
            flag_sets = [flag_set(actions = _LINK_EXE, flag_groups = [flag_group(
                flags = ["-o", "%{output_execpath}"],
                expand_if_available = "output_execpath",
            )])],
        ),
        feature(
            name = "host_link_flags",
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

        # Archiv: ar rcsD <archiv> <objekte...>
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

def _impl(ctx):
    cc_dir = ctx.attr.cc_dir
    tools = {n: "%s/bin/%s.exe" % (cc_dir, n) for n in [
        "gcc",
        "g++",
        "cpp",
        "ar",
        "ld",
        "nm",
        "objcopy",
        "objdump",
        "strip",
    ]}
    tool_paths = [
        tool_path(name = "gcc", path = tools["gcc"]),
        tool_path(name = "cpp", path = tools["cpp"]),
        tool_path(name = "ar", path = tools["ar"]),
        tool_path(name = "ld", path = tools["ld"]),
        tool_path(name = "nm", path = tools["nm"]),
        tool_path(name = "objcopy", path = tools["objcopy"]),
        tool_path(name = "objdump", path = tools["objdump"]),
        tool_path(name = "strip", path = tools["strip"]),
    ]
    return cc_common.create_cc_toolchain_config_info(
        ctx = ctx,
        toolchain_identifier = "host_mingw_gcc",
        compiler = "mingw-gcc",
        target_cpu = "x86_64",
        target_libc = "mingw",
        target_system_name = _TARGET,
        abi_version = "unknown",
        abi_libc_version = "unknown",
        cxx_builtin_include_directories = ctx.attr.builtin_include_directories,
        features = _features(ctx.attr.path_env),
        action_configs = _action_configs(tools),
        tool_paths = tool_paths,
        artifact_name_patterns = [
            artifact_name_pattern(category_name = "executable", prefix = "", extension = ".exe"),
        ],
    )

host_cc_toolchain_config = rule(
    implementation = _impl,
    attrs = {
        "builtin_include_directories": attr.string_list(
            mandatory = True,
            doc = "Eingebaute Include-Ordner des GCC (absolut, mit '/').",
        ),
        "cc_dir": attr.string(
            mandatory = True,
            doc = "HOST_CC_DIR mit '/' (z. B. C:/msys64/ucrt64); Werkzeuge in <cc_dir>/bin.",
        ),
        "path_env": attr.string(
            mandatory = True,
            doc = "PATH der Compile-/Link-Aktionen (HOST_CC_BIN mit '\\\\').",
        ),
    },
    provides = [CcToolchainConfigInfo],
)
