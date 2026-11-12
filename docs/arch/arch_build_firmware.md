---
type: arch
topic: build
status: aktuell
---

# Architektur Build: Firmware, Images, Flash und Monitor

Wie aus `src/` und `h/` die Firmware und die vier Flash-Images entstehen und wie
sie auf das Board kommen: die Link-Regel `esp32_link`, die Image-Regel
`esp32_image`, die Ziele `//src:flash` und `//src:monitor`, die Prüfung gegen die
PlatformIO-Referenz. Hub: [[arch_build]]. Verbindliche Regeln: [[spec_build]];
Bedienung: [[howto_build_flash]]. Das Warum steht in [[decisions]], Messungen in
[[research_build_firmware]] und [[research_build_betrieb]].

## Ziele in `src/` und `h/`

| Ziel | Regel | Ergebnis |
|---|---|---|
| `//h:headers` | `idf_headers` | `h/*.h` als `-Ih`; plattformneutral |
| `//src:app` | `cc_library` | eigene Quellen (`main.cpp`), `copts = -std=gnu++17`, hängt an `//h:headers` und `//libs/arduino_esp32` |
| `//src:firmware` | `esp32_link` | `bazel-bin/src/firmware.elf` und `firmware.map` |
| `//src:image` | `esp32_image` | `bazel-bin/src/image/{bootloader,partitions,boot_app0,firmware}.bin` |
| `//src:flash` | `esp32_flash` | Starter zum Flashen (nur mit `bz run`) |
| `//src:monitor` | `esp32_monitor` | Starter für den seriellen Monitor (nur mit `bz run`) |

Alle Ziele außer `//h:headers` tragen `target_compatible_with =
["//platforms:mcu_esp32"]`. `src/main.cpp` ist ein Arduino-Sketch (`setup()` und
`loop()`), der `h/app_config.h` (`APP_SERIAL_BAUD`, `APP_GREETING`) einbindet:
Er öffnet die serielle Schnittstelle mit `APP_SERIAL_BAUD` und gibt im
Sekundentakt `Hello ESP32 NodeMCU #<Zähler>` aus. Firmware-Deklaration und
`cc_library` sind getrennte Ziele (kein Makro, das beides verbindet).

## Link-Regel `esp32_link`

`tools/esp/firmware.bzl` linkt die Objekte der direkten Abhängigkeiten mit dem
Core und dem SDK. Statt `cc_binary`, weil `cc_binary` die SDK-Gruppe vor die
Objekte und Archive der Abhängigen stellt. Die Regel baut die Befehlszeile
selbst, mit dem Treiber `g++` und den Basis-Flags der `cc_toolchain`, in dieser
Reihenfolge:

1. Basis-Flags der Toolchain mit `-Wl,--cref` unmittelbar vor
   `-Wl,--gc-sections` (fehlt `--gc-sections` oder steht `--cref` schon da,
   bricht die Analyse ab);
2. `IdfLinkInfo.head_flags` (`--wrap`, `--undefined`, `-T`, `-u`), mit den
   `-u`-Symbolen der Abhängigen (Core: `_Z5setupv`, `_Z4loopv`) hinter dem ersten
   SDK-`-u`;
3. `-Wl,-Map=<name>.map`;
4. die Objekte der direkten Abhängigkeiten (`main.o` steht damit direkt auf der
   Zeile);
5. `IdfLinkInfo.search_flags` (`-L`);
6. `-Wl,--start-group`, die statischen Archive der übrigen Abhängigkeiten in
   `linker_inputs`-Reihenfolge (zuerst `libFrameworkArduino.a`), die `-l`-Liste
   des SDK wörtlich, `-Wl,--end-group`.

