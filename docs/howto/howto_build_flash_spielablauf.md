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
   - Zimmer: Das Tier lebt nach den Regeln des Spielkerns mit dem Zeitfaktor `APP_GAME_SPEED` aus
     `h/app_config.h` (1 = Echtzeit); die Stufendauern sind lang.
     `time speed <n>` stellt bis zum Neustart einen anderen Faktor ein (z. B. 5 zum Ausprobieren), `time warp <dauer>` rechnet Spielminuten ohne
     Wartezeit, `act …` pflegt das Tier über die Konsole ([[arch_firmware_konsole]]). Das Schlüpfen und die
     Entwicklung zeigen eine Animation, die endet, sobald die Anzeige sie als fertig meldet; Schlaf, Krankheit, Mangel, Häufchen (höchstens 2
     im Bild), Lampe und Fenster (Tag/Nacht nach der Uhr des Spiels, Start 10:00) folgen dem
     Kern. Der Ablauf geht auch in Menü und Status-Ansicht weiter.
   - Zimmer, solange das Tier lebt: L öffnet die Status-Ansicht (vier Balken mit Icon und
     Prozent, die echten Werte des Kerns, das Thermometer nur beim kranken Tier, daneben ein grünes Plus, solange
     die Medizin wirkt; jede Taste führt zurück), M das
     Aktionsmenü mit sieben Einträgen (großes Icon mit Name, R blättert weiter, L zurück; M auf einem
     Eintrag führt die Aktion aus und ins Zimmer, auf „Zurück“ nur ins Zimmer). Zählt ein Druck erst
     beim Loslassen der Taste ([[spec_state_machine_screens#Halte-Erkenner]]). R schaltet das Licht
     (jederzeit, auch im Ei, ohne Ergebnis-Bild). „Füttern“ öffnet das Futter-Menü (Mahlzeit der Tierart,
     Kuchen, Zurück; es öffnet auf der Mahlzeit, „Zurück“ führt ins Aktionsmenü auf „Füttern“), „Betreuung“
     die Rückfrage „Wirklich abgeben?“ (öffnet auf „Nein“). Jede der Aktionen Spielen, Füttern (Mahlzeit
     oder Kuchen), Sauber machen, Baden, Medizin schickt das Tier in ihr Zimmer: Es geht aus dem Bild, das Zimmer
     wechselt (`Playroom`, `Kitchen`, `Utility`, `Bathroom`, `Sickroom`), das Tier kommt herein. Ab
     der Ankunft zeigt das Zimmer etwa 5 s das Ergebnis (Fressen, Baden, Medizin und Spielen mit ihrem
     Bild, Sauber machen mit dem normalen Zustand; bei Spielen läuft vorher die Runde, nächster Punkt); danach läuft das Tier an seinen
     Ruheort zurück (`Home`). Eine Ablehnung schickt das Tier ebenso in das Zimmer der Aktion und zeigt dort ab der Ankunft
     etwa 2 s das Kopfschütteln mit dem Symbol des Grundes; danach läuft es zurück. Im Ei sowie bei
     Licht und Betreuung bleibt die Ablehnung am Ruheort. Während des Ergebnisses, auch auf dem Hinweg, tun die Tasten nichts; auf dem Rückweg
     wirken sie. Beim Sauber machen liegen die Häufchen noch, wenn das Tier hinausgeht, und sind
     weg, wenn es zurückkommt ([[arch_spielablauf#Aktionen mit den Tasten]]). Ohne Aktion schickt
     der Debug-Befehl `room <name>` das Tier in ein Zimmer ([[#Zimmer und Display per Befehl prüfen]]).
   - Medizin: Solange sie wirkt, ist der Ruheort das `Sickroom` statt `Home`, und grüne Plus-Zeichen steigen um
     das Tier auf; schläft es dort beim Ende der Wirkung, bleibt es bis zum Aufwachen.
   - Spielen: Ist das Tier im Playroom angekommen, beginnt die Runde eines Minispiels
     ([[arch_minigame]]): 3 s Titelbild, dann der Hindernislauf. L springt, R halten duckt, M halten bremst
     ([[spec_minigame#Hindernislauf]]). Danach 3 s Sterne, dann die Freude des Tieres und der Rückweg. Während
     der Runde bleibt das Display an und die Ruhezeit läuft nicht. Im Log stehen `game: play begin …`,
     `minigame: start …`, `minigame: result …`, `minigame: end reason=done …`, `game: play skill=…` und
     `game: act=play done … -> PET_HAPPY`. Ein Abbruch (`minigame stop`, oder das Display geht auf dem Hinweg
     aus) wird nicht verbucht.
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
   `.\tools\ps\dbgmon.ps1 lines --grep "game:|ui:|power:|health:|alive|minigame:" --last 50`. Erwartet:
   beim Start `game: started, screen=EGG_CAT idle=<n> s speed=<APP_GAME_SPEED> start=<hh:mm> seed=<n>` samt den
   Zeilen `game: level=…` und `game: load …` zum Spielstand ([[arch_firmware_log]]),
   nach jedem Druck bzw. Ereignis des Kerns eine `ui: …`- bzw. `game: …`-Zeile und je Minute
   wacher Zeit eine Zeile `health: …`. Die Sekundenzeile kommt nur nach `alive on`:
   `alive #<n> screen=… pet=… min=… clock=… speed=… hp=… satt=… fit=… spass=… hyg=… poo=…
   current_room=… shown_room=… in_transit=… frames=… max_frame_us=… heap=…` (die Spielwerte, solange
   ein Leben läuft); `heap` bzw. `min_heap` bleibt über den Betrieb stabil, `max_frame_us` ist der
   längste Bildtakt der letzten Sekunde bzw. Minute. Den Weg des Tieres zeigen `game: current_room=<name>` und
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
- Das Halten einer einzelnen Taste zählt beim Loslassen als ein Druck, das einer Kombination nicht.
- Halten: `.\tools\ps\dbgmon.ps1 send ">L+R 5.2s"` (Grad-Ring auf dem Eulen-Ei), `">L+R 6.2s"`
  (Rückfrage zum Reset), `">M 6.2s"` (Reset bestätigen).
- Im Log antworten `command: press R` bzw. `command: hold L+R 5000 ms` und danach die
  `ui:`-Zeile; ein Syntaxfehler antwortet `> err button: Aufruf …`.
- Schläft das Gerät, weckt eine Zeile über die serielle Schnittstelle: `.\tools\ps\dbgmon.ps1
  send "wake"`. Die ersten Zeichen gehen beim Wecken verloren; `wake` tut selbst nichts, danach
  kommen die echten Befehle ([[arch_spielablauf#Ruhezustand und Light Sleep]]).

## Minispiel per Befehl prüfen

Ohne Tier und ohne Wertung ([[arch_firmware_konsole]]): `minigame run obstacle_run seed=7` startet eine
Runde, `minigame demo` lässt das Spiel selbst spielen, `minigame boxes on` zeigt die Trefferboxen,
`minigame stop` bricht ab. `minigame result 100` lässt den Menü-Eintrag Spielen ohne Runde sofort mit
diesem Ergebnis buchen (`real` stellt die Runde wieder ein).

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

## Automatischer Test am Gerät

Die Usecases laufen am Board mit `.\tools\ps\test.ps1 -Hil` (kurz) bzw. `-Hil -All` (alle);
Voraussetzungen, Aufrufe und Fehlerausgabe: [[howto_test]], Format und Katalog: [[spec_test]].
