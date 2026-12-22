---
type: spec
topic: build
status: aktuell
---

# Spec: Build, Quellen und Images

Was für den Bazel-Build der ESP32-Firmware verbindlich gilt: Zielhardware und
Scope, Verzeichnisregeln, Pins, was im Repo liegt und was nicht, Bedienregeln,
der Vertrag zur Reproduzierbarkeit der Images, Plattform- und
Windows-Randbedingungen. Präsens, datumsfrei. Die Umsetzung steht in
[[arch_build]], die Begründungen in [[decisions]], die Messungen in
[[research_build_betrieb]] und den übrigen Befund-Notes zum Thema `build`
([[research]]), die Abläufe in [[howto_build_flash]] und [[howto_setup]].

## Geltungsbereich: Zielhardware und Scope

- **Zielhardware:** ESP32 NodeMCU-32S (Chip ESP32-D0WD-V3, 4 MB Flash, Flash-Modus
  `dio` mit 40 MHz, serielle Schnittstelle über eine CH340-USB-UART-Bridge).
- **Software-Basis:** Arduino-Core 2.0.17 (ESP-IDF 4.4.7), Compiler Xtensa-gcc 8.4.0
  (esp-2021r2-patch5), Bazel 9.3.2. Werkzeuge (Compiler, `esptool`, Python) und
  die Framework-Dateien stammen aus PlatformIO (`~/.platformio`); PlatformIO baut
  nichts und verwaltet keine Libs.
- **PC-Compiler:** PC-Programme (Simulator, Tests) baut eine zweite Toolchain,
  der GCC aus MSYS2 (UCRT64, sonst MINGW64; Maschine `x86_64-w64-mingw32`,
  Mindestversion GCC 13 aus `tools/host-pins.yaml`). MSYS2 ist Voraussetzung für
  jeden Build; seine Version ist nicht gepinnt.
- **Analyse-Skripte:** `helper/analysis/` ist ein uv-Projekt mit Python (nur
  Standardbibliothek). uv und das Python (CPython) liegen gepinnt und
  projektlokal unter `tools/uv/`; es gibt kein System-Python und keine
  globale Installation. Node wird dafür nicht gebraucht.
- **Ergebnis:** ein gültiges Image, das per USB geflasht wird und seriell etwas
  ausgibt.
- **Entwicklungsumgebung:** Windows, PowerShell 7 (die Skripte laufen auch unter
  Windows PowerShell 5.1).
- **Serielle Logs:** Die Firmware loggt über NexLogMonitor. Der debugMonitor
  (eigenes Projekt, Vertrag 0.6.4) ist **optional**: Er hält den COM-Port und
  speichert die Zeilen; Build und Flash funktionieren ohne ihn. Der Port ist je
  Projekt optional fest: Der Monitor findet das Board des Projekts an jedem COM-Port
  (Port-Wächter), `dbgmon init` braucht keinen Port. Der Boot-Marker
  der Firmware trägt die Projekt-`id` (`#NEXLOG BOOT reason=… project=<id>`), damit
  der Monitor das Board nach jedem Start diesem Projekt zuordnet; die `id` kommt
  beim Bauen aus `.dbgmon.json` (Repo-Regel `dbgmon_project`, s. u.).
