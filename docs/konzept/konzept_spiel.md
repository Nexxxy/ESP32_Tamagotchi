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

**Stand: High-Level-Konzept 1.0.** Die Spielidee ist rund und
widerspruchsfrei; alles, was mit **[offen]** markiert ist, gehört zur
Feinplanung (Zahlen, Detailregeln, Ablauf einzelner Screens).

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

- [[konzept_spiel_werte]]: die fünf Werte des Tieres, der Zustand krank,
  ihre Stufen und die Balancing-Werte
- [[konzept_spiel_leben]]: Altersstufen vom Ei bis zum Engel, die beiden Enden
- [[konzept_spiel_minispiele]]: die Minispiele (höchstens 40 s, Ergebnis
  wirkt auf den Spaß) und die Pflege-Minispiele
- [[konzept_spiel_tag]]: Tag und Nacht, das Licht, Schlafen und Aufwachen,
  Betreuung, Gerät aus
- [[konzept_spiel_bedienung]]: die drei Tasten, Zimmer, Ring-Menüs, Sperrcode
  und Reset

## Vision

Der Spieler wählt ein Ei, daraus schlüpft ein Kätzchen, ein Hund oder eine
Eule. Er hält
das Tier am Leben, indem er sich um seine Werte kümmert: füttern, spielen,
schlafen lassen, sauber machen, baden, bei Bedarf Medizin geben. Wer es durch
alle Altersstufen bringt, sieht es am Ende als Engel in den Himmel fliegen.

## Designsäulen

1. **Fordernd, aber fair.** Bedürfnisse entstehen regelmäßig, die Balken
   sinken aber langsam, sodass Zeit zum Reagieren bleibt. Betreuung und
   Ausschalten töten nie, ein vergessenes Licht auch nicht. Der Engel ist eine
   echte Leistung.
2. **Ruhig.** Das Tier ruft nie, der Spieler sieht selbst nach. Töne gibt es
   nur als Rückmeldung.
3. **Einfach, auch für Kinder.** Jedes Bedürfnis hat seine Hauptaktion;
   Kuchen ist die bewusste Ausnahme. Die Zustände sind klar (krank, also
   Medizin). Drei Tasten, alle Ring-Menüs funktionieren gleich.
4. **Ein Tier mit eigenem Rhythmus.** Es lebt nach der echten Uhr, macht
   Nickerchen, und der Nachtschlaf braucht Dunkelheit. Kleine Überraschungen
   (Zufallskrankheit, ausgelostes Minispiel) halten es lebendig.
