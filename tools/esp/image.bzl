"""Image-Regeln fuer die ESP32-Firmware (T8): die vier Dateien, die PlatformIO flasht.

esp32_image
    Erzeugt aus dem Firmware-ELF (esp32_link, EspFirmwareInfo) und dem Bootloader-ELF
    des SDK die Dateien

        <paket>/<name>/bootloader.bin   esptool elf2image aus bootloader_dio_40m.elf
        <paket>/<name>/partitions.bin   gen_esp32part.py aus der Partitionstabelle (CSV)
        <paket>/<name>/boot_app0.bin    nur wenn das Attribut boot_app0 gesetzt ist: Kopie
                                        aus dem Framework (fertige Datei, otadata-Inhalt)
        <paket>/<name>/firmware.bin     esptool elf2image aus dem Firmware-ELF

    Feste Dateinamen in einem Unterordner mit dem Namen des Ziels, z. B. fuer //src:image
    bazel-bin/src/image/firmware.bin. So bleiben die Namen gleich wie bei PlatformIO und
    mehrere Image-Ziele in einem Paket kommen sich nicht in die Quere.

    Befehlszeilen wie PlatformIO (tools/ref-pio/flags/bootloader_cmd.txt,
    esptool_elf2image.txt, partitions_cmd.txt), gleiche Argumente in gleicher
    Reihenfolge, nur die Pfade sind andere:

        <python> esptool.py --chip esp32 elf2image --flash_mode dio --flash_freq 40m
                 --flash_size 4MB -o <out>/bootloader.bin <bootloader_dio_40m.elf>
        <python> gen_esp32part.py -q <default.csv> <out>/partitions.bin
        <python> esptool.py --chip esp32 elf2image --flash_mode dio --flash_freq 40m
                 --flash_size 4MB --elf-sha256-offset 0xb0 -o <out>/firmware.bin <elf>

    Python laeuft direkt als Programm der Aktion (ctx.actions.run, kein Bash, Befund T2 a);
    Python, esptool.py, gen_esp32part.py (und, falls gesetzt, boot_app0.bin) kommen aus dem
    Repo @esp_tools (tools/esp/esp_tools.bzl, Versionen gegen tools/pio-pins.yaml
    geprueft). Die Partitionstabelle ist das Attribut partition_table: //src:image nimmt
    die eigene //tools/esp:partitions.csv (ohne OTA, ohne otadata); ohne Angabe gilt die
    default.csv des Frameworks. Der Bootloader-ELF kommt aus dem SDK-Paket
    (//libs/pIO-IDF:bootloader).

    Board-Parameter (Standardwerte = Board nodemcu-32s, wie PlatformIO sie einsetzt):
        chip        "esp32"     Board-JSON build.mcu (platforms/espressif32/boards/nodemcu-32s.json)
        flash_mode  "dio"       Board-JSON build.flash_mode
        flash_freq  "40m"       Board-JSON build.f_flash 40000000L
        flash_size  "4MB"       Board-JSON upload.flash_size
        bootloader_offset "0x1000"  framework tools/platformio-build.py (esp32/esp32s2: 0x1000)
        partitions_offset "0x8000"  framework tools/platformio-build.py
        boot_app0_offset  "0xe000"  framework tools/platformio-build.py (= otadata in default.csv);
                                    nur wirksam, wenn das Attribut boot_app0 gesetzt ist
        app_offset        "0x10000" platforms/espressif32/builder/main.py ESP32_APP_OFFSET
                                    (= app0 in default.csv, factory in tools/esp/partitions.csv)
        elf_sha256_offset "0xb0"    framework tools/platformio-build.py (Lage von
                                    app_elf_sha256 im App-Deskriptor)
    Anderes Board: chip/flash_mode/flash_freq/flash_size aus dessen Board-JSON setzen.
    Ein anderer Flash-Modus/-Takt braucht auch den passenden Bootloader-ELF
    (bootloader_<modus>_<takt>.elf; das SDK-Paket enthaelt nur dio/40m, E24). Ein anderer
    Chip (z. B. esp32s3) braucht andere Offsets (Bootloader 0x0), eigenes SDK und eigene
    Toolchain. Eine andere Partitionstabelle (Attribut partition_table) kann die App und
    otadata verschieben: app_offset und (falls boot_app0 gesetzt) boot_app0_offset dann
    passend setzen. Eine Tabelle ohne otadata braucht kein boot_app0.bin: Attribut
    boot_app0 weglassen, dann gibt es die Datei nicht und das Flash-Ziel schreibt sie nicht.

    Die Offsets und Flash-Parameter gehen nur in den Provider EspImageInfo (fuer das
    Flash-Ziel, T9); die Images selbst haengen nicht von den Offsets ab.

    Reproduzierbarkeit: bootloader.bin, partitions.bin (mit der default.csv des Frameworks)
    und boot_app0.bin sind pfadunabhaengig und byte-gleich zur Referenz; mit der eigenen CSV
    gilt das fuer bootloader.bin, und partitions.bin ist reproduzierbar aus der CSV. firmware.bin enthaelt bei 0xb0..0xcf den
    SHA-256 des ELF (--elf-sha256-offset) und am Ende Pruefsummenbyte und Image-Hash; das
    ELF unterscheidet sich von PlatformIO nur in DWARF, darum weichen genau diese 65 Bytes
    ab (Pruefung: tools/ps/verify-image.ps1).

esp_tools_info
    Hilfsregel fuer das erzeugte Repo @esp_tools (Vorlage esp_tools_repo.BUILD.tpl):
    buendelt Python-Pfad und Werkzeugdateien im Provider EspToolsInfo.
"""