- **Nicht Teil des Scopes:** OTA-Update, weitere Arduino-Libs außer dem Core und
  den Logging-Libs (NexLogMonitor, SoftwareSerial, ghostl) und den eigenen Libs LUXEL
  (Grafik) und WorldTime (Zeit), Lint. Sie stehen als Ideen in [[todo]]. Andere
  Boards oder Chips sind nicht unterstützt (Attribute der Image-Regel erlauben
  Anpassungen, s. [[arch_build_firmware]]). WLAN gibt es nur kurz für NTP und nur, wenn
  die Einstellung des Rechners es erlaubt (`APP_WLAN_STATUS`,
  [[#Einstellungen je Rechner]]).

## Verzeichnisregeln

| Pfad | Regel |
|---|---|
| `src/` | eigene Quellen; Sprachstandard `-std=gnu++17` (per `copts`) |
| `h/` | eigene Header; Einbindung ohne Pfadpräfix (`#include "app_config.h"`) über `//h:headers` (`-Ih`) |
| `libs/<name>/` | je Lib ein Ordner mit eigenem `BUILD.bazel`; eigene Libs haben `src/` und `h/`, Include ohne Pfadpräfix als `-I` (nicht `-isystem`); jede Lib ist als Abhängigkeit anziehbar und steht in `//libs` |
| `libs/<name>/` (PlatformIO-Libs) | vollständig kopiert, Original-Struktur, byte-getreu; nur `BUILD.bazel` und `VENDOR.md` stammen von uns; je Lib eine `VENDOR.md` (Herkunft, Version oder Commit, Lizenz) |
| `libs/arduino_esp32/` | wird nie von Hand geändert, nur mit `tools/ps/vendor-arduino.ps1 -Update` |
| `libs/NexLogMonitor/` | Logger; die Kern-Dateien (`Log/Log.h`, `Log/LogTypes.h`, `Log/LogOutInterface.h`, `LogOutInterface.cpp`, `Log.cpp`) sind byte-identisch zur Referenz im debugMonitor-Repo (Prüfung: `tools\ps\dbgmon.ps1 lib check libs/NexLogMonitor`), Änderungen am Kern nur dort, eigene Anpassungen in eigenen Dateien. `dbgmon_project.bzl` (Repo-Regel, `MODULE.bazel` bindet sie per `use_repo_rule`) ist byte-gleich zur Vorlage aus dem debugMonitor-Repo und liefert die Projekt-`id` aus `.dbgmon.json` als `NEXLOG_PROJECT_ID`; bei einem neuen Vertrag des Monitors mit der Vorlage vergleichen |
| `libs/LUXEL/` | Grafik-Bibliothek, eigener Code des Grafik-Entwicklers (nicht vendort, keine Fremdkopie); Änderungen am Kern nur mit seiner Freigabe; die `BUILD.bazel` wird von Hand gepflegt; eingebunden wird sie nur über `src/visu` und die Display-HAL ([[arch_visu#Zuständigkeit]]) |
| `libs/SoftwareSerial/`, `libs/ghostl/` | unveränderte Fremdkopien (EspSoftwareSerial 8.2.0, ghostl 1.0.1, beide LGPL-2.1+) mit `VERSION.md` und `SHA256SUMS`; werden nie von Hand geändert |
| `libs/WorldTime/` | Zeit-Lib, eigener Code (allgemein, ohne Projektbezug, nicht vendort); zwei Ziele: `//libs/WorldTime` (Kern, plattformneutral, baut auch für den PC) und `//libs/WorldTime:esp32` (Adapter auf den IDF-Treibern, nur ESP32); Layout: `*.cpp` im Lib-Root, Header in `WorldTime/`; keine Arduino-Libs (kein Wire, WiFi, Preferences): I²C, WLAN und NVS direkt über die IDF-APIs ([[arch_build_libs#WorldTime]]) |
| `tools/config/` | Repo-Regel `local_config` (Einstellungen je Rechner als Defines, s. [[#Einstellungen je Rechner]]) |
| `tools/` | Werkzeuge, Regeln, Pins, PC-spezifisches (portables Bazel) |
| `tools/sim/` | PC-Programme; deklariert mit `host_cc_binary` aus `//tools/toolchain:host_binary.bzl`, damit sie per Plattform-Übergang mit dem PC-Compiler bauen |
| `_build/` | Output-Root von Bazel; wird nur mit `bz clean --expunge` gelöscht, nie rekursiv |

- Der Arduino-Core wird mit `-std=gnu++11` übersetzt, eigener Code mit
  `gnu++17`.
- Alle Quellen liegen vollständig im Repo. Es gibt keine Links auf Quellen
  außerhalb des Repos und keine git-ignorierten Quellen; ignoriert sind nur
  Binärartefakte und erzeugte Dateien (nächster Abschnitt).
- Das Compile-Verhalten ist unabhängig vom Modus: `-c opt` und `-c dbg` erzeugen
  dieselbe Befehlszeile (immer die Flags der PlatformIO-Referenz).

## Pins und Lockfiles

| Datei | Inhalt |
|---|---|
| `tools/pio-pins.yaml` | PlatformIO-Pakete (`platform`, `toolchain`, `framework`, `esptoolpy`) und Gegenproben (`gcc_version`, `gcc_build`, `esptool_version`, `python_version`, `pio_core_version`) |
| `tools/bazel-pins.yaml` | `bazel_version`, `bazel_sha256`, `bazel_url_template` |
| `tools/host-pins.yaml` | PC-Compiler: `gcc_min_major` (Mindest-Hauptversion) und `gcc_machine`; keine Version, nur eine Untergrenze |
| `tools/uv-pins.yaml` | `uv_version`, `uv_sha256` (Windows-ZIP), `uv_url_template`, `python_version` (exakt mit Patch; muss `helper/analysis/.python-version` entsprechen) |
| `.bazelversion` | Bazel-Version; muss `bazel_version` entsprechen |
| `helper/analysis/uv.lock` | aufgelöstes Analyse-Projekt (zu `pyproject.toml` passend) |
| `libs/pIO-IDF/VERSION.yaml` | Herkunft der SDK-Kopie |
| `libs/pIO-IDF/SHA256SUMS` | Hashes der kopierten SDK-Dateien (`sha256sum`-Format) |
| `libs/arduino_esp32/SHA256SUMS` | Hashes der Core-Kopie |
| `MODULE.bazel.lock` | aufgelöste Bazel-Module |

- Pin-Dateien sind **flaches YAML**: Zeilen der Form `key: "value"` und
  `#`-Kommentare, keine Verschachtelung, keine doppelten Schlüssel.
- Pakete werden über die Version in `package.json` bzw. `platform.json` gebunden,
  nie über Ordnernamen. Für Werkzeugordner gibt es keine Hashes, nur die
  Versionsprüfung; für MSYS2 nur die Prüfung von Maschine und Mindestversion.
- Es gibt keine stillen Updates. Eine geänderte Version in einer Pin-Datei oder
  in `MODULE.bazel` wird bewusst übernommen: Pin ändern, `setup.ps1 -Update`
  ausführen, die geänderten Lockfiles einchecken (`MODULE.bazel.lock` ebenso).
  `--lockfile_mode=error` in `.bazelrc` bricht bei einer nicht passenden
  Lockdatei ab.
- Pins werden nicht ohne ausdrücklichen Auftrag geändert. `pio upgrade`,
  `pio pkg update` und `pio system prune` werden nie ausgeführt; `~/.platformio`
  wird nur von `setup.ps1` mit gepinnten Versionen ergänzt.

## Eingecheckt und git-ignoriert

| Pfad | Status | Wiederherstellung |
|---|---|---|
| `libs/arduino_esp32/` | eingecheckt, `-text` (`.gitattributes`) | git |
| `libs/pIO-IDF/` | ignoriert; eingecheckt nur `VERSION.yaml`, `SHA256SUMS`, `BUILD.bazel`, `.gitignore` | `setup.ps1` (kopiert und prüft gegen die Lockfiles) |
| `vendor/` | ignoriert; eingecheckt nur `vendor/VENDOR.bazel` (`-text`) | `setup.ps1` Schritt 10, braucht einmal Netz |
| `MODULE.bazel.lock` | eingecheckt | git |
| `tools/bazel/` | ignoriert | `setup.ps1` (lädt und prüft per SHA-256) |
| `tools/uv/`, `helper/analysis/.venv/`, `__pycache__/` | ignoriert | `setup.ps1` Schritt 11 (lädt uv per SHA-256, installiert das Python, `uv sync`) |
| `helper/analysis/pyproject.toml`, `.python-version`, `uv.lock` | eingecheckt | git |
| `.env.local.ps1` | ignoriert (rechnerspezifisch) | `setup.ps1` |
| `.dbgmon.json` | eingecheckt (Projekt-`id` und -Name im debugMonitor) | git |
| `libs/NexLogMonitor/` (mit `dbgmon_project.bzl`), `libs/SoftwareSerial/`, `libs/ghostl/`, `libs/LUXEL/`, `libs/WorldTime/`, `tools/config/` | eingecheckt | git |
| `_build/`, `bazel-*` an der Wurzel | ignoriert | entstehen beim Bauen |
| `.vscode/settings.json` | eingecheckt (`.gitignore` gibt `.vscode/` frei) | git |
| `.claude/settings.local.json` | ignoriert (rechnerspezifisch) | — |
| `tools/ref-pio/` | eingecheckt (Textdateien; keine Binärdateien, keine Rohlogs) | git |

`vendor/VENDOR.bazel` ist Pflicht: Sie hält die rechnerabhängigen Repos
(`@xtensa_gcc`, `@esp_tools`, `@host_gcc`, `com_github_jetbrains_kotlin`) aus `vendor/`
heraus. Ohne sie bricht `setup.ps1` ab. Nach der Einrichtung baut das Repo ohne
Netz; ein frischer Klon braucht einmal Netz für `vendor/`.

## Bedienregeln

- **Bazel nur über `bz`** (`.\bz.ps1`), nie `bazel.exe` direkt: Ein direkter
  Aufruf umgeht den Wrapper und schreibt in den Standard-Output-Root im
  Benutzerprofil. `tools\bazel` steht nicht im PATH.
- **`--` quoten:** Unter PowerShell wird ein nacktes `--` als `'--'` übergeben,
  sonst hält Bazel die folgenden Argumente für eigene Optionen:
  `bz run //src:flash '--' --dry-run`.
- **Einrichtung:** einmal `.\setup.ps1`; danach das VS-Code-Terminalprofil
  `ESP32 env` oder `. .\start_env.ps1`. `bz` lädt die Umgebung auch ohne das selbst.
  `setup.ps1` sucht den MSYS2-GCC selbst (Reihenfolge: `-Msys2Root` bzw.
  `MSYS2_ROOT`, Registry, PATH, `<Laufwerk>:\msys64`); eine ausdrückliche Angabe
  wird nicht durch Weitersuchen ersetzt. Findet es keinen geeigneten Compiler,
  bricht es mit einer Anleitung ab. Suche und Prüfung: [[arch_build_umgebung]].
- **Zielnamen und Ausgaben:**

  | Aufruf | Ergebnis |
  |---|---|
  | `bz build //...` | alle Ziele, Firmware und PC-Programme (das Test-Kommando, s. unten) |
  | `bz build //tools/sim:hello` | `bazel-bin/tools/sim/hello.exe` (PC-Programm) |
  | `bz run //tools/sim:hello` | startet das PC-Programm |
  | `bz run //tools/pcsim:tamasim` | PC-Simulator der Firmware mit Fenster; `'--' --headless --script <Datei>` führt eine Usecase-Datei ohne Fenster aus ([[howto_pcsim]]) |
  | `bz build //src:image --//libs/LUXEL:pet_detail=<1\|2\|3>` | Feinheit der gezeichneten Tiere (Standard 2); die Einstellung gilt für jedes Ziel, auch `//tools/pcsim:tamasim` und `//src:flash` (das Flag vor das `'--'`), [[arch_visu]] |
  | `bz run //tools/pcsim:pixelcheck` | vergleicht ein Simulator-Bild mit dem direkt über `visu`/LUXEL gerenderten ([[arch_pcsim#Bildvergleich]]) |
  | `bz build //src:app_pc`, `//src/hal:hal_pc`, `//libs/NexLogMonitor:NexLogMonitor_host` | Bausteine des Simulators, nur PC (`HOST_ONLY`); unter der Standard-Plattform inert |
  | `bz build //src:firmware` | `bazel-bin/src/firmware.elf`, `firmware.map` |
  | `bz build //src:image` | `bazel-bin/src/image/{bootloader,partitions,firmware}.bin` (Partitionstabelle `tools/esp/partitions.csv`, kein `boot_app0.bin`) |
  | `bz run //src:flash` | flasht die drei Images (mit laufendem debugMonitor, der selbst flashen kann, über ihn; sonst mit eigenem esptool und Port-Freigabe über den Flash-Hook; `'--' --local` erzwingt Letzteres) |
  | `bz run //src:monitor` | mit laufendem debugMonitor die Live-Zeilen des Projekts, sonst serieller Monitor |

- **`ESP_*`-, `HOST_CC_*`- und `DBGMON_ROOT`-Variablen** setzt `setup.ps1` über
  `.env.local.ps1`; sie werden nicht von Hand gepflegt. Alle Pfad-Variablen außer
  `ESP_PORT` und `DBGMON_ROOT` sind Pflicht: Fehlt
  eine oder zeigt sie ins Leere, wird die Umgebung nicht aktiviert; ohne MSYS2
  gibt es also keinen Build:

  | Variable | Bedeutung |
  |---|---|
  | `ESP_PIO_HOME`, `ESP_PLATFORM_DIR` | PlatformIO-Home und Plattform |
  | `ESP_TOOLCHAIN_DIR`, `ESP_TOOLCHAIN_BIN` | Xtensa-gcc und dessen `bin` |
  | `ESP_FRAMEWORK_DIR` | Framework (Core, SDK, `boot_app0.bin`, Partitionstabellen) |
  | `ESP_ESPTOOL`, `ESP_PYTHON`, `ESP_PIO_EXE` | `esptool.py`, Python, `pio.exe` |
  | `ESP_BAZEL_EXE` | portables Bazel |
  | `HOST_CC_DIR`, `HOST_CC_BIN` | PC-Compiler: Umgebung im MSYS2-Ordner (z. B. `<MSYS2>\ucrt64`) und deren `bin` |
  | `ESP_PORT` | optional: COM-Port des Boards; fehlt bei keinem oder mehreren erkannten Geräten |
  | `DBGMON_ROOT` | optional: Ordner des debugMonitors; `setup.ps1 -DbgmonRoot <Ordner>` bzw. sonst der Ordner `debugMonitor` neben dem Repo |
  | `APP_WLAN_STATUS` | `enabled` oder `disabled` (auch `1`/`0`), kein Pfad: WLAN-Schalter dieses Rechners, s. [[#Einstellungen je Rechner]]; `setup.ps1 -WlanStatus <Wert>` |
  | `DBGMON_URL` | optional, nicht aus `.env.local.ps1`: Adresse der REST-API des debugMonitors, Standard `http://127.0.0.1:3333`; `off` schaltet die Anbindung der Ziele ab |

- **Port:** `bz run //src:flash` und `//src:monitor` nehmen den Port aus
  `--port COMn` (nach `'--'`), sonst aus `ESP_PORT`; ohne beides Abbruch, es wird
  kein Port geraten (ausgenommen `//src:monitor` mit laufendem debugMonitor, das
  keinen Port öffnet). Der Port ist exklusiv: Ein miniterm-Monitor muss vor dem
  Flashen geschlossen sein. Die Baudrate des Monitors muss zu `APP_SERIAL_BAUD` in
  `h/app_config.h` passen.
- **debugMonitor (optional):** Läuft der Daemon (REST-API unter `DBGMON_URL`),
  gilt für die Ziele: `//src:flash` lässt den Monitor flashen, wenn er es kann
  (Projekt bekannt, Schlüssel `flash` im Projekt-Objekt des Handshakes): `POST
  /api/flash`, der Monitor flasht mit seinem eigenen esptool und startet das Board
  neu, das Ziel zeigt den Fortschritt. Sonst und mit `'--' --local` gibt es den
  Port vor esptool per `POST /api/port/release` frei und holt ihn danach immer per
  `acquire` zurück, mit den Markern `flash start` und `flash end rc=<n>` (Flash-Hook);
  das Projekt kommt aus `.dbgmon.json` (eingecheckt, enthält die Projekt-`id`). Gehört
  das Board einem anderen Projekt (409 `device_owned`), wird auf keinem der beiden
  Wege geflasht (Exit 5);
  `'--' --force-flash` ordnet das Board dem Projekt zu und gilt nur für den
  einzelnen Aufruf, nur nach ausdrücklicher Zustimmung des Nutzers. `//src:monitor`
  öffnet den Port nicht, sondern zeigt die Live-Zeilen des Projekts
  (`GET /api/lines`); `--port` und `--baud` haben dann keine Wirkung. Ohne
  erreichbaren Daemon oder mit `DBGMON_URL=off` laufen beide Ziele direkt mit
  esptool bzw. miniterm. Der Dry-Run macht höchstens lesende Anfragen. Die Details
  stehen in [[arch_build_firmware#debugMonitor-Anbindung]], die Verträge im
  debugMonitor-Repo (`spec_rest_flash.md`, `spec_rest_port.md`).
- **`dbgmon` aufrufen:** nur über `.\tools\ps\dbgmon.ps1 <befehl>`, nie per
  `uv run --project <debugMonitor> dbgmon` aus der aktivierten Umgebung: Deren
  `UV_*`-Variablen könnten die venv des debugMonitors neu bauen. Ein nacktes `--`
  wird auch hier als `'--'` gequotet.
- **Gerätezugriff:** Flashen, Monitor und jeder Zugriff auf COM-Ports startet der
  Nutzer selbst, ebenso jede Aktion, die das Board oder den Port über den
  debugMonitor berührt (`dbgmon flash`, `reset`, `identify`, `assign`, `device
  set`/`device rm`, `send`, `release`/`acquire`, `init`, `clear`, schreibende
  REST-Aufrufe). Agenten prüfen nur im Dry-Run (`'--' --dry-run`); eine Ausnahme
  gilt nur bei ausdrücklicher Freigabe im Einzelfall. Ausgenommen ist das lesende
  Abfragen der Logs (`dbgmon handshake`, `status`, `tail`, `lines`, `sessions`,
  `wait`, `mark`, `lib check`): Es öffnet keinen Port und schickt nichts ans Board.
- **Test-Kommando:** `.\bz.ps1 build //...` — alle Ziele müssen bauen, Firmware
  und PC-Programme in einem Lauf. `bazel test` ist
  nicht eingerichtet (es braucht Bash); Unittests und Usecases laufen optional über
  `tools\ps\test.ps1` ([[spec_test]]).
  Optional und nicht Teil des Test-Kommandos: `bz build //src:image` gefolgt von
  `tools\ps\verify-image.ps1`. Ein Lint-Kommando ist nicht festgelegt. Die Doku
  prüft `python docs/_hooks/check_links.py`.

## Einstellungen je Rechner

`APP_WLAN_STATUS` ist die Einstellung, ob die Firmware WLAN benutzt (nur für NTP,
[[arch_wlan]]). Sie gilt je Rechner und steht nicht im Quelltext:

- **Quelle:** Umgebungsvariable `APP_WLAN_STATUS` aus der git-ignorierten
  `.env.local.ps1`. Werte: `enabled`, `disabled`, `1`, `0`; Groß- und Kleinschreibung
  gleich, Blanks am Rand entfallen. Ungesetzt oder leer gilt `enabled`; jeder andere Wert
  bricht den Build mit einer Meldung ab (die Repo-Regel gibt die erlaubten Werte an).
- **Schreiben:** `setup.ps1` setzt sie in Schritt 8: Der Parameter `-WlanStatus
  <enabled|disabled|1|0>` gilt zuerst, sonst der vorhandene Eintrag der Datei, sonst
  `enabled`. Ein ungültiger Wert im Parameter bricht `setup.ps1` ab, ein ungültiger
  Eintrag in der Datei wird gemeldet und durch `enabled` ersetzt. Von Hand ändern geht
  ebenfalls (Zeile `$env:APP_WLAN_STATUS = '…'`); danach eine neue Sitzung starten
  (`. .\start_env.ps1`).
- **Wirkung:** Die Repo-Regel `local_config` (`tools/config/local_config.bzl`) macht daraus das
  Define `APP_WLAN_STATUS=1` bzw. `0` im Repo `@local_config` (Ziel `//:config`). Alle Ziele,
  die es lesen, hängen an `@local_config//:config` (`//src:app`, `//src/hal:hal`);
  `h/app_config.h` bricht ohne das Define mit `#error` ab. Ein geänderter Wert löst den
  Neubau der abhängigen Ziele aus; geflasht wird danach vom Nutzer.
- **`disabled`:** Das Image enthält keinen WLAN-Code dieses Projekts (kein
  Verbindungsversuch; Basisteile des WiFi-Treibers und lwIP kommen mit dem Arduino-Core,
  SNTP mit der Zeit-Lib), `src/timekeeping` macht keine NTP-Anfrage und `time ntp` meldet
  `no_network`.

Aufbau und Ablauf: [[arch_build_umgebung#Lokale Einstellungen je Rechner]].

## Reproduzierbarkeitsvertrag

Der Bazel-Build erzeugt für `bootloader.bin` und `firmware.bin` dieselben Images wie
der PlatformIO-Referenzbuild in `tools/ref-pio/`; die Partitionstabelle ist eigen:

- `bootloader.bin` ist byte-gleich zur Referenz (SHA-256 in
  `tools/ref-pio/artifacts/sha256.txt`).
- `partitions.bin` ist byte-gleich zu `gen_esp32part.py` über die eigene
  `tools/esp/partitions.csv` (nvs, factory, log, coredump; ohne `otadata`); die
  Referenz mit der `default.csv` gilt dafür nicht. Ein `boot_app0.bin` gibt es nicht.
- `firmware.bin` ist bis auf die maskierten Bytes gleich: Maske sind
  `[0xb0,0xd0)` (SHA-256 des ELF) sowie das Prüfsummenbyte und der angehängte
  Image-Hash am Ende. Der maskierte Hash steht in
  `tools/ref-pio/artifacts/firmware_masked_sha256.txt`.
- Die Prüfung ist `tools\ps\verify-image.ps1` (braucht für `partitions.bin` die
  aktivierte Umgebung): Eine Abweichung bei `bootloader.bin` oder `partitions.bin`
  ist ein Fehler (Exit 1); weicht nur `firmware.bin` ab, ist es
  eine Warnung, mit `-Strict` ein Fehler.
- Der Vertrag gilt nur beim Framework-Pfad der Referenz
  (`C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32`) und mit
  dem Referenz-Sketch als `src/main.cpp`: Der Build bildet die Quellpfade der Libs
  auf diesen Pfad ab, damit die `__FILE__`-Strings im Image gleich sind. Der
  Windows-Benutzername steht deshalb im Image. Die Firmware (`src/main.cpp`,
  `src/app.cpp`) loggt über NexLogMonitor und ist damit nicht der Referenz-Sketch: `firmware.bin` weicht
  vom Golden-Hash ab, `verify-image.ps1` meldet dafür die Warnung; die beiden
  exakten Dateien bleiben maßgeblich.
- Code, der `__DATE__` oder `__TIME__` benutzt, macht ein Image zeitabhängig; der
  Build redigiert sie nicht.

## Plattformregeln

- `//platforms:esp32` ist die Standard-Plattform (`build --config=esp32`).
  `//platforms:x86` (PC, Windows x86_64) baut mit dem MSYS2-GCC; PC-Programme
  deklarieren sich mit `host_cc_binary` und wechseln per Plattform-Übergang
  selbst auf `x86`, auch unter der Standard-Plattform. `--config=x86` ist nur
  nötig, um alles für den PC zu bauen.
- ESP32-only-Ziele tragen `target_compatible_with = ["//platforms:mcu_esp32"]`;
  nur-PC-Ziele `HOST_ONLY` aus `//tools/toolchain:host_binary.bzl` (Windows
  x86_64); plattformneutrale Ziele (z. B. `//h:headers`) tragen keines von
  beiden.
- Der PC-Compiler rechnet für die Spiellogik gleich wie der Firmware-Compiler:
  `-std=gnu++17`, `-O2` auch in `fastbuild`, `-ffp-contract=off`, kein
  `-ffast-math`; PC-Programme sind statisch gelinkt und laufen ohne MSYS2 im
  PATH ([[arch_build_host]]).
- Unter `--config=x86` werden ESP32-Ziele in Sammelzielen übersprungen; ein
  explizit genanntes ESP32-Ziel endet mit Exit 1.

## Windows-Randbedingungen

- **Repo-Pfad kurz:** Der Xtensa-gcc ist nicht `longPathAware`; jeder Pfad, den
  gcc oder cc1 anfasst (Quellen, Header, Abhängigkeitsdateien), bleibt bis 259
  Zeichen, auch bei `LongPathsEnabled`. Das Repo liegt darum unter einem kurzen
  Pfad und wird nicht tiefer verschachtelt als `D:\projekte\arduino\ESP32_Tamagotchi`;
  `_build` liegt im Workspace. Das Pfadbudget verbrauchen ein tieferer Repo-Pfad,
  längere Konfigurationsnamen und lange Header-Namen.
- **Keine Bash im Build:** Regeln nutzen Starlark und `ctx.actions.run` mit dem
  PlatformIO-Python; `genrule`, `run_shell`, `sh_*` und `bazel test` sind nicht
  eingerichtet. MSYS2 steht im PATH, darum fiele eine versehentliche
  Bash-Abhängigkeit auf diesem Rechner nicht auf.
- **PATH:** `bz` ändert den PATH des Bazel-Prozesses nicht. In der aktivierten
  Sitzung steht `C:\Windows\System32` vorn; Namen, die es dort und in MSYS2 gibt,
  zeigen auf die Windows-Programme. Das `bin` des PC-Compilers (`HOST_CC_BIN`)
  steht hinten im PATH und verdeckt nichts; die Toolchain setzt den PATH ihrer
  Aktionen selbst.
- **Links:** Die `bazel-*`-Ordner entstehen als Junctions und `boot_app0.bin` (nur
  für Images mit `boot_app0`) als Symlink-Aktion (ohne `--windows_enable_symlinks`
  als Kopie). Ob das ohne
  Entwicklermodus funktioniert, ist nicht belegt.
- **Netz:** Nach `setup.ps1` braucht der Build kein Netz. Nach einem Netzwechsel
  startet `bz shutdown` den Bazel-Server neu, sonst behält er die alte
  Proxy-Umgebung. `bz mod` geht ohne Netz nicht.
- **Temp-Dateien:** `bz` lenkt `TMP` und `TEMP` für Aktionen nicht um; ein
  abgebrochener Build kann gcc-Temp-Dateien in `%TEMP%` hinterlassen.

## Was ausdrücklich nicht gilt

Es gibt keine Testregel (`bazel test`) und kein Lint-Kommando; OTA und weitere
Arduino-Libs außer dem Core und den Logging-Libs sind nicht eingerichtet
([[todo]]). Die Referenz-Hashes
gelten nicht für andere Framework-Pfade oder andere Sketches. `setup.ps1` kennt
keinen anderen Chip und kein anderes Board.
