---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: virtuelles Haustier

Einstieg ins Spielkonzept: ein virtuelles Haustier im Stil eines Tamagotchi,
mit eigener Figur und eigenen Mechaniken. Hier steht nur, **wie sich das
Spiel spielt**, nicht wie es gebaut wird; die Umsetzung gehört nach [[arch]]
und [[spec]].

## Arbeitsweise

- Präsens, als Zielbild: „Das Tier schläft nachts“, nicht „es soll schlafen“.
- Offene Punkte stehen mit **[offen]** im Text oder unter
  [[#Offene Fragen]]; alles ohne Markierung gilt als gesetzt.
- Steht etwas fest und hatte Alternativen, kommt das Warum als Zeile nach
  [[decisions]] (Topic `spiel`).
- Wird ein Abschnitt zu groß, wandert er in eine eigene Note
  `konzept_spiel_<teil>`. Hier bleiben zwei, drei Sätze Zusammenfassung und
  der Link, und der Teil wird unter [[#Teile]] eingetragen.

## Teile

- [[konzept_spiel_werte]]: die sechs Werte des Tieres, ihre Stufen und die
  Balancing-Werte
- [[konzept_spiel_leben]]: Altersstufen vom Ei bis zum Engel, die beiden Enden
- [[konzept_spiel_minispiele]]: die Minispiele (höchstens 40 s, Ergebnis
  wirkt auf die Werte)
- [[konzept_spiel_tag]]: Tag und Nacht, das Licht, Schlafen und Aufwachen

## Vision

Der Spieler wählt ein Ei, daraus schlüpft ein Kätzchen oder ein Hund. Er hält
das Tier am Leben, indem er sich um seine Werte kümmert: füttern, spielen,
schlafen lassen, pflegen, bei Bedarf Medizin geben.

## Designsäulen

_Drei bis fünf Leitsätze, an denen jede Idee gemessen wird._

## Kern-Loop

_Was tut der Spieler in einer typischen Minute, an einem Tag, über Wochen?_

## Das Tier

Es gibt ein Kätzchen und einen Hund. Das Aussehen ist rein kosmetisch: Beide
haben dieselben Werte, Regeln und Aktionen.

## Lebenszyklus

1. **Ei-Auswahl:** Das Spiel beginnt mit der Wahl eines Eis.
2. **Schlüpfen:** Nach 15 bis 30 Minuten schlüpft das Tier.
3. **Altersstufen:** Baby, Kind, Jugendlicher, Erwachsen, Alt. Jede Stufe
   ändert Hunger, Spieltrieb und Krankheitsrate; zusammen dauern sie gut
   zweieinhalb Wochen.
4. **Ende:** Überlebt das Tier die Stufe „Alt“, fliegt es als Engel in den
   Himmel (gutes Ende). Fällt HP vorher auf 0, stirbt es (schlechtes Ende).
   Danach geht es nur mit dem Reset weiter: Taste 1 und Taste 3 zusammen
   10 s gedrückt halten.

Details, Dauern und offene Fragen: [[konzept_spiel_leben]].

## Bedürfnisse und Werte

Das Tier hat sechs Werte: **HP**, **Satt**, **Fitness**, **Langeweile**,
**Hygiene** und **Krankheit**. Sie sinken mit der Zeit oder durch Aktionen,
und ihre Stufen bestimmen das Verhalten, z. B. spielt das Tier nur bei hoher
HP und ausreichender Fitness. Bei HP 0 stirbt es. Details:
[[konzept_spiel_werte]].

**Rangfolge der Bedürfnisse:** Essen vor Schlafen vor Spielen. Ein hungriges
Tier will zuerst fressen, ein müdes zuerst schlafen, erst dann spielen.

## Aktionen

| Aktion | Wirkung | Geht nur, wenn |
|---|---|---|
| Füttern | Satt steigt (Menge **[offen]**) | Satt unter 80 |
| Spielen | startet ein zufälliges Minispiel ([[konzept_spiel_minispiele]]); Fitness −20, Langeweile +50 | HP mindestens 80, Fitness mindestens 40 |
| Medizin | hilft bei HP unter 50 (Wirkung **[offen]**) | **[offen]** |
| Licht aus / an | bei Licht aus und Nacht schläft das Tier ein; Schlaf lässt Fitness steigen und hilft bei niedriger HP (Raten **[offen]**); Regeln: [[konzept_spiel_tag]] | Licht aus ab 18 Uhr |
| Säubern | macht ein Häufchen weg (Wirkung auf Hygiene **[offen]**) | ein Häufchen liegt da |
| Reset | neues Spiel | Taste 1 + 3, 10 s halten |

**[offen]** Weitere Aktionen.

## Zeit und Rhythmus

Die Werte sinken in Echtzeit mit festen Raten, z. B. Satt −1 je 5 min
([[konzept_spiel_werte#Balancing-Werte]]). Ein volles Tier ist so nach gut
8 Stunden am Verhungern.

Tag und Nacht folgen der echten Uhr: Ein Fenster zeigt von 7 bis 18 Uhr die
Sonne, sonst den Mond. Ab 18 Uhr kann der Spieler das Licht ausschalten, dann
schläft das Tier nach wenigen Minuten ein. Es wacht erst auf, wenn es
ausgeschlafen ist und das Licht wieder an ist. Das Licht schaltet nie von
selbst. Der Nachtschlaf ist die Schonzeit ([[#Anspruch und Schwierigkeit]]).
Tagsüber macht das Tier Nickerchen, wenn man es in Ruhe lässt; jede Aktion
weckt es und kostet etwas Fitness. Details: [[konzept_spiel_tag]].

Ist das Gerät aus, lebt das Tier weiter; beim Einschalten wird nachgerechnet,
aber nie zum Nachteil des Spielers: Das Tier stirbt nicht und wird nicht
müder, kann aber hungrig, gelangweilt oder mit einem Häufchen dasitzen
([[konzept_spiel_tag#Wenn das Gerät aus ist]]).

**[offen]** Werte im Schlaf ([[konzept_spiel_tag#Offene Fragen]]).

## Entwicklung und Persönlichkeit

_Wie prägt die Pflege das Tier? Verzweigungen, Formen, Eigenschaften._

## Konsequenzen

Vernachlässigung kostet HP, bei HP 0 stirbt das Tier endgültig
([[konzept_spiel_werte#HP]]): das schlechte Ende, das Tier liegt mit
Kreuzchen-Augen da. Gute Pflege bis zum Schluss belohnt das gute Ende, den
Engel ([[konzept_spiel_leben#Enden]]). Alle 15 Minuten kann das Tier krank
werden, je nach Altersstufe unterschiedlich oft
([[konzept_spiel_werte#Krankheit]]).

**[offen]** Folgen von Krankheit, Launen.

## Anspruch und Schwierigkeit

Das Tier ist fordernd: Es will alle ein bis zwei Stunden etwas, wer es einen
halben Tag allein lässt, riskiert seinen Tod. Schonzeit gibt es nur im
Nachtschlaf. Den Engel zu erreichen ist eine echte Leistung.

Wie viel Aufmerksamkeit das Tier braucht, hängt von der Altersstufe ab
([[konzept_spiel_leben#Stufen]]). Am meisten fordert das Baby, etwa alle 10 bis
20 Minuten: Wer das Spiel gerade gestartet hat, will etwas zu tun haben.

**Schwierigkeitsgrad:** Ein Multiplikator auf alle Strafen verschärft das
Spiel, ohne die Regeln zu ändern.

| Stufe | Multiplikator |
|---|---|
| Normal (Standard) | ×1,00 |
| Schwer | ×1,10 |
| Ultra | ×1,25 |

**[offen]**

- Was zählt als Strafe? Vorschlag: alles, was dem Tier schadet, also die
  Abbauraten der Werte, der HP-Verlust und die Chance je Krankheitswurf.
  Die Wirkung von Aktionen (Füttern, Medizin, Schlaf) bleibt gleich.
- Wie und wann der Spieler den Schwierigkeitsgrad einstellt, klärt das
  Detailkonzept.

## Minispiele und Beschäftigung

Spielen heißt: ein zufälliges Minispiel von höchstens 40 Sekunden, z. B. ein
Hindernislauf oder ein Flatterflug. Das Ergebnis bestimmt, wie satt das Tier
danach ist. Details: [[konzept_spiel_minispiele]].

**[offen]** Wie passt der Satt-Gewinn aus dem Minispiel zur Aktion Füttern?

## Präsentation

Das Tier zeigt seinen Zustand durch Verhalten, z. B. liegt es bei niedriger
HP nur herum.

Das Tier lebt in einem Zimmer mit einem Fenster, in dem Sonne oder Mond zu
sehen sind, und einer Lampe, deren Licht der Spieler schaltet
([[konzept_spiel_tag]]).

_Stil, Animationen, Töne._

## Rahmenbedingungen

Die Hardware begrenzt das Gameplay:

- **3-Zoll-Display:** Alles, was der Spieler wissen muss, passt auf einen
  kleinen Bildschirm.
- **Lautsprecher:** Töne stehen fürs Spiel zur Verfügung.
- **3 Tasten:** Die gesamte Bedienung läuft über drei Tasten, inklusive
  Tastenkombinationen (Reset: 1 + 3).
- Plattform ist ein ESP32-Board; die technischen Details stehen in [[arch]].

**[offen]** Tastenbelegung (z. B. Auswahl / Bestätigen / Zurück), wofür Töne
eingesetzt werden (Hinweise wie „hat Hunger“?), wie oft man draufschaut und
wie lange eine Sitzung dauert.

## Offene Fragen

Übergreifend; die Fragen zu einzelnen Werten stehen in
[[konzept_spiel_werte]].

- Hygiene und Krankheit sind noch nicht ausgearbeitet.
- Ei-Auswahl, Reset und Stufenwechsel: [[konzept_spiel_leben#Offene Fragen]].
- Minispiele und Satt: [[konzept_spiel_minispiele#Regeln für alle Minispiele]].
- Tastenbelegung: [[#Rahmenbedingungen]].

## Ideen-Parkplatz

_Ideen, die noch keinen festen Platz haben und einsortiert werden müssen._
