---
type: howto
topic: build
status: aktuell
hub: true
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
  `//src:flash` und `//src:monitor` den Port-Wechsel selbst ([[howto_build_flash_geraet#debugMonitor]]);
  ohne ihn läuft alles direkt über den Port.

## Ablauf

### Bauen

1. Alle Ziele bauen (das Test-Kommando): `.\bz.ps1 build //...`
2. Nur die Firmware: `bz build //src:firmware` — erzeugt `bazel-bin/src/firmware.elf`
   und `firmware.map`.
3. Die Images: `bz build //src:image` — erzeugt in `bazel-bin/src/image/` die
   Dateien `bootloader.bin`, `partitions.bin` und `firmware.bin` (Partitionstabelle
   `tools/esp/partitions.csv`, ohne OTA und ohne `boot_app0.bin`).

### Fachtests ausführen

Braucht den MSYS2-GCC ([[howto_setup]]), aber kein Board.

1. `.\bz.ps1 run //tools/fw:test`
2. Jeder Fall meldet `ok` oder `FAIL` mit den ersten fehlgeschlagenen Prüfungen. Exit-Code
   0 heißt: alle Fälle grün. Das Ziel prüft den Scheduler (mit einer Testuhr), die
   Entprellung, den Halte-Erkenner und die virtuellen Tasten samt Tastenbefehl-Parser,
   die Panel-Geometrie (runde Ecken),
   den Zeilenleser der Konsole, den Kern der Zeit-Lib ([[spec_worldtime]], mit
   Attrappen der Quellen), die Bild-ID und das Pet-Modell sowie Ring-Menü und
   Screen-Maschine ([[spec_state_machine]]).

Die Tests gehören nicht zum Test-Kommando `.\bz.ps1 build //...`; das baut sie nur mit.
Den Simulator prüft `bz run //tools/sim:test` ([[howto_pflege_sim]]). Beides zusammen mit den
Usecases läuft über `.\tools\ps\test.ps1` ([[howto_test]]).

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
   debugMonitor muss nicht geschlossen werden; das Ziel übernimmt den Port-Wechsel.
2. Trockenlauf: `bz run //src:flash '--' --dry-run` — zeigt Port, Dateien und
   Kommandozeile, startet nichts und öffnet keinen Port. Mit laufendem
   debugMonitor zeigt er zusätzlich Projekt, Board (`own`, `other`, `unknown`), den
   **gewählten Weg samt Grund** (Daemon-Flash oder eigenes esptool mit Port-Freigabe) und
   dessen Schritte: bei Daemon-Flash den Request, sonst `release`/`mark`/`acquire`.
3. Flashen: `bz run //src:flash` — nimmt den Port aus `ESP_PORT` und flasht mit
   460800 Baud. Mit laufendem debugMonitor, der das Projekt kennt und selbst flashen kann,
   flasht der **Monitor** mit seinem eigenen esptool (das Ziel zeigt den Fortschritt, am
   Terminal als Balken, sonst je 10 %) und startet das Board danach neu; sonst flasht das
   Ziel mit dem eigenen esptool, nachdem der Monitor den Port freigegeben hat.
4. Anderen Port angeben: `bz run //src:flash '--' --port COM5`
5. Andere Baudrate: `bz run //src:flash '--' --baud 115200`
6. Daemon-Flash umgehen (eigenes esptool mit Port-Freigabe): `bz run //src:flash '--' --local`
7. Hilfe: `bz run //src:flash '--' --help`

Strg+C beendet beim Daemon-Flash nur das Mitlesen (Exit 130); der Flash läuft im
Monitor zu Ende.

### Monitor

1. `bz run //src:monitor` — zeigt die Ausgabe der Firmware. Mit laufendem
   debugMonitor sind das die Live-Zeilen des Projekts (der Port bleibt beim
   debugMonitor, `--port` und `--baud` haben keine Wirkung); sonst die serielle
   Ausgabe über miniterm (115200 Baud, Port aus `ESP_PORT`, oder `'--' --port COM5`).
2. Erwartet: je Minute wacher Zeit eine Log-Zeile `health: …` (die Sekundenzeile
   `alive #<Zähler> …` kommt nur nach dem Befehl `alive on`); beim Start der Boot-Marker `#NEXLOG BOOT reason=… project=<id>`, der Speicherbericht,
   die Zeilen des Displays und der Tasten (Aufbau der Zeilen:
   [[arch_firmware_log]]; den Spielablauf am Display prüfen:
   [[howto_build_flash_spielablauf]]).
3. Beenden mit Strg+C (debugMonitor) bzw. Strg+] (miniterm).
4. Einen miniterm-Monitor schließen, bevor erneut geflasht wird.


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
- **Flash über den Monitor: Exit 1 (`flash_running` bzw. `port_flashing`):** Am Port läuft
  schon ein Flash; abwarten, kein Rückfall auf das eigene esptool. **Exit 3:** Der Monitor war
  länger als etwa 3 s nicht erreichbar, der Stand des Flashs ist unbekannt; Monitor und Board
  prüfen, bei Bedarf erneut flashen. Scheitert der Daemon-Flash schon vor dem Start (z. B.
  `esptool_missing`), flasht das Ziel selbst weiter.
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
- **Nach dem Start bleibt das Display lange schwarz (bis über eine Minute):** Der erste
  Zeitabgleich blockiert, wenn der RTC fehlt oder ungültig ist und WLAN an ist (Verbinden,
  Abfrage der Zugangsdaten, NTP; [[arch_wlan#Blockieren]]). Im Log stehen `WLAN: …`-Zeilen;
  RTC stecken und stellen ([[howto_build_flash_geraet#Zeit prüfen und die RTC stellen]]) oder WLAN ausschalten
  ([[howto_setup#WLAN ein- oder ausschalten]]).
- **Bazel bricht mit „APP_WLAN_STATUS has the invalid value" ab:** `APP_WLAN_STATUS` in
  `.env.local.ps1` auf `enabled` oder `disabled` setzen (oder `setup.ps1 -WlanStatus …`)
  und eine neue Sitzung starten.

## Teil-Notes

- [[howto_build_flash_spielablauf]] — Spielablauf am Gerät prüfen: Tasten und Zimmer per Befehl
- [[howto_build_flash_geraet]] — Zeit und RTC, WLAN, debugMonitor, Port
