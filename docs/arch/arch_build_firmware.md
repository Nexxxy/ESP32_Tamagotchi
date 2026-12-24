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
| `//src:app` | `cc_library` | eigene Quellen (`main.cpp`, `app.cpp`, `gameplay.cpp`, `minigame_run.cpp`, `timekeeping.cpp`, `commands.cpp`), `copts = -std=gnu++17`, hängt an `//h:headers`, `//libs/arduino_esp32`, dem Logger `//libs/NexLogMonitor` ([[arch_build_libs#Logging-Libs]]), der Zeit-Lib `//libs/WorldTime` mit `:esp32` ([[arch_build_libs#WorldTime]]), `@local_config//:config` (WLAN-Einstellung, [[arch_build_umgebung#Lokale Einstellungen je Rechner]]) und den eigenen Modulen `//src/core/sched`, `//src/core/cmdline`, `//src/core/minigame` mit `:registry`, `:session` und `:stage` (die Liste der Spiele zieht `//src/minigames/…` nach, [[arch_minigame]]), `//src/visu` (bringt `//libs/LUXEL`, [[arch_visu]]) und `//src/hal` (mit `//src/core/input`, `//src/core/cmdline`, `//libs/WorldTime`, `@local_config//:config`, [[arch_firmware]]) |
| `//src:firmware` | `esp32_link` | `bazel-bin/src/firmware.elf` und `firmware.map` |
| `//src:image` | `esp32_image` | `bazel-bin/src/image/{bootloader,partitions,firmware}.bin`, mit der eigenen Partitionstabelle `//tools/esp:partitions.csv` ohne `boot_app0.bin` ([[#Partitionstabelle]]) |
| `//src:flash` | `esp32_flash` | Starter zum Flashen (nur mit `bz run`) |
| `//src:monitor` | `esp32_monitor` | Starter für den seriellen Monitor (nur mit `bz run`) |

Alle Ziele außer `//h:headers` tragen `target_compatible_with =
["//platforms:mcu_esp32"]`. `src/main.cpp` ist ein Arduino-Sketch (`setup()` und
`loop()`), der nur `app::boot()` bzw. `app::run()` aus `src/app.cpp` ruft. Die
Verdrahtung ([[arch_firmware]]) öffnet die serielle Schnittstelle mit
`APP_SERIAL_BAUD` aus `h/app_config.h`, übergibt sie mit
`Log::setGlobalOutputDev(&Serial)` an NexLogMonitor (das schreibt den Boot-Marker
`#NEXLOG BOOT reason=… project=<id>`), startet Display, Zeit (erster Abgleich), serielle
Befehle, Timer, Tasten und den Spielablauf (Ei wählen, Zimmer) und loggt je Minute
wacher Zeit eine Zeile `health: …` ([[arch_firmware_log]]). Die Firmware loggt nur über
NexLogMonitor, nie per `Serial.print`. Firmware-Deklaration und `cc_library` sind
getrennte Ziele (kein Makro, das beides verbindet).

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
drei Dateien in `<paket>/<zielname>/` (feste Namen), mit gesetztem Attribut
`boot_app0` eine vierte:

| Datei | Entsteht durch |
|---|---|
| `bootloader.bin` | `esptool.py elf2image` aus `bootloader_dio_40m.elf` |
| `partitions.bin` | `gen_esp32part.py -q` aus der Partitionstabelle (Attribut `partition_table`; Standard: `default.csv` des Frameworks) |
| `boot_app0.bin` | nur mit Attribut `boot_app0`: Symlink-Aktion auf die fertige Datei (Inhalt der `otadata`-Partition; Windows ohne `--windows_enable_symlinks`: Kopie) |
| `firmware.bin` | `esptool.py elf2image` mit `--elf-sha256-offset` aus dem Firmware-ELF |

Die Befehlszeilen entsprechen denen von PlatformIO (gleiche Argumente in gleicher
Reihenfolge); das Python läuft direkt als Programm der Aktion
(`ctx.actions.run`), ohne Bash. Python, `esptool.py`, `gen_esp32part.py` und die
Standard-`default.csv` kommen aus `@esp_tools` ([[arch_build_toolchain]]).

### Partitionstabelle

`//src:image` setzt `partition_table = "//tools/esp:partitions.csv"` (eigene CSV,
von `tools/esp/BUILD.bazel` exportiert) und lässt `boot_app0` weg. Die Tabelle hat
keine OTA-Aufteilung:

| Name | Typ / Subtyp | Offset | Größe | Zweck |
|---|---|---|---|---|
| `nvs` | `data` / `nvs` | `0x9000` | `0x5000` (20 KB) | Spielstand und Einstellungen; belegt sind die WLAN-Zugangsdaten (Namespace `wlan`, [[arch_wlan#Zugangsdaten]]), der Boot-Zähler (Namespace `system`, [[arch_firmware#System-Modul]]) sowie Spielstand und gewählter Grad (Namespace `game`, [[arch_spielablauf_speicher#Spielstand]]) |
| `factory` | `app` / `factory` | `0x10000` | `0x3A0000` (3712 KB) | die einzige App |
| `log` | `data` / `0x40` | `0x3B0000` | `0x40000` (256 KB) | Rohpartition für den Ereignis-Ring (Vorhaben „Firmware-Architektur“ in [[todo]]), noch ungenutzt |
| `coredump` | `data` / `coredump` | `0x3F0000` | `0x10000` (64 KB) | Coredump im Flash |

Ohne `otadata` startet der Bootloader die `factory`-App; ein Rest in dem Bereich bei
`0xe000` wird ignoriert. Das Flashen löscht nur die geschriebenen Bereiche, andere
Partitionen behalten ihren Inhalt: `log` ist nicht als gelöscht anzunehmen (der
Ring prüft Kopf und Magic selbst, Vorhaben „Firmware-Architektur“ in [[todo]]). `nvs` liegt wie in der
`default.csv` des Frameworks an `0x9000`.

Board-Werte und Offsets sind Attribute mit den Standardwerten des Boards
`nodemcu-32s`; der Kopfkommentar der Regel nennt die Herkunft jedes Werts und was
bei einem anderen Board zu ändern ist:

| Attribut | Standard |
|---|---|
| `chip`, `flash_mode`, `flash_freq`, `flash_size` | `esp32`, `dio`, `40m`, `4MB` |
| `bootloader_offset`, `partitions_offset`, `boot_app0_offset`, `app_offset` | `0x1000`, `0x8000`, `0xe000`, `0x10000`; `boot_app0_offset` wirkt nur mit `boot_app0` |
| `elf_sha256_offset` | `0xb0` |
| `bootloader_elf`, `partition_table` | `//libs/pIO-IDF:bootloader`, `@esp_tools//:partitions/default.csv` |
| `boot_app0` | kein Standard (optionales Label, z. B. `@esp_tools//:partitions/boot_app0.bin`); ohne Angabe gibt es keine `boot_app0.bin` |

Ein anderer Flash-Modus oder -Takt braucht den passenden Bootloader-ELF (das
SDK-Paket enthält nur `dio`/`40m`), ein anderer Chip andere Offsets, ein eigenes
SDK und eine eigene Toolchain. Die Offsets und Flash-Parameter gehen nur in den
Provider **`EspImageInfo`** (`bootloader`, `partitions`, `boot_app0` (oder `None`),
`firmware` als Dateien, dazu die vier Offsets, `chip`, `flash_mode`, `flash_freq`,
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
`after` `hard_reset`) ruft esptool wie PlatformIO auf (so flasht das Ziel selbst, ohne
debugMonitor oder mit `--local`; mit einem Monitor, der selbst flasht, übernimmt dieser den Flash,
[[#debugMonitor-Anbindung]]):

```
<python> esptool.py --chip <chip> --port <PORT> --baud <baud>
         --before <before> --after <after> write_flash -z
         --flash_mode <mode> --flash_freq <freq> --flash_size <size>
         <off> bootloader.bin <off> partitions.bin [<off> boot_app0.bin] <off> firmware.bin
```

Chip, Flash-Parameter, Offsets und Dateien kommen aus `EspImageInfo`; `boot_app0.bin`
wird nur geschrieben, wenn das Image sie hat. Für `//src:image` sind das
`0x1000 bootloader.bin`, `0x8000 partitions.bin`, `0x10000 firmware.bin`.

**`esp32_monitor`** (Attribut `baud` 115200) startet ohne laufenden debugMonitor
`<python> -m serial.tools.miniterm <PORT> <baud>` (pyserial aus dem
PlatformIO-Python; 8N1, keine Flusssteuerung). Die Baudrate muss zu
`APP_SERIAL_BAUD` in `h/app_config.h` passen. Beenden mit Strg+]. Mit laufendem
debugMonitor öffnet das Ziel den Port nicht ([[#debugMonitor-Anbindung]]).

**Argumente beider Ziele** (alles andere ist ein Fehler mit Hilfetext):

| Argument | Wirkung |
|---|---|
| `--port COMn` | serieller Port (nur `COMn`, auch kleingeschrieben) |
| `--baud N` | Baudrate (positive ganze Zahl) |
| `--dry-run` | gibt die aufgelöste Kommandozeile aus, prüft die Dateien, startet nichts und öffnet keinen Port |
| `--force-flash` | nur `esp32_flash`: ordnet das Board dem Projekt zu, auch wenn es einem anderen gehört (nur Option des einzelnen Aufrufs, keine Umgebungsvariable) |
| `--local` | nur `esp32_flash`: den Daemon-Flash nicht benutzen, eigenes esptool mit Port-Freigabe ([[#debugMonitor-Anbindung]]) |
| `-h`, `--help` | Hilfe |

Der Port kommt aus `--port`, sonst aus der Umgebungsvariable `ESP_PORT`; fehlt
beides, bricht das Ziel mit Hinweis ab. Ein Port wird nie geraten. Exit-Codes: 2 =
Bedienfehler, 1 = fehlende Datei oder Umgebung (oder: am Port läuft schon ein Flash),
3 = der Daemon war während eines Daemon-Flashs länger als etwa 3 s nicht erreichbar,
5 = Flash verweigert (Board gehört einem anderen Projekt), 130 = Strg+C während der
Port-Freigabe bzw. beim Mitlesen eines Daemon-Flashs, sonst der Exit-Code von esptool
bzw. miniterm bzw. des Flash-Jobs. Der Port ist exklusiv: Ein offener
miniterm-Monitor blockiert das Flashen.

### debugMonitor-Anbindung

Der debugMonitor (eigenes Projekt, optional) hält den COM-Port und bietet eine
REST-API; die Anbindung steckt im Skript `flash_monitor.py.tpl` (nur
Standardbibliothek). Adresse: Umgebungsvariable `DBGMON_URL`, sonst
`http://127.0.0.1:3333`; `DBGMON_URL=off` schaltet die Anbindung ab. Das Projekt
kommt aus `.dbgmon.json` (ab dem Workspace aufwärts, die erste gefundene gilt);
ohne Datei arbeiten die Ziele nur per Port, ohne Flash-Schutz. Ohne erreichbaren
Daemon oder mit `DBGMON_URL=off` verhalten sich beide Ziele ohne Anbindung
(direkt esptool bzw. miniterm); Fehler der Anbindung verhindern nie das Flashen,
außer `device_owned` und einem schon laufenden Flash. Verträge im debugMonitor-Repo:
`spec_rest_flash.md` (Daemon-Flash) und `spec_rest_port.md` („Flash-Hook“).

`esp32_flash` kennt zwei Wege:

- **A. Daemon-Flash:** Der debugMonitor flasht selbst mit seinem eigenen esptool. Gewählt,
  wenn der Monitor erreichbar ist, das Projekt aus `.dbgmon.json` ihm bekannt ist, das
  Projekt-Objekt des Handshakes den Schlüssel `flash` trägt (das Merkmal für
  „kann selbst flashen“, nicht die Versionsnummer), die Baudrate beim Daemon erlaubt ist
  und `--local` fehlt. Das Ziel schickt nur die Parameter und liest den Fortschritt mit.
- **B. Flash-Hook:** in allen anderen Fällen: der Monitor gibt den Port frei, das Ziel
  flasht mit dem gepinnten esptool aus PlatformIO und holt den Port zurück. Auch der
  Rückfall, wenn der Daemon den Flash vor dem Start ablehnt (z. B. 503 `esptool_missing`).

**Daemon-Flash (Weg A):**

1. `POST /api/flash?project=<id>` mit Port, Chip, Baudrate, Flash-Modus, -Takt und
   -Größe (aus `EspImageInfo`), `erase_all=false`, `force_flash` (nur mit `--force-flash`)
   und den Images (Offset und absoluter Pfad je Datei, dieselben wie bei esptool). Antwort
   202 mit dem Job.
2. Alle 0,5 s `GET /api/flash/<job>`, bis der Zustand nicht mehr `running` ist. Der Fortschritt
   erscheint am Terminal als überschriebene Zeile mit Balken, sonst je 10 % und je
   Phasenwechsel eine Zeile; am Ende „Flash finished in … s“ bzw. „Flash failed: …“.
   Danach öffnet der Daemon den Port wieder und startet das Board neu.
3. 409 `device_owned`: nichts geflasht, Exit 5, **kein** Rückfall. 409 `flash_running` bzw.
   `port_flashing`: Exit 1, kein Rückfall (der Port ist belegt). Jeder andere Fehler vor dem
   Start fällt auf den Flash-Hook zurück. Strg+C beendet nur das Mitlesen (Exit 130), es gibt
   keinen Abbruch über die API; ist der Daemon länger als etwa 3 s nicht erreichbar, endet das
   Ziel mit Exit 3.

**Flash-Hook (Weg B):**

1. `POST /api/port/release?project=<id>` gibt den Port frei; der Monitor liest
   dazu ggf. die MAC des Boards (Antwort bis 45 s).
2. 409 `device_owned`: Das Board gehört einem anderen Projekt, es wird nicht
   geflasht (Exit 5). Mit `--force-flash` wird das Board stattdessen dem Projekt
   zugeordnet. 404 `not_found`: Der Monitor kennt das Projekt nicht; die Freigabe
   wird einmal nur per Port wiederholt (ohne Flash-Schutz, mit Hinweis auf
   `dbgmon init`).
3. Nach der Freigabe setzt das Ziel die Marker `flash start` und, nach esptool,
   `flash end rc=<n>` (`POST /api/mark`) und holt den Port mit
   `POST /api/port/acquire` zurück. Die beiden letzten Schritte laufen immer,
   auch bei esptool-Fehler oder Strg+C.

**`--dry-run` von `esp32_flash`** zeigt zusätzlich den gewählten Weg samt Grund, das
Projekt mit dem wirksamen Port und seiner Herkunft (`COM3 (fest)` bzw. `COM5 (gefunden)`, aus
`project.port` und `project.port_pinned` des Handshakes; ohne wirksamen Port, `board: null`, eine
Hinweiszeile), das Board (`own`, `other` oder `unknown`) und die Schritte, die ein echter Lauf
ausführen würde: bei Daemon-Flash den Request, sonst `release`/`mark`/`acquire`. Es macht dazu
höchstens ein lesendes `GET /api/handshake?project=<id>` bzw. `GET /api/status`.

**`esp32_monitor` mit laufendem debugMonitor** (`GET /api/status` antwortet
innerhalb von 0,5 s): Das Ziel öffnet den Port nicht, `--port` und `--baud` haben
keine Wirkung. Es zeigt die Zeilen des Projekts über `GET /api/lines?project=<id>`
wie `dbgmon tail -f`: zuerst die letzten 20, danach eine Abfrage alle 0,5 s mit
`after=<last_id>`. Strg+C beendet (Exit 0). Ohne Projekt (keine oder kaputte
`.dbgmon.json`, dem Monitor unbekannt) endet das Ziel mit Hinweis und Exit 1,
ebenfalls ohne den Port zu öffnen. Scheitert miniterm, weil der debugMonitor den
Port hält, folgt ein Hinweis darauf.

## Prüfung gegen die Referenz

`tools/ps/verify-image.ps1` (Parameter `-BinDir`, Standard `bazel-bin\src\image`;
`-PartitionCsv`, Standard `tools\esp\partitions.csv`; `-Strict`; schreibt außer einer
temporären Datei nichts) prüft die Images:

- `bootloader.bin` exakt (SHA-256 und Größe) gegen das PlatformIO-Referenzpaket
  `tools/ref-pio/artifacts/sha256.txt`;
- `partitions.bin` byte-gleich zu einem frischen Lauf von `gen_esp32part.py` über die
  eigene CSV (Python und Skript aus `ESP_PYTHON` und `ESP_FRAMEWORK_DIR`, also nur in
  der aktivierten Umgebung); ein `boot_app0.bin` gibt es nicht und wird nicht geprüft;
- `firmware.bin` mit Maske gegen den Golden-Hash in
  `tools/ref-pio/artifacts/firmware_masked_sha256.txt`: Vor dem Hashen werden die
  Bytes `[0xb0,0xd0)` (SHA-256 des ELF) und die letzten 33 Bytes (Prüfsummenbyte und
  angehängter Image-Hash) auf null gesetzt.

Exit 1 bei Abweichung von `bootloader.bin` oder `partitions.bin`, einer fehlenden
Datei, unlesbarer Referenz oder fehlendem Python bzw. `gen_esp32part.py`; weicht nur `firmware.bin` ab, warnt das Skript mit Hinweis
auf den Framework-Pfad und endet mit Exit 0, mit `-Strict` mit Exit 1. Der
Golden-Hash gilt nur für einen Build mit dem Framework-Pfad der Referenz
(`C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32`) und dem
Referenz-Sketch als `src/main.cpp`.

`tools/ref-pio/` enthält `README.txt` (Herkunft, Platzhalter, Neu-Erzeugung),
`project/` (PlatformIO-Projekt), `flags/`, `lists/` und `artifacts/`
(normalisierte Textdateien mit Flags, Listen und Hashes, Platzhalter statt
Rechnerpfaden) sowie `scripts/`. Binärdateien und Rohlogs liegen nicht im Repo.
