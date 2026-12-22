---
type: howto
topic: build
status: aktuell
teil_von: howto_build_flash
---

# Zeit, WLAN, debugMonitor und Port

Teil von [[howto_build_flash]]. Zeit prüfen und die RTC stellen, WLAN-Zugangsdaten eingeben,
den debugMonitor nutzen und den Port festlegen.

## Zeit prüfen und die RTC stellen

Die Firmware liest die Zeit aus der RTC (DS3231); nur wenn sie fehlt oder ungültig ist,
holt sie die Zeit per NTP über WLAN ([[arch_worldtime]]). Befehle schickt der Nutzer
über ein Terminal oder `dbgmon send` ([[arch_firmware_konsole]]).

1. Beim Start steht eine Zeile `time: boot sync: quality=<rtc|ntp|retained|none> …`; nach
   `alive on` stehen `utc=`, `local=` und `tq=` in jeder `alive`-Zeile ([[arch_firmware_log]]).
2. Der Befehl `time` gibt Zeit, Qualität, RTC-Zustand und den letzten Abgleich aus
   ([[spec_worldtime#Konsolenbefehle]]).
3. RTC stellen (einmal nötig, oder wenn sie ungültig ist: `rtc=invalid` oder `tq=none`
   beim Start): den Befehl `time ntp` senden. Hat die Firmware keine Zugangsdaten, fragt sie
   danach ([[#WLAN-Zugangsdaten eingeben]]); sonst verbindet sie sich selbst. Das Ergebnis steht in
   `time: set RTC from NTP: ok`, danach folgt die Ausgabe von `time` mit `quality=ntp`.
4. `no_network` heißt: WLAN ist in dieser Firmware aus (`APP_WLAN_STATUS=disabled`,
   [[howto_setup#WLAN ein- oder ausschalten]]) oder die Verbindung kam nicht zustande
   (Grund in der Zeile `WLAN: connecting to '…' failed (…)`); `no_rtc` heißt: der RTC
   antwortet nicht (Verdrahtung prüfen, [[arch_hardware#Pinbelegung]]).
5. Ohne RTC probiert die Firmware es jede Minute erneut; sobald ein RTC antwortet, folgt
   ein Abgleich ohne Neustart.

## WLAN-Zugangsdaten eingeben

Nötig nur, wenn die Firmware WLAN braucht (`time ntp` oder Start ohne gültigen RTC) und
keine funktionierenden Zugangsdaten im NVS liegen. Die Abfrage blockiert das Gerät
(Display schwarz, keine Tasten) und wartet je Eingabe höchstens 30 s
([[arch_wlan#Serielle Abfrage]]).

1. Die Firmware loggt `WLAN: SSID eingeben (30 s, Enter ohne Text = abbrechen)`.
2. Die SSID senden, z. B. mit `dbgmon send` über den Wrapper `.\tools\ps\dbgmon.ps1`:
   `.\tools\ps\dbgmon.ps1 send "<ssid>"` (oder im Terminal tippen; Aufruf und Optionen:
   `dbgmon send --help`). Dann kommt `WLAN: Passwort eingeben …`; das Passwort mit
   `--obfuscate` senden: `.\tools\ps\dbgmon.ps1 send --obfuscate "<passwort>"` (leer =
   offenes Netz: eine leere Zeile senden). Die Firmware wiederholt die Eingabe nicht und loggt
   das Passwort nie.
3. **Achtung:** Mit `--obfuscate` steht im Verlauf des debugMonitors nur `***`. Ohne die
   Option speichert er jede gesendete Zeile im Klartext, also auch das Passwort; löschen
   geht dann nur für den ganzen Verlauf (`dbgmon clear`, Nutzer). Das Argument selbst
   bleibt in der Shell-History; wer auch das vermeiden will, tippt im Terminal
   (miniterm) statt per `dbgmon send`.
4. Die Firmware verbindet sich mit den Daten. Erst nach erfolgreicher Verbindung speichert
   sie sie im NVS (`WLAN: SSID '…' stored in the NVS`); sie bleiben nach dem Flashen
   erhalten (die Partition `nvs` wird nicht überschrieben). Scheitert die Verbindung
   (`WLAN: … the entered credentials are not stored`), bleibt der alte Stand im NVS und
   die nächste Abfrage fragt erneut.
5. Ohne Eingabe oder bei leerer SSID läuft die Firmware ohne WLAN weiter.

Grenzen der Eingabe: SSID bis 32 Zeichen; Passwort bis 63 Zeichen (Passphrase) oder genau
64 Hex-Ziffern (rohe PSK); eine längere Eingabe bricht die Abfrage ab.

`dbgmon send` berührt den Port und startet der Nutzer ([[howto_build_flash#Voraussetzungen]]).

## debugMonitor

1. Der Nutzer startet den debugMonitor; die Ziele starten ihn nie. Ohne ihn
   entfällt dieser Abschnitt.
2. Das Projekt steht in `.dbgmon.json` im Repo. Fehlt der Eintrag im Monitor
   (404 `not_found`), im Repo `dbgmon init` ausführen (berührt den Port, startet
   der Nutzer). Einen Port braucht `init` nicht: Der Monitor findet das Board an jedem
   COM-Port; `--port COMn` legt optional einen festen Port fest.
3. Der **wirksame Port** des Projekts ist der feste, sonst der, an dem der Monitor das
   Board gerade gefunden hat. Der Trockenlauf des Flash-Ziels und `guided_build.ps1` zeigen
   ihn mit der Herkunft (`COM3 (fest)`, `COM5 (gefunden)`). Ist keiner da (`board: null`:
   kein fester Port und kein Board des Projekts verbunden), erscheint eine Hinweiszeile:
   Board anstecken oder (der Nutzer) einen festen Port setzen
   (`dbgmon project set <name> --port COMn`).
4. Logs lesen: `.\tools\ps\dbgmon.ps1 tail -n 50`, `lines --session current --level
   warn` oder `wait "<Regex>" --timeout 20`. Den Aufruf immer über den Wrapper
   `dbgmon.ps1`; `'--'` quoten.
5. Aufrufort prüfen: `.\tools\ps\dbgmon.ps1 --which`.
6. Lib-Kopie prüfen: `.\tools\ps\dbgmon.ps1 lib check libs/NexLogMonitor`.
7. Ohne den Monitor `DBGMON_URL=off` setzen, um die Anbindung der Ziele
   auszuschalten (Flash und Monitor laufen dann direkt über den Port).
8. Ob der Monitor selbst flashen kann, zeigt der Trockenlauf des Flash-Ziels
   ([[howto_build_flash#Flashen]]); `--local` erzwingt den Weg mit eigenem esptool.

## Port festlegen

- `setup.ps1` erkennt genau einen angeschlossenen CH340-Adapter und schreibt dessen
  COM-Port als `ESP_PORT` in `.env.local.ps1`. Die Variable gilt in jeder
  aktivierten Sitzung und über `bz`.
- Bei keinem oder mehreren erkannten Geräten gibt es kein `ESP_PORT`: Board
  anschließen und `setup.ps1` erneut ausführen, oder immer `'--' --port COMn`
  angeben ([[howto_setup]]).
- Ein von Hand gesetztes `ESP_PORT` überschreibt `bz` in einer nicht aktivierten
  Shell mit dem Wert aus `.env.local.ps1`; `'--' --port COMn` gilt immer.
- Läuft der debugMonitor, kennt er den wirksamen Port des Projekts ([[#debugMonitor]]).
  `guided_build.ps1` nimmt ihn als letzte Quelle und übergibt ihn dem Flash-Ziel als
  `--port`, weil das Ziel selbst keinen Port rät.
