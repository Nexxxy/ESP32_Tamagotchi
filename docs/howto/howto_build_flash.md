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
Den Simulator prüft `bz run //tools/sim:test` ([[howto_pflege_sim]]).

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
2. Erwartet: einmal pro Sekunde eine Log-Zeile `alive #<Zähler> …`; beim Start
   davor der Boot-Marker `#NEXLOG BOOT reason=… project=<id>`, der Speicherbericht,
   die Zeilen des Displays und der Tasten (Aufbau der Zeilen:
   [[arch_firmware#Log-Zeilen]]; den Spielablauf am Display prüfen:
   [[#Spielablauf am Gerät prüfen]]).
3. Beenden mit Strg+C (debugMonitor) bzw. Strg+] (miniterm).
4. Einen miniterm-Monitor schließen, bevor erneut geflasht wird.

### Spielablauf am Gerät prüfen

Die Firmware zeigt nach dem Start die Ei-Auswahl und führt von dort durch den
Spielablauf ([[arch_spielablauf#Spielablauf]], [[spec_state_machine]]).
Den Build und das Flashen startet der Nutzer, Agenten prüfen nur im Dry-Run.

1. `.\bz.ps1 build //...` muss grün sein; `.\bz.ps1 run //src:flash '--' --dry-run`
   zeigt die Schritte, ohne etwas zu ändern.
2. Der Nutzer flasht: `.\bz.ps1 run //src:flash` (Ablauf und Port: [[#Flashen]]).
3. **Bild** (Querformat 280 × 240, breiter als hoch): Der Bildschirm wird schwarz, dann
   erscheint die Ei-Auswahl auf dunkelblauem Grund: in der Mitte das Ei, darunter sein
   Name („Kätzchen-Ei“, „Hunde-Ei“, „Eulen-Ei“), links „<“ und rechts „>“, unten
   klein der Name des Screens (`EGG_CAT`). Nach der Wahl (Taste M) erscheint das
   Zimmer: oben mittig die Lampe, links in der oberen Hälfte das Fenster (Sonne am
   Tag, Mond in der Nacht), rechts mittig das Tier; unten klein der Name der Bild-ID
   (z. B. `CAT_BABY_NORMAL`). Nichts liegt in den runden Ecken.
   - Steht das Bild **auf dem Kopf**, `APP_DISPLAY_ROTATION` in `h/app_config.h` von
     90 auf 270 stellen (Breite und Höhe bleiben); liegt es im Hochformat oder
     seitenverkehrt, stimmen Drehung und Maße nicht zusammen
     ([[arch_display#Drehung]]).
   - Sind Rot und Blau vertauscht, stimmt die Farbreihenfolge nicht
     (`APP_DISPLAY_BGR`; Standard 0 = RGB, die Init-Zeile im Log nennt den Wert,
     [[arch_display#Initialisierung]]); sind die Farben insgesamt invertiert, die
     Invertierung (`APP_DISPLAY_INVERT`).
4. **Tasten und Ablauf:**
   - Ei-Auswahl: R blättert weiter (Kätzchen → Hund → Eule → Kätzchen), L zurück, M
     wählt das Ei und wechselt ins Zimmer.
   - Zimmer: Das Tier lebt in Echtzeit nach den Regeln des Spielkerns (Faktor 1 nach dem
     Start); die Stufendauern sind lang. Zum Ausprobieren stellt
     `time speed <n>` einen Zeitraffer ein, `time warp <dauer>` rechnet Spielminuten ohne
     Wartezeit, `act …` pflegt das Tier über die Konsole ([[arch_firmware#Konsole]]). Das Schlüpfen und die
     Entwicklung zeigen 2,1 s eine Animation; Schlaf, Krankheit, Mangel, Häufchen (höchstens 2
     im Bild), Lampe und Fenster (Tag/Nacht nach der Uhr des Spiels, Start 10:00) folgen dem
     Kern. Der Ablauf geht auch in Menü und Status-Ansicht weiter.
   - Zimmer, solange das Tier lebt: L öffnet die Status-Ansicht (vier Balken mit Icon und
     Prozent, die echten Werte des Kerns, das Thermometer nur beim kranken Tier; jede Taste führt zurück), M das
     Aktionsmenü (großes Icon mit Name, R blättert weiter, L zurück; M auf einem Eintrag
     führt die Aktion aus und ins Zimmer, auf „Zurück“ nur ins Zimmer). Zählt ein Druck erst
     beim Loslassen der Taste ([[spec_state_machine#Halte-Erkenner]]). R schaltet das Licht
     (jederzeit, auch im Ei, ohne Ergebnis-Bild). Jede der fünf Aktionen (Spielen, Füttern,
     Sauber machen, Baden, Medizin) schickt das Tier in ihr Zimmer: Es geht aus dem Bild, das Zimmer
     wechselt (`Playroom`, `Kitchen`, `Utility`, `Bathroom`, `Sickroom`), das Tier kommt herein. Ab
     der Ankunft zeigt das Zimmer etwa 5 s das Ergebnis (Fressen, Baden und Medizin mit ihrem
     Bild, Spielen und Sauber machen mit dem normalen Zustand); danach läuft das Tier nach `Home`
     zurück. Eine Ablehnung bleibt in `Home` und zeigt etwa 2 s das Kopfschütteln mit dem Symbol des
     Grundes. Während des Ergebnisses, auch auf dem Hinweg, tun die Tasten nichts; auf dem Heimweg
     wirken sie. Beim Sauber machen liegen die Häufchen noch, wenn das Tier hinausgeht, und sind
     weg, wenn es zurückkommt ([[arch_spielablauf#Aktionen mit den Tasten]]). Ohne Aktion schickt
     der Debug-Befehl `room <name>` das Tier in ein Zimmer ([[#Zimmer und Display per Befehl prüfen]]).
   - Ruhezeit: Nach `APP_IDLE_TIMEOUT_S` Sekunden ohne Taste und ohne serielle Zeile
     (Testwert 20 s) geht das Display aus, das Gerät schläft. Eine Taste weckt es (der Druck
     tut sonst nichts), ebenso eine Zeile über die serielle Schnittstelle (`wake`); danach
     zeigt das Display das Zimmer mit dem inzwischen weitergelaufenen Tier (die Spielminuten
     des Schlafs sind nachgerechnet, Log `game: catch-up …`).
   - Am Ende (Geist oder Engel) führt L und R zusammen 5 s gehalten zurück zur Ei-Auswahl.
   - Jeder Druck mit Wirkung und jeder Schritt schreibt genau eine Zeile `ui: …` bzw.
     `game: …` ins Log; bleibt sie aus, stimmt die Zuordnung der Pins nicht
     ([[arch_hardware#Pinbelegung]]). Die Status-Icons sind LUXEL-Platzhalter.
5. **Log lesen** (nur lesend, der Monitor muss laufen; Agenten dürfen das):
   `.\tools\ps\dbgmon.ps1 lines --grep "game:|ui:|power:|alive" --last 50`. Erwartet:
   beim Start `game: PoC 3 started, screen=EGG_CAT idle=<n> s speed=1 start=<hh:mm> seed=<n>`,
   nach jedem Druck bzw. Ereignis des Kerns eine `ui: …`- bzw. `game: …`-Zeile und jede Sekunde
   `alive #<n> screen=… pet=… min=… clock=… speed=… hp=… satt=… fit=… spass=… hyg=… poo=…
   current_room=… shown_room=… in_transit=… frames=… max_frame_us=… heap=…` (die Spielwerte, solange
   ein Leben läuft); `heap` bleibt über den Betrieb stabil, `max_frame_us` ist der längste Bildtakt
   der letzten Sekunde. Den Weg des Tieres zeigen `game: current_room=<name>` und
   `game: arrived current_room=<name>`; zwischen beiden Zeilen läuft das Tier.
   - Weitere Zeilen zum Start: `.\tools\ps\dbgmon.ps1 lines --grep "heap|display:|buttons:" --last 20`.
     Warnungen und Fehler: `.\tools\ps\dbgmon.ps1 lines --session current --level warn`.
6. Bleibt das Display schwarz: Im Log steht `display: init failed …` (Fehler) und
   `game: display not ready …` (Warnung); GPIO2 (DC) ist ein Strapping-Pin und der
   erste Verdächtige, wenn das Flashen nicht startet ([[arch_hardware]]).

#### Tasten per Befehl drücken

Statt der echten Tasten drückt die serielle Konsole virtuelle (gleicher Weg, die App
sieht keinen Unterschied; Syntax und Grenzen: [[spec_state_machine#Virtuelle Tasten]]).
Der Nutzer sendet sie über ein Terminal oder `dbgmon send` ([[arch_firmware#Konsole]]):

- Druck: `.\tools\ps\dbgmon.ps1 send ">R"` (ebenso `">L"`, `">M"`); das Zeichen `>`
  in Anführungszeichen setzen, sonst deutet es die Shell als Umleitung.
- Halten: `.\tools\ps\dbgmon.ps1 send ">L+R 5s"` (Reset im Geist-Zustand), `">M 6s"`.
- Im Log antworten `command: press R` bzw. `command: hold L+R 5000 ms` und danach die
  `ui:`-Zeile; ein Syntaxfehler antwortet `> err button: Aufruf …`.
- Schläft das Gerät, weckt eine Zeile über die serielle Schnittstelle: `.\tools\ps\dbgmon.ps1
  send "wake"`. Die ersten Zeichen gehen beim Wecken verloren; `wake` tut selbst nichts, danach
  kommen die echten Befehle ([[arch_spielablauf#Ruhezustand und Light Sleep]]).

#### Zimmer und Display per Befehl prüfen

Zwei Debug-Befehle der Firmware ([[arch_firmware#Konsole]]); der Nutzer sendet sie wie die Tasten
(`.\tools\ps\dbgmon.ps1 send "room kitchen"`):

- `room <playroom|kitchen|home|utility|bathroom|sickroom>` schickt das Tier in ein Zimmer, ohne
  dass das Spiel etwas tut; `room auto` gibt die Entscheidung dem Spiel zurück, `room` allein zeigt
  den Stand (`> ok room=<name|auto> current_room=<Spiel> shown=<gezeichnet> in_transit=<0|1>`).
  So lassen sich alle Wege in beide Richtungen ansehen.
- `disp` ist die Diagnose, wenn das Display nach dem Light Sleep dunkel bleibt: `disp` loggt Pins,
  Pad-Register und SPI-Zustand, `disp bl 0|1` schaltet das Licht, `disp fill w|k|r|g|b` füllt den
  Bildschirm in einer Farbe, `disp reinit` baut das Panel neu auf, `disp oe` und `disp spi` setzen
  Pads zurück ([[arch_display#Diagnose des dunklen Displays]]).

#### Automatischer Test des Spielablaufs

`.\tools\ps\test-poc3.ps1` fährt den Ablauf selbst durch und prüft jeden Schritt am
Log des Boards (nur über den Wrapper `tools/ps/dbgmon.ps1`, es öffnet keinen COM-Port).
Es **sendet ans Board**, deshalb startet es der Nutzer.

Voraussetzungen: debugMonitor läuft, die Firmware ist geflasht, das Board gehört dem
Projekt (`board: own`) und ist verbunden.

Die Spielzeit läuft in Echtzeit mal Faktor ([[arch_spielablauf#Spielzeit]]). Der Test hält sie für
die Vergleiche an (`time speed 0`), damit keine Echtzeit-Minute die Zahlen stört; das Leben beginnt
mit den Konstanten aus `h/app_config.h` (Startuhrzeit 10:00, Seed 1).

Geprüft wird, in dieser Reihenfolge (jeder Schritt druckt OK oder FEHLER):

1. Handshake mit dem debugMonitor, Marke `test poc3 start`.
2. `wake` (ein schlafendes Board verschluckt die erste Zeile), dann Neustart (`reboot`, Startzeile
   `game: PoC 3 started, screen=EGG_CAT idle=<n> s speed=1 start=<hh:mm> seed=<n>`).
3. Einmal durch alle Eier (`>R` dreimal), das Kätzchen-Ei wählen (`>M`: `ui: M -> ROOM pet=CAT_EGG`,
   `game: life start species=cat seed=1 clock=10:00 speed=1`).
4. `time speed 0`, `time speed` zeigt den Wert, ein ungültiger Wert ist ein Fehler, ein unbekannter
   Befehl antwortet `> err command: unbekannt (<n> Zeichen)` ohne Echo, `help` endet mit den
   Firmware-Zeilen.
5. **Vergleich mit dem Simulator:** dieselbe Befehlsliste geht an das Board und an
   `pflege_sim --console` (mit den Standardwerten des Schemas, also dem Balancing des Geräts);
   alle Antwortzeilen (`> ok …`, `> err …`) müssen Bit für Bit gleich sein (`fmt exakt`).
6. Das Bild folgt dem Kern (Spielzeit steht): Schlüpfen (`CAT_EGG_HATCH`, 2,1 s später
   `CAT_BABY_NORMAL`), Hunger (`CAT_BABY_HUNGRY`), satt (`CAT_BABY_NORMAL`), Licht aus in der Nacht
   (`game: lamp=off`, `CAT_BABY_SLEEPING`, `game: window -> night`).
7. Echtzeit mit Faktor: `time speed 60`, rund 5 s später ist die Spielminute um die vergangenen
   Sekunden vorgerückt (±1,6); die `alive`-Zeile zeigt die Spielwerte; dann `time speed 12`.
8. Ruhezeit (`ui: idle -> DISPLAY_OFF`, `power: sleep`), Schlaf, Wecken über die serielle
   Schnittstelle (`wake`: `power: wake … (uart)`, `game: catch-up <s> s, <n> min -> …` mit
   `n = Sekunden / 5` (±2), `ui: wake -> ROOM`); die Zeitstempel des Boards müssen im Schlaf
   weiterlaufen (Vergleich mit der Uhr des Rechners).
9. Echtzeit-Minuten und Nachberechnung gegen den Simulator: derselbe Verlauf plus `time warp <n>`
   im Simulator muss denselben `get`-Stand ergeben wie das Board nach dem Wecken.
10. Ende: `time warp 7d` ohne Pflege → `game: pet=CAT_GHOST (PET_DEAD_GHOST)`; Reset (`>L+R 5s`:
    `ui: L+R 5s -> EGG_CAT (reset)`), wieder einmal durch alle Eier.
11. `time speed 1` stellt den Faktor 1 wieder her (auch nach einem Abbruch des Laufs, mit
    `wake` davor); keine Warnungen oder Fehler des Boards seit dem Start (die `> err`-Antworten
    sind Info-Zeilen).

`-SimOnly` fährt nur die Simulator-Hälfte (kein Board, kein debugMonitor): Sie baut und startet
`pflege_sim --console`, druckt die Antworten auf die Befehlsliste und prüft, dass jeder Befehl genau
eine Antwortzeile bekommt. Der Test dauert einige Minuten.

| Parameter | Bedeutung |
|---|---|
| `-NoReboot` | Neustart überspringen; die Firmware muss dann auf der Ei-Auswahl `EGG_CAT` ohne Tier stehen (Ruhezeit, Startuhrzeit und Seed stehen dann nicht im Log: `-IdleS`, `-ExpectClock`, `-ExpectSeed`) |
| `-IdleS` | Ruhezeit der Firmware in Sekunden, nur mit `-NoReboot` (Standard 20) |
| `-ExpectClock` | Startuhrzeit der Firmware (`APP_GAME_START_CLOCK`), nur mit `-NoReboot` (Standard `10:00`) |
| `-ExpectSeed` | Seed der Firmware (`APP_GAME_SEED`), nur mit `-NoReboot` (Standard `1`) |
| `-SleepWaitS` | Sekunden, die das Gerät vor dem Wecken schläft (Standard 30) |
| `-BootTimeoutS` | Wartezeit auf die Startzeile nach dem Neustart (Standard 20 s) |
| `-StepTimeoutS` | Wartezeit auf die Antwort eines Befehls (Standard 3 s) |
| `-OverlayToleranceMs` | erlaubte Abweichung der Zeitstempel von der Länge des Schlüpf-Bildes (Standard 600) |
| `-IdleToleranceMs` | erlaubte Abweichung von Ruhezeit und Haltezeit (Standard 500) |
| `-ClockToleranceMs` | erlaubte Abweichung der Zeitstempel des Boards von der Uhr des Rechners über den Schlaf (Standard 3000) |
| `-SimExe` | der Simulator; Standard: `bazel-bin\tools\sim\pflege_sim.exe`, das Skript baut ihn |
| `-SimOnly` | nur die Simulator-Hälfte (s. o.) |

Exit-Code: 0 = bestanden, 1 = ein Schritt fehlgeschlagen (die Ausgabe nennt ihn), 2 =
debugMonitor nicht erreichbar oder Board nicht `own`/verbunden (es wurde nichts gesendet).

#### Automatischer Test der Pflege mit den Tasten (Test PoC 4)

`.\tools\ps\test-poc4.ps1` pflegt das Tier mit den (virtuellen) Tasten `>M`, `>R`, `>L` und prüft
Ergebnisse samt Zimmer (jede Aktion geht ins richtige Zimmer, das Ergebnis läuft ab der Ankunft,
Ablehnungen bleiben in `Home`, die Häufchen verschwinden erst, wenn `Home` nicht mehr gezeichnet
wird), Ablehnungen mit Symbol, Licht (jederzeit schaltbar), ein schlafendes Tier (eine ausgeführte
Reinigung weckt und geht nach `Utility`, ohne Häufchen bleibt sie stumm und weckt nicht, eine
abgelehnte Fütterung weckt, `woke=1`) und den Spielkern am Log des Boards (nur über den
Wrapper `tools/ps/dbgmon.ps1`, kein COM-Port). Es **sendet ans Board**, deshalb startet es der
Nutzer. Voraussetzungen: debugMonitor läuft, die Firmware ist geflasht (mit den Debug-Zeilen im
Log: Debug-Ebene ist eingebaut), das Board gehört dem Projekt (`board: own`) und ist verbunden;
Startuhrzeit und Seed in `h/app_config.h` müssen feste Werte sein. Der Test dauert etwa 1,5 bis 3
Minuten.

Die Spielzeit steht still (`time speed 0`), jede Spielminute kommt mit `time warp`; die
Ergebnisse laufen in Echtzeit: Der Weg ins Zimmer hat keine feste Dauer (er dauert einige Sekunden),
das Skript wartet bis `-WalkTimeoutS` darauf und misst das Ergebnis ab der Zeile
`game: arrived current_room=<zimmer>`. An Prüfpunkten wird der Zustand des Boards (`get`, `fmt exakt`)
Bit für Bit mit `pflege_sim --console` verglichen, das dasselbe Leben als Folge von `act …` bekommt
(auch `act blick` je Druck, `act sauber` je Häufchen). Die Blicke zählt der Test über die
Debug-Zeile `game: look` (mit der Standard-Balance verändert ein Blick keinen Wert). Eine Taste
während eines Ergebnis-Bildes muss die Debug-Zeile `ui: <Taste> ignored in RESULT` hinterlassen.
Der Einzeldruck beim Loslassen (F10) wird hier nicht geprüft: Virtuelle Tasten sind sofortige
Drücke; er ist Teil des PC-Simulators (`tools/pcsim/scripts/poc4.txt`, [[howto_pcsim]]) und der
Fachtests in `//tools/fw:test`.

| Parameter | Bedeutung |
|---|---|
| `-NoReboot` | Neustart überspringen; die Firmware muss dann auf der Ei-Auswahl `EGG_CAT` ohne Tier stehen |
| `-BootTimeoutS` | Wartezeit auf die Startzeile nach dem Neustart (Standard 20 s) |
| `-StepTimeoutS` | Wartezeit auf die Antwort eines Befehls (Standard 3 s) |
| `-OverlayToleranceMs` | erlaubte Abweichung der Zeitstempel von der Länge eines Ergebnisses bzw. des Schlüpf-Bildes (Standard 600) |
| `-WalkTimeoutS` | Sekunden, die das Skript auf den Weg des Tieres in ein Zimmer oder heim wartet (Standard 15) |
| `-SimExe` | der Simulator; Standard: `bazel-bin\tools\sim\pflege_sim.exe`, das Skript baut ihn |
| `-SimOnly` | nur die Simulator-Hälfte: der ganze Ablauf ohne Board und ohne debugMonitor, nichts wird gesendet |
| `-TraceFile` | hängt je gesendetem Befehl (`S <text>`) und je erwarteter Log-Zeile (`W <regex>`) eine Zeile an, in der Reihenfolge des Ablaufs |

Exit-Code: 0 = bestanden, 1 = ein Schritt fehlgeschlagen (die Ausgabe nennt ihn), 2 =
debugMonitor nicht erreichbar oder Board nicht `own`/verbunden (es wurde nichts gesendet).

### Zeit prüfen und die RTC stellen

Die Firmware liest die Zeit aus der RTC (DS3231); nur wenn sie fehlt oder ungültig ist,
holt sie die Zeit per NTP über WLAN ([[arch_worldtime]]). Befehle schickt der Nutzer
über ein Terminal oder `dbgmon send` ([[arch_firmware#Konsole]]).

1. Beim Start steht eine Zeile `time: boot sync: quality=<rtc|ntp|retained|none> …`; in
   jeder `alive`-Zeile stehen `utc=`, `local=` und `tq=` ([[arch_firmware#Log-Zeilen]]).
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

### WLAN-Zugangsdaten eingeben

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

`dbgmon send` berührt den Port und startet der Nutzer ([[#Voraussetzungen]]).

### debugMonitor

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
   ([[#Flashen]]); `--local` erzwingt den Weg mit eigenem esptool.

### Port festlegen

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
  RTC stecken und stellen ([[#Zeit prüfen und die RTC stellen]]) oder WLAN ausschalten
  ([[howto_setup#WLAN ein- oder ausschalten]]).
- **Bazel bricht mit „APP_WLAN_STATUS has the invalid value" ab:** `APP_WLAN_STATUS` in
  `.env.local.ps1` auf `enabled` oder `disabled` setzen (oder `setup.ps1 -WlanStatus …`)
  und eine neue Sitzung starten.
