"""Regel sim_schema_gen: erzeugt aus dem Parameter-Schema (params.json) eine Datei.

    sim_schema_gen(name = "balance_gen", part = "balance", out = "balance_gen.h")

part (siehe gen_schema.py):
    balance  C++-Header der Balancing-Struktur (tama::Balance, defaultBalance())
    sim      C++-Header nur fuer den PC (SimParams, SimConfig, Parameter-Tabelle)
    json     JSON fuer die Regler im HTML

Python laeuft direkt als Programm der Aktion (ctx.actions.run, kein Bash): das
PlatformIO-Python aus @esp_tools (EspToolsInfo.python, ESP_PYTHON), wie bei den
Image-Regeln (//tools/esp:image.bzl). Der Generator braucht nur die Standardbibliothek.
"""

load("//tools/esp:image.bzl", "EspToolsInfo")

def _sim_schema_gen_impl(ctx):
    tools = ctx.attr._tools[EspToolsInfo]
    out = ctx.actions.declare_file(ctx.attr.out)
    args = ctx.actions.args()
    args.add("-B")  # kein __pycache__ neben dem Generator
    args.add(ctx.file._generator)
    args.add("--schema", ctx.file.schema)
    args.add("--part", ctx.attr.part)
    args.add("--out", out)
    if ctx.attr.balance_include:
        args.add("--balance-include", ctx.attr.balance_include)
    ctx.actions.run(
        executable = tools.python,
        arguments = [args],
        inputs = [ctx.file._generator, ctx.file.schema],
        outputs = [out],
        mnemonic = "SimSchemaGen",
        progress_message = "Parameter-Schema -> %{output}",
    )
    return [DefaultInfo(files = depset([out]))]

sim_schema_gen = rule(
    implementation = _sim_schema_gen_impl,
    doc = "Erzeugt aus tools/sim/schema/params.json einen C++-Header bzw. die Regler-JSON.",
    attrs = {
        "out": attr.string(mandatory = True, doc = "Name der Ausgabedatei im Paket."),
        "part": attr.string(
            mandatory = True,
            values = ["balance", "sim", "json"],
            doc = "Was erzeugt wird (siehe gen_schema.py).",
        ),
        "schema": attr.label(
            default = "//tools/sim/schema:params.json",
            allow_single_file = [".json"],
            doc = "Parameter-Schema.",
        ),
        "balance_include": attr.string(
            doc = "Nur part = sim: Include-Pfad des Balance-Headers (Standard des Generators).",
        ),
        "_generator": attr.label(
            default = "//tools/sim/schema:gen_schema.py",
            allow_single_file = [".py"],
        ),
        "_tools": attr.label(
            default = "@esp_tools//:tools",
            providers = [EspToolsInfo],
        ),
    },
)
