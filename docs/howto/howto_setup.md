---
type: howto
topic: build
status: aktuell
---

# Einrichtung wiederherstellen und Pins aktualisieren

Anleitung. Imperativ, ausführbar, ohne Hintergrunderklärung — wer das WARUM
sucht, findet es in [[decisions]], den Aufbau in [[arch]]. Gilt für die
ignorierten Inhalte (Bazel-Binary, SDK-Kopie, `.env.local.ps1`, `vendor/`); die
Lockfiles `libs/pIO-IDF/VERSION.yaml` und `libs/pIO-IDF/SHA256SUMS` (SDK),
`tools/pio-pins.yaml` (Werkzeuge) und `MODULE.bazel.lock` (Bazel-Module) sind die
Quelle der Wahrheit.

## Voraussetzungen

- Repo ausgecheckt, PowerShell 7 (`pwsh`) oder Windows PowerShell 5.1.
- PlatformIO ist installiert; `setup.ps1` installiert nur die gepinnten Pakete
  nach, die fehlen.
- MSYS2 mit dem UCRT64-GCC ist installiert (mindestens GCC 13); `setup.ps1`
  installiert nichts in MSYS2, s. [[#MSYS2 einrichten (PC-Compiler)]].
- Netz beim ersten Lauf eines frischen Klons: Bazel selbst, die Bazel-Abhängigkeiten
  für `vendor/` sowie uv und sein Python kommen aus dem Netz. Danach baut das Repo
  ohne Netz.
- Für die Port-Erkennung: das Board hängt per USB am Rechner (optional).

## Ablauf

### Neuer Klon oder kaputte Kopie

1. `setup.ps1` ausführen. Es liest die Versionen aus den Lockfiles, prüft die
   Hashes, installiert Fehlendes per `pio pkg install`, sucht den PC-Compiler
   (Schritt 6), erkennt den COM-Port (Schritt 7), sucht den debugMonitor
   (Schritt 7b, optional), kopiert das SDK (Schritt 9) und
   holt die Bazel-Abhängigkeiten nach `vendor/` (Schritt 10) und richtet uv mit
   projektlokalem Python für die Analyse-Skripte ein (Schritt 11).
2. Den Lauf bei Bedarf wiederholen: `setup.ps1` ist idempotent.
3. `vendor/` ist nicht in git. Ein frischer Klon holt es mit diesem Lauf (Netz nötig,
   der Download ist umfangreich); ist `vendor/` aktuell, braucht Schritt 10 kein Netz.

### MSYS2 einrichten (PC-Compiler)

PC-Programme (Simulator, Tests) baut der GCC aus MSYS2. Ohne geeigneten Compiler
bricht `setup.ps1` in Schritt 6 ab, bevor es `.env.local.ps1` schreibt.

1. MSYS2 von <https://www.msys2.org> installieren.
2. In der MSYS2-Shell „MSYS2 UCRT64" den Compiler installieren:
   `pacman -S mingw-w64-ucrt-x86_64-gcc`. Ist der vorhandene GCC älter als
   Version 13 (`gcc_min_major` in `tools/host-pins.yaml`): `pacman -Syu`.
3. `setup.ps1` ausführen. Es findet MSYS2 selbst (Registry, PATH,
   `<Laufwerk>:\msys64`) und trägt `HOST_CC_DIR` und `HOST_CC_BIN` in
   `.env.local.ps1` ein.
4. Liegt MSYS2 woanders: den Ordner angeben, mit
   `.\setup.ps1 -Msys2Root D:\tools\msys64` oder über die Umgebungsvariable
   `MSYS2_ROOT`. Angegeben werden darf der MSYS2-Ordner oder direkt die Umgebung
   (`...\ucrt64`). Eine ausdrückliche Angabe wird nicht durch Weitersuchen
   ersetzt: passt der Ordner nicht, bricht `setup.ps1` mit der Begründung ab.
5. Nach einem Wechsel des MSYS2-Pfads oder einer neuen MSYS2-Installation
   `setup.ps1` erneut ausführen (mit `-Msys2Root`, falls nötig); es schreibt
   `.env.local.ps1` neu.

### COM-Port erkennen (`ESP_PORT`)

1. Das Board per USB anschließen, dann `setup.ps1` ausführen. Genau ein erkannter
   CH340-Adapter (USB VID 1A86, PID 7523) ergibt `ESP_PORT = COMn` in
   `.env.local.ps1` (Schritt 7, wird bei geänderter Datei neu geschrieben).
2. `ESP_PORT` ist optional. Bei keinem oder mehreren erkannten Geräten setzt
   `setup.ps1` die Variable nicht und nennt den Grund; bei mehreren mit den
   Kandidaten. Dann beim Flashen den Port angeben:
   `bz run //src:flash '--' --port COM5` ([[howto_build_flash]]).
3. Den Port nach einem Wechsel des USB-Anschlusses neu erkennen: `setup.ps1`
   erneut ausführen.

### debugMonitor einrichten (optional)

Der debugMonitor ist ein eigenes Projekt, das den COM-Port hält und die Logs der
Firmware speichert. Build und Flash laufen auch ohne ihn.

1. Den debugMonitor wie in seinem Repo beschrieben einrichten, bevorzugt in
   `D:\projekte\arduino\debugMonitor` (neben diesem Repo); es braucht
   `.venv\Scripts\dbgmon.exe`.
2. `setup.ps1` ausführen. Es findet den Ordner (Schritt 7b) und trägt
   `DBGMON_ROOT` in `.env.local.ps1` ein. Fehlt der Ordner, gibt es nur einen
   Hinweis.
3. Liegt der debugMonitor woanders: `.\setup.ps1 -DbgmonRoot D:\tools\debugMonitor`
   oder die Umgebungsvariable `DBGMON_ROOT` setzen.
4. Prüfen: `.\tools\ps\dbgmon.ps1 --which` zeigt den gefundenen Ordner und die
   Quelle, ohne etwas zu starten. Den Aufruf von `dbgmon` immer über diesen
   Wrapper machen ([[howto_build_flash#debugMonitor]]).
5. Nach dem Einrichten die Lib-Kopie prüfen:
   `.\tools\ps\dbgmon.ps1 lib check libs/NexLogMonitor`.

### WLAN ein- oder ausschalten

Die Firmware nutzt WLAN nur kurz, um die Uhrzeit per NTP zu holen, wenn die RTC fehlt oder
ungültig ist, und für den Befehl `time ntp` ([[arch_wlan]]). Ob sie WLAN überhaupt
einbaut, ist eine Einstellung dieses Rechners (`APP_WLAN_STATUS`, Vorgabe `enabled`).

1. Ausschalten: `.\setup.ps1 -WlanStatus disabled`. Einschalten: `.\setup.ps1
   -WlanStatus enabled`. Ohne den Parameter bleibt der Wert der Datei erhalten. Der Wert
   steht danach in `.env.local.ps1` (`$env:APP_WLAN_STATUS`); von Hand ändern geht auch.
2. Eine neue Sitzung starten (`. .\start_env.ps1`, oder das Terminalprofil `ESP32 env`
   neu öffnen), damit der Wert gilt.
3. Neu bauen (`.\bz.ps1 build //...`; Bazel baut von selbst neu, wenn sich der Wert ändert)
   und flashen (der Nutzer, [[howto_build_flash#Flashen]]).
4. Mit `disabled` enthält das Image keinen WLAN-Code dieses Projekts, WLAN wird nie
   benutzt; `time ntp` meldet `no_network`. Die RTC muss dann gestellt sein (z. B. in einer
   Firmware mit `enabled` einmal `time ntp`, [[howto_build_flash#Zeit prüfen und die RTC stellen]]).
5. Ein ungültiger Wert bricht den Build mit einer Meldung ab (`APP_WLAN_STATUS has the
   invalid value …`); erlaubt sind `enabled`, `disabled`, `1`, `0`.

### Pins aktualisieren

1. Die Version in der Lockfile ändern (`tools/pio-pins.yaml` bzw.
   `libs/pIO-IDF/VERSION.yaml`).
2. `setup.ps1 -Update` ausführen; es hasht das SDK neu.
3. Die geänderten Lockfiles einchecken. Blob-Inhalt landet nie im Git.

### uv und Analyse-Python aktualisieren

1. In `tools/uv-pins.yaml` `uv_version` und `uv_sha256` (SHA-256 der
   Windows-ZIP desselben Releases) bzw. `python_version` (exakt mit Patch)
   ändern; bei einer neuen Python-Version dieselbe Version in
   `helper/analysis/.python-version` und `requires-python` in
   `helper/analysis/pyproject.toml` nachziehen.
2. `setup.ps1 -Update` ausführen (Netz nötig); es lädt uv bzw. Python neu und
   aktualisiert `helper/analysis/uv.lock`.
3. `helper/analysis/uv.lock` einchecken. `tools/uv/` ist git-ignoriert.
4. Meldet `start_env.ps1` einen gelben Hinweis „uv fehlt“, fehlt
   `tools\uv\uv.exe`: `setup.ps1` ausführen und die Umgebung neu laden.

### Arduino-Core aktualisieren

1. `tools/ps/vendor-arduino.ps1 -Update` ausführen (von Hand; `setup.ps1` ruft
   es nie auf). Ohne Parameter prüft das Skript nur.
2. Den Git-Diff in `libs/arduino_esp32/` prüfen und einchecken.

### Bazel-Abhängigkeiten aktualisieren

1. `MODULE.bazel` ändern (z. B. die Version eines `bazel_dep`).
2. Mit Netz `setup.ps1 -Update` ausführen. Bazel aktualisiert `MODULE.bazel.lock` und
   lädt geänderte Abhängigkeiten nach `vendor/`; das Skript meldet, was sich
   geändert hat.
3. `MODULE.bazel.lock` einchecken. `vendor/` wird nicht eingecheckt (git-ignoriert).
4. Bazel wählt bei mehreren Anforderungen die höchste Version: Eine niedrigere
   Version in `MODULE.bazel` kann unverändert bei der höheren bleiben (Bazel warnt
   dann).

### Netzwechsel

1. Wechselt das Netz (Proxy an oder aus), `bz shutdown` ausführen. Der Bazel-Server
   behält die Proxy-Umgebung seines Starts.
2. Danach den Befehl wiederholen, der fehlgeschlagen ist.

### Version prüfen

- `start_env.ps1` vergleicht beim Aktivieren die `package.json`-/
  `platform.json`-Version der PlatformIO-Pakete mit dem Pin und bricht bei
  Abweichung laut ab („Umgebung NICHT aktiviert", die Shell bleibt am Leben).
  Zusätzlich prüft es `gcc --version`, `python --version` und `bazel --version`
  (gegen `.bazelversion`) sowie den PC-Compiler (Maschine und Mindestversion aus
  `tools/host-pins.yaml`). Ist `tools\uv\uv.exe` vorhanden, prüft es auch
  `uv --version` gegen `tools/uv-pins.yaml`.
- `esptool version` prüft nur `setup.ps1`; der Python-Start ist für
  `start_env.ps1` zu langsam.
- Der Build prüft die Werkzeuge ebenso, wenn Bazel die Repo-Regeln auswertet
  (`@xtensa_gcc`, `@esp_tools`: Versionen gegen die Pins, Abweichung bricht mit
  `FEHLER` ab).

## Wenn etwas schiefgeht

- „Umgebung NICHT aktiviert": die genannte Abweichung gegen `tools/pio-pins.yaml`
  prüfen; das fehlende oder falsche Paket mit `setup.ps1` nachinstallieren.
  Betrifft die Meldung den PC-Compiler (`HOST_CC_DIR` fehlt, `PC-Compiler ...
  ungeeignet`): `setup.ps1` erneut ausführen, ggf. mit `-Msys2Root`.
- `setup.ps1` bricht in Schritt 6 ab („PC-Compiler"): die Anleitung unter
  „MSYS2 einrichten" befolgen.
- Ein PC-Ziel bricht mit `[host_toolchain] FEHLER` ab: `HOST_CC_DIR` fehlt oder
  der Compiler passt nicht zu `tools/host-pins.yaml`. Bazel nur über `bz` aufrufen
  und `setup.ps1` erneut ausführen. Nach einem `pacman -Syu` baut Bazel die
  Toolchain und die PC-Programme von selbst neu.
- Das SDK-Ziel bricht mit Hinweis auf `setup.ps1` ab: `setup.ps1` ausführen
  (stellt die SDK-Kopie wieder her).
- Hash-Abweichung bei `SHA256SUMS`: die Kopie ist kaputt oder veraltet,
  `setup.ps1` stellt sie aus den Lockfiles wieder her.
- „MODULE.bazel.lock passt nicht zu MODULE.bazel": `MODULE.bazel` wurde geändert,
  die Lockdatei nicht. Die Änderung bewusst übernehmen mit `setup.ps1 -Update`
  (Netz nötig), sonst `MODULE.bazel` zurücksetzen. Ein normaler Bazel-Aufruf
  schreibt die Lockdatei nie um (`--lockfile_mode=error`).
- „kein Netz und vendor/ unvollständig oder veraltet": Bazel musste etwas aus dem
  Netz laden, das in `vendor/` fehlt. Es hilft nur `setup.ps1` mit Netz.
- „vendor\VENDOR.bazel fehlt": die Datei ist eingecheckt; aus git
  wiederherstellen und erst dann `setup.ps1` erneut ausführen. Ohne sie würde
  `bz vendor` die PlatformIO-Repos ins Repo kopieren.
- Ein Bazel-Aufruf scheitert nach einem Netzwechsel mit „Connection refused" oder
  Download-Fehlern: `bz shutdown`, dann wiederholen.
- `bz mod graph` oder `bz mod deps` brechen ohne Netz ab: sie brauchen Module, die
  nicht in `vendor/` liegen. Mit Netz ausführen; der Build ist davon nicht betroffen.
- `dbgmon.ps1` meldet „debugMonitor nicht gefunden“ (Exit 127): `setup.ps1`
  ausführen, ggf. mit `-DbgmonRoot`; der Ordner braucht `.venv\Scripts\dbgmon.exe`.
- Gcc-Temp-Dateien (`cc*.s`) in `%TEMP%` nach einem abgebrochenen Build: von Hand
  löschen.
