---
type: research
topic: build
status: aktuell
---

# Research: Arduino-Core unter Bazel

Befunde aus dem Bau des Arduino-Cores `libs/arduino_esp32/` (T6 in
[[plan_build]]): Vendoring und Lizenz, Byte-Vergleich der Core-Objekte mit der
Referenz, `__FILE__`, Prefix-Map, mbedtls, Befehlszeile und Pfadbudget.
Fortsetzung von [[research_build]] (9.1-9.7), [[research_build_sdk]] (9.8) und
[[research_build_umgebung]] (9.9-9.11). Vergangenheit, mit Datum.

## 9.12 Core vendoren und Lizenz (2026-11-12)

**Frage:** Lässt sich der Core als vollständige, prüfbare Kopie ins Repo
holen, und unter welcher Lizenz steht er? ^9-12

**Messung:** `tools/ps/vendor-arduino.ps1` (Prüfmodus und `-Update`) im echten
Repo und an Repo-Kopien im Scratchpad, je unter pwsh 7 und Windows PowerShell
5.1 (Prüfmodus grün; 1 Byte geändert, Datei gelöscht, Zusatzdatei, `-Update`
zweimal, `-Update` nach Manipulation, geänderter Pin, fehlendes Framework,
frischer Stand byte-gleich zum Repo, Sitzung des Aufrufers unverändert);
`diff -r` der Kopie gegen das Framework; Zeilenenden und Kodierung; Lizenzvermerke
in den Datei-Köpfen.

**Befund:**

- **Kopie:** 104 Dateien (103 in `cores/esp32`, dazu `variants/nodemcu-32s/pins_arduino.h`),
  608.351 Byte, binär identisch zum Framework. Alle Dateien LF, kein CR, kein
  BOM; zwei Dateien mit UTF-8-Zeichen (`esp32-hal-tinyusb.c`, `HardwareSerial.h`).
  Dazu `VENDOR.md` (Herkunft: Upstream `espressif/arduino-esp32`, Version 2.0.17,
  `ARDUINO_ESP32_GIT_VER 0x5e19e086`, PlatformIO-Pin), `SHA256SUMS` und
  `BUILD.bazel`. `libs/arduino_esp32` ist nicht ignoriert.
- **Verhalten des Skripts:** Ohne Parameter nur prüfen (Kopie gegen
  `SHA256SUMS`, `VENDOR.md` gegen Kopie und Pin, die Quelle, falls das
  Framework vorhanden ist; Exit 1 bei Abweichung, Zusatzdateien nur Warnung).
  `-Update` prüft zuerst den Pin (Abbruch ohne Schreiben), kopiert `cores/esp32`
  und `variants/nodemcu-32s` binärgetreu, entfernt veraltete Dateien und fasst
  die Lockfiles nur bei Änderung an. `setup.ps1` ruft das Skript nie auf.
  Ein `-Update` ist ein sichtbarer Git-Diff.
- **Lizenz:** Gemischt, nicht „der Core steht unter LGPL". Vermerke in den
  Datei-Köpfen: Apache-2.0 in 45 Dateien, LGPL-2.1-or-later in 39, MIT in einer
  (`Udp.h`), gemeinfrei in fünf (`libb64/`: `LICENSE`, `cdecode.c/.h`,
  `cencode.c/.h`; `libb64/LICENSE` ist eine „Copyright-Only Dedication ... or
  Public Domain Certification"), ohne Vermerk 14 (u. a. `main.cpp`,
  `HardwareSerial.cpp`, `pins_arduino.h`, `AUTHORS`). Im kopierten Umfang liegt
  keine Gesamtlizenz. Die Aufstellung steht in `libs/arduino_esp32/VENDOR.md`;
  die SDK-Blobs sind davon unberührt.

**Konsequenz:** Die Kopie ist vollständig, prüfbar und nur von Hand
änderbar (Entscheidungen E29-E31). Die Lizenzlage ist je Datei zu lesen; für
eine Veröffentlichung des Repos ist sie zu klären, die Annahme „LGPL" gilt nicht.

