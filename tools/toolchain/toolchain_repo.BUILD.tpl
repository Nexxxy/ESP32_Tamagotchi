# Erzeugt von //tools/toolchain:esp_toolchain.bzl - nicht von Hand aendern.
# Vorlage: tools/toolchain/toolchain_repo.BUILD.tpl
#
# Xtensa-gcc aus PlatformIO (ESP_TOOLCHAIN_DIR), geprueft gegen tools/pio-pins.yaml:
#   Paket-Version: %{toolchain_version}
#   gcc --version: %{gcc_version_line}
# bin, lib, libexec und xtensa-esp32-elf sind Junctions auf ESP_TOOLCHAIN_DIR.
# Werkzeugpfade in der Konfiguration sind relativ zu diesem Paket (Repo-Wurzel).

load("@rules_cc//cc:defs.bzl", "cc_toolchain")
load("%{config_bzl}", "xtensa_cc_toolchain_config")

package(default_visibility = ["//visibility:public"])

# Treiber, Hilfsprogramme und DLLs (gcc ruft cc1/cc1plus aus libexec und as aus
# xtensa-esp32-elf/bin auf).
filegroup(
    name = "driver_files",
    srcs = glob([
        "bin/**",
        "libexec/**",
        "xtensa-esp32-elf/bin/**",
    ]),
)

# Header der Toolchain (C-Bibliothek newlib, libstdc++, gcc-eigene Header).
filegroup(
    name = "header_files",
    srcs = glob([
        "%{gcc_lib}/include/**",
        "%{gcc_lib}/include-fixed/**",
        "xtensa-esp32-elf/include/**",
        "xtensa-esp32-elf/sys-include/**",
    ]),
)

# Bibliotheken und Startdateien fuer den Link (libgcc, libc, libstdc++, crt*).
filegroup(
    name = "library_files",
    srcs = glob([
        "lib/**",
        "xtensa-esp32-elf/lib/**",
    ]),
)

filegroup(
    name = "compiler_files",
    srcs = [
        ":driver_files",
        ":header_files",
    ],
)

filegroup(
    name = "linker_files",
    srcs = [
        ":driver_files",
        ":library_files",
    ],
)

filegroup(
    name = "all_files",
    srcs = [
        ":driver_files",
        ":header_files",
        ":library_files",
    ],
)

filegroup(name = "empty")

xtensa_cc_toolchain_config(
    name = "config",
    # Ermittelt per "xtensa-esp32-elf-gcc -E -x c/c++ -v", relativ zu diesem Paket.
    builtin_include_directories = [
%{include_dirs}
    ],
    # ESP_FRAMEWORK_DIR mit "/" (Ziel der -fmacro-prefix-map-Abbildung, E16).
    framework_dir = "%{framework_dir}",
)

cc_toolchain(
    name = "cc_toolchain",
    all_files = ":all_files",
    ar_files = ":driver_files",
    as_files = ":compiler_files",
    compiler_files = ":compiler_files",
    dwp_files = ":empty",
    linker_files = ":linker_files",
    objcopy_files = ":driver_files",
    strip_files = ":driver_files",
    supports_param_files = True,
    toolchain_config = ":config",
)
