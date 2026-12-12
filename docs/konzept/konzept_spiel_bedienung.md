---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Bedienung

Teil von [[konzept_spiel]]. Wie der Spieler das Spiel mit drei Tasten bedient:
welche Taste wo was tut und wie die Screens zusammenhängen. Das vollständige
Tasten-Diagramm liegt als Arbeitsgrundlage unter
[tools/html-helper/spielablauf_tasten_diagramm.md](../../tools/html-helper/spielablauf_tasten_diagramm.md).

## Zusammenfassung

Drei Tasten: **L** (Taste 1), **M** (Taste 2), **R** (Taste 3). Im Zimmer
öffnet L den Status, M das Aktionsmenü, R schaltet das Licht. Menüs sind
Ringe: L und R wandern durch die Einträge, M wählt aus, und ein eigener
Eintrag „Zurück“ führt eine Ebene hinauf. Der Reset geht nur im Zimmer und
ist bewusst schwer auszulösen.

## Start und Ei-Auswahl

- Ohne Spielstand zeigt das Spiel „Neu“; M startet die Ei-Auswahl.
- Die Ei-Auswahl zeigt ein Ei: L und R blättern zwischen Kätzchen-, Hunde- und
  Eulen-Ei, am Ende geht es auf der anderen Seite weiter; M wählt das
  gezeigte Ei und führt ins Zimmer ([[konzept_spiel_leben#Ei-Auswahl]]). Die
  Ei-Auswahl hat kein „Zurück“.

## Zimmer

Der Hauptbildschirm ([[konzept_spiel#Präsentation]]). Ei-Phase, Schlaf,
Nickerchen, Betreuung (leeres Zimmer), Engel und Tot sind Varianten des
Zimmers, keine eigenen Screens.

| Taste | Wirkung |
|---|---|
| L | Status-Ansicht: die Balken der Werte, mit Marken bei 20 (starker Mangel) und 50 (leichter Mangel); jede Taste führt zurück ins Zimmer |
| M | öffnet das Aktionsmenü, Auswahl steht auf „Spielen“ |
| R | Licht an/aus umschalten; einschalten geht jederzeit, ausschalten von 18 bis 8 Uhr ([[konzept_spiel_tag#Das Licht]]) |

## Aktionsmenü

Ein Ring mit sieben Einträgen; L und R wandern in beide Richtungen, am Ende
geht es auf der anderen Seite weiter. M wählt aus.

```mermaid
flowchart LR
    Spielen <--> Füttern <--> Sauber["Sauber machen"] <--> Baden <--> Medizin <--> Betreuung <--> Zurück <--> Spielen
```

| Eintrag | M führt zu |
|---|---|
| Spielen | ein zufälliges Minispiel ([[konzept_spiel_minispiele]]) |
| Füttern | das Futter-Menü ([[#Futter-Menü]]) |
| Sauber machen | das Saubermach-Minispiel ([[konzept_spiel_minispiele#Pflege-Minispiele]]) |
| Baden | das Bade-Minispiel ([[konzept_spiel_minispiele#Pflege-Minispiele]]) |
| Medizin | „Pille anbieten“ |
| Betreuung | gibt das Tier in die Betreuung ([[#Betreuung und Sperrcode]]) |
| Zurück | zurück ins Zimmer |

Geht eine Aktion gerade nicht (z. B. Spielen bei Satt unter 30, Kuchen unter
HP 60, Abholen aus der Betreuung vor Ablauf der Mindestdauer), lehnt das Tier
ab. Unter HP 50 geht Spielen nur als ruhiges Spiel
([[konzept_spiel_werte#Spaß]]).

**Medizin abgelehnt:** Bei starkem Mangel (Satt, Spaß oder Hygiene unter 20)
nimmt das Tier die Pille nicht und zeigt das fehlende Bedürfnis (Hunger,
Langeweile oder Schmutz); die Pille wird nicht verbraucht. Das Kind kümmert
sich zuerst darum und bietet die Pille danach noch einmal an
([[konzept_spiel_werte#Wie HP zurückkommt]]).

## Futter-Menü

Ein Ring mit drei Einträgen: **Fisch** (Kätzchen und Eule; der
Fisch der Eule hat ein eigenes Bild, das später ersetzt werden kann),
**Knochen** (Hund), dazu **Kuchen** und **Zurück**. Beim
Öffnen steht die Auswahl auf der Mahlzeit des Tieres. M bietet das gewählte Futter dem Tier an; „Zurück“ führt ins
Aktionsmenü, die Auswahl steht dann auf „Füttern“. Was die Sorten bewirken:
[[konzept_spiel_werte#Futter]].

## Betreuung und Sperrcode

Ist die Betreuung aktiv, holt nur ein Sperrcode das Tier zurück: **L, dann R,
dann M**. Jede falsche Taste setzt den Code auf Anfang. So holt man das Tier
nicht aus Versehen ab, z. B. wenn das Gerät in der Schultasche liegt. Vor
Ablauf der Mindestdauer von einer Stunde nimmt das Gerät den Code nicht an
([[konzept_spiel_tag#Betreuung]]).

Die Abgabe selbst fragt nach („Wirklich abgeben?“), damit ein versehentliches
M das Tier nicht in die Betreuung schickt; antwortet das Kind „Ja“, geht die
Abgabe immer.

## Display aus

Nach 2 Minuten ohne Tastendruck geht das Display aus, damit das Gerät
Strom spart. Das Tier lebt in dieser Zeit ganz normal weiter. Jede Taste
schaltet das Display wieder ein und zeigt das Zimmer (in der Betreuung das
leere Zimmer); dieser erste Druck löst sonst nichts aus, ein offenes Menü
ist danach geschlossen.

Das gilt in jedem Screen, auch in einem Minispiel: Es wird dann abgebrochen
und zählt nicht (kein Spaß, keine Fitness-Kosten).

## Reset

Der Reset beendet das laufende Leben und führt zu „Neu“. Er geht nur im
Zimmer, auch im Engel- und im Tot-Bild, und ist bewusst schwer auszulösen,
damit er nicht aus Versehen passiert:

1. L und R zusammen 6 s halten,
2. ein Piepton bestätigt,
3. dann M 6 s halten.

**[offen]** Die Details des Ablaufs (Anzeige während des Haltens, was beim
Loslassen passiert).

## Offene Fragen

- **Ausgänge:** Wohin führen Minispiel, Saubermach- und Bade-Minispiel, „wird
  dem Tier angeboten“ und „Pille anbieten“, wenn sie fertig sind? Vorschlag:
  ein kurzes Ergebnis (frisst / lehnt ab, Punkte), dann ins Zimmer. Und
  „Betreuung deaktiviert“: Abhol-Animation, dann ins Zimmer?
- **Tasten in den Zimmer-Varianten:** Welche Tasten gelten in Ei-Phase,
  Schlaf, Nickerchen und Betreuung (im Engel- und Tot-Bild nur der Reset)?
- **Licht tagsüber:** Wie zeigt das Spiel, dass sich das Licht vor 18 Uhr
  nicht ausschalten lässt (z. B. das Tier schüttelt den Kopf)?
- **Ablehnungen:** Wie zeigt das Tier dem Kind, warum eine Aktion nicht geht?
  Für die Medizin steht es fest ([[#Aktionsmenü]]); die übrigen Aktionen sind
  offen.
- **Einstellungen:** Wo stellt der Spieler den Schwierigkeitsgrad ein, und wie
  sieht ein Screen zum Stellen der Uhr aus? Bis dahin zeigt das Gerät bei
  ungültiger Uhr „Uhr stellen“, gestellt wird über den PC ([[decisions]]).
- **Minispiele:** die Belegung von L, M und R je Spiel.
