---
type: arch
topic: build
status: aktuell
---

# Architektur Build: PC-Toolchain (MSYS2-GCC)

Wie Bazel den MSYS2-GCC als zweite C++-Toolchain einbindet: Repo-Regel
`@host_gcc`, `cc_toolchain` mit ihren Flags und der Plattform-Übergang, über
den PC-Programme (Simulator, Tests) im selben Lauf wie die Firmware bauen. Hub:
[[arch_build]]. Suche und Prüfung des Compilers, `HOST_CC_*` und PATH:
[[arch_build_umgebung]]. Verbindliche Regeln: [[spec_build]]. Das Warum steht in
[[decisions]].

## Überblick

- Die Firmware baut mit dem Xtensa-gcc ([[arch_build_toolchain]]), PC-Programme
  mit dem MSYS2-GCC (UCRT64, sonst MINGW64; Mindestversion und Maschine aus
  `tools/host-pins.yaml`, Version nicht gepinnt).
- Der Pfad zum Compiler ist rechnerabhängig: `HOST_CC_DIR` aus
  `.env.local.ps1`, geladen von `bz`. Kein eingecheckter Pfad nennt ihn.
- PC-Programme sind statisch gelinkte `.exe`; sie laufen ohne MSYS2 im PATH.
- `.\bz.ps1 build //...` baut Firmware und PC-Programme in einem Lauf.

## Repo-Regel `@host_gcc`

`tools/toolchain/host_toolchain.bzl` erzeugt das Repo `@host_gcc` (in
`MODULE.bazel` per `use_repo_rule`):

1. Die Umgebung des Compilers kommt aus `HOST_CC_DIR` (per
   `repository_ctx.getenv`, also von Bazel beobachtet: ein anderer Wert lässt die
   Regel neu laufen); `HOST_CC_BIN` ist immer `HOST_CC_DIR\bin`. Fehlt die
   Variable oder zeigt sie ins Leere, bricht die Regel mit
   `[host_toolchain] FEHLER` und dem Hinweis auf `setup.ps1` ab.
2. Die Pins stammen aus `tools/host-pins.yaml` (Label
   `//:tools/host-pins.yaml`, beobachtet): `g++ -dumpmachine` muss `gcc_machine`
   sein, die Hauptversion von `g++ --version` mindestens `gcc_min_major`.
3. Das Repo enthält ein `BUILD.bazel` aus `host_toolchain_repo.BUILD.tpl` mit
   dem `cc_toolchain`, die eingebauten Include-Ordner (per `g++ -E -v` und
   `gcc -E -v` ermittelt, nicht hartkodiert) und `toolchain_stamp.txt`.

**Absolute Pfade statt Junctions:** Anders als `@xtensa_gcc` verlinkt die Regel
die Compiler-Ordner nicht ins Repo. MSYS2-GCC leitet sein Sysroot aus dem Ordner
ab, in dem die Programme liegen; über eine Junction im Repo zeigte es ins Leere.
Die Toolchain-Konfiguration trägt darum absolute Pfade, die nur im erzeugten
`BUILD.bazel` unter `_build` stehen, nicht in eingecheckten Dateien und nicht in
`MODULE.bazel.lock`.

**Neubau nach einem Compiler-Update:** Die Regel beobachtet `g++.exe`,
`gcc.exe`, `cc1plus.exe`, `cc1.exe`, `as.exe`, `ld.exe` und
`include/_mingw_mac.h`. Ändert sich eine davon (z. B. durch `pacman -Syu`), läuft
die Regel neu und schreibt `toolchain_stamp.txt` (Versionszeilen von GCC,
binutils und den MinGW-Headern). Der Stempel ist Eingabe jeder Compile- und
Link-Aktion, die Aktionen laufen dann neu.

