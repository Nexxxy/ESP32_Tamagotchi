---
type: research
topic: build
status: aktuell
---

# Research: Flashen, Gerätetest und netzfreier Betrieb

Befunde aus dem Betrieb des Bazel-Builds (T9 bis T11 in [[plan_build]]): das
Flash- und Monitor-Ziel, die Port-Erkennung in `setup.ps1`, der Test am Gerät,
`bazel vendor` und der Build ohne Netz. Fortsetzung von [[research_build_firmware]]
(9.15-9.20), [[research_build_umgebung]] (9.9-9.11), [[research_build_core]]
(9.12-9.14), [[research_build_sdk]] (9.8) und [[research_build]] (9.1-9.7).
Vergangenheit, mit Datum. Den Ist-Stand beschreibt [[arch_build]], die Bedienung
[[howto_build_flash]] und [[howto_setup]].

## 9.21 Flash- und Monitor-Ziel (2026-11-12)

**Frage:** Lassen sich Flashen und serieller Monitor ohne Bash als
`bazel run`-Ziele bauen, mit derselben esptool-Kommandozeile wie bei PlatformIO,
und wie finden die erzeugten Skripte unter `bazel run` ihre Dateien? ^9-21

**Messung:** Dry-Run der Regel (Port `COM9`, kein Gerät) gegen die Upload-Zeile in
`platforms/espressif32/builder/main.py` (`UPLOADCMD`, `UPLOADERFLAGS`) und
`platformio-build.py` (`FLASH_EXTRA_IMAGES`); eine Sonde unter `bazel run`
(Arbeitsordner, Umgebungsvariablen, `__file__`); Port-Auflösung in einer Matrix
aus Eingaben unter pwsh 7 und Windows PowerShell 5.1; Python-Audit-Hook im
Dry-Run (Prozessstarts, geöffnete Ports); die `.cmd` mit LF-Zeilenende direkt in
`cmd.exe` und mit `cmd /c`; `bz build //...` warm vor und nach einer
`ESP_PORT`-Änderung.

**Befund:**

- **Aufbau:** Die Regeln `esp32_flash` und `esp32_monitor` (`tools/esp/flash.bzl`)
  schreiben je Ziel `<name>.cmd` (Starter, eine Zeile `@"<python>" "%~dp0<name>.py"
  %*`) und `<name>.py` (aus `tools/esp/flash_monitor.py.tpl`: argparse, nur
  Standardbibliothek, deutsche ASCII-Meldungen). Beim Bauen wird nichts
  ausgeführt. Ziele `//src:flash` und `//src:monitor`, beide ESP32-only. Eine
  `.cmd` mit nur LF-Zeilenenden lief (Argumente und Exit-Code kamen durch).
- **Umgebung unter `bazel run` (gemessen):** `__file__` ist der echte Pfad im
  Output-Baum; der Arbeitsordner ist `flash.cmd.runfiles` mit nur `MANIFEST` und
  `_main`; es gibt keine `RUNFILES_*`-Variablen; gesetzt sind `BUILD_EXECROOT`,
  `BUILD_WORKING_DIRECTORY` und `BUILD_WORKSPACE_DIRECTORY`; die Client-Umgebung
  (`ESP_*`) kommt an.
- **Pfadauflösung:** Das Skript bestimmt den Execroot aus seinem echten Ort
  (`realpath`), so viele Ebenen hoch, wie `script_path` Teile hat; eine Gegenprobe
  prüft, dass `<execroot>/<script_path>` wieder das Skript ist. Dateien aus
  `external/...` liegen zuerst unter `<output_base>\external`, ersatzweise unter
  `<execroot>\external`. Runfiles werden nicht benutzt; Images und esptool stehen
  trotzdem in den Runfiles, damit `bz run` sie vorher baut.
