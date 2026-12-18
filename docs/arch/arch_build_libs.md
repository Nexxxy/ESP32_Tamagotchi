---
type: arch
topic: build
status: aktuell
---

# Architektur Build: Libs, SDK und Arduino-Core

Wie `libs/` aufgebaut ist: das vorkompilierte ESP-IDF-SDK (`libs/pIO-IDF`), der
Arduino-Core (`libs/arduino_esp32`), die Logging-Libs (`libs/NexLogMonitor`,
`libs/SoftwareSerial`, `libs/ghostl`), die Grafik-Bibliothek `libs/LUXEL`, die
Zeit-Lib `libs/WorldTime`, die Regeln `idf_headers` und `idf_link` (`tools/idf/idf.bzl`) und der Vertrag zwischen
SDK, Core und Firmware. Hub:
[[arch_build]]. Verbindliche Regeln: [[spec_build]]. Das Warum steht in
[[decisions]], Messungen in [[research_build_sdk]] (SDK) und
[[research_build_core]] (Core).

## Lib-Konvention

Jede Lib ist ein Ordner `libs/<name>/` mit eigenem `BUILD.bazel` und ist als
Abhängigkeit anziehbar. Eigene Libs haben `src/` und `h/` und werden ohne
Pfadpräfix eingebunden (`-I`, nicht `-isystem`). Libs aus PlatformIO liegen
vollständig und mit Original-Struktur im Repo; von uns stammen nur `BUILD.bazel`
und `VENDOR.md`. Das Sammelziel `//libs` (`filegroup` `:libs`, ESP32-only) fasst
alle Libs zusammen (SDK, Core, die [[#Logging-Libs]], [[#LUXEL]] und [[#WorldTime]]); `//libs:all` ist Bazels Platzhalter für alle Regeln im Paket
und baut dasselbe. Ein Ziel namens `all` gibt es bewusst nicht (sonst meldet
Bazel das Muster als mehrdeutig). Neue Libs werden in `libs/BUILD.bazel` in die
`srcs` eingetragen. Die [[#Logging-Libs]] weichen vom Layout ab: NexLogMonitor und SoftwareSerial
liegen flach im Lib-Root (ohne `src/` und `h/`), die Herkunft der Fremdkopien
steht in `VERSION.md` statt `VENDOR.md`.

## Regeln in `tools/idf/idf.bzl`

**`idf_headers`** liefert Header als `CcInfo` mit Include-Pfaden, die als `-I` auf
der Befehlszeile landen, in der Reihenfolge des Attributs `include_dirs`.
`cc_library(includes = ...)` würde `-isystem` erzeugen und eine andere
Suchreihenfolge; die Referenz übergibt `-I`. Attribute: `hdrs`, `include_dirs`
(relativ zum Paket; `""` ist der Paketordner selbst), `deps` (deren `-I` stehen
vor den eigenen; Header, Defines und Link-Kontext werden zusammengeführt),
`defines` (`-D`-Werte wörtlich und in Reihenfolge, gelten auch für Abhängige) und
`missing_hint`. Die Regel prüft bei der Analyse, dass jeder Include-Ordner Header
enthält, sonst Abbruch mit dem Hinweis. `//h:headers` benutzt dieselbe Regel für
eigene Header.

**`idf_link`** liefert die IDF-weiten Link-Flags als `CcInfo` (`user_link_flags`
eines einzigen `linker_input`, Reihenfolge und Dubletten bleiben erhalten) und
deklariert alle Archive und Linker-Skripte als Link-Eingaben. Reihenfolge der
Flags: `-Wl,--wrap=...`, `-Wl,--undefined=...`, `-T <skript>`, `-u <symbol>`,
`-L<ordner>`, `-Wl,--start-group`, `-l<name>`, `-Wl,--end-group`. Daneben liefert
sie den Provider **`IdfLinkInfo`** mit denselben Teilen einzeln:

| Feld | Inhalt |
|---|---|
| `head_flags` | `--wrap`, `--undefined`, `-T <skript>`, `-u <symbol>` in dieser Reihenfolge |
| `search_flags` | `-L<ordner>`, Execroot-relativ |
| `lib_flags` | `-l<name>` wörtlich mit Dubletten, ohne Gruppenklammern |
| `group_flags` | `-Wl,--start-group`, `lib_flags`, `-Wl,--end-group` |
| `inputs` | depset aller Archive und Linker-Skripte |

Beide Regeln prüfen bei der Analyse, ob die SDK-Kopie zu den Listen passt (jedes
`-T`-Skript liegt in einem `-L`-Ordner, jedes `-l` löst auf ein Archiv in einem
`-L`-Ordner oder auf eine benannte Toolchain-Bibliothek auf). Fehlt die Kopie,
endet die Analyse mit einem Hinweis auf `setup.ps1`.

## SDK-Paket `libs/pIO-IDF`

Das SDK ist die Teilmenge von `<Framework>/tools/sdk/esp32`, die der ESP32 mit
Flash-Modus `dio` braucht: `include/`, `lib/`, `ld/`, `dio_qspi/` (komplett), aus
`bin/` nur `bootloader_dio_40m.elf`, dazu `sdkconfig`. Die Kopie erzeugt
`setup.ps1` ([[arch_build_umgebung]]); sie ist git-ignoriert. Eingecheckt sind
`VERSION.yaml`, `SHA256SUMS`, `.gitignore` und `BUILD.bazel`.

Ziele (alle ESP32-only):

| Ziel | Inhalt |
|---|---|
| `:idf_headers` | alle SDK-Header, die Include-Ordner als `-I` in der Reihenfolge der Referenz (`tools/ref-pio/lists/includes_core.txt`), keine `-D` |
| `:sdk` (Alias `:pIO-IDF`, Label `//libs/pIO-IDF`) | Header plus die IDF-weiten Link-Flags aus `idf_link`, alle Archive und Linker-Skripte als Eingaben |
| `:bootloader` | `bin/bootloader_dio_40m.elf`, Eingabe der Image-Regel |
| `:sdk_headers_smoke`, `:sdk_smoke` | Smoke-Ziele (Quellen in `tools/idf/`); `sdk_smoke` trägt den Tag `manual` |

Die `-l`-Namen lösen so auf: die meisten aus `lib/`, einige aus `ld/`
(`btdm_app`, `cat_face_detect`, `human_face_detect`, `color_detect`, `mfn`, `dl`,
`phy`, `rtc`), `spi_flash` aus `dio_qspi/`, `c`, `m`, `stdc++` und `gcc` aus der
Toolchain (Multilib `no-rtti`, wegen `-fno-rtti`). Nicht im SDK-Ziel stehen
`-mlongcalls`, `-Wl,--gc-sections`, `-fno-rtti` und `-fno-lto` (sie kommen aus der
Toolchain, [[arch_build_toolchain]]) sowie `-Wl,--cref` und `-Wl,-Map` (setzt die
Link-Regel, [[arch_build_firmware]]).

## Arduino-Core `libs/arduino_esp32`

`cores/esp32` und `variants/nodemcu-32s` des Frameworks liegen vollständig und
binärgetreu im Repo (Original-Struktur), dazu `SHA256SUMS` (Hashes), `VENDOR.md`
(Herkunft, Version, Lizenzen je Datei) und `BUILD.bazel`. `.gitattributes`
(`-text`) hält die Zeilenenden unangetastet, damit `SHA256SUMS` stimmt.
`tools/ps/vendor-arduino.ps1` prüft die Kopie (ohne Parameter, schreibt nichts)
oder erneuert sie (`-Update`, nur von Hand, `setup.ps1` ruft es nie auf). Der Core
wird nie von Hand geändert.

Ziele (alle ESP32-only):

| Ziel | Inhalt |
|---|---|
| `:core_headers` | `idf_headers` mit `deps = //libs/pIO-IDF:idf_headers`: nach den SDK-Pfaden `cores/esp32` und `variants/nodemcu-32s` als `-I`, dazu die Board-Defines (`ARDUINO_DEFINES`, Reihenfolge der Referenz, ohne `PLATFORMIO`), die für den Core und alle Abhängigen gelten |
| `:FrameworkArduino` (Alias `:arduino_esp32`, Label `//libs/arduino_esp32`) | `cc_library` mit den Core-Quellen, Archiv `libFrameworkArduino.a`; `srcs` ordinal nach Pfad sortiert (Mitglieder-Reihenfolge im Archiv wie PlatformIO); `local_defines = ["ARDUINO_CORE_BUILD"]` nur für die eigenen Compiles; `linkopts = -Wl,-u,_Z5setupv, -Wl,-u,_Z4loopv`; hängt an `//libs/pIO-IDF:sdk` |
| `:core_smoke` | Smoke-Ziel als Abhängiger des Cores (Defines, mbedtls-Konfiguration, `__FILE__`-Pfade) |

Wer `//libs/arduino_esp32` einbindet, bekommt SDK-Header, Core-Header, Defines und
die Link-Flags des SDK über `CcInfo`. Der Core wird mit `-std=gnu++11` übersetzt
(Toolchain), eigener Code mit `-std=gnu++17` über `copts`. Die `__FILE__`-Pfade
der Core-Quellen und der SDK-Header bildet die Toolchain auf die
PlatformIO-Pfade ab ([[arch_build_toolchain]]).

## Logging-Libs

Die Firmware loggt über NexLogMonitor. Drei Libs gehören dazu, alle ESP32-only
(`ghostl` ausgenommen) und im Sammelziel `//libs`:

| Lib | Inhalt | Herkunft |
|---|---|---|
| `libs/NexLogMonitor` | Logger mit den Kanälen `Log::debug`, `info`, `warn`, `error`; Quellen im Lib-Root, Header in `Log/` (`#include <Log/Log.h>`) | Kopie der Referenz im debugMonitor-Repo (`lib/NexLogMonitor`) |
| `libs/SoftwareSerial` | EspSoftwareSerial 8.2.0 (LGPL-2.1+); `Log.h` bindet `<SoftwareSerial.h>` ein | unveränderte Fremdkopie, Herkunft in `VERSION.md`, Hashes in `SHA256SUMS` |
| `libs/ghostl` | ghostl 1.0.1 (LGPL-2.1+); SoftwareSerial braucht `circular_queue.h` | unveränderte Fremdkopie in Upstream-Struktur, Herkunft in `VERSION.md`, Hashes in `SHA256SUMS` |

**NexLogMonitor** besteht aus dem Kern (`Log/Log.h`, `Log/LogTypes.h`,
`Log/LogOutInterface.h`, `LogOutInterface.cpp`, `Log.cpp`) und den Adaptern
`LogOut_*`. Der Kern ist byte-identisch zur Referenz im debugMonitor-Repo;
`.\tools\ps\dbgmon.ps1 lib check libs/NexLogMonitor` prüft das. Änderungen am Kern
gehören in die Referenz, eigene Anpassungen in eigene Dateien. Das Ziel
`//libs/NexLogMonitor` (`idf_headers` `:headers` plus `cc_library`) setzt
`defines = ["__ESP32__"]` für sich und alle Abhängigen (`Log.h` braucht es für
`setGlobalOutputDev(HardwareSerial*)`) und `local_defines = ["__LOG_LEVEL_DEBUG"]`
nur für die eigenen Compiles: Die Log-Stufe ist eine Compile-Zeit-Einstellung der
Lib und schaltet hier alle vier Kanäle frei. Das Ziel hängt an `:headers`,
`//libs/SoftwareSerial` und `//libs/arduino_esp32`.

**Projekt-`id` im Boot-Marker:** Der Boot-Marker der Lib trägt die Projekt-`id`
(`#NEXLOG BOOT reason=… project=<id>`), damit der debugMonitor das Board nach jedem
Start diesem Projekt zuordnet ([[spec_build]]). Die `id` liefert die Repo-Regel
`dbgmon_project` (`libs/NexLogMonitor/dbgmon_project.bzl`, byte-gleich zur Vorlage
im debugMonitor-Repo, `local = True`, nie vendort): `MODULE.bazel` bindet sie per
`use_repo_rule`; sie liest `id` aus `.dbgmon.json` im Repo-Wurzelordner, prüft die
UUID-Form und erzeugt ein Repo `@dbgmon_project` mit `NEXLOG_DEFINES`
(`NEXLOG_PROJECT_ID="<id>"`). `libs/NexLogMonitor/BUILD.bazel` hängt die Liste an
`local_defines`, sie wirkt also nur beim Bauen der Lib: Eine andere `id` baut nur
sie (und was linkt) neu. Das Wurzelpaket braucht dafür eine `BUILD.bazel`.

**SoftwareSerial** exportiert seinen Header über `idf_headers` (Abhängigkeit
`//libs/ghostl`, dessen `-I` stehen vor dem eigenen) und kompiliert
`SoftwareSerial.cpp` gegen den Core. **ghostl** ist ein reines Header-Ziel
(`idf_headers` mit Include-Pfad `src/`, ohne `target_compatible_with`): Genutzt
werden nur die Header-only-Teile `circular_queue.h`, `Delegate.h` und `ghostl.h`;
die Quelle `FastScheduler.cpp` wird nicht kompiliert.

## LUXEL

`libs/LUXEL` ist die Grafik-Bibliothek ([[arch_visu]]): **eigener Code im Repo**,
nicht vendort, im Besitz des Grafik-Entwicklers; Änderungen am Kern nur mit seiner
Freigabe. Das Layout ist das der Bibliothek selbst (`*.cpp` im Lib-Root, Header in
`LUXEL/`, `examples/`, `API.md`, `VERSION.txt`), nicht das Muster mit `src/` und `h/`.

- `//libs/LUXEL` ist eine `cc_library` mit allen `*.cpp` und den Headern
  (`LUXEL/*.h`, `examples/pet_blit.h`), `-std=gnu++17`, `includes` auf die Lib-Wurzel
  und `examples`; der Include lautet `#include <LUXEL/Scene.h>`.
- **Plattformneutral** (reines C++17): Das Ziel hat kein `target_compatible_with`,
  baut für den ESP32 und als Abhängigkeit eines `host_cc_binary` für den PC; es steht
  im Sammelziel `//libs`.
- Die `BUILD.bazel` wird von Hand im Repo gepflegt.
- **Detailfaktor der Tiere:** Die Einstellung `--//libs/LUXEL:pet_detail=1|2|3`
  (Standard 2; eigene Bazel-Regel in `pet_detail.bzl`, kein `bazel_skylib`) setzt über
  `defines` das Makro `LUXEL_PET_DETAIL` für `//libs/LUXEL` und alle, die es einbinden.
  Sie gilt für Firmware und PC-Programme gleichermaßen; ohne das Makro (Quelldateien
  außerhalb von Bazel) gilt 1. Wirkung: [[arch_visu]].
- Einbinden dürfen die Header nur `//src/visu` und `//src/hal` ([[arch_visu#Zuständigkeit]]).

## WorldTime

`libs/WorldTime` ist die Zeit-Lib ([[arch_worldtime]], Vertrag [[spec_worldtime]]):
**eigener Code im Repo**, allgemein und ohne Bezug auf dieses Projekt, nicht vendort.
Das Layout ist das der Lib selbst: `*.cpp` im Lib-Root, Header in `WorldTime/`
(`#include <WorldTime/WorldTime.h>`), `includes = ["."]`. Zwei Ziele, beide im
Sammelziel `//libs`:

| Ziel | Inhalt |
|---|---|
| `//libs/WorldTime` | Kern (`Civil`, `Zone`, `Clock`, `Sources.h`), eigene Compiler-Flags (`-std=gnu++17`, `-ffp-contract=off`; die Lib lädt nichts aus `//src/core`); **plattformneutral** (kein Arduino, kein IDF, kein Heap, kein Logging), kein `target_compatible_with`: baut für den ESP32 und als Abhängigkeit der PC-Fachtests `//tools/fw:test` |
| `//libs/WorldTime:esp32` | Adapter auf den IDF-Treibern (`Ds3231` mit `driver/i2c.h`, `Esp32Sntp` mit `esp_sntp`, `Esp32SystemTime`, `Esp32Timer`); nur ESP32 (`target_compatible_with`), `-std=gnu++17`, hängt an `:WorldTime` und `//libs/arduino_esp32` (SDK-Header und Link-Flags) |

Die Lib bringt keine Arduino-Libs mit (kein `Wire`, kein `WiFi`, kein
`Preferences`): Der Treiber `driver/i2c`, die WLAN- und NVS-APIs sind IDF und im SDK
schon gelinkt. Die Lib ist projektfrei: Sie lädt keine Regeln aus dem Projekt (kein
`//src/core:core.bzl`) und kennt weder `//src/hal` noch das WLAN-Modul. Die Firmware
hängt über `//src:app` an beiden Zielen; `//src/hal` hängt nicht an der Lib.

## Vertrag zwischen SDK, Core und Firmware

- **Linker-Eingaben:** Aus der `CcInfo` des Cores nimmt die Link-Regel das Archiv
  `libFrameworkArduino.a` (erstes Element der Link-Gruppe) und die `-u`-Symbole aus
  `linkopts`; die IDF-Flags kommen einzeln aus `IdfLinkInfo` des Ziels
  `//libs/pIO-IDF:sdk`.
- **Symbole:** Das SDK erwartet vom Core `app_main` (Mitglied `main.o` aus
  `cores/esp32/main.cpp`, von FreeRTOS aufgerufen und per `-u` erzwungen) und
  `log_printfv` (`esp32-hal-uart.c`, gebraucht, sobald `log_printf` aufgerufen
  wird). Der Core erwartet von der Firmware `setup()` und `loop()`. Die vier
  `--wrap`-Ziele liefert das SDK selbst. `start_app` und `start_app_other_cores`
  bleiben undefiniert, ohne den Link zu stören.
- **Link-Reihenfolge:** Weil `cc_binary` die `user_link_flags` (die SDK-Gruppe)
  vor die Objekte und Archive der Abhängigen stellt, setzt die Firmware die
  Link-Zeile mit einer eigenen Regel zusammen ([[arch_build_firmware]]).
- **Weitere Libs:** Eine weitere Arduino-Lib bekommt einen eigenen Ordner unter
  `libs/`, einen Eintrag in `//libs` und, wenn ihre Quellen oder Header ins Image
  gelangen, einen Eintrag in `_FRAMEWORK_PREFIX_MAP` der Toolchain. Die
  Logging-Libs ([[#Logging-Libs]]) haben keinen Eintrag dort.
