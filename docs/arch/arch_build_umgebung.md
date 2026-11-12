---
type: arch
topic: build
status: aktuell
---

# Architektur Build: Einrichtung und Umgebung

Wie ein Rechner für den Bazel-Build eingerichtet wird und wie eine Shell zur
Build-Umgebung kommt: `setup.ps1`, `.env.local.ps1`, `start_env.ps1`, `bz.ps1`,
die Pin- und Lockfiles, die Bazel-Konfiguration und `vendor/`. Hub:
[[arch_build]]. Verbindliche Regeln: [[spec_build]]; Anleitungen: [[howto_setup]].
Das Warum steht in [[decisions]], Messungen in [[research_build_umgebung]] und
[[research_build_betrieb]].

Alle Skripte laufen unter PowerShell 7 und Windows PowerShell 5.1. Ihre
Konsolenmeldungen sind reines ASCII.

## Einrichtung: `setup.ps1`

Ein Lauf ist idempotent: Er prüft den Zustand und ergänzt nur, was fehlt oder
abweicht. Schalter `-Update` gleicht SDK-Kopie und Bazel-Abhängigkeiten
bewusst neu ab (s. unten). `setup.ps1` führt nie `pio upgrade`,
`pio pkg update` oder `pio system prune` aus. Schritte:

| Schritt | Inhalt |
|---|---|
| 1, 2 | Bazel-Pins lesen (`.bazelversion`, `tools/bazel-pins.yaml`; beide Versionen müssen übereinstimmen); portables Bazel nach `tools/bazel/bazel.exe` laden, SHA-256 gegen den Pin prüfen, ein vorhandenes `bazel.exe` per Hash und `--version` prüfen |
| 3 | PlatformIO-Home (`PLATFORMIO_CORE_DIR` oder `~/.platformio`) und `penv` prüfen (`python.exe`, `pio.exe`); Pins aus `tools/pio-pins.yaml` lesen; `pio --version` und Python-Version gegen die Pins |
| 4 | Pakete (Plattform, Toolchain, Framework, `tool-esptoolpy`) über die Version in `package.json` bzw. `platform.json` finden, nie über Ordnernamen; fehlende per `pio pkg install -g --skip-dependencies` nachinstallieren |
| 5 | Gegenproben: `gcc --version` (Version und Build), `esptool.py version`, Python-Version |
| 6 | COM-Port erkennen (`tools/ps/esp-port.ps1`): genau eine angeschlossene CH340-Bridge (USB VID 1A86, PID 7523) mit `(COMn)` im Gerätenamen ergibt `ESP_PORT`; bei keinem oder mehreren Geräten kein `ESP_PORT` und ein Hinweis. Die Abfrage liest nur die Geräteliste von Windows und öffnet keinen Port; ein Fehler der Abfrage ist eine Warnung |
| 7 | `.env.local.ps1` schreiben, nur wenn sich der Inhalt ändert |
| 8 | SDK-Kopie `libs/pIO-IDF` (`tools/ps/idf-sdk.ps1`, `Sync-IdfSdk`): Teilmenge von `<Framework>/tools/sdk/esp32` gegen `VERSION.yaml` und `SHA256SUMS` prüfen und Fehlendes aus der (zuvor geprüften) Quelle ergänzen; mit `-Update` Teilmenge abgleichen und die Lockfiles neu schreiben |
| 9 | Bazel-Abhängigkeiten vendoren (`tools/ps/bazel-vendor.ps1`, `Sync-BazelVendor`), s. Abschnitt `vendor/` unten |

Hilfsfunktionen liegen in `tools/ps/`: `flat-yaml.ps1` (Mini-Parser für das
flache YAML der Pins), `pio-pkg.ps1` (Paketsuche), `tool-check.ps1`
(Versionsprüfungen, gemeinsam mit `start_env.ps1`), `esp-env.ps1`
(Aktivieren und Wiederherstellen), `idf-sdk.ps1`, `esp-port.ps1`,
`bazel-vendor.ps1`. Unabhängig von `setup.ps1` laufen `vendor-arduino.ps1`
(Arduino-Core kopieren und prüfen) und `verify-image.ps1`
([[arch_build_firmware]]).

## Umgebung zur Laufzeit

**`.env.local.ps1`** (erzeugt von `setup.ps1`, git-ignoriert, per Dot-Source
geladen) setzt die rechnerabhängigen Pfade als Umgebungsvariablen:

