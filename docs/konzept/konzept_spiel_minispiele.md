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
Minispiel nicht, dafür ist allein das Füttern da. Gebaut ist der
[[#Hindernislauf]]; bis es weitere Spiele gibt, trifft die Auswahl immer ihn.
Daneben sind auch Sauber machen und Baden als kurze Minispiele gedacht.

## Regeln für alle Minispiele

- **Zufallsauswahl:** Ein Tastendruck aufs Spielen startet ein zufälliges
  Minispiel.
- **Höchstdauer 40 s:** Danach ist die Runde vorbei, auch wenn der Spieler
  noch nicht verloren hat.
- **Wirkung:** Jede Runde bringt Spaß als Grundwert (`aktionen.spielen_spass`),
  dazu einen Bonus bis `aktionen.spielen_bonus`. Jedes Spiel meldet seinen
  Erfolg als Zahl von 0 bis 100 %, und dieser Anteil des Bonus kommt dazu.
  Fitness kostet jede Runde `aktionen.spielen_fitness`, unabhängig vom
  Ergebnis.
- **Nur Spaß:** Minispiele wirken nicht auf Satt.
- **Wann gespielt werden kann:** HP ab `aktionen.spielen_ab_hp`, Fitness ab
  `aktionen.spielen_ab_fitness`, Satt ab `aktionen.spielen_ab_satt`
  ([[konzept_spiel#Aktionen]]). Es zählt der Moment, in dem der Spieler
  „Spielen“ wählt: Was dann erlaubt ist, gilt, auch wenn die Werte auf dem Weg
  ins Spielzimmer noch sinken. Unter der HP-Grenze ist es ein ruhiges Spiel: Das
  schwache Tier spielt dasselbe Minispiel, es wirkt aber nur zum Teil auf Spaß
  und Fitness
  (`aktionen.spielen_krank_spass`, `aktionen.spielen_krank_fitness`;
  [[konzept_spiel_werte#Spaß]]). Aus voller Fitness reicht das nur für wenige
  Runden am Stück.
- **Für alle gleich schwer:** Schwierigkeitsgrad, Altersstufe und Werte des
  Tieres ändern nichts am Spiel. Es wird nur im Lauf der Runde schwerer.
- **Ohne Text:** Titelbild, Runde und Ergebnis kommen ohne Schrift aus, weil
  nicht alle Kinder schon lesen können.
- **Kein Abbruch:** Der Spieler kann eine Runde nicht abbrechen, sie ist nach
  kurzer Zeit von selbst vorbei. Fällt der Strom aus, zählt sie nicht: kein Spaß,
  keine Fitness-Kosten.
- **Das Tier wartet:** Während der Runde wird das Tier nicht gerechnet. Die
  vergangene Spielzeit holt es danach nach.

## Ablauf einer Runde

1. Der Spieler wählt „Spielen“. Ein schlafendes Tier wacht auf. Geht es gerade
   nicht, lehnt das Tier ab ([[konzept_spiel_bedienung#Ablehnungen]]), und es gibt
   keine Runde.
2. Das Tier läuft in den `Playroom`.
3. Das Titelbild des Spiels steht 3 s. Danach geht es ohne Countdown los, das
   erste Hindernis lässt etwas Zeit.
4. Die Runde läuft, höchstens 40 s. Das Display bleibt dabei an.
5. Die Spielfigur jubelt oder ist enttäuscht, dann stehen 3 s lang die Sterne:
   einer unter 40 % Erfolg, zwei bis 99 %, drei für 100 %. Leer geht niemand aus.
6. Jetzt erst wirkt die Runde. Das Tier freut sich im `Playroom` und läuft nach
   `Home` ([[konzept_spiel_bedienung#Ergebnis und Ausgang]]).

Technisch: [[spec_minigame]].

## Die Spiele

### Wolken-Schießen

Der Spieler lässt Schüsse von oben nach unten fallen. Dazwischen liegt eine
Wolkendecke mit Lücken; ein Schuss, der durch eine Lücke trifft, gibt Punkte.
Es ist ein Schießspiel mit umgekehrter Richtung: von oben nach unten statt
von unten nach oben.

**[offen]** Was steuert der Spieler genau (Position, Zeitpunkt), worauf zielt
er unter den Wolken, und bewegen sich die Wolken?

### Hindernislauf

Eine Spielfigur läuft von selbst über eine Wiese, der Spieler weicht mit ihr
Hindernissen aus. Es ist für alle dieselbe Figur, nicht das eigene Tier: So
braucht das Spiel nur einen Satz Bewegungen, egal welche Art und Altersstufe
das Tier hat.

| Taste | Wirkung |
|---|---|
| L | springen; immer gleich hoch, egal wie lange L gedrückt ist |
| R halten | ducken |
| M halten | bremsen: Die Figur fällt bis an den linken Rand zurück; loslassen bringt sie wieder in die Mitte |

Springen und Ducken gehen auch beim Bremsen. Ein Druck zählt sofort, nicht erst
beim Loslassen wie sonst im Gerät.

Das Tempo steigt laufend, und die Hindernisse kommen in Stufen dazu:

| Zeit | Hindernis | Ausweichen |
|---|---|---|
| ab Beginn | Kisten am Boden | springen |
| nach etwa 10 s | Vögel in Kopfhöhe | ducken |
| nach etwa 20 s | Steine von oben, in die Mitte oder nach links | bremsen bzw. nicht (mehr) bremsen |

Weil Steine auch links fallen, hilft es nicht, dauernd zu bremsen. Jeder Stein
kündigt sich an der Stelle an, an der er aufschlägt. Jede Strecke ist zu
schaffen, auch wenn man etwas zu spät drückt.

- **Zwei Herzen:** Jeder Treffer kostet eines, beim zweiten ist die Runde vorbei.
  Nach dem ersten ist die Figur kurz unverwundbar und blinkt.
- **Erfolg:** die überstandene Zeit im Verhältnis zu 40 s; 20 s sind 50 %. Ein
  einzelner Treffer kostet nichts, wenn man trotzdem durchkommt.
- **Tempo:** gemütlich, weil auch kleinere Kinder spielen.

### Flatterflug

Das Tier fliegt durch eine Folge von Lücken; ein Tastendruck lässt es
aufsteigen, sonst sinkt es. Auch hier höchstens 40 s, die geflogene Distanz
ist das Ergebnis.

## Pflege-Minispiele

Auch Sauber machen und Baden sollen kurze Minispiele werden, nicht nur eine
Animation ([[konzept_spiel_bedienung#Aktionsmenü]]). Sie gehören nicht zur
Zufallsauswahl des Spielens und bringen keinen Spaß, sondern machen das
Häufchen weg bzw. das Tier sauber. Schläft das Tier, weckt Spielen und Baden es
(auch wenn das Tier ablehnt), Sauber machen nur, wenn es ausgeführt wird; ohne
Häufchen schläft das Tier weiter ([[konzept_spiel_bedienung#Ablehnungen]]).

**[offen]** Wie die beiden ablaufen, wie lange sie dauern und ob das Ergebnis
zählt (z. B. mehr Hygiene bei gutem Ergebnis).

## Platzhalter bis zur Umsetzung

Solange die Pflege-Minispiele nicht gebaut sind, gibt es für Sauber machen,
Baden und Medizin keinen Ablauf: Die Aktion wirkt sofort und gelingt, das Tier
zeigt das Ergebnis im Zimmer der Aktion und geht dann zurück, nach `Home` bzw.
in den `Sickroom`, solange die Medizin wirkt
([[konzept_spiel_bedienung#Platzhalter „coming soon“]]).

## Offene Fragen

- Welche Tasten bedienen Wolken-Schießen und Flatterflug?
- Gibt es später einen Highscore ([[todo]])?