- **Kommandozeile gegen PlatformIO:** Der Dry-Run ergab `python.exe ...\esptool.py
  --chip esp32 --port COM9 --baud 460800 --before default_reset --after hard_reset
  write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB 0x1000
  bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin 0x10000 firmware.bin`.
  PlatformIO setzt `UPLOADCMD` aus `UPLOADERFLAGS` (`--chip`, `--port`, `--baud`
  aus `upload.speed` 460800 des Boards, `--before default_reset`, `--after
  hard_reset`, `write_flash -z` mit Flash-Parametern) und den Paaren aus
  `FLASH_EXTRA_IMAGES` (0x1000 Bootloader, 0x8000 `partitions.bin`, 0xe000
  `boot_app0.bin`), dahinter `ESP32_APP_OFFSET` und `firmware.bin`. Argumente,
  Reihenfolge, Offsets und Dateinamen sind gleich. Abweichungen nur bei den Pfaden
  (esptool-Kopie in `@esp_tools`, `boot_app0.bin` aus `bazel-out`), dem Quoting des
  Ports bei PlatformIO (Shell-Quoting) und der fehlenden Port-Autoerkennung zur
  Laufzeit. Chip, Flash-Parameter, Offsets und Dateien kommen aus `EspImageInfo`.
- **Port-Auflösung (Dry-Run, pwsh 7 und PS 5.1):** `--port COM9` ergab COM9; nur
  `ESP_PORT=COM7` ergab COM7; beides: `--port` gewinnt; nichts: Exit 2 mit dem
  Hinweis „Es wird kein Port geraten". `--baud 921600` überschrieb den Standard.
  Exit 2 bei `--port COM`, `--port ''`, `ESP_PORT=foo`, `--baud 0`, `--baud abc`,
  `--port` ohne Wert, der Abkürzung `--po` und einem Positionsargument;
  `--port=com5` ergab COM5. Unbekannte Argumente (z. B. `--verify`) sind Fehler
  mit Hilfetext; `\\.\COMn` wird abgelehnt. Exit-Codes: 2 Bedienfehler, 1 fehlende
  Datei oder Umgebung, sonst der Exit-Code von esptool bzw. miniterm.
- **Dry-Run:** Der Python-Audit-Hook zeigte keinen Prozessstart und keine
  Port-Öffnung. pyserial 3.5 liegt im penv (`import serial, serial.tools.miniterm`
  geht ohne Port).
- **Hinweise:** `bz build //...` blieb warm bei 0,2 s, eine geänderte `ESP_PORT`
  löste keinen Neubau aus (53 Action-Cache-Treffer). In einer nicht aktivierten
  Shell überschreibt `bz` ein von Hand gesetztes `ESP_PORT` mit dem Wert aus
  `.env.local.ps1`; in der aktivierten Sitzung gilt der Hand-Wert; der Weg
  dazwischen ist `--port`. Nicht geprüft: ob Strg+C während Flash oder Monitor die
  cmd-Rückfrage „Batchvorgang abbrechen (J/N)?" auslöst; ein Python-Pfad mit
  Umlaut scheitert in der `.cmd` an der Konsolen-Codepage (nicht abgefangen, nicht
  getestet).

