---
type: plan
topic: build
status: eingefroren
---

# Plan: Bazel-Build für ESP32 NodeMCU (Werkzeuge aus PlatformIO)

Was kommt. Futur, mit Ziel-Status je Task. Am erledigten Task steht ein
**Abschluss-Beleg** (Datum, Commit oder Verweis) — keine Testzahlen, ob die
Suite grün ist, sagt der Testlauf.

Ist alles erledigt: `status: abgeschlossen`, dann nach `archive/plans/`
verschieben und auf `eingefroren` setzen (s. [[doc-guide#7. Archivierung]]).

**Stand: abgeschlossen, T0-T11 erledigt.** Die getroffenen Entscheidungen stehen
im Log [[decisions]]; der Ist-Stand steht in [[arch_build]], die verbindlichen
Regeln in [[spec_build]], die Anleitungen in [[howto_build_flash]] und
[[howto_setup]]. Offene Folge-Themen sind nach [[todo]] übernommen.

## Ziel

Ein Monorepo, das die Firmware für ein **ESP32 NodeMCU-32S** komplett mit
**Bazel** baut. PlatformIO liefert nur die Werkzeuge (Compiler, `esptool`,
Python, SDK-Blobs), nicht den Build und nicht das Library-Management.

Erster Wurf: ein **gültiges Image**, das per USB geflasht wird und
**seriell etwas ausgibt**. OTA, weitere Libs und ein x86-Build folgen in
einem eigenen Folgeplan.

Randbedingungen des Nutzers:

- Libs werden nie automatisch aktualisiert und nie außerhalb des Repos gebaut.
  **Alle Quellen liegen vollständig im Repo und sind eingecheckt** — keine
  Links, keine git-ignorierten Quellen.
- Layout: `libs/` (Libs), `src/` (eigene Quellen), `h/` (eigene Header),
  `tools/` (pc-spezifisch, u. a. portables Bazel), `_build/` (Build-Output).
- Jede Lib hat einen eigenen Unterordner mit eigener Bazel-Definition und ist
  als Abhängigkeit anziehbar.
- Eine `setup.ps1` richtet den Rechner ein; eine `start_env.ps1` liefert eine
  funktionierende Shell, ähnlich einem Python-`venv`.

## Ist-Zustand

Gemessene Befunde stehen nicht hier, sondern in research: Preflight (Gerät,
PlatformIO-, Framework- und Compilerversionen, Offsets der Images,
Partitionstabelle, Größen, Aufbau des PlatformIO-Builds) in
[[research_build_umgebung#^9-9]], Windows-Grenzen (Bash, Links, MSVC, Pfadlänge,
Pfadbudget, `bz`-Bedienung) in [[research_build_umgebung#^9-10]], Nachtests der
Skripte in [[research_build_umgebung#^9-11]], Referenzbuild und Toolchain in
[[research_build]] (9.1-9.7), SDK-Paket in [[research_build_sdk]] (9.8),
Arduino-Core in [[research_build_core]] (9.12-9.14), Firmware und Link-Regel in
[[research_build_firmware]] (9.15-9.17), Image-Regeln und -Vergleich ebenda
(9.18-9.20), Flash-Ziel, Gerätetest und `bazel vendor` in
[[research_build_betrieb]] (9.21-9.26).

Repo-Stand nach T0-T11:

- **Wurzel und Umgebung (T0-T2):** Git-Repo auf Branch `main` (noch ohne
  Commit), `.gitignore`, `.gitattributes` (E31), `setup.ps1`, `start_env.ps1`,
  `bz.ps1`, `.bazelversion`, `.bazelrc`, `.bazelignore`, `MODULE.bazel` samt
  Lockfile, `tools/bazel-pins.yaml`, `tools/pio-pins.yaml`, `.vscode/settings.json`.
  Funktionen von `setup.ps1` in `tools/ps/` (`flat-yaml.ps1` Mini-Parser,
  `esp-env.ps1` Aktivieren/Wiederherstellen, `pio-pkg.ps1` Paketsuche mit Präfix
  `[pio-pkg]`, `tool-check.ps1` Versionsprüfungen); `setup.ps1` erzeugt die
  ignorierten `tools/bazel/bazel.exe` (SHA-256 gepinnt) und `.env.local.ps1`;
  `_build/` ist der ignorierte Bazel-Output.
- **Referenzpaket (T3):** `tools/ref-pio/` (E18, Aufbau und Platzhalter in
  [[research_build]]); Rohlogs und Binärdateien liegen nicht im Repo.
- **Toolchain und Plattformen (T4):** `BUILD.bazel` an der Wurzel (nur
  `exports_files`, damit das Label `//:tools/pio-pins.yaml` auflöst),
  `platforms/BUILD.bazel` (`constraint_setting mcu`, `constraint_value mcu_esp32`,
  `config_setting is_esp32`, `platform esp32` und `platform x86`),
  `tools/toolchain/` (`esp_toolchain.bzl` Repo-Regel,
  `toolchain_repo.BUILD.tpl`, `cc_toolchain_config.bzl`, Smoke-Quellen;
  `toolchain xtensa_esp32`, `cc_library smoke` und `cc_binary smoke_link` mit Tag
  `manual`). `MODULE.bazel`: `platforms`/`rules_cc` (E19), `use_repo_rule`
  `esp_toolchain(name = "xtensa_gcc")`,
  `register_toolchains("//tools/toolchain:xtensa_esp32")`; `.bazelrc`: Configs
  `esp32` (Standard) und `x86` mit `--platforms=//platforms:<name>` (E10).
- **SDK-Paket (T5):** `tools/ps/idf-sdk.ps1`, `tools/idf/` (`idf.bzl` mit
  `idf_headers`, `idf_link`, `IdfLinkInfo`, Smoke-Quellen) und `libs/pIO-IDF/`
  (`BUILD.bazel`, `VERSION.yaml`, `SHA256SUMS` eingecheckt, die SDK-Kopie
  ignoriert); `setup.ps1` hat den Schalter `-Update` und den SDK-Schritt
  (heute Schritt 8).
- **Arduino-Core (T6):** `tools/ps/vendor-arduino.ps1`, `libs/arduino_esp32/`
  (eingecheckt), `libs/BUILD.bazel`, `tools/idf/arduino_core_smoke.cpp`,
  `.gitattributes`; Details im nächsten Absatz.
- **Firmware (T7):** Paket `tools/esp/` (`firmware.bzl`, `BUILD.bazel` ohne
  Ziele), `src/` (Referenz-Sketch `main.cpp`) und `h/` (`app_config.h`); Ziele im
  Absatz „Firmware und Link-Regel".
- **Images (T8):** `tools/esp/image.bzl` (Regel `esp32_image`, `esp_tools_info`),
  `tools/esp/esp_tools.bzl` samt `esp_tools_repo.BUILD.tpl` (Repo `@esp_tools`),
  Ziel `//src:image`, `tools/ps/verify-image.ps1`,
  `tools/ref-pio/artifacts/firmware_masked_sha256.txt`; Absatz „Image-Regeln".
- **Flash und Monitor (T9):** `tools/esp/flash.bzl` (`esp32_flash`,
  `esp32_monitor`), `tools/esp/flash_monitor.py.tpl`, `tools/ps/esp-port.ps1`
  (`Find-EspSerialPort`), Ziele `//src:flash` und `//src:monitor`, `setup.ps1`
  Schritt 6 (COM-Port, `ESP_PORT`); E40-E42, E48. Befunde:
  [[research_build_betrieb#^9-21]], [[research_build_betrieb#^9-22]],
  [[research_build_betrieb#^9-23]].
- **`bazel vendor` (T10):** `.bazelrc` (`--vendor_dir=vendor`,
  `--lockfile_mode=error`), `vendor/VENDOR.bazel`, `tools/ps/bazel-vendor.ps1`
  (`Sync-BazelVendor`), `setup.ps1` Schritt 9, `.gitignore`, `.gitattributes`;
  `vendor/` ist git-ignoriert (E45-E47). Befunde:
  [[research_build_betrieb#^9-24]], [[research_build_betrieb#^9-25]],
  [[research_build_betrieb#^9-26]].
- **Doku und `CLAUDE.md` (T11):** [[arch_build]] mit Teilen, [[spec_build]],
  [[howto_build_flash]], erweiterte [[howto_setup]], `CLAUDE.md` (Tech-Stack,
  Test- und Lint-Kommando), `.claude/settings.json` (Berechtigungen);
  E49-E51.

**SDK-Paket `libs/pIO-IDF/` (T5):** Umfang und Lockfiles: E24 und
[[research_build_sdk#^9-8]]. Verträge für T6/T7, Ziele (alle
`target_compatible_with = ["//platforms:mcu_esp32"]`): `idf_headers` (Regel
`idf_headers`, setzt die 194 `-I` über `cc_common.create_compilation_context`
in fester Reihenfolge, kein `-isystem`), `sdk` (Alias `pIO-IDF`; Regel
`idf_link` liefert Link-Flags, Archive und Skripte als Eingaben und den
Provider `IdfLinkInfo` mit `head_flags`, `search_flags`, `lib_flags`,
`group_flags`, `inputs`), `bootloader` (filegroup für T8), `sdk_headers_smoke`
und `sdk_smoke` (Tag `manual`). Beide Regeln prüfen bei der Analyse, ob die
Kopie zu den Listen passt, sonst Abbruch mit Hinweis auf `setup.ps1`. Der
Kopfkommentar der `BUILD.bazel` nennt die Verträge zu T6/T7.

**Arduino-Core `libs/arduino_esp32/` (T6):** Vollständige, binärgetreue Kopie von
`cores/esp32` und `variants/nodemcu-32s` (E29), Zeilenenden per `.gitattributes`
gesichert (E31); Herkunft und Lizenzen in `VENDOR.md`
([[research_build_core#^9-12]]). Bibliothek `FrameworkArduino`
(`libFrameworkArduino.a`, Alias `//libs/arduino_esp32`) mit 46 `srcs`, `linkopts`
`-Wl,-u,_Z5setupv`/`-Wl,-u,_Z4loopv`, Smoke `core_smoke`. `idf_headers` hat die
Attribute `deps`, `defines`, `missing_hint`; die Toolchain liest
`ESP_FRAMEWORK_DIR` und hat das Feature `esp32_macro_prefix_map` (E33). Die
Link-Regel (T7) sammelt Archiv und `-u` per `CcInfo`. Messwerte:
[[research_build_core#^9-13]], [[research_build_core#^9-14]].

**Firmware und Link-Regel (T7):** `esp32_link` (`tools/esp/firmware.bzl`, E26)
baut die Link-Zeile in der Reihenfolge der Referenz (Objekte der direkten
Abhängigkeiten, dann Gruppe aus Core-Archiv und SDK-`-l`-Liste; `-Wl,--cref` und
`-Wl,-Map` stehen auf der Zeile) und liefert `<name>.elf`, `<name>.map` und den
Provider `EspFirmwareInfo` (`elf`, `map`). Attribut `sdk` (Standard
`//libs/pIO-IDF:sdk`); `linkopts` außer `-u` lehnt die Regel ab. Ziele:
`//src:app` (`cc_library`, `-std=gnu++17`), `//src:firmware` (`esp32_link`, beide
ESP32-only), `//h:headers` (plattformneutral); Firmware-API getrennt (E35). Ausgaben
`bazel-bin/src/firmware.elf` und `firmware.map`; das ELF ist nach `--strip-debug`
byte-gleich zur Referenz ([[research_build_firmware#^9-15]],
[[research_build_firmware#^9-16]], [[research_build_firmware#^9-17]]).

**Image-Regeln (T8):** `esp32_image` (`tools/esp/image.bzl`, Ziel `//src:image`)
erzeugt `bazel-bin/src/image/{bootloader,partitions,boot_app0,firmware}.bin` über
`esptool.py elf2image` und `gen_esp32part.py` (Aufruf ohne Bash; `boot_app0.bin` per
`ctx.actions.symlink`). Board-Werte und Offsets sind Attribute (Kopfkommentar nennt
Herkunft und Änderungen für ein anderes Board). Die Werkzeuge liefert die Repo-Regel
`esp_tools` (`@esp_tools`, E30, E44): Pfade aus `ESP_PYTHON`, `ESP_ESPTOOL`,
`ESP_FRAMEWORK_DIR`, Prüfung der Versionen und Dateien gegen `tools/pio-pins.yaml`.
`bootloader.bin`, `partitions.bin`, `boot_app0.bin` sind byte-gleich zur Referenz,
`firmware.bin` bis auf 65 Bytes (maskiert gleich); `tools/ps/verify-image.ps1`
prüft das. Details: [[research_build_firmware#^9-18]],
[[research_build_firmware#^9-19]], [[research_build_firmware#^9-20]].

**Toolchain-Repo `@xtensa_gcc` (T4):** Der Pfad kommt aus `ESP_TOOLCHAIN_DIR`
(E21, von `bz` im Client-Prozess gesetzt); die Repo-Regel prüft `package.json`
und `gcc --version` (muss `(crosstool-NG <gcc_build>) <gcc_version>` enthalten)
gegen die Pins. Das Repo enthält `bin`, `lib`, `libexec` und `xtensa-esp32-elf`
als Junctions sowie die eingebauten Include-Ordner (per `gcc -E -x c/c++ -v`
ermittelt). Die `cc_toolchain` hat `no_legacy_features` (E23); die
Feature-Reihenfolge ist die Reihenfolge auf der Befehlszeile; Werkzeuge: `gcc`
für C und ASM, `g++` für C++ und Link, `gcc-ar rcs`, `strip`. Compile-Flags in
Referenz-Reihenfolge ([[research_build#^9-2]]), Link-Basis `-mlongcalls
-Wno-frame-address -Wl,--gc-sections -fno-rtti -fno-lto`; `-T`/`--wrap`/`-u`/Libs
kommen vom SDK-Paket (T5) und der Link-Regel (T7). Konvention für ESP32-only-Ziele:
`target_compatible_with = ["//platforms:mcu_esp32"]`, Fallunterscheidung per
`select` über `//platforms:is_esp32`. Abweichungen gegenüber der Referenz und Messwerte:
[[research_build#^9-7]]. Hinweis T8: `__DATE__`/`__TIME__` werden nicht
redigiert; eigener Code, der sie benutzt, macht das Image zeitabhängig.

## Entscheidungen (beantwortet)

| # | Thema | Entscheidung |
|---|---|---|
| E1 | Beschaffung | `setup.ps1` lässt PlatformIO genau die gepinnten Pakete per `pio pkg install` installieren. **Compiler, `esptool`, Python** werden **direkt aus `~/.platformio`** referenziert. Das **SDK** (Header, `.a`, Linker-Skripte, nur ESP32) wird nach `libs/pIO-IDF/` kopiert und **komplett git-ignoriert**; eingecheckt sind nur `VERSION.yaml`, `SHA256SUMS`, `.gitignore` und das `BUILD.bazel` |
| E2 | Framework | **Arduino-Core 2.0.17** (ESP-IDF 4.4.7), nicht reines IDF |
| E3 | Compiler | **gcc 8.4.0** (esp-2021r2-patch5), belegt durch `.comment` der Blobs. Kein PlatformIO-Update nötig |
| E4 | Bazel | Portables Bazel in `tools/bazel/`, geladen von `setup.ps1`, Version gepinnt, SHA-256 geprüft. Output-Root `_build/` im Workspace. Bazel-eigene Abhängigkeiten per `bazel vendor` ins Repo, als **letzter Schritt von `setup.ps1`** |
| E5 | Python | PlatformIO-Python (`~/.platformio/penv`) |
| E6 | Umfang | Erster Wurf: Image mit serieller Ausgabe, Flash per USB. OTA und weitere Libs im Folgeplan |
| E7 | Test/Lint | Start: „Test" = erfolgreiches `bazel build` plus erzeugtes Image; Lint offen |
| E8 | Shell-Umgebung | Statische, eingecheckte `start_env.ps1`, die eine generierte, git-ignorierte `.env.local.ps1` (PC-Pfade) lädt. Wrapper `bz.ps1` lädt die Umgebung selbst, damit Builds in jeder Shell laufen. VS Code deklarativ über eingechecktes `.vscode/settings.json` (PowerShell als Standard, Terminal-Profil lädt `start_env.ps1`); `setup.ps1` ändert keine Einstellungen. Die globale Git-Ignore des Nutzers ignoriert `.vscode/`; die Projekt-`.gitignore` gibt es per `!/.vscode/` wieder frei (in T2 verifiziert, [[research_build_umgebung#^9-11]]) |
| E9 | Lib-Quellen | Eigene Libs: `libs/<name>/` mit `BUILD.bazel`, `src/`, `h/`, Include ohne Pfadpräfix (`includes = ["h"]`). PlatformIO-Libs (Arduino-Core, Arduino-Libs): **vollständig kopiert, eingecheckt, Original-Struktur**; wir erzeugen nur das `BUILD.bazel` |
| E10 | Plattformen | Eigene `//platforms:esp32` (Xtensa-gcc aus PlatformIO) und später `//platforms:x86`. `.bazelrc`: `build --config=esp32` als Standard, `--config=x86` zum Umschalten. ESP32-only-Ziele bekommen `target_compatible_with`. Der x86-Compiler ist **nicht** Teil dieses Plans |
| E11 | Pin-Format | Pin-Dateien sind **flaches YAML** (`key: "value"`, `#`-Kommentare, keine Verschachtelung), von `setup.ps1` mit eigenem Mini-Parser gelesen (PowerShell hat kein YAML). `tools/pio-pins.yaml`: `platform`, `toolchain`, `framework`, `esptoolpy` plus Gegenproben `gcc_version`, `gcc_build`, `esptool_version`, `python_version`, `pio_core_version`. `libs/pIO-IDF/VERSION.yaml`: SDK-Herkunft; `libs/pIO-IDF/SHA256SUMS` bleibt im `sha256sum`-Format. **Keine Hashes für Werkzeug-Ordner** (Compiler, `esptool`): Prüfung über `package.json`-Version plus Ausgabe von `gcc --version`, `esptool version`, `python --version`. Hashes nur für das kopierte SDK |
| E12 | Bazel-Version und PlatformIO-Install | **Bazel 9.3.2** (aktive LTS-Linie 9, Support bis Dez 2028), kein Bazelisk. Version in `.bazelversion`, SHA-256 der Windows-Binary und Download-URL in `tools/bazel-pins.yaml` (`bazel_version`, `bazel_sha256`, `bazel_url_template`); `setup.ps1` prüft, dass beide Versionen übereinstimmen. Der Hash stammt von der `.sha256`-Datei desselben GitHub-Releases, ist also keine unabhängige Quelle. `setup.ps1` installiert PlatformIO-Pakete nur, wenn sie fehlen, und immer mit `--skip-dependencies`; es führt nie `pio upgrade`, `pio pkg update` oder `pio system prune` aus |
| E13 | Umgebung (T2) | Terminal: PowerShell 7 (`pwsh`), Execution Policy `Bypass` nur für den Prozess (VS-Code-Profil `ESP32 env`, `-Command` mit Dot-Source von `start_env.ps1`). `start_env.ps1` setzt Prompt-Prefix `(esp32) `, stellt `bz` in den PATH, zeigt eine Kurzinfo und bietet `deactivate-esp`. Wrapper heißt `bz` (nicht `bazel`). `tools\bazel` steht **nicht** im PATH: ein direktes `bazel build` würde `bz` umgehen und in den Standard-Output-Root im Benutzerprofil schreiben; der PATH enthält nur die Repo-Wurzel (`bz`) und die Toolchain, `ESP_BAZEL_EXE` bleibt für den Wrapper (umgesetzt und nachgetestet unter pwsh 7 und PowerShell 5.1: `bazel` ist als Befehl nicht auffindbar, `bz` schon) |
| E14 | `MODULE.bazel.lock` | Wird eingecheckt: hält die aufgelösten Modulversionen fest (passt zu „kein stilles Update") und dient in T10 zusammen mit `bazel vendor` dem netzfreien Build |
| E15 | Windows-Randbedingungen | Der Xtensa-gcc ist nicht `longPathAware`: Pfade, die gcc oder cc1 anfassen, bleiben bis 259 Zeichen ([[research_build_umgebung#^9-10]], d und f); das Repo bleibt darum unter einem kurzen Pfad (`D:\projekte\arduino\ESP32_NodeMCU`), `_build` im Workspace. `.bazelrc`: `common --repo_contents_cache=`; `.bazelignore`: `_build`; `bz.ps1` setzt `-Djava.io.tmpdir` auf `_build\tmp`. Keine Bash-Abhängigkeit im Build ([[research_build_umgebung#^9-10]], a) |
| E16 | Pfade im Image | Das Image enthält **immer** die PlatformIO-Pfade: Der Build bildet per `-fmacro-prefix-map` (und passend für Header) die Quellpfade im Repo auf den PlatformIO-Framework-Pfad ab (`ESP_FRAMEWORK_DIR` mit `/`-Pfaden, wie PlatformIO sie dem Compiler gibt). So kann `firmware.bin` bis auf die ELF-hashabhängigen Bytes (`0xb0..0xcf`, Prüfsummenbyte, Image-Hash am Ende) byte-gleich zur Referenz sein (T8-Abnahme), ohne Sonderfall oder Config im Build. Preis, bewusst akzeptiert: Der PlatformIO-Pfad mit dem Windows-Benutzernamen steht dauerhaft im Image. Machbarkeit mit gcc 8.4.0 belegt ([[research_build#^9-7]]), umgesetzt in T6 (E33, [[research_build_core#^9-14]]) |
| E17 | `-DPLATFORMIO` | `-DPLATFORMIO=60116` wird weggelassen: vom PIO-Core gesetzt, in `cores/` und `tools/sdk/esp32` nirgends verwendet, unser Build ist kein PlatformIO-Build ([[research_build#^9-2]]) |
| E18 | Referenzpaket | Das Referenzpaket liegt im Repo unter `tools/ref-pio/`: `platformio.ini`, `main.cpp`, normalisierte Flag-/Listen-/Hash-Textdateien (Platzhalter statt Benutzername und Scratchpad-Pfaden), Skripte, `README.txt`. Binärdateien (ELF, Map, `.bin`) und Rohlogs bleiben draußen, ihre Hashes stehen in den Textdateien. Die Hashes gelten nur für einen Build mit Framework-Pfad `C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32`. Verdichtete Befunde: [[research_build]] |
| E19 | Modulversionen (T4) | `platforms` **1.1.0** (hat `@platforms//cpu:xtensa`, zieht `package_metadata` 0.0.3 nach), `rules_cc` **0.2.17** (genau die Version, die Bazel 9.3.2 ohnehin auflöst; die neueste wäre 0.2.28); `bazel_skylib` nicht nötig. Verworfen: `platforms` 1.0.0 mit eigenem `constraint_value` für Xtensa |
| E20 | Host-C++-Erkennung (T4) | `common --repo_env=BAZEL_DO_NOT_DETECT_CPP_TOOLCHAIN=1` in `.bazelrc`: Ein x86-Build nahm sonst die MSVC-Autokonfiguration, je nach Visual Studio mit unterschiedlichem Ergebnis; jetzt meldet er eindeutig „No matching toolchains found". Beim ESP32-Build ändert sich nichts. Entschieden, umgesetzt und nachgetestet (2026-11-12, [[research_build_umgebung#^9-11]]); die Wirkung auf echte `bazel test`-Ziele ist nicht belegt (es gibt keine). `.bazelrc`-Form (E10) bleibt: `build --config=esp32` als Standard, bei `--config=x86` warnt Bazel wegen doppelt gesetztem `--platforms` (die letzte Angabe gewinnt); `build --platforms=//platforms:esp32` als warnungsfreier Standard ist verworfen |
| E21 | Toolchain-Ort und -Prüfung (T4) | Die Toolchain ist ein Bazel-Repo mit Junctions auf `ESP_TOOLCHAIN_DIR` im Bazel-Output; die Repo-Regel prüft `package.json` und `gcc --version` gegen die Pins (Mini-Parser auf `tools/pio-pins.yaml`, keine zweite Hartkodierung). Bazel verfolgt die Dateien und baut bei einer Toolchain-Änderung neu. Preis: 21 Zeichen mehr Pfadpräfix, 8 `pb_ds`-Header nicht erreichbar, Junctions unter `_build` (nie rekursiv löschen). Verworfen: absolute PlatformIO-Pfade |
| E22 | PATH und MSYS2 (T4) | Der PATH des Bazel-Prozesses bleibt **unverändert** (Nutzer: nichts ändern; Bazel sieht MSYS2 und findet die Bash selbst, was versehentliche Bash-Abhängigkeiten verdeckt, [[research_build_umgebung#^9-10]] a; ein Wechsel zwischen Shells mit und ohne MSYS2 startet den Server neu). `start_env.ps1` bzw. `tools/ps/esp-env.ps1` stellt in der aktivierten Sitzung `C:\Windows\System32` an den Anfang des PATH, damit `cmd` zu `cmd.exe` und nicht zur extensionlosen MSYS2-Bash-Datei `usr\bin\cmd` auflöst; `deactivate-esp` stellt den PATH wieder her. Entschieden, umgesetzt und nachgetestet (2026-11-12, [[research_build_umgebung#^9-11]]; Folge: 15 gleichnamige Windows-Programme gewinnen in der Sitzung, s. Risiken). git, bash und python von MSYS2 bleiben erreichbar (Git-Einstellungen des Nutzers hängen am MSYS2-Home; Wechsel auf Git for Windows bewusst nicht) |
| E23 | Compile-Modi (T4) | `no_legacy_features`: Bazel fügt keine eigenen Flags ein (kein `-frandom-seed`, `-fPIC`, `-gsplit-dwarf`, keine Datums-Redaktion). Keine dbg/opt/fastbuild-Features: `-c opt` und `-c dbg` erzeugen dieselbe Befehlszeile (Nutzerentscheidung: immer die PlatformIO-Flags, der Modus ist ohne Wirkung) |
| E24 | SDK-Umfang (T5) | Nur ESP32 mit `dio_qspi`: `include/`, `lib/`, `ld/`, `dio_qspi/` komplett, aus `bin/` nur `bootloader_dio_40m.elf`, plus `sdkconfig`; Struktur spiegelt `tools/sdk/esp32` (161,4 MiB, 2224 Dateien). Verworfen: alle Flash-Modi. Das Board läuft mit `dio`/40 MHz, die anderen Modi wären totes Gewicht ([[research_build_sdk#^9-8]]) |
| E25 | IDF-Link-Flags im SDK-Paket (T5) | Die IDF-weiten Link-Flags (neun `-T`, vier `--wrap`, `--undefined=uxTopUsedPriority`, IDF-interne `-u`, `-L`, die `-l`-Liste) kommen vom SDK-Paket, über den Provider `IdfLinkInfo` der Regel `idf_link`; Arduino-spezifische `-u _Z5setupv`/`-u _Z4loopv` kommen in T6 mit dem Core. Der Link-Smoke belegt die Flags gegen die Referenz |
| E26 | Link-Reihenfolge (T7) | Eigene Starlark-Link-Regel, die `IdfLinkInfo` nutzt und `-Wl,--start-group <Core.a> <-l-Liste> -Wl,--end-group` hinter die Objekte stellt, exakt wie PlatformIO; die Firmware wird mit dieser Regel statt `cc_binary` deklariert, das SDK-`BUILD` bleibt unverändert. Grund: Mit `cc_binary` stehen die `user_link_flags` (die SDK-Gruppe) vor den Objekten und Archiven der Abhängigkeiten. Verworfen: die Feature-Reihenfolge der Toolchain ändern (das Core-Archiv bliebe außerhalb der Gruppe, ein byte-gleiches Image wäre unsicher) |
| E27 | Smoke-Ziele `manual` (T5) | `//tools/toolchain:smoke_link` und `//libs/pIO-IDF:sdk_smoke` tragen den Tag `manual` und laufen nicht in `//...`: Ohne SDK-Kopie bricht ein Build der SDK-Ziele mit Hinweis auf `setup.ps1` ab. Die echte Firmware aus T7 wird der Regressionstest |
| E28 | `-I` statt `-isystem` über eigene Regel (T5) | Die SDK-Header kommen als `-I` in der Reihenfolge der Referenz über die Regel `idf_headers` (`cc_common.create_compilation_context(includes=...)`), nicht über `cc_library.includes`, das `-isystem` erzeugt (die Referenz hat `-I`). Der `aquery`-Diff gegen die 194 `-I` der Referenz ist leer, kein `-isystem`, kein `-D` |
| E29 | Core vendoren per Skript (T6) | `tools/ps/vendor-arduino.ps1` kopiert `cores/esp32` und `variants/nodemcu-32s` binärgetreu nach `libs/arduino_esp32/` und schreibt `SHA256SUMS` und `VENDOR.md`; ohne Parameter prüft es nur. `setup.ps1` ruft es nie auf: Ein Update ist ein bewusster, von Hand gestarteter Schritt und ein sichtbarer Git-Diff. Verworfen: einmal von Hand kopieren ([[research_build_core#^9-12]]) |
| E30 | T8-Eingaben aus dem Framework (T6) | `boot_app0.bin`, `default.csv` und `gen_esp32part.py` werden nicht gevendort; T8 liest sie über `ESP_FRAMEWORK_DIR` aus dem Framework-Ordner. Preis: Das Image hängt an der PlatformIO-Installation und geht bei einem Update dort ohne Warnung mit. Verworfen: mit vendoren. Umgesetzt in T8 (`@esp_tools`, [[research_build_firmware#^9-18]]) |
| E31 | `.gitattributes` nur für den Core (T6) | `/libs/arduino_esp32/cores/** -text` und `/libs/arduino_esp32/variants/** -text`: Git fasst die Zeilenenden der vendorten Dateien nie an, unabhängig von `core.autocrlf` (beim Nutzer `input`; mit `true` würde ein Checkout CRLF erzeugen und `SHA256SUMS` brechen). Verworfen: `* text=auto eol=lf` fürs ganze Repo; nichts tun |
| E32 | Archiv-Mitgliedsnamen (T6) | `Esp.o` statt `Esp.cpp.o` bleibt: Bazel nimmt den Basisnamen ohne Quell-Endung, die Namen stehen nur in der Link-Map, nicht im ELF. T8 vergleicht Images, nicht Maps. Verworfen: eigene Archiv-Regel für eine byte-gleiche Map ([[research_build_core#^9-13]]) |
| E33 | Prefix-Map als Toolchain-Feature (T6) | `esp_toolchain.bzl` liest `ESP_FRAMEWORK_DIR` per `getenv` (von Bazel beobachtet), das Feature `esp32_macro_prefix_map` in `cc_toolchain_config.bzl` setzt vier `-fmacro-prefix-map` auf jeder Compile-Aktion (Tabelle `_FRAMEWORK_PREFIX_MAP`). Verworfen: eigene Repo-Regel `esp_paths` mit `copts` (wirkt nur auf eigene Compiles, nicht auf `src/main.cpp` mit SDK-Headern) ([[research_build_core#^9-14]]) |
| E34 | Sammelziel `//libs` (T6) | Die `filegroup` heißt `:libs` (Label `//libs`); `//libs:all` ist Bazels Paket-Platzhalter und baut ebenfalls alle Libs. Ein Ziel namens `all` meldete bei jedem Aufruf „target pattern '//libs:all' is ambiguous" |
| E35 | Firmware-API getrennt (T7) | `cc_library` für die eigenen Quellen (`//src:app`) plus `esp32_link(name = "firmware", deps = [...])`; kein Makro, das beides verbindet. Grund: Bazel-Standardform, flexibler. Preis: zwei Deklarationen pro Firmware. Verworfen: Makro `esp32_firmware` ([[research_build_firmware#^9-15]]) |
| E36 | `h/` mit Beispiel-Header (T7) | `h/app_config.h` (`APP_SERIAL_BAUD`, `APP_GREETING`) wird vom Sketch benutzt, `//h:headers` liefert `-Ih`. Nutzerwahl gegen die Empfehlung „leer"; der erzeugte Code bleibt identisch zur Referenz (`main.o` nach `--strip-debug` byte-gleich), der Byte-Vergleich in T8 bleibt möglich ([[research_build_firmware#^9-15]]) |
| E37 | Sketch-Standard (T7) | Eigener Code bleibt bei `-std=gnu++17` (A4, per `copts`). Belegt: gnu++11 und gnu++17 ergeben nach `--strip-debug` byte-gleiche Objekte und ein byte-gleiches ELF, der Unterschied liegt nur im Debug-Info; aufs Image wirkt er nur über den ELF-Hash an `0xb0` ([[research_build_firmware#^9-16]]) |
| E38 | `//h:headers` plattformneutral (T7) | Kein `target_compatible_with`, weil Header neutral sind und ein späterer x86-Build sie mitnutzen kann; `//src:app` und `//src:firmware` bleiben ESP32-only. Verworfen: `//h:headers` ESP32-only |
| E39 | Link-Kleinigkeiten (T7) | Empfehlung des Implementers, vom Nutzer nicht widersprochen: `-L.pio\build\nodemcu-32s` entfällt (ohne Wirkung); `-Wl,--cref` setzt die Regel per Inhaltssuche (Verworfen: optionales Toolchain-Feature, hätte `tools/toolchain` geändert); ein explizites `--config=x86 //src:firmware` endet mit Exit 1 und bleibt so ([[research_build_firmware#^9-15]], [[research_build_firmware#^9-17]]) |
| E40 | COM-Port für Flash und Monitor (T9) | `setup.ps1` erkennt genau eine CH340-Bridge (VID 1A86, PID 7523) und schreibt `ESP_PORT` (z. B. `COM3`) in `.env.local.ps1`; `bz run //src:flash` nimmt den Port daraus, `-- --port COM5` überschreibt ihn; ohne Port bricht das Ziel mit Hinweis ab. Bei 0 oder mehr als 1 erkannten Geräten schreibt `setup.ps1` kein `ESP_PORT` und meldet das. Grund: `esptool` ohne `--port` probiert alle seriellen Ports durch, auch fremde Geräte. Verworfen: nur explizit mit `--port` |
| E41 | Monitor-Ziel (T9) | Zusatz außerhalb des ursprünglichen Plans: `//src:monitor` (pyserial-miniterm aus dem PlatformIO-Python, 115200 Baud, gleicher Port-Mechanismus), damit die Abnahme von T9 (serielle Ausgabe sichtbar) ohne weiteres Werkzeug geht. Verworfen: eigenes Werkzeug |
| E42 | Wer flasht (T9) | Der Nutzer startet das Flashen selbst (gerätenahe, lange Läufe, `CLAUDE.md`); der Agent bereitet nur vor, der Implementer testet nur im Dry-Run ohne Port-Zugriff |
| E43 | Plan kürzen | Der Abschnitt „Wiederherstellung und Update der ignorierten Inhalte" ist die Anleitung [[howto_setup]] (in T11 ohnehin geplant, jetzt angelegt); der Plan verlinkt nur. Verworfen: die E-Tabelle auf Kurzzeilen kürzen; beides |
| E44 | Image-Attribute und Ausgabeordner (T8) | Zusätzliches Attribut `elf_sha256_offset` (Standard `0xb0`, wie PlatformIO; ändert nichts am Ergebnis); Ausgaben unter `bazel-bin/src/<zielname>/` mit festen Dateinamen. Empfehlung des Implementers, vom Nutzer nicht widersprochen. Verworfen: Präfix im Dateinamen ([[research_build_firmware#^9-18]]) |
| E45 | `vendor/` nicht eingecheckt (T10; löst E4 für `vendor/` ab) | `.gitignore`: `/vendor/*` mit `!/vendor/VENDOR.bazel` (schließt die Junction `vendor/bazel-external` ein). Eingecheckt sind `vendor/VENDOR.bazel` und `MODULE.bazel.lock`; `setup.ps1` Schritt 9 holt den Rest. Nutzerwahl gegen die Empfehlung „einchecken“. Preis: Ein frischer Klon braucht einmal Netz, danach baut er ohne Netz ([[research_build_betrieb#^9-24]], [[research_build_betrieb#^9-25]]) |
| E46 | `.gitattributes` für `vendor/` (T10) | `/vendor/** -text` (analog E31), obwohl `vendor/` ignoriert ist: Genau eine Datei hat CRLF, die bei `core.autocrlf=input` beim Einchecken auf LF umgeschrieben würde |
| E47 | `common --lockfile_mode=error` (T10) | Bazel bricht bei einer zu `MODULE.bazel` nicht passenden Lockdatei ab, statt sie still umzuschreiben; Update-Weg nur `setup.ps1 -Update` (übergibt `--lockfile_mode=update`). Risiko: Ein `bz mod`, das die pybind11-Erweiterung auswertet, kann auf einem anderen Klonpfad abbrechen ([[research_build_betrieb#^9-26]]) |
| E48 | Einmalige Ausnahme: Die Hauptsession flasht (T9) | Der Nutzer gab das Flashen im Einzelfall ausdrücklich frei, die Hauptsession führte es samt Ausgabe-Check aus ([[research_build_betrieb#^9-23]]). Die Regel in `CLAUDE.md` (E42) bleibt: Flashen, Monitor und COM-Zugriffe startet der Nutzer, Agenten prüfen nur im Dry-Run |
| E49 | Test- und Lint-Kommando (T11; konkretisiert E7) | Test-Kommando `.\bz.ps1 build //...` (bewusst ohne Image-Vergleich); optional `//src:image` plus `tools\ps\verify-image.ps1`. Keine Unit-Tests (`bazel test` braucht Bash). Lint: keines festgelegt (weder `buildifier` noch PSScriptAnalyzer). Beides steht in `CLAUDE.md` |
| E50 | Berechtigungen in `.claude/settings.json` (T11) | Freigegeben: nur lesende und bauende Befehle über `bz` (`build`, `query`, `cquery`, `aquery`, `info`, `shutdown`), `.\setup.ps1` ohne Argumente, `verify-image.ps1`, der Doku-Check. Nicht freigegeben: `bz run`, `bz clean`, `setup.ps1 -Update`, `vendor-arduino.ps1 -Update`, COM-Zugriffe. Ob die Syntax für das PowerShell-Tool greift, ist nicht belegt |
| E51 | Plan-Ende (T11) | `plan_build` wird abgeschlossen und archiviert; die Folge-Themen kommen als Einträge in [[todo]], nicht als neuer Plan (Nutzerwahl) |

Bestätigte Annahmen:

- **A2** Sammelziel `//libs:all` (umgesetzt als E34).
- **A3** Pro Lib eine `VENDOR.md` (URL, Version/Commit, Lizenz).
- **A4** Core und Arduino-Libs `-std=gnu++11`, eigener Code `-std=gnu++17`.
- **A5** `git init` mit `.gitignore` für `_build/`, `bazel-*`, `/tools/bazel/`
  (nicht ganz `tools/`, da `tools/toolchain` und `tools/esp` eingecheckt
  werden), `libs/pIO-IDF/` (außer den Lockfiles und `BUILD.bazel`),
  `.env.local.ps1` und `/.claude/settings.local.json`; Muster an der Wurzel
  verankert. Angelegt in T0.

Wiederherstellung und Update der ignorierten Inhalte (neuer Klon, Pins, Core):
[[howto_setup]] (E43).

## Offene Punkte

Endstand: Die Punkte unten sind nach [[todo]] übernommen (Folge-Themen) bzw. in
[[spec_build]] als Regeln festgehalten (E51).

- **gcc nicht `longPathAware`:** Das Pfadbudget steht in
  [[research_build_umgebung#^9-10]] f (Spielraum beim
  schlimmsten Objekt ca. 40 Zeichen). Die SDK-Pfade sind gemessen (längster
  Header 175 Zeichen, Spielraum 84, [[research_build_sdk#^9-8]]; Core: Spielraum
  mindestens 30, [[research_build_core#^9-14]]; eigene Quellen und Link:
  Spielraum mindestens 30, [[research_build_firmware#^9-17]]).
- **Pfadbudget, roher gcc-Pfad:** gcc öffnet Toolchain-Header über den rohen
  Pfad mit `..` (`bin\../lib/gcc/xtensa-esp32-elf/8.4.0/../../../../`), die
  Grenze 259 gilt für den Rohpfad. Spielraum beim längsten benutzten
  Toolchain-Header 31 Zeichen ([[research_build#^9-7]]); SDK, Core und Firmware
  halten das Budget (Core- und Firmware-Rohwert abgeleitet, je 30 Zeichen).
- **Bash für `bazel test`/`genrule`/`run_shell`:** Ohne MSYS2 gehen sie nicht
  ([[research_build_umgebung#^9-10]] a; Idee „x86-Build mit Host-Tests“ in
  [[todo]]). Relevant, falls „Test" später mehr heißt als `build` (E7).
- **Konvenienz-Links ohne Developer Mode:** Ob die Junctions `bazel-*` und
  `ctx.actions.symlink` ohne Developer Mode ebenso funktionieren, ist nicht belegt
  ([[research_build_umgebung#^9-10]] b). Übernommen nach [[todo]].
- **Python und penv nicht von Bazel verfolgt:** `@esp_tools` verfolgt `esptool.py`,
  `gen_esp32part.py` und den `esptool/`-Ordner, aber nicht die Python-Installation
  und die penv-Pakete (z. B. pyserial). Abgesichert nur über `python_version` und
  `esptool_version` ([[research_build_firmware#^9-18]]). Übernommen nach [[todo]].
- **Firmware-Hash nur beim Framework-Pfad der Referenz:** Der Golden-Hash von
  `firmware.bin` gilt nur dort (E16); bei anderem Pfad warnt
  `tools/ps/verify-image.ps1` (Exit 1 nur mit `-Strict`). `__DATE__`/`__TIME__` im
  eigenen Code macht das Image zeitabhängig. Übernommen nach [[todo]]; Regel in
  [[spec_build]].
- **`ctx.actions.symlink` ohne Developer Mode:** `boot_app0.bin` hängt daran;
  ungeprüft, wie bei den `bazel-*`-Junctions (s. „Konvenienz-Links").
- **Hinweis für T9:** erledigt. Flash- und Monitor-Ziel hängen an den Ausgaben von
  `//src:image`; Aufruf `bz run //src:flash` (Port aus `ESP_PORT`, überschreibbar
  mit `'--' --port COM5`), `bz run //src:monitor`; E40-E42, E48.
- **Hinweis für T11:** erledigt. Test-Kommando `bz build //...`, ein
  Lint-Kommando gibt es nicht (E49).
- **Weitere Arduino-Libs:** `_FRAMEWORK_PREFIX_MAP` um deren Ordner
  ergänzen und die `filegroup` `//libs` erweitern. Übernommen nach [[todo]].
- **Windows-Programme vor MSYS2 (übernommen nach [[todo]]):** In der aktivierten Sitzung lösen
  15 Namen, die es in System32 und in MSYS2 gibt, auf die Windows-Version auf
  (`find`, `sort`, `tar`, `curl`, `timeout`, `more`, `tree`, `whoami`, `hostname`,
  `expand`, `ftp`, `klist`, `reset`, `edit`, `cmd`). Bazel erbt diesen PATH (`bz`
  ändert ihn nicht). Künftige Bash-Genrules oder `run_shell`-Aktionen, die z. B.
  `find` oder `sort` ohne Pfad aufrufen, könnten die Windows-Programme erwischen;
  der Smoke-Build ist nicht betroffen. Offene Frage:
  `--incompatible_strict_action_env` bzw. `--action_env=PATH`.

## Lösungsskizze

Die Struktur im Repo (Wurzel, `tools/`, `platforms/`, `libs/`, `src/`, `h/`) ist
im Ist-Zustand und in den Entscheidungen E1-E51 beschrieben; [[arch_build]]
hält sie als Ist-Stand. Befunde: [[research_build]],
[[research_build_sdk]], [[research_build_umgebung]], [[research_build_core]],
[[research_build_firmware]] und [[research_build_betrieb]].

Kernideen:

1. **Toolchain** über eine Bazel-Repo-Regel auf `~/.platformio` (Versionsprüfung
   gegen die Pins), darauf eine eigene `cc_toolchain` für `xtensa-esp32-elf-gcc`.
2. **Referenz zuerst:** Derselbe serielle Sketch wird mit PlatformIO gebaut
   (Wegwerf-Projekt); dessen Compiler- und Linker-Zeilen sind die Messlatte.
3. **Link** mit eigener Regel: `-T`, `--wrap`, `-u` und die Gruppe über die
   SDK-Libs in Referenz-Reihenfolge (E26).
4. **Images** über eigene Starlark-Regeln (ELF, Bootloader, Partitionstabelle,
   `boot_app0.bin`); `bz run //src:flash` ruft `esptool write_flash` (Port aus `ESP_PORT`, E40),
   `bz run //src:monitor` zeigt die serielle Ausgabe (E41).
5. **Kein Bash:** Starlark-Regeln statt `genrule`/`sh_*`; `ctx.actions.run` mit
   Python geht, `run_shell`, `genrule` und `bazel test` nicht
   ([[research_build_umgebung#^9-10]], a).

Verworfen: *PlatformIO als Build mit `lib_extra_dirs`* (löst das Update-Problem
nicht zuverlässig, ist nicht Bazel); *CMake/ESP-IDF-Build* (widerspricht dem
Bazel-Ziel, zieht IDF-Quellen und Python-Umgebung nach); *Bazel lädt
PlatformIO-Pakete per `http_archive`* (Registry-URLs nicht als stabil belegt,
Nutzer wählte den `setup.ps1`-Weg); *`setup.ps1` ändert VS-Code-Einstellungen*
(zugunsten der deklarativen `.vscode/settings.json`).

## Tasks

Umsetzung durch den Agenten `implementer`, danach jeweils `doc-sync`. Jeder
Task ist in sich abgeschlossen. Reihenfolge nach Abhängigkeit.

| ID | Task | Status | Beleg |
|---|---|---|---|
| T0 | **Preflight:** `git init` + `.gitignore`; Chip und Flash über `esptool chip_id`/`flash_id` an COM3 bestätigen; PlatformIO-Python und Firmware-Offset (`0x10000`) prüfen; Format der Pin-Dateien vorschlagen; Pins für Compiler, `esptool`, Python, Framework. *Abnahme:* Chip, Flash-Größe und Pins sind dokumentiert, Format ist von dir bestätigt | erledigt | 2026-11-12: Befunde [[research_build_umgebung#^9-9]]; Pins in `tools/pio-pins.yaml`, `.gitignore`, `git init` auf `main` (noch kein Commit); Format bestätigt, E11 |
| T1 | **`setup.ps1`, Teil 1:** Bazel in `tools/bazel/` laden (Version aus `.bazelversion`, SHA-256 prüfen), PlatformIO und `penv` prüfen, Pins aus `tools/pio-pins.yaml` per Mini-Parser lesen, gepinnte Pakete per `pio pkg install` anfordern, `.env.local.ps1` schreiben. *Abnahme:* frische Shell, `setup.ps1` läuft idempotent durch | erledigt | 2026-11-12, Bazel-Version bestätigt (E12). Idempotent unter PowerShell 7 und Windows PowerShell 5.1, Negativtests und `pio`-Paketbindung: [[research_build_umgebung#^9-11]] |
| T2 | **Umgebung:** `start_env.ps1`, `bz.ps1`, `.vscode/settings.json`, `.bazelrc`, `MODULE.bazel`, Output-Root `_build/`. *Abnahme:* `bz version` läuft in einer frischen Shell ohne PATH-Anpassung; Windows-Stolperstellen (Pfadlänge mit Xtensa-gcc, Bash, Symlinks) sind belegt | erledigt | 2026-11-12. Dateien s. „Ist-Zustand"; `MODULE.bazel.lock` eingecheckt (E14). Windows-Befunde a-f: [[research_build_umgebung#^9-10]]; Tests unter pwsh 7 und Windows PowerShell 5.1, PATH ohne `tools\bazel`, `git check-ignore` zu `.vscode/` (E8): [[research_build_umgebung#^9-11]]; Entscheidungen E13-E15 |
| T3 | **Referenzbuild:** serieller Sketch mit PlatformIO bauen (`pio run -v`) in einem Wegwerf-Projekt; der Sketch gibt bei 115200 Baud jede Sekunde `Hello ESP32 NodeMCU #<Zähler>` mit laufendem Zähler aus (dieselbe Quelle wie später `src/main.cpp`); Compiler-/Linker-Zeilen, Map, Größe festhalten. *Abnahme:* Befund als 9.x in `research_build` | erledigt | 2026-11-12: Befunde 9.1-9.6 in [[research_build]], Referenzpaket `tools/ref-pio/`; Entscheidungen E16-E18 |
| T4 | **Toolchain + Plattformen:** `tools/toolchain/`, `platforms/` (esp32, x86 nur als Constraint), `.bazelrc`-Configs, Registrierung in `MODULE.bazel`. *Abnahme:* ein `cc_library` mit einer `.c`-Datei baut mit `--config=esp32` zu einem Xtensa-Objekt | erledigt | 2026-11-12: Befunde, Flag-Abweichungen und Pfadbudget in [[research_build#^9-7]]; Nachträge (Host-Erkennung abgeschaltet, `System32` vorn im PATH der Sitzung) nachgetestet, [[research_build_umgebung#^9-11]]; Entscheidungen E19-E23. Folge: 15 gleichnamige Windows-Programme gewinnen in der Sitzung (s. „Offene Punkte") |
| T5 | **SDK-Paket:** `setup.ps1` kopiert das ESP32-SDK nach `libs/pIO-IDF/`, schreibt `VERSION.yaml` und prüft `SHA256SUMS`; `libs/pIO-IDF/BUILD.bazel` mit Headern, `cc_import` der Blobs, Linker-Skripten, Link-Gruppe nach T3-Flags. Dabei die Namen unter `pIO-IDF` und die rohen Pfadlängen messen (Spielraum Toolchain-Header 31 Zeichen, [[research_build#^9-7]]); `assemble`/`preprocess-assemble` haben noch keine Flags (keine Referenz, keine `.S`-Dateien), festlegen, falls `.S` gebraucht wird | erledigt | 2026-11-12: Messwerte, Referenzabgleich, Symbolvertrag und Link-Reihenfolge-Befund: [[research_build_sdk#^9-8]]; Entscheidungen E24-E28. `.S`-Flags weiter offen (keine `.S` im Spiel) |
| T6 | **Arduino-Core:** Core-Quellen und Variante `nodemcu-32s` vollständig nach `libs/arduino_esp32/` kopieren und einchecken, `BUILD.bazel`, `VENDOR.md`. Bildet Flags, Defines (ohne `PLATFORMIO`, E17) und die 196 Includes in der Reihenfolge der Referenz nach ([[research_build#^9-2]]). Setzt `-fmacro-prefix-map` um (Machbarkeit belegt, [[research_build#^9-7]]; E16) und klärt die Herkunft des führenden `/` in `/C:/.../hal/gpio_ll.h`. Hinweise aus T4: Archiv-Mitglieder stehen in `srcs`-Reihenfolge, PlatformIO sortiert alphabetisch (alphabetisch sortieren, kann die Link-Reihenfolge beeinflussen); Compile-Aktionen laufen ohne Param-Datei, bei 196 `-I` die 32k-Zeichen-Grenze der Befehlszeile messen und notfalls das Feature `compiler_param_file` ergänzen; Pfadlängen der Objekte messen, bei knappem Budget `--experimental_platform_in_output_dir` erwägen. Hinweise aus T5: Der Core liefert den Symbolvertrag zum SDK (`app_main` in `main.cpp`, `log_printfv` in `esp32-hal-uart.c`, `-u _Z5setupv`/`-u _Z4loopv`, E25); die Befehlszeile hat noch ca. 22k Zeichen Spielraum (Schätzung für 2 `-I`, 17 Defines, prefix-map: ca. 1k); `libs/BUILD.bazel` mit `//libs:all` anlegen; die mbedtls-Konfiguration ohne Define prüfen. *Abnahme:* Core baut; Compiler-Flags entsprechen der Referenz aus T3; `__FILE__`-Pfade entsprechen der Referenz | erledigt | 2026-11-12: Befunde [[research_build_core#^9-12]] (Vendoring, Lizenz), [[research_build_core#^9-13]] (Objekte, Flags, Archiv), [[research_build_core#^9-14]] (`__FILE__`, Prefix-Map, mbedtls, Pfadbudget); Entscheidungen E29-E34 |
| T7 | **Firmware:** `src/main.cpp` (bei 115200 Baud jede Sekunde `Hello ESP32 NodeMCU #<Zähler>` mit laufendem Zähler; Referenz in T3), `h/`, `//src:firmware` (ELF). `-T`, `--wrap`, `-u` und die `-l`-Liste liefert das SDK-Paket (T5, Provider `IdfLinkInfo`); die Link-Basis aus T4 enthält nur `-mlongcalls -Wno-frame-address -Wl,--gc-sections -fno-rtti -fno-lto`. Die Firmware wird mit einer eigenen Link-Regel statt `cc_binary` deklariert, die `-Wl,--start-group <Core.a> <-l-Liste> -Wl,--end-group` hinter die Objekte stellt wie PlatformIO (E26); das Core-Archiv gehört in die Gruppe. Die Position von `-u _Z5setupv`/`-u _Z4loopv` in der `-u`-Liste prüfen (Referenz: Stelle 2/3). *Abnahme:* Link läuft durch, Größe in der Nähe der Referenz | erledigt | 2026-11-12: Befunde [[research_build_firmware#^9-15]] (Link-Regel, Zeilen-Diff), [[research_build_firmware#^9-16]] (ELF, Map, Image-Sonde), [[research_build_firmware#^9-17]] (Pfadbudget, Regression); Entscheidungen E35-E39 |
| T8 | **Image-Regeln:** `tools/esp/` für `elf2image`, Bootloader, Partitionstabelle, `boot_app0`. Vergleich gegen die Referenz in `tools/ref-pio/`: `bootloader.bin`, `partitions.bin` und `boot_app0.bin` direkt, `firmware.bin` maskiert (ausgenommen `0xb0..0xcf`, Prüfsummenbyte und Image-Hash am Ende, [[research_build#^9-6]]). *Abnahme:* `firmware.bin` ist bis auf die maskierten Bytes byte-gleich zur PlatformIO-Referenz oder die Abweichung ist erklärt | erledigt | 2026-11-12: Befunde [[research_build_firmware#^9-18]] (Regeln, `@esp_tools`), [[research_build_firmware#^9-19]] (Image-Vergleich), [[research_build_firmware#^9-20]] (Verifikationsskript, Negativtests, Regression); Entscheidung E44, E30 umgesetzt |
| T9 | **Flash- und Monitor-Ziel:** `setup.ps1` erkennt genau eine CH340-Bridge (VID 1A86, PID 7523) und schreibt `ESP_PORT` in `.env.local.ps1` (E40); `bz run //src:flash` nimmt den Port daraus, `-- --port COM5` überschreibt ihn, ohne Port bricht das Ziel mit Hinweis ab; `bz run //src:monitor` (miniterm, 115200 Baud, gleicher Port-Mechanismus, E41). Tests nur im Dry-Run ohne Port-Zugriff; den Flash startet der Nutzer selbst (E42). *Abnahme:* Board bootet, serielle Ausgabe sichtbar (Nutzer bestätigt) | erledigt | 2026-11-12: Befunde [[research_build_betrieb#^9-21]] (Flash- und Monitor-Ziel), [[research_build_betrieb#^9-22]] (Port-Erkennung), [[research_build_betrieb#^9-23]] (Gerätetest); Entscheidungen E40-E42, E48 |
| T10 | **`setup.ps1`, letzter Schritt:** `bazel vendor` ins Repo (`vendor/`, eingecheckt). *Abnahme:* Build läuft ohne Netz | erledigt | 2026-11-12: Befunde [[research_build_betrieb#^9-24]], [[research_build_betrieb#^9-25]] (Build ohne Netz), [[research_build_betrieb#^9-26]]; Entscheidungen E45-E47. `vendor/` wird abweichend vom Task nicht eingecheckt (E45) |
| T11 | **Doku + CLAUDE.md:** Notes laut Abschnitt „Doku-Impact", Tech-Stack, Test- und Lint-Kommando in `CLAUDE.md`, Berechtigungen für `bz`-Kommandos in `.claude/settings.json` | erledigt | 2026-11-12: [[arch_build]], [[spec_build]], [[howto_build_flash]], [[howto_setup]], [[research_build_betrieb]]; Folge-Themen in [[todo]]; Entscheidungen E49-E51 |

Lange oder gerätenahe Läufe (T9 Flashen) stößt der Nutzer selbst an oder
bestätigt sie; der Agent bereitet sie nur vor.

Folge-Themen (nicht Teil dieses Plans, übernommen nach [[todo]], E51): OTA
(`ArduinoOTA`, `espota`-Upload), weitere Arduino-Libs als eigene `libs/`-Ordner,
x86-Build mit Host-Toolchain, Host-Unit-Tests.

## Tests & Risiken

Neu zu prüfen (das Repo ist leer, es gibt keine bestehenden Tests):

- Flags des Bazel-Builds gegen die PlatformIO-Referenz (T3/T6/T7).
- Image-Vergleich gegen die Referenz (T8, `tools/ps/verify-image.ps1`).
- Hardware-Smoketest: Boot und serielle Ausgabe (T9, belegt in
  [[research_build_betrieb#^9-23]]).
- `setup.ps1` in einem frischen Klon: Lockfiles, Hash-Prüfung, Idempotenz.
- Pfadlängen der Objekte und SDK-Header gegen die 259-Zeichen-Grenze des gcc
  (T6, s. „Offene Punkte").

Risiken:

- **MSYS2 im PATH:** `usr\bin\cmd` (extensionlose Bash-Datei) steht vor
  `cmd.exe` und löste beim Nutzer den Dialog „Wählen Sie eine App aus, um 'cmd'
  zu öffnen" aus (Mechanismus belegt, Auslöser nicht). Bazel sieht MSYS2 und
  verdeckt Bash-Abhängigkeiten; ein PATH-Wechsel zwischen Shells mit und ohne
  MSYS2 startet den Server neu (einmal 60 s). Gegenmaßnahme E22.
- **Binär-Identität von `firmware.bin` hängt am `__FILE__`-Pfad:** Der Benutzername
  steht im Image (bewusst akzeptiert, E16); die Referenz-Hashes gelten nur für den
  Framework-Pfad `C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32`
  ([[research_build#^9-6]]).
- **PlatformIO-Updates in `~/.platformio`:** Compiler, `esptool` und Python werden
  nicht kopiert (Entscheidung E1). Zieht die VS-Code-Erweiterung neue Pakete nach,
  kann sich der Pfad ändern. Gegenmaßnahme: Pfad über die `package.json`-Version
  auflösen und bei Abweichung laut abbrechen. Das Kopieren in `tools/` wäre die
  Eskalation, falls das nicht reicht.
- **gcc nicht `longPathAware`:** Der Xtensa-gcc scheitert ab 260 Zeichen Pfadlänge,
  auch bei `LongPathsEnabled` ([[research_build_umgebung#^9-10]] d). Die
  T2-Annahme `xtensa-fastbuild` ist hinfällig: Der Konfigurationsordner heißt
  `x64_windows-fastbuild` (21 Zeichen). Die Toolchain-Header (Spielraum 31
  Zeichen im Rohpfad, 8 `pb_ds`-Header nicht erreichbar) sind in
  [[research_build#^9-7]] gemessen, die SDK-Header in [[research_build_sdk#^9-8]],
  der Core in [[research_build_core#^9-14]] (alle halten).
  Das Budget des Objekts (ca. 40 Zeichen beim schlimmsten, 9.10 f) und der
  Header-Spielraum werden von einem tieferen
  Repo-Pfad, längeren Konfigurations- oder Transitionsnamen und langen
  SDK-Header-Namen verbraucht. Gegenmaßnahme: Pfade neuer Quellen messen
  (SDK in T5, Core in T6, Firmware in T7 gemessen, hält), Repo-Pfad kurz halten; `--experimental_platform_in_output_dir` würde den
  Konfigurationsordner auf `esp32-fastbuild` kürzen (6 Zeichen, experimentell).
- **Bazel Central Registry schon bei `bz info`:** Ohne eigene `bazel_dep` holt Bazel
  Modulinformationen aus dem Netz. Mit `vendor/` und `MODULE.bazel.lock` (T10)
  braucht der Build kein Netz ([[research_build_betrieb#^9-25]]); ein frischer Klon
  braucht es einmal für `vendor/` (E45).
- **Bazel unter Windows ist Randgebiet:** Kein Sandboxing, MSYS2 nur für Shell-Regeln
  nötig (wir vermeiden sie, `bazel test` geht aber nicht ohne, [[research_build_umgebung#^9-10]] a), MSVC-Suche
  tritt erst bei `bazel test` auf (9.10 c). Die Host-Erkennung ist abgeschaltet
  (E20); `bz test` läuft bis zum Build-Teil durch (Exit 4, kein Testziel), die
  Wirkung auf echte `bazel test`-Ziele ist nicht belegt.
- **Explizites Ziel unter `--config=x86`:** `bz build --config=x86 //src:firmware`
  und `//src:image` enden mit Exit 1 („incompatible and cannot be built, but was
  explicitly requested"); Sammelziele wie `//src:all` und `//libs:all` werden
  übersprungen. `--skip_incompatible_explicit_targets` ist nicht gesetzt (E39,
  [[research_build_firmware#^9-17]], [[research_build_firmware#^9-20]]).
- **Versionen der Kopie und der Quellen:** Der eingecheckte Core (2.0.17) und die
  ignorierten Blobs müssen zusammenpassen. `VERSION.yaml` und der Hash-Check
  sichern das.
- **`pio system prune`:** Der Dry-Run (T1) listet nur das Framework
  `framework-arduinoespressif32 3.20014.231204` und Cache-Daten als löschbar; die
  Toolchain 8.4.0 und die anderen `@`-Pakete stehen nicht auf der Liste (vermutlich,
  weil `espressif32` 6.10.0 sie in `platform.json` verlangt). Ob sie nach einem
  Plattform-Update löschbar würden, ist nicht belegt. `setup.ps1` führt `prune`
  nie aus; ein Update der Plattform bleibt ein Argument, bei Bedarf doch nach
  `tools/` zu kopieren (Eskalation s. o.).
- **Lizenz und Herkunft:** Der Core ist lizenzrechtlich gemischt (Apache-2.0,
  LGPL-2.1-or-later, MIT, gemeinfrei, 14 Dateien ohne Vermerk; Details in
  `libs/arduino_esp32/VENDOR.md`, [[research_build_core#^9-12]]), WLAN-/PHY-Blobs
  sind proprietär (nur relevant, falls das Repo veröffentlicht wird).

## Doku-Impact

Umgesetzt (durch `doc-sync`):

- Neu: [[arch_build]] (Hub) mit [[arch_build_umgebung]], [[arch_build_toolchain]],
  [[arch_build_libs]] und [[arch_build_firmware]]; [[spec_build]] (Zielhardware,
  Verzeichnisregeln, Pins, eingecheckt oder ignoriert, Bedienregeln,
  Reproduzierbarkeit, Windows-Randbedingungen); [[howto_build_flash]] (Bauen,
  Images prüfen, Flashen, Monitor); [[research_build_betrieb]] (9.21-9.26).
- Erweitert: [[howto_setup]] (Port-Erkennung, `vendor/`, Update der
  Bazel-Abhängigkeiten, Netzwechsel). Bestehend: [[research_build]] (9.1-9.7),
  [[research_build_sdk]] (9.8), [[research_build_umgebung]] (9.9-9.11),
  [[research_build_core]] (9.12-9.14) und [[research_build_firmware]]
  (9.15-9.20); das Referenzpaket `tools/ref-pio/` liegt im Repo.
- [[decisions]]: Einträge zu E1-E51 stehen im Log; E4 ist für `vendor/` auf
  „abgelöst" gesetzt (E45).
- `CLAUDE.md`: Tech-Stack, Test- und Lint-Kommando; `.claude/settings.json`:
  Berechtigungen (E49, E50).
- [[arch]] (Subsystem-Tabelle) und [[spec]] (Scope: Zielhardware).
