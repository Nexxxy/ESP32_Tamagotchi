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
- Netz beim ersten Lauf eines frischen Klons: Bazel selbst und die Bazel-Abhängigkeiten
  für `vendor/` kommen aus dem Netz. Danach baut das Repo ohne Netz.
- Für die Port-Erkennung: das Board hängt per USB am Rechner (optional).

## Ablauf

### Neuer Klon oder kaputte Kopie

1. `setup.ps1` ausführen. Es liest die Versionen aus den Lockfiles, prüft die
   Hashes, installiert Fehlendes per `pio pkg install`, erkennt den COM-Port
   (Schritt 6), kopiert das SDK (Schritt 8) und holt die Bazel-Abhängigkeiten nach
   `vendor/` (Schritt 9).
2. Den Lauf bei Bedarf wiederholen: `setup.ps1` ist idempotent.
3. `vendor/` ist nicht in git. Ein frischer Klon holt es mit diesem Lauf (Netz nötig,
   ca. 80 MB); ist `vendor/` aktuell, braucht Schritt 9 kein Netz.

### COM-Port erkennen (`ESP_PORT`)

1. Das Board per USB anschließen, dann `setup.ps1` ausführen. Genau ein erkannter
   CH340-Adapter (USB VID 1A86, PID 7523) ergibt `ESP_PORT = COMn` in
   `.env.local.ps1` (Schritt 6, wird bei geänderter Datei neu geschrieben).
2. `ESP_PORT` ist optional. Bei keinem oder mehreren erkannten Geräten setzt
   `setup.ps1` die Variable nicht und nennt den Grund; bei mehreren mit den
   Kandidaten. Dann beim Flashen den Port angeben:
   `bz run //src:flash '--' --port COM5` ([[howto_build_flash]]).
3. Den Port nach einem Wechsel des USB-Anschlusses neu erkennen: `setup.ps1`
   erneut ausführen.

### Pins aktualisieren

1. Die Version in der Lockfile ändern (`tools/pio-pins.yaml` bzw.
   `libs/pIO-IDF/VERSION.yaml`).
2. `setup.ps1 -Update` ausführen; es hasht das SDK neu.
3. Die geänderten Lockfiles einchecken. Blob-Inhalt landet nie im Git.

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
  (gegen `.bazelversion`).
- `esptool version` prüft nur `setup.ps1`; der Python-Start ist für
  `start_env.ps1` zu langsam.
- Der Build prüft die Werkzeuge ebenso, wenn Bazel die Repo-Regeln auswertet
  (`@xtensa_gcc`, `@esp_tools`: Versionen gegen die Pins, Abweichung bricht mit
  `FEHLER` ab).

## Wenn etwas schiefgeht

- „Umgebung NICHT aktiviert": die genannte Abweichung gegen `tools/pio-pins.yaml`
  prüfen; das fehlende oder falsche Paket mit `setup.ps1` nachinstallieren.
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
- Gcc-Temp-Dateien (`cc*.s`) in `%TEMP%` nach einem abgebrochenen Build: von Hand
  löschen.
