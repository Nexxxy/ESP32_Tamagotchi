"""Flash- und Monitor-Ziele fuer die ESP32-Firmware (T9), ausfuehrbar mit "bz run".

esp32_flash
    Flasht die Dateien eines esp32_image-Ziels (Provider EspImageInfo; boot_app0.bin nur,
    wenn das Image sie hat, d. h. bei einer Partitionstabelle mit otadata) mit esptool,
    Aufruf wie PlatformIO "pio run -t upload" (platforms/espressif32/builder/main.py,
    upload_protocol esptool; Bilder aus FLASH_EXTRA_IMAGES in
    framework-arduinoespressif32/tools/platformio-build.py):

        <python> esptool.py --chip <chip> --port <PORT> --baud <baud>
                 --before <before> --after <after> write_flash -z
                 --flash_mode <mode> --flash_freq <freq> --flash_size <size>
                 <bootloader_offset> bootloader.bin <partitions_offset> partitions.bin
                 <boot_app0_offset> boot_app0.bin <app_offset> firmware.bin

    chip, flash_mode/-freq/-size, Offsets und Dateien kommen aus EspImageInfo (nicht hier
    hartkodiert). Laeuft der debugMonitor (REST-API, Adresse DBGMON_URL, sonst
    http://127.0.0.1:3333; DBGMON_URL=off schaltet ab) und kann er ueber den Daemon
    flashen (Projekt aus .dbgmon.json bekannt, Projekt-Objekt des Handshakes mit
    Schluessel "flash"), flasht der Daemon selbst mit seinem eigenen esptool (POST
    /api/flash; das Skript schickt die Parameter und zeigt den Fortschritt, nur
    Standardbibliothek). Sonst, oder mit --local, laeuft esptool wie oben und der
    Monitor gibt den Port vorher frei und uebernimmt ihn danach wieder (Flash-Hook im
    Skript; ohne Monitor nur eine Hinweiszeile). Das Projekt kommt aus .dbgmon.json (ab
    dem Workspace aufwaerts); damit greift der Flash-Schutz des Monitors: gehoert das
    Board einem anderen Projekt, flasht das Ziel nicht (Exit 5). Zusatzargumente nur
    hier: --force-flash (Board trotzdem uebernehmen; nur nach Rueckfrage beim Nutzer),
    --local (Daemon-Flash nicht benutzen).
    Attribute (Standard = Board nodemcu-32s wie bei PlatformIO):
        baud    460800          Board-JSON upload.speed (UPLOAD_SPEED); per --baud aenderbar
        before  "default_reset" main.py: board upload.before_reset, Standard default_reset
        after   "hard_reset"    main.py: board upload.after_reset, Standard hard_reset

esp32_monitor
    Laeuft der debugMonitor (REST-API, Adresse DBGMON_URL, sonst http://127.0.0.1:3333;
    DBGMON_URL=off schaltet ab), gehoert der Port ihm: Das Ziel oeffnet ihn dann nicht,
    sondern zeigt die Live-Zeilen des Projekts aus .dbgmon.json ueber GET /api/lines
    (wie "dbgmon tail -f", Strg+C beendet); --port und --baud sind dabei ohne Wirkung.
    Ohne laufenden Monitor serieller Monitor: pyserial miniterm aus dem PlatformIO-Python,

        <python> -m serial.tools.miniterm <PORT> <baud>

    ohne weitere Optionen (miniterm-Standard: 8N1, keine Flusssteuerung, DTR/RTS nicht
    erzwungen, wie "pio device monitor" ohne monitor_*-Optionen). Beenden mit Strg+]
    (miniterm-Standard, Menue mit Strg+T). Attribut:
        baud    115200   muss zu APP_SERIAL_BAUD in h/app_config.h passen (Serial.begin)

Gemeinsam (beide Regeln):
    Port: "--port COMn" nach "--" oder Umgebungsvariable ESP_PORT (setup.ps1 schreibt sie
    nach .env.local.ps1, wenn genau ein CH340-Adapter erkannt wird); ohne beides bricht
    das Ziel ab, es wird kein Port geraten (nicht noetig, wenn der debugMonitor laeuft und
    esp32_monitor nur seine Zeilen zeigt). Weitere Argumente: --baud N, --dry-run (gibt
    die aufgeloeste Kommandozeile aus und prueft die Dateien, startet nichts, oeffnet
    keinen Port; mit laufendem debugMonitor zeigt es zusaetzlich Projekt, Board und die
    Schritte, die ein echter Lauf ausfuehren wuerde, mit nur lesenden Anfragen), --help.
    Unbekannte Argumente sind ein Fehler.

        bz run //src:flash '--' --port COM3        (PowerShell: das -- quoten, s. bz.ps1)
        bz run //src:monitor '--' --dry-run

    Ohne Bash (Befund T2 a): Jede Regel schreibt zwei Dateien und fuehrt beim Bauen nichts
    aus (ctx.actions.write/expand_template):
        <name>.cmd   Starter, eine Zeile:  @"<python>" "%~dp0<name>.py" %*
                     (cmd.exe; LF-Zeilenende genuegt, belegt: Argumente und Exit-Code
                     kommen durch; der Starter hat keine Sprungmarken)
        <name>.py    aus tools/esp/flash_monitor.py.tpl, Konfiguration als JSON (CONFIG):
                     Argumente, Port, Pfadaufloesung, Pruefungen, Dry-Run, Start des
                     Werkzeugs als Kindprozess (Exit-Code wird durchgereicht).
    Der absolute Python-Pfad kommt aus EspToolsInfo (@esp_tools, ESP_PYTHON) und steht
    nur in diesen erzeugten Dateien unter _build, nicht in eingecheckten Dateien.

    Pfadaufloesung zur Laufzeit: Das Skript kennt die Execroot-relativen Pfade (File.path)
    von sich selbst, esptool.py und den Images und bestimmt den Execroot aus seinem
    eigenen, echten Ort (Gegenprobe eingebaut); Dateien aus @esp_tools liegen unter
    <output_base>/external/. Runfiles werden nicht benutzt (unter Windows ohne
    --windows_enable_symlinks gibt es davon nur das Manifest). Die Images und esptool
    stehen trotzdem in den Runfiles, damit "bz run" sie vorher baut.
"""

