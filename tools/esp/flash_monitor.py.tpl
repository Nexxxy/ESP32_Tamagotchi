# -*- coding: ascii -*-
"""Erzeugt von //tools/esp:flash.bzl aus tools/esp/flash_monitor.py.tpl - nicht von Hand aendern.

Startskript fuer "bz run" eines Flash- oder Monitor-Ziels (esp32_flash, esp32_monitor).
Gestartet vom .cmd-Starter daneben mit dem PlatformIO-Python:  "<python>" "<dieses Skript>" %*
Nur Standardbibliothek. Alle Angaben des Ziels stehen in CONFIG (von der Regel eingesetzt).

Ablauf:
  1. Argumente pruefen (--port, --baud, --dry-run, --help; alles andere ist ein Fehler).
  2. Port bestimmen: --port, sonst Umgebungsvariable ESP_PORT, sonst Abbruch (kein Raten).
  3. Dateien finden (s. unten) und pruefen, ob sie existieren.
  4. Kommandozeile ausgeben; mit --dry-run hier Ende (kein Kindprozess, kein Port).
  5. Sonst das Werkzeug als Kindprozess starten und dessen Exit-Code zurueckgeben.

Pfadaufloesung: CONFIG enthaelt die Pfade relativ zum Execroot (File.path). Das Skript
liegt selbst unter <execroot>/<script_path>; der Execroot ergibt sich, indem man vom
echten Ort des Skripts (os.path.realpath, loest auch die Junction bazel-bin auf) so viele
Ebenen hochgeht, wie script_path Teile hat (Gegenprobe: <execroot>/<script_path> muss
wieder dieses Skript sein). Dateien externer Repos (external/<repo>/...) liegen im
Output-Base unter external/ (<execroot> = <output_base>/execroot/<workspace>); ersatzweise
unter <execroot>/external/. Runfiles werden nicht benutzt (unter Windows ohne
--windows_enable_symlinks gibt es nur das Manifest).
"""

import argparse
import importlib.util
import json
import os
import re
import subprocess
import sys

CONFIG = json.loads(%{config})

MODE = CONFIG["mode"]
TAG = "[%s] " % MODE
PORT_RE = re.compile(r"^COM[1-9][0-9]*$", re.IGNORECASE)
EXIT_USAGE = 2
EXIT_ENV = 1


def say(msg):
    sys.stdout.write(TAG + msg + "\n")
    sys.stdout.flush()


def help_text():
    label = CONFIG["label"]
    lines = [
        "Aufruf (PowerShell, das -- quoten):",
        "  bz run %s '--' [--port COMn] [--baud N] [--dry-run]" % label,
        "  bz run %s '--' --help" % label,
        "",
    ]
    if MODE == "flash":
        lines += [
            "Flasht bootloader.bin, partitions.bin, boot_app0.bin und firmware.bin mit",
            "esptool write_flash (Aufruf wie PlatformIO \"pio run -t upload\").",
        ]
    else:
        lines += [
            "Serieller Monitor (pyserial miniterm aus dem PlatformIO-Python).",
            "Beenden mit Strg+]  (Menue: Strg+T, Hilfe im Menue: Strg+T Strg+H).",
        ]
    lines += [
        "",
        "Optionen:",
        "  --port COMn  serieller Port, z. B. COM3. Ohne --port gilt die Umgebungs-",
        "               variable ESP_PORT (setup.ps1 schreibt sie in .env.local.ps1,",
        "               wenn genau ein CH340-Adapter angeschlossen ist).",
        "  --baud N     Baudrate (Standard: %d%s)." % (CONFIG["default_baud"], CONFIG["baud_note"]),
        "  --dry-run    nur die Kommandozeile ausgeben und die Dateien pruefen;",
        "               startet nichts und oeffnet keinen Port.",
        "  -h, --help   diese Hilfe.",
    ]
    return "\n".join(lines) + "\n"


