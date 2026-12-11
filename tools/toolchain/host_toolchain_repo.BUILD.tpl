# Erzeugt von //tools/toolchain:host_toolchain.bzl - nicht von Hand aendern.
# Vorlage: tools/toolchain/host_toolchain_repo.BUILD.tpl
#
# PC-Compiler: MSYS2-GCC aus HOST_CC_DIR, geprueft gegen tools/host-pins.yaml:
#   g++ --version: %{gcc_version_line}
#   ld --version:  %{ld_version_line}
#   MinGW-w64-Header: %{headers_version}
# Werkzeuge und Include-Ordner mit absoluten Pfaden (keine Junctions, s. host_toolchain.bzl).
# toolchain_stamp.txt ist Eingabe jeder Aktion: neuer Compiler -> neue Aktionen.

load("@rules_cc//cc:defs.bzl", "cc_toolchain")
load("%{config_bzl}", "host_cc_toolchain_config")

package(default_visibility = ["//visibility:public"])

filegroup(
    name = "stamp",
    srcs = ["toolchain_stamp.txt"],
)

filegroup(name = "empty")

host_cc_toolchain_config(
    name = "config",
    # Ermittelt per "g++ -E -x c++ -v" und "gcc -E -x c -v", absolut.
    builtin_include_directories = [
%{include_dirs}
    ],
    # HOST_CC_DIR mit "/" (Werkzeugpfade) und HOST_CC_BIN mit "\" (PATH der Aktionen).
    cc_dir = %{cc_dir},
    path_env = %{bin_dir_windows},
)

cc_toolchain(
    name = "cc_toolchain",
    all_files = ":stamp",
    ar_files = ":stamp",
    as_files = ":stamp",
    compiler_files = ":stamp",
    dwp_files = ":empty",
    linker_files = ":stamp",
    objcopy_files = ":stamp",
    strip_files = ":stamp",
    supports_param_files = True,
    toolchain_config = ":config",
)