Die Regel sammelt über `CcInfo` ein; den `linker_input` des SDK überspringt sie,
seine Flags kommen aus `IdfLinkInfo` (Attribut `sdk`, Standard
`//libs/pIO-IDF:sdk`). `linkopts` außer `-u` weist sie ab. Eine Param-Datei
entsteht nur, wenn Bazel die Zeile für zu lang hält. Ausgaben: `<name>.elf` und
`<name>.map`; der Provider **`EspFirmwareInfo`** trägt die Felder `elf` und `map`.

## Image-Regel `esp32_image`

`tools/esp/image.bzl` erzeugt aus dem Firmware-ELF und dem Bootloader-ELF des SDK
vier Dateien in `<paket>/<zielname>/` (feste Namen):

| Datei | Entsteht durch |
|---|---|
| `bootloader.bin` | `esptool.py elf2image` aus `bootloader_dio_40m.elf` |
| `partitions.bin` | `gen_esp32part.py -q` aus der Partitionstabelle (Standard: `default.csv` des Frameworks) |
| `boot_app0.bin` | Symlink-Aktion auf die fertige Datei des Frameworks (Windows ohne `--windows_enable_symlinks`: Kopie) |
| `firmware.bin` | `esptool.py elf2image` mit `--elf-sha256-offset` aus dem Firmware-ELF |

Die Befehlszeilen entsprechen denen von PlatformIO (gleiche Argumente in gleicher
Reihenfolge); das Python läuft direkt als Programm der Aktion
(`ctx.actions.run`), ohne Bash. Python, `esptool.py`, `gen_esp32part.py`,
`default.csv` und `boot_app0.bin` kommen aus `@esp_tools`
([[arch_build_toolchain]]).

Board-Werte und Offsets sind Attribute mit den Standardwerten des Boards
`nodemcu-32s`; der Kopfkommentar der Regel nennt die Herkunft jedes Werts und was
bei einem anderen Board zu ändern ist:

| Attribut | Standard |
|---|---|
| `chip`, `flash_mode`, `flash_freq`, `flash_size` | `esp32`, `dio`, `40m`, `4MB` |
| `bootloader_offset`, `partitions_offset`, `boot_app0_offset`, `app_offset` | `0x1000`, `0x8000`, `0xe000`, `0x10000` |
| `elf_sha256_offset` | `0xb0` |
| `bootloader_elf`, `partition_table` | `//libs/pIO-IDF:bootloader`, `@esp_tools//:partitions/default.csv` |

Ein anderer Flash-Modus oder -Takt braucht den passenden Bootloader-ELF (das
SDK-Paket enthält nur `dio`/`40m`), ein anderer Chip andere Offsets, ein eigenes
SDK und eine eigene Toolchain. Die Offsets und Flash-Parameter gehen nur in den
Provider **`EspImageInfo`** (`bootloader`, `partitions`, `boot_app0`, `firmware`
als Dateien, dazu die vier Offsets, `chip`, `flash_mode`, `flash_freq`,
`flash_size`); die Image-Dateien selbst hängen nicht von den Offsets ab.
**`EspToolsInfo`** (aus `@esp_tools`) trägt `python` (absoluter Pfad),
`esptool`, `esptool_files` und `gen_esp32part`.

## Flash und Monitor

`tools/esp/flash.bzl` definiert `esp32_flash` und `esp32_monitor`; beide laufen
über `bz run`. Beim Bauen wird nichts ausgeführt. Jedes Ziel schreibt zwei
Dateien: `<name>.cmd` (Starter für `cmd.exe`, eine Zeile `@"<python>"
"%~dp0<name>.py" %*`) und `<name>.py` (aus `tools/esp/flash_monitor.py.tpl`;
argparse, nur Standardbibliothek, ASCII-Meldungen; die Konfiguration steht als
JSON im Skript). Der Python-Pfad steht nur in diesen erzeugten Dateien unter
`_build`.

