---
type: tasten-diagramm
---
# Tasten-Diagramm

## Knoten

### START
- pos: -420, -520

Boot. Gibt es einen gültigen Spielstand (NVS,
Namespace game, Schlüssel save), wird er geladen
(Restore): das Tier ist da, der Bildschirm ist das
Zimmer, in der Betreuung DAYCARE (Code 0), bei
einem Lebensende das Zimmer mit Geist oder Engel;
der Kern rechnet die Zeit der Abwesenheit nach.
Sonst geht es zur Ei-Auswahl (kein Leben). Die
zuletzt gewählte Schwierigkeit (NVS game/level,
Standard Normal) gilt für jedes neue Ei; ein
geladenes Leben behält seine eigene.
Spielzeit = Echtzeit x Faktor; Faktor 1 nach
dem Boot, Konsole: time speed <n> (0 bis 1440,
0 = Pause). Die serielle Konsole besitzt das
Spiel: jede Zeile geht zuerst dorthin.
Tasten (F10): Ein Einzeldruck L, M oder R
zählt beim Loslassen, gleich wie lang, und nur,
wenn während des Griffs keine zweite Taste
unten war; ein L+R-Griff löst kein L und kein R
aus. Virtuelle Tasten (>M ...) sind sofort.
In der Runde eines Minispiels (PLAY_ROUND)
zählt ein Druck beim Drücken, und eine Taste
gilt, solange sie gehalten wird.
Jeder Druck zählt als Blick des Spielers
(Console::act blick), auch einer, der auf dem
Bildschirm nichts bewirkt, und der Druck, der das
Display weckt (nach dem Nachrechnen).

### EGG_CAT
- pos: -160, -520

Ring-Menü Ei-Auswahl: Kätzchen-Ei.
Startposition des Rings.

### EGG_DOG
- pos: 100, -520

Ring-Menü Ei-Auswahl: Hunde-Ei.

### EGG_OWL
- pos: 360, -520

Ring-Menü Ei-Auswahl: Eulen-Ei.
Nur hier öffnet L+R, 5 s gehalten, den Schwierigkeits-Ring
(verstecktes Menü, kein Hinweis am Bildschirm).

### ROOM
- pos: 100, -320

Zimmer (Default-Szene): Hintergrund, Fenster
mit Tag/Nacht (nach der Spieluhr, solange ein
Leben läuft), Lampe und Häufchen aus dem Kern,
rechts das Tier im Bild, das der Kern bestimmt
(Pet-Ebene). L: Status, M: Aktionsmenü,
R: Licht umschalten (jederzeit, Zustand des
Zimmers; keine Ablehnung, auch bei schlafendem Tier).
Alle drei nur, solange das Tier lebt: bei
Geist/Engel nur der Reset. Reset (auch bei
lebendem Tier): L+R 6 s halten fragt (RESET_CONFIRM),
ab 1 s Halten zeigt visu den Fortschrittsbalken
(setResetProgress). Der Timer
gameminute rechnet der Kern in jedem
Bildschirm weiter. Gibt das Tier in die
Betreuung, ist der Bildschirm nicht dieser,
sondern DAYCARE (Zimmer ohne Tier).

### STATUS
- pos: -420, -320

Status-Ansicht: vier Balken (HP, Satt,
Fitness, Spaß) mit Icon und Prozent aus dem
Kern (gerundet, 0 bis 100), Thermometer
bei krank (Flag des Kerns). Jede Taste:
zurück ins Zimmer.

### RESULT
- pos: 360, -320

