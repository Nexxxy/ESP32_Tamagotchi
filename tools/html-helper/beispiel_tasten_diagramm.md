---
type: tasten-diagramm
---
# Tasten-Diagramm

## Knoten

### Hauptmenü
- pos: 0, 0

Startbildschirm: Das Tier wird animiert angezeigt.
L, M und R führen in die drei Untermenüs.

### Status
- pos: 0, 170

Zeigt Hunger, Laune, Gesundheit und Alter.

### Füttern
- pos: -280, 170

L blättert durch die Speisen (Apfel, Brot, Snack),
M füttert und kehrt zurück, R bricht ab.

### Spielen
- pos: 280, 170

Minispiel „Links oder rechts?“.
L wechselt das Spiel, M startet, R beendet.

### Krank
- pos: 280, -150

Das Tier ist krank; M gibt Medizin.

### Tot
- pos: 560, -150

Grabstein-Anzeige. M startet mit einem neuen Ei.

## Übergänge

| Quelle | Taste | Ziel | Beschreibung |
|---|---|---|---|
| Hauptmenü | L | Füttern | |
| Hauptmenü | M | Status | |
| Hauptmenü | R | Spielen | |
| Hauptmenü | - | Hauptmenü | Tag vergeht |
| Hauptmenü | - | Krank | Tier wird krank |
| Status | M | Hauptmenü | |
| Füttern | L | Füttern | |
| Füttern | M | Hauptmenü | |
| Füttern | R | Hauptmenü | |
| Spielen | L | Spielen | |
| Spielen | M | Hauptmenü | |
| Spielen | R | Hauptmenü | |
| Krank | M | Hauptmenü | |
| Krank | - | Tot | Tier stirbt |
| Tot | M | Hauptmenü | |
