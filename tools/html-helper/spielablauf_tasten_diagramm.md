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
- pos: 346, -64

### Sauber machen
- pos: 644, 200

### Baden
- pos: 407, 315

### Medizin geben
- pos: 71, 278

### Füttern
- pos: 607, 11

### Zurück
- pos: 75, -47

### Minigame anbieten
- pos: 994, -430

### Betreuung
- pos: -26, 101

### Fisch/Knochen
- pos: 960, -134

Fisch = Katze
Knochen = Hund

### Kuchen
- pos: 1212, -126

### wird Tier angeboten
- pos: 1081, -303

### saubermach minigame
- pos: 1207, 225

### Bade-minigame
- pos: 730, 501

### Pille anbieten
- pos: -296, 500

### Betreuungsmodus aktiv
- pos: -353, 46

### Betreuung deaktiviert
- pos: -580, -125

### BM - Lock 1
- pos: -506, 196

### BM - Lock 2
- pos: -608, 29

### Status ansicht
- pos: -244, -363

### F_Zurück
- pos: 1087, 26

### Pille anbieten ?
- pos: -108, 385

### Baden anbieten
- pos: 566, 407

### P_zurück
- pos: 143, 514

### B_zurück
- pos: 308, 513

### Sauber machen anbieten
- pos: 906, 220

### S_zurück
- pos: 897, 377

### M_zurück
- pos: 990, -607

### Minigame
- pos: 1262, -430

### start Betreuung
- pos: -300, 182

### T_zurück
- pos: -155, 288

### Eulen Ei
- pos: 275, -676

## Übergänge

| Quelle | Taste | Ziel | Beschreibung |
|---|---|---|---|
| Neu | M | Kätzchen Ei | |
| Kätzchen Ei | L | Eulen Ei | |
| Kätzchen Ei | M | Zimmer | |
| Kätzchen Ei | R | Hunde Ei | |
| Hunde Ei | L | Kätzchen Ei | |
| Hunde Ei | M | Zimmer | |
| Hunde Ei | R | Eulen Ei | |
| Zimmer | L | Status ansicht | |
| Zimmer | M | Spielen | |
| Zimmer | R | Licht an/aus toggle | |
| Zimmer | - | Neu | RESET |
| Spielen | L | Zurück | |
| Spielen | M | Minigame anbieten | |
| Spielen | R | Füttern | |
| Sauber machen | L | Füttern | |
| Sauber machen | M | Sauber machen anbieten | |
| Sauber machen | R | Baden | |
| Baden | L | Sauber machen | |
| Baden | M | Baden anbieten | |
| Baden | R | Medizin geben | |
| Medizin geben | L | Baden | |
| Medizin geben | M | Pille anbieten ? | |
| Medizin geben | R | Betreuung | |
| Füttern | L | Spielen | |
| Füttern | M | Fisch/Knochen | |
| Füttern | R | Sauber machen | |
| Zurück | L | Betreuung | |
| Zurück | M | Zimmer | |
| Zurück | R | Spielen | |
| Minigame anbieten | L | M_zurück | |
| Minigame anbieten | M | Minigame | |
| Minigame anbieten | R | M_zurück | |
| Betreuung | L | Medizin geben | |
| Betreuung | M | start Betreuung | |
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
| Pille anbieten ? | L | P_zurück | |
| Pille anbieten ? | M | Pille anbieten | |
| Pille anbieten ? | R | P_zurück | |
| Baden anbieten | L | B_zurück | |
| Baden anbieten | M | Bade-minigame | |
| Baden anbieten | R | B_zurück | |
| P_zurück | L | Pille anbieten ? | |
| P_zurück | M | Medizin geben | |
| P_zurück | R | Pille anbieten ? | |
| B_zurück | L | Baden anbieten | |
| B_zurück | M | Baden | |
| B_zurück | R | Baden anbieten | |
| Sauber machen anbieten | L | S_zurück | |
| Sauber machen anbieten | M | saubermach minigame | |
| Sauber machen anbieten | R | S_zurück | |
| S_zurück | L | Sauber machen anbieten | |
| S_zurück | M | Sauber machen | |
| S_zurück | R | Sauber machen anbieten | |
| M_zurück | L | Minigame anbieten | |
| M_zurück | M | Spielen | |
| M_zurück | R | Minigame anbieten | |
| start Betreuung | L | T_zurück | |
| start Betreuung | M | Betreuungsmodus aktiv | |
| start Betreuung | R | T_zurück | |
| T_zurück | L | start Betreuung | |
| T_zurück | M | Betreuung | |
| T_zurück | R | start Betreuung | |
| Eulen Ei | L | Hunde Ei | |
| Eulen Ei | M | Zimmer | |
| Eulen Ei | R | Kätzchen Ei | |
