---
type: howto
topic: build
status: aktuell
teil_von: howto_build_flash
---

# Spielablauf am Gerät prüfen

Teil von [[howto_build_flash]].

Die Firmware zeigt nach dem Start die Ei-Auswahl und führt von dort durch den
Spielablauf ([[arch_spielablauf#Spielablauf]], [[spec_state_machine]]).
Den Build und das Flashen startet der Nutzer, Agenten prüfen nur im Dry-Run.

1. `.\bz.ps1 build //...` muss grün sein; `.\bz.ps1 run //src:flash '--' --dry-run`
   zeigt die Schritte, ohne etwas zu ändern.
2. Der Nutzer flasht: `.\bz.ps1 run //src:flash` (Ablauf und Port: [[howto_build_flash#Flashen]]).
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
     Wartezeit, `act …` pflegt das Tier über die Konsole ([[arch_firmware_konsole]]). Das Schlüpfen und die
     Entwicklung zeigen eine Animation, die endet, sobald die Anzeige sie als fertig meldet; Schlaf, Krankheit, Mangel, Häufchen (höchstens 2
     im Bild), Lampe und Fenster (Tag/Nacht nach der Uhr des Spiels, Start 10:00) folgen dem
     Kern. Der Ablauf geht auch in Menü und Status-Ansicht weiter.
   - Zimmer, solange das Tier lebt: L öffnet die Status-Ansicht (vier Balken mit Icon und
     Prozent, die echten Werte des Kerns, das Thermometer nur beim kranken Tier; jede Taste führt zurück), M das
     Aktionsmenü mit sieben Einträgen (großes Icon mit Name, R blättert weiter, L zurück; M auf einem
     Eintrag führt die Aktion aus und ins Zimmer, auf „Zurück“ nur ins Zimmer). Zählt ein Druck erst
     beim Loslassen der Taste ([[spec_state_machine_screens#Halte-Erkenner]]). R schaltet das Licht
     (jederzeit, auch im Ei, ohne Ergebnis-Bild). „Füttern“ öffnet das Futter-Menü (Mahlzeit der Tierart,
     Kuchen, Zurück; es öffnet auf der Mahlzeit, „Zurück“ führt ins Aktionsmenü auf „Füttern“), „Betreuung“
     die Rückfrage „Wirklich abgeben?“ (öffnet auf „Nein“). Jede der Aktionen Spielen, Füttern (Mahlzeit
     oder Kuchen), Sauber machen, Baden, Medizin schickt das Tier in ihr Zimmer: Es geht aus dem Bild, das Zimmer
     wechselt (`Playroom`, `Kitchen`, `Utility`, `Bathroom`, `Sickroom`), das Tier kommt herein. Ab
     der Ankunft zeigt das Zimmer etwa 5 s das Ergebnis (Fressen, Baden, Medizin und Spielen mit ihrem
     Bild, Sauber machen mit dem normalen Zustand); danach läuft das Tier nach `Home`
     zurück. Eine Ablehnung schickt das Tier ebenso in das Zimmer der Aktion und zeigt dort ab der Ankunft
     etwa 2 s das Kopfschütteln mit dem Symbol des Grundes; danach läuft es nach `Home`. Im Ei sowie bei
     Licht und Betreuung bleibt die Ablehnung in `Home`. Während des Ergebnisses, auch auf dem Hinweg, tun die Tasten nichts; auf dem Heimweg
     wirken sie. Beim Sauber machen liegen die Häufchen noch, wenn das Tier hinausgeht, und sind
     weg, wenn es zurückkommt ([[arch_spielablauf#Aktionen mit den Tasten]]). Ohne Aktion schickt
     der Debug-Befehl `room <name>` das Tier in ein Zimmer ([[#Zimmer und Display per Befehl prüfen]]).
   - Betreuung: Nach „Ja“ geht das Tier durch die Tür hinaus, das Zimmer ist leer, an der Tür hängt ein
     Zettel, drei Punkte zeigen den Sperrcode. Dort zählen alle drei Tasten nur für den Code **L, R, M**;
     während das Tier durch die Tür geht, tun sie nichts. Der erste falsche Druck und der richtige Code vor
     der Mindestdauer zeigen 5 s die Box „Restzeit: hh:mm“; der richtige Code nach der Mindestdauer holt das Tier
     durch die Tür zurück. Nach der Höchstdauer kommt es von selbst. Ein Display aus in der Betreuung weckt
     wieder in die Szene (Code 0, der weckende Druck zählt nicht). Das Lebensende wartet in der Betreuung bis zur
     Rückkehr ([[arch_spielablauf#Futter-Menü und Betreuung]]).
   - Ruhezeit: Nach `APP_IDLE_TIMEOUT_S` Sekunden ohne Taste und ohne serielle Zeile
     (Testwert 20 s) geht das Display aus, das Gerät schläft. Eine Taste weckt es (der Druck
     tut sonst nichts), ebenso eine Zeile über die serielle Schnittstelle (`wake`); danach
     zeigt das Display das Zimmer mit dem inzwischen weitergelaufenen Tier (die Spielminuten
     des Schlafs sind nachgerechnet, Log `game: catch-up …`).
   - Reset (im Zimmer mit Tier, auch am Ende als Geist oder Engel): L und R zusammen 6 s halten (ab 1 s zeigt der
     Screen den Fortschritt), dann innerhalb von 10 s M 6 s halten; danach steht wieder die Ei-Auswahl. Ein kurzer
     Druck oder das Ablaufen der 10 s gibt die Rückfrage auf.
   - Grad: Auf dem Eulen-Ei öffnet L und R zusammen 5 s gehalten den Grad-Ring (L und R blättern, M übernimmt den
     Grad oder verlässt den Ring über „Zurück“). Das Symbol des Grades steht unten rechts in Ei-Auswahl und
     Status-Ansicht. Auf „Leicht“ hat das Aktionsmenü sechs Einträge, ohne Betreuung.
   - Spielstand: Ein Neustart setzt das laufende Leben fort, die Aus-Zeit wird nachgerechnet. Für einen frischen
     Start `save erase` senden und das Board zurücksetzen (nicht `reboot`, das schreibt das Leben wieder;
     [[arch_spielablauf_speicher]]).
   - Schlüpfen und Entwicklung warten, bis das Zimmer sichtbar und hell ist (Lampe oder Tag).
   - Jeder Druck mit Wirkung und jeder Schritt schreibt genau eine Zeile `ui: …` bzw.
     `game: …` ins Log; bleibt sie aus, stimmt die Zuordnung der Pins nicht
     ([[arch_hardware#Pinbelegung]]). Die Status-Icons sind LUXEL-Platzhalter.
5. **Log lesen** (nur lesend, der Monitor muss laufen; Agenten dürfen das):
   `.\tools\ps\dbgmon.ps1 lines --grep "game:|ui:|power:|alive" --last 50`. Erwartet:
   beim Start `game: PoC 3 started, screen=EGG_CAT idle=<n> s speed=1 start=<hh:mm> seed=<n>` samt den
   Zeilen `game: level=…` und `game: load …` zum Spielstand ([[arch_firmware_log]]),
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

## Tasten per Befehl drücken

Statt der echten Tasten drückt die serielle Konsole virtuelle (gleicher Weg, die App
sieht keinen Unterschied; Syntax und Grenzen: [[spec_state_machine_screens#Virtuelle Tasten]]).
Der Nutzer sendet sie über ein Terminal oder `dbgmon send` ([[arch_firmware_konsole]]):

- Druck: `.\tools\ps\dbgmon.ps1 send ">R"` (ebenso `">L"`, `">M"`); das Zeichen `>`
  in Anführungszeichen setzen, sonst deutet es die Shell als Umleitung.
- Halten: `.\tools\ps\dbgmon.ps1 send ">L+R 5.2s"` (Grad-Ring auf dem Eulen-Ei), `">L+R 6.2s"`
  (Rückfrage zum Reset), `">M 6.2s"` (Reset bestätigen).
- Im Log antworten `command: press R` bzw. `command: hold L+R 5000 ms` und danach die
  `ui:`-Zeile; ein Syntaxfehler antwortet `> err button: Aufruf …`.
- Schläft das Gerät, weckt eine Zeile über die serielle Schnittstelle: `.\tools\ps\dbgmon.ps1
  send "wake"`. Die ersten Zeichen gehen beim Wecken verloren; `wake` tut selbst nichts, danach
  kommen die echten Befehle ([[arch_spielablauf#Ruhezustand und Light Sleep]]).

## Zimmer und Display per Befehl prüfen

Zwei Debug-Befehle der Firmware ([[arch_firmware_konsole]]); der Nutzer sendet sie wie die Tasten
(`.\tools\ps\dbgmon.ps1 send "room kitchen"`):

- `room <playroom|kitchen|home|utility|bathroom|sickroom>` schickt das Tier in ein Zimmer, ohne
  dass das Spiel etwas tut; `room auto` gibt die Entscheidung dem Spiel zurück, `room` allein zeigt
  den Stand (`> ok room=<name|auto> current_room=<Spiel> shown=<gezeichnet> in_transit=<0|1>`).
  So lassen sich alle Wege in beide Richtungen ansehen.
- `disp` ist die Diagnose, wenn das Display nach dem Light Sleep dunkel bleibt: `disp` loggt Pins,
  Pad-Register und SPI-Zustand, `disp bl 0|1` schaltet das Licht, `disp fill w|k|r|g|b` füllt den
  Bildschirm in einer Farbe, `disp reinit` baut das Panel neu auf, `disp oe` und `disp spi` setzen
  Pads zurück ([[arch_display#Diagnose des dunklen Displays]]).

## Automatischer Test des Spielablaufs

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
2. `wake` (ein schlafendes Board verschluckt die erste Zeile), dann `save erase` und Reset des Boards
   durch den debugMonitor (ein `reboot` würde das laufende Leben wieder speichern); der Grad muss `Normal`
   sein (`game: level=0 (default|stored)`, `game: load none`, Startzeile
   `game: PoC 3 started, screen=EGG_CAT idle=<n> s speed=1 start=<hh:mm> seed=<n>`).
3. Einmal durch alle Eier (`>R` dreimal), das Kätzchen-Ei wählen (`>M`: `ui: M -> ROOM pet=CAT_EGG`,
   `game: life start species=cat seed=1 clock=10:00 speed=1`).
4. `time speed 0`, `time speed` zeigt den Wert, ein ungültiger Wert ist ein Fehler, ein unbekannter
   Befehl antwortet `> err command: unbekannt (<n> Zeichen)` ohne Echo, `help` endet mit den
   Firmware-Zeilen.
5. **Vergleich mit dem Simulator:** dieselbe Befehlsliste geht an das Board und an
   `pflege_sim --console` (mit den Standardwerten des Schemas, also dem Balancing des Geräts);
   alle Antwortzeilen (`> ok …`, `> err …`) müssen Bit für Bit gleich sein (`fmt exakt`).
6. Das Bild folgt dem Kern (Spielzeit steht): Schlüpfen (`CAT_EGG_HATCH`, danach `CAT_BABY_NORMAL`, sobald die
   Animation fertig ist; der Test erwartet das nach rund 2,1 s, Toleranz `-OverlayToleranceMs`), Hunger (`CAT_BABY_HUNGRY`), satt (`CAT_BABY_NORMAL`), Licht aus in der Nacht
   (`game: lamp=off`, `CAT_BABY_SLEEPING`, `game: window -> night`).
7. Echtzeit mit Faktor: `time speed 60`, rund 5 s später ist die Spielminute um die vergangenen
   Sekunden vorgerückt (±1,6); die `alive`-Zeile zeigt die Spielwerte; dann `time speed 12`.
8. Ruhezeit (`ui: idle -> DISPLAY_OFF`, `power: sleep`), Schlaf, Wecken über die serielle
   Schnittstelle (`wake`: `power: wake … (uart)`, `game: catch-up <s> s, <n> min -> …` mit
   `n = Sekunden / 5` (±2), `ui: wake -> ROOM`); die Zeitstempel des Boards müssen im Schlaf
   weiterlaufen (Vergleich mit der Uhr des Rechners).
9. Echtzeit-Minuten und Nachberechnung gegen den Simulator: derselbe Verlauf plus `time warp <n>`
   im Simulator muss denselben `get`-Stand ergeben wie das Board nach dem Wecken.
10. Ende: `time warp 7d` ohne Pflege → `game: pet=CAT_GHOST (PET_DEAD_GHOST)`; Reset (`>L+R 6s`:
    `ui: reset confirm`, `>M 6s`: `ui: M 6s -> EGG_CAT (reset)`), wieder einmal durch alle Eier.
11. `time speed 1` stellt den Faktor 1 wieder her (auch nach einem Abbruch des Laufs, mit
    `wake` davor); keine Warnungen oder Fehler des Boards seit dem Start (die `> err`-Antworten
    sind Info-Zeilen).

`-SimOnly` fährt nur die Simulator-Hälfte (kein Board, kein debugMonitor): Sie baut und startet
`pflege_sim --console`, druckt die Antworten auf die Befehlsliste und prüft, dass jeder Befehl genau
eine Antwortzeile bekommt. Der Test dauert einige Minuten.

| Parameter | Bedeutung |
|---|---|
| `-NoReboot` | `save erase` und Reset des Boards überspringen; die Firmware muss dann auf der Ei-Auswahl `EGG_CAT` ohne Tier stehen (Ruhezeit, Startuhrzeit und Seed stehen dann nicht im Log: `-IdleS`, `-ExpectClock`, `-ExpectSeed`) |
| `-IdleS` | Ruhezeit der Firmware in Sekunden, nur mit `-NoReboot` (Standard 20) |
| `-ExpectClock` | Startuhrzeit der Firmware (`APP_GAME_START_CLOCK`), nur mit `-NoReboot` (Standard `10:00`) |
| `-ExpectSeed` | Seed der Firmware (`APP_GAME_SEED`), nur mit `-NoReboot` (Standard `1`) |
| `-SleepWaitS` | Sekunden, die das Gerät vor dem Wecken schläft (Standard 30) |
| `-BootTimeoutS` | Wartezeit auf die Startzeilen nach dem Reset des Boards (Standard 20 s) |
| `-StepTimeoutS` | Wartezeit auf die Antwort eines Befehls (Standard 3 s) |
| `-OverlayToleranceMs` | erlaubte Abweichung der Zeitstempel von der Länge des Schlüpf-Bildes (Standard 600) |
| `-IdleToleranceMs` | erlaubte Abweichung von Ruhezeit und Haltezeit (Standard 500) |
| `-ClockToleranceMs` | erlaubte Abweichung der Zeitstempel des Boards von der Uhr des Rechners über den Schlaf (Standard 3000) |
| `-SimExe` | der Simulator; Standard: `bazel-bin\tools\sim\pflege_sim.exe`, das Skript baut ihn |
| `-SimOnly` | nur die Simulator-Hälfte (s. o.) |

Exit-Code: 0 = bestanden, 1 = ein Schritt fehlgeschlagen (die Ausgabe nennt ihn), 2 =
debugMonitor nicht erreichbar oder Board nicht `own`/verbunden (es wurde nichts gesendet).

## Automatischer Test der Pflege mit den Tasten (Test PoC 4)

`.\tools\ps\test-poc4.ps1` pflegt das Tier mit den (virtuellen) Tasten `>M`, `>R`, `>L` und prüft
Ergebnisse samt Zimmer (jede Aktion geht ins richtige Zimmer, das Ergebnis läuft ab der Ankunft,
auch eine Ablehnung, im Ei und beim Licht bleibt sie in `Home`; die Häufchen verschwinden erst, wenn `Home`
nicht mehr gezeichnet wird), Ablehnungen mit Symbol, Licht (jederzeit schaltbar), ein schlafendes Tier (eine ausgeführte
Reinigung weckt und geht nach `Utility`, ohne Häufchen bleibt sie stumm und weckt nicht, eine
abgelehnte Fütterung weckt, `woke=1`) und den Spielkern am Log des Boards (nur über den
Wrapper `tools/ps/dbgmon.ps1`, kein COM-Port). Es **sendet ans Board**, deshalb startet es der
Nutzer. Voraussetzungen: debugMonitor läuft, die Firmware ist geflasht (mit den Debug-Zeilen im
Log: Debug-Ebene ist eingebaut), das Board gehört dem Projekt (`board: own`) und ist verbunden;
Startuhrzeit und Seed in `h/app_config.h` müssen feste Werte sein. Der Test dauert etwa 1,5 bis 3
Minuten. Füttern geht über das Futter-Menü (M auf „Füttern“ öffnet es auf der Mahlzeit, ein zweites M
füttert); Spielen zeigt `PET_HAPPY`. Betreuung, Kuchen und Nacht prüft der Test PoC 5.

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
| `-NoReboot` | `save erase` und Reset des Boards überspringen; die Firmware muss dann auf der Ei-Auswahl `EGG_CAT` ohne Tier stehen |
| `-BootTimeoutS` | Wartezeit auf die Startzeilen nach dem Reset des Boards (Standard 20 s) |
| `-StepTimeoutS` | Wartezeit auf die Antwort eines Befehls (Standard 3 s) |
| `-OverlayToleranceMs` | erlaubte Abweichung der Zeitstempel von der Länge eines Ergebnisses bzw. des Schlüpf-Bildes (Standard 600) |
| `-WalkTimeoutS` | Sekunden, die das Skript auf den Weg des Tieres in ein Zimmer oder heim wartet (Standard 15) |
| `-SimExe` | der Simulator; Standard: `bazel-bin\tools\sim\pflege_sim.exe`, das Skript baut ihn |
| `-SimOnly` | nur die Simulator-Hälfte: der ganze Ablauf ohne Board und ohne debugMonitor, nichts wird gesendet |
| `-TraceFile` | hängt je gesendetem Befehl (`S <text>`) und je erwarteter Log-Zeile (`W <regex>`) eine Zeile an, in der Reihenfolge des Ablaufs |

Exit-Code: 0 = bestanden, 1 = ein Schritt fehlgeschlagen (die Ausgabe nennt ihn), 2 =
debugMonitor nicht erreichbar oder Board nicht `own`/verbunden (es wurde nichts gesendet).

## Automatischer Test von Futter-Menü, Betreuung und Nacht (Test PoC 5)

`.\tools\ps\test-poc5.ps1` ist wie der Test PoC 4 aufgebaut (virtuelle Tasten, Log des Boards nur über den
Wrapper `tools/ps/dbgmon.ps1`, Spielzeit steht, Minuten per `time warp`, Vergleich mit
`pflege_sim --console`) und **sendet ans Board**, deshalb startet es der Nutzer. Voraussetzungen wie beim Test
PoC 4. Geprüft wird in Schritten, jeder druckt OK oder FEHLER:

- Das Futter-Menü: die Mahlzeit je Art (Eule, Hund, Kätzchen), „Zurück“, die sieben Einträge des Aktionsmenüs.
- Der Kuchen: ausgeführt in der `Kitchen`, auch abgelehnt dort; abgelehnt wegen zu geringer HP (`cake_weak`, geht vor), wegen
  „satt“ (`full`) und beides zugleich; er weckt ein schlafendes Tier.
- Die Betreuung: die Rückfrage („Nein“, „Ja“), die Abgabe im Ei (abgelehnt), der Sperrcode (richtig nach der
  Mindestdauer holt ab; falscher Druck und richtiger Code davor zeigen die Restzeit-Box 5 s), Display aus in der
  Szene, ein Druck während des Wegs durch die Tür (`ui: <Taste> ignored (door walk)`, kein Schritt des Codes),
  Abgabe und Abholen über die Konsole (`by=console`), die Höchstdauer (`by=max`) und das Lebensende in der
  Betreuung (der Engel kommt erst nach der Rückkehr).
- Die Nacht (Leben ab 20:30): Lampe aus und an, Nachtschlaf, Fressen in der `Kitchen`, Abgabe eines
  schlafenden Tieres, Abholen nachts, Höchstdauer über die Nacht bis zum Morgen.

Der Test dauert rund 8 Minuten (dazu dreimal `-NightPauseS`). Die Anzeige selbst (Menüs, Zettel an der Tür, Punkte,
Box, gedimmtes Zimmer) prüft der Test nicht, sie ist für das Auge: Mit `-NightPauseS <n>` hält er an drei Stellen
der Nacht (Lampe aus, Lampe an, Betreuung) n Sekunden an, sagt in der Konsole, was zu sehen sein soll, und
schickt alle 10 s eine harmlose Zeile (`time`), damit das Display nicht ausgeht. Der Weg durch die Tür dauert
am Gerät nur kurz: Der Test schickt den Druck im Weg darum direkt hinter der auslösenden Taste.

| Parameter | Bedeutung |
|---|---|
| `-NoReboot` | `save erase` und Reset des Boards überspringen; die Firmware muss dann auf der Ei-Auswahl `EGG_CAT` ohne Tier stehen |
| `-BootTimeoutS`, `-StepTimeoutS` | Wartezeit auf die Startzeilen bzw. auf die Antwort eines Befehls (Standard 20 s bzw. 3 s) |
| `-OverlayToleranceMs` | erlaubte Abweichung der Zeitstempel von der Länge eines Ergebnisses bzw. des Schlüpf-Bildes (Standard 600) |
| `-WalkTimeoutS` | Sekunden, die das Skript auf den Weg des Tieres wartet (Standard 15) |
| `-NightPauseS` | Pause an den drei Stellen der Nacht zum Hinsehen, in Sekunden (Standard 0: keine Pause) |
| `-SimExe` | der Simulator; Standard: `bazel-bin\tools\sim\pflege_sim.exe`, das Skript baut ihn |
| `-SimOnly` | nur die Simulator-Hälfte: der ganze Ablauf ohne Board und ohne debugMonitor, nichts wird gesendet, keine Pause; prüft **kein Timing** (z. B. nicht den Druck im Weg durch die Tür) |
| `-TraceFile` | hängt je gesendetem Befehl und je erwarteter Log-Zeile eine Zeile an |

Exit-Code: 0 = bestanden, 1 = ein Schritt fehlgeschlagen, 2 = debugMonitor nicht erreichbar oder Board nicht
`own`/verbunden (es wurde nichts gesendet). Ohne Board läuft dieselbe Szene im PC-Simulator
(`tools/pcsim/scripts/poc5.txt`, [[howto_pcsim]]).

## Automatischer Test von Spielstand, Grad und Reset (Test PoC 6)

`.\tools\ps\test-poc6.ps1` prüft mit virtuellen Tasten und Konsolenbefehlen (nur über den Wrapper
`tools/ps/dbgmon.ps1`, kein COM-Port) und **sendet ans Board** (`send`, `reset`, `mark`), deshalb startet es der
Nutzer. Voraussetzungen wie beim Test PoC 4; `APP_GAME_START_CLOCK` und `APP_GAME_SEED` in
`h/app_config.h` müssen feste Werte sein. Der Test dauert etwa 5 Minuten, davon die echte Aus-Zeit (`-OffWaitS`).
Er beginnt mit `save erase` und Reset des Boards durch den debugMonitor und endet ohne Spielstand mit dem
Grad `Normal` (das erwarten die Tests PoC 4 und PoC 5). Die Spielzeit steht; nach jedem Boot läuft sie mit
Faktor 1, der Test sendet dann sofort `time speed 0`. Geprüft wird in Schritten:

- Sauberer Start (`game: load none`, Ei-Auswahl).
- Grad-Ring: auf dem Kätzchen-Ei passiert nichts, auf dem Eulen-Ei öffnet `>L+R 5.2s` ihn; alle fünf Einträge,
  „Zurück“ ändert nichts, `Leicht` wird übernommen (`ui: difficulty easy`, `game: level=4 chosen`).
- Leben auf `Leicht`: Speichern beim Lebensstart, Aktionsmenü mit sechs Einträgen, `act abgabe` abgelehnt.
- Neustart (`reboot`): derselbe Stand, Bit für Bit, ohne Aus-Zeit.
- Echte Aus-Zeit: `save now`, Display aus, warten, Reset des Boards; nachgerechnet werden 2 bis 3 Minuten.
- `time off 3h`: Ereignis `aus`, Spielminute und HP bleiben, Sättigung, Spaß und Hygiene sinken.
- Vorgemerkter Stufenwechsel: in der Status-Ansicht vorgemerkt, beim Zurückkehren ins Zimmer genau einmal
  gezeigt; ebenso über einen Neustart hinweg.
- Reset: Rückfrage mit einem kurzen Druck aufgegeben, dann durchgeführt; der Grad bleibt, `Normal` wird wieder
  gewählt, nach `reboot` kommt `game: load none`.
- Keine Warnungen oder Fehler des Boards seit dem Start.

An Prüfpunkten wird der Zustand des Boards (`get`) Bit für Bit mit `pflege_sim --console` verglichen, das
denselben Verlauf nachspielt. Ohne Board (`-SimOnly`) läuft die Simulator-Hälfte; danach startet der PC-Simulator
zweimal mit `tools/pcsim/scripts/poc6.txt` und `poc6_load.txt`, damit der zweite Start den Spielstand des ersten
findet ([[howto_pcsim]]).

| Parameter | Bedeutung |
|---|---|
| `-BootTimeoutS` | Wartezeit auf die Startzeilen nach `reboot` bzw. Reset des Boards (Standard 20 s) |
| `-StepTimeoutS` | Wartezeit auf die Antwort eines Befehls (Standard 3 s) |
| `-OffWaitS` | Sekunden, die das Board vor dem Reset in Ruhe bleibt (echte Aus-Zeit; Standard 160, `0` überspringt den Schritt) |
| `-SimExe` | der Simulator; Standard: `bazel-bin\tools\sim\pflege_sim.exe`, das Skript baut ihn |
| `-SimOnly` | nur die Simulator-Hälfte (s. o.) |
| `-TraceFile` | hängt je gesendetem Befehl und je erwarteter Log-Zeile eine Zeile an |

Exit-Code: 0 = bestanden, 1 = ein Schritt fehlgeschlagen, 2 = debugMonitor nicht erreichbar oder Board nicht
`own`/verbunden.
