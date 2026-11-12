---
type: research
topic: build
status: aktuell
---

# Research: Firmware und Link-Regel unter Bazel

Befunde aus dem Bau der Firmware `//src:firmware` und der Link-Regel
`esp32_link` (T7 in [[plan_build]]): Aufbau der Link-Zeile, ELF- und Map-Vergleich
mit der Referenz, Vorab-Sonde für das Image, Pfadbudget und Regression (9.15-9.17),
dazu die Image-Regeln `esp32_image` und `esp_tools` (T8, 9.18-9.20). Die
Befunde zum Flash-Ziel (T9) stehen in [[research_build_betrieb]].
Fortsetzung von [[research_build]] (9.1-9.7), [[research_build_sdk]] (9.8),
[[research_build_umgebung]] (9.9-9.11) und [[research_build_core]]
(9.12-9.14). Vergangenheit, mit Datum.

## 9.15 Link-Regel `esp32_link`, Compile der eigenen Quelle (2026-11-12)

**Frage:** Lässt sich die Link-Zeile der Referenz ([[research_build#^9-4]]) mit
einer eigenen Regel in Inhalt und Reihenfolge nachbilden, und wie weit stimmt
der Compile von `src/main.cpp` mit der Referenz überein? ^9-15

**Messung:** `bz build //src:firmware`; Link-Aktion per `aquery` gegen
`tools/ref-pio/flags/link.txt` (nach Abbildung der Pfade); Link mit erzwungener
Param-Datei (`-c opt --min_param_file_size=1000`); Compile-Aktion von `main.cpp`
gegen `tools/ref-pio/flags/compile_main.txt`; Vergleich der Variante mit
Objekten gegen die Variante mit Archiven.

**Befund:**

- **Regel:** `esp32_link` (`tools/esp/firmware.bzl`) baut die Link-Zeile selbst und
  startet sie mit `ctx.actions.run`; Ausgaben `<name>.elf` und `<name>.map`, dazu
  der Provider `EspFirmwareInfo` (`elf`, `map`) für T8. Der Treiber (`g++`) und die
  Basis-Flags (`-mlongcalls -Wno-frame-address -Wl,--gc-sections -fno-rtti
  -fno-lto`) kommen aus der `cc_toolchain`. `-Wl,--cref` setzt die Regel direkt
  vor `-Wl,--gc-sections` (Referenz-Position); fehlt `--gc-sections` oder steht
  `--cref` schon da, bricht die Analyse ab.
- **Reihenfolge der Zeile:** Basis-Flags, `IdfLinkInfo.head_flags` (`--wrap`,
  `--undefined`, `-T`, `-u`), `-Wl,-Map=<name>.map`, Objekte der direkten
  Abhängigkeiten, `search_flags` (`-L`), `-Wl,--start-group`, transitive Archive
  (zuerst `libFrameworkArduino.a`), `lib_flags` (433 `-l` wörtlich samt Dubletten),
  `-Wl,--end-group`. Die `-u` der Abhängigen (Core: `_Z5setupv`, `_Z4loopv`)
  stehen als `-u <sym>` hinter dem ersten SDK-`-u`; damit ist die offene
  Position aus [[research_build_core#^9-13]] erledigt.
- **Einsammeln über `CcInfo`:** Direkte Abhängigkeiten liefern ihre Objekte
  (`LibraryToLink.objects`, also `main.o` direkt auf der Zeile wie in der
  Referenz); alle anderen ihr statisches Archiv in der Reihenfolge der
  `linker_inputs`. Der `linker_input` des SDK wird übersprungen (seine Flags
  kommen aus `IdfLinkInfo`, Attribut `sdk`, Standard `//libs/pIO-IDF:sdk`).
  `linkopts` außer `-u` lehnt die Regel ab. Aktions-Eingaben: Objekte, Archive,
  `IdfLinkInfo.inputs`, `additional_inputs` der Abhängigkeiten, alle
  Toolchain-Dateien. Die Variante mit Objekten statt Archiv ging und war
  byte-gleich; `--whole-archive` wurde nicht getestet und nicht gebraucht.
- **Zeilen-Diff gegen `link.txt`:** Es fehlt nur `-L.pio\build\nodemcu-32s`, ohne
  Wirkung: Der Ordner enthält nur `libFrameworkArduino.a`, das mit Pfad auf der
  Zeile steht, und kein `-l` löst dort auf. Gleich in Inhalt und Reihenfolge:
  4 `--wrap`, `--undefined`, 9 `-T`, 21 `-u` (`_Z5setupv` an Stelle 2,
  `_Z4loopv` an Stelle 3), 3 `-L`, die Gruppe mit dem Core-Archiv zuerst, danach
  433 `-l` wörtlich mit Dubletten. Sonst weichen nur Pfade ab (Treiber, ELF, Map,
  `main.o` statt `main.cpp.o`, Archivpfad); keine Param-Datei, kein Flag doppelt;
  515 statt 516 Argumente, 6243 statt 6177 Zeichen.
- **Param-Datei:** Normalerweise keine. Erzwungen entstand `firmware.elf-0.params`
  (6168 Byte, Format shell); das daraus gelinkte ELF war nach `--strip-debug`
  ebenfalls gleich der Referenz.
- **Verworfen: `cc_common.link`.** Die Feature-Reihenfolge der Toolchain ordnet
  dort die Zeile: `--cref` käme mitten in die Basis-Flags, Map und Objekt vor
  `-L`, und das Core-Archiv stünde in der Gruppe vor der `-l`-Liste. Das ginge nur
  mit einem Umbau der Toolchain-Features (E26 hatte das schon verworfen).
  `-Wl,--cref` und `-Wl,-Map` stehen damit doch auf der Link-Zeile; die Aussage
  „nicht nachzubilden" in [[research_build#^9-4]] galt für `cc_binary`. Der
  Kommentar „weggelassen: --cref, -Map" in `libs/pIO-IDF/BUILD.bazel` gilt weiter
  für `:sdk` selbst.
- **Aufbau:** `//src:app` (`cc_library`, `copts = ["-std=gnu++17"]`, Abhängigkeiten
  `//h:headers` und `//libs/arduino_esp32`) und `//src:firmware` (`esp32_link`) sind
  getrennte Ziele; beide sind ESP32-only. `//h:headers` (Regel `idf_headers`,
  `hdrs = glob(["*.h"])`, `include_dirs = [""]`) ist plattformneutral.
- **Compile-Flags von `main.cpp` gegen `compile_main.txt`:** Abweichungen: `-MMD`
  -> `-MD -MF <d>`, vier `-fmacro-prefix-map`, nach den Toolchain-Flags zusätzlich
  `-std=gnu++17` (`copts`), `-DPLATFORMIO` fehlt (E17), statt `-Isrc` stehen
  `-iquote .`, `-iquote bazel-out/...` und `-Ih` (erstes `-I`, gleiche Stelle).
  Gleich: 16 Defines in Referenz-Reihenfolge, danach 196 `-I` in
  Referenz-Reihenfolge (197 mit `-Ih`), kein `-isystem`. Wirkung aufs Objekt: keine.
- **Header `h/app_config.h`:** Der Sketch bindet ihn in Zeile 2 ein (`APP_SERIAL_BAUD`,
  `APP_GREETING`). `main.o` ist trotzdem nach `--strip-debug` byte-gleich zu
  `src/main.cpp.o` der Referenz (2628 Byte); roh weicht nur DWARF ab.

**Konsequenz:** Die Link-Zeile entspricht der Referenz bis auf Pfade und das
wirkungslose `-L`; `-Wl,--cref` setzt die Regel per Inhaltssuche (Alternative:
optionales Toolchain-Feature, hätte `tools/toolchain` geändert). Die
Entscheidungen zu Firmware-API, `h/` und `-L` stehen in [[decisions]]; der
Vergleich der Ergebnisse folgt in [[#^9-16]].

## 9.16 ELF-, Map- und Image-Vergleich mit der Referenz (2026-11-12)

**Frage:** Ist das gelinkte ELF gleichwertig zur Referenz, und was weicht beim
Image auf diesem ELF ab? ^9-16

**Messung:** `xtensa-esp32-elf-size`, `readelf -S`, `nm -n -S` und
`objcopy --only-section`/`--strip-debug` auf `bazel-bin/src/firmware.elf` und dem
Referenz-ELF; Map gegen die Referenz-Map nach Pfadnormalisierung;
`main.o` gegen `src/main.cpp.o`; Neubau nach `bz clean --expunge`; Strings des
Images; Vorab-Sonde nur im Scratchpad: `esptool elf2image` (dio/40m/4MB,
`--elf-sha256-offset 0xb0`) auf beiden ELFs, Byte-Diff der Images; Variante des
Sketchs mit `-std=gnu++11`.

**Befund:**

- **Größen und Symbole:** `size` text 197273, data 70176, bss 4937, gleich zur
  Referenz ([[research_build#^9-5]]). `readelf -S`: Namen, Adressen, Flags und
  alle ALLOC-Sektionen gleich; abweichend nur die Größen von `.debug_info`,
  `.debug_abbrev`, `.debug_line`, `.debug_str` (und dadurch die Offsets der
  Folgesektionen). Entry `0x400829ac` in beiden. `nm -n -S` (3280 Zeilen): Diff
  leer; `setup` `0x400d13c0` (0x24), `loop` `0x400d13e4` (0x22), `loopTask`
  `0x400d30c0`, `app_main` `0x400d30ec` (0x28).
- **Bytes des ELF:** Die 9 ALLOC-Sektionen sind per `objcopy --only-section`
  byte-gleich. Nach `--strip-debug` ist das ELF byte-gleich (557012 Byte, gleicher
  SHA-256 in beiden); roh verschieden (Bazel 6039140 Byte, Referenz 5974008), nur
  DWARF.
- **Map:** 682 „Archive member included"-Einträge gleich in Reihenfolge und Inhalt
  nach Pfadnormalisierung (Mitglieder `Esp.o` statt `Esp.cpp.o`, E32). Gleich:
  Memory Configuration, Allocating common symbols, Cross Reference Table. Das
  Speicher-Layout weicht nur in den `.debug_*`-Ausgabesektionen ab, bei den
  verworfenen Sektionen nur zwei Werte. Die Map hat 6,5 MB statt 9,3 MB wegen
  kürzerer Pfade.
- **Reproduzierbarkeit:** Nach `bz clean --expunge` und Neubau gleicher ELF-Hash,
  keine Compiler-Warnungen.
- **`-std`-Variante:** gnu++11 und gnu++17 ergeben nach `--strip-debug`
  byte-gleiche Objekte und ein byte-gleiches ELF. Der Unterschied liegt nur im
  Debug-Info: `main.o` roh 180652 statt 84600 Byte, ELF 6039140 statt 5966920
  Byte; `DW_AT_producer` nennt bei gnu++17 beide `-std`. Aufs Image wirkt der
  Standard nur über den ELF-Hash an `0xb0`.
- **Vorab-Sonde Image:** `elf2image` auf dem Referenz-ELF ergab wieder exakt den
  Referenz-Hash (`3a6b31fe...3a81`, [[research_build#^9-5]]); auf dem Bazel-ELF
  (gnu++17) `2be11076...d587`. Genau 65 Bytes wichen ab: `[0xb0,0xd0)` (SHA-256 des
  Bazel-ELF) und `[0x414ff,0x41520)` (Prüfsummenbyte und Image-Hash), maskiert
  also gleich ([[research_build#^9-6]]). Mit gnu++11 wichen 64 Bytes ab (ein
  Hash-Byte stimmte zufällig überein).
- **Inhalt des Images:** `Hello ESP32 NodeMCU #%lu` steht in ELF und Image. Im
  Image stehen nur `__FILE__`-Pfade unter
  `C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32/...`,
  `/IDF/...` und `/builds/idf/...`, kein Repo-Pfad (`src/`, `libs/`, `bazel-out`);
  die Strings sind bis auf Zufallsbytes im Hash-Bereich gleich zur Referenz.
  `main.cpp` benutzt kein `__FILE__`; im DWARF heißt die Quelle relativ
  `src/main.cpp`.

**Konsequenz:** Das ELF ist bis auf DWARF byte-gleich zur Referenz. Für T8 ist
der Byte-Vergleich des Images maskiert möglich: Mit dem Bazel-ELF weichen nur die
bekannten 65 Bytes ab. Der gewählte Standard gnu++17 kostet dafür nichts
(E16, A4). Die Provider-Felder `elf` und `map` aus [[#^9-15]] sind die Eingabe
von T8.

## 9.17 Pfadbudget, Befehlszeile und Regression (2026-11-12)

**Frage:** Halten Befehlszeile und Pfadlängen (Grenze 259 für den Xtensa-gcc,
[[research_build_umgebung#^9-10]]) für die Firmware, und bleibt der Rest des
Repos unberührt? ^9-17

**Messung:** Länge der Link-Aktion, der collect2-Zeile (`-v`), der Compile-Aktion
`main.cpp`, der Pfade von Quelle, Objekt und Header sowie des längsten vom Linker
geöffneten Pfads (`--trace`); Zielaufrufe in beiden Konfigurationen;
`setup.ps1` und `vendor-arduino.ps1`.

**Befund:**

- **Befehlszeile (Zeichen, Spielraum bis 32767):** Link-Befehl 6243 (argv relativ;
  mit absolutem Treiberpfad 6308), Spielraum 26524; collect2-Zeile 7998 (24769);
  Link mit Param-Datei ca. 110 (Datei 6168 Byte); Compile `main.cpp` 11194 (21573).
- **Pfade (Grenze 259, Spielraum in Klammern):** `main.o`/`.d` 121 (138 bis 259);
  `src/main.cpp` 77; `h/app_config.h` 79; längster Header normalisiert
  (`gthr-default.h`, `c++allocator.h`) 179 (80); derselbe als Rohpfad mit
  `bin\../...` 229 (30, abgeleitet: +50 Zeichen wie in [[research_build#^9-7]]);
  längster vom Linker geöffneter Pfad (`libstdc++.a`, no-rtti) 190 (69). `-H`
  zeigt unter Windows nur normalisierte Pfade; der Rohpfad ist abgeleitet, nicht
  direkt gemessen.
- **Ziele mit `--config=esp32` (Standard):** `bz build //...`,
  `//tools/toolchain:smoke_link`, `//libs/pIO-IDF:sdk_smoke`,
  `//libs/arduino_esp32:core_smoke`, `//libs:all` Exit 0.
- **`--config=x86`:** `//src:firmware` Exit 1 („incompatible and cannot be built,
  but was explicitly requested", normales Bazel-Verhalten bei explizitem Ziel;
  `--skip_incompatible_explicit_targets` ist nicht gesetzt); `//src:all` und
  `//libs:all` werden übersprungen (Exit 0); `//...` Exit 1 wie bisher, weil
  `//tools/toolchain:smoke` absichtlich kein `target_compatible_with` hat.
- **Skripte und Pins:** `setup.ps1` (pwsh 7 zweimal, Windows PowerShell 5.1) und
  `vendor-arduino.ps1` im Prüfmodus Exit 0; SDK, Pins und Lockfiles unverändert.
  Ein Lint-Kommando gibt es nicht.
- **Änderungen:** T7 ändert keine bestehende Datei: neu sind `tools/esp/`
  (`firmware.bzl`, `BUILD.bazel`), `src/` und `h/`; `tools/idf/idf.bzl`,
  `tools/toolchain/*`, `libs/*` und `setup.ps1` blieben unverändert.

**Konsequenz:** Alle Pfade und die Befehlszeile halten das Budget mit Spielraum
von mindestens 30 Zeichen (Rohpfad, abgeleitet); `--experimental_platform_in_output_dir`
bleibt ungesetzt. Als Test-Kommando in T11 bietet sich `bz build //src:firmware`
an. Das Verhalten von `--config=x86 //src:firmware` bleibt so und wird
dokumentiert, statt `--skip_incompatible_explicit_targets` zu setzen.

## 9.18 Image-Regeln `esp32_image` und Repo-Regel `esp_tools` (2026-11-12)

**Frage:** Lassen sich Bootloader, Partitionstabelle, `boot_app0.bin` und
`firmware.bin` ohne Bash und ohne Werkzeug außerhalb der Pins aus Bazel erzeugen,
und wie kommen `esptool.py`, `gen_esp32part.py` und die Framework-Dateien (E30) ins
Bazel-Repo? ^9-18

**Messung:** `bz build //src:image`; Befehlszeilen der vier Aktionen per `aquery`;
Probe-Regel für die Umgebung der Aktionen (Variablen, Lauf mit leerer Umgebung);
Neuauswertung nach Änderung von `ESP_ESPTOOL`, `ESP_FRAMEWORK_DIR`, einer Datei
hinter der Junction und der beobachteten `esptool.py`.

**Befund:**

- **Repo-Regel `esp_tools`** (`tools/esp/esp_tools.bzl`, Vorlage
  `esp_tools_repo.BUILD.tpl`; Muster wie `esp_toolchain`, der YAML-Parser ist
  kopiert, weil sich private Funktionen nicht laden lassen): liest `ESP_PYTHON`,
  `ESP_ESPTOOL` und `ESP_FRAMEWORK_DIR` per `getenv`, die Pins über das Label
  `//:tools/pio-pins.yaml`. Kanonischer Name `+esp_tools+esp_tools`; in
  `MODULE.bazel` per `use_repo_rule` eingebunden, `MODULE.bazel.lock` bleibt
  unverändert.
- **Prüfungen beim Fetch** (Abweichung: `[esp_tools] FEHLER: ...`): `package.json`
  neben `esptool.py` gegen `esptoolpy`; `package.json` des Frameworks gegen
  `framework`; `python --version` muss `Python <python_version>` liefern;
  `python esptool.py version` muss eine Zeile `<esptool_version>` enthalten; im
  Framework müssen `tools/gen_esp32part.py`, `tools/partitions/default.csv` und
  `tools/partitions/boot_app0.bin` existieren.
- **Inhalt des Repos:** `esptool.py` und `gen_esp32part.py` als Kopien (mit
  `rctx.watch` beobachtet), `esptool/` und `partitions/` als Junctions, `defs.bzl`
  mit `PYTHON = "<absoluter Pfad>"`, ein BUILD mit `:tools` (Provider
  `EspToolsInfo`) und `exports_files` für `partitions/*.csv` und
  `partitions/boot_app0.bin`. Der Benutzerpfad steht nur in `defs.bzl` und im
  erzeugten BUILD unter `_build`. Nicht von Bazel verfolgt: die
  Python-Installation und die penv-Pakete (z. B. pyserial); sie sind nur über
  `python_version` und `esptool_version` abgesichert.
- **Regel `esp32_image`** (`tools/esp/image.bzl`, dazu `esp_tools_info` mit
  `EspToolsInfo`): Attribute `firmware` (liefert `EspFirmwareInfo`),
  `bootloader_elf` (Standard `//libs/pIO-IDF:bootloader`, genau eine Datei, sonst
  Hinweis auf `setup.ps1`), `partition_table` (Standard
  `@esp_tools//:partitions/default.csv`), Board-Werte `chip`, `flash_mode`,
  `flash_freq`, `flash_size` (Standard esp32/dio/40m/4MB) und die Offsets
  `bootloader_offset` 0x1000, `partitions_offset` 0x8000, `boot_app0_offset`
  0xe000, `app_offset` 0x10000, `elf_sha256_offset` 0xb0 (wie PlatformIO; ändert
  das Ergebnis nicht). Der Kopfkommentar nennt die Herkunft jedes Werts
  (Board-JSON, `platformio-build.py`, `main.py:305`) und was bei einem anderen
  Board zu ändern ist. Ziel `//src:image` (ESP32-only).
- **Ausgaben:** `bazel-bin/src/image/{bootloader,partitions,boot_app0,firmware}.bin`
  (feste Namen in einem Unterordner mit dem Zielnamen). Aufruf des Pythons:
  `ctx.actions.run(executable = <Pfad als String>, arguments = [esptool.py |
  gen_esp32part.py, ...])`, ohne Bash, ohne `use_default_shell_env`, ohne `env`.
  `boot_app0.bin` ist eine `ctx.actions.symlink`-Aktion; ohne
  `--windows_enable_symlinks` liefert sie eine Kopie, ohne Developer Mode ist sie
  ungeprüft.
- **Umgebung der Aktionen** (Probe-Regel): Bazel gibt `SYSTEMDRIVE`, `SYSTEMROOT`,
  `TEMP` und `TMP` mit. Das penv-Python läuft sogar mit ganz leerer Umgebung
  (geprüft: `os.urandom`, `esptool.py version`).
- **Neuauswertung:** Ein Wiederholungslauf fetcht nicht neu. Eine Änderung von
  `ESP_ESPTOOL` wertet nur `esp_tools` neu aus, von `ESP_FRAMEWORK_DIR`
  `esp_tools` und `xtensa_gcc` (alle Aktionen danach Cache-Treffer). Eine Änderung
  hinter der Junction (`esptool/util.py`) startet die beiden `elf2image`-Aktionen
  neu, ohne Refetch; eine Änderung an der beobachteten `esptool.py` löst Refetch
  plus Aktionen aus. Nicht direkt getestet: ob eine Änderung an der
  Original-`gen_esp32part.py` einen Refetch auslöst (derselbe `rctx.watch`-
  Mechanismus ist an `esptool.py` belegt).

**Konsequenz:** Die Regeln brauchen weder Bash noch Werkzeuge außerhalb der Pins;
das Image hängt (E30) am Framework-Ordner und am PlatformIO-Python, geprüft nur
über Versionen. Das Risiko „Python und penv-Pakete nicht verfolgt" steht im Plan.
Der Vergleich der Ausgaben mit der Referenz folgt in [[#^9-19]].

## 9.19 Image-Vergleich mit der Referenz (2026-11-12)

**Frage:** Entsprechen die vier Aktionen der Referenz im Aufruf, und stimmen die
Dateien mit der Referenz überein (T8-Abnahme)? ^9-19

**Messung:** Befehlszeilen per `aquery` gegen `tools/ref-pio/flags/
esptool_elf2image.txt`, `bootloader_cmd.txt` und `partitions_cmd.txt`; SHA-256 und
Byte-Vergleich der `.bin`-Dateien gegen `tools/ref-pio/artifacts/sha256.txt`;
Maskierung und Golden-Hash; Neubau nach `bz clean --expunge` unter Windows
PowerShell 5.1 und pwsh 7.

**Befund:**

- **Argument-Diff:** Gleiche Argumente in gleicher Reihenfolge, Tokenzahl gleich
  (14 / 5 / 16). Bootloader: `esptool.py --chip esp32 elf2image --flash_mode dio
  --flash_freq 40m --flash_size 4MB -o <bootloader.bin>
  libs/pIO-IDF/bin/bootloader_dio_40m.elf`. Partitionen: `gen_esp32part.py -q
  <default.csv> <partitions.bin>`. Firmware: wie Bootloader plus
  `--elf-sha256-offset 0xb0`, `-o <firmware.bin> <firmware.elf>`. `boot_app0.bin`
  ist eine Symlink-Aktion (die Referenz erzeugt die Datei ebenfalls nicht, sie
  referenziert sie nur). Abweichungen nur bei Pfaden: Python ohne Anführungszeichen
  (derselbe penv-Python); Skript als Kopie in `@esp_tools` statt unter
  `${PIO_HOME}` bzw. `${FW}\tools`; Bootloader-ELF aus der SDK-Kopie
  `libs/pIO-IDF/bin` (SHA-geprüft) statt `${FW}\tools\sdk\esp32\bin`; `default.csv`
  hinter der Junction; Ausgaben unter `bazel-out/...` statt
  `.pio\build\nodemcu-32s\...`.
- **Byte-gleich zur Referenz:** `bootloader.bin` `3d234a74...abf8` (17536 Byte),
  `partitions.bin` `148b959c...53a1` (3072 Byte), `boot_app0.bin` `f94c5d78...17f0`
  (8192 Byte).
- **`firmware.bin`:** Bazel `2be11076...d587`, Referenz `3a6b31fe...` (roh
  ungleich), beide 267552 Byte. Genau 65 Bytes weichen ab, in zwei Bereichen:
  `[0xb0,0xd0)` und `[0x414ff,0x41520)`. `0xb0..0xcf` enthält `75fa59a8...061c`, den
  SHA-256 des Bazel-`firmware.elf` (6039140 Byte), bei der Referenz den SHA-256
  ihres ELF. In beiden Images ist das Hash-Flag (Byte 23) gleich 1 und die letzten
  32 Bytes sind der SHA-256 der davorliegenden Bytes; das Prüfsummenbyte bei
  0x414ff ist 0xce (Bazel) bzw. 0x72 (Referenz). Das sind genau die in
  [[research_build#^9-6]] erwarteten Bytes.
- **Golden-Hash:** Mit Maske (Bytes `[0xb0,0xd0)` und `[0x414ff,0x41520)` auf Null)
  ist der SHA-256 `1022eaf5...a4cd`, gleich für die Referenz, `proj1`, `proj1` nach
  `clean`, `proj2` (anderer Pfad) und Bazel; abgelegt in
  `tools/ref-pio/artifacts/firmware_masked_sha256.txt`. Das gestrippte
  `firmware.elf` blieb `4f938e5d...410b`, identisch zur gestrippten Referenz.
- **Determinismus:** Zwei Builds hintereinander gleich; `bz clean --expunge` und
  Neubau aus Windows PowerShell 5.1 (54 Aktionen, 40 s) ergaben gleiche Hashes aller
  vier Dateien und des ELF, ebenso erneut aus pwsh 7.

**Konsequenz:** Die T8-Abnahme ist erfüllt: Bootloader, Partitionen und
`boot_app0.bin` sind byte-gleich, `firmware.bin` ist bis auf die 65 erklärten Bytes
gleich. Der Firmware-Hash gilt nur beim Framework-Pfad der Referenz (E16). Die
Prüfung steht als Skript bereit ([[#^9-20]]).

## 9.20 Verifikationsskript, Negativtests, Pfadbudget und Regression (2026-11-12)

**Frage:** Wie lässt sich der Vergleich wiederholen, verhalten sich Repo-Regel und
Skript bei Fehlern verständlich, und halten Pfadbudget und der Rest des Repos? ^9-20

**Messung:** `tools/ps/verify-image.ps1` an echten Dateien und an veränderten
Kopien; `bazel fetch` in einer Repo-Teilkopie im Scratchpad mit absichtlich
falschen Pins und Umgebungsvariablen; Länge von Befehlszeilen und Pfaden;
Zielaufrufe, Skripte, Prüfsummen der unveränderten Dateien.

**Befund:**

- **`tools/ps/verify-image.ps1`** (Parameter `-BinDir`, Standard
  `bazel-bin\src\image`; `-Strict`; schreibt nichts): prüft `bootloader.bin`,
  `partitions.bin` und `boot_app0.bin` exakt gegen `tools/ref-pio/artifacts/
  sha256.txt` und `firmware.bin` per Maske gegen den Golden-Hash. Exit-Regel:
  Abweichung bei einer der drei ersten Dateien ist ein Fehler (Exit 1); weicht nur
  die Firmware ab, gibt es eine Warnung mit Hinweis auf den Framework-Pfad (E16),
  Exit 1 nur mit `-Strict`. Echte Dateien: grün unter pwsh 7 und Windows
  PowerShell 5.1.
- **Negativtests des Skripts** (beide Shells identisch): Byte in `bootloader.bin`
  -> FEHLER; Firmware-Byte 0x1000 -> WARNUNG (Strict: FEHLER); Rand außerhalb der
  Maske (0xaf, 0x414fe) -> WARNUNG (Strict: FEHLER); innerhalb der Maske (0xc0,
  0x41510) -> grün; fehlende Datei oder Ordner -> FEHLER mit Hinweis „Zuerst 'bz
  build //src:image' ausfuehren".
- **Repo-Regel negativ** (`bazel fetch` in der Teilkopie, jeweils Exit 8 mit
  verständlichem `[esp_tools] FEHLER`): falscher `esptoolpy`-, `python_version`-,
  `esptool_version`- und `framework`-Pin; `ESP_PYTHON` auf ein MSYS2-Python 3.14.10;
  nicht vorhandener `ESP_PYTHON`; `ESP_FRAMEWORK_DIR` ohne
  `tools/partitions/boot_app0.bin` (die Meldung nennt genau die Datei); nicht
  gesetzter `ESP_FRAMEWORK_DIR`; `ESP_ESPTOOL` im falschen Ordner. Baseline davor
  und danach grün; die echten Pin-Dateien blieben unverändert.
  `MODULE.bazel.lock`: keine Treffer für Benutzernamen und `.platformio`.
- **Befehlszeilen und Pfade** (Grenze 259 für den Xtensa-gcc; diese Aktionen
  betrifft sie nicht, beide `python.exe` sind laut Manifest `longPathAware=true`):
  Befehlszeilen 269 (Bootloader), 214 (Partitionen) und 305 (Firmware) Zeichen;
  längster Pfad im Execroot 151
  (`external\+esp_tools+esp_tools\esptool\targets\stub_flasher\stub_flasher_32s3beta2.json`,
  Execroot 64, Spielraum 108); längster aufgelöster Pfad hinter den Junctions 114.
- **Regression (Exit 0):** `bz build //...` (enthält `//src:image`),
  `//src:firmware` (baut weiterhin nur ELF und Map), `//libs:all`, die Smokes,
  `--config=x86 //libs:all` (übersprungen) und `--config=x86 //src:all`. Exit 1:
  `bz build --config=x86 //src:image` („incompatible ... explicitly requested",
  wie bei `//src:firmware`, E39). `setup.ps1` (pwsh 7 zweimal, Windows
  PowerShell 5.1) und `vendor-arduino.ps1` im Prüfmodus grün.
- **Änderungen:** Neu sind `tools/esp/esp_tools.bzl`,
  `tools/esp/esp_tools_repo.BUILD.tpl`, `tools/esp/image.bzl`,
  `tools/ps/verify-image.ps1` und `tools/ref-pio/artifacts/
  firmware_masked_sha256.txt`; geändert nur `MODULE.bazel`,
  `tools/esp/BUILD.bazel` (Kopfkommentar), `src/BUILD.bazel` (Ziel `image`) und
  `tools/ref-pio/README.txt` (eine Zeile). Pin-Dateien, `.bazelversion`,
  `.bazelrc`, `.gitignore`, `.gitattributes`, `libs/pIO-IDF/*`,
  `libs/arduino_esp32/SHA256SUMS`, `MODULE.bazel.lock`, `tools/toolchain/*`,
  `tools/idf/*` und `tools/esp/firmware.bzl` sind vorher/nachher SHA-gleich.

**Konsequenz:** `tools/ps/verify-image.ps1` ist der wiederholbare Nachweis gegen die
Referenz; ihr zweistufiger Exit trennt harte Abweichungen (Bootloader, Partitionen,
`boot_app0.bin`) von der pfadabhängigen Firmware. Das Pfadbudget wird von den
Image-Aktionen nicht berührt. Offen bleiben die nicht verfolgte
Python-Installation und `ctx.actions.symlink` ohne Developer Mode (Plan,
„Offene Punkte").
