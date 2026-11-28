---
type: tasten-diagramm
---
# Tasten-Diagramm

## Knoten

### Neu
- pos: -49, -545

kein Spielstand

### Kätzchen Ei
- pos: 179, -545

Auswahl Screen für Kätzchen

### Hunde Ei
- pos: 371, -544

### Zimmer
- pos: 270, -409

### Licht an/aus toggle
- pos: 549, -412

### Spielen
- pos: 300, -75

### Sauber machen
- pos: 629, 126

### Baden
- pos: 466, 263

### Medizin geben
- pos: 85, 266

### Füttern
- pos: 607, -32

### Zurück
- pos: 2, -59

### Minigame
- pos: 681, -255

### Betreuung
- pos: -111, 130

### Fisch/Knochen
- pos: 960, -134

Fisch = Katze
Knochen = Hund

### Kuchen
- pos: 1212, -126

### wird Tier angeboten
- pos: 1081, -303

### saubermach minigame
- pos: 909, 155

### Bade-minigame
- pos: 624, 406

### Pille anbieten
- pos: -116, 373

### Betreuungsmodus aktiv
- pos: -476, 118

### Betreuung deaktiviert
- pos: -539, -75

### BM - Lock 1
- pos: -757, 280

### BM - Lock 2
- pos: -806, 30

### Status ansicht
- pos: -244, -363

### F_Zurück
- pos: 1087, 26

## Übergänge

| Quelle | Taste | Ziel | Beschreibung |
|---|---|---|---|
| Neu | M | Kätzchen Ei | |
| Kätzchen Ei | L | Kätzchen Ei | |
| Kätzchen Ei | M | Zimmer | |
| Kätzchen Ei | R | Hunde Ei | |
| Hunde Ei | L | Kätzchen Ei | |
| Hunde Ei | M | Zimmer | |
| Hunde Ei | R | Hunde Ei | |
| Zimmer | L | Status ansicht | |
| Zimmer | M | Spielen | |
| Zimmer | R | Licht an/aus toggle | |
| Zimmer | - | Neu | RESET |
| Spielen | L | Zurück | |
| Spielen | M | Minigame | |
| Spielen | R | Füttern | |
| Sauber machen | L | Füttern | |
| Sauber machen | M | saubermach minigame | |
| Sauber machen | R | Baden | |
| Baden | L | Sauber machen | |
| Baden | M | Bade-minigame | |
| Baden | R | Medizin geben | |
| Medizin geben | L | Baden | |
| Medizin geben | M | Pille anbieten | |
| Medizin geben | R | Betreuung | |
| Füttern | L | Spielen | |
| Füttern | M | Fisch/Knochen | |
| Füttern | R | Sauber machen | |
| Zurück | L | Betreuung | |
| Zurück | M | Zimmer | |
| Zurück | R | Spielen | |
| Betreuung | L | Medizin geben | |
| Betreuung | M | Betreuungsmodus aktiv | |
| Betreuung | R | Zurück | |
| Fisch/Knochen | L | F_Zurück | |
| Fisch/Knochen | M | wird Tier angeboten | |
| Fisch/Knochen | R | Kuchen | |
| Kuchen | L | Fisch/Knochen | |
| Kuchen | M | wird Tier angeboten | |
| Kuchen | R | F_Zurück | |
| Betreuungsmodus aktiv | L | BM - Lock 1 | |
| Betreuungsmodus aktiv | M | Betreuungsmodus aktiv | |
| Betreuungsmodus aktiv | R | Betreuungsmodus aktiv | |
| BM - Lock 1 | L | Betreuungsmodus aktiv | |
| BM - Lock 1 | M | Betreuungsmodus aktiv | |
| BM - Lock 1 | R | BM - Lock 2 | |
| BM - Lock 2 | L | Betreuungsmodus aktiv | |
| BM - Lock 2 | M | Betreuung deaktiviert | |
| BM - Lock 2 | R | Betreuungsmodus aktiv | |
| Status ansicht | L | Zimmer | |
| Status ansicht | M | Zimmer | |
| Status ansicht | R | Zimmer | |
| F_Zurück | L | Kuchen | |
| F_Zurück | M | Füttern | |
| F_Zurück | R | Fisch/Knochen | |