class Parser(argparse.ArgumentParser):
    """argparse mit deutscher Hilfe; jeder Fehler gibt die Hilfe aus und endet mit Exit 2."""

    def error(self, message):
        message = message.replace("expected one argument", "erwartet einen Wert")
        message = message.replace("argument ", "Argument ")
        sys.stderr.write(help_text())
        sys.stderr.write("\n" + TAG + "FEHLER: " + message + "\n")
        sys.exit(EXIT_USAGE)


class HelpAction(argparse.Action):
    def __init__(self, option_strings, dest, **kwargs):
        super(HelpAction, self).__init__(option_strings, dest, nargs=0, default=argparse.SUPPRESS)

    def __call__(self, parser, namespace, values, option_string=None):
        sys.stdout.write(help_text())
        sys.exit(0)


def baud_value(text):
    if not re.match(r"^[1-9][0-9]*$", text or ""):
        raise argparse.ArgumentTypeError("ungueltige Baudrate '%s' (erwartet: positive ganze Zahl)" % text)
    return int(text)


def parse_args(argv):
    parser = Parser(prog=CONFIG["label"], add_help=False, allow_abbrev=False)
    parser.add_argument("-h", "--help", action=HelpAction)
    parser.add_argument("--port", default=None)
    parser.add_argument("--baud", type=baud_value, default=None)
    parser.add_argument("--dry-run", action="store_true", dest="dry_run")
    args, extra = parser.parse_known_args(argv)
    if extra:
        parser.error("unbekanntes Argument: %s" % " ".join(extra))
    return parser, args


def resolve_port(parser, args):
    """--port vor ESP_PORT; ohne beides Abbruch. Liefert (port, quelle)."""
    if args.port is not None:
        value, source = args.port, "--port"
        if not PORT_RE.match(value.strip()):
            parser.error("ungueltiger Port '%s' bei --port (erwartet: COMn, z. B. COM3)" % value)
    else:
        env = os.environ.get("ESP_PORT", "")
        if env.strip() == "":
            parser.error(
                "kein Port angegeben. Entweder --port COMn angeben oder ESP_PORT setzen "
                "(setup.ps1 erkennt einen einzelnen CH340-Adapter und schreibt ESP_PORT nach "
                ".env.local.ps1; danach neue Sitzung bzw. bz verwenden). Es wird kein Port geraten.")
        value, source = env, "ESP_PORT"
        if not PORT_RE.match(value.strip()):
            parser.error("ungueltiger Port '%s' in ESP_PORT (erwartet: COMn, z. B. COM3)" % value)
    return value.strip().upper(), source


def find_execroot():
    here = os.path.realpath(os.path.abspath(__file__))
    parts = CONFIG["script_path"].split("/")
    root = here
    for _ in parts:
        root = os.path.dirname(root)
    again = os.path.realpath(os.path.join(root, *parts))
    if os.path.normcase(again) != os.path.normcase(here):
        say("FEHLER: Execroot nicht bestimmbar. Skript liegt unter %s, erwartet war "
            "<execroot>/%s. Das Ziel ueber 'bz run %s' starten." % (here, CONFIG["script_path"], CONFIG["label"]))
        sys.exit(EXIT_ENV)
    return root


def resolve_file(execroot, rel):
    """Execroot-relativer Pfad -> absoluter Pfad (erster vorhandener Kandidat)."""
    parts = rel.split("/")
    candidates = []
    if parts[0] == "external" and os.path.basename(os.path.dirname(execroot)) == "execroot":
        output_base = os.path.dirname(os.path.dirname(execroot))
        candidates.append(os.path.join(output_base, *parts))
    candidates.append(os.path.join(execroot, *parts))
    for c in candidates:
        if os.path.exists(c):
            return c
    return candidates[0]


