---
type: research
topic: spiel
status: aktuell
teil_von: research_spiel
---

# Research: Pflege-Simulation, Balancing mit den neuen Standardwerten

Befunde 9.32 bis 9.39 aus dem Pflege-Simulator ([[howto_pflege_sim]]): die
Standardwerte nach den Konzept-Entscheidungen vom 2026-12-06 (unruhige Nacht,
Allein gelassen, Baby-Takt, HP-Verluste 7/4) und die Schwierigkeitsstufen vom
2026-12-07, gemessen mit den Seeds 1 bis 3 (je 100 Läufe je Profil); 9.39
misst die Standardwerte nach den Fragerunden J und K. Fortsetzung
von [[research_spiel_erstwerte]] (9.27 bis 9.31); Modell, Profile und
Vereinfachungen stehen in [[research_spiel]]. Vergangenheit, mit Datum.

## 9.32 Kennzahlen mit den neuen Standardwerten (2026-12-06)

**Frage:** Wie sehen die Kennzahlen je Profil mit den Standardwerten nach den
Konzept-Entscheidungen aus (unruhige Nacht, Allein gelassen, Baby-Takt,
HP-Verluste 7/4)? ^9-32

**Überholt:** Dieselben Werte, vollständiger und mit Aufschlüsselung nach
Altersstufe und Ursache, stehen in [[research_spiel_balancing#^9-37]]; die Kennzahlen
decken sich.

**Messung:** Neue Standardwerte, Seeds 1 bis 3, je 100 Läufe je Profil; dazu
das Profil Normal ohne Betreuung (das Kind gibt das Tier nie in die
Betreuung).

**Befund:**

| Profil | Tod | Zeit je Tag |
|---|---|---|
| Aktiv | 0 % | ca. 62 min |
| Normal | ca. 5 % (3 bis 6 % je nach Seed) | ca. 34 min |
| Normal ohne Betreuung | ca. 29 % | – |
| Faul | 100 % | ca. 11 min |

**Konsequenz:** Aktiv bringt das Tier weiter immer zum Engel, Normal verliert
nur noch jedes zwanzigste Tier (vorher vier von fünf, [[research_spiel_erstwerte#^9-27]]).
Ein Schultag ohne Betreuung ist ein Risiko, kein Todesurteil, und faule Pflege
bleibt tödlich, wie gewollt ([[decisions]]).

## 9.33 Unruhige Nacht: Zustand am Morgen (2026-12-06)

**Frage:** In welchem Zustand findet das Kind das Tier nach einer Nacht, in der
das Licht an blieb, und überlebt es sie? ^9-33

**Hinweis:** Die Zahlen sind gerundet; die Messung mit den aktuellen
Standardwerten steht in [[research_spiel_balancing#^9-37]] (HP 56, Satt 8,
Hygiene 16, Spaß 7, Fitness 7).

**Messung:** Neue Standardwerte, Seeds 1 bis 3, je 100 Läufe, Profil Normal.
Eine Nacht zählt, wenn das Tier um „Morgen ab“ noch unruhig wach ist.
Erfasst wird der Zustand beim ersten Blick des Kindes danach, vor dessen
Aktionen; Nächte ohne Blick (Tod oder Lauf-Ende davor) zählen nicht in die
Werte.

**Befund:**

- Das Tier lebt am Morgen und braucht viel Pflege: HP etwa 55, Satt etwa 9,
  Hygiene etwa 16, Spaß etwa 6, Fitness etwa 6.
- Mechanik: ab 21 Uhr sinken Satt, Spaß und Hygiene mit 60 bis 75 % der
  Tagesrate, die Fitness mit 25 %; Mängel kosten 25 % HP, und HP bleibt bei
  mindestens 40 (bzw. dem Stand bei Beginn der Nacht).
- Zum Vergleich mit den vollen Tagesregeln: 75 % aller Läufe von Normal endeten
  in einer Nacht mit vergessenem Licht ([[research_spiel_erstwerte#^9-28]]). Mit allen
  neuen Werten zusammen liegt der Tod von Normal bei etwa 5 %; der Anteil der
  unruhigen Nacht allein ist darin nicht getrennt ausgewiesen.

**Konsequenz:** Ein vergessenes Licht ist teuer (der Morgen kostet viel
Pflege), aber nicht mehr tödlich. Das beantwortet den Härtefall aus
[[research_spiel_erstwerte#^9-28]] ([[decisions]]).

## 9.34 Allein-Schutz: Schultag ohne Betreuung (2026-12-06)

**Frage:** Wie wirkt der Allein-Schutz (2 h ohne Interaktion: 50 % HP-Verlust,
HP-Boden 30, höchstens 6 h je Tag) auf ein Kind, das die Betreuung nicht
nutzt? ^9-34

**Messung:** Neue Standardwerte, Seeds 1 bis 3, je 100 Läufe, Profil Normal
ohne Betreuung; zusätzlich das Profil Faul.

**Befund:**

- Normal ohne Betreuung: ca. 29 % Tod. Ohne den Allein-Schutz waren es 96 %
  (Schultag ohne Betreuung, fast immer tödlich).
- Faul: weiter 100 % Tod, mit ca. 11 min Zeit je Tag.

**Konsequenz:** Der Schultag ohne Betreuung wird vom Todesurteil zum Risiko;
danach braucht das Tier viel Pflege. Dauerhaft vernachlässigte Tiere sterben
trotzdem, weil der Schutz nach 6 h je Tag endet ([[decisions]]).

## 9.35 Baby-Takt mit den neuen Stufen-Faktoren (2026-12-06)

**Frage:** Muss ein aufmerksamer Spieler beim Baby mit den neuen Faktoren
(Hunger 180 %, Portion 50 %, Häufchen 50 %, Hygiene 200 %) etwa alle 20
Minuten etwas tun, und wie verteilt sich der Aufwand auf die Stufen? ^9-35

**Hinweis:** Die Takt-Zahlen mit den aktuellen Standardwerten stehen in
[[research_spiel_balancing#^9-37]]; sie weichen um bis zu 2 Minuten ab.

**Messung:** Profil Aktiv, neue Standardwerte, Seeds 1 bis 3, je 100 Läufe.
„Aktion alle X min“ und „Bedarf alle X min“ rechnen die Wach-Zeit am Tag
(Tier wach, nicht in der Betreuung, zwischen „Morgen ab“ und „Nacht ab“)
geteilt durch die Zahl der Aktionen bzw. Bedarfs-Ereignisse darin.

**Befund:**

| Stufe | Aktion alle (min) | Bedarf alle (min) |
|---|---|---|
| Baby | 20 | 50 |
| Kind | 25 | 65 |
| Jugend | 19 | 54 |
| Erwachsen | 39 | 69 |
| Alt | 66 | 100 |

- Beim Baby trifft das Ziel „etwa alle 20 min etwas tun“ zu; ein Baby-Tag
  kostet das aktive Kind etwa 90 min Pflege.
- Die Jugend ist ähnlich anstrengend wie das Baby (Aktion alle 19 min); das Alter ist
  die ruhigste Stufe.

**Konsequenz:** Die Faktoren erreichen das präzisierte Ziel
([[konzept_spiel_leben#Stufen]]); der Takt kommt von Hunger, Häufchen und
Hygiene statt vom Spielen. Das löst die Diskrepanz aus
[[research_spiel_erstwerte#^9-29]] auf ([[decisions]]).

## 9.36 HP-Verluste und Schwierigkeits-Hebel (2026-12-06)

**Frage:** Mit welchen Stellgrößen lässt sich das Spiel härter machen, und wie
wirken die HP-Verluste je Mangel auf Normal und auf Normal ohne Betreuung? ^9-36

**Messung:** Neue Standardwerte, Seeds 1 bis 3, je 100 Läufe; je Variante eine
Stellgröße geändert. Die Paare geben HP/h für Verhungern bzw. für Müdigkeit,
Langeweile, Häufchen und Schmutz an.

**Befund:**

- Die Hebel Untergrenzen, Krankheitsrate, HP-Erholung und Alt-Krankheit
  ändern die Todesrate von Normal kaum (0 bis 2 Prozentpunkte).
- Nur die HP-Verluste wirken, treffen aber vor allem das Kind ohne Betreuung:

| HP-Verlust (Verhungern / übrige) | Tod Normal | Tod Normal ohne Betreuung |
|---|---|---|
| 5 / 3 | 0 bis 1 % | 8 % |
| 7 / 4 (Standard) | 5 % | 29 % |
| 8 / 5 | 5 % | 47 % |
| 10 / 6 | 13 % | 61 % |
| 12 / 8, Spielen ab HP 60 | 34 % | 87 % |

**Konsequenz:** 7/4 macht den Engel für das normale Kind etwas schwerer, ohne
den Schultag ohne Betreuung wieder tödlich zu machen. Wer mehr Härte will,
nimmt den Schwierigkeitsgrad, nicht höhere Standard-Verluste
([[konzept_spiel#Anspruch und Schwierigkeit]], [[decisions]]); wie die
Stufen wirken, steht in [[research_spiel_balancing#^9-38]].

## 9.37 Kennzahlen mit den aktuellen Standardwerten, Stufe Normal (2026-12-07)

**Frage:** Wie sehen die Kennzahlen je Profil mit den aktuellen
Standardwerten aus (Schwierigkeitsstufe Normal), und wann und woran stirbt
das Tier? ^9-37

**Messung:** Standardwerte der `sim-config.yml`, Stufe Normal, Seeds 1 bis 3,
je 100 Läufe je Profil (Mittel über die drei Seeds); dazu das Profil Normal
ohne Betreuung. „Aktion alle X min“ und „Bedarf alle X min“ wie in 9.35.

**Befund:**

| Profil | Tod | Ø Leben | Zeit je Tag | Blicke je Tag | Bedarfe je Tag |
|---|---|---|---|---|---|
| Aktiv | 0 % | 17,0 Tage (alle Engel) | ca. 62 min | 47 | 12,5 |
| Normal | ca. 5 % (3 bis 6 % je Seed) | 16,6 Tage | ca. 34 min | 16 | 9,7 |
| Normal ohne Betreuung | ca. 29 % | 14,1 Tage | ca. 31 min | 15 | 10,3 |
| Faul | 100 % | 2,5 Tage | ca. 11 min | 4 | 3,9 |

- **Normal:** Tode je 100 Läufe nach Stufe: Kind 0,7, Erwachsen 3,7, Alt 0,7
  (Baby und Jugend 0); nach Ursache: Verhungern 2,3, Langeweile 2,3, Häufchen
  0,3. Das Tier ist im Mittel 57 min je Tag allein gelassen (Allein-Schutz).
- **Normal ohne Betreuung:** Tode je 100 Läufe nach Stufe: Kind 8, Jugend 4,
  Erwachsen 14, Alt 3; nach Ursache: Langeweile 22, Verhungern 6. Allein
  gelassen im Mittel 241 min je Tag.
- **Faul:** Tode je 100 Läufe nach Stufe: Baby 11, Kind 74, Jugend 16; nach
  Ursache: Verhungern 78, Langeweile 18, Schmutz 4, Häufchen 1.
- **Takt beim Profil Aktiv:**

| Stufe | Aktion alle (min) | Bedarf alle (min) | Zeit je Tag |
|---|---|---|---|
| Baby | 20 | 50 | 86 min |
| Kind | 25 | 64 | 72 min |
| Jugend | 18 | 53 | 88 min |
| Erwachsen | 39 | 69 | 55 min |
| Alt | 65 | 102 | 42 min |

- **Unruhige Nacht bei Normal:** 1,65 Nächte je Leben; am Morgen beim ersten
  Blick HP 56, Satt 8, Fitness 7, Spaß 7, Hygiene 16. Nur 0,3 % der Läufe
  enden in einer Nacht mit vergessenem Licht.

**Konsequenz:** Die Kennzahlen von 9.32 bestätigen sich mit der Aufschlüsselung
nach Stufe und Ursache: Aktiv bleibt beim Engel, Normal verliert etwa jedes
zwanzigste Tier, Faul alle. Der Baby-Takt liegt bei „Aktion alle 20 min“, die
Jugend ist mit 18 min ähnlich fordernd. Diese Werte sind der Bezug für die
Schwierigkeitsstufen ([[research_spiel_balancing#^9-38]]).

## 9.38 Schwierigkeitsstufen: Faktoren je Strafart (2026-12-07)

**Frage:** Mit welchen Faktoren je Strafart (Abbau, HP-Verlust,
Krankheitschance) trennen Schwer und Ultra die Schwierigkeit deutlich von
Normal, ohne den Baby-Takt stark zu beschleunigen? ^9-38

**Messung:** Seeds 1 bis 3, je 100 Läufe, sonst Standardwerte. Erstens die
Konzept-Startwerte (ein Faktor auf alle Strafen: Normal 100 %, Schwer 110 %,
Ultra 125 %). Zweitens ein Durchlauf über Faktoren-Kombinationen, gemessen an
den Profilen Normal und Normal ohne Betreuung (Betreuung 0 %), wobei die
Faktoren in der Stufe Normal eingestellt wurden. Drittens die beschlossenen
Stufen mit je eigenen Faktoren, alle Profile.

**Befund:**

- **Ein Faktor auf alle Strafen trennt die Stufen kaum:** Tod beim Profil
  Normal 6 / 6 / 11 % für Normal / Schwer / Ultra (Seed 1; Mittel der Seeds 1
  bis 3: 5 / 5 / 9 %).
- **Durchlauf der Faktoren** (Abbau / HP-Verlust / Krankheit in Prozent; die
  Zeilen 110/165/200 und 115/200/200 sind die beschlossenen Stufen Schwer und
  Ultra):

| Abbau / HP-Verlust / Krankheit | Tod Normal | Tod Normal ohne Betreuung |
|---|---|---|
| 110 / 110 / 110 | 5 % | 40 % |
| 110 / 130 / 150 | 8 % | 57 % |
| 110 / 150 / 150 | 13 % | 66 % |
| 115 / 150 / 200 | 19 % | 78 % |
| 110 / 165 / 200 | 25 % | 80 % |
| 110 / 175 / 200 | 27 % | 85 % |
| 110 / 200 / 200 | 45 % | 93 % |
| 115 / 200 / 200 | 46 % | 97 % |
| 120 / 200 / 200 | 60 % | 98 % |

- **Der HP-Verlust ist der Hebel.** Der Abbau wirkt auf die Todesrate nur
  wenig (115/200/200 gegenüber 110/200/200: 46 statt 45 %); bei 120 % steigt
  sie auf 60 %.
- **Die beschlossenen Stufen** (Normal 100/100/100, Schwer 110/165/200, Ultra
  115/200/200), Mittel der Seeds 1 bis 3:

| Stufe | Tod Aktiv | Tod Normal | Tod Normal ohne Betreuung | Tod Faul | Ø Leben Normal |
|---|---|---|---|---|---|
| Normal | 0 % | ca. 5 % | ca. 29 % | 100 % | 16,6 Tage |
| Schwer | 0,3 % | ca. 25 % | ca. 80 % | 100 % | 14,4 Tage |
| Ultra | 2,3 % | ca. 46 % | ca. 97 % | 100 % | 11,9 Tage |

- **Die Tode häufen sich in der Jugend und bei Langeweile:** Beim Profil
  Normal liegen die Tode in der Jugend je 100 Läufe bei 0 / 13 / 30 (Normal /
  Schwer / Ultra), die Todesursache Langeweile bei 2 / 18 / 39.
- **Der Baby-Takt wird kaum schneller:** Profil Aktiv, Baby, Aktion alle 20 /
  19 / 18 min; Bedarfe je Tag 12,5 / 13,8 / 14,9; Zeit je Tag 62 / 58 / 59 min.

**Konsequenz:** Mit eigenen Faktoren je Strafart liegen die Stufen weit
auseinander (Normal-Profil: Tod 5 / 25 / 46 %), während ein einheitlicher
Faktor sie eng zusammenließ. Der Aufwand eines aufmerksamen Kindes wächst kaum,
weil der Abbau nur um 10 bis 15 % steigt. Das Profil Aktiv bleibt auch in Ultra
fast immer beim Engel, Faul stirbt in allen Stufen. Wer die Betreuung nicht
nutzt, verliert das Tier in Schwer meist und in Ultra fast immer
([[konzept_spiel#Anspruch und Schwierigkeit]], [[decisions]]).

## 9.39 Balancing nach den Runden J und K: Schwierigkeit, Schultag, Baby-Takt (2026-12-12)

**Frage:** Treffen die Standardwerte nach den Regeln aus Runde J (Betreuung
kostet Spaß, Langeweile ruht bei Müdigkeit, Medizin-Ablehnung,
Wieder-Einschlafen) und den Werten aus Runde K die Ziele: Tod 5 / 25 / 46 % je
Stufe für das Profil „normal“, und überlebt das Tier auf Normal einen Schultag
mit vergessener Abgabe? ^9-39

**Messung:** Standardwerte, Profil „normal“. Schwierigkeit: 2500 neue Leben je
Stufe (andere Seeds als die Runde davor). Schultag: Morgenstände (7:30) nicht
kranker Tiere aus echten Sim-Leben (Montag bis Freitag), je Lebensstufe;
jeder Stand wird in der Konsole nachgebaut und 7:30 bis 16:00 ohne jede Aktion
gerechnet (`helper/analysis/schultag_echt.js`, `echt.js`). Hunger der Jugend
130 und 140 % in zwei unabhängigen Stichproben. Baby-Takt (Profil Aktiv, Normal,
300 Läufe, Seed 1) und Morgenstände der unruhigen Nacht (Profil „normal“, 500
Läufe, Seed 1) mit den Auswertungen wie in 9.35 und 9.37.

**Befund:**

| Stufe | Tod | Pflege je Tag |
|---|---|---|
| Normal (Abbau 80 %, HP-Verlust 70 %) | 3,4 % | 37 min |
| Schwer (120 %, 85 %) | 23,8 % | 48 min |
| Ultra (165 %, 85 %) | 45,0 % | 56 min |

- **Profile:** Aktiv verliert so gut wie nie ein Tier, Faul immer. Zwischen 21
  und 7 Uhr stirbt kein Tier.
- **Schultag auf Normal** (Überleben je Lebensstufe, nicht kranke Morgen):
  Baby 95 %, Kind 95 %, Jugend 80 bis 82 %, Erwachsen 90 %, Alt 100 %. Die
  Jugend ist die knappste Stufe: Ohne Häufchen am Morgen überlebt sie zu 98 %,
  mit einem liegenden Häufchen nur zu 57 %.
- **Hunger der Jugend:** 140 % erfüllte das Ziel (mindestens 75 % je Stufe) in
  der unabhängigen Stichprobe nicht (Jugend 74 %); 130 % lag in beiden
  Stichproben bei mindestens 80 %.
- **Normal liegt am Rand des Ziels** (3,4 % statt 5 ± 2 %): Mehr Abbau auf
  Normal senkt das Schultag-Überleben aller Lebensstufen.
- **Baby-Takt** (Aktiv, Normal; „Aktion alle“ / „Bedarf alle“ in Minuten der
  Wach-Zeit, Pflege je Tag): Baby 29 / 62, 71 min; Kind 28 / 68, 71 min; Jugend
  28 / 77, 75 min; Erwachsen 40 / 92, 62 min; Alt 73 / 135, 46 min.
- **Unruhige Nacht auf Normal:** 1,7 Nächte je Leben; Stand am Morgen beim
  ersten Blick im Mittel HP 78, Satt 11, Fitness 14, Spaß 12, Hygiene 16. Auf
  Schwer HP 57, Satt 5, Fitness 5, Spaß 6, Hygiene 3.

**Konsequenz:** Die Standardwerte aus Runde K treffen die Ziele (Normal mit
3,4 % am unteren Rand). Das Ziel „Baby alle 20 min“ ([[decisions]], 2026-12-06)
erreicht Normal mit Abbau 80 % nicht mehr; das Baby verlangt etwa alle halbe
Stunde etwas. Die Zahlen aus 9.35 und 9.37 gelten für die damaligen Werte
([[konzept_spiel#Anspruch und Schwierigkeit]], [[konzept_spiel_tag#Allein gelassen]]).
