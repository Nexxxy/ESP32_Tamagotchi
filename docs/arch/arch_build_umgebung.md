---
type: arch
topic: build
status: aktuell
---

# Architektur Build: Einrichtung und Umgebung

Wie ein Rechner für den Bazel-Build eingerichtet wird und wie eine Shell zur
Build-Umgebung kommt: `setup.ps1`, die Suche nach dem PC-Compiler,
`.env.local.ps1`, `start_env.ps1`, `bz.ps1`, die Pin- und Lockfiles, die
Bazel-Konfiguration und `vendor/`. Hub:
[[arch_build]]. Verbindliche Regeln: [[spec_build]]; Anleitungen: [[howto_setup]].
Das Warum steht in [[decisions]], Messungen in [[research_build_umgebung]] und
[[research_build_betrieb]].

Alle Skripte laufen unter PowerShell 7 und Windows PowerShell 5.1. Ihre
Konsolenmeldungen sind reines ASCII.

## Einrichtung: `setup.ps1`

Ein Lauf ist idempotent: Er prüft den Zustand und ergänzt nur, was fehlt oder
abweicht. Schalter `-Update` gleicht SDK-Kopie und Bazel-Abhängigkeiten
bewusst neu ab (s. unten). Der Parameter `-Msys2Root <Ordner>` gibt den
MSYS2-Ordner für den PC-Compiler vor (s. [[#PC-Compiler finden]]), der Parameter
`-DbgmonRoot <Ordner>` den Ordner des debugMonitors (s. [[#debugMonitor finden]]), der
Parameter `-WlanStatus <enabled|disabled>` den WLAN-Schalter dieses Rechners (s.
[[#Lokale Einstellungen je Rechner]]).
`setup.ps1` führt nie `pio upgrade`, `pio pkg update` oder `pio system prune`
aus und installiert nichts in MSYS2. Schritte:

| Schritt | Inhalt |
|---|---|
| 1, 2 | Bazel-Pins lesen (`.bazelversion`, `tools/bazel-pins.yaml`; beide Versionen müssen übereinstimmen); portables Bazel nach `tools/bazel/bazel.exe` laden, SHA-256 gegen den Pin prüfen, ein vorhandenes `bazel.exe` per Hash und `--version` prüfen |
| 3 | PlatformIO-Home (`PLATFORMIO_CORE_DIR` oder `~/.platformio`) und `penv` prüfen (`python.exe`, `pio.exe`); Pins aus `tools/pio-pins.yaml` lesen; `pio --version` und Python-Version gegen die Pins |
| 4 | Pakete (Plattform, Toolchain, Framework, `tool-esptoolpy`) über die Version in `package.json` bzw. `platform.json` finden, nie über Ordnernamen; fehlende per `pio pkg install -g --skip-dependencies` nachinstallieren |
| 5 | Gegenproben: `gcc --version` (Version und Build), `esptool.py version`, Python-Version |
| 6 | PC-Compiler (MSYS2-GCC, `tools/ps/host-gcc.ps1`) suchen, prüfen und mit einem Testprogramm erproben, s. [[#PC-Compiler finden]]; ergibt `HOST_CC_DIR` und `HOST_CC_BIN`. Fehlt ein geeigneter Compiler, bricht `setup.ps1` mit einer Anleitung ab, bevor `.env.local.ps1` geschrieben wird |
| 7 | COM-Port erkennen (`tools/ps/esp-port.ps1`): genau eine angeschlossene CH340-Bridge (USB VID 1A86, PID 7523) mit `(COMn)` im Gerätenamen ergibt `ESP_PORT`; bei keinem oder mehreren Geräten kein `ESP_PORT` und ein Hinweis. Die Abfrage liest nur die Geräteliste von Windows und öffnet keinen Port; ein Fehler der Abfrage ist eine Warnung |
| 7b | debugMonitor suchen (optional, `tools/ps/dbgmon-env.ps1`), s. [[#debugMonitor finden]]; ergibt `DBGMON_ROOT`. Fehlt der Ordner, gibt es nur einen Hinweis, keinen Abbruch; der Schritt startet nichts und fragt nichts ab |
| 8 | `.env.local.ps1` schreiben, nur wenn sich der Inhalt ändert; enthält auch `APP_WLAN_STATUS` (Wert: `-WlanStatus`, sonst der vorhandene Eintrag der Datei, sonst `enabled`; ein ungültiger Eintrag wird gemeldet und durch `enabled` ersetzt) |
| 9 | SDK-Kopie `libs/pIO-IDF` (`tools/ps/idf-sdk.ps1`, `Sync-IdfSdk`): Teilmenge von `<Framework>/tools/sdk/esp32` gegen `VERSION.yaml` und `SHA256SUMS` prüfen und Fehlendes aus der (zuvor geprüften) Quelle ergänzen; mit `-Update` Teilmenge abgleichen und die Lockfiles neu schreiben |
| 10 | Bazel-Abhängigkeiten vendoren (`tools/ps/bazel-vendor.ps1`, `Sync-BazelVendor`), s. Abschnitt `vendor/` unten |
| 11 | uv und Analyse-Projekt (`tools/ps/uv-env.ps1`), s. [[#uv und Python für die Analyse-Skripte]] |

Hilfsfunktionen liegen in `tools/ps/`: `flat-yaml.ps1` (Mini-Parser für das
flache YAML der Pins), `pio-pkg.ps1` (Paketsuche), `tool-check.ps1`
(Versionsprüfungen, gemeinsam mit `start_env.ps1`), `esp-env.ps1`
(Aktivieren und Wiederherstellen), `idf-sdk.ps1`, `esp-port.ps1`,
`host-gcc.ps1` (Suche und Prüfung des PC-Compilers, auch von `esp-env.ps1`
genutzt), `bazel-vendor.ps1`, `uv-env.ps1` (uv-Pins, Umgebungsvariablen,
Versionsprüfung; auch von `esp-env.ps1` genutzt), `dbgmon-env.ps1` (Suche des
debugMonitors, Aufruf der CLI). Unabhängig von `setup.ps1` laufen
`vendor-arduino.ps1` (Arduino-Core kopieren und prüfen), `verify-image.ps1`
([[arch_build_firmware]]) und `dbgmon.ps1` ([[#debugMonitor finden]]).

`guided_build.ps1` (Repo-Wurzel) ist der interaktive Rahmen darüber: Es ruft `setup.ps1`
(als Kindprozess, mit `-Msys2Root`, `-DbgmonRoot`, `-WlanStatus`), prüft `start_env.ps1`
in einem Kindprozess, baut mit `bz build //...` und flasht über `bz run //src:flash`
(erst Trockenlauf, dann Rückfrage); danach wartet es auf die Firmware-Zeile `boot: ready`
([[arch_firmware|Boot-Reihenfolge der Firmware]]). Eine Umgebung dieses Repos, die `start_env.ps1` in
der Sitzung aktiviert hat (`ESP_ENV_ACTIVE` zeigt auf die Repo-Wurzel), überspringt Setup und
Umgebungsprüfung; zeigt `ESP_ENV_ACTIVE` auf ein anderes Repo, bricht es ab. Den
debugMonitor liest das Skript nur über REST (`GET /api/handshake`, `/api/lines`,
`/api/wait`), startet ihn nie und ruft weder die `dbgmon`-CLI noch den Wrapper auf. Es
schickt nichts an den Daemon, auch nicht zum Flashen: Den Flash-Weg (Daemon-Flash oder
eigenes esptool, [[arch_build_firmware#debugMonitor-Anbindung]]) wählt das Flash-Ziel. Aus dem
Handshake liest es nur, ob der Monitor selbst flashen kann (Schlüssel `flash`), und zeigt
das an; die bekannte Monitor-Version steht als `$DbgmonKnownVersion` im Skript. Ein
Board, das einem anderen Projekt gehört (`board: other`), bekommt kein Flash-Angebot; Exit 5
des Flash-Ziels (`device_owned`) wird erkannt und nicht wiederholt. Bedienung:
[[howto_setup#Geführte Einrichtung und erster Build]].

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
| `HOST_CC_DIR` | Umgebung des PC-Compilers im MSYS2-Ordner, z. B. `<MSYS2>\ucrt64` |
| `HOST_CC_BIN` | `HOST_CC_DIR\bin` mit `g++.exe`, `gcc.exe`, `ar.exe` und den DLLs des Compilers |
| `ESP_PORT` | optional: serieller Port des Boards |
| `DBGMON_ROOT` | optional: Ordner des debugMonitors |
| `APP_WLAN_STATUS` | `enabled` oder `disabled`: ob die Firmware WLAN einbaut ([[#Lokale Einstellungen je Rechner]]); kein Pfad, die Aktivierung prüft sie nicht (ungesetzt gilt `enabled`) |

Die `UV_*`-Variablen stehen nicht in dieser Datei; die Aktivierung setzt sie
selbst (s. [[#uv und Python für die Analyse-Skripte]]).

Alle Pflichtvariablen (alle Pfade außer `ESP_PORT` und `DBGMON_ROOT`) müssen auf existierende Pfade
zeigen, sonst bricht die Aktivierung ab; ohne PC-Compiler gibt es also keine
aktivierte Umgebung und keinen Build. `ESP_ENV_ACTIVE` markiert eine
aktivierte Umgebung (Wert = Repo-Wurzel).

**Aktivieren** (`tools/ps/esp-env.ps1`, `Enable-EspEnvironment`): lädt die
Datei, prüft die Pins billig (Manifest-Versionen der Pakete, `gcc --version`,
`python --version`, `bazel --version` gegen `.bazelversion`; keine Hashes),
prüft den PC-Compiler (`HOST_CC_BIN` liegt in `HOST_CC_DIR`; `g++.exe`,
`gcc.exe`, `ar.exe` vorhanden; `g++ -dumpmachine` und Mindestversion gegen
`tools/host-pins.yaml`; kein Testprogramm) und stellt den PATH um. Schlägt
etwas fehl, bleiben PATH und Variablen im Zustand der aufrufenden Sitzung und
die Umgebung wird nicht aktiviert. Die Startzeile von `start_env.ps1` nennt die
Version des PC-Compilers und, wenn uv eingerichtet ist, die von uv.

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
`tar`), in der Sitzung auf die Windows-Programme zeigen. `tools\uv` kommt ebenfalls nach vorn (vor ein
etwa vorhandenes globales uv), sofern `tools\uv\uv.exe` existiert. `HOST_CC_BIN` hängt die
Aktivierung **hinten** an (steht der Ordner schon im PATH, bleibt er dort): `g++`
und `gcc` des PC-Compilers sind aufrufbar, verdecken aber weder Windows-Programme
noch die Xtensa-Toolchain. `deactivate-esp` stellt den PATH vollständig wieder
her. `tools\bazel` steht nicht im PATH, damit kein direktes `bazel` an `bz`
vorbei in den Standard-Output-Root schreibt. Bazel erbt den PATH der
aufrufenden Sitzung unverändert (auch MSYS2); der PC-Compiler braucht den
Eintrag nicht, seine Toolchain setzt den PATH ihrer Aktionen selbst
([[arch_build_host]]).

## PC-Compiler finden

`tools/ps/host-gcc.ps1` sucht den MSYS2-GCC (`Find-HostGcc`). Ein MSYS2-Ordner
(z. B. `C:\msys64`) enthält mehrere Umgebungen; je Ordner gilt die erste
geeignete in der Reihenfolge `ucrt64`, dann `mingw64`. Quellen, in dieser
Reihenfolge:

1. Parameter `-Msys2Root` von `setup.ps1`, sonst die Umgebungsvariable
   `MSYS2_ROOT`; angegeben werden darf der MSYS2-Ordner oder direkt die
   Umgebung (`...\ucrt64`). Eine ausdrückliche Angabe wird nicht durch
   Weitersuchen ersetzt: Passt der Ordner nicht, bricht `setup.ps1` ab.
2. die Deinstallations-Einträge der Registry (HKCU, HKLM, HKLM\WOW6432Node) mit
   dem Anzeigenamen „MSYS2" (`InstallLocation`),
3. `g++.exe`/`gcc.exe` im PATH, sofern sie in einem `ucrt64\bin` oder
   `mingw64\bin` liegen,
4. `<Laufwerk>:\msys64` auf allen bereiten lokalen Laufwerken (feste und
   Wechseldatenträger; Netz- und CD-Laufwerke werden übersprungen, sie können
   beim Zugriff lange hängen).

**Prüfung** (`Assert-HostGcc`, auch beim Aktivieren): `g++.exe`, `gcc.exe`,
`ar.exe` vorhanden, `g++ -dumpmachine` ist `x86_64-w64-mingw32`, die
Hauptversion von `g++ --version` erreicht `gcc_min_major` aus
`tools/host-pins.yaml`. Nur `setup.ps1` baut zusätzlich ein Testprogramm
(`Test-HostGccCompile`): statisch gelinkt, in einem eigenen Temp-Ordner, und
führt es mit einem PATH aus, der nur `System32` enthält; es beweist, dass die
Programme ohne MSYS2 im PATH laufen. Die Fehlermeldungen schließen mit der
Anleitung, MSYS2 zu installieren (`pacman -S mingw-w64-ucrt-x86_64-gcc` in der
Shell „MSYS2 UCRT64"), `-Msys2Root` bzw. `MSYS2_ROOT` zu setzen oder einen zu
alten Compiler mit `pacman -Syu` zu aktualisieren.

## debugMonitor finden

Der debugMonitor ist ein eigenes Projekt (Standardort neben diesem Repo,
`..\debugMonitor`) mit eigener Python-Umgebung und optional: Build und Flash
laufen ohne ihn. `tools/ps/dbgmon-env.ps1` findet seinen Ordner (`Find-DbgmonRoot`
für `setup.ps1`); ein Ordner gilt, wenn `<Ordner>\.venv\Scripts\dbgmon.exe`
existiert oder er ein uv-Projekt mit `src\dbgmon` ist. Quellen von `setup.ps1`
(Schritt 7b), in dieser Reihenfolge:

1. Parameter `-DbgmonRoot`,
2. Umgebungsvariable `DBGMON_ROOT`,
3. der Ordner `debugMonitor` neben dem Repo.

Ein unbrauchbarer Kandidat wird übersprungen und als Hinweis gemeldet; der
Treffer landet als `DBGMON_ROOT` in `.env.local.ps1`. Ohne Treffer setzt
`setup.ps1` die Variable nicht.

**`tools/ps/dbgmon.ps1`** ruft die CLI `dbgmon` auf (PowerShell 7 und 5.1; alle
Argumente gehen unverändert durch, der Exit-Code ist der von `dbgmon`; das
Arbeitsverzeichnis bleibt das des Aufrufers, damit `dbgmon` die `.dbgmon.json`
findet). Den Ordner des debugMonitors bestimmt es in der Reihenfolge
`DBGMON_ROOT`, `docs.root` aus `GET /api/handshake` des laufenden Daemons, Ordner
neben dem Repo; `--which` zeigt Ort und Quelle, ohne `dbgmon` zu starten; ohne
Treffer endet es mit Exit 127. Es startet `<debugMonitor>\.venv\Scripts\dbgmon.exe`
direkt (Rückfall: `uv run --project <debugMonitor> dbgmon`) und entfernt für den
Aufruf alle `UV_*`-Variablen: Die aktivierte Umgebung setzt sie für das
Analyse-Python ([[#uv und Python für die Analyse-Skripte]]), und uv könnte damit
die venv des debugMonitors neu bauen.

## uv und Python für die Analyse-Skripte

`helper/analysis/` ist ein uv-Projekt (`pyproject.toml`, `.python-version`,
`uv.lock` eingecheckt; Skripte nur mit der Standardbibliothek). Das Werkzeug
kommt wie Bazel portabel und gepinnt ins Repo, nichts wird global installiert;
Python ist das von uv verwaltete CPython, nie ein System-Python. Alles liegt
unter `tools/uv/` (git-ignoriert): `uv.exe`, das Python (`python/`), der Cache
(`cache/`) und uv-Tools (`tools/`); die virtuelle Umgebung liegt in
`helper/analysis/.venv/` (ebenfalls ignoriert).

**`setup.ps1` Schritt 11** (`Install-Uv`, `Sync-UvProject`):

1. `tools/uv-pins.yaml` lesen (`uv_version`, `uv_sha256`, `uv_url_template`,
   `python_version`); die Python-Version muss exakt mit Patch angegeben sein
   und zu `helper/analysis/.python-version` passen.
2. `uv.exe` aus der Windows-ZIP des Releases nach `tools/uv/` laden, SHA-256 der
   ZIP gegen den Pin prüfen, `uv --version` gegen den Pin; eine vorhandene
   `uv.exe` mit falscher Version wird verworfen und neu geladen.
3. Python mit `uv python install <Version> --no-bin --no-registry`
   projektlokal installieren (keine Verknüpfung im Benutzerprofil, kein
   Registry-Eintrag).
4. `uv sync` für `helper/analysis`; ohne `-Update` mit `--locked`, passt
   `uv.lock` nicht zu `pyproject.toml`, bricht der Schritt mit Hinweis auf
   `-Update` ab.
5. Gegenprobe: Python-Version im Projekt-venv.

Netz braucht nur der erste Lauf.

**Umgebungsvariablen** (`Get-UvEnvVars`, gesetzt von `Enable-EspEnvironment`,
nicht von `.env.local.ps1`; `setup.ps1` setzt sie für seinen eigenen Lauf
gleich): `UV_PYTHON_INSTALL_DIR`, `UV_CACHE_DIR` und `UV_TOOL_DIR` zeigen unter
`tools/uv/`; `UV_PYTHON_PREFERENCE=only-managed` schließt System-Python aus,
`UV_PYTHON_INSTALL_BIN=0` und `UV_PYTHON_INSTALL_REGISTRY=0` verhindern
Einträge außerhalb des Repos, `UV_NO_CONFIG=1` ignoriert eine `uv.toml` des
Benutzers. Die Aktivierung prüft `uv --version` gegen den Pin (Abweichung
verhindert die Aktivierung) und stellt `tools\uv` in den PATH. Fehlt
`tools\uv\uv.exe`, bleibt die Umgebung ohne uv nutzbar; `start_env.ps1` meldet
das mit einem gelben Hinweis, und `setup.ps1` stellt uv her.

Aufruf der Skripte: [[howto_pflege_sim#Analyse-Skripte benutzen]].

## Pins und Lockfiles

Pin-Dateien sind flaches YAML (`key: "value"`, `#`-Kommentare, keine
Verschachtelung), gelesen von `flat-yaml.ps1` und von den Repo-Regeln mit
eigenem Parser.

| Datei | Inhalt |
|---|---|
| `tools/pio-pins.yaml` | PlatformIO-Pakete (`platform`, `toolchain`, `framework`, `esptoolpy` als `<owner>/<name>@<version>`) und Gegenproben (`gcc_version`, `gcc_build`, `esptool_version`, `python_version`, `pio_core_version`) |
| `tools/bazel-pins.yaml` | `bazel_version`, `bazel_sha256`, `bazel_url_template` |
| `tools/host-pins.yaml` | PC-Compiler: `gcc_min_major` (Mindest-Hauptversion von GCC) und `gcc_machine` (`x86_64-w64-mingw32`); die MSYS2-Version selbst ist nicht gepinnt |
| `tools/uv-pins.yaml` | `uv_version`, `uv_sha256` (der Windows-ZIP), `uv_url_template`, `python_version` (exakt mit Patch) |
| `helper/analysis/uv.lock` | aufgelöster Stand des Analyse-Projekts (Python-Version, Pakete) |
| `.bazelversion` | Bazel-Version, muss zu `bazel_version` passen |
| `libs/pIO-IDF/VERSION.yaml` | Herkunft der SDK-Kopie (Framework-Pin, Arduino-Core-Version, ESP-IDF-Version, Teilmenge) |
| `libs/pIO-IDF/SHA256SUMS` | Hashes aller kopierten SDK-Dateien (`sha256sum`-Format) |
| `libs/arduino_esp32/SHA256SUMS`, `VENDOR.md` | Hashes und Herkunft der Core-Kopie |
| `MODULE.bazel.lock` | aufgelöster Stand der Bazel-Module |

Für Werkzeugordner (Compiler, `esptool`) gibt es keine Hashes; sie sind über die
Version in `package.json` und die Ausgabe von `gcc --version`, `esptool version`
und `python --version` abgesichert. Die Repo-Regeln `@xtensa_gcc` und
`@esp_tools` prüfen dasselbe ([[arch_build_toolchain]]). Der PC-Compiler hat
keinen Versions-Pin, weil `pacman` den GCC von MSYS2 selbst aktualisiert; die
Regel `@host_gcc` prüft nur Maschine und Mindestversion ([[arch_build_host]]).

## Lokale Einstellungen je Rechner

Manche Einstellungen gelten je Rechner und stehen deshalb nicht im Quelltext. Ihr Weg
zum Compiler: `.env.local.ps1` (git-ignoriert, von `setup.ps1` geschrieben) setzt eine
Umgebungsvariable, die Repo-Regel **`local_config`** (`tools/config/local_config.bzl`,
`MODULE.bazel` bindet sie per `use_repo_rule`) liest sie und erzeugt ein Repo
`@local_config`. Es gibt eine Einstellung, `APP_WLAN_STATUS` (WLAN der Firmware,
[[arch_wlan#Einstellung WLAN ein oder aus]]):

| Wert | Wirkung |
|---|---|
| `enabled`, `1` | WLAN ist im Image: Define `APP_WLAN_STATUS=1` |
| `disabled`, `0` | WLAN wird nie eingebaut oder initialisiert: Define `APP_WLAN_STATUS=0` |
| nicht gesetzt oder leer | `enabled` (die einzige Stelle des Vorgabewerts in der Regel) |
| alles andere | der Build bricht mit einer Meldung ab, die die erlaubten Werte und den Ort der Einstellung nennt |

Groß- und Kleinschreibung gelten gleich, Blanks am Rand entfallen. Das erzeugte Repo
`@local_config` bietet das Ziel `//:config` (`cc_library` mit den `defines`) und `defs.bzl`
(`WLAN_STATUS`, `WLAN_DEFINES`). Jedes Ziel, dessen Quellen die Einstellung lesen
(`//src:app`, `//src/hal:hal`), hängt an `@local_config//:config`; fehlt die Abhängigkeit,
bricht `h/app_config.h` mit `#error` ab.

Die Regel ist `local = True`: Sie liest nur die Umgebung des Rechners, das Repo wird nie
vendort (`bazel vendor` überspringt lokale Repo-Regeln) und immer aus der aktuellen
Umgebung erzeugt. Sie liest die Variable über `repository_ctx.getenv`; ändert sich der
Wert, läuft die Regel neu und baut, was daran hängt, von selbst neu. Eine neue
Shell-Sitzung (`. .\start_env.ps1`) übernimmt den Wert der Datei.

## Bazel-Konfiguration

`.bazelrc` (alle Einstellungen `common`, soweit nicht anders genannt):

- `--repo_contents_cache=` (leer): Der Cache läge sonst im Output-Root und damit
  im Haupt-Repo, was Bazel 9 mit einem Fehler quittiert.
- `--vendor_dir=vendor`: Fremd-Repos und Registry-Dateien liegen in `vendor/`.
- `--lockfile_mode=error`: Passt `MODULE.bazel.lock` nicht zu `MODULE.bazel`,
  bricht Bazel ab, statt die Lockdatei umzuschreiben. Aktualisiert wird nur mit
  `setup.ps1 -Update`.
- `--repo_env=BAZEL_DO_NOT_DETECT_CPP_TOOLCHAIN=1`: keine Host-C++-Erkennung;
  der PC-Compiler kommt nur über die eigene Toolchain `@host_gcc`.
- `build --config=esp32` als Standard; `--config=esp32` setzt
  `--platforms=//platforms:esp32`, `--config=x86` setzt
  `--platforms=//platforms:x86` (Bazel meldet dabei das doppelt gesetzte
  `--platforms`, die spätere Angabe gilt).

`.bazelignore` enthält `_build`, damit Bazel den Output-Root nicht als Paket
liest. `BUILD.bazel` an der Wurzel exportiert nur `tools/pio-pins.yaml`, damit
das Label `//:tools/pio-pins.yaml` auflöst. `MODULE.bazel` bindet `platforms` und
`rules_cc` in festen Versionen ein, die Repo-Regeln `esp_toolchain`, `esp_tools`,
`host_toolchain`, `dbgmon_project` (Projekt-`id` für den Boot-Marker,
[[arch_build_libs#Logging-Libs]]) und `local_config` (Einstellungen je Rechner,
[[#Lokale Einstellungen je Rechner]]) per `use_repo_rule` und registriert die Toolchains
`//tools/toolchain:xtensa_esp32` und `//tools/toolchain:host_x86_64_windows`.

## `vendor/`

`vendor/` enthält die Bazel-Abhängigkeiten aus dem Bazel Central Registry
(Regelsätze und Registry-Dateien), erzeugt von `bz vendor //...`. Der Ordner ist
git-ignoriert; eingecheckt ist nur `vendor/VENDOR.bazel`. Diese Datei hält mit
`ignore(...)` die rechnerabhängigen Repos draußen (`@xtensa_gcc`, `@esp_tools`,
`@host_gcc` und das von `rules_kotlin` erzeugte Repo
`com_github_jetbrains_kotlin`); ohne sie
würde `bz vendor` die PlatformIO-Repos ins Repo kopieren. `vendor/bazel-external`
ist eine von Bazel angelegte Junction in den Output-Root.

`Sync-BazelVendor` (Schritt 10) bricht ohne `vendor/VENDOR.bazel` sofort ab, sonst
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
