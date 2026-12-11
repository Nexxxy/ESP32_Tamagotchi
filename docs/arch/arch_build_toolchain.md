---
type: arch
topic: build
status: aktuell
---

# Architektur Build: Toolchain und Plattformen

Wie Bazel den Xtensa-gcc aus PlatformIO einbindet: Plattformen, Repo-Regeln
`@xtensa_gcc` und `@esp_tools`, die `cc_toolchain` mit ihren Flags und die
Abbildung der `__FILE__`-Pfade. Die zweite Toolchain für den PC (MSYS2-GCC)
steht in [[arch_build_host]]. Hub: [[arch_build]]. Verbindliche Regeln:
[[spec_build]]. Das Warum steht in [[decisions]], Messungen in [[research_build]]
(Toolchain) und [[research_build_umgebung]] (Windows).

## Plattformen

`platforms/BUILD.bazel` definiert:

- `//platforms:esp32`: CPU `@platforms//cpu:xtensa`, OS `@platforms//os:none`
  (bare metal) und das Constraint `//platforms:mcu_esp32`. Standard-Plattform
  über `build --config=esp32` in `.bazelrc`.
- `//platforms:x86`: CPU `x86_64`, OS `windows`. Die Toolchain dafür ist der
  MSYS2-GCC (`@host_gcc`, [[arch_build_host]]); die Host-C++-Erkennung von Bazel
  ist abgeschaltet. PC-Programme wechseln per Plattform-Übergang auf diese
  Plattform, auch unter der Standard-Plattform `esp32`.
- `constraint_setting` `mcu` mit dem Wert `mcu_esp32` und das `config_setting`
  `//platforms:is_esp32`. Ein eigenes Constraint ist nötig, weil die CPU `xtensa`
  allein nicht reicht: ESP32-S2/S3 sind ebenfalls Xtensa, brauchen aber einen
  anderen Compiler.

