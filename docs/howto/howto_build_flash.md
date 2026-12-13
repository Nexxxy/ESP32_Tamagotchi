---
type: howto
topic: build
status: aktuell
---

# Bauen, Images prüfen, flashen und Monitor

Anleitung. Imperativ, ausführbar, ohne Hintergrunderklärung — wer das WARUM
sucht, findet es in [[decisions]], den Aufbau in [[arch_build]], die
verbindlichen Regeln in [[spec_build]]. Die Einrichtung des Rechners steht in
[[howto_setup]].

## Voraussetzungen

- `setup.ps1` ist gelaufen ([[howto_setup]]).
- Für Flash und Monitor: das Board hängt per USB am Rechner.
- Befehle in PowerShell im Repo-Ordner. `bz` ist der Wrapper `.\bz.ps1`; nach
  `. .\start_env.ps1` (oder im VS-Code-Terminalprofil `ESP32 env`) genügt `bz`.
- Ein nacktes `--` quoten: `'--'`. Sonst hält Bazel `--port` für eine eigene Option.
- Flashen, Monitor und jeden Zugriff auf COM-Ports startet der Nutzer selbst.
- Optional: der debugMonitor läuft (der Nutzer startet ihn). Dann übernehmen
  `//src:flash` und `//src:monitor` den Port-Wechsel selbst ([[#debugMonitor]]);
  ohne ihn läuft alles direkt über den Port.

## Ablauf

### Bauen

1. Alle Ziele bauen (das Test-Kommando): `.\bz.ps1 build //...`
2. Nur die Firmware: `bz build //src:firmware` — erzeugt `bazel-bin/src/firmware.elf`
   und `firmware.map`.
3. Die Images: `bz build //src:image` — erzeugt in `bazel-bin/src/image/` die
   Dateien `bootloader.bin`, `partitions.bin` und `firmware.bin` (Partitionstabelle
   `tools/esp/partitions.csv`, ohne OTA und ohne `boot_app0.bin`).

### Images prüfen

1. `bz build //src:image` ausführen.
2. `.\tools\ps\verify-image.ps1` ausführen (in der aktivierten Umgebung). Es
   vergleicht `bootloader.bin` mit der PlatformIO-Referenz und `partitions.bin` mit
   einem frischen `gen_esp32part.py`-Lauf über `tools\esp\partitions.csv`
   (anderer Pfad: `-PartitionCsv`).
3. Exit 0 heißt: alles gleich, oder nur `firmware.bin` weicht ab (Warnung). Exit 1
   heißt: `bootloader.bin` oder `partitions.bin` weichen ab, eine Datei fehlt oder
   Python bzw. `gen_esp32part.py` ist nicht auffindbar.
4. Mit `-Strict` ist auch eine Abweichung von `firmware.bin` ein Fehler.
5. Bei einer Warnung zu `firmware.bin` den Framework-Pfad prüfen: Der Referenz-Hash
   gilt nur für `C:/Users/<Benutzer>/.platformio/packages/framework-arduinoespressif32`
   und den Referenz-Sketch. Die Firmware (`src/main.cpp`, `src/app.cpp`) loggt über
   NexLogMonitor und ist nicht der Referenz-Sketch; die Warnung zu `firmware.bin`
   ist deshalb erwartet, die beiden übrigen Images müssen exakt stimmen.

### Flashen

1. Einen offenen miniterm-Monitor schließen (der Port ist exklusiv). Der
   debugMonitor muss nicht geschlossen werden; das Ziel gibt ihm den Port frei.
2. Trockenlauf: `bz run //src:flash '--' --dry-run` — zeigt Port, Dateien und
   Kommandozeile, startet nichts und öffnet keinen Port. Mit laufendem
   debugMonitor zeigt er zusätzlich Projekt, Board (`own`, `other`, `unknown`) und
   die Schritte `release`/`mark`/`acquire`.
3. Flashen: `bz run //src:flash` — nimmt den Port aus `ESP_PORT` und flasht mit
   460800 Baud.
4. Anderen Port angeben: `bz run //src:flash '--' --port COM5`
5. Andere Baudrate: `bz run //src:flash '--' --baud 115200`
6. Hilfe: `bz run //src:flash '--' --help`

### Monitor

1. `bz run //src:monitor` — zeigt die Ausgabe der Firmware. Mit laufendem
   debugMonitor sind das die Live-Zeilen des Projekts (der Port bleibt beim
   debugMonitor, `--port` und `--baud` haben keine Wirkung); sonst die serielle
   Ausgabe über miniterm (115200 Baud, Port aus `ESP_PORT`, oder `'--' --port COM5`).
2. Erwartet: einmal pro Sekunde eine Log-Zeile `alive #<Zähler> …`; beim Start
   davor der Boot-Marker `#NEXLOG BOOT reason=…`, der Speicherbericht und die
   Zeilen des Displays (Aufbau der Zeilen: [[arch_firmware#Log-Zeilen]]; die Demo am
   Display prüfen: [[howto_gfx_preview#Demo am Gerät prüfen]]).
3. Beenden mit Strg+C (debugMonitor) bzw. Strg+] (miniterm).
4. Einen miniterm-Monitor schließen, bevor erneut geflasht wird.

### debugMonitor

1. Der Nutzer startet den debugMonitor; die Ziele starten ihn nie. Ohne ihn
   entfällt dieser Abschnitt.
2. Das Projekt steht in `.dbgmon.json` im Repo. Fehlt der Eintrag im Monitor
   (404 `not_found`), im Repo `dbgmon init` ausführen (berührt den Port, startet
   der Nutzer).
3. Logs lesen: `.\tools\ps\dbgmon.ps1 tail -n 50`, `lines --session current --level
   warn` oder `wait "<Regex>" --timeout 20`. Den Aufruf immer über den Wrapper
   `dbgmon.ps1`; `'--'` quoten.
4. Aufrufort prüfen: `.\tools\ps\dbgmon.ps1 --which`.
5. Lib-Kopie prüfen: `.\tools\ps\dbgmon.ps1 lib check libs/NexLogMonitor`.
6. Ohne den Monitor `DBGMON_URL=off` setzen, um die Anbindung der Ziele
   auszuschalten (Flash und Monitor laufen dann direkt über den Port).

### Port festlegen

- `setup.ps1` erkennt genau einen angeschlossenen CH340-Adapter und schreibt dessen
  COM-Port als `ESP_PORT` in `.env.local.ps1`. Die Variable gilt in jeder
  aktivierten Sitzung und über `bz`.
- Bei keinem oder mehreren erkannten Geräten gibt es kein `ESP_PORT`: Board
  anschließen und `setup.ps1` erneut ausführen, oder immer `'--' --port COMn`
  angeben ([[howto_setup]]).
- Ein von Hand gesetztes `ESP_PORT` überschreibt `bz` in einer nicht aktivierten
  Shell mit dem Wert aus `.env.local.ps1`; `'--' --port COMn` gilt immer.

## Wenn etwas schiefgeht

- **„kein Port angegeben":** weder `--port` noch `ESP_PORT`. `setup.ps1` erneut
  ausführen (Board angeschlossen) oder `'--' --port COMn` angeben. Das Ziel rät
  keinen Port.
- **Port belegt:** esptool bzw. der Monitor kann den Port nicht öffnen. Einen
  anderen Monitor, ein anderes Terminal oder ein anderes Programm schließen, das
  den Port hält. Meldet das Ziel „Port gehoert debugMonitor“, hält ihn der
  debugMonitor: die Logs über ihn lesen (`dbgmon tail -f`) und `DBGMON_URL`
  prüfen (bei `off` greift die Anbindung nicht).
- **„Board … gehoert Projekt … - NICHT geflasht" (Exit 5, `device_owned`):** Am
  Port steckt das Board eines anderen Projekts. Nicht wiederholen. Gehört das
  Board doch zu diesem Projekt, den Nutzer entscheiden lassen:
  `bz run //src:flash '--' --force-flash` ordnet es zu und flasht (nur für diesen
  Aufruf).
- **Monitor: „keine .dbgmon.json" (Exit 1):** mit laufendem debugMonitor braucht
  das Ziel ein Projekt. `dbgmon init` im Repo ausführen oder `dbgmon tail -f -p
  <Projekt>` nutzen.
- **Falscher Port:** esptool verbindet sich nicht oder meldet ein anderes Gerät.
  Den COM-Port im Geräte-Manager prüfen und mit `'--' --port COMn` angeben.
- **Exit 2:** Bedienfehler (unbekanntes Argument, ungültiger Port, ungültige
  Baudrate). `'--' --help` zeigt die zulässigen Argumente; der Port hat die Form
  `COMn`.
- **Bazel meldet eine unbekannte Option `--port`:** das `--` fehlt oder ist nicht
  gequotet. `'--'` schreiben.
- **Ausgabe „FEHLT" bei Dateien oder Exit 1:** die Images sind nicht gebaut.
  `bz build //src:image` ausführen; fehlt `python` oder `esptool`, `setup.ps1`
  prüfen.
- **Monitor: „pyserial fehlt":** pyserial fehlt im PlatformIO-Python. Das Python
  wird nicht ergänzt; PlatformIO-Installation prüfen.
- **`verify-image.ps1` meldet FEHLER:** `bz build //src:image` ausführen. Bleibt es
  dabei, `setup.ps1` ausführen und neu bauen.
- **Bazel meldet „SDK-Kopie fehlt" oder Pin-Abweichungen:** `setup.ps1` ausführen
  ([[howto_setup]]).
