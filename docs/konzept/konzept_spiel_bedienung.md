---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Bedienung

Teil von [[konzept_spiel]]. Wie der Spieler das Spiel mit drei Tasten bedient:
welche Taste wo was tut und wie die Screens zusammenhängen. Bedien-Details der
Firmware (Haltezeiten, Display-Aus, Sperrcode) sind keine Parameter und stehen
hier als Text; alle Spielwerte stehen als Parameter-Pfad in `params.json`
([[konzept_spiel#Wo die Zahlen stehen]]). Das vollständige
Tasten-Diagramm liegt als Arbeitsgrundlage unter
[tools/html-helper/spielablauf_tasten_diagramm.md](../../tools/html-helper/spielablauf_tasten_diagramm.md).

## Zusammenfassung

Drei Tasten: **L** (Taste 1), **M** (Taste 2), **R** (Taste 3). Im Zimmer
öffnet L den Status, M das Aktionsmenü, R schaltet das Licht. Menüs sind
Ringe: L und R wandern durch die Einträge, M wählt aus, und ein eigener
Eintrag „Zurück“ führt eine Ebene hinauf. Der Reset geht nur im Zimmer und
ist bewusst schwer auszulösen.

Ein einzelner Tastendruck zählt beim Loslassen, gleich wie lange die Taste
gehalten wurde. War während des Griffs eine zweite Taste unten (L und R
zusammen für den Reset oder das versteckte Menü), löst keine der beiden ihren
Einzeldruck aus. Jeder Tastendruck ist zugleich ein Blick des Spielers auf das
Tier ([[konzept_spiel_tag]], Regler `allein.*`), auch einer, der sonst nichts
bewirkt.

## Start und Ei-Auswahl

- Ohne Spielstand zeigt das Spiel „Neu“; M startet die Ei-Auswahl.
- Die Ei-Auswahl zeigt ein Ei: L und R blättern zwischen Kätzchen-, Hunde- und
  Eulen-Ei, am Ende geht es auf der anderen Seite weiter; M wählt das
  gezeigte Ei und führt ins Zimmer ([[konzept_spiel_leben#Ei-Auswahl]]). Die
  Ei-Auswahl hat kein „Zurück“.
- Beim Eulen-Ei gibt es zusätzlich ein verstecktes Menü für den
  Schwierigkeitsgrad ([[#Schwierigkeitsgrad]]).

## Schwierigkeitsgrad

Der Grad (Normal, Schwer, Ultra; [[konzept_spiel#Anspruch und Schwierigkeit]])
wird in einem versteckten Menü gewählt, das es nur beim Eulen-Ei der
Ei-Auswahl gibt:

1. Beim Eulen-Ei L und R zusammen 5 s halten.
2. Ein Ring mit Normal, Schwer und Ultra erscheint; L und R wandern durch die
   Einträge.
3. M übernimmt den gezeigten Grad und führt zurück zum Eulen-Ei; von dort geht
   es wie sonst mit M ins Zimmer.

Wer den Griff nicht macht, spielt auf Normal. Der Grad gilt für das ganze
Leben; ein neuer Grad ist erst nach dem Reset und einer neuen Ei-Auswahl
möglich. Das Menü ist versteckt: Es gibt keinen sichtbaren Eintrag dafür.

## Zimmer

Der Hauptbildschirm ([[konzept_spiel#Präsentation]]). Er zeigt das Tier in
`current_room`: meist `Home`, während eines Ergebnisses das Zimmer der Aktion
([[#Ergebnis und Ausgang]]). Ei-Phase, Schlaf und
Nickerchen sind Varianten des Zimmers, keine eigenen Screens. Die Tasten
wirken in jeder Variante gleich (Tabelle). Das gilt auch für das volle
Aktionsmenü im Ei: Ein Ei pflegt man nicht, darum lehnt es dort jede
Pflege-Aktion ab (Kreuz, [[#Ablehnungen]]); nichts beschleunigt das Schlüpfen.
Das Licht ist dagegen ein Zustand des Zimmers: R schaltet die Lampe auch im Ei,
das Ei merkt davon nichts, nach dem Schlupf wirkt die Lampe wie sonst auf das
Tier. Ab `schlaf.taghell_ab` geht die Lampe auch im Ei von selbst an.

Betreuung, Engel und Geist gehören nicht zum Zimmer, jede ist eine eigene Szene
mit eigener Belegung: In der Betreuung zählen alle drei Tasten nur für den
Sperrcode ([[#Betreuung und Sperrcode]]), bei Engel und Geist geht nur der Reset
([[#Reset]]).

Das Tier im Zimmer zeigt immer genau einen Zustand (hungrig, krank, schläft,
frisst …); welcher bei mehreren Gründen zu sehen ist, regelt der Vorrang in
[[konzept_spiel_grafik#Welcher Zustand zu sehen ist]].

| Taste | Wirkung |
|---|---|
| L | Status-Ansicht: vier Balken für HP, Satt, Fitness und Spaß, je mit Icon und Prozent und mit Marken an den Zonen-Grenzen: starker Mangel (`hp.verhungern_unter`, `hp.langeweile_unter`) und leichter Mangel (`hp.mittel_unter`); ist das Tier krank, steht das Thermometer darunter. Hygiene hat keinen Balken, der Schmutz ist am Tier zu sehen ([[konzept_spiel_grafik#Menüs]]). Jede Taste führt zurück ins Zimmer |
| M | öffnet das Aktionsmenü, Auswahl steht auf „Spielen“ |
| R | Licht an/aus umschalten, jederzeit (Tag, Nacht, Ei, schlafendes Tier); es gibt keine Ablehnung und kein Ergebnis-Bild ([[konzept_spiel_tag#Das Licht]]) |

## Aktionsmenü

Ein Ring mit sieben Einträgen; L und R wandern in beide Richtungen, am Ende
geht es auf der anderen Seite weiter. M wählt aus.

```mermaid
flowchart LR
    Spielen <--> Füttern <--> Sauber["Sauber machen"] <--> Baden <--> Medizin <--> Betreuung <--> Zurück <--> Spielen
```

| Eintrag | M führt zu |
|---|---|
| Spielen | ein zufälliges Minispiel ([[konzept_spiel_minispiele]]); vorerst ein Platzhalter ([[#Platzhalter „coming soon“]]) |
| Füttern | das Futter-Menü ([[#Futter-Menü]]) |
| Sauber machen | das Saubermach-Minispiel ([[konzept_spiel_minispiele#Pflege-Minispiele]]); vorerst ein Platzhalter |
| Baden | das Bade-Minispiel ([[konzept_spiel_minispiele#Pflege-Minispiele]]); vorerst ein Platzhalter |
| Medizin | „Pille anbieten“; vorerst ein Platzhalter |
| Betreuung | gibt das Tier in die Betreuung ([[#Betreuung und Sperrcode]]) |
| Zurück | zurück ins Zimmer |

Geht eine Aktion gerade nicht (z. B. Spielen bei Satt unter
`aktionen.spielen_ab_satt`, Kuchen unter HP `aktionen.kuchen_ab_hp`, Abholen
aus der Betreuung vor Ablauf der Mindestdauer `betreuung.min_dauer`), lehnt das
Tier ab ([[#Ablehnungen]]). Unter HP `aktionen.spielen_ab_hp` geht Spielen nur
als ruhiges Spiel ([[konzept_spiel_werte#Spaß]]).

**Medizin abgelehnt:** Bei starkem Mangel (Satt, Spaß oder Hygiene unter der
Schwelle der starken Zone: `hp.verhungern_unter`, `hp.langeweile_unter`,
`hygiene.dreckig_unter`) nimmt das Tier die Pille nicht und zeigt das fehlende Bedürfnis (Hunger,
Langeweile oder Schmutz); die Pille wird nicht verbraucht. Das Kind kümmert
sich zuerst darum und bietet die Pille danach noch einmal an
([[konzept_spiel_werte#Wie HP zurückkommt]]).

### Ablehnungen

Jede Ablehnung sieht gleich aus: Das Tier schüttelt den Kopf und zeigt ein
kleines Symbol für den Grund. So lernt das Kind die Regeln am Spiel selbst und
muss nicht raten, warum etwas nicht geht. Beispiele: ein voller Bauch für
„satt“, Zzz für „zu müde“, eine Uhr mit der Restzeit beim Abholen vor der
Mindestdauer, ein Kreuz für „geht noch nicht“ (jede Aktion im Ei). Das Licht
lehnt nie ab: Es lässt sich jederzeit ein- und ausschalten
([[konzept_spiel_tag#Das Licht]]). Bei der Medizin ist das Symbol das fehlende
Bedürfnis (Hunger, Langeweile, Schmutz), eine Uhr, solange die letzte Pille
noch wirkt; einem gesunden Tier gibt man keine Pille: nur Kopfschütteln, kein
Symbol.

**Schläft das Tier**, kann es kein „Nein“ zeigen, ohne wach zu sein: Füttern,
Kuchen, Baden, Spielen und Medizin wecken es, auch wenn sie abgelehnt werden;
das wache Tier schüttelt dann den Kopf mit dem Symbol wie gewohnt. Das Wecken
kostet Fitness und Spaß (`schlaf.wecken_kosten`, `schlaf.wecken_spass`). **Sauber
machen** weckt das Tier nur, wenn es ausgeführt wird (dieselben Kosten): Ein
schlafendes Tier kann nicht nach `Utility` gehen. Gibt es nichts zu reinigen,
bleibt die Ablehnung stumm, das Tier schläft weiter, weder Kopfschütteln noch
Symbol noch Ergebnis-Bild ([[konzept_spiel_tag#Aktionen in der Nacht]]).

### Ergebnis und Ausgang

Eine Aktion wirkt sofort beim Auswählen. Danach geht das Tier in das Zimmer
der Aktion: Spielen in den `Playroom`, Füttern in die `Kitchen`, Sauber machen
in den `Utility`, Baden in den `Bathroom`, Medizin in den `Sickroom`. Es läuft
aus dem Bild, das Zimmer wechselt, es kommt herein. Erst **ab der Ankunft**
läuft das Ergebnis-Bild, 5 s für alle fünf Aktionen, wie lange der Weg auch
dauert (langsame Arten und Babys laufen länger): Das Kind soll das Ergebnis
sehen und wartet dafür. Fressen, Baden und die Pille haben ihr Pflege-Bild;
bei Spielen und Sauber machen zeigt das Tier im Zimmer seinen normalen Zustand
([[konzept_spiel_grafik#Welcher Zustand zu sehen ist]]). Beim Sauber machen
sind die Häufchen weg, wenn das Tier zurückkommt. Eine Ablehnung (Kopfschütteln
mit Symbol) bleibt in `Home` und dauert etwa 2 s; das Licht (R) zeigt nie ein
Bild.

Solange das Ergebnis-Bild steht, auch auf dem Hinweg, tun die Tasten nichts
(auch L und R zusammen nicht): Das Kind soll das Ergebnis sehen, statt es
wegzudrücken. Danach geht es zurück auf den Screen Zimmer, nicht ins Menü, und
das Tier läuft nach `Home`. Auf dem Heimweg wirken die Tasten schon wieder;
wählt das Kind eine neue Aktion, geht das Tier nach der Ankunft in `Home` weiter
in deren Zimmer. Nach dem Heimweg zeigt `Home`, was die Aktion bewirkt hat (nach
einer reichlichen Mahlzeit kein Hunger mehr; reicht eine kleine Portion nicht,
bleibt das Tier hungrig und will noch einmal gefüttert werden); unterwegs läuft
das Tier nur und zeigt keinen Zustand. M öffnet das Aktionsmenü bei Bedarf
wieder. Schlüpft das Tier oder entwickelt es sich gerade, ersetzt dieses Bild
das Ergebnis-Bild, und das Tier ist sofort wieder in `Home`.

### Platzhalter „coming soon“

Bis die Minispiele feststehen, gibt es für Spielen, Baden, Sauber machen und
Medizin kein Minispiel: Die Aktion wirkt sofort und gelingt. Spielen zählt als
voll gelungen, Sauber machen entfernt alle Häufchen auf einmal. Alle vier
zeigen ihr Ergebnis im Zimmer der Aktion ([[#Ergebnis und Ausgang]]); Baden und
Medizin mit ihrem Pflege-Bild (Baden, Pille), Spielen und Sauber machen ohne
eigenes Bild. Ein eigenes „coming soon“ erscheint nicht.
Lehnt das Tier ab, gilt die Ablehnung unverändert (Kopfschütteln und Symbol).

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
Ablauf der Mindestdauer (`betreuung.min_dauer`) nimmt das Gerät den Code nicht an
([[konzept_spiel_tag#Betreuung]]).

Die Abgabe selbst fragt nach („Wirklich abgeben?“), damit ein versehentliches
M das Tier nicht in die Betreuung schickt; antwortet das Kind „Ja“, geht die
Abgabe immer.

## Display aus

Nach 2 Minuten ohne Tastendruck geht das Display aus, damit das Gerät
Strom spart. Das Tier lebt in dieser Zeit ganz normal weiter. Jede Taste
schaltet das Display wieder ein und zeigt das Zimmer (in der Betreuung, bei
Engel und Geist deren eigene Szene); dieser erste Druck löst sonst nichts aus
(er zählt aber als Blick), ein offenes Menü ist danach geschlossen.

Das gilt in jedem Screen, auch in einem Minispiel: Es wird dann abgebrochen
und zählt nicht (kein Spaß, keine Fitness-Kosten).

## Reset

Der Reset beendet das laufende Leben und führt zu „Neu“. Er geht nur im
Zimmer sowie in der Engel- und der Geist-Szene und ist bewusst schwer auszulösen,
damit er nicht aus Versehen passiert:

1. L und R zusammen 6 s halten,
2. ein Piepton bestätigt,
3. dann M 6 s halten.

**[offen]** Die Details des Ablaufs (Anzeige während des Haltens, was beim
Loslassen passiert).

## Offene Fragen

- **Abholen aus der Betreuung:** Gibt es eine Abhol-Animation, bevor das Zimmer
  erscheint?
- **Minispiele:** die Belegung von L, M und R je Spiel.