Konvention: ESP32-only-Ziele tragen `target_compatible_with =
["//platforms:mcu_esp32"]`; Fallunterscheidungen laufen per `select` über
`//platforms:is_esp32`. Unter `--config=x86` werden solche Ziele in Sammelzielen
(`//src:all`, `//libs:all`) übersprungen; ein explizit genanntes ESP32-Ziel
(`//src:firmware`, `//src:image`) endet mit Exit 1 („incompatible and cannot be
built, but was explicitly requested"). `//h:headers` ist plattformneutral;
`//tools/toolchain:smoke` hat bewusst kein `target_compatible_with` und baut
darum unter `--config=x86` mit dem PC-Compiler.

## Repo-Regel `@xtensa_gcc`

`tools/toolchain/esp_toolchain.bzl` erzeugt das Repo `@xtensa_gcc` (in
`MODULE.bazel` per `use_repo_rule`):

1. Der Pfad der Toolchain kommt aus `ESP_TOOLCHAIN_DIR`, der Framework-Pfad aus
   `ESP_FRAMEWORK_DIR` (beide per `repository_ctx.getenv`, also von Bazel
   beobachtet: ein anderer Wert lässt die Regel neu laufen).
2. Die Pins stammen aus `tools/pio-pins.yaml` (Label `//:tools/pio-pins.yaml`,
   beobachtet): `name` und `version` der `package.json` müssen zum Pin
   `toolchain` passen, `gcc --version` zu `gcc_build` und `gcc_version`. Jede
   Abweichung bricht mit `[esp_toolchain] FEHLER` ab.
3. Das Repo enthält `bin`, `lib`, `libexec` und `xtensa-esp32-elf` als
   Verweise (unter Windows Junctions) auf die PlatformIO-Toolchain, die
   eingebauten Include-Ordner (per `gcc -E -v` ermittelt, nicht hartkodiert) und
   ein `BUILD.bazel` aus `toolchain_repo.BUILD.tpl` mit dem `cc_toolchain`.

Der Benutzerpfad steht damit nur im erzeugten Repo unter `_build`, nicht in
eingecheckten Dateien und nicht in `MODULE.bazel.lock`. Unter `_build` liegen
Junctions auf PlatformIO; `_build` wird nur mit `bz clean --expunge` gelöscht,
nie rekursiv.

`tools/toolchain/BUILD.bazel` registriert `toolchain xtensa_esp32`
(`exec_compatible_with` Windows x86_64, `target_compatible_with` xtensa, none,
`mcu_esp32`), registriert in `MODULE.bazel` mit `register_toolchains`.

## `cc_toolchain`

`tools/toolchain/cc_toolchain_config.bzl` konfiguriert die Toolchain mit
`no_legacy_features`: Bazel fügt keine eigenen Standardflags ein (kein
`-frandom-seed`, `-fPIC`, `-gsplit-dwarf`, keine Datums-Redaktion), jedes Flag auf
der Befehlszeile kommt aus einem Feature der Datei. Die Reihenfolge der Features
ist die Reihenfolge auf der Befehlszeile.

- **Werkzeuge:** `gcc` für C und Assembler, `g++` für C++ und Link, `gcc-ar rcs`
  für Archive, `strip`.
- **Compile-Flags** (gleiche Flags in gleicher Reihenfolge wie der
  PlatformIO-Referenzbuild, immer gesetzt; `-c opt` und `-c dbg` erzeugen
  dieselbe Befehlszeile):
  ```
  -Wno-frame-address
  C++: -std=gnu++11 -fexceptions -fno-rtti      C: -std=gnu99 -Wno-old-style-declaration
  -Os -mlongcalls -ffunction-sections -fdata-sections
  -Wno-error=unused-function -Wno-error=unused-variable
  -Wno-error=deprecated-declarations -Wno-unused-parameter -Wno-sign-compare
  -ggdb -freorder-blocks -Wwrite-strings -fstack-protector
  -fstrict-volatile-bitfields -Wno-error=unused-but-set-variable
  -fno-jump-tables -fno-tree-switch-conversion
  ```
  Danach `-MD -MF <d>` (Abhängigkeitsdatei an festem Ort; die Referenz hat
  `-MMD`, ohne Wirkung aufs Objekt), die `-fmacro-prefix-map`, `copts`,
  `-D`-Defines, Include-Pfade (`-iquote`, `-I`, `-isystem`) und zuletzt die
  Quelldatei. `-DPLATFORMIO` wird nie gesetzt.
- **Link-Basis:** `-o <elf>` und `-mlongcalls -Wno-frame-address
  -Wl,--gc-sections -fno-rtti -fno-lto`; `-T`, `--wrap`, `-u` und die
  Bibliotheken kommen vom SDK-Paket und von der Link-Regel
  ([[arch_build_libs]], [[arch_build_firmware]]).
- Eigener Code kann Flags über `copts` setzen; sie stehen hinter den
  Toolchain-Flags und gewinnen (`//src:app` setzt `-std=gnu++17`).
- `__DATE__` und `__TIME__` werden nicht redigiert: Code, der sie benutzt, macht
  das Image zeitabhängig.

## `__FILE__`-Abbildung

Das Image enthält die PlatformIO-Framework-Pfade, nicht die Repo-Pfade. Das
Feature `esp32_macro_prefix_map` setzt auf jeder Compile-Aktion vier
`-fmacro-prefix-map`, die Ordner im Repo (relativ zum Execroot, wie Bazel sie dem
Compiler gibt) auf Ordner unter `ESP_FRAMEWORK_DIR` abbilden. Die Tabelle
`_FRAMEWORK_PREFIX_MAP` in `cc_toolchain_config.bzl` deckt Core und Variante
(`libs/arduino_esp32/cores/esp32/`, `libs/arduino_esp32/variants/nodemcu-32s/`)
und die SDK-Header (`libs/pIO-IDF/include/`, `libs/pIO-IDF/dio_qspi/include/`)
ab. Eigene Quellen (`src/`, `h/`) passen auf keinen Präfix und bleiben relativ.
DWARF bleibt unverändert. Eine weitere Lib mit Quellen oder Headern im Image
braucht einen Eintrag in der Tabelle. Der Preis ist, dass der Benutzername im
Image steht; Begründung in [[decisions]], Messung in
[[research_build_core#^9-14]].

## Repo-Regel `@esp_tools`

`tools/esp/esp_tools.bzl` (Vorlage `esp_tools_repo.BUILD.tpl`) stellt die
Werkzeuge der Image-Regeln bereit. Eingaben: `ESP_PYTHON`, `ESP_ESPTOOL`,
`ESP_FRAMEWORK_DIR` (per `getenv`) und `tools/pio-pins.yaml`. Geprüft wird beim
Fetch: `package.json` neben `esptool.py` gegen `esptoolpy`, `package.json` des
Frameworks gegen `framework`, `python --version` gegen `python_version`,
`python esptool.py version` gegen `esptool_version`, dazu das Vorhandensein von
`tools/gen_esp32part.py`, `tools/partitions/default.csv` und
`tools/partitions/boot_app0.bin` im Framework. Abweichungen brechen mit
`[esp_tools] FEHLER` ab.

Das Repo enthält `esptool.py` und `gen_esp32part.py` als Kopien (beobachtet),
`esptool/` und `partitions/` als Junctions, `defs.bzl` mit `PYTHON` (absoluter
Pfad) und ein `BUILD.bazel` mit dem Ziel `:tools` (Provider `EspToolsInfo`, s.
[[arch_build_firmware]]) und `exports_files` für `partitions/*.csv` und
`partitions/boot_app0.bin`. Nicht von Bazel verfolgt sind die Python-Installation
und die Pakete im `penv` (z. B. pyserial); sie sind nur über `python_version` und
`esptool_version` abgesichert.

## Smoke-Ziele

`//tools/toolchain:smoke` (`cc_library` aus einer C- und einer C++-Datei) prüft die
Toolchain; `smoke_link` (Tag `manual`) prüft einen Link ohne SDK. Weitere
Smoke-Ziele hängen am SDK und am Core ([[arch_build_libs]]); die Link-Smokes
tragen den Tag `manual` und laufen nicht in `//...`.