| Variable | Bedeutung |
|---|---|
| `ESP_PIO_HOME` | PlatformIO-Home |
| `ESP_PLATFORM_DIR` | Ordner der Plattform `espressif32` |
| `ESP_TOOLCHAIN_DIR`, `ESP_TOOLCHAIN_BIN` | Xtensa-gcc-Paket und dessen `bin` |
| `ESP_FRAMEWORK_DIR` | Framework `framework-arduinoespressif32` |
| `ESP_ESPTOOL` | `esptool.py` im Paket `tool-esptoolpy` |
| `ESP_PYTHON` | Python aus `penv` |
| `ESP_PIO_EXE` | `pio.exe` aus `penv` |
| `ESP_BAZEL_EXE` | portables `bazel.exe` |
| `ESP_PORT` | optional: serieller Port des Boards |

Alle Pflichtvariablen müssen auf existierende Pfade zeigen, sonst bricht die
Aktivierung ab. `ESP_ENV_ACTIVE` markiert eine aktivierte Umgebung (Wert =
Repo-Wurzel).

**Aktivieren** (`tools/ps/esp-env.ps1`, `Enable-EspEnvironment`): lädt die
Datei, prüft die Pins billig (Manifest-Versionen der Pakete, `gcc --version`,
`python --version`, `bazel --version` gegen `.bazelversion`; keine Hashes) und
stellt den PATH um. Schlägt etwas fehl, bleiben PATH und Variablen
im Zustand der aufrufenden Sitzung und die Umgebung wird nicht aktiviert.

**`start_env.ps1`** (nur per Dot-Source: `. .\start_env.ps1`) aktiviert die
Umgebung in der Sitzung, setzt den Prompt-Prefix `(esp32) ` und stellt
`deactivate-esp` bereit, das PATH, Prompt und Variablen wiederherstellt. Doppeltes
Laden ändert nichts; das Skript beendet nie die Shell. Das eingecheckte
`.vscode/settings.json` deklariert ein Terminalprofil `ESP32 env` (pwsh 7,
Execution Policy `Bypass` nur für den Prozess), das `start_env.ps1` lädt.

**`bz.ps1`** ist der einzige Weg zu Bazel. Es lädt die Umgebung selbst, falls sie
nicht aktiv ist, und stellt PATH und Variablen danach wieder her. Es ruft
`ESP_BAZEL_EXE` mit den Startup-Parametern `--output_user_root=<Repo>\_build` und
`--host_jvm_args=-Djava.io.tmpdir=<Repo>\_build\tmp` auf, reicht alle Argumente
unverändert durch und gibt den Exit-Code von Bazel zurück. Liegt das aktuelle
Verzeichnis außerhalb des Repos, läuft Bazel in der Repo-Wurzel. Bei der
Argumentübergabe gelten die Quoting-Regeln aus [[spec_build]]; unter Windows
PowerShell 5.1 maskiert `bz` eingebettete Anführungszeichen selbst, und bei Start
per `-File` liest es die Rohargumente der Prozess-Kommandozeile.

**PATH:** `Enable-EspEnvironment` stellt `C:\Windows\System32`, die Repo-Wurzel
(Befehl `bz`) und `ESP_TOOLCHAIN_BIN` voran. System32 steht vorn, damit `cmd` zu
`cmd.exe` und nicht zu der extensionlosen Bash-Datei `cmd` aus MSYS2 auflöst; die
Folge ist, dass Namen, die es in System32 und MSYS2 gibt (z. B. `find`, `sort`,
`tar`), in der Sitzung auf die Windows-Programme zeigen. `tools\bazel` steht nicht
im PATH, damit kein direktes `bazel` an `bz` vorbei in den Standard-Output-Root
schreibt. Bazel erbt den PATH der aufrufenden Sitzung unverändert (auch MSYS2).

## Pins und Lockfiles

Pin-Dateien sind flaches YAML (`key: "value"`, `#`-Kommentare, keine
Verschachtelung), gelesen von `flat-yaml.ps1` und von den Repo-Regeln mit
eigenem Parser.

| Datei | Inhalt |
|---|---|
| `tools/pio-pins.yaml` | PlatformIO-Pakete (`platform`, `toolchain`, `framework`, `esptoolpy` als `<owner>/<name>@<version>`) und Gegenproben (`gcc_version`, `gcc_build`, `esptool_version`, `python_version`, `pio_core_version`) |
| `tools/bazel-pins.yaml` | `bazel_version`, `bazel_sha256`, `bazel_url_template` |
| `.bazelversion` | Bazel-Version, muss zu `bazel_version` passen |
| `libs/pIO-IDF/VERSION.yaml` | Herkunft der SDK-Kopie (Framework-Pin, Arduino-Core-Version, ESP-IDF-Version, Teilmenge) |
| `libs/pIO-IDF/SHA256SUMS` | Hashes aller kopierten SDK-Dateien (`sha256sum`-Format) |
| `libs/arduino_esp32/SHA256SUMS`, `VENDOR.md` | Hashes und Herkunft der Core-Kopie |
| `MODULE.bazel.lock` | aufgelöster Stand der Bazel-Module |