load("//tools/esp:firmware.bzl", "EspFirmwareInfo")

EspToolsInfo = provider(
    doc = "Werkzeuge fuer die Image-Regeln (aus @esp_tools).",
    fields = {
        "python": "string: absoluter Pfad des PlatformIO-Python (ESP_PYTHON).",
        "esptool": "File: esptool.py.",
        "esptool_files": "depset[File]: esptool.py samt Paket esptool (Eingaben der Aktion).",
        "gen_esp32part": "File: gen_esp32part.py des Frameworks.",
    },
)

EspImageInfo = provider(
    doc = "Ergebnis von esp32_image (Eingabe fuer das Flash-Ziel, T9).",
    fields = {
        "bootloader": "File: bootloader.bin.",
        "partitions": "File: partitions.bin.",
        "boot_app0": "File: boot_app0.bin, oder None (Tabelle ohne otadata).",
        "firmware": "File: firmware.bin.",
        "bootloader_offset": "string: Flash-Offset von bootloader.bin (z. B. \"0x1000\").",
        "partitions_offset": "string: Flash-Offset von partitions.bin.",
        "boot_app0_offset": "string: Flash-Offset von boot_app0.bin (nur mit boot_app0).",
        "app_offset": "string: Flash-Offset von firmware.bin.",
        "chip": "string: --chip fuer esptool.",
        "flash_mode": "string: --flash_mode.",
        "flash_freq": "string: --flash_freq.",
        "flash_size": "string: --flash_size.",
    },
)

def _esp_tools_info_impl(ctx):
    return [EspToolsInfo(
        python = ctx.attr.python,
        esptool = ctx.file.esptool,
        esptool_files = depset([ctx.file.esptool] + ctx.files.esptool_files),
        gen_esp32part = ctx.file.gen_esp32part,
    )]

esp_tools_info = rule(
    implementation = _esp_tools_info_impl,
    doc = "Nur fuer @esp_tools: Python-Pfad und Werkzeugdateien als EspToolsInfo.",
    attrs = {
        "esptool": attr.label(allow_single_file = [".py"], mandatory = True),
        "esptool_files": attr.label_list(allow_files = True),
        "gen_esp32part": attr.label(allow_single_file = [".py"], mandatory = True),
        "python": attr.string(mandatory = True),
    },
    provides = [EspToolsInfo],
)

_HEX = "0123456789abcdefABCDEF"

def _check_hex(ctx, name):
    value = getattr(ctx.attr, name)
    digits = value[2:] if value.startswith("0x") else ""
    if digits == "" or not all([c in _HEX for c in digits.elems()]):
        fail("esp32_image %s: %s = %r ist kein Hex-Offset der Form 0x..." % (ctx.label, name, value))
    return value

def _single_file(ctx, attr_name, hint):
    files = getattr(ctx.files, attr_name)
    if len(files) != 1:
        fail("esp32_image %s: %s liefert %d Dateien statt genau einer. %s" % (ctx.label, attr_name, len(files), hint))
    return files[0]