load("//tools/esp:image.bzl", "EspImageInfo", "EspToolsInfo")

# Erlaubte Werte fuer esptool --before/--after (esptool 4.5.1).
_BEFORE = ["default_reset", "usb_reset", "no_reset", "no_reset_no_sync"]
_AFTER = ["hard_reset", "soft_reset", "no_reset", "no_reset_stub"]

def _display_label(label):
    return "//%s:%s" % (label.package, label.name)

def _write_launcher(ctx, python, script):
    """Schreibt <name>.cmd und <name>.py; liefert die .cmd (ausfuehrbar)."""
    if "\"" in python:
        fail("%s: Python-Pfad enthaelt ein Anfuehrungszeichen: %s" % (ctx.label, python))
    cmd = ctx.actions.declare_file(ctx.label.name + ".cmd")

    # %~dp0 = Ordner der .cmd (mit abschliessendem Backslash); % im Pfad verdoppeln.
    ctx.actions.write(
        output = cmd,
        content = "@\"%s\" \"%%~dp0%s\" %%*\n" % (python.replace("%", "%%"), script.basename),
        is_executable = True,
    )
    return cmd

def _write_script(ctx, script, config):
    ctx.actions.expand_template(
        template = ctx.file._template,
        output = script,
        # JSON-Text als JSON-String: ist zugleich ein gueltiges Python-Stringliteral.
        substitutions = {"%{config}": json.encode(json.encode(config))},
    )

def _check_baud(ctx):
    if ctx.attr.baud <= 0:
        fail("%s: baud = %d ist keine gueltige Baudrate." % (ctx.label, ctx.attr.baud))