`tools/toolchain/BUILD.bazel` registriert `toolchain host_x86_64_windows`
(`exec_compatible_with` und `target_compatible_with` je Windows x86_64,
Toolchain-Typ `@bazel_tools//tools/cpp:toolchain_type`); `MODULE.bazel`
registriert sie neben `xtensa_esp32` mit `register_toolchains`. Die Auswahl
läuft über die Zielplattform: `//platforms:esp32` (CPU xtensa) bekommt den
Xtensa-gcc, `//platforms:x86` den MSYS2-GCC. Ein PC-Ziel ohne Plattform-Wechsel
baut mit `--config=x86` ([[arch_build_umgebung#Bazel-Konfiguration]]).

## `cc_toolchain`

`tools/toolchain/host_cc_toolchain_config.bzl` konfiguriert die Toolchain
(Kennung `mingw-gcc`, Zielsystem `x86_64-w64-mingw32`) mit `no_legacy_features`;
jedes Flag kommt aus einem Feature der Datei, die Reihenfolge der Features ist
die Reihenfolge auf der Befehlszeile (wie bei der Xtensa-Toolchain,
[[arch_build_toolchain]]).

- **Werkzeuge:** `gcc` für C und Assembler, `g++` für C++ und Link, `ar rcsD`
  (deterministisch, Zeitstempel 0) für Archive, `strip`.
- **Compile-Flags:** C++ `-std=gnu++17`, C `-std=gnu17`, dazu `-O2
  -ffp-contract=off -Wall -Wextra`. `-O2` gilt in jedem Modus außer `-c dbg`
  (`-O0 -g3`), auch in `fastbuild`, damit PC-Programme im Standardmodus schnell
  rechnen; `-c opt` ergänzt `-DNDEBUG`. Kein `-ffast-math`: Gleitkommazahlen
  sollen auf PC und ESP32 dieselben Ergebnisse liefern. Danach `-MD -MF <d>`,
  `copts`, `-D`-Defines und Include-Pfade; Eigene `copts` stehen hinter den
  Toolchain-Flags und gewinnen.
- **Link:** `-static -static-libgcc -static-libstdc++`; ausführbare Dateien
  enden auf `.exe`. Dynamische Bibliotheken gibt es nicht (kein
  `supports_dynamic_linker`): `cc_library` erzeugt nur `.a`. Das Feature
  `targets_windows` ist nicht gesetzt, weil es DLL- und DEF-Logik von `rules_cc`
  einschaltet, die statisch gelinkte Programme nicht brauchen.
- **PATH der Aktionen:** Das Feature `host_path_env` setzt den PATH jeder
  Compile-, Link- und Archiv-Aktion auf `HOST_CC_BIN`. `cc1plus.exe` und
  `cc1.exe` liegen unter `lib\gcc\...` und laden DLLs aus `HOST_CC_BIN`; ohne
  diesen PATH bricht der Compiler ohne Meldung ab. Die Sitzung muss dafür
  nichts tun.

## PC-Programme im selben Build

Die Standard-Plattform ist `esp32`. `tools/toolchain/host_binary.bzl` löst das
mit einem Plattform-Übergang:

- **`host_binary`** (Regel): Das Attribut `binary` baut per Transition für
  `//platforms:x86`; die Regel stellt das Ergebnis als `<name>.exe` bereit
  (Symlink-Aktion auf die `.exe` der x86-Konfiguration). `bz run //<paket>:<name>`
  startet es.
- **`host_cc_binary`** (Makro): legt `cc_binary` `<name>_bin` und `host_binary`
  `<name>` an. Das innere `cc_binary` trägt `target_compatible_with =
  HOST_ONLY` (Windows x86_64) und wird unter der Plattform `esp32` als
  inkompatibel übersprungen; das `host_binary` baut es über den Übergang.
- **`HOST_ONLY`**: Konstante für `target_compatible_with` von Zielen, die nur auf
  dem PC bauen.

Die Regel gehört dem Repo, nicht einem Regelsatz aus dem Bazel Central
Registry: keine neue `bazel_dep`, `vendor/` bleibt unverändert.

`tools/sim/BUILD.bazel` enthält mit `//tools/sim:hello` (`hello.cpp`) das
Hallo-Welt-Programm der Toolchain: `bz build //tools/sim:hello` ergibt
`bazel-bin/tools/sim/hello.exe`, `bz run //tools/sim:hello` startet es. Dazu
kommen die Bibliothek `simlib` und die Programme `pflege_sim` und `test`
([[arch_sim]]); `bz run //tools/sim:test` startet die Tests,
`bz run //tools/sim:pflege_sim '--' <Optionen>` den Simulator.
`tools/pcsim/BUILD.bazel` baut mit `host_cc_binary` den PC-Simulator
`//tools/pcsim:tamasim` (Win32, `-lgdi32 -luser32`) und `//tools/pcsim:pixelcheck`
([[arch_pcsim]]).

`tools/fw/BUILD.bazel` baut mit `host_cc_binary` die Fachtests `//tools/fw:test`
(Scheduler, Tasten-Entprellung, Halte-Erkenner und virtuelle Tasten, Panel-Geometrie, Zeilenleser der
Konsole, Kern der Zeit-Lib, Bild-ID und Pet-Modell, Ring-Menü und Screen-Maschine, Minuten-Zusammenfassung,
Minispiel-Sitzung samt Liste der Spiele und der Hindernislauf:
`test_sched.cpp`, `test_input.cpp`, `test_panel.cpp`, `test_cmdline.cpp`,
`test_worldtime.cpp`, `test_pet.cpp`, `test_ui.cpp`, `test_health.cpp`, `test_minigame.cpp`,
`test_obstacle_run.cpp`; [[arch_firmware#Fachtests]]). Die
plattformneutralen Ziele `//src/core/sched`, `//src/core/input`, `//src/core/cmdline`,
`//src/core/pet`, `//src/core/ui`, `//src/core/health`, `//src/core/minigame:registry` und `:session`,
`//src/minigames/obstacle_run`, `//src/core/rng`, `//src/visu:image_id`, `//libs/WorldTime`
(nur der Kern, [[arch_build_libs#WorldTime]]) und `//src/hal:panel` hängen dafür
direkt an; es gibt weder Vorschau noch Bild-Ausgabe für die Anzeige. Das zweite Programm dort,
`//tools/fw:catalog`, listet die Namen der Minispiel-Bühne ohne LUXEL-Grafik (Ziel
`//src/core/minigame:stage` und `//libs/LUXEL`; informiert nur).

Die Core-Bibliotheken unter `src/core` ([[arch_sim#Spiellogik im Kern|Spiellogik]])
sind keine PC-Ziele: Sie bauen unter der Standard-Plattform für den ESP32 und
über die PC-Programme für x86. Ihre gemeinsamen Flags (`-ffp-contract=off`) stehen
in `src/core/core.bzl` (`CORE_COPTS`), weil die Xtensa-Toolchain sie nicht von
selbst setzt.

## Parameter-Schema erzeugen

Die Regel `sim_schema_gen` (`tools/sim/schema/schema.bzl`) erzeugt aus dem
Parameter-Schema `tools/sim/schema/params.json` eine Datei: je nach Attribut
`part` den Balancing-Header (`balance`), den PC-Header (`sim`) oder die JSON der
Regler (`json`); Formate und Inhalte stehen in
[[spec_sim#Parameter-Schema]]. Die Ziele:

| Ziel | Ausgabe |
|---|---|
| `//src/core/balance:balance_gen` | `balance_gen.h` (Teil der Bibliothek `//src/core/balance`) |
| `//tools/sim:sim_params_gen` | `sim_params_gen.h` (Teil von `simlib`) |
| `//tools/sim/schema:sim_schema_json` | `sim_schema.json`, gebaut von `pflege_sim.ps1` |

- **Eine Starlark-Aktion, kein `genrule`:** `ctx.actions.run` startet das Python
  aus `@esp_tools` (`EspToolsInfo.python`, dasselbe Python wie die Image-Regeln,
  [[arch_build_firmware]]) direkt als Programm der Aktion; der Generator
  `gen_schema.py` braucht nur die Standardbibliothek. Ein `genrule` bräuchte
  Bash, die es in dieser Umgebung nicht gibt.
- **Eingaben:** das Schema und der Generator (Attribute `schema` und
  `_generator`); ändert sich eine der beiden Dateien, läuft die Aktion neu.
- **`-B`:** die Aktion ruft Python mit `-B` auf, damit kein `__pycache__`
  neben dem Generator im Quellbaum entsteht.
- Das Attribut `balance_include` setzt (nur für `part = "sim"`) den Include-Pfad
  des Balance-Headers.
