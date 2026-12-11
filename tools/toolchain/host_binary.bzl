"""PC-Programme im selben Build wie die Firmware: Plattform-Uebergang auf //platforms:x86.

Standard-Konfiguration des Repos ist esp32 (.bazelrc: build --config=esp32). Ein
PC-Programm (Simulator, Tests) braucht die Plattform x86 und damit die Host-Toolchain
(@host_gcc, MSYS2-GCC). Die Regel host_binary schaltet fuer ihr Attribut "binary" per
Transition auf //platforms:x86 um; so baut ".\\bz.ps1 build //..." Firmware und
PC-Programme in einem Lauf, und "bz run" startet das Programm.

    host_binary(name = "hello", binary = ":hello_bin")
    -> bazel-bin/<paket>/hello.exe (Kopie bzw. Verweis auf hello_bin.exe aus der
       x86-Konfiguration), ausfuehrbar mit:  bz run //<paket>:hello

Bequemer ueber das Makro host_cc_binary(name, ...): legt cc_binary "<name>_bin" an (nur
fuer Windows x86_64, unter esp32 als inkompatibel uebersprungen) und host_binary "<name>".

Eigene Regel statt eines Regelsatzes aus dem Bazel Central Registry (z. B. aspect_bazel_lib
platform_transition_binary): keine neue bazel_dep, vendor/ bleibt unveraendert.
"""

load("@rules_cc//cc:defs.bzl", "cc_binary")

_X86_PLATFORM = str(Label("//platforms:x86"))

# Fuer cc_binary-Ziele, die nur auf dem PC bauen (unter esp32: inkompatibel, bei //...
# still uebersprungen).
HOST_ONLY = [
    "@platforms//cpu:x86_64",
    "@platforms//os:windows",
]

def _x86_transition_impl(_settings, _attr):
    return {"//command_line_option:platforms": [_X86_PLATFORM]}

_x86_transition = transition(
    implementation = _x86_transition_impl,
    inputs = [],
    outputs = ["//command_line_option:platforms"],
)

def _host_binary_impl(ctx):
    target = ctx.attr.binary[0]
    info = target[DefaultInfo]
    src = info.files_to_run.executable
    if src == None:
        fail("host_binary %s: %s ist nicht ausfuehrbar" % (ctx.label, ctx.attr.binary[0].label))
    out = ctx.actions.declare_file(ctx.label.name + ".exe")
    ctx.actions.symlink(output = out, target_file = src, is_executable = True)
    runfiles = ctx.runfiles(files = [out]).merge(info.default_runfiles)
    return [DefaultInfo(
        executable = out,
        files = depset([out]),
        runfiles = runfiles,
    )]

host_binary = rule(
    implementation = _host_binary_impl,
    attrs = {
        "binary": attr.label(
            mandatory = True,
            executable = True,
            cfg = _x86_transition,
            doc = "Ausfuehrbares Ziel (cc_binary), gebaut fuer //platforms:x86.",
        ),
    },
    executable = True,
    doc = "Baut 'binary' fuer //platforms:x86 (PC) und stellt es als <name>.exe bereit.",
)

def host_cc_binary(name, visibility = None, tags = None, **kwargs):
    """cc_binary fuer den PC (<name>_bin) plus host_binary <name> mit Plattform-Uebergang.

    Args:
      name: Name des host_binary (Ausgabe <name>.exe, bz run //<paket>:<name>).
      visibility: Sichtbarkeit beider Ziele.
      tags: Tags beider Ziele.
      **kwargs: weitere Attribute des cc_binary (srcs, deps, copts, ...).
    """
    cc_binary(
        name = name + "_bin",
        target_compatible_with = HOST_ONLY,
        visibility = visibility,
        tags = tags,
        **kwargs
    )
    host_binary(
        name = name,
        binary = ":" + name + "_bin",
        visibility = visibility,
        tags = tags,
    )
