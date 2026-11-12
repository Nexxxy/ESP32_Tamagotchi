---
type: research
topic: build
status: aktuell
---

# Research: Rechner, Werkzeuge und Windows-Umgebung

Befunde zum Rechner, zu den PlatformIO-Werkzeugen und zu den Windows-Eigenheiten
unter Bazel (T0-T2 und T4 in [[plan_build]]): Preflight am Gerät, installierte
Versionen, Verhalten von Bazel 9.3.2 und des Xtensa-gcc 8.4.0 unter Windows,
Einrichtungs- und Umgebungsskripte. Fortsetzung von [[research_build]] (dort
9.1-9.7, Referenzbuild und Toolchain) und [[research_build_sdk]] (9.8). Die Pfad-
und Header-Nachträge zu T4/T5 stehen dort ([[research_build#^9-7]],
[[research_build_sdk#^9-8]]) und werden hier nur verlinkt. Vergangenheit, mit
Datum.

## 9.9 Preflight: Gerät, PlatformIO und Werkzeugversionen (2026-11-12)

**Frage:** Welches Gerät hängt an COM3, welche PlatformIO-, Framework- und
Compiler-Versionen sind installiert, und was davon bestimmt die Pins und den
Aufbau des Builds (T0)? ^9-9

**Messung:** Abfrage des Geräts über `esptool` (`chip_id`, `flash_id`) an COM3;
Auslesen der `package.json`/`platform.json` der installierten PlatformIO-Pakete,
von `tools/sdk/versions.txt` im Framework und der Board-Definition `nodemcu-32s`;
`.comment` der vorkompilierten Blobs; Prüfung von PlatformIO-Python, Firmware-Offset
und Partitionstabelle in `platforms/espressif32/builder/main.py` und
`tools/platformio-build.py`/`platformio-build-esp32.py` des Frameworks; Registry
(`LongPathsEnabled`), PATH und Verzeichnisgrößen.

**Befund:**

| Was | Befund |
|---|---|
| Angeschlossenes Gerät | `USB-SERIAL CH340 (COM3)`, VID `1A86`, PID `7523`. USB-UART-Bridge, kein natives USB |
| Chip (am Gerät belegt) | ESP32-D0WD-V3, Revision v3.1; WiFi, BT, Dual Core, 240 MHz; Quarz 40 MHz |
| Flash (am Gerät belegt) | 4 MB, Hersteller-ID `0x5e`, Geräte-ID `0x4016` (Herstellername nicht belegt). Passt zur Board-Definition `nodemcu-32s` |
| PlatformIO | Core 6.1.16; `espressif32` 6.10.0 in `~/.platformio/platforms/`; CLI und Python liegen in `~/.platformio/penv` (`pio.exe`, Python 3.11.7) |
| esptool | `tool-esptoolpy` 1.40501.0 = `esptool.py` v4.5.1 |
| Arduino-Framework | `framework-arduinoespressif32` exakt 3.20017.241212+sha.dcc1105b (= arduino-esp32 2.0.17, ESP-IDF v4.4.7 `38eeba213a`); `tools/sdk/versions.txt` nennt `esp-idf: v4.4.7` |
| Compiler | Zwei Versionen nebeneinander, beide normal installierte PlatformIO-Pakete: unversionierter Ordner `toolchain-xtensa-esp32` = gcc **11.2.0** (esp-2022r1), Ordner `toolchain-xtensa-esp32@8.4.0+2021r2-patch5` = gcc **8.4.0** (esp-2021r2-patch5). Die Version steht in der `package.json`, **nicht** im Ordnernamen |
| Weitere installierte Versionen | `espressif32` 6.3.2; Framework 3.20009.0 und 3.20014.231204; `tool-esptoolpy` 1.30000.201119. Für den Plan ohne Belang |
| Blobs gebaut mit | `.comment` von `libfreertos.a`, `libesp_system.a`, `libnewlib.a`: `GCC: (crosstool-NG esp-2021r2-patch5) 8.4.0` |
| Flash-Tools | `tool-esptoolpy`, `tool-esptool`, `tool-mkspiffs`, `tool-mklittlefs`; `espota.py` und `gen_esp32part.py` im Framework |
| Board | `nodemcu-32s`: `mcu` esp32, 240 MHz, Flash 40 MHz `dio`, 4 MB, Upload 460800, Variante `nodemcu-32s` |
| Windows | `LongPathsEnabled` = 1 |
| Auf dem PATH | `python`, `cmake`, `ninja`, `git` (alle aus MSYS2). **Nicht** vorhanden: `pio`, `bazel`, `esptool` |
| Partitionen und Offsets | Die Variante bringt keine eigene Partitionstabelle, es gilt `default.csv` (app0 bei `0x10000`, Größe `0x140000`). Der Firmware-Offset `0x10000` ist Default in `platforms/espressif32/builder/main.py:305`, `nodemcu-32s` setzt keinen eigenen |
| Größen (nur ESP32) | Core-Quellen ca. 0,6 MB (46 Dateien: 20 `.cpp`, 26 `.c`, keine `.S`), Arduino-Libraries ca. 2,5 MB, SDK-Header ca. 18 MB, vorkompilierte SDK-Libs ca. 96 MB, Toolchain ca. 400 MB |

Wie PlatformIO den Arduino-Build zusammensetzt (maßgeblich für die
Bazel-Nachbildung), gelesen aus `framework-arduinoespressif32/tools/platformio-build.py`
und `platformio-build-esp32.py`. Das meiste davon ist an anderer Stelle belegt und
wird nur verlinkt:

- **Arduino-Core** (`cores/esp32`) und **Variante** (`variants/nodemcu-32s`)
  werden aus Quellen gebaut, der Core mit zusätzlichem `-DARDUINO_CORE_BUILD`
  ([[research_build#^9-2]], [[research_build#^9-3]]).
- Das **ESP-IDF** ist **vorkompiliert** (`tools/sdk/esp32/lib/*.a`) und wird nur
  gelinkt, mit Linker-Skripten (`memory.ld`, `sections.ld`, `esp32.rom.*.ld`,
  `esp32.peripherals.ld`), `--wrap`-Flags und `-u`-Symbolen. Die `LIBS`-Liste
  enthält Dutzende Libs mehrfach; unter Bazel gehört sie in eine Link-Gruppe.
  Zahlen, Herkunft der Archive und `spi_flash` nur aus `dio_qspi`:
  [[research_build#^9-4]].
- Die Compiler-Flags stehen vollständig und in Reihenfolge in
  [[research_build#^9-2]] (Rohliste in `tools/ref-pio/flags/`). Die Include-Pfade
  hängen vom Flash-Modus ab (`tools/sdk/esp32/dio_qspi/include`).
- **Image-Erzeugung:** `bootloader.bin` aus `bootloader_dio_40m.elf`
  (`elf2image`), `partitions.bin` aus `default.csv` (`gen_esp32part.py`),
  `boot_app0.bin`, Firmware via `elf2image` ([[research_build#^9-5]]). Offsets:
  Bootloader `0x1000`, Partitionen `0x8000`, `boot_app0` `0xe000`, Firmware
  `0x10000` (in T0 bestätigt).

**Konsequenz:** Der Compiler gcc 8.4.0 ist durch die `.comment` der Blobs belegt
(E3 in [[plan_build]]), ein PlatformIO-Update ist nicht nötig. Weil zwei
Compiler-Versionen nebeneinander liegen und die Version nur in der `package.json`
steht, prüft der Build Pakete über `name`/`version` der `package.json` plus die
Ausgabe von `gcc --version`, `esptool version` und `python --version` (E11, E21).
`pio`, `bazel` und `esptool` stehen nicht im PATH, `setup.ps1` und `bz`
adressieren sie über Pfade aus `~/.platformio` und `tools/bazel`; MSYS2 liefert
`python`, `cmake`, `ninja` und `git` (s. 9.10). Der Firmware-Offset `0x10000` und die
Tabelle `default.csv` gelten für T8/T9; Hashes lohnen nur für das kopierte SDK, ein
Hash der Werkzeug-Ordner (ca. 400 MB) wäre je Prüfung zu teuer (E11).
`LongPathsEnabled` = 1 hilft dem Xtensa-gcc nicht (s. [[#^9-10]]).

## 9.10 Windows-Befunde unter Bazel (2026-11-12)

**Frage:** Welche Windows-Eigenheiten von Bazel 9.3.2 und des Xtensa-gcc 8.4.0
begrenzen den Build (Bash, Links, MSVC, Pfadlänge, Sonderzeichen), und was
verbraucht das Pfadbudget (T2)? ^9-10

**Messung:** Bazel 9.3.2 und der Xtensa-gcc 8.4.0 aus PlatformIO, jeweils mit
kleinen Wegwerf-Regeln: `ctx.actions.run`,
`write`, `symlink`, `run_shell`/`genrule`, `bazel test`, `bazel run` eines
`.bat`-Ziels; Prüfung der Manifeste der gcc-Programme; Kompilieren mit Quell-,
Header- und Ausgabepfaden wachsender Länge; Toolchain-Pfad mit `@` und `+`;
Messung der Pfadlängen im Execroot.

**Befund:** Alle belegt mit Bazel 9.3.2 und dem Xtensa-gcc 8.4.0 aus PlatformIO.

| | Befund |
|---|---|
| a) Bash | `BAZEL_SH` nicht gesetzt, kein MSYS2 im PATH: Es gehen `ctx.actions.run` mit penv-Python, `write`, `symlink`, gcc als Aktion und `bazel run` eines `.bat`-Ziels. Es gehen **nicht** `run_shell`/`genrule` (Bazel sucht `c:\msys64\usr\bin\bash.exe`) und `bazel test` (Analyse scheitert am `sh_binary` `@bazel_tools//tools/test:collect_coverage`: „No suitable shell toolchain found"). Mit MSYS2 im PATH findet der Bazel-Client bash selbst, eine versehentliche Bash-Abhängigkeit fiele auf diesem PC also nicht auf |
| b) Links | `bazel-bin`, `bazel-out`, `bazel-testlogs`, `bazel-<ws>` entstehen als Junctions (ohne `--windows_enable_symlinks`); `ctx.actions.symlink` liefert ohne das Flag eine Kopie, mit dem Flag einen echten Symlink; `new_local_repository`: Ordner werden Junctions, Dateien ohne Flag Kopien. `//...` läuft nicht in die Junctions. Developer Mode ist an; ohne ihn ist es nicht belegt. Nichts davon steht in `.bazelrc` |
| c) MSVC | Ein reiner Starlark-Build holt nur `bazel_tools`, `platforms`, `host_platform`: kein `cc_configure`, keine MSVC-Warnung. Erst `bazel test` holt `cc_configure_extension` und `local_config_winsdk`, auch dort ohne Konsolenwarnung |
| d) Pfadlänge | gcc, g++, cc1, cc1plus, collect2, lto-wrapper, as, ld, ar haben kein Manifest, sind also nicht `longPathAware` (`LongPathsEnabled` = 1 am Rechner hilft nicht). Bis 259 Zeichen (voller Pfad der `.c`) kompiliert es, ab 260 `No such file or directory`; ebenso bei Headern über `-I` (290 Zeichen) und `-MD -MF` (289 Zeichen). Eine lange Ausgabe-`.o` (289 Zeichen) wird erzeugt. Alles, was Treiber oder cc1 anfasst (Quellen, Header, `.d`), muss bis 259 Zeichen bleiben |
| e) `@` und `+` | Der Toolchain-Pfad mit beiden Zeichen baut: gcc über absoluten Pfad als Aktion, gcc als Datei aus `new_local_repository`, Workspace-Ein-/Ausgaben mit `@`/`+`; Objekte sind ELF `e_machine` 0x5e (Xtensa) |
| f) Pfadbudget | Grenze 259, execroot 64 Zeichen. Präfix `<execroot>\bazel-out\<cfg>\bin\` = 80 + Länge von `<cfg>`: `x64_windows-fastbuild` (21) → 101, Spielraum 158; eigene CPU `xtensa-fastbuild` (16) → 96, Spielraum 163; mit Transitionssuffix `-ST-<12 hex>` (37) → 117, Spielraum 142. Objekte `<pkg>\_objs\<target>\<rel>.o`: Core schlimmster Fall ca. 188, längste Lib-Quelle (BluetoothSerial) ca. 215; SDK-Header (von cc1 gelesen) 65 + `libs\pIO-IDF\` (13) + längster Header (97) = 175. Annahmen: Repo bleibt unter `D:\projekte\arduino\ESP32_NodeMCU` (38 Zeichen), `pIO-IDF` spiegelt `tools/sdk/esp32`, Bazel vergibt 8-stellige output_base-Namen. Spielraum beim schlimmsten Objekt ca. 40 Zeichen; ein tiefer verschachteltes Repo verbraucht ihn |

Spätere Messungen zum Pfadbudget stehen nicht hier: Der Konfigurationsordner heißt
tatsächlich `x64_windows-fastbuild` und nicht `xtensa-fastbuild` (die Annahme in
Zeile f war falsch), der rohe gcc-Pfad mit `..`, der Header-Spielraum der
Toolchain (31 Zeichen) und der Toolchain-Präfix im Execroot (99 Zeichen) stehen in
[[research_build#^9-7]]; der längste SDK-Header (175 Zeichen, Spielraum 84) und die
Länge der Linker-Pfade in [[research_build_sdk#^9-8]].

Weitere Befunde:

- Output-Root `_build\<8 Zeichen>` (z. B. 49 Zeichen); Bazel 9 bricht ohne
  `common --repo_contents_cache=` in `.bazelrc` jeden Befehl mit Exit 2 ab
  („repo contents cache ... is inside the main repo"); ohne `.bazelignore`
  (`_build`) lädt `//...` Pakete aus `_build`.
- Jeder Bazel-Serverstart legt in `%TEMP%` einen Ordner `bazel-jni.<zufall>` an
  und räumt ihn nicht weg. `bz.ps1` setzt `-Djava.io.tmpdir`, er landet in
  `_build\tmp` (bleibt dort, `clean --expunge` entfernt ihn nicht).
- `bz info` holt ohne eigene `bazel_dep` Modulinformationen aus dem Bazel Central
  Registry (Netzzugriff) und erzeugt `MODULE.bazel.lock`.
- Unter `_build` können Junctions auf Repo- und Toolchain-Ordner liegen: zum
  Löschen `bz clean --expunge`, nicht rekursiv löschen.
- Beim ersten Entpacken meldete Bazel mehrfach „install base ... could not be
  renamed" (vermutlich Virenscanner), dann Erfolg.
- Bedienung von `bz` unter PowerShell: ein nacktes `--` muss als `'--'` gequotet
  werden; unter Windows PowerShell 5.1 gehen eingebettete `"` nur maskiert, und
  Leerraum innerhalb eingebetteter `"` (`--copt=-DSTR="a b"`) kommt zerlegt an
  (pwsh 7: geht). Bei `pwsh -File` zerlegt PowerShell Argumente der Form
  `-...:...`, darum liest `bz` dort die Rohargumente aus
  `[Environment]::GetCommandLineArgs()`.
- Ein Wechsel zwischen Shells mit und ohne MSYS2 im PATH startet den Bazel-Server
  neu (Startoption `-Dbazel.windows_unix_root` unterscheidet sich), einmal 60 s
  Wartezeit. Fremde `%TEMP%\bazel-jni.*` stammen von vor `_build\tmp`.
- **`cmd` unter MSYS2:** `G:\programmierung\msys2\usr\bin\cmd` ist eine
  Bash-Datei ohne Endung (`"$COMSPEC" "$@"`), die im Benutzer-PATH vor
  `C:\Windows\System32\cmd.exe` steht. Der Nutzer sah den Dialog „Wählen Sie
  eine App aus, um 'cmd' zu öffnen"; die Messung (100 s) fing das Fenster nicht,
  der Auslöser ist nicht belegt, nur der Mechanismus.

**Konsequenz:** Folge-Tasks beachten:

- **Keine Bash im Build** (a): Eigene Starlark-Regeln mit `ctx.actions.run` und
  penv-Python statt `genrule`/`run_shell`/`sh_*`; `bazel test` geht ohne Bash nicht
  (relevant, falls „Test" mehr heißt als `build`, E7). Weil MSYS2 im PATH steht,
  fiele eine versehentliche Bash-Abhängigkeit auf diesem PC nicht auf (E15, E22).
- **Links** (b): Nichts davon steht in `.bazelrc`; ob die Junctions `bazel-*` und
  `ctx.actions.symlink` ohne Developer Mode ebenso funktionieren, ist offen.
  Unter `_build` nie rekursiv löschen, nur `bz clean --expunge`.
- **MSVC** (c): Die Host-C++-Erkennung ist abgeschaltet (E20); echte
  `bazel test`-Ziele würden `cc_configure_extension` holen, die Wirkung ist nicht
  belegt.
- **Pfadlänge** (d, f): Alles, was gcc, cc1 oder `.d`-Dateien anfasst, bleibt bis
  259 Zeichen. T6 misst die Core-Pfade (Objekte schlimmster Fall ca. 188, Spielraum
  ca. 40 Zeichen); der Repo-Pfad bleibt kurz, `_build` liegt im Workspace
  (E15). Ein tiefer verschachteltes Repo, längere Konfigurations- oder
  Transitionsnamen und lange SDK-Header-Namen verbrauchen den Spielraum.
- **`@` und `+`** (e): Der PlatformIO-Pfad `toolchain-xtensa-esp32@8.4.0+2021r2-patch5`
  ist unkritisch.
- **`.bazelrc`, `.bazelignore`, `bz`:** `common --repo_contents_cache=`,
  `_build` in `.bazelignore` und `-Djava.io.tmpdir` in `bz.ps1` sind nötig (E15);
  die Quoting-Regeln von `bz` gelten für Skripte und Agenten, die `bz` aufrufen.
- **Netz** (T10): `bazel vendor` und `MODULE.bazel.lock` müssen schon die
  Registry-Zugriffe von `bz info` abdecken.
- **PATH-Wechsel und `cmd`:** Wer zwischen Shells mit und ohne MSYS2 wechselt,
  zahlt einen Serverneustart; `System32` vorn im PATH der Sitzung löst das
  `cmd`-Problem (E22).

## 9.11 Einrichtungs- und Umgebungsskripte: Paketbindung und Nachtests (2026-11-12)

**Frage:** Wie bindet `pio pkg install` Pakete an Versionen, und halten
`setup.ps1`, `bz`, `start_env.ps1` und die späteren Nachträge (Host-Erkennung,
PATH-Anpassung) unter pwsh 7 und Windows PowerShell 5.1 in den Normal- und
Fehlerfällen (T1, T2, T4)? ^9-11

**Messung:** `setup.ps1`, `bz` und `start_env.ps1` je unter pwsh 7 und Windows
PowerShell 5.1, je zweimal gelaufen; Negativfälle mit manipulierten Pins,
Dateien und Skripten in Repo-Kopien; `pio pkg show`/`install` an
`tool-esptoolpy`; Build Event Protocol; `pio system prune` als Dry-Run; `git
check-ignore` und `git add -n`.

**Befund:**

- **`setup.ps1` (T1):** läuft unter pwsh 7 und Windows PowerShell 5.1 (ASCII-only,
  ohne Adminrechte); der zweite Lauf ist ein reiner Check (nichts neu geschrieben,
  Hash und Zeitstempel gleich). Negativtests brechen mit klarer Meldung und Exit 1
  ab: abweichende `.bazelversion`, falscher Hash-Pin, gefälschte `bazel.exe`,
  kaputte YAML-Zeile, doppelter oder fehlender Schlüssel. Der Installationspfad
  ist gegen ein Fake-PlatformIO-Home geprüft. Erzeugt und ignoriert:
  `tools/bazel/bazel.exe`, `.env.local.ps1`.
- **Bindung von `pio pkg install` (T1):** eine nackte `owner/name@version` bindet
  exakt (belegt an `tool-esptoolpy@1.40501.0`); das Suffix `+2021r2-patch5` bzw.
  `+sha.…` bindet nur auf genau diesen Build, nur `8.4.0` ohne Suffix passt auf
  alle 8.4.0-Builds, die Pins tragen das volle Suffix. `-p` ohne
  `--skip-dependencies` zieht Plattformpakete mit (belegt). `pkg show` und
  `install` ändern nur `~/.platformio/.cache`.
- **`pio system prune`:** Der Dry-Run listet nur das Framework
  `framework-arduinoespressif32 3.20014.231204` und Cache-Daten als löschbar; die
  Toolchain 8.4.0 und die anderen `@`-Pakete stehen nicht auf der Liste
  (vermutlich, weil `espressif32` 6.10.0 sie in `platform.json` verlangt). Ob sie
  nach einem Plattform-Update löschbar würden, ist nicht belegt.
- **Umgebung (T2):** `bz version` läuft aus einer frischen Shell ohne
  PATH-Anpassung (Exit 0), unter dem Benutzerprofil entsteht kein
  `_bazel_*`-Ordner; Zweitladen vergrößert den PATH nicht, `deactivate-esp`
  stellt alles wieder her. Negativfälle (fehlende `.env.local.ps1`, falscher Pin,
  falsche gcc-Version, abweichende `.bazelversion`, kaputte YAML-Zeile) melden
  laut, die Shell lebt weiter, `bz` endet mit Exit 1. Argumente erreichen Bazel
  unverändert (über das Build Event Protocol geprüft). Mit dem PATH ohne
  `tools\bazel` ist `bazel` als Befehl nicht auffindbar, `bz` schon;
  `deactivate-esp` stellt PATH, Prompt und Variablen her, `setup.ps1` bleibt
  grün.
- **`.vscode/settings.json`:** `git check-ignore` und `git add -n` zeigen, dass
  die Datei trotz der globalen Git-Ignore-Datei des Nutzers nicht ignoriert wird
  (Freigabe per `!/.vscode/` in der Projekt-`.gitignore`).
- **Host-Erkennung abgeschaltet (T4-Nachtrag):** `bz build //tools/toolchain:smoke`
  Exit 0 (ca. 3 s warm; frisch nach `clean --expunge` ca. 16 s, ohne Warnung);
  `build`, `query`, `cquery`, `info`, `mod graph` Exit 0; `--config=x86` Exit 1
  mit „No matching toolchains found for types
  @@bazel_tools//tools/cpp:toolchain_type" (keine MSVC-Meldung, kein Absturz);
  `bz test //tools/toolchain:smoke` Exit 4 (kein Testziel, der Build-Teil lief
  durch). `bz build //...` Exit 0.
- **`C:\Windows\System32` vorn im PATH der Sitzung (T4-Nachtrag):** `cmd` löst
  zu `C:\WINDOWS\System32\cmd.exe` auf, `Start-Process cmd` öffnet keinen Dialog,
  kein Doppeleintrag beim Zweitladen (auch bei abweichender Schreibweise),
  `deactivate-esp` stellt PATH, Prompt und `ESP_*` her, `bz` läuft aus einer nicht
  aktivierten Shell, `git`, `python` und `bash` bleiben auffindbar, `setup.ps1`
  bleibt grün; `bz.ps1` ändert den PATH des Bazel-Prozesses weiterhin nicht. Die
  Folge: 15 gleichnamige Windows-Programme gewinnen in der Sitzung (`find`,
  `sort`, `tar`, `curl`, `timeout`, `more`, `tree`, `whoami`, `hostname`,
  `expand`, `ftp`, `klist`, `reset`, `edit`, `cmd`).

**Konsequenz:** `setup.ps1` installiert Pakete nur, wenn sie fehlen, immer mit
`--skip-dependencies`, und führt nie `pio upgrade`, `pio pkg update` oder
`pio system prune` aus (E12); ein Plattform-Update bleibt ein Argument, die
Werkzeuge doch nach `tools/` zu kopieren. Die Umgebung ist shell-unabhängig
(pwsh 7 und PowerShell 5.1). Künftige Bash-Genrules oder `run_shell`-Aktionen, die
z. B. `find` oder `sort` ohne Pfad aufrufen, könnten die Windows-Programme
erwischen (Folgeplan: `--incompatible_strict_action_env` bzw. `--action_env=PATH`);
der Smoke-Build ist nicht betroffen. Die Wirkung der abgeschalteten
Host-Erkennung auf echte `bazel test`-Ziele ist nicht belegt (E20, E22).
