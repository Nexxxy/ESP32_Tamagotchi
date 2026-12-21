---
type: tasten-diagramm
---
# Tasten-Diagramm

## Knoten

### START
- pos: -420, -520

Boot. In PoC 3 gibt es nie einen Spielstand,
es geht immer zur Ei-Auswahl (kein Leben).
Spielzeit = Echtzeit x Faktor; Faktor 1 nach
dem Boot, Konsole: time speed <n> (0 bis 1440,
0 = Pause). Die serielle Konsole besitzt das
Spiel: jede Zeile geht zuerst dorthin.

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

### ROOM
- pos: 100, -320

Zimmer (Default-Szene): Hintergrund, Fenster
mit Tag/Nacht (nach der Spieluhr, solange ein
Leben läuft), Lampe und Häufchen aus dem Kern,
rechts das Tier im Bild, das der Kern bestimmt
(Pet-Ebene). M: Aktionsmenü (noch ohne
Wirkung, PoC 4), L: Status, R tut nichts.
Bei Geist/Engel nur der Reset. Der Timer
gameminute rechnet den Kern in jedem
Bildschirm weiter.

### STATUS
- pos: -420, -320

Status-Ansicht: vier Balken (HP, Satt,
Fitness, Spaß) mit Icon und Prozent aus dem
Kern (gerundet, 0 bis 100), Thermometer
bei krank (Flag des Kerns). Jede Taste:
zurück ins Zimmer.

### MENU_PLAY
- pos: -420, -120

Aktionsmenü (Ring): Spielen.
Startposition beim Öffnen.
Großes Icon mittig, Name, < >.

### MENU_FEED
- pos: -160, -120

Aktionsmenü: Füttern.

### MENU_CLEAN
- pos: 100, -120

Aktionsmenü: Sauber machen.

### MENU_BATH
- pos: 360, -120

Aktionsmenü: Baden.

### MENU_MEDICINE
- pos: 620, -120

Aktionsmenü: Medizin.

### MENU_BACK
- pos: 880, -120

Aktionsmenü: Zurück ins Zimmer.

### DISPLAY_OFF
- pos: 620, -420

Display aus und Light Sleep nach der
Ruhezeit ohne Taste und ohne serielle Zeile
(Define APP_IDLE_TIMEOUT_S, PoC 20 s).
Weckt: jede Taste, serielle Eingabe,
weckende Timer. Der erste Tastendruck
weckt nur. Beim Wecken: der Kern rechnet
die Spielminuten der geschlafenen Zeit
nach (Log game: catch-up).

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

### PET_EGG_HATCH
- pos: 100, 120
- ebene: pet

Schlüpf-Animation (LUXEL Hatching,
einmal, bis visu "Bild fertig" meldet): Overlay nach dem
Stufenwechsel 0 nach 1 des Kerns. Danach
gilt der Zustand nach der Prioritätenliste
(unten), meist PET_NORMAL.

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
(PoC 4: hier die Aktions-Overlays Essen,
Baden, Medizin, Ablehnen.) 6. schläft
(Nachtschlaf oder Nickerchen): Schlafen.
7. krank. 8. Mangel Hunger, Müdigkeit,
Schmutz, Langeweile (in dieser Reihenfolge,
ab der mittleren Zone unter 50).
9. sonst Normal.
Häufchen zeigt das Zimmer, nicht das Tier.
Die Wechsel zwischen den lebenden Zuständen
folgen dieser Liste und gehen auch direkt
von einem zum anderen; im Diagramm laufen
sie der Übersicht halber über PET_NORMAL.

### PET_DEAD_GHOST
- pos: 620, 120
- ebene: pet

Schlechtes Ende: Geist (Tier gestorben,
HP 0). Der Minuten-Timer stoppt.

### PET_DEAD_ANGEL
- pos: 880, 120
- ebene: pet

Gutes Ende: Engel (Leben zu Ende). Der
Minuten-Timer stoppt.

### PET_HUNGRY
- pos: -420, 320
- ebene: pet

Mangel Satt (mittlere Zone unter 50 oder
stark unter 20).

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
Mangel.

### PET_EVOLUTION
- pos: -160, 480
- ebene: pet

Entwicklung in die nächste Stufe (LUXEL
Evolving, einmal, bis visu "Bild fertig" meldet): Overlay
nach dem Stufenwechsel des Kerns.

### PET_EATING
- pos: 100, 480
- ebene: pet

PoC 4: Aktions-Overlay Essen (Aktionsmenü
mit Wirkung). Noch nicht erreichbar.

### PET_BATH
- pos: 360, 480
- ebene: pet

PoC 4: Aktions-Overlay Baden.
Noch nicht erreichbar.

### PET_MEDICINE
- pos: 620, 480
- ebene: pet

PoC 4: Aktions-Overlay Medizin.
Noch nicht erreichbar.

