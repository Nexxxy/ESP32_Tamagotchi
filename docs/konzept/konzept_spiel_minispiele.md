---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Minispiele

Teil von [[konzept_spiel]]. Kurze Geschicklichkeitsspiele, die der Spieler mit
dem Tier spielt. Jedes dauert höchstens 40 Sekunden, und das Ergebnis
bestimmt, wie viel Spaß es dem Tier bringt ([[konzept_spiel_werte#Spaß]]).
Die Werte der Wirkung stehen als Parameter in `params.json`
([[konzept_spiel#Wo die Zahlen stehen]]).

## Zusammenfassung

Spielen heißt: ein Minispiel spielen. Startet der Spieler das Spielen, wählt
das Spiel zufällig eines der Minispiele aus. Eine Runde endet spätestens nach
40 s. Jede Runde bringt Spaß, ein gutes Ergebnis noch mehr. Satt macht ein
Minispiel nicht, dafür ist allein das Füttern da. Daneben sind auch Sauber
machen und Baden kurze Minispiele.

## Regeln für alle Minispiele

- **Zufallsauswahl:** Ein Tastendruck aufs Spielen startet ein zufälliges
  Minispiel.
- **Höchstdauer 40 s:** Danach ist die Runde vorbei, auch wenn der Spieler
  noch nicht verloren hat.
- **Wirkung:** Jede Runde bringt Spaß als Grundwert (`aktionen.spielen_spass`),
  dazu einen Bonus bis `aktionen.spielen_bonus` je nach Punkten oder Distanz.
  Fitness kostet jede Runde `aktionen.spielen_fitness`, unabhängig vom
  Ergebnis.
- **Nur Spaß:** Minispiele wirken nicht auf Satt.
- **Wann gespielt werden kann:** HP ab `aktionen.spielen_ab_hp`, Fitness ab
  `aktionen.spielen_ab_fitness`, Satt ab `aktionen.spielen_ab_satt`
  ([[konzept_spiel#Aktionen]]). Unter der HP-Grenze ist nur ein ruhiges Spiel
  möglich: ein Teil des Spaßes und der Fitness-Kosten
  (`aktionen.spielen_krank_spass`, `aktionen.spielen_krank_fitness`;
  [[konzept_spiel_werte#Spaß]]). Aus voller Fitness reicht das nur für wenige
  Runden am Stück.

**[offen]** Wie rechnen sich Punkte bzw. Distanz je Spiel in den Bonus um?

## Die Spiele

### Wolken-Schießen

Der Spieler lässt Schüsse von oben nach unten fallen. Dazwischen liegt eine
Wolkendecke mit Lücken; ein Schuss, der durch eine Lücke trifft, gibt Punkte.
Es ist ein Schießspiel mit umgekehrter Richtung: von oben nach unten statt
von unten nach oben.

**[offen]** Was steuert der Spieler genau (Position, Zeitpunkt), worauf zielt
er unter den Wolken, und bewegen sich die Wolken?

### Hindernislauf

Das Tier läuft von selbst; der Spieler lässt es springen oder sich ducken,
um Hindernissen auszuweichen. Das Tempo und die Schwierigkeit steigen
laufend, bis die 40 s um sind. Die gelaufene Distanz ist das Ergebnis.

### Flatterflug

Das Tier fliegt durch eine Folge von Lücken; ein Tastendruck lässt es
aufsteigen, sonst sinkt es. Auch hier höchstens 40 s, die geflogene Distanz
ist das Ergebnis.

## Pflege-Minispiele

Auch Sauber machen und Baden laufen als kurze Minispiele, nicht nur als
Animation ([[konzept_spiel_bedienung#Aktionsmenü]]). Sie gehören nicht zur
Zufallsauswahl des Spielens und bringen keinen Spaß, sondern machen das
Häufchen weg bzw. das Tier sauber. Schläft das Tier, weckt Spielen und Baden es
(auch wenn das Tier ablehnt), Sauber machen nur, wenn es ausgeführt wird; ohne
Häufchen schläft das Tier weiter ([[konzept_spiel_bedienung#Ablehnungen]]).

**[offen]** Wie die beiden ablaufen, wie lange sie dauern und ob das Ergebnis
zählt (z. B. mehr Hygiene bei gutem Ergebnis).

## Platzhalter bis zur Umsetzung

Solange die Minispiele nicht gebaut sind, gibt es für Spielen, Sauber machen,
Baden und Medizin keinen Ablauf: Die Aktion wirkt sofort und gelingt (Spielen
zählt als voll gelungen), das Tier zeigt das Ergebnis im Zimmer der Aktion und
geht dann nach `Home` zurück ([[konzept_spiel_bedienung#Platzhalter „coming soon“]], technisch
Vorhaben „Spielkern“ in [[todo]]). Die echten Minispiele ersetzen diesen Platzhalter.

## Offene Fragen

- Welche Tasten bedienen die Minispiele (springen, ducken, flattern)?
- Hängt die Schwierigkeit von der Altersstufe oder den Werten ab (z. B.
  langsameres Tier bei niedriger Fitness)?
- Gibt es einen Highscore?
