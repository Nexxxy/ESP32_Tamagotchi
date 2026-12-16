---
type: tasten-diagramm
---
# Tasten-Diagramm

## Knoten

### START
- pos: -420, -520

Boot. In PoC 2 gibt es nie einen Spielstand,
es geht immer zur Ei-Auswahl.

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
mit Tag/Nacht, rechts das Tier im aktuellen
Pet-Zustand. M: Aktionsmenü, L: Status,
R tut nichts (Licht kommt mit dem Spielkern).
Bei Geist/Engel nur der Reset.

### STATUS
- pos: -420, -320

Status-Ansicht: vier Balken (HP, Satt,
Fitness, Spaß) mit Icon und Prozent,
Thermometer bei PET_SICK. PoC 2: feste
Demo-Werte. Jede Taste: zurück ins Zimmer.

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
Ruhezeit ohne Taste (Define
APP_IDLE_TIMEOUT_S, PoC 20 s).
Weckt: jede Taste, serielle Eingabe,
weckende Timer. Der erste Tastendruck
weckt nur. Beim Wecken: Nachberechnung
des Pet-Ablaufs für die geschlafene Zeit.

### NO_PET
- pos: -420, 120
- ebene: pet

Noch kein Tier (vor der Ei-Auswahl
und nach dem Reset).

### PET_EGG
- pos: -160, 120
- ebene: pet

Ei liegt im Zimmer und wackelt.
Art = gewähltes Ei, Stufe = EGG.

### PET_EGG_HATCH
- pos: 100, 120
- ebene: pet

Schlüpf-Animation (LUXEL Hatching,
einmal). Stufe = EGG.

### PET_NORMAL
- pos: 360, 120
- ebene: pet

Wach, nichts fehlt.
Stufe BABY, CHILD, TEEN, ADULT oder GRAND.
Bild-ID z. B. CAT_BABY_NORMAL.

### PET_DEAD_GHOST
- pos: 620, 120
- ebene: pet

Schlechtes Ende: Geist.
In PoC 2 das einzige Ende.

### PET_DEAD_ANGEL
- pos: 880, 120
- ebene: pet

Gutes Ende: Engel.
In PoC 2 nicht erreichbar.

### PET_TIRED
- pos: -420, 320
- ebene: pet

PoC 2: Vorführung, Stufe ADULT.

### PET_HUNGRY
- pos: -160, 320
- ebene: pet

PoC 2: Vorführung, Stufe ADULT.

### PET_SICK
- pos: 100, 320
- ebene: pet

PoC 2: Vorführung, Stufe ADULT.
Status zeigt das Thermometer.

### PET_BORED
- pos: 360, 320
- ebene: pet

PoC 2: Vorführung, Stufe ADULT.

### PET_DIRTY
- pos: 620, 320
- ebene: pet

PoC 2: Vorführung, Stufe ADULT.

### PET_SLEEPING
- pos: -420, 480
- ebene: pet

PoC 2: Vorführung, Stufe ADULT.

### PET_EATING
- pos: -160, 480
- ebene: pet

PoC 2: Vorführung, Stufe ADULT.

### PET_BATH
- pos: 100, 480
- ebene: pet

PoC 2: Vorführung, Stufe ADULT.

### PET_MEDICINE
- pos: 360, 480
- ebene: pet

PoC 2: Vorführung, Stufe ADULT.

### PET_REFUSE
- pos: 620, 480
- ebene: pet

PoC 2: Vorführung, Stufe ADULT.

### PET_EVOLUTION
- pos: -420, 640
- ebene: pet

Entwicklung in die nächste Stufe.
PoC 2: Vorführung, ADULT -> GRAND.

## Übergänge