### PET_REFUSE
- pos: 880, 480
- ebene: pet

PoC 4: Aktions-Overlay Ablehnen
(Medizin bei starkem Mangel).
Noch nicht erreichbar.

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
| EGG_OWL | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| EGG_OWL | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset beginnt ein Leben mit dem Ei unter dem Cursor | |
| ROOM | L | STATUS | Status-Ansicht | Pet ≠ PET_DEAD_GHOST, PET_DEAD_ANGEL |
| ROOM | M | MENU_PLAY | Aktionsmenü öffnen | Pet ≠ PET_DEAD_GHOST, PET_DEAD_ANGEL |
| ROOM | L+R 5s | EGG_CAT | Reset (nur PoC): Tier weg, Minuten-Timer aus | Pet = PET_DEAD_GHOST oder PET_DEAD_ANGEL |
| ROOM | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| ROOM | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu (gleiche Art) | |
| STATUS | L | ROOM | | |
| STATUS | M | ROOM | | |
| STATUS | R | ROOM | | |
| STATUS | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| STATUS | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_PLAY | L | MENU_BACK | | |
| MENU_PLAY | M | ROOM | Spielen: noch ohne Wirkung (Log, PoC 4) | |
| MENU_PLAY | R | MENU_FEED | | |
| MENU_PLAY | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_PLAY | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_FEED | L | MENU_PLAY | | |
| MENU_FEED | M | ROOM | Füttern: noch ohne Wirkung (Log, PoC 4) | |
| MENU_FEED | R | MENU_CLEAN | | |
| MENU_FEED | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_FEED | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_CLEAN | L | MENU_FEED | | |
| MENU_CLEAN | M | ROOM | Sauber machen: noch ohne Wirkung (Log, PoC 4) | |
| MENU_CLEAN | R | MENU_BATH | | |
| MENU_CLEAN | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_CLEAN | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_BATH | L | MENU_CLEAN | | |
| MENU_BATH | M | ROOM | Baden: noch ohne Wirkung (Log, PoC 4) | |
| MENU_BATH | R | MENU_MEDICINE | | |
| MENU_BATH | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_BATH | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_MEDICINE | L | MENU_BATH | | |
| MENU_MEDICINE | M | ROOM | Medizin: noch ohne Wirkung (Log, PoC 4) | |
| MENU_MEDICINE | R | MENU_BACK | | |
| MENU_MEDICINE | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_MEDICINE | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| MENU_BACK | L | MENU_MEDICINE | | |
| MENU_BACK | M | ROOM | Zurück | |
| MENU_BACK | R | MENU_PLAY | | |
| MENU_BACK | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste und ohne serielle Zeile | |
| MENU_BACK | - | ROOM | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt neu | |
| DISPLAY_OFF | L | ROOM | Wecken, Taste wirkt sonst nicht; der Kern rechnet nach (catch-up) | Tier vorhanden |
| DISPLAY_OFF | L | EGG_CAT | Wecken zur Ei-Auswahl (vorherige Auswahl) | kein Tier |
| DISPLAY_OFF | M | ROOM | Wecken, Taste wirkt sonst nicht; der Kern rechnet nach (catch-up) | Tier vorhanden |
| DISPLAY_OFF | M | EGG_CAT | Wecken zur Ei-Auswahl (vorherige Auswahl) | kein Tier |
| DISPLAY_OFF | R | ROOM | Wecken, Taste wirkt sonst nicht; der Kern rechnet nach (catch-up) | Tier vorhanden |
| DISPLAY_OFF | R | EGG_CAT | Wecken zur Ei-Auswahl (vorherige Auswahl) | kein Tier |
| DISPLAY_OFF | - | ROOM | Event Wake: Wecken über serielle Eingabe oder weckenden Timer; der Kern rechnet nach (catch-up) | |
| DISPLAY_OFF | - | DISPLAY_OFF | Event LifeStarted: Konsolenbefehl start oder reset, das Tier beginnt (gleiche Art, sonst das Ei unter dem Cursor), das Display bleibt aus | |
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
| PET_NORMAL | - | PET_EVOLUTION | Kern: nächste Stufe; Overlay Entwicklung startet | Stufe ≥ BABY |
| PET_EVOLUTION | - | PET_NORMAL | Bild fertig (visu::petImageDone(); ohne Frames sofort): Overlay zu Ende, neue Stufe, Zustand nach der Prioritätenliste | |
| PET_NORMAL | - | PET_DEAD_GHOST | Kern: Tier gestorben (HP 0) | |
| PET_NORMAL | - | PET_DEAD_ANGEL | Kern: Leben zu Ende | Stufe GRAND |
| PET_DEAD_GHOST | - | NO_PET | Reset (Zimmer, L+R 5 s) | |
| PET_DEAD_ANGEL | - | NO_PET | Reset (Zimmer, L+R 5 s) | |
