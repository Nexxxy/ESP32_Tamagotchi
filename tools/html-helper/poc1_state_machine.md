---
type: tasten-diagramm
---
# Tasten-Diagramm

## Knoten

### START
- pos: -420, -320

Boot. In PoC 1 gibt es nie einen Spielstand,
es geht immer zur Ei-Auswahl.

### EGG_CAT
- pos: -160, -320

Ring-Menü Ei-Auswahl: Kätzchen-Ei.
Startposition des Rings.

### EGG_DOG
- pos: 100, -320

Ring-Menü Ei-Auswahl: Hunde-Ei.

### EGG_OWL
- pos: 360, -320

Ring-Menü Ei-Auswahl: Eulen-Ei.

### ROOM
- pos: 100, -120

Zimmer (Default-Szene):
Hintergrund, Fenster mit Tag/Nacht,
rechts das Tier im aktuellen Pet-Zustand.
In PoC 1 ohne Aktionsmenü: L, M, R tun nichts.

### NO_PET
- pos: -420, 120
- ebene: pet

Noch kein Tier (vor der Ei-Auswahl
und nach dem Reset).

### PET_EGG
- pos: -160, 120
- ebene: pet

Ei liegt im Zimmer.
Art = gewähltes Ei, Stufe = EGG.

### PET_NORMAL
- pos: 100, 120
- ebene: pet

Wach, nichts fehlt.
Stufe BABY, CHILD, TEEN, ADULT oder GRAND.
Bild-ID z. B. CAT_BABY_NORMAL.

### PET_DEAD_GHOST
- pos: 360, 120
- ebene: pet

Schlechtes Ende: Geist.
In PoC 1 das einzige Ende.

### PET_DEAD_ANGEL
- pos: 620, 120
- ebene: pet

Gutes Ende: Engel.
In PoC 1 nicht erreichbar.

### PET_TIRED
- pos: -420, 320
- ebene: pet

PoC 1: Vorführung, Stufe ADULT.

### PET_HUNGRY
- pos: -160, 320
- ebene: pet

PoC 1: Vorführung, Stufe ADULT.

### PET_SICK
- pos: 100, 320
- ebene: pet

PoC 1: Vorführung, Stufe ADULT.

### PET_BORED
- pos: 360, 320
- ebene: pet

PoC 1: Vorführung, Stufe ADULT.

### PET_DIRTY
- pos: 620, 320
- ebene: pet

PoC 1: Vorführung, Stufe ADULT.

### PET_SLEEPING
- pos: 620, 480
- ebene: pet

PoC 1: Vorführung, Stufe ADULT.

### PET_EATING
- pos: 360, 480
- ebene: pet

PoC 1: Vorführung, Stufe ADULT.

### PET_BATH
- pos: 100, 480
- ebene: pet

PoC 1: Vorführung, Stufe ADULT.

### PET_MEDICINE
- pos: -160, 480
- ebene: pet

PoC 1: Vorführung, Stufe ADULT.

### PET_REFUSE
- pos: -420, 480
- ebene: pet

PoC 1: Vorführung, Stufe ADULT.

### PET_EVOLUTION
- pos: -420, 640
- ebene: pet

Entwicklung in die nächste Stufe.
PoC 1: Vorführung, ADULT -> GRAND.

## Übergänge

| Quelle | Auslöser | Ziel | Beschreibung | Bedingung |
|---|---|---|---|---|
| START | - | EGG_CAT | kein Spielstand | |
| EGG_CAT | L | EGG_OWL | | |
| EGG_CAT | M | ROOM | Kätzchen-Ei gewählt | |
| EGG_CAT | R | EGG_DOG | | |
| EGG_DOG | L | EGG_CAT | | |
| EGG_DOG | M | ROOM | Hunde-Ei gewählt | |
| EGG_DOG | R | EGG_OWL | | |
| EGG_OWL | L | EGG_DOG | | |
| EGG_OWL | M | ROOM | Eulen-Ei gewählt | |
| EGG_OWL | R | EGG_CAT | | |
| ROOM | L+R 5s | EGG_CAT | Reset (nur PoC) | Pet = PET_DEAD_GHOST oder PET_DEAD_ANGEL |
| NO_PET | - | PET_EGG | Ei gewählt (Ei-Auswahl, M): Art setzen | |
| PET_EGG | T 5s | PET_NORMAL | Schlüpfen: Stufe BABY | |
| PET_NORMAL | T 5s | PET_NORMAL | Stufe + 1 | Stufe < ADULT |
| PET_NORMAL | T 5s | PET_TIRED | Vorführung aller Zustände | Stufe = ADULT |
| PET_NORMAL | T 5s | PET_DEAD_GHOST | Ende: Geist | Stufe = GRAND |
| PET_DEAD_GHOST | - | NO_PET | Reset (Zimmer, L+R 5 s) | |
| PET_DEAD_ANGEL | - | NO_PET | Reset (Zimmer, L+R 5 s) | |
| PET_TIRED | T 5s | PET_HUNGRY | | |
| PET_HUNGRY | T 5s | PET_SICK | | |
| PET_SICK | T 5s | PET_BORED | | |
| PET_BORED | T 5s | PET_DIRTY | | |
| PET_DIRTY | T 5s | PET_SLEEPING | | |
| PET_SLEEPING | T 5s | PET_EATING | | |
| PET_EATING | T 5s | PET_BATH | | |
| PET_BATH | T 5s | PET_MEDICINE | | |
| PET_MEDICINE | T 5s | PET_REFUSE | | |
| PET_REFUSE | T 5s | PET_EVOLUTION | | |
| PET_EVOLUTION | T 5s | PET_NORMAL | Stufe GRAND | |