def check_files(files):
    """files: Liste (Beschreibung, Pfad). Gibt die Liste aus; False, wenn etwas fehlt."""
    ok = True
    for what, path in files:
        if os.path.isfile(path):
            say("  ok      %-16s %s (%d Byte)" % (what, path, os.path.getsize(path)))
        elif os.path.isdir(path):
            say("  ok      %-16s %s (Ordner)" % (what, path))
        else:
            say("  FEHLT   %-16s %s" % (what, path))
            ok = False
    return ok


def build_flash(execroot, port, baud):
    python = CONFIG["python"]
    esptool = resolve_file(execroot, CONFIG["esptool"])
    images = [(off, name, resolve_file(execroot, rel)) for off, name, rel in CONFIG["images"]]
    # Reihenfolge wie PlatformIO (platforms/espressif32/builder/main.py, upload_protocol
    # esptool): UPLOADERFLAGS, dann FLASH_EXTRA_IMAGES (Bootloader, Partitionen, boot_app0),
    # zuletzt $ESP32_APP_OFFSET $SOURCE (firmware.bin).
    argv = [
        python, esptool,
        "--chip", CONFIG["chip"],
        "--port", port,
        "--baud", str(baud),
        "--before", CONFIG["before"],
        "--after", CONFIG["after"],
        "write_flash", "-z",
        "--flash_mode", CONFIG["flash_mode"],
        "--flash_freq", CONFIG["flash_freq"],
        "--flash_size", CONFIG["flash_size"],
    ]
    for off, _name, path in images:
        argv += [off, path]
    files = [("python", python), ("esptool.py", esptool),
             ("esptool-Paket", os.path.join(os.path.dirname(esptool), "esptool"))]
    files += [(name, path) for _off, name, path in images]
    return argv, files


def build_monitor(port, baud):
    python = CONFIG["python"]
    argv = [python, "-m", CONFIG["module"], port, str(baud)]
    return argv, [("python", python)]


def module_available(name):
    """Prueft im eigenen Prozess (gleiches Python), ob das Modul importierbar ist. Kein Port."""
    try:
        return importlib.util.find_spec(name) is not None
    except ImportError:
        return False


def run(argv):
    proc = subprocess.Popen(argv)
    while True:
        try:
            return proc.wait()
        except KeyboardInterrupt:
            # Strg+C erreicht auch das Kind; es entscheidet selbst, wir warten weiter.
            continue


def main(argv):
    parser, args = parse_args(argv)
    port, port_source = resolve_port(parser, args)
    if args.baud is not None:
        baud, baud_source = args.baud, "--baud"
    else:
        baud, baud_source = CONFIG["default_baud"], "Standard des Ziels"

    execroot = find_execroot()
    if MODE == "flash":
        cmd, files = build_flash(execroot, port, baud)
    else:
        cmd, files = build_monitor(port, baud)

    say("Ziel: %s" % CONFIG["label"])
    say("Port: %s (aus %s)" % (port, port_source))
    say("Baudrate: %d (aus %s)" % (baud, baud_source))
    say("Dateien:")
    ok = check_files(files)
    if MODE == "monitor":
        if module_available(CONFIG["module"]):
            say("  ok      %-16s importierbar (pyserial)" % CONFIG["module"])
        else:
            say("  FEHLT   %-16s nicht importierbar (pyserial fehlt im PlatformIO-Python)" % CONFIG["module"])
            ok = False
    say("Kommandozeile:")
    sys.stdout.write(subprocess.list2cmdline(cmd) + "\n")
    sys.stdout.flush()
    if not ok:
        hint = "'bz build %s' ausfuehren bzw. setup.ps1 pruefen." % CONFIG["label"]
        say("FEHLER: Dateien fehlen (s. oben). " + hint)
        return EXIT_ENV
    if args.dry_run:
        say("Dry-Run: nichts gestartet, kein Port geoeffnet.")
        return 0
    if MODE == "monitor":
        say("Beenden mit Strg+]")
    return run(cmd)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