def _esp32_image_impl(ctx):
    tools = ctx.attr._tools[EspToolsInfo]
    elf = ctx.attr.firmware[EspFirmwareInfo].elf
    bootloader_elf = _single_file(
        ctx,
        "bootloader_elf",
        "Fehlt die SDK-Kopie (libs/pIO-IDF/bin/bootloader_dio_40m.elf), setup.ps1 ausfuehren.",
    )
    partition_csv = _single_file(ctx, "partition_table", "Erwartet: genau eine CSV-Datei.")
    boot_app0_src = ctx.file.boot_app0  # None without the boot_app0 attribute

    offsets = {n: _check_hex(ctx, n) for n in [
        "bootloader_offset",
        "partitions_offset",
        "boot_app0_offset",
        "app_offset",
        "elf_sha256_offset",
    ]}

    def out(name):
        return ctx.actions.declare_file(ctx.label.name + "/" + name)

    bootloader_bin = out("bootloader.bin")
    partitions_bin = out("partitions.bin")
    boot_app0_bin = out("boot_app0.bin") if boot_app0_src else None
    firmware_bin = out("firmware.bin")

    # Gemeinsamer Teil der elf2image-Zeilen, Reihenfolge wie PlatformIO.
    elf2image = [
        "--chip",
        ctx.attr.chip,
        "elf2image",
        "--flash_mode",
        ctx.attr.flash_mode,
        "--flash_freq",
        ctx.attr.flash_freq,
        "--flash_size",
        ctx.attr.flash_size,
    ]

    # bootloader.bin
    args = ctx.actions.args()
    args.add(tools.esptool)
    args.add_all(elf2image)
    args.add("-o", bootloader_bin)
    args.add(bootloader_elf)
    ctx.actions.run(
        executable = tools.python,
        arguments = [args],
        inputs = depset([bootloader_elf], transitive = [tools.esptool_files]),
        outputs = [bootloader_bin],
        mnemonic = "EspBootloaderImage",
        progress_message = "esptool elf2image %{output}",
    )

    # partitions.bin
    args = ctx.actions.args()
    args.add(tools.gen_esp32part)
    args.add("-q")
    args.add(partition_csv)
    args.add(partitions_bin)
    ctx.actions.run(
        executable = tools.python,
        arguments = [args],
        inputs = [tools.gen_esp32part, partition_csv],
        outputs = [partitions_bin],
        mnemonic = "EspPartitionTable",
        progress_message = "gen_esp32part %{output}",
    )

    # boot_app0.bin: fertige Datei aus dem Framework. Unter Windows ohne
    # --windows_enable_symlinks legt Bazel dafuer eine Kopie an (Befund T2 b).
    # Only with the boot_app0 attribute (partition table with otadata).
    if boot_app0_src:
        ctx.actions.symlink(
            output = boot_app0_bin,
            target_file = boot_app0_src,
            progress_message = "boot_app0 %{output}",
        )

    # firmware.bin
    args = ctx.actions.args()
    args.add(tools.esptool)
    args.add_all(elf2image)
    args.add("--elf-sha256-offset", offsets["elf_sha256_offset"])
    args.add("-o", firmware_bin)
    args.add(elf)
    ctx.actions.run(
        executable = tools.python,
        arguments = [args],
        inputs = depset([elf], transitive = [tools.esptool_files]),
        outputs = [firmware_bin],
        mnemonic = "EspFirmwareImage",
        progress_message = "esptool elf2image %{output}",
    )

    return [
        DefaultInfo(files = depset(
            [bootloader_bin, partitions_bin, firmware_bin] + ([boot_app0_bin] if boot_app0_bin else []),
        )),
        EspImageInfo(
            bootloader = bootloader_bin,
            partitions = partitions_bin,
            boot_app0 = boot_app0_bin,  # None without the boot_app0 attribute
            firmware = firmware_bin,
            bootloader_offset = offsets["bootloader_offset"],
            partitions_offset = offsets["partitions_offset"],
            boot_app0_offset = offsets["boot_app0_offset"],
            app_offset = offsets["app_offset"],
            chip = ctx.attr.chip,
            flash_mode = ctx.attr.flash_mode,
            flash_freq = ctx.attr.flash_freq,
            flash_size = ctx.attr.flash_size,
        ),
    ]

esp32_image = rule(
    implementation = _esp32_image_impl,
    doc = "bootloader.bin, partitions.bin, firmware.bin und optional boot_app0.bin wie PlatformIO (Ordner <name>/).",
    attrs = {
        "firmware": attr.label(
            providers = [EspFirmwareInfo],
            mandatory = True,
            doc = "Firmware-Ziel (esp32_link); dessen ELF wird zu firmware.bin.",
        ),
        "bootloader_elf": attr.label(
            default = "//libs/pIO-IDF:bootloader",
            allow_files = [".elf"],
            doc = "Bootloader-ELF des SDK (genau eine Datei), passend zu flash_mode/flash_freq.",
        ),
        "partition_table": attr.label(
            default = "@esp_tools//:partitions/default.csv",
            allow_files = [".csv"],
            doc = "Partitionstabelle (CSV). Standard: default.csv des Frameworks; eigene CSV per Label.",
        ),
        "chip": attr.string(default = "esp32", doc = "esptool --chip."),
        "flash_mode": attr.string(default = "dio", doc = "esptool --flash_mode."),
        "flash_freq": attr.string(default = "40m", doc = "esptool --flash_freq."),
        "flash_size": attr.string(default = "4MB", doc = "esptool --flash_size."),
        "bootloader_offset": attr.string(default = "0x1000", doc = "Flash-Offset bootloader.bin."),
        "partitions_offset": attr.string(default = "0x8000", doc = "Flash-Offset partitions.bin."),
        "boot_app0_offset": attr.string(default = "0xe000", doc = "Flash-Offset boot_app0.bin (otadata); nur mit boot_app0."),
        "app_offset": attr.string(default = "0x10000", doc = "Flash-Offset firmware.bin (app0 bzw. factory)."),
        "elf_sha256_offset": attr.string(default = "0xb0", doc = "esptool --elf-sha256-offset fuer firmware.bin."),
        "boot_app0": attr.label(
            allow_single_file = True,
            doc = "Optional: boot_app0.bin (Inhalt der otadata-Partition), z. B. @esp_tools//:partitions/boot_app0.bin. Ohne Angabe gibt es keine boot_app0.bin (Tabelle ohne otadata, der Bootloader startet factory).",
        ),
        "_tools": attr.label(
            default = "@esp_tools//:tools",
            providers = [EspToolsInfo],
        ),
    },
    provides = [EspImageInfo],
)
