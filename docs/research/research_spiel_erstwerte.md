---
type: research
topic: spiel
status: aktuell
teil_von: research_spiel
---

# Research: Pflege-Simulation, erste Fassung der Standardwerte

Befunde 9.27 bis 9.31 aus dem Pflege-Simulator ([[howto_pflege_sim]]), gemessen
mit der ersten Fassung der Standardwerte (Seed 1, 100 Läufe je Profil), vor den
Konzept-Entscheidungen vom 2026-12-06. Die Zahlen sind überholt, soweit ein
Befund es sagt; die Mechanismen (Langeweile-Spirale, Tageszeit-Spitzen) bleiben.
Fortsetzung mit den neuen Standardwerten: [[research_spiel_balancing]]; Modell,
Profile und Vereinfachungen stehen in [[research_spiel]]. Vergangenheit, mit
Datum.

## 9.27 Kennzahlen je Profil (2026-12-06)

**Frage:** Wie oft stirbt das Tier bei den drei Profilen, wie lange lebt es,
und wie viel Zeit und Aufmerksamkeit kostet es? ^9-27

**Überholt:** Die Zahlen gelten für die ersten Standardwerte (ohne unruhige
Nacht, Allein-Schutz, neue Baby-Faktoren, 5/3 HP-Verlust). Aktuelle Werte:
[[research_spiel_balancing#^9-37]].

**Messung:** 100 Läufe je Profil mit Standardwerten, Seed 1.

**Befund:**

| Profil | Tod | Ø Leben | Zeit je Tag | Blicke je Tag | Bedarfe je Tag |
|---|---|---|---|---|---|
| Aktiv | 0 % | 17,0 Tage (alle Engel) | 62 min | 47 | 12,2 |
| Normal | 80 % | 7,8 Tage | 35 min | 15 | 10,1 |
| Faul | 100 % | 1,6 Tage | 9 min | 4 | 4,8 |

- **Aktiv** bringt das Tier immer zum Engel, braucht aber über eine Stunde
  am Tag und rund 47 Blicke.
- **Normal** verliert vier von fünf Tieren. Tode nach Stufe (Anteil aller
  Läufe): Baby 6 %, Kind 27 %, Jugend 19 %, Erwachsen 24 %, Alt 4 %. Tode nach
  Ursache: Langeweile 33 %, Verhungern 22 %, Müdigkeit 14 %, Häufchen 11 %.
- **Faul** verliert alle Tiere: 26 % im Baby, 73 % im Kind, 1 % als Jugend.
  Ursache bei 75 % Verhungern, bei 23 % Langeweile. Die Baby-Tode fallen in
  die erste Nacht und den ersten Morgen (Überleben 99 % nach einem halben Tag,
  74 % nach drei Vierteln; Start Montag 15 Uhr).

**Konsequenz:** Mit diesen Annahmen trennt das Konzept die Profile deutlich.
Die Lücke zwischen „Aktiv“ (immer Engel, 62 min je Tag) und „Normal“ (meist
Tod, 35 min je Tag) ist die zentrale Stellgröße für „fordernd, aber fair“
([[konzept_spiel#Anspruch und Schwierigkeit]]): Ob 35 Minuten je Tag für ein
Kind reichen sollen, ist eine Konzeptfrage und hängt an den Annahmen zu
Abbau, HP-Verlust und Nachtregeln.

## 9.28 Licht vergessen: der Härtefall der Nacht (2026-12-06)

**Frage:** Was passiert, wenn das Licht die ganze Nacht anbleibt (offene Frage
in [[konzept_spiel_tag#Offene Fragen]])? Ist das „fair“? ^9-28

**Überholt:** Die Entscheidung „Unruhige Nacht“ ([[decisions]], 2026-12-06)
beantwortet die Frage; die Messung mit den neuen Regeln steht in
[[research_spiel_balancing#^9-33]]. Die Zahlen unten gelten für die vollen Tagesregeln
bei Licht.

**Messung:** Standardwerte, Seed 1, 100 Läufe. Gezählt werden Tode, bei denen
das Tier in einer Nacht mit eingeschaltetem Licht stirbt; zum Vergleich
dieselben Läufe mit „Vergisst Licht aus“ auf 0 % im Profil Normal.

**Befund:**

- **Normal:** 75 % aller Läufe enden in einer Nacht mit vergessenem Licht
  (von den 80 % Toden also fast alle); Normal vergisst das Licht in 10 % der
  Abende. Ohne Vergessen sterben nur 14 % (Zeitaufwand 34 statt 35 min je Tag).
- **Faul:** 52 % aller Läufe enden so (Vergessen 40 %); **Aktiv** nie (0 %).
- **Mechanik:** Schonzeit gibt es nur im Nachtschlaf. Bei Licht schläft das
  Tier nicht ein, die Werte sinken voll, die Fitness sinkt statt zu steigen.
  Es gibt keine Schonzeit; die Mängel stapeln sich (Hunger 5, Müdigkeit 3,
  Langeweile 3, Häufchen 3, Schmutz 3 HP je Stunde, zusammen höchstens 17;
  beobachtet 14 bis 17 HP je Stunde) und es gibt keine HP-Erholung. Über die
  13 Stunden von 18 bis 7 Uhr reicht das für den Tod.
- Ein Blick des Kindes in der Nacht, der das Licht noch ausschaltet, rettet
  die Nacht; nur das Profil Aktiv blickt nachts (Intervall 120 min).

**Konsequenz:** Mit diesen Werten ist „Licht bleibt die ganze Nacht an“
praktisch tödlich, nicht nur teuer. Ob das fair ist, entscheidet das Konzept;
die Stellgrößen sind die Schonzeit bei Licht, der HP-Verlust je Mangel und die
Frage, ob das Tier nachts wegen eines Bedürfnisses aufwacht oder ruft (hier
nicht simuliert, s. Vereinfachungen). Die Entscheidung steht noch aus.

## 9.29 Takt und Aufwand je Altersstufe (2026-12-06)

**Frage:** Entsteht im Baby wie im Konzept alle 10 bis 20 Minuten ein neues
Bedürfnis ([[konzept_spiel_leben#Stufen]]), und welche Stufe ist die
anstrengendste? ^9-29

**Überholt:** Die Entscheidung „Baby-Takt“ ([[decisions]], 2026-12-06) legt
neue Stufen-Faktoren fest; die Messung damit steht in
[[research_spiel_balancing#^9-35]]. Die Zahlen unten gelten für die vorgeschlagenen
Faktoren.

**Messung:** Profil Aktiv (0 % Tod, deshalb alle Stufen erreicht), Standardwerte,
Seed 1, 100 Läufe: Bedarfe und Zeitaufwand je Tag und Altersstufe.

**Befund:**

| Stufe | Bedarfe je Tag | Zeit je Tag |
|---|---|---|
| Baby | 12,8 | 54 min |
| Kind | 13,9 | 73 min |
| Jugend | 19,3 | 94 min |
| Erwachsen | 11,6 | 58 min |
| Alt | 7,4 | 43 min |

- **Baby-Takt:** 12,8 Bedarfe je Tag sind ein Bedarf etwa alle 110 Minuten,
  nicht alle 10 bis 20 Minuten.
- **Anstrengendste Stufe** ist die Jugend (94 min je Tag, 19,3 Bedarfe), nicht
  das Baby (54 min). Das Konzept nennt das Baby die forderndste Stufe und die
  Jugend die zweitanstrengendste.
- Die Stufen-Faktoren sind Vorschläge (Baby: Hunger 1,5, Spieltrieb 0,5;
  Jugend: Hunger 2, Spieltrieb 2, Krankheit 2). Wahrscheinliche Ursache ist,
  dass der niedrige Spieltrieb das Baby entlastet, so viel es auch frisst;
  eine getrennte Variation der Faktoren steht aus.

**Konsequenz:** Das Ziel „alle 10 bis 20 Minuten im Baby“ und die Rangfolge
der Stufen passen nicht zu den vorgeschlagenen Faktoren. Entweder ändern sich
die Faktoren, oder das Konzept nimmt das Ziel zurück
([[konzept_spiel_leben#Offene Fragen]]).

## 9.30 Tageszeit-Spitzen des Bedarfs (2026-12-06)

**Frage:** Wann am Tag braucht das Tier gehäuft Aufmerksamkeit? ^9-30

**Messung:** Bedarfs-Ereignisse je Stunde, Standardwerte, Seed 1, 100 Läufe,
getrennt nach Schultagen und Wochenende.

**Befund:**

- **Aktiv:** Spitze am Vormittag nach dem Aufwachen, 9 bis 10 Uhr (Schultag
  1,5, Wochenende 2,0 Bedarfe je Stunde, sonst 0,5 bis 1,1).
- **Normal (Schultag):** Spitze 14 bis 15 Uhr nach dem Abholen aus der
  Betreuung (1,2 Bedarfe je Stunde; vorher Mittag und Schule fast ohne
  Bedarf, weil die Betreuung Satt, Fitness und Spaß hält und Häufchen
  wegräumt).
- **Alle Profile:** Abendspitze 17 bis 20 Uhr (Aktiv 0,7 bis 1,0; Normal 0,9
  bis 1,1; Faul bis 1,2 um 18 Uhr). In der Nacht liegt der Bedarf bei 0,1 je
  Stunde.

**Konsequenz:** Das Tier verlangt Aufmerksamkeit vor allem morgens, nach der
Schule und abends. Das deckt sich mit den Zeiten, in denen ein Kind Zeit hat;
die Spitze direkt nach der Betreuung zeigt, dass die Betreuung den Bedarf
verschiebt, nicht abschafft.

## 9.31 Langeweile-Spirale: Spielen erst ab HP 80 (2026-12-06)

**Frage:** Wie wirkt die Bedingung „Spielen erst ab HP 80“
([[konzept_spiel_werte#Balancing-Werte]]) auf Tiere, die schon HP verloren
haben? ^9-31

**Hinweis:** Die Todesraten gelten für die ersten Standardwerte (Normal 80 %);
mit den aktuellen Werten liegt Normal bei etwa 5 % ([[research_spiel_balancing#^9-37]]).
Der Mechanismus der Spirale bleibt.

**Messung:** Standardwerte, Seed 1, 100 Läufe. Beobachtet wird die
Todesursache Langeweile beim Profil Normal; zusätzlich die Schwelle
`aktionen.spielen_ab_hp` auf 60, 40 und 0 gesetzt, sonst unverändert.

**Befund:**

- Langeweile ist bei Normal die häufigste Todesursache (33 von 80 Toden).
- **Spirale:** Ein Tier unter HP 80 kann nicht spielen. Langeweile (Spaß
  unter 10) ist selbst ein Mangel, kostet HP und blockiert die Erholung. Das
  Tier kann den Mangel nicht mehr beheben; zwischen HP 60 und 80 bleibt nur der
  Kuchen (kostet HP), unter HP 60 gibt es keinen Weg zurück.
- Die Schwelle senken zeigt den Effekt:

| Spielen ab HP | Tod Normal | davon Langeweile |
|---|---|---|
| 80 (Standard) | 80 % | 33 |
| 60 | 68 % | 7 |
| 40 | 70 % | 5 |
| 0 | 66 % | 3 |

- Aktiv ist nicht betroffen (0 % Tod); Faul stirbt bei jeder Schwelle zu
  100 %, die Langeweile-Tode sinken von 23 auf 9.

**Konsequenz:** Die Schwelle HP 80 macht aus Langeweile eine Falle. Eine
niedrigere Schwelle lässt das Tier aus der Spirale; ob und wie weit, entscheidet
das Konzept ([[konzept_spiel_werte]]). Die Todesrate von Normal sinkt dadurch
nur um 10 bis 14 Prozentpunkte, die übrigen Ursachen (Hunger, Müdigkeit, Licht
vergessen) bleiben.