Für Werkzeugordner (Compiler, `esptool`) gibt es keine Hashes; sie sind über die
Version in `package.json` und die Ausgabe von `gcc --version`, `esptool version`
und `python --version` abgesichert. Die Repo-Regeln `@xtensa_gcc` und
`@esp_tools` prüfen dasselbe ([[arch_build_toolchain]]).

## Bazel-Konfiguration

`.bazelrc` (alle Einstellungen `common`, soweit nicht anders genannt):

- `--repo_contents_cache=` (leer): Der Cache läge sonst im Output-Root und damit
  im Haupt-Repo, was Bazel 9 mit einem Fehler quittiert.
- `--vendor_dir=vendor`: Fremd-Repos und Registry-Dateien liegen in `vendor/`.
- `--lockfile_mode=error`: Passt `MODULE.bazel.lock` nicht zu `MODULE.bazel`,
  bricht Bazel ab, statt die Lockdatei umzuschreiben. Aktualisiert wird nur mit
  `setup.ps1 -Update`.
- `--repo_env=BAZEL_DO_NOT_DETECT_CPP_TOOLCHAIN=1`: keine Host-C++-Erkennung.
- `build --config=esp32` als Standard; `--config=esp32` setzt
  `--platforms=//platforms:esp32`, `--config=x86` setzt
  `--platforms=//platforms:x86` (Bazel meldet dabei das doppelt gesetzte
  `--platforms`, die spätere Angabe gilt).

`.bazelignore` enthält `_build`, damit Bazel den Output-Root nicht als Paket
liest. `BUILD.bazel` an der Wurzel exportiert nur `tools/pio-pins.yaml`, damit
das Label `//:tools/pio-pins.yaml` auflöst. `MODULE.bazel` bindet `platforms` und
`rules_cc` in festen Versionen ein, die Repo-Regeln `esp_toolchain` und `esp_tools`
per `use_repo_rule` und registriert die Toolchain `//tools/toolchain:xtensa_esp32`.

## `vendor/`

`vendor/` enthält die Bazel-Abhängigkeiten aus dem Bazel Central Registry
(Regelsätze und Registry-Dateien), erzeugt von `bz vendor //...`. Der Ordner ist
git-ignoriert; eingecheckt ist nur `vendor/VENDOR.bazel`. Diese Datei hält mit
`ignore(...)` die rechnerabhängigen Repos draußen (`@xtensa_gcc`, `@esp_tools`
und das von `rules_kotlin` erzeugte Repo `com_github_jetbrains_kotlin`); ohne sie
würde `bz vendor` die PlatformIO-Repos ins Repo kopieren. `vendor/bazel-external`
ist eine von Bazel angelegte Junction in den Output-Root.

`Sync-BazelVendor` (Schritt 9) bricht ohne `vendor/VENDOR.bazel` sofort ab, sonst
ruft es `bz vendor //...` in einem Kindprozess auf, ohne `-Update` mit
`--lockfile_mode=error`, mit `-Update` mit `--lockfile_mode=update`. Bazel
vergleicht jedes vendorte Repo über seine Marker-Datei (`vendor/@<repo>.marker`)
mit der Definition aus `MODULE.bazel.lock` und lädt nur, was fehlt oder
veraltet ist; ist alles aktuell, lädt es nichts und ändert keine Datei. Das Skript
vergleicht den Stand von `vendor/` (Pfad, Größe, Zeitstempel, ohne Junctions) und
den SHA-256 von `MODULE.bazel.lock` vor und nach dem Aufruf und meldet beides,
bei geänderter Lockdatei mit dem Hinweis, sie einzuchecken. Fehlermeldungen
übersetzen eine abweichende Lockdatei in den Hinweis auf `-Update` und fehlendes
Netz in den Hinweis, `setup.ps1` mit Netz erneut auszuführen. Bazel räumt in
`vendor/` nicht auf; veraltete Dateien bleiben liegen.

Mit `vendor/` und `MODULE.bazel.lock` braucht der Build kein Netz (Beleg:
[[research_build_betrieb#^9-25]]). Der Bazel-Server behält die
Netz-Umgebung seines Starts; nach einem Netzwechsel startet `bz shutdown` ihn neu.
Warum `vendor/` nicht eingecheckt wird, steht in [[decisions]].