**Konsequenz:** Das Flash-Ziel ruft esptool wie PlatformIO auf, ohne Bash und
ohne Wissen über die Runfiles-Struktur. Der Port kommt aus `--port` oder
`ESP_PORT`, nie aus Raten (E40). Entscheidungen E40 bis E42 im Log
[[decisions]]; das Gerät wurde in [[#^9-23]] angesprochen.

## 9.22 Port-Erkennung in `setup.ps1` (2026-11-12)

**Frage:** Wie lässt sich der COM-Port des Boards bei der Einrichtung erkennen,
ohne einen Port zu öffnen und ohne fremde Geräte zu treffen? ^9-22

**Messung:** `Find-EspSerialPort` (`tools/ps/esp-port.ps1`) mit künstlichen
Geräte-Listen unter pwsh 7 und Windows PowerShell 5.1; die echte Abfrage am
Rechner (Dauer); `setup.ps1` mit und ohne erkanntem Gerät; `deactivate-esp` nach
dem Laden einer `.env.local.ps1` mit `ESP_PORT`.

**Befund:**

- Die Abfrage nutzt `Win32_PnPEntity`. Kandidat ist ein Gerät mit `DeviceID`
  `USB\VID_1A86&PID_7523*` (CH340); der Port kommt aus `(COMn)` im Namen. Die
  Abfrage dauert ca. 0,3 s und öffnet keinen Port.
- `ESP_PORT` wird nur bei genau einem Gerät in `.env.local.ps1` geschrieben
  (optionale Variable). Bei keinem oder mehreren Geräten fehlt `ESP_PORT`;
  `setup.ps1` gibt einen Hinweis aus, bei mehreren mit Kandidatenliste und einem
  `--port`-Beispiel.
- Fremdgeräte und andere VID/PID (CP210x, CH9102) zählen nicht. Ein CH340 ohne
  `(COMn)` im Namen zählt nicht und wird als Hinweis gemeldet; ein CH340 mit
  Port plus eines ohne ergibt `ESP_PORT`.
- Ein Fehler der CIM-Abfrage ist eine Warnung, `setup.ps1` läuft weiter. Die
  Funktionstests mit künstlichen Listen liefen ohne Abweichung (beide Shells).
- `deactivate-esp` räumt `ESP_PORT` wie die übrigen `ESP_*`-Variablen weg:
  `Get-EspManagedVarNames` übernimmt die Namen aus den Zuweisungen der Datei.
- Schritt 6 ist der neue Schritt; `.env.local.ps1` ist Schritt 7, das SDK 8, `vendor/` 9.

**Konsequenz:** Der Normalfall (ein Board) braucht keine Angabe; bei jeder
Mehrdeutigkeit entscheidet der Nutzer mit `--port` (E40). Die Erkennung liest nur
die Geräteliste, der Zugriff auf den Port bleibt dem Flash- und Monitor-Ziel.

## 9.23 Gerätetest: Flashen und serielle Ausgabe (2026-11-12)

**Frage:** Bootet das mit Bazel gebaute Image auf dem Board und gibt es die
erwartete serielle Ausgabe (T9-Abnahme)? ^9-23

**Messung:** Der Nutzer gab das Flashen im Einzelfall ausdrücklich frei; ein Agent
führte es aus. `bz build //src:image` und `tools/ps/verify-image.ps1` (alle vier
Images wie die Referenz); Dry-Run (zeigte COM3 aus `ESP_PORT`); `bz run
//src:flash` mit 460800 Baud, `--before default_reset --after hard_reset`; danach
12 s serielle Ausgabe bei 115200 Baud, nur gelesen (pyserial aus dem
PlatformIO-Python).

**Befund:**

- esptool v4.5.1 verband sich mit einem ESP32-D0WD-V3 (Revision v3.1), lud den
  Stub und wechselte auf 460800 Baud. Geschrieben wurden 0x1000 (17536 Byte,
  komprimiert 12202), 0x8000 (3072, 146), 0xe000 (8192, 47) und 0x10000 (267552,
  148504), jeweils mit „Hash of data verified"; die Schreibzeiten betrugen 0,6 s,
  0,1 s, 0,1 s und 3,5 s. Danach „Hard resetting via RTS pin".
- Die serielle Ausgabe begann mit dem ROM-Boot-Kopf (`rst:0x1 (POWERON_RESET)`,
  `boot:0x13 (SPI_FAST_FLASH_BOOT)`, `mode:DIO`, `clock div:2`, `load:...`, `entry
  0x400805e4`), danach folgte genau eine Zeile pro Sekunde `Hello ESP32 NodeMCU
  #0` bis `#12`.

**Konsequenz:** Die T9-Abnahme ist erfüllt: Das Image bootet, der Zähler läuft im
Sekundentakt. Die Regel, dass Agenten Geräte nicht ansprechen, bleibt; dieser
Lauf war eine ausdrücklich freigegebene Ausnahme (E48, Log [[decisions]]).

## 9.24 `bazel vendor`: Inhalt und Reproduzierbarkeit (2026-11-12)

**Frage:** Was legt `bazel vendor` ab, was bleibt draußen, und ist `vendor/`
reproduzierbar, auch unabhängig von Cache und Pfad? ^9-24

**Messung:** `bz vendor //...` mit `vendor/VENDOR.bazel`; SHA-256 aller Dateien
nach zwei Läufen, nach einer Kopie des Repos in einem anderen Pfad (frischer
Output-Root, leerer Repository-Cache) und nach `bz clean --expunge`; Größe, Zahl
und Pfadlängen der Dateien; Zeilenenden; Suche nach Rechnernamen und -pfaden
(Benutzername, `.platformio`, Repo- und Laufwerkspfad, Name des Output-Roots).

**Befund:**

- **Inhalt:** Den Großteil machen `protobuf+` und `rules_kotlin+` aus. Der Code
  braucht sie nicht, aber Bazel muss die Pakete aller registrierten Toolchains
  laden, sobald es eine Toolchain auflöst, und diese Module registrieren welche.
  Dazu kommen `rules_python+`, `rules_cc+`, `rules_swift+`, `apple_support+`,
  `rules_java+`, `_registries`, `rules_license+`, `bazel_skylib+`,
  `package_metadata+`, `rules_shell+`, `bazel_features+` und `platforms`. Größe ca.
  80 MB in ca. 6800 Dateien; längster Pfad 191 Zeichen (bis 259 bleiben bei einem
  Repo-Pfad von höchstens ca. 100 Zeichen).
- **Zeilenenden:** Fast alles LF, genau eine Datei CRLF
  (`rules_swift+/tools/mkdir_and_run/mkdir_and_run.cmd`), einige binär (Jars,
  PNGs). Das ist der Grund für `/vendor/** -text` in `.gitattributes`.
- **Rechnerbezug:** Die Suche nach Rechnernamen und -pfaden ergab 0 Treffer in
  `vendor/` (Treffer nur in generischem Upstream-Code).
- **Bewusst nicht vendort:** die drei `ignore`-Repos in `vendor/VENDOR.bazel`.
  `@@+esp_toolchain+xtensa_gcc` und `@@+esp_tools+esp_tools` sind maschinenabhängig
  (Junctions auf PlatformIO, absolute Pfade); bei
  `com_github_jetbrains_kotlin` enthielt die Marker-Datei den Output-Root dieses
  Rechners. Automatisch übersprungen werden Repos mit `local = True` oder
  `configure = True` (`local_config_cc_toolchains`, `cc_compatibility_proxy`,
  `compatibility_proxy`, `local_jdk`, `remote*jdk*_toolchain_config_repo`,
  `local_config_winsdk`, `host_platform`, `bazel_features_globals`/`_version`,
  `rules_python_internal`, `local_config_shell`, `local_config_apple_cc_toolchains`,
  `build_bazel_rules_swift_local_config`); `bazel_tools` ist eingebaut. Ohne die
  `ignore`-Zeilen kopierte `bz vendor` die PlatformIO-Repos ins Repo.
- **Paket-Scan:** Bazel ignoriert `vendor/` beim Paket-Scan selbst (`//vendor/...`
  ist „filtered out by ignored directory 'vendor'", `bz query //...` listet nur
  eigene Ziele); `.bazelignore` blieb unverändert. `vendor/bazel-external` ist eine
  von Bazel angelegte Junction in den Output-Root und entsteht bei jedem Bazel-Befehl neu.
- **Reproduzierbarkeit:** Zwei Läufe von `bz vendor` ergaben identische
  SHA-256-Listen. Ebenso gleich blieben die Hashes bei einer Kopie des Repos in
  einem anderen Pfad mit frischem Output-Root und leerem Repository-Cache; die
  Lockdatei blieb dabei unverändert. Nach `bz clean --expunge` blieb `vendor/`
  unverändert (Bazel folgt Junctions beim Löschen nicht).

**Konsequenz:** `vendor/` ist reproduzierbar und pfadunabhängig, aber ca. 80 MB
groß und für niemanden zu prüfen; der Nutzer entschied, es nicht einzuchecken
(E45, `.gitattributes`: E46). Eingecheckt sind `vendor/VENDOR.bazel` und
`MODULE.bazel.lock`.

## 9.25 Netzfreier Build und Gegenprobe (2026-11-12)

**Frage:** Baut das Repo mit `vendor/` ohne jeden Netzzugriff, und was passiert
ohne `vendor/`? ^9-25

**Messung:** Eine Kopie des Repos (nur eingecheckte Inhalte plus `vendor/`; `bazel.exe`
aus dem Original; PlatformIO aus `~/.platformio`) unter drei Netzsperren: (a)
ungültiger Proxy (`HTTP(S)_PROXY=http://127.0.0.1:9`, `NO_PROXY` leer), (b)
`--repository_disable_download` mit leerem `--repository_cache`, (c)
`--downloader_config` mit `block *` (sperrt alle URLs einschließlich der Registry;
`--registry=file:///...` taugt nicht, weil Registry-Dateien in `_registries` und
Lockdatei an die URL gebunden sind). Danach `setup.ps1`, `bz build //src:image`,
`verify-image.ps1 -Strict` und Logsuche. Gegenprobe ohne `vendor/`. Die Kopie lag
unter `D:\tmp\t10r`, nicht im langen Scratchpad-Pfad: Dort scheiterte gcc an der
259-Zeichen-Grenze (`machine/_default_types.h: No such file`); ein
`subst`-Laufwerk half nicht, weil Bazel den echten Pfad auflöst.

**Befund:**

- **Mit `vendor/`:** `setup.ps1` Exit 0 (neue `.env.local.ps1`, Schritt 9
  „unveraendert"), `bz build //src:image` Exit 0, `verify-image.ps1 -Strict` grün,
  gleiche Hashes. Der leere Cache blieb leer. Im Setup-, Build- und java-Log
  gab es 0 Treffer zu Download, `bcr.bazel.build`, http, `127.0.0.1`, `Fetching`
  und `proxy`. Unter derselben Sperre liefen auch `bz info`, `bz query //...`,
  `bz build //...`, `bz build --config=x86 //libs:all` und `bz run //src:flash '--'
  --dry-run` mit Exit 0.
- **No-Op ohne Netz:** Bazel prüft jedes Repo über seine Marker-Datei
  (`vendor/@<repo>.marker`) gegen die Definition aus `MODULE.bazel.lock`; ist
  alles aktuell, lädt es nichts und ändert keine Datei. Das war unter der
  Netzsperre belegt.
- **Gegenprobe ohne `vendor/` (Exit 32):** „Error computing the main repository
  mapping: Error accessing registry https://bcr.bazel.build/: Failed to fetch
  registry file .../platforms/1.1.0/MODULE.bazel: Configured URL rewriter blocked
  all URLs"; nur mit Proxy-Sperre „... Connection refused: getsockopt". Bazel legt
  ein fehlendes `vendor/` leer an.
- **Zeiten:** Normaler Lauf von Schritt 9 3-5 s. Der erste Lauf mit Netz und
  Virenscanner dauerte bis zu mehreren Minuten (452 s gemessen, vermutlich
  Virenscanner).
- **`setup.ps1` Schritt 9:** Ohne `vendor/VENDOR.bazel` Abbruch sofort („vendor\VENDOR.bazel
  fehlt ... aus git wiederherstellen"), sonst würde `bz vendor` die
  PlatformIO-Repos ins Repo kopieren. Sonst `bz vendor //...` in einem
  Kindprozess; normal mit `--lockfile_mode=error`, mit `-Update` mit
  `--lockfile_mode=update`. Vorher und nachher vergleicht das Skript den Stand
  von `vendor/` (Pfad, Größe, Zeitstempel; Junctions nicht betreten) und den
  SHA-256 von `MODULE.bazel.lock` und meldet „vendor/ unveraendert" bzw.
  „aktualisiert: N neu, M geaendert, K entfernt" und „MODULE.bazel.lock GEAENDERT
  (einchecken)".

**Konsequenz:** Der Build braucht nach der Einrichtung kein Netz. Ein frischer
Klon braucht einmal Netz für `vendor/` (Schritt 9). Entscheidungen E45 und E47 im
Log [[decisions]].

## 9.26 Update-Weg für Bazel-Abhängigkeiten und Nebenbefunde (2026-11-12)

**Frage:** Wie wird eine Änderung an `MODULE.bazel` übernommen, was meldet
`--lockfile_mode=error` bei einem Fehler, und was fiel sonst auf? ^9-26

**Messung:** In einer Repo-Kopie `MODULE.bazel` geändert (`rules_cc` 0.2.16;
`single_version_override` für `bazel_skylib` 1.8.1): Build ohne Netz, `setup.ps1`
normal, `setup.ps1 -Update` mit Netz, danach Build ohne Netz; Rückweg mit
`-Update`; `bz mod graph`/`bz mod deps` ohne Netz; Bazel-Server nach einem
Netzwechsel; `%TEMP%` nach einem abgebrochenen Build.

**Befund:**

- **Änderung ohne `-Update`:** Der normale Build ohne Netz bricht ab („Failed to fetch
  registry file ... Download blockiert"). `setup.ps1` normal bricht mit Exit 48 ab
  („Missing checksum for registry file ... not permitted with
  --lockfile_mode=error"); das Skript übersetzt das in den Hinweis auf `-Update`.
- **Mit `-Update` und Netz:** Bei `rules_cc` 0.2.16 blieb Bazel wegen MVS bei 0.2.17
  (Warnung „root module requires ... 0.2.16, but got 0.2.17"); es kam eine neue
  Registry-Datei dazu und die Lockdatei änderte sich. Bei `bazel_skylib` 1.8.1
  meldete das Skript „1 neu, 7 geaendert", die Lockdatei änderte sich,
  `vendor/bazel_skylib+` stand danach auf 1.8.1, und der Build ohne Netz lief
  (Exit 0).
- **Rückweg:** `-Update` stellte die Lockdatei bytegleich wieder her (SHA
  `10e2cb82...`). Zwei veraltete Registry-Dateien blieben liegen: Bazel räumt in
  `vendor/` nicht auf. Weil `vendor/` git-ignoriert ist, zeigt der `git diff`
  davon nichts.
- **`-Update` ist kein erzwungenes Neuladen:** Es ist derselbe Marker-gesteuerte
  Aufruf mit `--lockfile_mode=update`. Ein erzwungenes Neuladen lieferte
  nachweislich dieselben Bytes, kostete aber ca. 80 MB Netz und riskierte ein halb
  gelöschtes `vendor/`.
- **`bz mod`:** `bz mod graph` und `bz mod deps` gehen ohne Netz nicht (Exit 37, sie
  brauchen buildozer, rules_jvm_external, googletest u. a.); der Build ist davon
  nicht betroffen. `--lockfile_deps` aus der aktuellen Bazel-Doku gibt es in 9.3.2
  nicht.
- **Server und Netz:** Der Bazel-Server behält die Proxy-Umgebung seines Starts.
  Nach einem Netzwechsel ist `bz shutdown` nötig (sonst schlug `-Update` trotz
  entfernter Proxy-Variablen mit „Connection refused" fehl).
- **Temp-Dateien:** Ein abgebrochener Build hinterließ gcc-Temp-Dateien in `%TEMP%`
  (`cc*.s`, 31 Dateien aus einem Lauf), weil `bz` `TMP` und `TEMP` für Aktionen nicht
  umlenkt; sie sind von Hand zu löschen.
- **Lockdatei:** `MODULE.bazel.lock` enthält eine maschinenabhängige Zeile
  `FILE:@@//_build/<output_base>/external/pybind11_bazel+/MODULE.bazel` (pybind11-Erweiterung).
  Beim Build wird sie nicht ausgewertet (die Kopie auf anderem Pfad änderte die
  Lockdatei nicht); ein `bz mod`, das die Erweiterung auswertet, könnte mit
  `--lockfile_mode=error` auf einem anderen Klonpfad abbrechen.

**Konsequenz:** Der Weg ist: `MODULE.bazel` ändern, `setup.ps1 -Update` mit Netz,
`MODULE.bazel.lock` einchecken. `--lockfile_mode=error` verhindert stille
Änderungen an der Lockdatei (E47). Die Nebenbefunde stehen als Einträge in
[[todo]].