## 9.13 Core-Objekte: Byte-Vergleich, Flags, Archiv (2026-11-12)

**Frage:** Erzeugt der Bazel-Build aus den 46 Core-Quellen dieselben Objekte,
dieselben Flags und dasselbe Archiv wie der Referenzbuild? ^9-13

**Messung:** `//libs/arduino_esp32:core_smoke` und das Archiv; Objekte gegen die
PlatformIO-Objekte des Referenzbuilds, roh und nach
`xtensa-esp32-elf-objcopy --strip-debug` (dazu Strings); `aquery` der
Compile-Aktionen gegen `tools/ref-pio/flags/compile_core_cpp.txt`,
`compile_core_c.txt` und `compile_core_cpp_main.txt`; Archiv-Mitglieder gegen
`tools/ref-pio/flags/ar.txt` und das Referenzarchiv; `nm` und `cquery`
(Provider); `g++ -###` zur Stellung von `-u`.

**Befund:**

- **Objekte:** Roh 0 von 46 byte-gleich; der Unterschied liegt nur im DWARF
  (`DW_AT_name` relativ, `comp_dir` = Execroot), `DW_AT_producer` ist
  identisch. Nach `--strip-debug` sind 45 von 46 byte-gleich, die Strings
  ebenfalls. Gleich: alle 19 `.cpp` des Cores, alle 20 `esp32-hal-*.c`,
  `libb64/cdecode.c`, `libb64/cencode.c`, `main.cpp`, `stdlib_noniso.c`,
  `wiring_pulse.c`, `wiring_shift.c`.