Ergebnis nach einer Aktion mit den Tasten
(Overlay der Pet-Ebene): das Tier geht in das
Zimmer der Aktion (current_room: Spielen
Playroom, Füttern und Kuchen Kitchen, Sauber machen
Utility, Baden Bathroom, Medizin Sickroom; eine
Ablehnung bleibt in Home) und zeigt dort das Bild
der Aktion (Essen, Baden, Pille, Spielen: PET_HAPPY;
Sauber machen ohne eigenes Bild: das Tier sieht aus wie
sein Zustand) je 5 s, Kopfschütteln bei Ablehnung
2 s mit dem Symbol des Grundes oben rechts (32x32).
Die Zeit läuft erst ab der Ankunft des Tieres
im Zimmer (Log "game: arrived current_room=..."),
der Weg dorthin zählt nicht. Solange das Ergebnis
steht (auch auf dem Weg), tun L, M, R und
L+R-Halten nichts (sie zählen aber als Blick und
setzen die Ruhezeit zurück; Debug-Log "ui: <Taste>
ignored in RESULT"). Das Ergebnis läuft immer
vollständig. Schlupf, Entwicklung und Tod beenden
es früher. Danach (Event ResultDone) zurück ins
Zimmer, das die Mängel aus den aktuellen Werten
zeigt; das Tier geht auf dem Zimmer-Bildschirm
nach Home zurück (die Tasten wirken dort).

Beim Spielen ist der Screen schon beim Weg in den
Playroom RESULT und bleibt es durch die ganze
Runde (PLAY_WALK, PLAY_SPLASH, PLAY_ROUND,
PLAY_STARS sind Abschnitte davon, keine eigenen
Screens); die Freude nach der Runde ist dieses
Ergebnis.

Zweite Art: die Restzeit-Box der Betreuung
(Overlay DaycareInfo, 5 s, Zimmer Home, ohne
Tier-Bild): "Restzeit: hh:mm" mit der Spielzeit
bis zur Heimkehr (Pet::daycareMinutesToReturn),
nach einem falschen Code oder dem richtigen Code
vor der Mindestdauer. Die Tasten tun auch hier
nichts; danach (ResultDone, in der Betreuung)
zurück in DAYCARE. Die Box zeigt visu
(showInfoBox).
Endet die Betreuung währenddessen (Höchstdauer,
Konsole), geht es direkt ins Zimmer.

### MENU_PLAY
- pos: -420, -120

Aktionsmenü (Ring aus sieben Einträgen, bei Leicht aus
sechs: ohne Betreuung): Spielen.
Startposition beim Öffnen.
Großes Icon mittig, Name, < >.
M wählt Spielen: Ist es erlaubt, geht das Tier in
den Playroom (PLAY_WALK), dort läuft die Runde
eines Minispiels, erst danach wird verbucht
(Geschick = Erfolg der Runde). Eine Ablehnung wie
bei jeder Aktion (Ergebnis in Home, keine Runde).
Mit festem Ergebnis (Konsole minigame result <n>)
wird sofort verbucht, ohne Runde.

### PLAY_WALK
- pos: 360, -920

Spielen, Abschnitt 1 von Screen RESULT: Das Tier
geht in den Playroom (Overlay PlayWalk, ohne eigene
Dauer); ein schlafendes Tier ist geweckt. Die Tasten
tun nichts (sie zählen als Blick). Log:
game: play begin woke=<0|1>. Bei der Ankunft beginnt
die Runde. Geht das Display vorher aus, ist die Aktion
abgebrochen und nicht verbucht (Log game: play
cancelled display off).

### PLAY_SPLASH
- pos: 620, -920

Spielen, Abschnitt 2: Titelbild des Minispiels, 3 s
(Spiel und Seed zufällig; Log minigame: start ...
mode=play). Tastendrücke zählen nicht. Ab hier läuft
kein Timer: keine Spielminuten, keine Ruhezeit, das
Display bleibt an.

### PLAY_ROUND
- pos: 880, -920

Spielen, Abschnitt 3: die Runde, derzeit der
Hindernislauf (höchstens 40 s). L springt, R halten
duckt, M halten bremst (die Figur fällt nach links
zurück). Kisten überspringen, unter Vögeln ducken,
Steinen ausweichen. Zwei Herzen: beim zweiten Treffer
endet der Lauf früher. Nach dem Ende steht 1,2 s die
Pose Sieg oder Niederlage.

### PLAY_STARS
- pos: 1140, -920

Spielen, Abschnitt 4: das Ergebnis in Sternen, 3 s
(unter 40 % ein Stern, unter 100 % zwei, 100 % drei).
Tastendrücke tun nichts. Danach wird verbucht (Log
game: play skill=<0-100>), die fälligen Spielminuten
werden nachgerechnet, der Spielstand gespeichert; das
Tier freut sich (PET_HAPPY) und geht heim.

### MENU_FEED
- pos: -160, -120

Aktionsmenü: Füttern.
M öffnet das Futter-Menü (Mahlzeit, Kuchen,
Zurück), noch keine Aktion.

### MENU_CLEAN
- pos: 100, -120

Aktionsmenü: Sauber machen.
M führt die Aktion aus (clean_all: alle
Häufchen auf einmal) und geht ins Zimmer; das
Tier geht in den Utility room (Ergebnis 5 s ab
Ankunft). Die Häufchen sieht man noch, bis das
Tier Home verlassen hat, bei der Rückkehr sind sie
weg. Ein schlafendes Tier wird davon geweckt.

### MENU_BATH
- pos: 360, -120

Aktionsmenü: Baden.
M führt die Aktion aus (bath) und geht ins Zimmer;
das Tier geht ins Bathroom (Ergebnis 5 s ab Ankunft).

### MENU_MEDICINE
- pos: 620, -120

Aktionsmenü: Medizin.
M führt die Aktion aus (medicine) und geht ins Zimmer;
das Tier geht ins Sickroom (Ergebnis 5 s ab Ankunft).

### MENU_DAYCARE
- pos: 880, -120

Aktionsmenü: Betreuung (zwischen Medizin und
Zurück; auf der Stufe Leicht gibt es den Eintrag nicht,
Medizin und Zurück sind dann Nachbarn; Bild bis zur Lieferung der Anzeige das
von MENU_BACK, dazu der Knotenname als Debug-Zeile).
M öffnet die Rückfrage (Abgeben?), noch keine
Aktion.

### MENU_BACK
- pos: 1140, -120

Aktionsmenü: Zurück ins Zimmer.
Keine Aktion.

### MENU_FOOD_MEAL
- pos: 880, -320

Futter-Menü (Ring aus drei Einträgen): Mahlzeit.
Startposition beim Öffnen. Welche Mahlzeit zu sehen
ist (Fisch oder Knochen), entscheidet die Anzeige
nach der Art, der Ring ist für alle gleich.
M führt die Aktion aus (feed) und geht ins
Zimmer; das Tier geht in die Kitchen (Ergebnis
Essen 5 s ab Ankunft; abgelehnt: satt, im Ei).

### MENU_FOOD_CAKE
- pos: 1140, -320

Futter-Menü: Kuchen.
M führt die Aktion aus (cake) und geht ins Zimmer;
das Tier geht in die Kitchen (Ergebnis Essen 5 s ab
Ankunft). Abgelehnt: zu schwach (HP unter dem
Schwellwert kuchen_ab_hp, Grund cake_weak, hat
Vorrang) oder satt (Grund full); ein Ergebnis mit
Symbol in Home. Ein schlafendes Tier wird auch von
der Ablehnung geweckt.

### MENU_FOOD_BACK
- pos: 1400, -320

Futter-Menü: Zurück.
M geht zurück ins Aktionsmenü auf Füttern,
keine Aktion.

### MENU_CONFIRM_NO
- pos: 880, -520

Rückfrage "Wirklich abgeben?" (Ring aus zwei
Einträgen): Nein. Startposition beim Öffnen.
M geht zurück ins Aktionsmenü auf Betreuung,
keine Aktion.

### MENU_CONFIRM_YES
- pos: 1140, -520

Rückfrage "Wirklich abgeben?": Ja.
M gibt das Tier in die Betreuung (act abgeben,
Log game: act=daycare_in done ...); abgelehnt nur
im Ei (Kreuz). Ein schlafendes Tier geht ebenfalls
(es schläft in der Betreuung weiter). Kein
Ergebnis-Bild; der Moduswechsel des Kerns
(Log game: daycare=in by=buttons) bringt den
Bildschirm nach DAYCARE.

### DAYCARE
- pos: 1400, -520

Betreuung: das Tier ist abgegeben, das Zimmer ist
leer (Anzeige: setDoorNote, Zettel an der Tür, Punkte
des Sperrcodes). Solange das Tier durch die Tür geht
(hinaus oder herein), tun L, M, R und L+R-Halten nichts
(sie zählen nur als Blick; Log ui: <Taste> ignored (door walk)).
Der Spielkern läuft weiter (Mindestdauer
betreuung.min_dauer 60 Spielminuten, Höchstdauer
betreuung.max_dauer 10 h; dann kommt das Tier von
selbst zurück). L, R, M gehen in den Sperrcode
L, R, M (Fortschritt 0 bis 3, Log
"ui: <Taste> -> DAYCARE code=<n>/3"). Der
vollständige Code holt das Tier ab (act abholen):
nach der Mindestdauer zurück ins Zimmer, davor
die Restzeit-Box (RESULT). Der erste falsche
Druck zeigt sofort die Restzeit-Box (Log
"ui: <Taste> -> DAYCARE code=0/3 wrong"), danach
steht der Code auf 0. Jeder Druck zählt als Blick.
Kein Reset durch L+R-Halten. Das Lebensende
wartet in der Betreuung: der Engel kommt erst im
ersten Minutenschritt nach der Heimkehr. Das
Licht (R) schaltet hier nicht, R zählt für den
Code; das automatische Licht um 08:00 wirkt weiter.
Nach der Ruhezeit geht das Display aus
(DISPLAY_OFF), das Wecken zeigt wieder DAYCARE
mit Code 0.

### DISPLAY_OFF
- pos: 620, -420

Display aus und Light Sleep nach der
Ruhezeit ohne Taste und ohne serielle Zeile
(Define APP_IDLE_TIMEOUT_S, PoC 20 s).
Weckt: jede Taste, serielle Eingabe,
weckende Timer. Der erste Tastendruck
weckt nur (das Loslassen der weckenden
Taste wird mit geschluckt, F10) und zählt
nach dem Nachrechnen als Blick; er zählt
nicht für den Sperrcode. Beim Wecken:
der Kern rechnet die Spielminuten der
geschlafenen Zeit nach (Log game: catch-up).
In der Betreuung weckt es nach DAYCARE (Code 0,
Log "ui: wake -> DAYCARE"); beginnt oder endet die
Betreuung bei ausgeschaltetem Display (Konsole,
Höchstdauer), merkt es sich das nur und bleibt aus.

### DIFF_EASY
- pos: -420, -720

Schwierigkeits-Ring (fünf Einträge): Leicht (Kernstufe 4,
visu Difficulty::Easy, Menü-Bild DIFF_EASY, bis zur Lieferung
ein Platzhalter aus vier Balken). Der Ring öffnet auf der
aktuell gültigen Stufe (sonst wäre es dieser Knoten nicht).
M übernimmt die Stufe: sie gilt für jedes spätere Ei und wird
in NVS (game/level) gespeichert (Log ui: difficulty easy),
dann zurück zur Ei-Auswahl auf der Eule.

### DIFF_NORMAL
- pos: -160, -720

Schwierigkeits-Ring: Normal (Kernstufe 0, Standard).

### DIFF_HARD
- pos: 100, -720

Schwierigkeits-Ring: Schwer (Kernstufe 1).

### DIFF_ULTRA
- pos: 360, -720

Schwierigkeits-Ring: Ultra (Kernstufe 2).

### DIFF_BACK
- pos: 620, -720

Schwierigkeits-Ring: Zurück (Menü-Bild MENU_BACK). M geht
zurück zur Ei-Auswahl auf der Eule, ohne etwas zu ändern.
Der Ring endet nur über M (Stufe oder Zurück) oder die Ruhezeit.

### RESET_CONFIRM
- pos: 620, -320

Rückfrage Reset (visu Screen::Reset): "Reset?" mit einem
Balken, der bei L+R-Halten (ab 1 s, Phase HoldLR) den Fortschritt
bis 6 s zeigt, danach 10 s lang die Restzeit zum Bestätigen
(Phase WaitM, Hinweis "Jetzt M halten") und beim M-Halten den
Fortschritt bis 6 s (Phase HoldM). Das Loslassen von M vor
den 6 s, jede andere Taste oder 10 s ohne M geben ins Zimmer
zurück (Log ui: reset cancelled released|button|timeout);
M 6 s halten setzt zurück (Log ui: reset confirm, ui: M 6s ->
EGG_CAT (reset), ui: reset done): Tier weg, Spielstand gelöscht, die
Schwierigkeit bleibt; das Loslassen von M danach wählt kein Ei.
Das Zimmer wird nur gefragt, wenn ein Tier da ist (lebend,
Geist oder Engel; nicht in der Betreuung, nicht in Menüs,
nicht im Ergebnis). Die Ruhezeit bricht ab (DISPLAY_OFF, Wecken
zeigt das Zimmer).

### NO_PET
- pos: -420, 120
- ebene: pet

Noch kein Tier (vor der Ei-Auswahl
und nach dem Reset). Es läuft kein
Minuten-Timer.

### PET_EGG
- pos: -160, 120
- ebene: pet

Ei liegt im Zimmer und wackelt.
Art = gewähltes Ei. Der Kern läuft in
Stufe 0 (Ei) und zählt die Brutzeit; vor
der ersten Spielminute ebenfalls Ei.
Bild-ID z. B. CAT_EGG.
Jede Pflege-Aktion wird abgelehnt (Ei bzw.
noch keine Spielminute), auch die Abgabe in die
Betreuung: das Ei bleibt stehen,
das Ergebnis-Bild zeigt etwa 2 s das Kreuz.
Das Licht darf auch im Ei geschaltet werden
(ab der ersten Spielminute).

### PET_EGG_HATCH
- pos: 100, 120
- ebene: pet

Schlüpf-Animation (LUXEL Hatching,
einmal, bis visu "Bild fertig" meldet): Overlay nach dem
Stufenwechsel 0 nach 1 des Kerns. Ein
laufendes Ergebnis-Bild wird ersetzt.
Danach gilt der Zustand nach der
Prioritätenliste (unten), meist PET_NORMAL.

### PET_NORMAL
- pos: 360, 120
- ebene: pet

Wach, nichts fehlt. Stufe BABY, CHILD,
TEEN, ADULT oder GRAND (Kernstufe 1 bis 5).
Bild-ID z. B. CAT_BABY_NORMAL.

Priorität (lookOf), höchste zuerst: 1. Kern
ohne Spielminute: Ei. 2. tot: Geist; Leben
zu Ende: Engel. 3. Overlay Schlüpfen.
4. Kern Stufe 0: Ei. 5. Overlay Entwicklung.
5b. Ergebnis-Bild einer Aktion (Essen, Baden,
Medizin, Spielen: PET_HAPPY, Ablehnen; Sauber machen hat
kein eigenes Bild, für es gilt die Liste ab 6, nur
das Zimmer ändert sich; die Restzeit-Box der
Betreuung ist ein Overlay ohne Tier-Bild: das Tier
wird wie wach abgebildet, Zimmer Home). 6. schläft
(Nachtschlaf oder Nickerchen): Schlafen.
7. krank. 8. Mangel Hunger, Müdigkeit,
Schmutz, Langeweile (in dieser Reihenfolge,
aus den aktuellen Werten, ab der mittleren
Zone unter 50). 9. sonst Normal.
Häufchen zeigt das Zimmer, nicht das Tier.
Die Betreuung ist kein Zustand des Tieres
(Zimmer leer ist Sache der Anzeige).
Die Wechsel zwischen den lebenden Zuständen
folgen dieser Liste und gehen auch direkt
von einem zum anderen; im Diagramm laufen
sie der Übersicht halber über PET_NORMAL.

### PET_DEAD_GHOST
- pos: 620, 120
- ebene: pet

Schlechtes Ende: Geist (Tier gestorben,
HP 0). Der Minuten-Timer stoppt. Ein laufendes
Ergebnis-Bild endet.

### PET_DEAD_ANGEL
- pos: 880, 120
- ebene: pet

Gutes Ende: Engel (Leben zu Ende). Der
Minuten-Timer stoppt. Ein laufendes
Ergebnis-Bild endet. In der Betreuung wartet das
Ende bis zum ersten Minutenschritt nach der
Heimkehr.

### PET_HUNGRY
- pos: -420, 320
- ebene: pet

Mangel Satt (mittlere Zone unter 50 oder
stark unter 20), aus den aktuellen Werten.

### PET_TIRED
- pos: -160, 320
- ebene: pet

Mangel Fitness (müde).

### PET_DIRTY
- pos: 100, 320
- ebene: pet

Mangel Hygiene (Schmutz).

### PET_BORED
- pos: 360, 320
- ebene: pet

Mangel Spaß (Langeweile).

### PET_SICK
- pos: 620, 320
- ebene: pet

Krank (Flag des Kerns).
Status zeigt das Thermometer.

### PET_SLEEPING
- pos: -420, 480
- ebene: pet

Schläft: Nachtschlaf oder Nickerchen
(Modus des Kerns). Höher als krank und
Mangel, aber unter dem Ergebnis-Bild: Füttern,
Kuchen, Baden, Spielen und Medizin wecken das
Tier (auch abgelehnt), das Bild zeigt, was
geschah. Sauber machen weckt, wenn es ausgeführt
wird (ein Häufchen liegt): das Tier ist dann wach
und geht in den Utility room (Kosten wie beim
Baden, nur einmal für alle Häufchen). Ohne Häufchen
wird es abgelehnt und weckt nicht: das Tier
schläft weiter, ohne Bild. Das Licht (R) weckt
nicht. Die Abgabe in die Betreuung weckt nicht:
das Tier schläft in der Betreuung weiter und ist
nach dem Abholen noch im selben Schlaf.

### PET_EVOLUTION
- pos: -160, 480
- ebene: pet

Entwicklung in die nächste Stufe (LUXEL
Evolving, einmal, bis visu "Bild fertig" meldet): Overlay
nach dem Stufenwechsel des Kerns. Ein
laufendes Ergebnis-Bild wird ersetzt. Kein
Overlay, solange das Tier in der Betreuung ist.

### PET_EATING
- pos: 100, 480
- ebene: pet

Ergebnis-Bild Essen (Overlay, 5 s Echtzeit ab der
Ankunft in der Kitchen): Füttern und Kuchen wirken
sofort beim Auswählen, das Bild zeigt nur, was
geschah. Die Spielminute rechnet
weiter. Danach zeigt das Zimmer den Zustand
aus den aktuellen Werten (kein veraltetes
"hungrig"). Log: game: act=feed|cake done woke=<0|1> -> PET_EATING.

### PET_BATH
- pos: 360, 480
- ebene: pet

Ergebnis-Bild Baden (Overlay, 5 s Echtzeit ab der
Ankunft im Bathroom).
Log: game: act=bath done woke=<0|1> -> PET_BATH.

### PET_MEDICINE
- pos: 620, 480
- ebene: pet

Ergebnis-Bild Medizin (Overlay, 5 s Echtzeit ab der
Ankunft im Sickroom).
Log: game: act=medicine done woke=<0|1> -> PET_MEDICINE.

### PET_REFUSE
- pos: 880, 480
- ebene: pet

Ergebnis-Bild Ablehnen (Overlay, 2 s Echtzeit, in
Home; läuft das Tier gerade heim, ab der Ankunft):
Kopfschütteln mit dem Symbol des Grundes.
Füttern satt: voller Bauch. Kuchen: schwach (HP
unter kuchen_ab_hp, hat Vorrang, Symbol schwach)
oder satt (voller Bauch). Spielen: schwach (HP),
müde (Fitness) oder Hunger (Satt). Baden: schon
sauber. Sauber machen: kein Häufchen. Medizin:
starker Mangel zeigt das Bedürfnis (Hunger,
Langeweile, Schmutz), "wirkt noch" die Uhr,
nicht krank kein Symbol. Das Licht lehnt nie ab.
Log: game: act=<aktion> refused=<grund>
symbol=<symbol>[ woke=1]. Bei schlafendem Tier
weckt die Ablehnung von Füttern, Kuchen, Baden,
Spielen und Medizin (das wache Tier schüttelt den
Kopf); die Ablehnung von Sauber machen (kein
Häufchen) weckt nicht und zeigt nichts (nur die
Log-Zeile). Abholen vor der Mindestdauer
(daycare_too_short) ist keine Ablehnung mit Bild:
es zeigt die Restzeit-Box (PET_DAYCARE_INFO).

### PET_DAYCARE_INFO
- pos: 1140, 480
- ebene: pet

Restzeit-Box der Betreuung (Overlay DaycareInfo,
5 s Echtzeit, Zimmer Home, ohne Tier-Bild): eine
zentrierte Box "Restzeit: hh:mm" mit der Spielzeit
bis zur Heimkehr (Pet::daycareMinutesToReturn),
nach einem falschen Code oder dem richtigen Code
vor der Mindestdauer. Log:
game: daycare info=wrong_code|too_short return_in=<hh:mm>.
Das Tier selbst bleibt wie wach (die Betreuung ist
kein Tier-Zustand).

### PET_HAPPY
- pos: 1400, 480
- ebene: pet

Ergebnis-Bild Spielen (Overlay, 5 s Echtzeit ab der
Ankunft im Playroom): das Tier spielt. Es folgt auf
die Runde eines Minispiels, mit festem Ergebnis
(minigame result <n>) direkt auf die Wahl im Menü.
Log: game: act=play done woke=<0|1> -> PET_HAPPY.

## Übergänge

| Quelle | Auslöser | Ziel | Beschreibung | Bedingung |
|---|---|---|---|---|
| START | - | EGG_CAT | kein Spielstand | |
| EGG_CAT | L | EGG_OWL | | |
| EGG_CAT | M | ROOM | Kätzchen-Ei gewählt: das Leben beginnt (Konstanten APP_GAME_SEED, APP_GAME_START_CLOCK), Event M | |
| EGG_CAT | R | EGG_DOG | | |
| EGG_CAT | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| EGG_CAT | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset beginnt ein Leben mit dem Ei unter dem Cursor | |
| EGG_DOG | L | EGG_CAT | | |
| EGG_DOG | M | ROOM | Hunde-Ei gewählt: das Leben beginnt | |
| EGG_DOG | R | EGG_OWL | | |
| EGG_DOG | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| EGG_DOG | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset beginnt ein Leben mit dem Ei unter dem Cursor | |
| EGG_OWL | L | EGG_DOG | | |
| EGG_OWL | M | ROOM | Eulen-Ei gewählt: das Leben beginnt | |
| EGG_OWL | R | EGG_CAT | | |
| EGG_OWL | L+R 5s | DIFF_EASY | Schwierigkeits-Ring öffnen (nur auf dem Eulen-Ei), Cursor auf der aktuellen Stufe; Log ui: L+R 5s -> DIFF_EASY | Stufe Leicht |
| EGG_OWL | L+R 5s | DIFF_NORMAL | Schwierigkeits-Ring öffnen, Cursor auf der aktuellen Stufe | Stufe Normal |
| EGG_OWL | L+R 5s | DIFF_HARD | Schwierigkeits-Ring öffnen, Cursor auf der aktuellen Stufe | Stufe Schwer |
| EGG_OWL | L+R 5s | DIFF_ULTRA | Schwierigkeits-Ring öffnen, Cursor auf der aktuellen Stufe | Stufe Ultra |
| EGG_OWL | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| EGG_OWL | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset beginnt ein Leben mit dem Ei unter dem Cursor | |
| ROOM | L | STATUS | Status-Ansicht | Pet ≠ PET_DEAD_GHOST, PET_DEAD_ANGEL |
| ROOM | M | MENU_PLAY | Aktionsmenü öffnen | Pet ≠ PET_DEAD_GHOST, PET_DEAD_ANGEL |
| ROOM | R | ROOM | Licht umschalten (Console::act licht): an und aus jederzeit, auch im Ei und bei schlafendem Tier (Log game: act=light_toggle done ... und game: lamp=...), kein Ergebnis-Bild; abgelehnt nur im Ei vor der ersten Spielminute: Ergebnis-Bild (Event ResultShown) mit Kreuz | Pet ≠ PET_DEAD_GHOST, PET_DEAD_ANGEL |
| ROOM | L+R 6s | RESET_CONFIRM | Reset-Rückfrage (Event HoldLRLong): gilt bei lebendem Tier und bei Geist/Engel; ab 1 s Halten zeigt visu den Fortschritt (Log ui: reset hold, Debug ui: reset progress ...); L+R 5 s allein (Event HoldLR) tut im Zimmer nichts; Log ui: L+R 6s -> RESET_CONFIRM | Tier vorhanden (Ei, lebend, Geist, Engel) |
| ROOM | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| ROOM | - | RESULT | Event ResultShown: eine Aktion mit den Tasten zeigt ein Ergebnis (Spielen mit festem Ergebnis, Essen, Sauber machen, Baden, Medizin oder Ablehnen); das Tier geht dazu in das Zimmer der Aktion (current_room: Playroom, Kitchen, Utility, Bathroom, Sickroom, sonst Home); Log ui: result -> RESULT | |
| ROOM | - | DAYCARE | Event DaycareStarted: der Spielkern wechselt in die Betreuung (Tasten, Konsole act abgeben; Log game: daycare=in by=buttons/console, ui: daycare in -> DAYCARE); Code 0 | |
| ROOM | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu (gleiche Art) | |
| RESULT | L | RESULT | ohne Wirkung (zählt als Blick; Debug-Log ui: L ignored in RESULT) | |
| RESULT | M | RESULT | ohne Wirkung (zählt als Blick; Debug-Log ui: M ignored in RESULT) | |
| RESULT | R | RESULT | ohne Wirkung (zählt als Blick; Debug-Log ui: R ignored in RESULT) | |
| RESULT | L+R 6s | RESULT | ohne Wirkung (zählt als Blick; auch in DAYCARE, den Menüs und der Ei-Auswahl keine Reset-Rückfrage) | |
| RESULT | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| RESULT | - | ROOM | Event ResultDone: das Ergebnis ist vorbei (5 s bzw. 2 s ab der Ankunft des Tieres im Zimmer der Aktion abgelaufen, danach geht es zurück nach Home; Schlupf, Entwicklung oder Tod ersetzt es); Log ui: result end -> ROOM | nicht in der Betreuung |
| RESULT | - | DAYCARE | Event ResultDone in der Betreuung: die Restzeit-Box (5 s) ist vorbei; Log ui: result end -> DAYCARE | in der Betreuung |
| RESULT | - | DAYCARE | Event DaycareStarted: der Spielkern wechselt in die Betreuung, ein laufendes Ergebnis endet | |
| RESULT | - | ROOM | Event DaycareEnded: die Betreuung endet (Höchstdauer, Konsole act abholen) während der Restzeit-Box; Log ui: daycare out -> ROOM | |
| RESULT | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| PLAY_WALK | L | PLAY_WALK | ohne Wirkung (zählt als Blick) | |
| PLAY_WALK | M | PLAY_WALK | ohne Wirkung (zählt als Blick) | |
| PLAY_WALK | R | PLAY_WALK | ohne Wirkung (zählt als Blick) | |
| PLAY_WALK | L+R 6s | PLAY_WALK | ohne Wirkung (keine Reset-Rückfrage) | |
| PLAY_WALK | - | PLAY_SPLASH | Das Tier ist im Playroom angekommen: die Runde beginnt (Log minigame: start ... mode=play) | mit Display |
| PLAY_WALK | - | RESULT | Ankunft ohne Display: keine Runde, die Aktion wird mit voll gelungenem Geschick verbucht, PET_HAPPY | ohne Display |
| PLAY_WALK | T 20s | DISPLAY_OFF | Ruhezeit unterwegs: die Aktion ist abgebrochen und nicht verbucht (Log game: play cancelled display off) | |
| PLAY_WALK | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben); nichts verbucht | |
| PLAY_WALK | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu; nichts verbucht | |
| PLAY_SPLASH | L | PLAY_SPLASH | ohne Wirkung | |
| PLAY_SPLASH | M | PLAY_SPLASH | ohne Wirkung | |
| PLAY_SPLASH | R | PLAY_SPLASH | ohne Wirkung | |
| PLAY_SPLASH | T 3s | PLAY_ROUND | Das Titelbild ist vorbei, der Lauf beginnt | |
| PLAY_SPLASH | - | ROOM | Konsolenbefehl minigame stop: Runde abgebrochen, nicht verbucht (Log game: play cancelled stop) | |
| PLAY_ROUND | L | PLAY_ROUND | Sprung | |
| PLAY_ROUND | M | PLAY_ROUND | bremsen, solange gehalten: die Figur fällt nach links zurück | |
| PLAY_ROUND | R | PLAY_ROUND | ducken, solange gehalten | |
| PLAY_ROUND | T 40s | PLAY_STARS | Lauf durchgehalten: Pose Sieg | |
| PLAY_ROUND | - | PLAY_STARS | Zweiter Treffer: der Lauf endet, Pose Niederlage | |
| PLAY_ROUND | - | ROOM | Konsolenbefehl minigame stop: Runde abgebrochen, nicht verbucht (Log game: play cancelled stop) | |
| PLAY_STARS | L | PLAY_STARS | ohne Wirkung | |
| PLAY_STARS | M | PLAY_STARS | ohne Wirkung | |
| PLAY_STARS | R | PLAY_STARS | ohne Wirkung | |
| PLAY_STARS | T 3s | RESULT | Sterne vorbei: Spielen wird mit dem Geschick der Runde verbucht (Log game: play skill=..., act=play done), Spielminuten nachgerechnet, Spielstand gespeichert, PET_HAPPY, dann Heimweg | |
| PLAY_STARS | - | ROOM | Konsolenbefehl minigame stop: Runde abgebrochen, nicht verbucht (Log game: play cancelled stop) | |
| STATUS | L | ROOM | | |
| STATUS | M | ROOM | | |
| STATUS | R | ROOM | | |
| STATUS | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| STATUS | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| STATUS | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_PLAY | L | MENU_BACK | | |
| MENU_PLAY | M | PLAY_WALK | Spielen (Console::check erlaubt es): das Tier geht in den Playroom, ein schlafendes Tier wird geweckt, noch nichts verbucht (Log game: play begin) | erlaubt, ohne festes Ergebnis |
| MENU_PLAY | M | ROOM | Abgelehnt (HP, Fitness oder Satt zu niedrig; im Ei): in Home das Ergebnis mit dem Grund, keine Runde. Mit festem Ergebnis (minigame result <n>): sofort verbucht, das Tier geht in den Playroom, 5 s ab Ankunft, PET_HAPPY | abgelehnt oder festes Ergebnis |
| MENU_PLAY | R | MENU_FEED | | |
| MENU_PLAY | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_PLAY | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_PLAY | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_FEED | L | MENU_PLAY | | |
| MENU_FEED | M | MENU_FOOD_MEAL | Futter-Menü öffnen (Cursor auf Mahlzeit), noch keine Aktion; Log ui: M -> MENU_FOOD_MEAL | |
| MENU_FEED | R | MENU_CLEAN | | |
| MENU_FEED | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_FEED | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_FEED | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_CLEAN | L | MENU_FEED | | |
| MENU_CLEAN | M | ROOM | Sauber machen (alle Häufchen auf einmal): das Tier geht in den Utility, 5 s ab Ankunft, kein eigenes Bild; die Häufchen gehen erst bei Ankunft weg (Log game: act=clean_all done ...); ein schlafendes Tier wird dadurch geweckt; ohne Häufchen abgelehnt (Symbol kein Häufchen in Home; im Ei Kreuz; bei schlafendem Tier still, es schläft weiter) | |
| MENU_CLEAN | R | MENU_BATH | | |
| MENU_CLEAN | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_CLEAN | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_CLEAN | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_BATH | L | MENU_CLEAN | | |
| MENU_BATH | M | ROOM | Baden (Console::act baden): das Tier geht ins Bathroom, Ergebnis Baden 5 s ab Ankunft; abgelehnt (sauber genug; im Ei) Ergebnis mit Symbol in Home | |
| MENU_BATH | R | MENU_MEDICINE | | |
| MENU_BATH | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_BATH | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_BATH | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_MEDICINE | L | MENU_BATH | | |
| MENU_MEDICINE | M | ROOM | Medizin (Console::act medizin): das Tier geht ins Sickroom, Ergebnis Pille 5 s ab Ankunft; abgelehnt (nicht krank, wirkt noch, starker Mangel; im Ei) Ergebnis mit Symbol bzw. nur Kopfschütteln in Home | |
| MENU_MEDICINE | R | MENU_DAYCARE | | Stufe nicht Leicht |
| MENU_MEDICINE | R | MENU_BACK | Auf Leicht gibt es keinen Eintrag Betreuung (sechs Einträge) | Stufe Leicht |
| MENU_MEDICINE | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_MEDICINE | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_MEDICINE | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_DAYCARE | L | MENU_MEDICINE | | |
| MENU_DAYCARE | M | MENU_CONFIRM_NO | Rückfrage öffnen (Cursor auf Nein), noch keine Aktion; Log ui: M -> MENU_CONFIRM_NO | |
| MENU_DAYCARE | R | MENU_BACK | | |
| MENU_DAYCARE | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_DAYCARE | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_DAYCARE | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_BACK | L | MENU_DAYCARE | | Stufe nicht Leicht |
| MENU_BACK | L | MENU_MEDICINE | Auf Leicht gibt es keinen Eintrag Betreuung (sechs Einträge) | Stufe Leicht |
| MENU_BACK | M | ROOM | Zurück | |
| MENU_BACK | R | MENU_PLAY | | |
| MENU_BACK | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_BACK | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_BACK | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_FOOD_MEAL | L | MENU_FOOD_BACK | | |
| MENU_FOOD_MEAL | M | ROOM | Füttern (Console::act fuettern): das Tier geht in die Kitchen, Ergebnis Essen 5 s ab Ankunft; abgelehnt (satt; im Ei) Ergebnis mit Symbol in Home; Log ui: M -> MENU_FOOD_MEAL -> ROOM | |
| MENU_FOOD_MEAL | R | MENU_FOOD_CAKE | | |
| MENU_FOOD_MEAL | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_FOOD_MEAL | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_FOOD_MEAL | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_FOOD_CAKE | L | MENU_FOOD_MEAL | | |
| MENU_FOOD_CAKE | M | ROOM | Kuchen (Console::act kuchen): das Tier geht in die Kitchen, Ergebnis Essen 5 s ab Ankunft; abgelehnt (schwach: HP unter kuchen_ab_hp, hat Vorrang; satt; im Ei) Ergebnis mit Symbol in Home; ein schlafendes Tier wird geweckt; Log ui: M -> MENU_FOOD_CAKE -> ROOM | |
| MENU_FOOD_CAKE | R | MENU_FOOD_BACK | | |
| MENU_FOOD_CAKE | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_FOOD_CAKE | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_FOOD_CAKE | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_FOOD_BACK | L | MENU_FOOD_CAKE | | |
| MENU_FOOD_BACK | M | MENU_FEED | Zurück ins Aktionsmenü auf Füttern, keine Aktion | |
| MENU_FOOD_BACK | R | MENU_FOOD_MEAL | | |
| MENU_FOOD_BACK | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_FOOD_BACK | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_FOOD_BACK | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_CONFIRM_NO | L | MENU_CONFIRM_YES | | |
| MENU_CONFIRM_NO | M | MENU_DAYCARE | Nein: zurück ins Aktionsmenü auf Betreuung, keine Aktion | |
| MENU_CONFIRM_NO | R | MENU_CONFIRM_YES | | |
| MENU_CONFIRM_NO | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_CONFIRM_NO | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_CONFIRM_NO | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_CONFIRM_YES | L | MENU_CONFIRM_NO | | |
| MENU_CONFIRM_YES | M | ROOM | Ja: Abgabe (Console::act abgeben, Log game: act=daycare_in done ...; im Ei abgelehnt mit Kreuz); kein Ergebnis-Bild; der Moduswechsel des Kerns folgt als Event DaycareStarted; Log ui: M -> MENU_CONFIRM_YES -> ROOM | |
| MENU_CONFIRM_YES | R | MENU_CONFIRM_NO | | |
| MENU_CONFIRM_YES | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_CONFIRM_YES | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben) | |
| MENU_CONFIRM_YES | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| DIFF_EASY | L | DIFF_BACK | | |
| DIFF_EASY | M | EGG_OWL | Stufe Leicht übernehmen (Event difficultyChosen): gilt für jedes spätere Ei, wird in NVS game/level gespeichert; Log ui: difficulty easy | |
| DIFF_EASY | R | DIFF_NORMAL | | |
| DIFF_EASY | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile; nichts wurde geändert | |
| DIFF_EASY | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset beginnt ein Leben (mit der gewählten Stufe) | |
| DIFF_NORMAL | L | DIFF_EASY | | |
| DIFF_NORMAL | M | EGG_OWL | Stufe Normal übernehmen; Log ui: difficulty normal | |
| DIFF_NORMAL | R | DIFF_HARD | | |
| DIFF_NORMAL | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile; nichts wurde geändert | |
| DIFF_NORMAL | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset beginnt ein Leben | |
| DIFF_HARD | L | DIFF_NORMAL | | |
| DIFF_HARD | M | EGG_OWL | Stufe Schwer übernehmen; Log ui: difficulty hard | |
| DIFF_HARD | R | DIFF_ULTRA | | |
| DIFF_HARD | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile; nichts wurde geändert | |
| DIFF_HARD | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset beginnt ein Leben | |
| DIFF_ULTRA | L | DIFF_HARD | | |
| DIFF_ULTRA | M | EGG_OWL | Stufe Ultra übernehmen; Log ui: difficulty ultra | |
| DIFF_ULTRA | R | DIFF_BACK | | |
| DIFF_ULTRA | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile; nichts wurde geändert | |
| DIFF_ULTRA | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset beginnt ein Leben | |
| DIFF_BACK | L | DIFF_ULTRA | | |
| DIFF_BACK | M | EGG_OWL | Zurück zur Ei-Auswahl auf der Eule, nichts geändert | |
| DIFF_BACK | R | DIFF_EASY | | |
| DIFF_BACK | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile; nichts wurde geändert | |
| DIFF_BACK | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset beginnt ein Leben | |
| RESET_CONFIRM | M 6s | EGG_CAT | Event HoldM: M 6 s halten setzt zurück (gameplay::stopLife, Spielstand gelöscht, Schwierigkeit bleibt); das Loslassen von M wird geschluckt (kein Ei gewählt); Log ui: reset confirm, ui: M 6s -> EGG_CAT (reset), ui: reset done | M innerhalb von 10 s nach der Frage gehalten |
| RESET_CONFIRM | L | ROOM | Abbruch durch eine andere Taste; Log ui: reset cancelled button | |
| RESET_CONFIRM | M | ROOM | Abbruch: M vor den 6 s losgelassen (ein kurzer Druck); Log ui: reset cancelled released | |
| RESET_CONFIRM | R | ROOM | Abbruch durch eine andere Taste; Log ui: reset cancelled button | |
| RESET_CONFIRM | T 10s | ROOM | Event ResetTimeout: 10 s ohne M-Halten (läuft das M-Halten schon, wird der Timeout ignoriert); Log ui: reset cancelled timeout | |
| RESET_CONFIRM | T 20s | DISPLAY_OFF | Ruhezeit: der Reset ist abgebrochen, das Wecken zeigt das Zimmer; Log ui: reset cancelled idle | |
| RESET_CONFIRM | - | DAYCARE | Event DaycareStarted: Betreuung durch die Konsole (act abgeben); Log ui: reset cancelled daycare | |
| RESET_CONFIRM | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset beginnt neu; Log ui: reset cancelled life | |
| DAYCARE | L | DAYCARE | Code-Schritt (Sperrcode L, R, M): richtig erhöht den Fortschritt, falsch zeigt sofort die Restzeit-Box und setzt den Code auf 0; Log ui: L -> DAYCARE code=<n>/3 | |
| DAYCARE | M | DAYCARE | Code-Schritt; der dritte richtige Druck holt das Tier ab (Console::act abholen): nach der Mindestdauer Event DaycareEnded, davor die Restzeit-Box (game: act=daycare_out refused=daycare_too_short symbol=none, game: daycare info=too_short ...); Log ui: M -> DAYCARE code=3/3 pickup | |
| DAYCARE | R | DAYCARE | Code-Schritt; Log ui: R -> DAYCARE code=<n>/3 | |
| DAYCARE | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile; der Code steht danach auf 0; Log ui: idle -> DISPLAY_OFF | |
| DAYCARE | - | RESULT | Event ResultShown: Restzeit-Box (Overlay DaycareInfo, 5 s) nach falschem Code oder Abholen vor der Mindestdauer; Log game: daycare info=wrong_code oder too_short return_in=<hh:mm>, ui: result -> RESULT | |
| DAYCARE | - | ROOM | Event DaycareEnded: das Tier ist zurück (Code, Konsole act abholen oder Höchstdauer betreuung.max_dauer; Log game: daycare=out by=buttons/console/max, ui: daycare out -> ROOM) | |
| DAYCARE | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu, die Betreuung endet | |
| DISPLAY_OFF | L | ROOM | Wecken, Taste wirkt sonst nicht (zählt als Blick); der Kern rechnet nach (catch-up) | Tier vorhanden, nicht in der Betreuung |
| DISPLAY_OFF | L | DAYCARE | Wecken in die Betreuung, Code 0, Taste zählt nicht für den Code (zählt als Blick); Log ui: wake -> DAYCARE | in der Betreuung |
| DISPLAY_OFF | L | EGG_CAT | Wecken zur Ei-Auswahl (vorherige Auswahl) | kein Tier |
| DISPLAY_OFF | M | ROOM | Wecken, Taste wirkt sonst nicht (zählt als Blick); der Kern rechnet nach (catch-up) | Tier vorhanden, nicht in der Betreuung |
| DISPLAY_OFF | M | DAYCARE | Wecken in die Betreuung, Code 0, Taste zählt nicht für den Code (zählt als Blick); Log ui: wake -> DAYCARE | in der Betreuung |
| DISPLAY_OFF | M | EGG_CAT | Wecken zur Ei-Auswahl (vorherige Auswahl) | kein Tier |
| DISPLAY_OFF | R | ROOM | Wecken, Taste wirkt sonst nicht (zählt als Blick); der Kern rechnet nach (catch-up) | Tier vorhanden, nicht in der Betreuung |
| DISPLAY_OFF | R | DAYCARE | Wecken in die Betreuung, Code 0, Taste zählt nicht für den Code (zählt als Blick); Log ui: wake -> DAYCARE | in der Betreuung |
| DISPLAY_OFF | R | EGG_CAT | Wecken zur Ei-Auswahl (vorherige Auswahl) | kein Tier |
| DISPLAY_OFF | - | ROOM | Event Wake: Wecken über serielle Eingabe oder weckenden Timer; der Kern rechnet nach (catch-up); kein Blick | nicht in der Betreuung |
| DISPLAY_OFF | - | DAYCARE | Event Wake: Wecken über serielle Eingabe oder weckenden Timer in der Betreuung, Code 0; kein Blick; Log ui: wake -> DAYCARE | in der Betreuung |
| DISPLAY_OFF | - | DISPLAY_OFF | Event DaycareStarted oder DaycareEnded: die Betreuung beginnt oder endet bei ausgeschaltetem Display, die Maschine merkt es sich (kein Log als Änderung), das Display bleibt aus | |
| DISPLAY_OFF | - | DISPLAY_OFF | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt (gleiche Art, sonst das Ei unter dem Cursor), die Betreuung endet, das Display bleibt aus | |
| NO_PET | - | PET_EGG | Ei gewählt (Ei-Auswahl, M) oder Konsolenbefehl start/reset: Art setzen, Kern beginnt, Spieluhr startet | |
| PET_EGG | - | PET_EGG_HATCH | Kern: Stufe 0 nach 1 (Schlüpfen); Overlay Schlüpfen startet | Spielminute läuft |
| PET_EGG_HATCH | - | PET_NORMAL | Bild fertig (visu::petImageDone(); ohne Frames sofort): Overlay zu Ende, Stufe BABY, Zustand nach der Prioritätenliste | kein Mangel, nicht krank, wach |
| PET_NORMAL | - | PET_HUNGRY | Kern: Mangel Satt | wach, nicht krank |
| PET_HUNGRY | - | PET_NORMAL | Mangel behoben | |
| PET_NORMAL | - | PET_TIRED | Kern: Mangel Fitness | wach, nicht krank, nicht hungrig |
| PET_TIRED | - | PET_NORMAL | Mangel behoben | |
| PET_NORMAL | - | PET_DIRTY | Kern: Mangel Hygiene | wach, nicht krank, kein Hunger, nicht müde |
| PET_DIRTY | - | PET_NORMAL | Mangel behoben | |
| PET_NORMAL | - | PET_BORED | Kern: Mangel Spaß | wach, nicht krank, sonst kein Mangel |
| PET_BORED | - | PET_NORMAL | Mangel behoben | |
| PET_NORMAL | - | PET_SICK | Kern: krank | wach |
| PET_SICK | - | PET_NORMAL | Kern: gesund | |
| PET_NORMAL | - | PET_SLEEPING | Kern: Nachtschlaf oder Nickerchen beginnt | |
| PET_SLEEPING | - | PET_NORMAL | Kern: Tier wacht auf | |
| PET_SLEEPING | - | PET_SLEEPING | Sauber machen ohne Häufchen (abgelehnt): das Tier schläft weiter, kein Ergebnis, kein Symbol, kein Zimmerwechsel (nur die Log-Zeile game: act=clean_all refused=no_poop ...) | |
| PET_SLEEPING | - | PET_SLEEPING | Abgabe in die Betreuung (Menü Betreuung, Ja): das Tier schläft in der Betreuung weiter (Log game: act=daycare_in done woke=0), kein Ergebnis-Bild | |
| PET_SLEEPING | - | PET_NORMAL | Sauber machen ausgeführt (Menü Sauber machen, M): das Tier wird geweckt (Log woke=1) und geht in den Utility | Häufchen vorhanden |
| PET_NORMAL | - | PET_EVOLUTION | Kern: nächste Stufe; Overlay Entwicklung startet | Stufe ≥ BABY, nicht in der Betreuung |
| PET_EVOLUTION | - | PET_NORMAL | Bild fertig (visu::petImageDone(); ohne Frames sofort): Overlay zu Ende, neue Stufe, Zustand nach der Prioritätenliste | |
| PET_NORMAL | - | PET_EATING | Füttern oder Kuchen ausgeführt (Futter-Menü, M); Overlay Essen startet (Kitchen), Event ResultShown | wach oder schlafend (die Aktion weckt), Stufe ≥ BABY |
| PET_EATING | T 5s | PET_NORMAL | 5 s ab Ankunft in der Kitchen: Overlay zu Ende (Event ResultDone): Zustand nach der Prioritätenliste aus den aktuellen Werten | |
| PET_NORMAL | - | PET_BATH | Baden ausgeführt (Menü Baden, M); Overlay Baden startet (Bathroom), Event ResultShown | Stufe ≥ BABY |
| PET_BATH | T 5s | PET_NORMAL | 5 s ab Ankunft im Bathroom: Overlay zu Ende (Event ResultDone): Zustand nach der Prioritätenliste | |
| PET_NORMAL | - | PET_MEDICINE | Medizin gegeben (Menü Medizin, M); Overlay Pille startet (Sickroom), Event ResultShown | krank, kein starker Mangel, Medizin wirkt nicht schon, Stufe ≥ BABY |
| PET_MEDICINE | T 5s | PET_NORMAL | 5 s ab Ankunft im Sickroom: Overlay zu Ende (Event ResultDone): Zustand nach der Prioritätenliste | |
| PET_NORMAL | - | PET_REFUSE | Aktion abgelehnt (Füttern satt, Kuchen schwach oder satt, Spielen HP/Fitness/Satt zu niedrig, Baden sauber genug, Sauber machen ohne Häufchen, Medizin nicht möglich, Abgabe im Ei); Overlay Ablehnen startet mit dem Symbol des Grundes in Home (2 s ab Ankunft; läuft das Tier gerade heim, wartet es die Ankunft ab), Event ResultShown. Ein schlafendes Tier wird von jeder dieser Ablehnungen außer Sauber machen geweckt (Log woke=1); die Ablehnung von Sauber machen bei schlafendem Tier zeigt nichts | Stufe ≥ BABY, nicht (Sauber machen ohne Häufchen bei schlafendem Tier) |
| PET_REFUSE | T 2s | PET_NORMAL | 2 s ab Ankunft in Home: Overlay zu Ende (Event ResultDone): das Symbol verschwindet, Zustand nach der Prioritätenliste | |
| PET_NORMAL | - | PET_HAPPY | Spielen verbucht (Runde durchgespielt oder festes Ergebnis); Overlay Spielen startet (Playroom), Event ResultShown | wach oder schlafend (die Aktion weckt), Stufe ≥ BABY |
| PET_HAPPY | T 5s | PET_NORMAL | 5 s ab Ankunft im Playroom: Overlay zu Ende (Event ResultDone): Zustand nach der Prioritätenliste | |
| PET_NORMAL | - | PET_DAYCARE_INFO | Falscher Code oder richtiger Code vor der Mindestdauer in der Betreuung: Overlay DaycareInfo startet (Zimmer Home, ohne Tier-Bild), Event ResultShown; Log game: daycare info=wrong_code oder too_short return_in=<hh:mm> | in der Betreuung |
| PET_DAYCARE_INFO | T 5s | PET_NORMAL | 5 s: Overlay zu Ende (Event ResultDone, in der Betreuung zurück in DAYCARE): Zustand nach der Prioritätenliste | |
| PET_NORMAL | - | PET_DEAD_GHOST | Kern: Tier gestorben (HP 0) | |
| PET_NORMAL | - | PET_DEAD_ANGEL | Kern: Leben zu Ende (in der Betreuung erst im ersten Minutenschritt nach der Heimkehr) | Stufe GRAND |
| PET_EGG | - | NO_PET | Reset (Zimmer, L+R 6 s, dann M 6 s) | |
| PET_NORMAL | - | NO_PET | Reset (Zimmer, L+R 6 s, dann M 6 s): auch bei lebendem Tier | |
| PET_DEAD_GHOST | - | NO_PET | Reset (Zimmer, L+R 6 s, dann M 6 s) | |
| PET_DEAD_ANGEL | - | NO_PET | Reset (Zimmer, L+R 6 s, dann M 6 s) | |
