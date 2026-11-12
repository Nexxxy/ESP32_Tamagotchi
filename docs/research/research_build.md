---
type: research
topic: build
status: aktuell
---

# Research: Referenzbuild mit PlatformIO

Befunde aus dem Referenzbuild (T3 in [[plan_build]]): ein serieller Sketch,
gebaut mit PlatformIO, dessen Compiler-/Linker-Zeilen, Image-Erzeugung und
Artefakte die Messlatte für den Bazel-Build sind. Ab 9.7 folgen Befunde aus
dem Bau der Xtensa-Toolchain unter Bazel (T4). Der Befund zum SDK-Paket (T5)
steht in [[research_build_sdk]], der zum Core (T6) in [[research_build_core]],
Preflight, Windows-Befunde und Nachtests der Skripte stehen in
[[research_build_umgebung]]. Vergangenheit, mit Datum.

Das Referenzpaket liegt im Repo unter `tools/ref-pio/` (`project/`,
`flags/`, `lists/`, `artifacts/`, `scripts/`, dazu `README.txt` mit Herkunft,
Platzhaltern, Dateiinhalt und Anleitung zum Neu-Erzeugen): Projektdateien,
normalisierte Flag-, Listen- und Hash-Textdateien und die Skripte, mit denen
sie entstanden. Die Textdateien tragen Platzhalter statt Rechnerpfaden:
`${PIO_HOME}`, `${FW}`, `${TC}`, `${PY}`, `${SCRATCH}`, `${PROJ}`, `${PROJ2}`.
Die Skripte in `tools/ref-pio/scripts/` (`extract.py`, `analyze.py`,
`diff_artifacts.py`, `compare_logs.py`, `path_strings.py`, `capture_state.ps1`)
laufen ohne Rechnerpfade. Ein Normalisierungsskript gibt es **nicht**: Wer die
Rohdaten neu erzeugt, ersetzt die Pfade von Hand oder mit einem Wegwerfskript
durch die Platzhalter (README, Schritt 5).
Binärdateien (ELF, Map, `.bin`) und Rohlogs liegen **nicht** im Repo; ihre
Hashes stehen in den Textdateien (s. [[#^9-5]], [[#^9-6]]). Die Hashes gelten
für einen Build mit dem Framework-Pfad
`C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32`.

## 9.1 Referenzbuild: Aufbau und Compiler (2026-11-12)

**Frage:** Wie lässt sich der Referenzbuild reproduzierbar aufsetzen, und
welcher Compiler baut tatsächlich? ^9-1

**Messung:** Wegwerf-Projekt außerhalb des Repos. `platformio.ini` enthielt nur
`platform = platformio/espressif32@6.10.0`, `board = nodemcu-32s`,
`framework = arduino`, `monitor_speed = 115200`. `src/main.cpp` rief
`Serial.begin(115200)` und gab im `loop` jede Sekunde
`Serial.printf("Hello ESP32 NodeMCU #%lu\n", counter)` aus (Zähler ab 0,
`delay(1000)`). `pio run -v` lief dreimal erfolgreich (Exit 0, keine
Warnungen, keine Downloads); `~/.platformio` (`packages`, `platforms`,
`pio pkg list --global`) blieb unverändert. Der LDF meldete „No dependencies".
Compiler-Version aus dem `.comment` der erzeugten Objekte und aus dem ELF.

**Befund:**

- Der Compiler ist gcc 8.4.0 (crosstool-NG esp-2021r2-patch5) aus
  `toolchain-xtensa-esp32@8.4.0+2021r2-patch5`. Im ELF stehen zusätzlich
  `GCC 5.2.0` und `GCC 4.8.5` aus den vorkompilierten Blobs.
- Alle Compiles laufen über `@tmpXXXX.tmp`-Response-Dateien (ca. 23,8 kB) mit
  `/`-Pfaden.
- Es wird keine Library kompiliert, und es gibt keinen Assembler-Aufruf: weder
  Core noch Variante enthalten eine `.S`-Datei.

**Konsequenz:** Die Toolchain-Wahl (gcc 8.4.0) aus [[plan_build]] E3 ist am
Build selbst belegt. T4 baut die `cc_toolchain` für genau diesen Compiler;
`.S`-Regeln sind für den ersten Wurf nicht nötig. Die Response-Dateien sind
ein PlatformIO-Mittel gegen die Kommandozeilenlänge, kein Teil der Referenz,
und werden unter Bazel nicht nachgebildet (aber s. [[#^9-6]] zur Wirkung der
`/`-Pfade).

## 9.2 Compile-Flags, Defines und Includes (2026-11-12)

**Frage:** Mit welchen Flags, Defines und Include-Pfaden übersetzt PlatformIO
Core und `main.cpp`, und was davon muss Bazel nachbilden? ^9-2

**Messung:** Auswertung der `-v`-Ausgabe aller 47 Compiles (Reihenfolge wie im
Log, Response-Dateien aufgelöst). Rohdaten: `tools/ref-pio/flags/compile_*.txt`
sowie `tools/ref-pio/lists/defines.txt`, `includes_core.txt` und
`includes_main.txt`.

**Befund:**

- **C++-Flags** (Core und `main`), in Reihenfolge: `-Wno-frame-address
  -std=gnu++11 -fexceptions -fno-rtti -Os -mlongcalls -ffunction-sections
  -fdata-sections -Wno-error=unused-function -Wno-error=unused-variable
  -Wno-error=deprecated-declarations -Wno-unused-parameter -Wno-sign-compare
  -ggdb -freorder-blocks -Wwrite-strings -fstack-protector
  -fstrict-volatile-bitfields -Wno-error=unused-but-set-variable
  -fno-jump-tables -fno-tree-switch-conversion -MMD`.
- **C-Flags:** dieselben, aber statt `-std=gnu++11 -fexceptions -fno-rtti`
  steht `-std=gnu99 -Wno-old-style-declaration`; Compiler
  `xtensa-esp32-elf-gcc`. Alle 20 Core-C++-Dateien haben untereinander
  identische Flag-Vektoren, ebenso alle 26 Core-C-Dateien.
- Nur der Core hat `-DARDUINO_CORE_BUILD` (alle 46 Core-Dateien, nicht
  `main.cpp`); nur `main.cpp` hat `-Isrc` als erstes `-I`.
- **Includes:** Der Core hat 196 `-I` (kein `-isystem`, kein `-include`),
  beginnend mit `tools/sdk/esp32/include/newlib/platform_include` und endend
  mit `.../fb_gfx/include`, `tools/sdk/esp32/dio_qspi/include` (Nr. 194),
  `cores/esp32` (195), `variants/nodemcu-32s` (196). `main.cpp` hat 197: `src`
  vorn, danach dieselben 196 in gleicher Reihenfolge.
- **Defines** (Original-Reihenfolge; Core 18, `main` 17): `PLATFORMIO=60116`,
  `ARDUINO_NodeMCU_32S`, `HAVE_CONFIG_H`,
  `MBEDTLS_CONFIG_FILE="mbedtls/esp_config.h"`, `UNITY_INCLUDE_CONFIG_H`,
  `WITH_POSIX`, `_GNU_SOURCE`, `IDF_VER="v4.4.7-dirty"`, `ESP_PLATFORM`,
  `_POSIX_READER_WRITER_LOCKS`, `ARDUINO_ARCH_ESP32`, `ESP32`,
  `F_CPU=240000000L`, `ARDUINO=10812`, `ARDUINO_VARIANT="nodemcu-32s"`,
  `ARDUINO_BOARD="NodeMCU-32S"`, `ARDUINO_PARTITION_default`, nur im Core
  `ARDUINO_CORE_BUILD`.
- **Abhängigkeiten der Defines:** vom Board hängen `ARDUINO_NodeMCU_32S`,
  `F_CPU`, `ARDUINO_VARIANT` und `ARDUINO_BOARD` ab; von der Partitionstabelle
  `ARDUINO_PARTITION_default`; vom Flash-Modus `dio` der Pfad `dio_qspi` in
  `-I` und `-L` sowie `bootloader_dio_40m.elf`. `PLATFORMIO` kommt vom
  PIO-Core und wird in `cores/` und `tools/sdk/esp32` nirgends verwendet.

**Konsequenz:** T4/T6/T7 bilden alle `-std/-O/-m/-f/-W`-Flags in
Log-Reihenfolge nach, einschließlich `-ggdb`, `-freorder-blocks` und
`-Wwrite-strings`, dazu die 196 Includes in Reihenfolge und die Defines.
`-DPLATFORMIO=60116` wird weggelassen (PlatformIO-spezifisch, ohne Wirkung;
s. [[decisions]]), `ARDUINO_CORE_BUILD` setzt nur der Core. Ohne Wirkung aufs
Image und darum nicht nachzubilden: `-MMD` und die `@tmp`-Response-Dateien.
`compile_commands.json` taugt nicht als Referenz: Sie ist nicht wörtlich
(Backslashes, nur ein absoluter Compilerpfad).

## 9.3 Quellen-Inventar des Cores (2026-11-12)

**Frage:** Was genau wird aus dem Framework kompiliert, und was davon muss
nach `libs/arduino_esp32/` kopiert werden? ^9-3

**Messung:** Zuordnung der 47 Compiles und der nicht kompilierten Dateien in
`cores/esp32` und `variants/nodemcu-32s`.

**Befund:**

- 46 Core-Dateien (20 `.cpp`, 26 `.c`, darunter `libb64/cdecode.c` und
  `libb64/cencode.c`) plus `src/main.cpp` ergeben 47 Compiles.
- 58 Dateien werden nicht kompiliert: alle Header, `libb64/AUTHORS`,
  `LICENSE` und `variants/nodemcu-32s/pins_arduino.h`. Die Variante hat keine
  Quellen.
- Die Objekte gehen per `gcc-ar rc` und `ranlib` ins Archiv
  `libFrameworkArduino.a`.
- Eine `.S`-Datei gibt es weder im Core noch in der Variante. Die frühere
  Angabe „46 Dateien `.c/.cpp/.S`" in [[plan_build]] war damit ungenau.

**Konsequenz:** T6 kopiert Core und Variante vollständig (auch die 58
nicht kompilierten Dateien, wegen der Randbedingung „alle Quellen im Repo")
und legt nur die 46 Quelldateien als `srcs` an. `libFrameworkArduino.a`
entspricht dem `cc_library` des Cores.

## 9.4 Link-Aufruf und SDK-Libs (2026-11-12)

**Frage:** Wie sieht der Link-Aufruf aus, und welche SDK-Libs aus welchen
Ordnern gehen in welcher Reihenfolge hinein? ^9-4

**Messung:** Link-Zeile aus `pio run -v` (Rohdaten: `tools/ref-pio/flags/link.txt`
und `link_breakdown.txt`, `tools/ref-pio/lists/sdk_libs_link_order.txt`),
Archivinhalte von `lib/`, `ld/` und `dio_qspi/`, Map
des Builds.

**Befund:**

- **Reihenfolge der Link-Zeile:** `-o firmware.elf -mlongcalls
  -Wno-frame-address -Wl,--cref -Wl,--gc-sections -fno-rtti -fno-lto`; die
  `--wrap` für `esp_log_write`, `esp_log_writev`, `log_printf` und `longjmp`;
  `-Wl,--undefined=uxTopUsedPriority`; 9x `-T`; 21x `-u`; `-Wl,-Map=...`;
  `src\main.cpp.o`; die `-L`-Pfade; zuletzt `-Wl,--start-group
  libFrameworkArduino.a <433 -l-Einträge> -Wl,--end-group`.
- **`-T` (9x, alle in `tools/sdk/esp32/ld`):** `esp32.rom.redefined.ld`,
  `memory.ld`, `sections.ld`, `esp32.rom.ld`, `esp32.rom.api.ld`,
  `esp32.rom.libgcc.ld`, `esp32.rom.newlib-data.ld`, `esp32.rom.syscalls.ld`,
  `esp32.peripherals.ld`. Das Board-Feld `build.arduino.ldscript =
  esp32_out.ld` taucht im Link nicht auf.
- **`-u` (21x):** `ld_include_hli_vectors_bt`, `_Z5setupv`, `_Z4loopv`,
  `esp_app_desc`, 4x `pthread_include_*`, `include_esp_phy_override`,
  `ld_include_highint_hdl`, `start_app`, `start_app_other_cores`,
  `__ubsan_include`, `__assert_func`, `vfs_include_syscalls_impl`, `app_main`,
  4x `newlib_include_*`, `__cxa_guard_dummy`.
- **`-L` in dieser Reihenfolge:** Build-Ordner, `<sdk>\lib`, `<sdk>\ld`,
  `<sdk>\dio_qspi`.
- **Libs:** 433 `-l`-Einträge, 113 verschiedene Namen, davon 96 mehrfach
  (`esp_phy` 8x; `newlib`, `pthread`, `cxx` je 7x; der Kern-IDF-Block 6x;
  WLAN-Blobs und `mbedtls_2`/`crypto`/`x509` je 5x; `phy`, `rtc` je 3x;
  Erweiterungs-Libs je 2x).
- **Herkunft:** 100 Archive aus `tools/sdk/esp32/lib`, 8 aus
  `tools/sdk/esp32/ld` (`btdm_app`, `cat_face_detect`, `human_face_detect`,
  `color_detect`, `mfn`, `dl`, `phy`, `rtc`), `spi_flash` nur aus
  `dio_qspi`; `c`, `m`, `stdc++`, `gcc` aus der Toolchain. Jedes `.a` in
  `lib/`, `ld/` und `dio_qspi/` wird verlinkt.
- Alles steht in einer Gruppe zusammen mit `libFrameworkArduino.a`;
  `main.cpp.o` steht davor.
- **Map:** 682 Archiv-Member aus 51 Archiven. Erstes Auftreten:
  `libFrameworkArduino`, `libdriver`, `libapp_update`, `libbootloader_support`,
  `libspi_flash` (aus `dio_qspi`), `libnvs_flash`, `libpthread`, `libesp_phy`,
  `libesp_system`, `libesp_rom`, `libhal`, `libvfs`, `libesp_wifi`, `liblog`,
  `libheap`, `libsoc`.

**Konsequenz:** T5 legt die Libs aus `lib/`, `ld/` und `dio_qspi/` als
`cc_import` an und gibt sie in der Referenz-Reihenfolge in eine Link-Gruppe
(433 Einträge samt Wiederholungen; Liste in `tools/ref-pio/lists/sdk_libs_link_order.txt`, mit Herkunft in
`sdk_libs_link_order_annotated.txt`). Für
`spi_flash` zählt nur die Variante aus `dio_qspi`. T7 bildet die komplette
Link-Zeile nach: `-T`, `-u`, `--wrap`, `--undefined`, `--gc-sections`,
`-L`-Reihenfolge, Gruppe, auch `-Wl,--cref` und `-Wl,-Map` (ohne Wirkung aufs
Image, aber umgesetzt, [[research_build_firmware#^9-15]]). Nicht nachzubilden:
`checkprogsize`.

## 9.5 Images und Größen (2026-11-12)

**Frage:** Wie entstehen die Images, und welche Größen und Adressen gelten als
Messlatte? ^9-5

**Messung:** `pio run -v` (Aufrufe der Image-Schritte), `pio`-Zusammenfassung,
`xtensa-esp32-elf-size`, Dateigrößen, Symboltabelle, SHA-256 der Artefakte.
Rohdaten: `tools/ref-pio/flags/esptool_elf2image.txt`, `bootloader_cmd.txt`,
`partitions_cmd.txt` sowie `tools/ref-pio/artifacts/sha256.txt`, `elf_facts.txt`
und `map_facts.txt`.

**Befund:**

- **Aufrufe** (jeweils mit dem Python aus `~/.platformio/penv`):
  - `bootloader.bin`: `esptool.py --chip esp32 elf2image --flash_mode dio
    --flash_freq 40m --flash_size 4MB -o bootloader.bin
    <fw>\tools\sdk\esp32\bin\bootloader_dio_40m.elf`.
  - `partitions.bin`: `gen_esp32part.py -q <fw>\tools\partitions\default.csv
    partitions.bin`.
  - `firmware.bin`: `elf2image` wie beim Bootloader, zusätzlich
    `--elf-sha256-offset 0xb0`.
  - `boot_app0.bin` wird nur referenziert (Offset `0xe000`), nicht erzeugt.
- **Größen:** PlatformIO meldet RAM 21464 von 327680 B (6,6 %) und Flash
  267193 von 1310720 B (20,4 %). `xtensa-esp32-elf-size`: text 197273,
  data 70176, bss 4937.
- **Dateigrößen (Byte):**

  | Datei | Größe |
  |---|---|
  | `firmware.elf` | 5974008 |
  | `firmware.bin` | 267552 |
  | `bootloader.bin` | 17536 |
  | `partitions.bin` | 3072 |
  | `boot_app0.bin` | 8192 |
  | `firmware.map` | 9262587 (76016 Zeilen) |

- **Symbole:** `setup` `0x400d13c0` (Größe `0x24`), `loop` `0x400d13e4`
  (`0x22`), `app_main` `0x400d30ec` (`0x28`), `loopTask` `0x400d30c0`.
- **SHA-256** (Projekt am Ausgangspfad):

  | Datei | SHA-256 |
  |---|---|
  | `bootloader.bin` | `3d234a7471f67b013686dabd4dee7c1fa915c9928463616a94bc9297acf1abf8` |
  | `partitions.bin` | `148b959cbff1c38aa8e1d5c0ba9d612c54997b945e56a63f41223eef650653a1` |
  | `boot_app0.bin` | `f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0` |
  | `firmware.bin` | `3a6b31fe006ec46833335da7800f35a9ea8b82fcac74c8603927cb3e70a03a81` |
  | `firmware.elf` | `1aacab94ea3366ca8339bf78b0954405bd4e60f1bd3d2de2b87b5b1607278ac7` |

**Konsequenz:** T8 braucht je eine Regel für `elf2image` (dio/40m/4MB, bei der
Firmware zusätzlich `--elf-sha256-offset 0xb0`) und `gen_esp32part.py -q`;
`bootloader.bin`, `partitions.bin` und `boot_app0.bin` sind direkt gegen die
Hashes vergleichbar (der Bootloader entsteht aus dem fertigen
`bootloader_dio_40m.elf`, die Partitionstabelle aus `default.csv`). Die
Größen aus T7 liegen in der Nähe der Referenzwerte, wenn Flags und
Link-Aufbau stimmen. `firmware.bin` ist nur unter dem Framework-Pfad aus der
Einleitung byte-gleich reproduzierbar (s. [[#^9-6]]).

## 9.6 Reproduzierbarkeit und `__FILE__` (2026-11-12)

**Frage:** Wie reproduzierbar sind die Artefakte, und was beeinflusst die
Bytes des Images? ^9-6

**Messung:** Build am Ausgangspfad nach `clean`; Build in einem Projekt an
anderem Pfad; byteweiser Vergleich von ELF, Map und `.bin`; Suche nach
Pfaden in `firmware.bin`. Rohdaten: `tools/ref-pio/artifacts/repro_diff_*.txt`,
`compare_*.txt` und `embedded_strings.txt`.

**Befund:**

- **Gleicher Pfad nach `clean`:** alle Artefakte byte-gleich, auch ELF und Map.
- **Anderer Projektpfad:** `bootloader.bin`, `partitions.bin` und Map gleich.
  Das ELF ist 56 Byte größer (nur `.debug_str` und `.debug_info`, das
  DWARF-Arbeitsverzeichnis). `firmware.bin` unterscheidet sich nur in 65 Byte:
  `[0xb0,0xd0)` (SHA-256 des ELF, wegen `--elf-sha256-offset`) und
  `[0x414ff,0x41520)` (Prüfsummenbyte plus angehängter Image-Hash).
- **Pfade im Image:** `firmware.bin` enthält `__FILE__`-Strings mit absoluten
  Framework-Pfaden
  (`C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32/cores/esp32/HardwareSerial.cpp`,
  ebenso `esp32-hal-misc.c`, `esp32-hal-uart.c`, `esp32-hal-cpu.c` und
  `/C:/.../hal/gpio_ll.h`). Der Projektpfad steht nicht im Image.
- Der Zeitstempel „Mar 5 2024 12:36:24" kommt aus dem vorkompilierten
  `esp_app_desc` und ist konstant.
- Die Umwandlung der Pfade auf `/` in den Response-Dateien ist nicht neutral:
  Sie wirkt über `__FILE__` aufs Image.

**Konsequenz:** Ein byte-gleiches `firmware.bin` setzt voraus, dass Bazel dem
Compiler dieselben Framework-Pfade als `__FILE__` liefert. Der Build bildet
darum die Quellpfade im Repo per `-fmacro-prefix-map` (und passend für Header)
auf den PlatformIO-Framework-Pfad ab (`/`-Pfade, wie PlatformIO sie dem
Compiler gibt); der Preis, bewusst akzeptiert: Der Pfad mit dem
Windows-Benutzernamen steht dauerhaft im Image (s. [[decisions]]). Dann
dürfen sich nur die vom ELF-Hash abhängigen Bytes unterscheiden: `0xb0..0xcf`,
das Prüfsummenbyte und der Image-Hash am Ende. Der DWARF-Pfad (`.debug_*`)
ändert das ELF, aber nicht das Image außer über den ELF-Hash.

**Nachtrag (T4):** `-fmacro-prefix-map` ist mit gcc 8.4.0 machbar und
schreibt `__FILE__` in Quelle und über `-I` eingebundenem Header um, ohne
DWARF zu ändern ([[#^9-7]]). Die Herkunft des führenden `/` in
`/C:/.../hal/gpio_ll.h` ist geklärt ([[research_build_core#^9-14]]).

## 9.7 Xtensa-Toolchain unter Bazel (2026-11-12)

**Frage:** Baut eine eigene `cc_toolchain` den Xtensa-gcc 8.4.0 unter Bazel mit
den Flags der Referenz, wie weit stimmen die Ergebnisse mit PlatformIO überein,
und was kostet der Weg an Pfadbudget? ^9-7

**Messung:** `//tools/toolchain:smoke` (`cc_library` aus einer `.c`- und einer
`.cpp`-Datei) und `smoke_link` (Link ohne SDK) mit dem Standard `--config=esp32`;
Befehlszeilen per `aquery`; Vergleich der Objekte und des Archivs mit einem
Compile bzw. `gcc-ar rc` + `gcc-ranlib` mit der Referenz-Befehlszeile; Länge der
von gcc geöffneten Pfade im Execroot; `-fmacro-prefix-map` und `-ffile-prefix-map`
an Quelle und Header mit relativen und absoluten Pfaden; negative Versionsprüfung
an der Repo-Regel; Aufrufe aus `C:\` in pwsh 7, Windows PowerShell 5.1, mit
minimalem PATH ohne MSYS2 und im VS-Code-ähnlichen Aufruf.

**Befund:**

- **Flag-Äquivalenz:** Die Compile-Flags stimmen in Inhalt und Reihenfolge mit
  [[#^9-2]] überein. Nach `objcopy --strip-debug` sind die Objekte byte-gleich
  zu einem Compile mit der Referenz-Befehlszeile; `DW_AT_producer` ist
  identisch. Objekte sind Xtensa-ELF (`e_machine` 0x5e), `.comment` nennt
  `GCC: (crosstool-NG esp-2021r2-patch5) 8.4.0`. `gcc-ar rcs` (Bazel) und
  `gcc-ar rc` + `gcc-ranlib` (Referenz) ergeben ein byte-gleiches Archiv.
  `smoke_link` linkt ohne SDK (EXEC Xtensa).
- **Abweichungen von der Referenz:**

  | Abweichung | Grund / Wirkung |
  |---|---|
  | `-MD -MF <obj>.d` statt `-MMD` | Bazel braucht die `.d` an festem Ort inklusive System-Header; keine Wirkung aufs Objekt |
  | `-iquote .` und `-iquote bazel-out/...` | Suchreihenfolge bei `#include "..."` |
  | relative Quellpfade | wirken auf `__FILE__` und DWARF; T6 gleicht per `-fmacro-prefix-map` an (E16) |
  | Compiler über `external\+esp_toolchain+xtensa_gcc\bin\...` statt PATH | nur DWARF |
  | Umgebung `PWD=/proc/self/cwd` (rules_cc) | keine Wirkung |
  | Link ohne `--cref`/Map, ohne `-T`/`--wrap`/`-u`/Libs | kommt in T5/T7 |

  Nicht gesetzt: `-DPLATFORMIO`, alle `-D`/`-I`, Datums-Redaktion.
  `__DATE__`/`__TIME__` werden nicht redigiert: Eigener Code, der sie benutzt,
  macht das Image zeitabhängig (T8).
- **Compile-Modi:** Die Toolchain hat `no_legacy_features` und keine
  dbg/opt/fastbuild-Features; `-c opt` und `-c dbg` erzeugen dieselbe
  Befehlszeile (per `aquery` belegt). Bazel fügt keine eigenen Flags ein.
- **Toolchain-Auflösung:** `--toolchain_resolution_debug` wählt
  `//platforms:esp32` → `@xtensa_gcc//:cc_toolchain`. Bei esp32 wird nur das
  leichte `local_config_cc_toolchains` geholt, keine MSVC-Suche. Der
  Konfigurationsordner heißt `x64_windows-fastbuild`, nicht `xtensa-fastbuild`
  wie im Pfadbudget von T2 angenommen ([[research_build_umgebung#^9-10]], f).
- **x86:** Mit der Host-C++-Erkennung nahm `--config=x86` die
  MSVC-Autokonfiguration, je nach Visual Studio mit unterschiedlichem Ergebnis
  („The target you are compiling requires Visual C++ build tools"). Mit
  abgeschalteter Erkennung fehlt die Toolchain eindeutig („No matching
  toolchains found for types @@bazel_tools//tools/cpp:toolchain_type"); beim
  ESP32-Build ändert sich nichts. Die Wirkung auf `bazel test` ist nicht belegt.
  Bei `--config=x86` warnt Bazel, dass `--platforms` doppelt gesetzt wurde; die
  letzte Angabe gewinnt.
- **Repo-Regel:** Der Toolchain-Ordner kommt aus `ESP_TOOLCHAIN_DIR` (von `bz`
  im Client-Prozess gesetzt, `--repo_env` nicht nötig; gleicher Wert → kein
  Neu-Fetch, anderer Wert → Neu-Fetch). `name` und `version` der `package.json`
  müssen zum Pin `toolchain` aus `tools/pio-pins.yaml` passen, `gcc --version`
  zu `gcc_build` und `gcc_version`; Bazel beobachtet die Pin-Datei. Negativ
  belegt: Ordner der Version 11.2.0, falscher Versions-Pin und falscher
  `gcc_build` brechen jeweils mit Exit 1 und Meldung ab. `bz clean --expunge`
  lässt die PlatformIO-Toolchain intakt (gleiche Datei- und Bytezahl vorher und
  nachher); unter `_build` liegen Junctions auf sie.
- **Pfadbudget (Grenze 259, Execroot 64 Zeichen):** Längster tatsächlich
  benutzter Toolchain-Header `no-rtti/bits/cpu_defines.h` im Rohpfad 228
  Zeichen (Spielraum 31), längster Toolchain-Header ohne `pb_ds`/`psram` 233
  (26), längster Header der `psram`-Multilib 245 (14). Quelle `smoke.cpp` 90,
  Objekt/`.d` 138, `g++.exe` 128, `cc1plus` 153, `as.exe` 177 (Spielraum 82).
  gcc öffnet Header über den **rohen** Pfad
  `bin\../lib/gcc/xtensa-esp32-elf/8.4.0/../../../../...`: roh 269 Zeichen
  (normalisiert 214) → „No such file", roh 250 → gefunden. Der
  Toolchain-Präfix im Execroot ist 99 Zeichen lang (78 beim PlatformIO-Pfad,
  also 21 mehr). 8 interne Header unter `ext/pb_ds/detail` sind unter Bazel
  nicht erreichbar, alle anderen 959 gehen.
- **`-fmacro-prefix-map` / `-ffile-prefix-map` (gcc 8.4.0):** Beide werden ohne
  Warnung akzeptiert. Mit relativen Pfaden wie unter Bazel schreibt
  `-fmacro-prefix-map=<alt>=<neu>` `__FILE__` in der Quelle und im über `-I`
  eingebundenen Header um (z. B. nach
  `C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32/tools/sdk/esp32/include/hal/gpio_ll.h`);
  DWARF bleibt unverändert. `-ffile-prefix-map` schreibt zusätzlich
  `.debug_line` und `DW_AT_name` um, `DW_AT_comp_dir` nicht. Bei absoluten
  Pfaden passt der Präfix unabhängig von Trenner und Groß-/Kleinschreibung,
  ersetzt wird nur der Präfix, der Rest behält seine Trenner: Für ein
  PlatformIO-gleiches `__FILE__` muss der Pfad nach dem Präfix ein `/`
  enthalten (unter Bazel gegeben). Das führende `/` in
  `/C:/.../hal/gpio_ll.h` ist geklärt ([[research_build_core#^9-14]]).
- **Shells:** `bz version` und `bz build //tools/toolchain:smoke` laufen aus
  `C:\` in allen genannten Shell-Varianten; `setup.ps1` bleibt grün. Serverneustart
  beim PATH-Wechsel und `cmd` unter MSYS2: [[research_build_umgebung#^9-10]].

**Konsequenz:** Die Toolchain erzeugt, was PlatformIO erzeugt; die Abweichungen
sind erklärt und ohne Wirkung aufs Objekt außer Pfaden. T5/T6 messen die
Pfadlängen der eigenen Dateien, weil der Toolchain-Spielraum nur 31 Zeichen
beträgt; T6 setzt `-fmacro-prefix-map` um ([[research_build_core#^9-14]]).
Weitere Hinweise für spätere Tasks stehen an T5-T7 in [[plan_build]]. Die
Entscheidungen zu Modulversionen, Host-Erkennung, Toolchain-Ort und PATH stehen
in [[decisions]].