- **Abweichung:** `firmware_msc_fat.c`, nur 5 Byte im String
  `__DATE__ " " __TIME__` (Zeile 178; „15:43:26" gegen „12:46:57"); mit
  angeglichener Zeit byte-gleich. Die Referenz-`firmware.bin` enthält den
  String nicht (`embedded_strings.txt` nennt nur „Mar 5 2024"), der Linker
  verwirft die Datei offenbar.
- **Flags (aquery-Diff):** Defines: der Core hat 17 in Referenz-Reihenfolge
  (ohne `-DPLATFORMIO`, E17), `ARDUINO_CORE_BUILD` zuletzt; Abhängige bekommen
  16 (ohne `ARDUINO_CORE_BUILD`). String-Defines kommen gequotet an
  (`static_assert`-Stringvergleiche im Smoke bestehen). Includes: 196 `-I` in
  exakt der Referenz-Reihenfolge, kein `-isystem`. Einzige Abweichungen:
  `-MMD` -> `-MD -MF <d>` (ohne Wirkung aufs Objekt, [[research_build#^9-7]]),
  `-DPLATFORMIO` fehlt (E17), vier `-fmacro-prefix-map` (nur `__FILE__`, s.
  [[#^9-14]]), `-iquote .` und `-iquote bazel-out/...`.
- **Archiv:** `libFrameworkArduino.a` (Name wie die Referenz; die Bibliothek
  heißt `FrameworkArduino`, `//libs/arduino_esp32` ist ein Alias). Die
  Mitglieder-Reihenfolge ist identisch zu `tools/ref-pio/flags/ar.txt` und zum
  Referenzarchiv (Bazel übernimmt die `srcs`-Reihenfolge, `srcs` ist ordinal
  sortiert). Die Mitgliedsnamen weichen ab: `Esp.o` statt `Esp.cpp.o` (Bazel
  nimmt immer den Basisnamen ohne Quell-Endung, über `srcs` oder Toolchain
  nicht steuerbar); sie stehen nur in der Link-Map, nicht im ELF; keine
  Basisnamen-Kollision.
- **Symbole und Provider:** `nm`: `T app_main` in `main.o`, `T log_printfv` in
  `esp32-hal-uart.o`; `main.o` braucht `U _Z5setupv` und `U _Z4loopv` wie die
  Referenz. `cquery`: Owner `FrameworkArduino` liefert das Archiv und
  `-Wl,-u,_Z5setupv`, `-Wl,-u,_Z4loopv` (`linkopts`), Owner
  `//libs/pIO-IDF:sdk` die IDF-Flags. `g++ -###`: `-Wl,-u,X` ergibt auf der
  collect2-Zeile dasselbe `-u X` wie die Referenz, nur an anderer Position.

**Konsequenz:** Der Core ist bis auf DWARF und die Zeit in einem verworfenen
Objekt byte-gleich zur Referenz; T8 vergleicht Images, nicht Maps (E32). T7
sammelt Archiv und `-u` per `CcInfo` und klärt die Position von `-u` gegenüber
der Referenz (Stelle 2/3 der `-u`-Liste). Code mit `__DATE__`/`__TIME__` macht
ein Image zeitabhängig, sofern der Linker die Datei behält.

## 9.14 `__FILE__`, Prefix-Map, mbedtls, Befehlszeile und Pfadbudget (2026-11-12)

**Frage:** Stimmen die `__FILE__`-Pfade im Core mit der Referenz überein, woher
kommt das führende `/` in `/C:/.../hal/gpio_ll.h`, greift die richtige
mbedtls-Konfiguration, und hält der Core die Grenzen von Befehlszeile und
Pfadlänge? ^9-14

**Messung:** Strings der 46 Objekte und des Smoke-Objekts; Quellen der
SDK-Header (`assert.h`, `esp_assert.h`, `soc.h`, `gpio_ll.h`, `i2c_ll.h`);
Test mit geändertem `ESP_FRAMEWORK_DIR` (Neu-Auslösung der Repo-Regel und
aller Compiles, danach zurückgesetzt; `MODULE.bazel.lock` vorher und nachher
SHA-256-gleich); `#error`-Prüfung der mbedtls-Konfiguration im Smoke; Länge
der längsten Compile-Aktion; Länge der Pfade im Execroot (Grenze 259,
Konfigurationsordner `x64_windows-fastbuild`); Zielaufrufe `bz build //...`,
`//libs:all`, `//libs/pIO-IDF:all`, `//tools/toolchain:smoke`, `smoke_link`,
`sdk_smoke`, `--config=x86`; `setup.ps1` unter pwsh 7 und Windows PowerShell 5.1.

**Befund:**

- **`__FILE__`:** Alle Core-Strings tragen den PlatformIO-Pfad
  (`C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32/cores/esp32/...`),
  identisch zur Referenz. Eigene Quellen bleiben relativ (im Smoke
  `tools/idf/arduino_core_smoke.cpp` und `/tools/idf/arduino_core_smoke.cpp`).
  Der SDK-Header `gpio_ll.h` wird auch bei Abhängigen abgebildet.
- **Führendes `/` (Rest aus [[research_build#^9-6]] und [[research_build#^9-7]]):**
  `newlib/platform_include/assert.h:38` definiert `__FILENAME__` als
  `__builtin_strrchr("/" __FILE__, '/') + 1`; das Literal `"/C:/..."` bleibt im
  Objekt. Kette bei `gpio_ll.h`: `gpio_ll.h:50` `REG_SET_BIT`, `soc/soc.h:120/96`
  `ASSERT_IF_DPORT_REG`, `esp_common/include/esp_assert.h:28-31`
  `TRY_STATIC_ASSERT`, `assert()`; `i2c_ll.h` ruft `assert()` direkt auf. Das `/`
  entsteht mit der Abbildung von selbst.
- **Prefix-Map:** Die Toolchain-Repo-Regel liest `ESP_FRAMEWORK_DIR`; das
  Toolchain-Feature `esp32_macro_prefix_map` setzt auf jeder Compile-Aktion vier
  `-fmacro-prefix-map` (`libs/arduino_esp32/cores/esp32/`,
  `libs/arduino_esp32/variants/nodemcu-32s/`, `libs/pIO-IDF/include/`,
  `libs/pIO-IDF/dio_qspi/include/` auf die Gegenstücke unter `<FW>`, Tabelle
  `_FRAMEWORK_PREFIX_MAP` in `tools/toolchain/cc_toolchain_config.bzl`). Ein
  Testwert für `ESP_FRAMEWORK_DIR` löste Repo-Regel und alle 46 Compiles neu
  aus; die Strings enthielten den Testpfad. Verworfen: eine eigene Repo-Regel
  `esp_paths` mit `copts` (wirkt nur auf die eigenen Compiles, `src/main.cpp`
  mit SDK-Headern bekäme die Abbildung nicht).
- **mbedtls (Rest aus [[research_build_sdk#^9-8]]):** Mit `MBEDTLS_CONFIG_FILE`
  wird `mbedtls/port/include/mbedtls/esp_config.h` eingebunden;
  `MBEDTLS_ENTROPY_HARDWARE_ALT`, `MBEDTLS_PLATFORM_MEMORY` und
  `MBEDTLS_AES_ALT` sind gesetzt. Ohne das Define greift die
  Upstream-`mbedtls/config.h`, keines der drei ist gesetzt: Der Header-Smoke aus
  T5 lief mit der falschen Konfiguration, kompilierte aber trotzdem. Der neue
  Smoke prüft das per `#error`.
- **Befehlszeile:** Längste Compile-Aktion 11.337 Zeichen
  (`esp32-hal-sigmadelta.c`), Spielraum 21.430 bis 32.767; keine Param-Datei
  nötig.
- **Pfadbudget (Grenze 259):** Quelle 119 (`FunctionalInterrupt.cpp`,
  Spielraum 140); `.o`/`.d` 165 (`esp32-hal-sigmadelta.d`, 94); längster
  Repo-Header 146 (`portmacro_deprecated.h`, 113); Toolchain-Header normalisiert
  179 (`gthr-default.h`, 80); Toolchain-Header roh mit `bin\../...` 229
  (Spielraum 30, abgeleitet: +50 Zeichen wie in [[research_build#^9-7]]
  gemessen, nicht neu gemessen). Überall mehr als 25 Zeichen Spielraum;
  `--experimental_platform_in_output_dir` bleibt ungesetzt.
- **Ziele:** `bz build //...`, `//libs:all`, `//libs/pIO-IDF:all`,
  `//tools/toolchain:smoke`, `smoke_link` und `sdk_smoke` Exit 0.
  `--config=x86 //libs:all` Exit 0 („Target //libs:libs was skipped");
  `--config=x86 //...` Exit 1 wie bisher, weil `//tools/toolchain:smoke` kein
  `target_compatible_with` hat. `setup.ps1` unter beiden Shells Exit 0, SDK
  unverändert, `.env.local.ps1` nicht neu geschrieben. Pin-Dateien, `.bazelversion`,
  `MODULE.bazel(.lock)`, `.bazelrc`, `.gitignore`, `setup.ps1` und `libs/pIO-IDF/*`
  sind vorher/nachher SHA-256-gleich.
- **`//libs:all`:** Es gibt kein Ziel namens `all`, sondern die `filegroup`
  `:libs` (Label `//libs`). `//libs:all` ist Bazels Platzhalter für alle Regeln
  im Paket und baut ebenfalls alle Libs; ein Ziel `all` meldete bei jedem
  Aufruf „target pattern '//libs:all' is ambiguous" (getestet).

**Konsequenz:** Der `__FILE__`-Teil der Abnahme ist erfüllt; das führende `/`
braucht keine Sonderbehandlung; die Prefix-Map ist Toolchain-Sache (E33). Für
weitere Arduino-Libs (Folgeplan) müssen deren Ordner in `_FRAMEWORK_PREFIX_MAP`
ergänzt werden. T8 liest `boot_app0.bin`, `default.csv` und `gen_esp32part.py` über
`ESP_FRAMEWORK_DIR` aus dem Framework (E30). Als Label in `deps` gilt `//libs`
(E34). Die Entscheidungen stehen in [[decisions]].