**Pfadauflösung zur Laufzeit:** Das Skript bestimmt den Execroot aus seinem echten
Ort (`realpath`, so viele Ebenen hoch, wie sein Pfad Teile hat, mit Gegenprobe).
Dateien aus `@esp_tools` liegen unter `<output_base>\external`, ersatzweise unter
`<execroot>\external`. Runfiles werden nicht benutzt; die Images und `esptool`
stehen trotzdem in den Runfiles, damit `bz run` sie zuerst baut.

**`esp32_flash`** (Attribute `image`, `baud` 460800, `before` `default_reset`,
`after` `hard_reset`) ruft esptool wie PlatformIO auf:

```
<python> esptool.py --chip <chip> --port <PORT> --baud <baud>
         --before <before> --after <after> write_flash -z
         --flash_mode <mode> --flash_freq <freq> --flash_size <size>
         <off> bootloader.bin <off> partitions.bin <off> boot_app0.bin <off> firmware.bin
```

Chip, Flash-Parameter, Offsets und Dateien kommen aus `EspImageInfo`.

**`esp32_monitor`** (Attribut `baud` 115200) startet `<python> -m
serial.tools.miniterm <PORT> <baud>` (pyserial aus dem PlatformIO-Python; 8N1,
keine Flusssteuerung). Die Baudrate muss zu `APP_SERIAL_BAUD` in `h/app_config.h`
passen. Beenden mit Strg+].

**Argumente beider Ziele** (alles andere ist ein Fehler mit Hilfetext):

| Argument | Wirkung |
|---|---|
| `--port COMn` | serieller Port (nur `COMn`, auch kleingeschrieben) |
| `--baud N` | Baudrate (positive ganze Zahl) |
| `--dry-run` | gibt die aufgelöste Kommandozeile aus, prüft die Dateien, startet nichts und öffnet keinen Port |
| `-h`, `--help` | Hilfe |

Der Port kommt aus `--port`, sonst aus der Umgebungsvariable `ESP_PORT`; fehlt
beides, bricht das Ziel mit Hinweis ab. Ein Port wird nie geraten. Exit-Codes: 2 =
Bedienfehler, 1 = fehlende Datei oder Umgebung, sonst der Exit-Code von esptool
bzw. miniterm. Der Port ist exklusiv: Ein offener Monitor blockiert das Flashen.

## Prüfung gegen die Referenz

`tools/ps/verify-image.ps1` (Parameter `-BinDir`, Standard `bazel-bin\src\image`;
`-Strict`; schreibt nichts) vergleicht die Images mit dem PlatformIO-Referenzpaket
`tools/ref-pio/`:

- `bootloader.bin`, `partitions.bin` und `boot_app0.bin` exakt (SHA-256 und Größe)
  gegen `tools/ref-pio/artifacts/sha256.txt`;
- `firmware.bin` mit Maske gegen den Golden-Hash in
  `tools/ref-pio/artifacts/firmware_masked_sha256.txt`: Vor dem Hashen werden die
  Bytes `[0xb0,0xd0)` (SHA-256 des ELF) und die letzten 33 Bytes (Prüfsummenbyte und
  angehängter Image-Hash) auf null gesetzt.

Exit 1 bei Abweichung einer der drei exakten Dateien, einer fehlenden Datei oder
unlesbarer Referenz; weicht nur `firmware.bin` ab, warnt das Skript mit Hinweis
auf den Framework-Pfad und endet mit Exit 0, mit `-Strict` mit Exit 1. Der
Golden-Hash gilt nur für einen Build mit dem Framework-Pfad der Referenz
(`C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32`) und dem
Referenz-Sketch als `src/main.cpp`.

`tools/ref-pio/` enthält `README.txt` (Herkunft, Platzhalter, Neu-Erzeugung),
`project/` (PlatformIO-Projekt), `flags/`, `lists/` und `artifacts/`
(normalisierte Textdateien mit Flags, Listen und Hashes, Platzhalter statt
Rechnerpfaden) sowie `scripts/`. Binärdateien und Rohlogs liegen nicht im Repo.
