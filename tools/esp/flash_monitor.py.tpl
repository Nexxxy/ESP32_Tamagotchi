# -*- coding: ascii -*-
"""Erzeugt von //tools/esp:flash.bzl aus tools/esp/flash_monitor.py.tpl - nicht von Hand aendern.

Startskript fuer "bz run" eines Flash- oder Monitor-Ziels (esp32_flash, esp32_monitor).
Gestartet vom .cmd-Starter daneben mit dem PlatformIO-Python:  "<python>" "<dieses Skript>" %*
Nur Standardbibliothek. Alle Angaben des Ziels stehen in CONFIG (von der Regel eingesetzt).

Ablauf:
  1. Argumente pruefen (--port, --baud, --dry-run, --help, im Modus flash dazu
     --force-flash und --local; alles andere ist ein Fehler).
  2. Port bestimmen: --port, sonst Umgebungsvariable ESP_PORT, sonst Abbruch (kein Raten).
  3. Dateien finden (s. unten) und pruefen, ob sie existieren.
  4. Kommandozeile ausgeben; mit --dry-run hier Ende (kein Kindprozess, kein Port, kein
     schreibender HTTP-Aufruf; im Modus flash Zeilen, welcher Weg gewaehlt wuerde
     (Daemon-Flash oder eigenes esptool mit Port-Freigabe) und warum, mit welchem
     Projekt aus .dbgmon.json, und die Schritte bzw. den Request-Body; dazu hoechstens
     ein lesendes GET /api/handshake?project=<id> bzw. GET /api/status, das nichts am
     Monitor aendert).
  5. Sonst im Modus flash der gewaehlte Weg (s. unten), im Modus monitor das Werkzeug als
     Kindprozess bzw. mit laufendem debugMonitor: kein Kindprozess, kein Port, Live-Zeilen
     ueber die REST-API (s. unten). Der Exit-Code des Weges wird zurueckgegeben.

Modus flash, zwei Wege (Adresse des debugMonitors aus der Umgebungsvariable DBGMON_URL,
sonst http://127.0.0.1:3333; DBGMON_URL=off, Gross/klein egal, schaltet beide ab):
  A. Daemon-Flash: Der debugMonitor flasht selbst mit seinem eigenen esptool; dieses
     Skript schickt nur die Parameter und liest den Fortschritt mit. Gewaehlt, wenn
     der Monitor erreichbar ist, das Projekt aus .dbgmon.json ihm bekannt ist und das
     Projekt-Objekt des Handshakes den Schluessel "flash" traegt (Merkmal fuer Flash
     ueber den Daemon; die Versionsnummer zaehlt nicht), die Baudrate beim Daemon
     erlaubt ist und --local fehlt (s. "Daemon-Flash").
  B. Eigenes esptool mit Port-Freigabe (debugMonitor-Hook, s. unten): in allen anderen
     Faellen, auch als Rueckfall, wenn der Daemon den Flash vor dem Start ablehnt
     (ausser device_owned und laufendem Flash).

Daemon-Flash (Vertrag: debugMonitor docs/spec/spec_rest_flash.md, Anzeige wie
docs/spec/spec_cli_geraete.md "Flashen ueber den Daemon (esp-flash)"):
  - POST /api/flash?project=<id> mit port, chip, baud, flash_mode, flash_freq, flash_size,
    erase_all=false, force_flash (nur mit --force-flash) und images (Offset und absoluter
    Pfad je Datei, dieselben Dateien wie bei esptool). Antwort 202 mit dem FlashJob.
  - Danach alle 0,5 s GET /api/flash/<job>, bis state nicht mehr "running" ist. Fortschritt
    auf stdout: am Terminal eine ueberschriebene Zeile mit Balken, sonst je 10-%-Schritt
    und je Phasenwechsel eine Zeile. Am Ende "Flash finished in <s> s" bzw.
    "Flash failed: <error> (exit code <rc>)". Danach oeffnet der Daemon den Port wieder
    und startet das Board neu (RTS).
  - Exit-Codes: 0 Erfolg; 5 device_owned (Board gehoert einem anderen Projekt, nichts
    geflasht, wie im Hook); Flash fehlgeschlagen: rc des Jobs, falls eine Zahl ungleich
    0, sonst 1; 130 Strg+C (beendet nur das Mitlesen, der Flash laeuft im Daemon weiter;
    auch waehrend des Starts); 3 Daemon laenger als ca. 3 s nicht erreichbar (Stand des
    Flashs unbekannt) bzw. keine Antwort auf den Start; 1 schon ein Flash am Port
    (409 flash_running / port_flashing; kein Rueckfall, der Port ist belegt).
  - Jeder andere Fehler VOR dem Start (503 esptool_missing, 400, 404, 409 port_released
    usw., Verbindung gescheitert): Meldung und Rueckfall auf Weg B.
  - Es gibt keinen Abbruch ueber die API.

debugMonitor-Hook (Weg B; Vertrag: debugMonitor docs/spec/spec_rest_port.md "Flash-Hook",
Projekt-Datei: docs/spec/spec_cli.md "Projekt-Datei"): Der debugMonitor haelt den Port
des Boards und bietet eine REST-API. Direkt vor esptool:
  a. Projekt bestimmen: .dbgmon.json ab dem Workspace (BUILD_WORKSPACE_DIRECTORY, von
     "bz run" gesetzt; sonst das aktuelle Verzeichnis) aufwaerts bis zur Wurzel, die
     erste gefundene gilt; daraus "id" (UUID) und "name". Keine Datei: kein Projekt.
     Kaputte Datei: Hinweiszeile, weiter ohne Projekt. Ohne Projekt nur per Port, ohne
     Flash-Schutz.
  b. POST /api/port/release?project=<id> {"port": <Flash-Port>, "timeout_s": 120}
     (ohne Projekt ohne ?project; mit --force-flash und Projekt dazu
     "force_flash": true). Verbindung 0,5 s, Antwort bis 45 s (der Monitor liest ggf.
     erst die MAC des Boards, dann schliesst er den Port).
     - 409 device_owned: das Board gehoert einem anderen Projekt -> NICHT flashen,
       Meldung mit Projekt und MAC, Exit EXIT_DEVICE_OWNED (5, wie dbgmon).
     - 404 not_found mit Projekt (der Monitor kennt das Projekt nicht): einmal ohne
       Projekt wiederholen, nur per Port, mit Hinweis auf "dbgmon init".
     - Jeder andere Fehler (keine Verbindung, Timeout, HTTP >= 400, kein JSON,
       unbrauchbare URL) heisst "kein Monitor": Hinweiszeile, weiter wie ohne Hook.
     - "released": false (der Port hat keine Verbindung: kein Projekt legt ihn fest, kein
       Board dort gefunden): Hinweiszeile, sonst nichts.
     - Strg+C waehrend der Freigabe: nicht flashen, Exit EXIT_ABORTED (130).
  c. Nur nach "released": true: Port und Projekt-id der Antwort merken. POST
     /api/mark?project=<id> "flash start", esptool, POST /api/mark?project=<id>
     "flash end rc=<n>" und POST /api/port/acquire {"port": <Port der Antwort>} - die
     beiden letzten in einem finally, also auch bei esptool-Fehler, Exception oder
     Strg+C. Fehler dabei werden ignoriert (acquire: Hinweiszeile).
Der Hook laesst keine Exception nach aussen. Den Exit-Code aendert er nur bei
device_owned (esptool laeuft dann nicht) und bei Strg+C waehrend der Freigabe.

Modus monitor: Der debugMonitor haelt den Port, ein zweiter Zugriff schlaegt fehl oder
stoert ihn. Antwortet GET /api/status (0,5 s) und ist DBGMON_URL nicht "off", oeffnet das
Ziel den Port NICHT, sondern zeigt die Zeilen des Projekts aus .dbgmon.json live ueber
GET /api/lines?project=<id> (zuerst die letzten 20, dann Abfrage alle 0,5 s mit
after=<last_id>; Format wie "dbgmon tail -f"). Beenden mit Strg+C (Exit 0). Ohne Projekt
(keine oder kaputte .dbgmon.json, dem Monitor unbekannt) Hinweis und Exit 1, ebenfalls
ohne den Port zu oeffnen. Ohne erreichbaren Monitor (oder mit DBGMON_URL=off) wie bisher
miniterm; scheitert es und meldet GET /api/status in connections[] denselben Port,
folgt ein Hinweis auf den debugMonitor (nicht bei --dry-run oder DBGMON_URL=off).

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
import http.client
import importlib.util
import json
import os
import re
import subprocess
import sys
import time
import urllib.parse

CONFIG = json.loads(%{config})

MODE = CONFIG["mode"]
TAG = "[%s] " % MODE
PORT_RE = re.compile(r"^COM[1-9][0-9]*$", re.IGNORECASE)
EXIT_USAGE = 2
EXIT_ENV = 1
EXIT_DEVICE_OWNED = 5   # Board gehoert einem anderen Projekt (409 device_owned), wie dbgmon
EXIT_ABORTED = 130      # Strg+C waehrend der Freigabe, esptool lief nicht (bzw. beim Daemon-Flash: nur das Mitlesen endet)
EXIT_DAEMON_LOST = 3    # Daemon-Flash: Daemon nicht erreichbar, Stand des Flashs unbekannt (wie dbgmon)

DBGMON_DEFAULT_URL = "http://127.0.0.1:3333"
DBGMON_CONNECT_TIMEOUT = 0.5    # Sekunden fuer den Verbindungsaufbau (Vertrag)
DBGMON_RELEASE_TIMEOUT = 45.0   # Lesen der release-Antwort (Vertrag: >= 45 s; MAC lesen + Port zu)
DBGMON_SHORT_TIMEOUT = 3.0      # Lesen bei mark/acquire
DBGMON_LEASE_S = 120            # timeout_s der Freigabe
DBGMON_POLL_S = 0.5             # Monitor-Modus: Abstand der Abfragen von /api/lines
DBGMON_TAIL_LINES = 20          # Monitor-Modus: so viele Zeilen zuerst (wie dbgmon tail)
DBGMON_POLL_LIMIT = 1000        # Monitor-Modus: Zeilen je Abfrage (Maximum der API: 10000)
DBGMON_FLASH_START_TIMEOUT = 45.0   # Daemon-Flash: Lesen der Antwort auf POST /api/flash (Identifizierung kann dauern)
DBGMON_FLASH_POLL_S = 0.5           # Daemon-Flash: Abstand der Abfragen von GET /api/flash/<job>
DBGMON_FLASH_GRACE_S = 3.0          # Daemon-Flash: so lange wird ein wegfallender Daemon beim Mitlesen toleriert
DBGMON_FLASH_BAUDS = (115200, 230400, 460800, 576000, 921600)   # beim Daemon erlaubte Baudraten (spec_rest_flash)
DBGMON_FLASH_BAR_WIDTH = 10         # Daemon-Flash: Breite des Balkens am Terminal
DBGMON_PROJECT_FILE = ".dbgmon.json"
UUID_RE = re.compile(r"^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$")


def say(msg):
    line = TAG + msg + "\n"
    try:
        sys.stdout.write(line)
    except UnicodeEncodeError:
        # Projektnamen aus .dbgmon.json bzw. vom Monitor koennen Zeichen enthalten, die die
        # Konsole nicht kennt; ersetzen statt abbrechen.
        enc = getattr(sys.stdout, "encoding", None) or "ascii"
        sys.stdout.write(line.encode(enc, "replace").decode(enc, "replace"))
    sys.stdout.flush()


def help_text():
    label = CONFIG["label"]
    force = " [--force-flash] [--local]" if MODE == "flash" else ""
    lines = [
        "Aufruf (PowerShell, das -- quoten):",
        "  bz run %s '--' [--port COMn] [--baud N]%s [--dry-run]" % (label, force),
        "  bz run %s '--' --help" % label,
        "",
    ]
    if MODE == "flash":
        lines += [
            "Flasht bootloader.bin, partitions.bin, firmware.bin (und boot_app0.bin, falls das Image sie hat).",
            "Zwei Wege:",
            "  1. Daemon-Flash: Laeuft der debugMonitor und kann er flashen (Projekt aus .dbgmon.json",
            "     bekannt, Projekt-Objekt des Handshakes mit Schluessel \"flash\"), flasht der Daemon",
            "     mit seinem eigenen esptool (POST /api/flash). Fortschritt hier und in seiner Web-UI.",
            "  2. Sonst esptool write_flash (Aufruf wie PlatformIO \"pio run -t upload\") mit",
            "     Port-Freigabe beim debugMonitor (Flash-Hook, s. unten).",
        ]
    else:
        lines += [
            "Laeuft der debugMonitor, zeigt das Ziel die Live-Zeilen des Projekts aus",
            "%s ueber seine REST-API (wie 'dbgmon tail -f'; der Monitor haelt den" % DBGMON_PROJECT_FILE,
            "Port, das Ziel oeffnet ihn nicht). Beenden mit Strg+C.",
            "Ohne Monitor: serieller Monitor (pyserial miniterm aus dem PlatformIO-Python),",
            "beenden mit Strg+]  (Menue: Strg+T, Hilfe im Menue: Strg+T Strg+H).",
        ]
    lines += [
        "",
        "Optionen:",
        "  --port COMn  serieller Port, z. B. COM3. Ohne --port gilt die Umgebungs-",
        "               variable ESP_PORT (setup.ps1 schreibt sie in .env.local.ps1,",
        "               wenn genau ein CH340-Adapter angeschlossen ist).",
        "  --baud N     Baudrate (Standard: %d%s)." % (CONFIG["default_baud"], CONFIG["baud_note"]),
    ]
    if MODE == "flash":
        lines += [
            "               Der Daemon-Flash kennt nur %s; mit einer anderen" % ", ".join(str(b) for b in DBGMON_FLASH_BAUDS),
            "               Baudrate gilt Weg 2.",
        ]
    lines += [
        "  --dry-run    nur die Kommandozeile ausgeben und die Dateien pruefen;",
        "               startet nichts und oeffnet keinen Port. Mit debugMonitor zeigt",
        "               es zusaetzlich, welcher Weg gewaehlt wuerde und was passieren",
        "               wuerde (nur lesende Anfragen).",
    ]
    if MODE == "flash":
        lines += [
            "  --force-flash  gehoert das Board einem anderen Projekt des debugMonitors,",
            "               es trotzdem diesem Projekt zuordnen und flashen. NUR nach",
            "               Rueckfrage beim Nutzer, nie als Standard.",
            "  --local      den Daemon-Flash nicht benutzen, sondern gleich mit eigenem esptool",
            "               und Port-Freigabe flashen (Weg 2), z. B. wenn der Daemon-Flash",
            "               nicht funktioniert.",
        ]
    lines += [
        "  -h, --help   diese Hilfe.",
        "",
        "debugMonitor: Laeuft der debugMonitor (REST-API, Adresse aus DBGMON_URL, sonst",
        "%s), haelt er den Port." % DBGMON_DEFAULT_URL,
    ]
    if MODE == "flash":
        lines += [
            "Beim Daemon-Flash (Weg 1) flasht er selbst und startet das Board danach neu;",
            "Strg+C beendet nur die Anzeige, der Flash laeuft im Daemon weiter. Bei Weg 2",
            "gibt er den Port vor esptool auf Anfrage frei und uebernimmt ihn danach wieder",
            "(auch nach Fehler oder Strg+C). Ohne erreichbaren Monitor nur ein Hinweis.",
            "Das Projekt kommt aus %s (ab dem Workspace aufwaerts gesucht; anlegen" % DBGMON_PROJECT_FILE,
            "mit 'dbgmon init'). Mit Projekt greift der Flash-Schutz: Gehoert das Board am",
            "Port einem anderen Projekt, wird nicht geflasht (Exit %d). Ohne Datei: Freigabe" % EXIT_DEVICE_OWNED,
            "nur per Port, ohne Flash-Schutz.",
        ]
    else:
        lines += [
            "Mit Monitor sind --port und --baud ohne Wirkung. Ohne erreichbaren Monitor",
            "scheitert miniterm ggf. am Port; dann folgt ein Hinweis auf den debugMonitor.",
        ]
    lines += [
        "DBGMON_URL=off schaltet das ab.",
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
    if MODE == "flash":
        parser.add_argument("--force-flash", action="store_true", dest="force_flash")
        parser.add_argument("--local", action="store_true", dest="local")
    else:
        parser.set_defaults(force_flash=False, local=False)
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


def resolve_flash_images(execroot):
    """Image list shared by both flash paths: [(offset, name, absolute path)] in flash order."""
    return [(off, name, os.path.abspath(resolve_file(execroot, rel))) for off, name, rel in CONFIG["images"]]


def build_flash(execroot, port, baud, images):
    python = CONFIG["python"]
    esptool = resolve_file(execroot, CONFIG["esptool"])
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


# --- debugMonitor-Hook (s. Docstring) -------------------------------------------------

class DbgmonError(Exception):
    """Monitor nicht erreichbar oder unbrauchbare Antwort; Text fuer die Hinweiszeile.
    sent: True, wenn die Anfrage schon abgeschickt war (der Monitor kann sie bearbeitet
    haben), False bei einem Fehler vorher (z. B. Verbindung abgelehnt)."""

    sent = False


class DbgmonHttpError(DbgmonError):
    """Antwort mit HTTP >= 400. status: HTTP-Status; code und error aus dem Fehler-Body
    {"error": {"code": ..., "message": ..., ...}} (None bzw. {}, wenn er fehlt)."""

    sent = True

    def __init__(self, text, status, code, error):
        super(DbgmonHttpError, self).__init__(text)
        self.status = status
        self.code = code
        self.error = error


class DbgmonDeviceOwned(Exception):
    """409 device_owned: das Board am Port gehoert einem anderen Projekt."""

    def __init__(self, owner, mac):
        super(DbgmonDeviceOwned, self).__init__(owner)
        self.owner = owner
        self.mac = mac


def dbgmon_url():
    """Adresse des debugMonitors: (url, aktiv). DBGMON_URL=off -> aktiv False."""
    url = os.environ.get("DBGMON_URL", "").strip() or DBGMON_DEFAULT_URL
    return url, url.lower() != "off"


def dbgmon_split(url):
    """http-URL -> (host, port, pfad-praefix); DbgmonError, wenn unbrauchbar."""
    try:
        parts = urllib.parse.urlsplit(url)
        host, port = parts.hostname, parts.port
    except ValueError as exc:
        raise DbgmonError("unbrauchbare Adresse DBGMON_URL=%s (%s)" % (url, exc))
    if parts.scheme.lower() != "http" or not host:
        raise DbgmonError("unbrauchbare Adresse DBGMON_URL=%s (erwartet: http://host:port)" % url)
    return host, port or 80, parts.path.rstrip("/")


def dbgmon_start_dir():
    """Startverzeichnis der Suche nach .dbgmon.json: der Workspace bei "bz run"
    (BUILD_WORKSPACE_DIRECTORY), sonst das aktuelle Verzeichnis."""
    workspace = os.environ.get("BUILD_WORKSPACE_DIRECTORY", "").strip()
    return workspace or os.getcwd()


def dbgmon_find_project_file(start):
    """Erste .dbgmon.json ab start aufwaerts bis zur Wurzel des Laufwerks; sonst None."""
    here = os.path.abspath(start)
    while True:
        candidate = os.path.join(here, DBGMON_PROJECT_FILE)
        if os.path.isfile(candidate):
            return candidate
        parent = os.path.dirname(here)
        if parent == here:
            return None
        here = parent


def dbgmon_read_project_file(path):
    """.dbgmon.json lesen und pruefen (wie dbgmon): (id kleingeschrieben, name);
    DbgmonError mit Grund, wenn die Datei kaputt ist."""
    try:
        with open(path, "r", encoding="utf-8-sig") as f:
            text = f.read()
    except (OSError, UnicodeDecodeError) as exc:
        raise DbgmonError("nicht lesbar (%s)" % exc)
    try:
        data = json.loads(text)
    except ValueError as exc:
        raise DbgmonError("kein gueltiges JSON (%s)" % exc)
    if not isinstance(data, dict):
        raise DbgmonError("kein JSON-Objekt mit id und name")
    pid = data.get("id")
    if not isinstance(pid, str) or not UUID_RE.match(pid):
        raise DbgmonError("id fehlt oder ist keine UUID: %r" % (pid,))
    name = data.get("name")
    if not isinstance(name, str) or not name.strip():
        raise DbgmonError("name fehlt oder ist leer: %r" % (name,))
    return pid.lower(), name.strip()


def dbgmon_project():
    """Projekt aus .dbgmon.json. Liefert (projekt, hinweis, start): projekt ist ein dict
    mit id, name und path oder None; hinweis ist ein Text fuer eine Hinweiszeile (kaputte
    Datei) oder None; start ist das Startverzeichnis der Suche. Wirft nie (ein Flash
    scheitert nie am Monitor)."""
    start = None
    try:
        start = dbgmon_start_dir()
        path = dbgmon_find_project_file(start)
        if path is None:
            return None, None, start
        try:
            pid, name = dbgmon_read_project_file(path)
        except DbgmonError as exc:
            return None, "%s ist ungueltig (%s)" % (path, exc), start
        return {"id": pid, "name": name, "path": path}, None, start
    except Exception as exc:
        return None, "Projekt-Datei nicht bestimmbar (%s: %s)" % (type(exc).__name__, exc), start


def dbgmon_request(url, method, path, body=None, read_timeout=DBGMON_SHORT_TIMEOUT):
    """Eine Anfrage an den Monitor; liefert das JSON-Objekt der Antwort.

    Verbindungsaufbau mit DBGMON_CONNECT_TIMEOUT, Lesen mit read_timeout. HTTP >= 400 wird
    zu DbgmonHttpError (mit Status und dem Fehler-Body, z. B. fuer 409 device_owned), jeder
    andere Fehler (Verbindung, Timeout, kein JSON-Objekt) zu DbgmonError.
    """
    host, port, prefix = dbgmon_split(url)
    conn = None
    sent = False
    try:
        conn = http.client.HTTPConnection(host, port, timeout=DBGMON_CONNECT_TIMEOUT)
        conn.connect()
        conn.sock.settimeout(read_timeout)
        headers = {"Accept": "application/json"}
        data = None
        if body is not None:
            data = json.dumps(body).encode("utf-8")
            headers["Content-Type"] = "application/json"
        conn.request(method, prefix + path, body=data, headers=headers)
        sent = True
        resp = conn.getresponse()
        raw = resp.read()
        if resp.status >= 400:
            error = {}
            try:
                parsed = json.loads(raw.decode("utf-8"))
                if isinstance(parsed, dict) and isinstance(parsed.get("error"), dict):
                    error = parsed["error"]
            except Exception:
                pass
            code = error.get("code") if isinstance(error.get("code"), str) else None
            text = "HTTP %d%s bei %s %s" % (resp.status, " " + code if code else "", method, path)
            raise DbgmonHttpError(text, resp.status, code, error)
        result = json.loads(raw.decode("utf-8"))
        if not isinstance(result, dict):
            raise ValueError("unerwartete Antwort auf %s %s" % (method, path))
        return result
    except DbgmonError:
        raise
    except Exception as exc:
        err = DbgmonError("%s: %s" % (type(exc).__name__, exc))
        err.sent = sent
        raise err
    finally:
        if conn is not None:
            try:
                conn.close()
            except Exception:
                pass


def dbgmon_probe_project(url, project):
    """Lesende Probe fuer --dry-run und den Monitor-Modus: GET /api/handshake, mit Projekt
    (?project=<id>), falls bekannt. Aendert nichts am debugMonitor. Liefert
    (antwort, notiz): antwort ist das JSON-Objekt oder None (kein Monitor erreichbar);
    notiz ist ein Text, wenn der Monitor das Projekt nicht kennt (404, dann ohne Projekt
    wiederholt) oder anders antwortet."""
    path = "/api/handshake"
    if project is not None:
        path += "?project=" + urllib.parse.quote(project["id"], safe="")
    note = None
    try:
        try:
            return dbgmon_request(url, "GET", path), None
        except DbgmonHttpError as exc:
            if project is not None and exc.status == 404:
                note = "Projekt %s (%s) ist dem Monitor unbekannt ('dbgmon init' macht es bekannt; " \
                       "optional '--port COMn' legt einen festen Port fest)" % (project["name"], project["id"])
                return dbgmon_request(url, "GET", "/api/handshake"), note
            raise
    except DbgmonError as exc:
        if isinstance(exc, DbgmonHttpError):
            return None, "Monitor antwortet mit Fehler (%s)" % exc
        return None, None


def dbgmon_board_lines(project_info, flash_port, force, prefix, via="release"):
    """Zeilen zum Board des Projekts (Handshake-Feld project.board) fuer --dry-run und den
    Monitor-Modus. flash_port ist der Port des Flashs (Modus flash) oder None (Modus
    monitor); prefix steht vor jeder Zeile (ohne say-Praefix); via nennt die Anfrage, die
    bei einem fremden Board mit 409 device_owned scheitern wuerde (release bzw. flash).
    project.port ist der wirksame Port des Projekts (fester Port oder der Port, an dem der
    Monitor das Board gefunden hat); project.port_pinned sagt, welcher von beiden."""
    lines = []
    if not isinstance(project_info, dict):
        return lines
    name = project_info.get("name") or "?"
    state = project_info.get("state") or "?"
    mon_port = project_info.get("port")
    pinned = project_info.get("port_pinned")
    if mon_port and pinned is True:
        port_text = "%s (fest)" % mon_port
    elif mon_port and pinned is False:
        port_text = "%s (gefunden)" % mon_port
    else:
        port_text = mon_port or "(keiner)"
    lines.append("%sProjekt %s im Monitor: Zustand %s, Port %s"
                 % (prefix, name, state, port_text))
    board = project_info.get("board")
    owner = project_info.get("board_owner")
    owner_name = owner.get("name") if isinstance(owner, dict) else None
    who = owner_name or "einem anderen Projekt"
    scope = ""
    if flash_port and mon_port and str(mon_port).strip().upper() != flash_port.upper():
        scope = " (bezieht sich auf den wirksamen Port %s des Projekts, nicht auf %s)" % (mon_port, flash_port)
    if board == "own":
        lines.append("%sBoard am Port gehoert diesem Projekt%s" % (prefix, scope))
    elif board == "other" and flash_port is None:
        lines.append("%sBoard am Port gehoert Projekt %s - dieses Projekt bekommt davon keine Zeilen"
                     % (prefix, who))
    elif board == "other" and force:
        lines.append("%sBoard am Port gehoert Projekt %s%s - mit --force-flash wuerde es diesem "
                     "Projekt zugeordnet und geflasht" % (prefix, who, scope))
    elif board == "other":
        lines.append("%sACHTUNG: Board am Port gehoert Projekt %s%s - '%s' wuerde mit 409 "
                     "device_owned antworten, es wuerde NICHT geflasht (Exit %d)"
                     % (prefix, who, scope, via, EXIT_DEVICE_OWNED))
    elif board == "unknown" and flash_port is None:
        lines.append("%sBoard am Port ist noch niemandem zugeordnet" % prefix)
    elif board == "unknown":
        lines.append("%sBoard am Port ist noch niemandem zugeordnet; der Flash wuerde es diesem "
                     "Projekt zuordnen%s" % (prefix, scope))
    elif board is None and not mon_port:
        # Since 0.6.3: no pinned port AND no board of the project connected (state no_port).
        tail = ("; der Flash nutzt den angegebenen Port %s" % flash_port) if flash_port else \
               " (Board anstecken, der Monitor findet es an jedem Port; oder einen festen Port setzen: " \
               "'dbgmon project set %s --port COMn')" % name
        lines.append("%sKein wirksamer Port: kein fester Port und gerade kein Board des Projekts verbunden%s"
                     % (prefix, tail))
    return lines


def flash_request_body(port, baud, images, force):
    """Body of POST /api/flash (spec_rest_flash): same chip, flash parameters and image list
    as the esptool command line (images: [(offset, name, absolute path)])."""
    return {
        "port": port,
        "chip": CONFIG["chip"],
        "baud": baud,
        "flash_mode": CONFIG["flash_mode"],
        "flash_freq": CONFIG["flash_freq"],
        "flash_size": CONFIG["flash_size"],
        "erase_all": False,
        "force_flash": bool(force),
        "images": [{"offset": off, "file": path} for off, _name, path in images],
    }


def dbgmon_flash_route(url, project, baud):
    """Decide whether the daemon can flash (one read-only GET /api/handshake). project: dict
    from .dbgmon.json or None. Returns (daemon, reason, answer, note): daemon True if the
    daemon-flash path applies; reason is a German text (why not); answer is the handshake
    JSON or None (daemon not reachable); note comes from dbgmon_probe_project. Feature
    detection: the project object of the handshake carries the key "flash" (null or a
    FlashJob) iff the daemon can flash; the version number is not used."""
    answer, note = dbgmon_probe_project(url, project)
    if answer is None:
        return False, "Monitor unter %s nicht erreichbar" % url, None, note
    if project is None:
        return False, "kein Projekt (keine gueltige %s)" % DBGMON_PROJECT_FILE, answer, note
    info = answer.get("project")
    if not isinstance(info, dict):
        return False, "der Monitor kennt das Projekt nicht", answer, note
    if "flash" not in info:
        return False, "der Monitor kann nicht ueber den Daemon flashen (Projekt-Objekt ohne Schluessel 'flash')", answer, note
    return True, "", answer, note


def dbgmon_flash_baud_reason(baud):
    """None if the daemon accepts the baud rate, else a German reason text."""
    if baud in DBGMON_FLASH_BAUDS:
        return None
    return "Baudrate %d beim Daemon-Flash nicht erlaubt (erlaubt: %s)" % (baud, ", ".join(str(b) for b in DBGMON_FLASH_BAUDS))


def dbgmon_dry_run_lines(port, baud, images, force, local):
    """Zeilen fuer --dry-run (Modus flash): welcher Weg gewaehlt wuerde (Daemon-Flash oder
    eigenes esptool mit Port-Freigabe) und warum, mit welchem Projekt, welche Schritte
    liefen. Liest .dbgmon.json und fragt den Monitor nur lesend (GET /api/handshake);
    kein POST, keine Freigabe, kein Marker, kein acquire."""
    pre = "debugMonitor: "
    way_hook = "Weg: eigenes esptool mit Port-Freigabe (Flash-Hook)"
    url, active = dbgmon_url()
    if not active:
        lines = [pre + "abgeschaltet (DBGMON_URL=off) - es wird ohne Port-Freigabe geflasht",
                 pre + "Weg: eigenes esptool ohne Port-Freigabe (DBGMON_URL=off)"]
        if local:
            lines.append(pre + "--local ohne Wirkung (DBGMON_URL=off)")
        if force:
            lines.append(pre + "--force-flash ohne Wirkung (DBGMON_URL=off)")
        return lines
    try:
        dbgmon_split(url)
    except DbgmonError as exc:
        return [pre + "aktiv, aber %s - wuerde ohne Port-Freigabe flashen" % exc,
                pre + "Weg: eigenes esptool ohne Port-Freigabe (unbrauchbare Adresse)"]
    lines = [pre + "aktiv, Adresse %s" % url]
    project, hint, start = dbgmon_project()
    if project is not None:
        lines.append(pre + "Projekt %s (%s) aus %s - mit Flash-Schutz" % (project["name"], project["id"], project["path"]))
    elif hint:
        lines.append(pre + "%s - Freigabe nur per Port, ohne Flash-Schutz" % hint)
    else:
        lines.append(pre + "keine %s ab %s - Freigabe nur per Port, ohne Flash-Schutz ('dbgmon init' legt sie an)"
                     % (DBGMON_PROJECT_FILE, start))
    if force:
        if project is not None:
            lines.append(pre + "--force-flash gesetzt - ein Board eines anderen Projekts wuerde diesem Projekt "
                         "zugeordnet und geflasht")
        else:
            lines.append(pre + "--force-flash ohne Wirkung (kein Projekt)")

    daemon, reason, answer, note = dbgmon_flash_route(url, project, baud)
    if note:
        lines.append(pre + note)
    if answer is None:
        lines.append(pre + "Monitor unter %s nicht erreichbar - es wuerde direkt, ohne Port-Freigabe geflasht" % url)
        lines.append(pre + "Weg: eigenes esptool ohne Port-Freigabe (%s)" % reason)
        return lines
    version = answer.get("version")
    lines.append(pre + "Monitor erreichbar (Version %s), Probe nur lesend (GET /api/handshake)"
                 % (version if isinstance(version, str) else "?"))
    # Kennt der Monitor das Projekt (Antwort traegt project), fuehren beide Wege ?project=<id>.
    known = project is not None and isinstance(answer.get("project"), dict)
    pid = project["id"] if known else None
    baud_reason = dbgmon_flash_baud_reason(baud) if daemon else None
    use_daemon = daemon and not local and baud_reason is None
    if pid is not None:
        lines += dbgmon_board_lines(answer.get("project"), port, force, pre, via="POST /api/flash" if use_daemon else "release")

    if use_daemon:
        info = answer["project"]
        lines.append(pre + "Weg: Daemon-Flash (POST /api/flash) - der Daemon flasht mit seinem eigenen esptool; Grund: Monitor "
                     "erreichbar, Projekt bekannt, Projekt-Objekt mit Schluessel 'flash'")
        if isinstance(info.get("flash"), dict):
            lines.append(pre + "ACHTUNG: am Port laeuft schon ein Flash (409 flash_running/port_flashing, Exit %d, "
                         "kein Rueckfall auf esptool)" % EXIT_ENV)
        path = "/api/flash?project=" + pid
        lines.append(pre + "Ablauf bei echtem Lauf (Dry-Run: nichts davon wird ausgefuehrt):")
        lines.append(pre + "  1. POST %s (Antwort bis %d s), Body:" % (path, DBGMON_FLASH_START_TIMEOUT))
        for text in json.dumps(flash_request_body(port, baud, images, force), indent=2).splitlines():
            lines.append(pre + "       " + text)
        lines.append(pre + "  2. alle %.1f s GET /api/flash/<job> bis state != running; Fortschritt auf der Konsole, "
                     "Strg+C beendet nur das Mitlesen (Exit %d)" % (DBGMON_FLASH_POLL_S, EXIT_ABORTED))
        lines.append(pre + "  3. der Daemon oeffnet den Port wieder und startet das Board neu (RTS); Exit 0 bei done, "
                     "sonst rc des Jobs (mind. 1)")
        lines.append(pre + "  Fehler: 409 device_owned: nicht flashen, Exit %d; 409 flash_running/port_flashing: Exit %d; "
                     "503 esptool_missing und andere Fehler vor dem Start: Rueckfall auf den Hook; Daemon "
                     "> %.0f s weg beim Mitlesen: Exit %d" % (EXIT_DEVICE_OWNED, EXIT_ENV, DBGMON_FLASH_GRACE_S, EXIT_DAEMON_LOST))
        return lines

    lines.append(pre + way_hook)
    if local:
        lines.append(pre + "Grund: --local gesetzt (kein Daemon-Flash)")
    elif baud_reason is not None:
        lines.append(pre + "Grund: " + baud_reason)
    else:
        lines.append(pre + "Grund: " + reason)
    body = {"port": port, "timeout_s": DBGMON_LEASE_S}
    path = "/api/port/release"
    if pid is not None:
        path += "?project=" + pid
        if force:
            body["force_flash"] = True
    lines.append(pre + "Ablauf bei echtem Lauf (Dry-Run: nichts davon wird ausgefuehrt):")
    lines.append(pre + "  1. POST %s %s" % (path, json.dumps(body)))
    lines.append(pre + "     (Antwort bis %d s; 409 device_owned: nicht flashen, "
                 "Exit %d; 404 not_found: einmal nur mit Port)" % (DBGMON_RELEASE_TIMEOUT, EXIT_DEVICE_OWNED))
    mark_proj = "?project=<id aus der Antwort>"
    lines.append(pre + "  2. nur bei released=true: POST /api/mark%s {\"text\": \"flash start\"}" % mark_proj)
    lines.append(pre + "  3. esptool (Kommandozeile oben)")
    lines.append(pre + "  4. POST /api/mark%s {\"text\": \"flash end rc=<n>\"}" % mark_proj)
    lines.append(pre + "  5. POST /api/port/acquire {\"port\": \"<port aus der release-Antwort>\"} "
                 "(immer, auch nach Fehler oder Strg+C)")
    return lines


def dbgmon_release_request(url, port, project_id, force):
    """Ein POST /api/port/release; mit project_id als ?project=, force_flash nur dann."""
    path = "/api/port/release"
    body = {"port": port, "timeout_s": DBGMON_LEASE_S}
    if project_id:
        path += "?project=" + urllib.parse.quote(project_id, safe="")
        if force:
            body["force_flash"] = True
    return dbgmon_request(url, "POST", path, body, read_timeout=DBGMON_RELEASE_TIMEOUT)


def dbgmon_device_owned(exc):
    """409 device_owned -> DbgmonDeviceOwned (besitzendes Projekt, MAC), sonst None."""
    if not isinstance(exc, DbgmonHttpError) or exc.status != 409 or exc.code != "device_owned":
        return None
    held = exc.error.get("held_by")
    owner = None
    if isinstance(held, dict):
        owner = held.get("name") or held.get("id")
    mac = exc.error.get("mac")
    return DbgmonDeviceOwned(owner if isinstance(owner, str) and owner else "?",
                             mac if isinstance(mac, str) and mac else None)


def dbgmon_release(url, port, project, force):
    """Schritt b des Hooks. Liefert {"port", "project"} aus der Antwort, wenn der Monitor
    den Port freigegeben hat, sonst None (kein Monitor, nichts freigegeben). 409
    device_owned wird als DbgmonDeviceOwned weitergereicht (nicht flashen)."""
    try:
        dbgmon_split(url)
    except DbgmonError as exc:
        say("debugMonitor: %s - flashe ohne Port-Freigabe." % exc)
        return None
    pid = project["id"] if project is not None else None
    try:
        try:
            answer = dbgmon_release_request(url, port, pid, force)
        except DbgmonHttpError as exc:
            owned = dbgmon_device_owned(exc)
            if owned is not None:
                raise owned
            if pid is None or exc.status != 404 or exc.code != "not_found":
                raise
            # Der Monitor kennt das Projekt nicht: einmal nur per Port (Vertrag).
            say("debugMonitor: Projekt %s (%s) ist dem Monitor unbekannt - gebe Port %s ohne "
                "Flash-Schutz frei ('dbgmon init' im Repo macht das Projekt bekannt)."
                % (project["name"], pid, port))
            pid = None
            try:
                answer = dbgmon_release_request(url, port, None, False)
            except DbgmonHttpError as exc2:
                owned = dbgmon_device_owned(exc2)
                if owned is not None:
                    raise owned
                raise
        released = answer.get("released")
        if not isinstance(released, bool):
            raise DbgmonError("Antwort ohne 'released'")
    except DbgmonError as exc:
        say("debugMonitor: kein Monitor unter %s (%s) - flashe ohne Port-Freigabe." % (url, exc))
        return None
    if not released:
        say("debugMonitor: Port %s hat im Monitor keine Verbindung (kein Projekt legt ihn fest und kein Board "
            "ist dort gefunden) - nichts freigegeben." % port)
        return None
    rel_port = answer.get("port")
    if not isinstance(rel_port, str) or not rel_port.strip():
        rel_port = port
    rel_project = answer.get("project")
    if not isinstance(rel_project, str) or not rel_project.strip():
        rel_project = None
    status = answer.get("status")
    name = status.get("name") if isinstance(status, dict) else None
    if not isinstance(name, str) or not name:
        name = rel_project or "?"
    mac = answer.get("mac")
    if not isinstance(mac, str) or not mac:
        mac = None
    if pid is not None and mac:
        protection = "mit Flash-Schutz, Board %s" % mac
    elif pid is not None:
        protection = "Board nicht identifiziert, ohne Flash-Schutz"
    elif project is None:
        protection = "ohne Flash-Schutz, keine gueltige %s" % DBGMON_PROJECT_FILE
    else:
        protection = "ohne Flash-Schutz"
    say("debugMonitor: Port %s freigegeben (Projekt %s, %s; %s)" % (rel_port, name, protection, url))
    if answer.get("forced") is True:
        say("debugMonitor: Board %s per --force-flash dem Projekt %s zugeordnet." % (mac or "?", name))
    return {"port": rel_port, "project": rel_project}


def dbgmon_mark(url, project_id, text):
    """POST /api/mark?project=<id>; ohne Projekt-id nichts. Fehler werden ignoriert."""
    if not project_id:
        return
    try:
        dbgmon_request(url, "POST", "/api/mark?project=" + urllib.parse.quote(project_id, safe=""),
                       {"text": text})
    except DbgmonError:
        pass


def dbgmon_acquire(url, port):
    """POST /api/port/acquire {"port": <port>}; Fehler nur als Hinweiszeile."""
    try:
        dbgmon_request(url, "POST", "/api/port/acquire", {"port": port})
    except DbgmonError as exc:
        say("debugMonitor: Port %s nicht wieder uebernommen (%s); der Monitor holt ihn nach "
            "Ablauf der Freigabe (%d s) selbst zurueck." % (port, exc, DBGMON_LEASE_S))
        return
    say("debugMonitor: Port %s wieder uebernommen" % port)


def dbgmon_say_device_owned(exc, port, project):
    """Meldung zu 409 device_owned: nicht geflasht, erst den Nutzer fragen."""
    board = "Board %s" % exc.mac if exc.mac else "Das Board"
    say("debugMonitor: %s an %s gehoert Projekt %s - NICHT geflasht (device_owned)."
        % (board, port, exc.owner))
    own = project["name"] if project is not None else "dieses Projekt"
    say("debugMonitor: Erst den Nutzer fragen. Nur mit seiner Zustimmung das Board dem "
        "Projekt %s zuordnen und trotzdem flashen: bz run %s '--' --force-flash"
        % (own, CONFIG["label"]))


def flash_with_hook(cmd, port, force=False):
    """esptool starten, mit Port-Freigabe beim debugMonitor drumherum. Exit-Code von run,
    EXIT_DEVICE_OWNED bei device_owned bzw. EXIT_ABORTED bei Strg+C in der Freigabe
    (esptool laeuft dann nicht)."""
    url, active = dbgmon_url()
    if not active:
        if force:
            say("debugMonitor: --force-flash ohne Wirkung (DBGMON_URL=off).")
        return run(cmd)
    project, hint, _start = dbgmon_project()
    if hint:
        say("debugMonitor: %s - Freigabe nur per Port, ohne Flash-Schutz." % hint)
    if force and project is None:
        say("debugMonitor: --force-flash ohne Wirkung (kein Projekt aus %s)." % DBGMON_PROJECT_FILE)
    try:
        released = dbgmon_release(url, port, project, force)
    except DbgmonDeviceOwned as exc:
        dbgmon_say_device_owned(exc, port, project)
        return EXIT_DEVICE_OWNED
    except KeyboardInterrupt:
        say("debugMonitor: Freigabe abgebrochen (Strg+C) - nicht geflasht. Hat der Monitor den "
            "Port schon freigegeben, holt er ihn nach Ablauf der Freigabe (%d s) selbst zurueck."
            % DBGMON_LEASE_S)
        return EXIT_ABORTED
    except Exception as exc:
        # Programmfehler im Hook: der Flash scheitert nie am Monitor.
        say("debugMonitor: Fehler im Hook (%s: %s) - flashe ohne Port-Freigabe."
            % (type(exc).__name__, exc))
        released = None
    if released is None:
        return run(cmd)
    rc = None
    try:
        dbgmon_mark(url, released["project"], "flash start")
        rc = run(cmd)
        return rc
    finally:
        # auch bei Exception oder Strg+C; ein Strg+C hier bricht nur die eine Anfrage ab
        end = "flash end rc=%d" % rc if rc is not None else "flash end (abgebrochen)"
        try:
            dbgmon_mark(url, released["project"], end)
        except KeyboardInterrupt:
            pass
        try:
            dbgmon_acquire(url, released["port"])
        except KeyboardInterrupt:
            pass


# --- Daemon-Flash (s. Docstring) -------------------------------------------------------

def _int_or(value, default):
    """value if it is a real int (not bool), else default."""
    return value if isinstance(value, int) and not isinstance(value, bool) else default


class FlashProgress(object):
    """Progress display for the daemon flash. On a terminal: one overwritten line with a bar
    like the official CLI ("Flashing COM3 [#####.....]  42 %  file 2/4  writing"); otherwise
    one line per 10 % step and per phase change ("Flashing COM3: 40 %, file 2/4, writing")."""

    def __init__(self, port, tty):
        self.port = port
        self.tty = tty
        self.last_text = None   # terminal: last drawn line
        self.width = 0          # terminal: widest line so far (to blank out leftovers)
        self.phase = None       # no terminal: last printed phase
        self.step = -1          # no terminal: last printed 10 % step

    def update(self, job):
        percent = max(0, min(100, _int_or(job.get("percent"), 0)))
        phase = job.get("phase") if isinstance(job.get("phase"), str) else "?"
        index = _int_or(job.get("file_index"), 0)
        count = _int_or(job.get("file_count"), 0)
        files = "file %d/%d" % (index, count) if index > 0 and count > 0 else ""
        if self.tty:
            filled = percent * DBGMON_FLASH_BAR_WIDTH // 100
            bar = "#" * filled + "." * (DBGMON_FLASH_BAR_WIDTH - filled)
            text = "Flashing %s [%s] %3d %%" % (self.port, bar, percent)
            if files:
                text += "  " + files
            text += "  " + phase
            if text != self.last_text:
                self.width = max(self.width, len(text))
                sys.stdout.write("\r" + text.ljust(self.width))
                sys.stdout.flush()
                self.last_text = text
        else:
            step = percent // 10 * 10
            if phase != self.phase or step > self.step:
                text = "Flashing %s: %d %%, " % (self.port, percent)
                if files:
                    text += files + ", "
                sys.stdout.write(text + phase + "\n")
                sys.stdout.flush()
                self.phase = phase
                self.step = max(self.step, step)

    def finish(self):
        """End the overwritten terminal line so that the next output starts on a new line."""
        if self.tty and self.last_text is not None:
            sys.stdout.write("\n")
            sys.stdout.flush()
            self.last_text = None


def flash_job_seconds(job, fallback):
    """Duration of the job in seconds from started/ended (ISO timestamps); fallback if unparsable."""
    try:
        import datetime
        start = datetime.datetime.fromisoformat(job["started"])
        end = datetime.datetime.fromisoformat(job["ended"])
        return max(0.0, (end - start).total_seconds())
    except Exception:
        return fallback


def flash_job_from(answer):
    """FlashJob out of an answer: POST returns {"job": ...}, GET /api/flash/<job> the bare job."""
    job = answer.get("job")
    if isinstance(job, dict):
        return job
    return answer if isinstance(answer.get("state"), str) else None


def flash_via_daemon(url, project, port, baud, images, force):
    """Flash through the debugMonitor daemon (POST /api/flash, then poll the job). Returns the
    exit code, or None if the daemon rejected the flash before it started (not device_owned, not a
    running flash): the caller then falls back to the hook path. Never lets an exception out
    except through the return value."""
    body = flash_request_body(port, baud, images, force)
    path = "/api/flash?project=" + urllib.parse.quote(project["id"], safe="")
    say("debugMonitor: Der Daemon flasht selbst mit seinem eigenen esptool (POST /api/flash, Projekt %s, Port %s, %d Baud)."
        % (project["name"], port, baud))
    say("debugMonitor: Fortschritt hier und in der Web-UI. Strg+C beendet nur die Anzeige, der Flash laeuft im Daemon weiter.")
    began = time.time()
    try:
        answer = dbgmon_request(url, "POST", path, body, read_timeout=DBGMON_FLASH_START_TIMEOUT)
    except KeyboardInterrupt:
        say("debugMonitor: Abbruch (Strg+C) beim Start - der Flash kann im Daemon trotzdem begonnen haben "
            "(Web-UI bzw. 'dbgmon status' pruefen).")
        return EXIT_ABORTED
    except DbgmonHttpError as exc:
        owned = dbgmon_device_owned(exc)
        if owned is not None:
            dbgmon_say_device_owned(owned, port, project)
            return EXIT_DEVICE_OWNED
        if exc.status == 409 and exc.code in ("flash_running", "port_flashing"):
            say("debugMonitor: An dem Port laeuft schon ein Flash (%s) - NICHT geflasht. Warten, bis er fertig ist, "
                "dann erneut starten." % exc.code)
            return EXIT_ENV
        message = exc.error.get("message") if isinstance(exc.error.get("message"), str) else ""
        say("debugMonitor: Der Daemon lehnt den Flash ab (%s%s) - flashe stattdessen mit eigenem esptool ueber die "
            "Port-Freigabe." % (exc, ": " + message if message else ""))
        return None
    except DbgmonError as exc:
        if not exc.sent:
            say("debugMonitor: Daemon-Flash nicht startbar (%s) - flashe stattdessen mit eigenem esptool." % exc)
            return None
        say("debugMonitor: Keine brauchbare Antwort auf den Flash-Start (%s). Der Flash kann im Daemon begonnen haben; "
            "Stand in der Web-UI bzw. mit 'dbgmon status' pruefen. Kein Rueckfall auf esptool." % exc)
        return EXIT_DAEMON_LOST
    job = flash_job_from(answer)
    if job is None or not isinstance(job.get("id"), str) or not job["id"]:
        say("debugMonitor: Antwort auf den Flash-Start ohne Job (%s). Der Flash kann im Daemon begonnen haben; "
            "Stand in der Web-UI bzw. mit 'dbgmon status' pruefen. Kein Rueckfall auf esptool." % json.dumps(answer)[:200])
        return EXIT_DAEMON_LOST
    if job.get("forced") is True:
        say("debugMonitor: Board per --force-flash dem Projekt %s zusaetzlich zugeordnet." % project["name"])
    return flash_follow_job(url, job, port, began)


def flash_follow_job(url, job, port, began):
    """Poll GET /api/flash/<job> until the job ends; show progress; return the exit code."""
    job_path = "/api/flash/" + urllib.parse.quote(job["id"], safe="")
    progress = FlashProgress(port, sys.stdout.isatty())
    lost_since = None
    try:
        while True:
            progress.update(job)
            if job.get("state") != "running":
                break
            time.sleep(DBGMON_FLASH_POLL_S)
            try:
                answer = dbgmon_request(url, "GET", job_path)
            except DbgmonHttpError as exc:
                if exc.status == 404:
                    progress.finish()
                    say("debugMonitor: Der Daemon kennt den Flash-Job nicht mehr (Neustart des Daemons?). Der Stand des "
                        "Flashs ist unbekannt; Web-UI bzw. 'dbgmon status' pruefen.")
                    return EXIT_DAEMON_LOST
                # other HTTP errors (e.g. 5xx) are treated like a short outage
                if lost_since is None:
                    lost_since = time.time()
                if time.time() - lost_since > DBGMON_FLASH_GRACE_S:
                    progress.finish()
                    say("debugMonitor: Der Daemon antwortet seit mehr als %.0f s mit Fehlern (%s). Der Stand des Flashs ist "
                        "unbekannt; er kann im Daemon weiterlaufen (Web-UI bzw. 'dbgmon status')." % (DBGMON_FLASH_GRACE_S, exc))
                    return EXIT_DAEMON_LOST
                continue
            except DbgmonError as exc:
                if lost_since is None:
                    lost_since = time.time()
                if time.time() - lost_since > DBGMON_FLASH_GRACE_S:
                    progress.finish()
                    say("debugMonitor: Der Daemon ist seit mehr als %.0f s nicht erreichbar (%s). Der Stand des Flashs ist "
                        "unbekannt; er kann im Daemon weiterlaufen (Web-UI bzw. 'dbgmon status')." % (DBGMON_FLASH_GRACE_S, exc))
                    return EXIT_DAEMON_LOST
                continue
            lost_since = None
            fresh = flash_job_from(answer)
            if fresh is not None:
                job = fresh
    except KeyboardInterrupt:
        progress.finish()
        say("debugMonitor: Strg+C - nur die Anzeige endet, der Flash laeuft im Daemon weiter (Web-UI bzw. 'dbgmon status').")
        return EXIT_ABORTED
    progress.finish()
    if job.get("state") == "done":
        secs = flash_job_seconds(job, time.time() - began)
        sys.stdout.write("Flash finished in %.1f s\n" % secs)
        sys.stdout.flush()
        say("debugMonitor: Der Daemon oeffnet den Port wieder und startet das Board neu; die Startausgabe steht im "
            "Verlauf des Projekts.")
        return 0
    rc = job.get("rc")
    error = job.get("error") if isinstance(job.get("error"), str) and job.get("error") else "flash %s" % job.get("state")
    sys.stderr.write("Flash failed: %s (exit code %s)\n" % (error, rc))
    sys.stderr.flush()
    return rc if isinstance(rc, int) and not isinstance(rc, bool) and rc != 0 else 1


def flash_main(cmd, port, baud, images, args):
    """Mode flash: choose the path (daemon flash or own esptool with port release) and run it.
    Exit code of the path."""
    force = args.force_flash
    url, active = dbgmon_url()
    if args.local:
        say("debugMonitor: --local - kein Daemon-Flash, flashe mit eigenem esptool (Port-Freigabe-Hook).")
        return flash_with_hook(cmd, port, force)
    if not active:
        return flash_with_hook(cmd, port, force)
    try:
        dbgmon_split(url)
    except DbgmonError:
        return flash_with_hook(cmd, port, force)   # the hook reports the unusable address
    project, _hint, _start = dbgmon_project()
    if project is None:
        return flash_with_hook(cmd, port, force)   # the hook reports the missing project file
    daemon, reason, answer, _note = dbgmon_flash_route(url, project, baud)
    if daemon:
        reason = dbgmon_flash_baud_reason(baud)
        daemon = reason is None
    if not daemon:
        if answer is not None:   # not reachable: the hook reports it itself
            say("debugMonitor: Kein Daemon-Flash: %s - flashe mit eigenem esptool ueber die Port-Freigabe." % reason)
        return flash_with_hook(cmd, port, force)
    try:
        code = flash_via_daemon(url, project, port, baud, images, force)
    except KeyboardInterrupt:
        say("debugMonitor: Strg+C - der Flash kann im Daemon weiterlaufen (Web-UI bzw. 'dbgmon status').")
        return EXIT_ABORTED
    except Exception as exc:
        say("debugMonitor: Fehler beim Daemon-Flash (%s: %s). Der Stand ist unbekannt; Web-UI bzw. 'dbgmon status' "
            "pruefen. Kein Rueckfall auf esptool." % (type(exc).__name__, exc))
        return EXIT_DAEMON_LOST
    if code is None:
        return flash_with_hook(cmd, port, force)
    return code


def dbgmon_monitor_hint(port):
    """Nach gescheitertem miniterm: Hinweis, wenn der debugMonitor diesen Port haelt
    (GET /api/status, connections[].port; Vergleich ohne Gross/klein)."""
    url, active = dbgmon_url()
    if not active:
        return
    try:
        status = dbgmon_request(url, "GET", "/api/status", read_timeout=DBGMON_CONNECT_TIMEOUT)
    except DbgmonError:
        return
    connections = status.get("connections")
    if not isinstance(connections, list):
        return
    for conn in connections:
        held = conn.get("port") if isinstance(conn, dict) else None
        if isinstance(held, str) and held.strip().upper() == port.upper():
            proj = conn.get("project")
            name = proj.get("name") if isinstance(proj, dict) else None
            owner = " (Projekt %s)" % name if isinstance(name, str) and name else ""
            say("Port gehoert debugMonitor%s -> %s oder `dbgmon tail -f`" % (owner, url))
            return


_CLOCK_RE = re.compile(r"^\d{4}-\d\d-\d\d[T ](\d\d:\d\d:\d\d)(?:\.(\d+))?")


def dbgmon_format_line(line):
    """Eine Zeile des Monitors wie "dbgmon tail": #4711 14:02:11.482 WARN  [53120] Text
    (host/system mit <quelle>)."""
    ts = line.get("ts")
    m = _CLOCK_RE.match(ts) if isinstance(ts, str) else None
    clock = "%s.%s" % (m.group(1), ((m.group(2) or "") + "000")[:3]) if m else str(ts)
    parts = ["#%s" % line.get("id"), clock, "%-5s" % str(line.get("level", "")).upper()]
    source = line.get("source")
    if source and source != "device":
        parts.append("<%s>" % source)
    if line.get("device_ms") is not None:
        parts.append("[%s]" % line["device_ms"])
    parts.append(str(line.get("text", "")))
    return " ".join(parts)


def dbgmon_reachable(url):
    """Antwortet der Monitor auf GET /api/status? Nur lesend, 0,5 s Verbindungs-Timeout."""
    try:
        dbgmon_request(url, "GET", "/api/status")
    except DbgmonError:
        return False
    return True


def monitor_dry_run(url, args):
    """--dry-run im Monitor-Modus bei laufendem debugMonitor: zeigen, was passieren wuerde.
    Nur lesende Anfragen; kein Port, keine Zeilen."""
    project, hint, start = dbgmon_project()
    say("Ziel: %s" % CONFIG["label"])
    say("debugMonitor: erreichbar unter %s - das Ziel oeffnet den Port nicht, sondern zeigt "
        "die Live-Zeilen des Projekts ueber die REST-API." % url)
    if args.port is not None or args.baud is not None:
        say("Hinweis: --port und --baud sind mit laufendem debugMonitor ohne Wirkung.")
    if project is None:
        say("Projekt: %s" % (hint or "keine %s ab %s" % (DBGMON_PROJECT_FILE, start)))
        say("Ohne Projekt endete das Ziel mit Fehler (Exit %d), ohne den Port zu oeffnen." % EXIT_ENV)
    else:
        say("Projekt: %s (%s) aus %s" % (project["name"], project["id"], project["path"]))
        answer, note = dbgmon_probe_project(url, project)
        if note:
            say(note)
        if answer is not None and isinstance(answer.get("project"), dict):
            for text in dbgmon_board_lines(answer["project"], None, False, "debugMonitor: "):
                say(text)
        say("Wuerde: GET /api/lines?project=%s&last=%d, danach alle %.1f s "
            "GET /api/lines?project=%s&after=<last_id> (nur lesend; Strg+C beendet)."
            % (project["id"], DBGMON_TAIL_LINES, DBGMON_POLL_S, project["id"]))
    say("Dry-Run: nichts gestartet, kein Port geoeffnet.")
    return 0


def dbgmon_stream_lines(url, project_id):
    """Zeilen des Projekts live ausgeben: zuerst die letzten DBGMON_TAIL_LINES, dann alle
    DBGMON_POLL_S Sekunden GET /api/lines?after=<last_id> (lueckenlos, s. spec_rest_zeilen).
    Endet mit Strg+C (Exit 0) oder, wenn der Monitor das Projekt nicht mehr kennt (Exit 1).
    Ist der Monitor kurz nicht erreichbar, wird eine Hinweiszeile ausgegeben und
    weiterversucht."""
    quoted = urllib.parse.quote(project_id, safe="")
    cursor = None
    unreachable = False
    try:
        while True:
            if cursor is None:
                query = "last=%d" % DBGMON_TAIL_LINES
            else:
                query = "after=%d&last=%d" % (cursor, DBGMON_POLL_LIMIT)
            try:
                answer = dbgmon_request(url, "GET", "/api/lines?project=%s&%s" % (quoted, query))
            except DbgmonHttpError as exc:
                if exc.status == 404:
                    say("FEHLER: Der debugMonitor kennt das Projekt nicht (mehr): %s" % exc)
                    return EXIT_ENV
                if not unreachable:
                    say("debugMonitor: %s - versuche es weiter (Strg+C beendet)." % exc)
                    unreachable = True
                time.sleep(DBGMON_POLL_S)
                continue
            except DbgmonError as exc:
                if not unreachable:
                    say("debugMonitor: nicht erreichbar (%s) - versuche es weiter (Strg+C beendet)." % exc)
                    unreachable = True
                time.sleep(DBGMON_POLL_S)
                continue
            if unreachable:
                say("debugMonitor: wieder erreichbar.")
                unreachable = False
            lines = answer.get("lines")
            if not isinstance(lines, list):
                lines = []
            for line in lines:
                if isinstance(line, dict):
                    text = dbgmon_format_line(line) + "\n"
                    try:
                        sys.stdout.write(text)
                    except UnicodeEncodeError:
                        enc = getattr(sys.stdout, "encoding", None) or "ascii"
                        sys.stdout.write(text.encode(enc, "replace").decode(enc, "replace"))
            sys.stdout.flush()
            if answer.get("truncated") is True and cursor is not None:
                say("debugMonitor: mehr als %d neue Zeilen auf einmal, aeltere uebersprungen."
                    % DBGMON_POLL_LIMIT)
            last_id = answer.get("last_id")
            if isinstance(last_id, int) and not isinstance(last_id, bool):
                cursor = last_id if cursor is None else max(cursor, last_id)
            time.sleep(DBGMON_POLL_S)
    except KeyboardInterrupt:
        say("Beendet (Strg+C).")
        return 0


def monitor_via_daemon(url, args):
    """Monitor-Modus bei laufendem debugMonitor: kein Port, Live-Zeilen ueber die REST-API.
    Exit-Code des Ziels."""
    project, hint, start = dbgmon_project()
    say("Ziel: %s" % CONFIG["label"])
    say("debugMonitor: erreichbar unter %s. Er haelt den Port; das Ziel oeffnet ihn nicht "
        "und zeigt stattdessen die Live-Zeilen des Projekts." % url)
    if args.port is not None or args.baud is not None:
        say("Hinweis: --port und --baud sind mit laufendem debugMonitor ohne Wirkung.")
    if project is None:
        if hint:
            say("FEHLER: %s" % hint)
        else:
            say("FEHLER: keine %s ab %s - ohne Projekt gibt es keine Zeilen zu zeigen." % (DBGMON_PROJECT_FILE, start))
        say("Abhilfe: 'dbgmon init' im Repo (legt die Datei an und macht das Projekt dem Monitor "
            "bekannt) oder 'dbgmon tail -f -p <Projekt>'.")
        return EXIT_ENV
    say("Projekt: %s (%s) aus %s" % (project["name"], project["id"], project["path"]))
    answer, note = dbgmon_probe_project(url, project)
    if answer is None or (note and answer.get("project") is None):
        say("FEHLER: %s" % (note or "debugMonitor antwortet nicht mehr."))
        return EXIT_ENV
    info = answer.get("project")
    if isinstance(info, dict):
        for text in dbgmon_board_lines(info, None, False, "debugMonitor: "):
            say(text)
    say("Beenden mit Strg+C")
    return dbgmon_stream_lines(url, project["id"])


def main(argv):
    parser, args = parse_args(argv)
    if MODE == "monitor":
        url, active = dbgmon_url()
        if active and dbgmon_reachable(url):
            if args.dry_run:
                return monitor_dry_run(url, args)
            return monitor_via_daemon(url, args)
    port, port_source = resolve_port(parser, args)
    if args.baud is not None:
        baud, baud_source = args.baud, "--baud"
    else:
        baud, baud_source = CONFIG["default_baud"], "Standard des Ziels"

    execroot = find_execroot()
    images = None
    if MODE == "flash":
        images = resolve_flash_images(execroot)
        cmd, files = build_flash(execroot, port, baud, images)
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
        if MODE == "flash":
            for line in dbgmon_dry_run_lines(port, baud, images, args.force_flash, args.local):
                say(line)
        else:
            _url, active = dbgmon_url()
            if active:
                say("debugMonitor: nicht erreichbar - es wuerde miniterm gestartet (der Port wird geoeffnet).")
            else:
                say("debugMonitor: abgeschaltet (DBGMON_URL=off) - es wuerde miniterm gestartet "
                    "(der Port wird geoeffnet).")
        say("Dry-Run: nichts gestartet, kein Port geoeffnet.")
        return 0
    if MODE == "monitor":
        say("Beenden mit Strg+]")
        rc = run(cmd)
        if rc != 0:
            dbgmon_monitor_hint(port)
        return rc
    return flash_main(cmd, port, baud, images, args)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