| Quelle | Auslöser | Ziel | Beschreibung | Bedingung |
|---|---|---|---|---|
| START | - | EGG_CAT | kein Spielstand | |
| EGG_CAT | L | EGG_OWL | | |
| EGG_CAT | M | ROOM | Kätzchen-Ei gewählt | |
| EGG_CAT | R | EGG_DOG | | |
| EGG_CAT | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| EGG_DOG | L | EGG_CAT | | |
| EGG_DOG | M | ROOM | Hunde-Ei gewählt | |
| EGG_DOG | R | EGG_OWL | | |
| EGG_DOG | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| EGG_OWL | L | EGG_DOG | | |
| EGG_OWL | M | ROOM | Eulen-Ei gewählt | |
| EGG_OWL | R | EGG_CAT | | |
| EGG_OWL | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| ROOM | L | STATUS | Status-Ansicht | Pet ≠ PET_DEAD_GHOST, PET_DEAD_ANGEL |
| ROOM | M | MENU_PLAY | Aktionsmenü öffnen | Pet ≠ PET_DEAD_GHOST, PET_DEAD_ANGEL |
| ROOM | L+R 5s | EGG_CAT | Reset (nur PoC) | Pet = PET_DEAD_GHOST oder PET_DEAD_ANGEL |
| ROOM | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| STATUS | L | ROOM | | |
| STATUS | M | ROOM | | |
| STATUS | R | ROOM | | |
| STATUS | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| MENU_PLAY | L | MENU_BACK | | |
| MENU_PLAY | M | ROOM | Spielen: noch ohne Wirkung (Log) | |
| MENU_PLAY | R | MENU_FEED | | |
| MENU_PLAY | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| MENU_FEED | L | MENU_PLAY | | |
| MENU_FEED | M | ROOM | Füttern: noch ohne Wirkung (Log) | |
| MENU_FEED | R | MENU_CLEAN | | |
| MENU_FEED | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| MENU_CLEAN | L | MENU_FEED | | |
| MENU_CLEAN | M | ROOM | Sauber machen: noch ohne Wirkung (Log) | |
| MENU_CLEAN | R | MENU_BATH | | |
| MENU_CLEAN | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| MENU_BATH | L | MENU_CLEAN | | |
| MENU_BATH | M | ROOM | Baden: noch ohne Wirkung (Log) | |
| MENU_BATH | R | MENU_MEDICINE | | |
| MENU_BATH | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| MENU_MEDICINE | L | MENU_BATH | | |
| MENU_MEDICINE | M | ROOM | Medizin: noch ohne Wirkung (Log) | |
| MENU_MEDICINE | R | MENU_BACK | | |
| MENU_MEDICINE | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| MENU_BACK | L | MENU_MEDICINE | | |
| MENU_BACK | M | ROOM | Zurück | |
| MENU_BACK | R | MENU_PLAY | | |
| MENU_BACK | T 20s | DISPLAY_OFF | Ruhezeit ohne Taste | |
| DISPLAY_OFF | L | ROOM | Wecken, Taste wirkt sonst nicht; Nachberechnung | Tier vorhanden |
| DISPLAY_OFF | L | EGG_CAT | Wecken zur Ei-Auswahl (vorherige Auswahl) | kein Tier |
| DISPLAY_OFF | M | ROOM | Wecken, Taste wirkt sonst nicht; Nachberechnung | Tier vorhanden |
| DISPLAY_OFF | M | EGG_CAT | Wecken zur Ei-Auswahl (vorherige Auswahl) | kein Tier |
| DISPLAY_OFF | R | ROOM | Wecken, Taste wirkt sonst nicht; Nachberechnung | Tier vorhanden |
| DISPLAY_OFF | R | EGG_CAT | Wecken zur Ei-Auswahl (vorherige Auswahl) | kein Tier |
| DISPLAY_OFF | - | ROOM | Wecken über serielle Eingabe oder weckenden Timer; Nachberechnung | |
| NO_PET | - | PET_EGG | Ei gewählt (Ei-Auswahl, M): Art setzen | |
| PET_EGG | T 5s | PET_EGG_HATCH | Schlüpfen beginnt | |
| PET_EGG_HATCH | T 2.1s | PET_NORMAL | Animation zu Ende: Stufe BABY | |
| PET_NORMAL | T 10s | PET_NORMAL | Stufe + 1 | Stufe < ADULT |
| PET_NORMAL | T 10s | PET_TIRED | Vorführung aller Zustände | Stufe = ADULT |
| PET_NORMAL | T 10s | PET_DEAD_GHOST | Ende: Geist | Stufe = GRAND |
| PET_DEAD_GHOST | - | NO_PET | Reset (Zimmer, L+R 5 s) | |
| PET_DEAD_ANGEL | - | NO_PET | Reset (Zimmer, L+R 5 s) | |
| PET_TIRED | T 10s | PET_HUNGRY | | |
| PET_HUNGRY | T 10s | PET_SICK | | |
| PET_SICK | T 10s | PET_BORED | | |
| PET_BORED | T 10s | PET_DIRTY | | |
| PET_DIRTY | T 10s | PET_SLEEPING | | |
| PET_SLEEPING | T 10s | PET_EATING | | |
| PET_EATING | T 10s | PET_BATH | | |
| PET_BATH | T 10s | PET_MEDICINE | | |
| PET_MEDICINE | T 10s | PET_REFUSE | | |
| PET_REFUSE | T 10s | PET_EVOLUTION | | |
| PET_EVOLUTION | T 10s | PET_NORMAL | Stufe GRAND | |