def _esp32_flash_impl(ctx):
    _check_baud(ctx)
    if ctx.attr.before not in _BEFORE:
        fail("%s: before = %r, erlaubt: %s" % (ctx.label, ctx.attr.before, ", ".join(_BEFORE)))
    if ctx.attr.after not in _AFTER:
        fail("%s: after = %r, erlaubt: %s" % (ctx.label, ctx.attr.after, ", ".join(_AFTER)))
    tools = ctx.attr._tools[EspToolsInfo]
    image = ctx.attr.image[EspImageInfo]

    # Reihenfolge wie PlatformIO: FLASH_EXTRA_IMAGES, dann die App.
    images = [
        (image.bootloader_offset, "bootloader.bin", image.bootloader),
        (image.partitions_offset, "partitions.bin", image.partitions),
    ]

    # boot_app0.bin only for tables with otadata (image.boot_app0 is None otherwise).
    if image.boot_app0:
        images.append((image.boot_app0_offset, "boot_app0.bin", image.boot_app0))
    images.append((image.app_offset, "firmware.bin", image.firmware))
    script = ctx.actions.declare_file(ctx.label.name + ".py")
    _write_script(ctx, script, {
        "mode": "flash",
        "label": _display_label(ctx.label),
        "python": tools.python,
        "script_path": script.path,
        "default_baud": ctx.attr.baud,
        "baud_note": ", Board upload.speed",
        "esptool": tools.esptool.path,
        "chip": image.chip,
        "before": ctx.attr.before,
        "after": ctx.attr.after,
        "flash_mode": image.flash_mode,
        "flash_freq": image.flash_freq,
        "flash_size": image.flash_size,
        "images": [[off, name, f.path] for off, name, f in images],
    })
    cmd = _write_launcher(ctx, tools.python, script)
    return [DefaultInfo(
        executable = cmd,
        files = depset([cmd, script]),
        runfiles = ctx.runfiles(
            files = [script] + [f for _off, _name, f in images],
            transitive_files = tools.esptool_files,
        ),
    )]

esp32_flash = rule(
    implementation = _esp32_flash_impl,
    executable = True,
    doc = "bz run: flasht die Images eines esp32_image-Ziels: ueber den debugMonitor-Daemon, wenn er das kann, sonst mit esptool write_flash wie PlatformIO.",
    attrs = {
        "image": attr.label(
            providers = [EspImageInfo],
            mandatory = True,
            doc = "esp32_image-Ziel; liefert Dateien, Offsets und Flash-Parameter.",
        ),
        "baud": attr.int(default = 460800, doc = "Standard-Baudrate (Board upload.speed); --baud ueberschreibt."),
        "before": attr.string(default = "default_reset", doc = "esptool --before (Board upload.before_reset)."),
        "after": attr.string(default = "hard_reset", doc = "esptool --after (Board upload.after_reset)."),
        "_template": attr.label(
            default = "//tools/esp:flash_monitor.py.tpl",
            allow_single_file = True,
        ),
        "_tools": attr.label(
            default = "@esp_tools//:tools",
            providers = [EspToolsInfo],
        ),
    },
)

def _esp32_monitor_impl(ctx):
    _check_baud(ctx)
    tools = ctx.attr._tools[EspToolsInfo]
    script = ctx.actions.declare_file(ctx.label.name + ".py")
    _write_script(ctx, script, {
        "mode": "monitor",
        "label": _display_label(ctx.label),
        "python": tools.python,
        "script_path": script.path,
        "default_baud": ctx.attr.baud,
        "baud_note": ", passend zu APP_SERIAL_BAUD in h/app_config.h",
        "module": "serial.tools.miniterm",
    })
    cmd = _write_launcher(ctx, tools.python, script)
    return [DefaultInfo(
        executable = cmd,
        files = depset([cmd, script]),
        runfiles = ctx.runfiles(files = [script]),
    )]

esp32_monitor = rule(
    implementation = _esp32_monitor_impl,
    executable = True,
    doc = "bz run: Live-Zeilen ueber den debugMonitor, wenn er laeuft; sonst serieller Monitor (pyserial miniterm aus dem PlatformIO-Python).",
    attrs = {
        "baud": attr.int(
            default = 115200,
            doc = "Standard-Baudrate; muss zu APP_SERIAL_BAUD in h/app_config.h passen. --baud ueberschreibt.",
        ),
        "_template": attr.label(
            default = "//tools/esp:flash_monitor.py.tpl",
            allow_single_file = True,
        ),
        "_tools": attr.label(
            default = "@esp_tools//:tools",
            providers = [EspToolsInfo],
        ),
    },
)