5. **Jedes Leben ist einmalig.** Der Tod ist endgültig, das Leben hat ein
   festes Ende, und von einem Leben bleibt nichts gespeichert, bis auf den
   Engel-Zähler ([[konzept_spiel_leben#Enden]]). Licht und Betreuung sind
   Rituale der Verantwortung.

## Kern-Loop

- **In einer Minute:** draufschauen, Verhalten und Balken lesen (Status auf
  Taste L), die passende Aktion wählen (füttern, sauber machen, baden,
  Medizin oder ein Minispiel von 40 s) und zurück ins Zimmer.
- **An einem Tag:** Morgens das Licht an und das Tier aufwachen lassen,
  füttern, vor der Schule in die Betreuung geben. Nachmittags abholen und
  spielen, denn der Spaß ist gesunken. Ein Nickerchen respektieren. Ab 18 Uhr
  das Licht aus, das Tier schläft.
- **Über Wochen:** Das Tier durchläuft die Altersstufen, und jede fordert
  anders: Das Baby will viel, der Jugendliche ist anstrengend, der Erwachsene
  ruhig, der Alte anfällig. Nach knapp zweieinhalb Wochen kommt der Engel oder
  vorher der Tod. Dann folgt ein neues Ei.

## Das Tier

Es gibt ein Kätzchen, einen Hund und eine Eule. Das Aussehen ist rein
kosmetisch: Alle drei haben dieselben Werte, Regeln und Aktionen.

## Lebenszyklus

1. **Ei-Auswahl:** Das Spiel beginnt mit der Wahl zwischen drei Eiern; am
   Muster erkennt man, ob ein Kätzchen, ein Hund oder eine Eule schlüpft.
2. **Schlüpfen:** Nach 15 bis 30 Minuten schlüpft das Tier.
3. **Altersstufen:** Baby, Kind, Jugendlicher, Erwachsen, Alt. Jede Stufe
   ändert Hunger, Spieltrieb und Krankheitsrate; zusammen dauern sie etwa
   17 Tage. Das Tier altert nur, solange das Gerät an ist.
4. **Ende:** Überlebt das Tier die Stufe „Alt“, fliegt es als Engel in den
   Himmel (gutes Ende). Fällt HP vorher auf 0, stirbt es (schlechtes Ende).
   Danach geht es nur mit dem Reset weiter, der bewusst schwer auszulösen ist
   ([[konzept_spiel_bedienung#Reset]]). Er führt zu „Neu“ und damit zur
   Ei-Auswahl.

Details, Dauern und offene Fragen: [[konzept_spiel_leben]].

## Bedürfnisse und Werte

Das Tier hat fünf Werte: **HP**, **Satt**, **Fitness**, **Spaß** und
**Hygiene**. Sie sinken mit der Zeit oder durch Aktionen, und ihre Stufen
bestimmen das Verhalten. Jeder Mangel kostet HP: Hunger, Müdigkeit,
Langeweile, ein liegengebliebenes Häufchen, zu lange nicht gebadet. Ohne
Mangel erholt sich HP langsam von selbst. Unter HP 50 ist das Tier **krank**,
bei HP 0 stirbt es. Details: [[konzept_spiel_werte]].

**Rangfolge der Bedürfnisse:** Essen vor Schlafen vor Spielen. Ein hungriges
Tier will zuerst fressen, ein müdes zuerst schlafen, erst dann spielen.

## Aktionen

| Aktion | Wirkung | Geht nur, wenn |
|---|---|---|
| Füttern | Fisch (Kätzchen und Eule; die Eule mit eigenem Bild), Knochen (Hund): viel Satt. Kuchen: wenig Satt, schnell Spaß, kostet HP ([[konzept_spiel_werte#Futter]]) | Satt unter 80; Kuchen nur ab HP 60 |
| Spielen | startet ein zufälliges Minispiel ([[konzept_spiel_minispiele]]); Fitness −20, Spaß +30 plus Bonus bis +20 je nach Ergebnis; unter HP 50 nur als ruhiges Spiel (halber Spaß, halbe Fitness-Kosten) | Fitness mindestens 40, Satt mindestens 30; HP mindestens 50 (darunter ruhiges Spiel) |
| Sauber machen | macht über ein kurzes Minispiel ein Häufchen weg; die Hygiene bleibt gleich (+0), es stoppt nur den Abfluss des liegenden Häufchens; Gestank und Fliegen verschwinden | ein Häufchen liegt da |
| Baden | ein kurzes Minispiel; Hygiene steigt (Menge **[offen]**) | **[offen]** |
| Medizin | Pille anbieten; gibt einen Heil-Buff, der eine Stunde lang HP regeneriert (Rate **[offen]**); bei starkem Mangel lehnt das Tier ab und zeigt das fehlende Bedürfnis, bei Müdigkeit und Häufchen hält der Heil-Buff HP höchstens an ([[konzept_spiel_werte#Wie HP zurückkommt]]) | das Tier ist krank (HP unter 50) und hat keinen starken Mangel |
| Betreuung | gibt das Tier ab, z. B. für die Schule (mit Rückfrage); später mit Sperrcode abholen ([[konzept_spiel_tag#Betreuung]]) | Abgabe jederzeit; abholen nach mindestens 1 h, spätestens nach 10 h von selbst |
| Licht an / aus | bei Licht aus und Nacht schläft das Tier ein ([[konzept_spiel_tag]]) | Licht an jederzeit; Licht aus von 18 bis 8 Uhr |
| Reset | neues Spiel ([[konzept_spiel_bedienung#Reset]]) | nur im Zimmer, mehrstufige Tastenfolge |

## Zeit und Rhythmus

Die Werte sinken in Echtzeit mit festen Raten, z. B. Satt −1 je 5 min als
Grundrate, auf Normal mit 80 % davon, also −1 je 6,25 min
([[konzept_spiel_werte#Balancing-Werte]]). Ein volles Tier ist so nach gut
8 Stunden am Verhungern (Satt unter 20).

Tag und Nacht folgen der echten Uhr: Ein Fenster zeigt von 7 bis 18 Uhr die
Sonne, sonst den Mond. Ab 18 Uhr kann der Spieler das Licht ausschalten, dann
schläft das Tier nach wenigen Minuten ein; einschalten kann er es jederzeit.
Ausschalten ist immer eine Handlung des Spielers. Der **Nachtschlaf** von 18 bis 7 Uhr ist die
Schonzeit: Die Werte sinken stark gebremst, HP sinkt nie. Ab 7 Uhr laufen die
Werte normal, auch wenn das Tier noch schläft; spätestens um 8 Uhr ist es
taghell, und das Tageslicht weckt ein ausgeschlafenes Tier. Ausschlafen hat
also seinen Preis. Bleibt das Licht an und das Tier wach, gibt es keine
Schonzeit, aber eine **unruhige Nacht** mit gedämpften Regeln: Das Tier ist am
Morgen hungrig und müde, aber am Leben ([[konzept_spiel_tag#Unruhige Nacht]]).

Tagsüber macht ein müdes Tier ein **Nickerchen**, wenn man es lässt, und holt
dabei Fitness auf. Aktionen wie Füttern, Baden oder Spielen wecken es und
kosten etwas Fitness. Details: [[konzept_spiel_tag]].

Für die Schule gibt der Spieler das Tier in die **Betreuung**: Dort wird es
versorgt und stirbt nicht, vermisst den Spieler aber und verliert Spaß
([[konzept_spiel_tag#Betreuung]]). Sieht der Spieler lange nicht nach dem
Tier, gibt es dafür keinen Schutz ([[konzept_spiel_tag#Allein gelassen]]).

Bei **ausgeschaltetem Gerät** stirbt das Tier nicht, altert nicht und wird
nicht müder; HP bleibt unverändert. Hunger, Häufchen und Langeweile wachsen
aber weiter ([[konzept_spiel_tag#Wenn das Gerät aus ist]]).

## Entwicklung und Persönlichkeit

Die Pflege prägt das Tier nicht: Jedes Kätzchen wird gleich, jeder Hund
und jede Eule auch.
Pflege entscheidet nur, ob das Tier überlebt und den Engel erreicht. Es gibt
keine Verzweigungen, Formen oder Charakterzüge; je Tier und Altersstufe
genügt ein Satz Grafiken.

## Konsequenzen

Vernachlässigung kostet HP, bei HP 0 stirbt das Tier endgültig
([[konzept_spiel_werte#HP]]): das schlechte Ende, das Tier liegt mit
Kreuzchen-Augen da. Gute Pflege bis zum Schluss belohnt das gute Ende, den
Engel ([[konzept_spiel_leben#Enden]]).

Unter HP 50 ist das Tier krank. Sehr selten trifft es eine Zufallskrankheit,
auch bei guter Pflege: Es verliert auf einen Schlag 60 % seiner aktuellen HP,
was es krank macht, aber nie tötet. Medizin heilt über eine Stunde, nicht
sofort ([[konzept_spiel_werte#Krankheit]]).

## Anspruch und Schwierigkeit

Das Tier ist fordernd: Es will alle ein bis zwei Stunden etwas, wer es einen
halben Tag allein lässt, riskiert seinen Tod; einen einmal vergessenen
Schultag übersteht es auf Normal meist ([[konzept_spiel_tag#Allein gelassen]]).
Schutz gibt es nur im
Nachtschlaf, in der unruhigen Nacht, in der Betreuung und bei ausgeschaltetem
Gerät, und jeder dieser Schutz ist begrenzt; für bloßes Nicht-Hinschauen gibt
es keinen. Den Engel zu erreichen ist eine echte Leistung.

Wie viel Aufmerksamkeit das Tier braucht, hängt von der Altersstufe ab
([[konzept_spiel_leben#Stufen]]). Am meisten fordern Baby und Jugend: Ein
aufmerksamer Spieler muss beim Baby etwa alle halbe Stunde etwas tun, damit er
gleich nach dem Start etwas zu tun hat ([[research_spiel_balancing#^9-39]]).

„Fordernd“ heißt: Ein Bedürfnis **entsteht** in diesem Takt, es eilt aber
nicht sofort. Die Balken sinken langsam, der Spieler hat genug Zeit zu
reagieren. Das Tier ruft nicht; der Spieler sieht selbst nach
([[#Präsentation]]).

**Schwierigkeitsgrad:** Drei Stufen verschärfen das Spiel, ohne die Regeln zu
ändern. Jede Stufe hat für jede Art von Strafe einen eigenen Faktor; die
Stufen unterscheiden sich über Abbau und HP-Verlust:

| Stufe | Abbau | HP-Verlust | Krankheitschance |
|---|---|---|---|
| Normal (Standard) | 80 % | 70 % | 100 % |
| Schwer | 120 % | 85 % | 100 % |
| Ultra | 165 % | 85 % | 100 % |

Als Strafe zählen: der **Abbau** (Satt, Fitness, Spaß, Hygiene und der Schmutz
je liegendem Häufchen), die **HP-Verluste aus Mängeln** und die **Chance der
Zufallskrankheit**. Nicht berührt werden der HP-Preis des Kuchens, das Wecken,
die Wirkung der Aktionen (Füttern, Medizin, Schlaf) und die HP-Erholung. Die
Krankheitschance ist auf allen Stufen gleich: Eine eigene Chance je Stufe
wirkte nicht, weil Krankheit mit Medizin sofort heilbar ist. Die Werte der
Grundraten sind die Konzeptwerte; Normal läuft mit 80 % davon, also ein Fünftel
langsamer. Normal hat zugleich den niedrigeren HP-Verlust, damit ein einmal
vergessener Schultag überlebbar bleibt ([[decisions]]).

Die Stufen trennen deutlich: In der Simulation stirbt das Tier eines normal
aufmerksamen Kindes auf Normal selten (etwa 3 %), auf Schwer etwa jedes vierte
Mal (24 %) und auf Ultra etwas weniger als jedes zweite Mal (45 %). Ein aktives
Kind verliert so gut wie nie ein Tier, ein faules immer (gewollt:
Vernachlässigung tötet). Das normale Kind braucht dafür etwa 37 (Normal), 48
(Schwer) und 56 Minuten (Ultra) Pflege am Tag
([[research_spiel_balancing#^9-39]], [[decisions]]). Zwischen 21 und 7 Uhr
stirbt in der Simulation kein Tier.

**[offen]**

- Wie und wann der Spieler den Schwierigkeitsgrad einstellt. Härter wird das
  Spiel über diesen Grad, nicht über andere HP-Verluste.

## Minispiele und Beschäftigung

Spielen heißt: ein zufälliges Minispiel von höchstens 40 Sekunden, z. B. ein
Hindernislauf oder ein Flatterflug. Jede Runde bringt Spaß, ein gutes
Ergebnis bringt einen Bonus. Satt macht nur das Füttern. Auch Sauber machen
und Baden sind kurze Minispiele. Details: [[konzept_spiel_minispiele]].

## Präsentation

Das Tier zeigt seinen Zustand durch Verhalten, z. B. liegt es bei niedriger
HP nur herum.

Das Tier lebt in einem Zimmer mit einem Fenster, in dem Sonne oder Mond zu
sehen sind, und einer Lampe, deren Licht der Spieler schaltet
([[konzept_spiel_tag]]).

**Ruhiges Gerät:** Das Tier ruft nicht nach dem Spieler, weder mit Ton noch
mit Blinken. Seine Bedürfnisse zeigt es nur auf dem Display, über die Balken
und sein Verhalten. Töne gibt es ausschließlich als Rückmeldung auf das, was
der Spieler gerade tut, z. B. beim Fressen, im Minispiel, beim Schlüpfen oder
beim Reset.

**Stil: Pixel-Art, retro.** Kleine Sprites (Größenordnung 32×32 Pixel), groß
hochskaliert, mit begrenzter Farbpalette und wenigen Animationsphasen (etwa
2 bis 4 je Bewegung). Das hält den Speicherbedarf klein, ist auf dem kleinen
Display gut lesbar und passt zum Genre: Die Speichergrenze wird zum Stil.

**[offen]** Wie die Grafiken entstehen (selbst zeichnen, freie Grafiken mit
passender Lizenz, generieren und nachbearbeiten, beauftragen).

## Rahmenbedingungen

Die Hardware begrenzt das Gameplay:

- **3-Zoll-Display:** Alles, was der Spieler wissen muss, passt auf einen
  kleinen Bildschirm.
- **Lautsprecher:** nur für Rückmeldungs-Töne, nie zum Rufen
  ([[#Präsentation]]).
- **3 Tasten:** Die gesamte Bedienung läuft über drei Tasten (L, M, R).
  Im Zimmer öffnet L den Status, M das Aktionsmenü, R schaltet das Licht.
  Menüs sind Ringe mit einem eigenen Eintrag „Zurück“. Details:
  [[konzept_spiel_bedienung]].
- **Echte Uhr:** Das Gerät behält die Uhrzeit auch im ausgeschalteten
  Zustand. Gestellt wird sie nur bei der Ersteinrichtung oder beim Reset; wie,
  klärt die technische Planung.
- **Klein und machbar:** Der Speicher ist knapp. Der Umfang ist deshalb
  bewusst begrenzt (keine Prägung, kein Album, Pixel-Art); was nicht in den
  Speicher passt, kommt nicht ins Spiel.
- Plattform ist ein ESP32-Board; die technischen Details stehen in [[arch]].

**[offen]** Wie oft man draufschaut und wie lange eine Sitzung dauert.
Erste Simulationsbefunde dazu: [[research_spiel]].

## Offene Fragen

Übergreifend; die Fragen zu einzelnen Teilen stehen in den Teil-Notes.

- Hygiene: Häufchen und Baden im Detail ([[konzept_spiel_werte#Hygiene]]).
- Stufenwechsel und Engel-Ende: [[konzept_spiel_leben#Offene Fragen]].
- Ausgänge der Screens, Zustände des Zimmers, Einstellungen, Reset-Ablauf:
  [[konzept_spiel_bedienung#Offene Fragen]].
- Spannungsbogen: Die letzten zehn Tage (Erwachsen, Alt) sind die ruhigsten.
  Reicht das, oder braucht das Alter mehr Gefahr?

## Ideen-Parkplatz

_Ideen, die noch keinen festen Platz haben oder bewusst zurückgestellt sind._

- **Erinnerungsalbum:** Nach jedem Ende (Engel oder Tot) kommt das Tier ins
  Album, mit Bild, Art, erreichter Altersstufe und Ende; Ansporn für weitere
  Leben. Vorerst nicht vorgesehen, wegen des knappen Speichers
  ([[decisions]]).
- **Charakterzug aus der Kindheit:** Wie das Tier als Kind gepflegt wurde,
  prägt es fürs Leben, z. B. verspielt (Spaß sinkt schneller, Minispiele
  bringen mehr), verfressen oder verschlafen. Umsetzbar als Faktoren auf die
  Raten wie bei den Altersstufen, ohne neue Grafik. Vorerst nicht vorgesehen,
  um den Umfang klein zu halten ([[#Entwicklung und Persönlichkeit]]).
