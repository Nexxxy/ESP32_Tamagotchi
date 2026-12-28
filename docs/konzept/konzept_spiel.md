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
- Zahlen, die ein Parameter des Simulators sind, stehen nicht im Konzept,
  sondern als Parameter-Pfad ([[#Wo die Zahlen stehen]]).

## Wo die Zahlen stehen

Die einzige Quelle aller Zahlen ist `tools/sim/schema/params.json`: je
Parameter ein Pfad (`path`, z. B. `abbau.satt`), ein Standardwert (`def`) und
ein Hilfetext. Daraus entstehen die Standardwerte der Spiellogik und die
Konfigurationsdatei `tools/html-helper/sim-config.yml`. Das Konzept nennt
deshalb für Raten, Grenzen, Uhrzeiten, Dauern, Faktoren und Schwierigkeits-
werte nur den Pfad in Code-Schrift und sagt, was dort geschieht; so kann im
Text kein Wert der Konfiguration widersprechen. Den Wert sieht man dort bzw.
im Pflege-Simulator ([[howto_pflege_sim]]).

Pfad-Schreibweise: `<gruppe>.<name>`, z. B. `hp.krank_unter`; `<stufe>` steht
für die Altersstufe (baby, kind, jugend, erwachsen, alt:
`alter.<stufe>.hunger`), `<grad>` für den Schwierigkeitsgrad (leicht, normal,
schwer, ultra: `schwierigkeit.<grad>.abbau`).

Als Text bleiben Bedien-Details der Firmware ohne Parameter (drei Tasten,
Haltezeiten für Reset und verstecktes Menü, Display-Aus, Sperrcode,
Animationsdauern, Minispiel-Höchstdauer), Ziel-Größen des Balancings und
Stückzahlen. Messergebnisse (Todesraten, Pflegeminuten, Schultag-Quoten) stehen
nicht hier, sondern in [[research_spiel_balancing]].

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
- [[konzept_spiel_grafik]]: alle Bilder und Animationen als Baum, mit dem
  ersten Platzhalter-Satz und Vorschlägen, die Bilder sparen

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
5. **Jedes Leben ist einmalig.** Das Ende ist endgültig (Engel oder Geist),
   das Leben hat ein festes Ende, und von einem Leben bleibt nur der
   Engel-Zähler ([[konzept_spiel_leben#Enden]]). Licht und Betreuung sind
   Rituale der Verantwortung.

## Kern-Loop

- **In einer Minute:** draufschauen, Verhalten und Balken lesen (Status auf
  Taste L), die passende Aktion wählen (füttern, sauber machen, baden,
  Medizin oder ein Minispiel von 40 s) und zurück ins Zimmer.
- **An einem Tag:** Morgens das Licht an und das Tier aufwachen lassen,
  füttern, vor der Schule in die Betreuung geben. Nachmittags abholen und
  spielen, denn der Spaß ist gesunken. Ein Nickerchen respektieren. Abends
  das Licht aus, das Tier schläft.
- **Über Wochen:** Das Tier durchläuft die Altersstufen, und jede fordert
  anders: Das Baby will viel, der Jugendliche ist anstrengend, der Erwachsene
  ruhig, der Alte anfällig. Nach der Stufe „Alt“ kommt der Engel oder vorher
  der Geist. Dann folgt ein neues Ei.

## Das Tier

Es gibt ein Kätzchen, einen Hund und eine Eule. Das Aussehen ist rein
kosmetisch: Alle drei haben dieselben Werte, Regeln und Aktionen.

## Lebenszyklus

1. **Ei-Auswahl:** Das Spiel beginnt mit der Wahl zwischen drei Eiern; am
   Muster erkennt man, ob ein Kätzchen, ein Hund oder eine Eule schlüpft.
2. **Schlüpfen:** Nach einer zufälligen Zeit zwischen `alter.ei_min` und
   `alter.ei_max` schlüpft das Tier.
3. **Altersstufen:** Baby, Kind, Jugendlicher, Erwachsen, Alt. Jede Stufe
   ändert Hunger, Spieltrieb und Krankheitsrate; ihre Dauer steht in
   `alter.<stufe>.dauer`. Das Tier altert nur, solange das Gerät an ist.
4. **Ende:** Überlebt das Tier die Stufe „Alt“, fliegt es als Engel in den
   Himmel (gutes Ende). Fällt HP vorher auf 0, wird es zum Geist (schlechtes
   Ende); das Tier stirbt nicht.
   Danach geht es nur mit dem Reset weiter, der bewusst schwer auszulösen ist
   ([[konzept_spiel_bedienung#Reset]]). Er führt zur Ei-Auswahl.

Details, Dauern und offene Fragen: [[konzept_spiel_leben]].

## Bedürfnisse und Werte

Das Tier hat fünf Werte: **HP**, **Satt**, **Fitness**, **Spaß** und
**Hygiene**. Sie sinken mit der Zeit oder durch Aktionen, und ihre Stufen
bestimmen das Verhalten. Jeder Mangel kostet HP: Hunger, Müdigkeit,
Langeweile, ein liegengebliebenes Häufchen, zu lange nicht gebadet. Ohne
Mangel erholt sich HP langsam von selbst. Unter HP `hp.krank_unter` ist das
Tier **krank**, bei HP 0 wird es zum Geist. Details: [[konzept_spiel_werte]].

**Rangfolge der Bedürfnisse:** Essen vor Schlafen vor Spielen. Ein hungriges
Tier will zuerst fressen, ein müdes zuerst schlafen, erst dann spielen.
**Medizin** geht Futter und Spielen vor: Ein krankes Tier nimmt die Pille immer,
auch wenn es hungrig oder gelangweilt ist.

## Aktionen

| Aktion | Wirkung | Geht nur, wenn |
|---|---|---|
| Füttern | Fisch (Kätzchen und Eule; die Eule mit eigenem Bild), Knochen (Hund): viel Satt (`aktionen.fisch_satt`). Kuchen: wenig Satt, schnell Spaß, kostet HP (`aktionen.kuchen_satt`, `aktionen.kuchen_spass`, `aktionen.kuchen_hp`; [[konzept_spiel_werte#Futter]]) | Satt unter `aktionen.fuettern_unter`; Kuchen nur ab HP `aktionen.kuchen_ab_hp` |
| Spielen | startet ein zufälliges Minispiel ([[konzept_spiel_minispiele]]); Fitness-Kosten `aktionen.spielen_fitness`, Spaß `aktionen.spielen_spass` plus Bonus bis `aktionen.spielen_bonus` je nach Ergebnis; unter HP `aktionen.spielen_ab_hp` nur als ruhiges Spiel (Teil des Spaßes und der Fitness-Kosten: `aktionen.spielen_krank_spass`, `aktionen.spielen_krank_fitness`) | Fitness mindestens `aktionen.spielen_ab_fitness`, Satt mindestens `aktionen.spielen_ab_satt`; HP mindestens `aktionen.spielen_ab_hp` (darunter ruhiges Spiel) |
| Sauber machen | macht über ein kurzes Minispiel ein Häufchen weg; es gibt keine Hygiene zurück (`hygiene.sauber`), sondern stoppt nur den Abfluss des liegenden Häufchens; Gestank und Fliegen verschwinden; weckt ein schlafendes Tier, wenn es ausgeführt wird ([[konzept_spiel_tag#Aktionen in der Nacht]]) | ein Häufchen liegt da |
| Baden | ein kurzes Minispiel; Hygiene plus `hygiene.baden` ([[konzept_spiel_werte#Balancing-Werte]]) | Hygiene unter `hygiene.baden_unter` (ein sauberes Tier lässt sich nicht baden) |
| Medizin | Pille anbieten; das kranke Tier nimmt sie immer und bekommt einen Heil-Buff, der `hp.medizin_dauer` Minuten lang zusätzlich HP regeneriert (`hp.medizin_hp`); er wirkt auch bei Mängeln voll, deren Verluste normal weiter abgehen. So lange ruht das Tier im `Sickroom`, grüne Plus-Zeichen steigen um es auf ([[konzept_spiel_werte#Wie HP zurückkommt]]) | das Tier ist krank (HP unter `hp.krank_unter`) und die letzte Pille wirkt nicht mehr |
| Betreuung (nicht auf Leicht) | gibt das Tier ab, z. B. für die Schule (mit Rückfrage); später mit Sperrcode abholen ([[konzept_spiel_tag#Betreuung]]) | Abgabe jederzeit; abholen nach mindestens `betreuung.min_dauer`, spätestens nach `betreuung.max_dauer` von selbst |
| Licht an / aus | Zustand des Zimmers; bei Licht aus und Nacht schläft das Tier ein ([[konzept_spiel_tag]]) | jederzeit, in jedem Zustand; das Tier lehnt nie ab |
| Reset | neues Spiel ([[konzept_spiel_bedienung#Reset]]) | nur im Zimmer und in der Engel- bzw. Geist-Szene, mehrstufige Tastenfolge |

## Zeit und Rhythmus

Die Werte sinken in Echtzeit mit festen Grundraten (`abbau.satt`,
`abbau.fitness`, `abbau.spass`, `abbau.hygiene`), skaliert mit dem Abbau-Faktor
des Schwierigkeitsgrads (`schwierigkeit.<grad>.abbau`) und den Faktoren der
Altersstufe ([[konzept_spiel_werte#Balancing-Werte]]). Ein volles Tier ist so
erst nach vielen Stunden am Verhungern (Satt unter `hp.verhungern_unter`).

Tag und Nacht folgen der echten Uhr: Ein Fenster zeigt von
`schlaf.schonzeit_bis` bis `schlaf.schonzeit_ab` die Sonne, sonst den Mond. Das
Licht kann der Spieler jederzeit ein- und ausschalten; schaltet er es nachts
aus, schläft das Tier nach wenigen Minuten ein (`schlaf.einschlafen`).
Ausschalten ist immer eine Handlung des Spielers. Der
**Nachtschlaf** von `schlaf.schonzeit_ab` bis `schlaf.schonzeit_bis` ist die
Schonzeit: Die Werte sinken stark gebremst, HP sinkt nie. Danach laufen die
Werte normal, auch wenn das Tier noch schläft; spätestens ab `schlaf.taghell_ab`
ist es taghell, und das Tageslicht weckt ein ausgeschlafenes Tier. Ausschlafen
hat also seinen Preis. Bleibt das Licht an und das Tier wach, gibt es keine
Schonzeit, aber eine **unruhige Nacht** mit gedämpften Regeln: Das Tier ist am
Morgen hungrig und müde, aber am Leben ([[konzept_spiel_tag#Unruhige Nacht]]).

Tagsüber macht ein müdes Tier ein **Nickerchen**, wenn man es lässt, und holt
dabei Fitness auf. Aktionen wie Füttern, Baden oder Spielen wecken es und
kosten etwas Fitness. Details: [[konzept_spiel_tag]].

Für die Schule gibt der Spieler das Tier in die **Betreuung**: Dort wird es
versorgt und verliert keine HP, vermisst den Spieler aber und verliert Spaß
([[konzept_spiel_tag#Betreuung]]). Sieht der Spieler lange nicht nach dem
Tier, gibt es dafür keinen Schutz ([[konzept_spiel_tag#Allein gelassen]]).

Bei **ausgeschaltetem Gerät** verliert das Tier keine HP, altert nicht und wird
nicht müder; HP bleibt unverändert. Hunger, Häufchen und Langeweile wachsen
aber weiter ([[konzept_spiel_tag#Wenn das Gerät aus ist]]).

## Entwicklung und Persönlichkeit

Die Pflege prägt das Tier nicht: Jedes Kätzchen wird gleich, jeder Hund
und jede Eule auch.
Pflege entscheidet nur, ob das Tier überlebt und den Engel erreicht. Es gibt
keine Verzweigungen, Formen oder Charakterzüge; je Tier und Altersstufe
genügt ein Satz Grafiken.

## Konsequenzen

Vernachlässigung kostet HP, bei HP 0 endet das Leben endgültig
([[konzept_spiel_werte#HP]]): das schlechte Ende, das Tier wird zum Geist. Gute Pflege bis zum Schluss belohnt das gute Ende, den
Engel ([[konzept_spiel_leben#Enden]]).

Unter HP `hp.krank_unter` ist das Tier krank. Selten trifft es eine
Zufallskrankheit, auch bei guter Pflege: Es verliert auf einen Schlag einen
Teil seiner aktuellen HP (`hp.krankheit_verlust`), was es krank macht, aber nie
zum Geist führt. Medizin heilt über die Dauer des Heil-Buffs (`hp.medizin_dauer`), nicht
sofort ([[konzept_spiel_werte#Krankheit]]).

## Anspruch und Schwierigkeit

Das Tier ist fordernd: Es will regelmäßig etwas, wer es einen halben Tag
allein lässt, riskiert das Geist-Ende; einen einmal vergessenen Schultag übersteht
es auf Normal meist ([[konzept_spiel_tag#Allein gelassen]]).
Schutz gibt es nur im
Nachtschlaf, in der unruhigen Nacht, in der Betreuung und bei ausgeschaltetem
Gerät, und jeder dieser Schutz ist begrenzt; für bloßes Nicht-Hinschauen gibt
es keinen. Den Engel zu erreichen ist eine echte Leistung.

Wie viel Aufmerksamkeit das Tier braucht, hängt von der Altersstufe ab
([[konzept_spiel_leben#Stufen]]). Am meisten fordern Baby und Jugend: Ein
aufmerksamer Spieler hat beim Baby oft etwas zu tun, damit er gleich nach dem
Start etwas zu tun hat (gemessener Takt: [[research_spiel_balancing#^9-39]]).

„Fordernd“ heißt: Ein Bedürfnis **entsteht** in diesem Takt, es eilt aber
nicht sofort. Die Balken sinken langsam, der Spieler hat genug Zeit zu
reagieren. Das Tier ruft nicht; der Spieler sieht selbst nach
([[#Präsentation]]).

**Schwierigkeitsgrad:** Normal, Schwer und Ultra verschärfen das Spiel, ohne die
Regeln zu ändern; darunter liegt Leicht mit eigenen Sonderregeln (unten). Jede
Stufe, auch Leicht, hat für jede Art von Strafe einen eigenen Faktor; Normal,
Schwer und Ultra unterscheiden sich über Abbau und HP-Verlust:

| Stufe | Abbau | HP-Verlust | Krankheitschance |
|---|---|---|---|
| Leicht | `schwierigkeit.leicht.abbau` | `schwierigkeit.leicht.hp_verlust` | `schwierigkeit.leicht.krankheit` |
| Normal (Standard) | `schwierigkeit.normal.abbau` | `schwierigkeit.normal.hp_verlust` | `schwierigkeit.normal.krankheit` |
| Schwer | `schwierigkeit.schwer.abbau` | `schwierigkeit.schwer.hp_verlust` | `schwierigkeit.schwer.krankheit` |
| Ultra | `schwierigkeit.ultra.abbau` | `schwierigkeit.ultra.hp_verlust` | `schwierigkeit.ultra.krankheit` |

Die Werte sind Faktoren in Prozent auf die jeweilige Strafart; welche Stufe
gilt, wählt `schwierigkeit.stufe` (im Spiel das versteckte Menü). Als Strafe
zählen: der **Abbau** (Satt, Fitness, Spaß, Hygiene und der Schmutz je
liegendem Häufchen), die **HP-Verluste aus Mängeln** und die **Chance der
Zufallskrankheit**. Nicht berührt werden der HP-Preis des Kuchens, das Wecken,
die Wirkung der Aktionen (Füttern, Medizin, Schlaf) und die HP-Erholung. Die
Krankheitschance ist auf Normal, Schwer und Ultra gleich, weil eine eigene
Chance je Stufe nicht wirkte (Krankheit ist mit Medizin sofort heilbar); Leicht
trifft sie seltener. Normal läuft mit
einem geringeren Abbau-Faktor als die anderen Stufen, also langsamer als die
Grundraten, und hat zugleich den niedrigeren HP-Verlust, damit ein einmal
vergessener Schultag überlebbar bleibt ([[decisions]]).

Die Stufen trennen deutlich. Ziel des Balancings ist für das Profil „normal
aufmerksames Kind“: Das Leben endet auf Normal selten als Geist (Ziel 5 %; in
Simulator und Research heißt dieses Ende „Tod“), auf Schwer
etwa jedes vierte Mal (25 %) und auf Ultra etwas weniger als jedes zweite Mal
(46 %). Ein aktives Kind verliert so gut wie nie ein Tier, ein faules immer
(gewollt: Vernachlässigung führt zum Geist). Die gemessenen Raten, die Pflegeminuten
am Tag und die Schultag-Quoten stehen in
[[research_spiel_balancing#^9-39]] ([[decisions]]; die Raten mit der häufigeren
Zufallskrankheit stehen im Log). In der unruhigen Nacht
wird in der Simulation kein Tier zum Geist.

**Leicht** ist das Angebot für kleine Kinder. Die Stufe hat eigene, mildere
Faktoren und dazu Sonderregeln:

- Das Licht spielt keine Rolle, das Tier schläft nach der Uhr
  ([[konzept_spiel_tag#Schlaf auf Leicht]]).
- Es gibt keine Betreuung.
- HP fällt nicht unter `schwierigkeit.leicht.hp_boden`, das Tier wird also kein
  Geist. Diese Sicherung entfällt nur, wenn `schwierigkeit.leicht.tage_ohne_pflege`
  Tage lang bei eingeschaltetem Gerät keine Pflege war und Satt, Fitness, Spaß und
  Hygiene alle höchstens `schwierigkeit.leicht.werte_unter` sind. Die nächste
  Pflege setzt sie wieder ein; ein Blick oder das Licht zählt nicht als Pflege.

Die Balancing-Ziele gelten für die drei anderen Stufen; der Pflege-Simulator
führt auch Leicht als eigene Stufe.

Der Spieler wählt den Grad nicht im normalen Menü, sondern in einem versteckten
Menü, das es nur beim Eulen-Ei der Ei-Auswahl gibt; ohne diesen Griff gilt
Normal, und der Grad gilt für das ganze Leben
([[konzept_spiel_bedienung#Schwierigkeitsgrad]]). Härter wird das Spiel über
diesen Grad, nicht über andere HP-Verluste.

## Minispiele und Beschäftigung

Spielen heißt: ein zufälliges Minispiel von höchstens 40 Sekunden. Das erste ist
der Hindernislauf, weitere wie der Flatterflug sollen folgen. Jede Runde bringt
Spaß, ein gutes Ergebnis bringt einen Bonus. Satt macht nur das Füttern. Auch
Sauber machen und Baden sollen kurze Minispiele werden. Details: [[konzept_spiel_minispiele]].

## Präsentation

Das Tier zeigt seinen Zustand durch Verhalten, z. B. liegt es bei niedriger
HP nur herum.

Das Tier lebt in `Home`, einem Zimmer mit einem Fenster, in dem Sonne oder
Mond zu sehen sind, und einer Lampe, deren Licht der Spieler schaltet
([[konzept_spiel_tag]]). Für eine Pflege geht es in das Zimmer der Aktion:
`Playroom` (Spielen), `Kitchen` (Füttern), `Utility` (Sauber machen),
`Bathroom` (Baden), `Sickroom` (Medizin). Dort zeigt es das Ergebnis und läuft
danach zurück, auch wenn es die Aktion ablehnt
([[konzept_spiel_bedienung#Ergebnis und Ausgang]]). Solange die Medizin wirkt,
ruht es statt in `Home` im `Sickroom`, grüne Plus-Zeichen steigen um es auf
([[konzept_spiel_bedienung#Zimmer]]): Das Kind soll deutlich sehen, dass die
Medizin wirkt.
Die Zimmer heißen überall so wie in der Grafik; das Zimmer, in dem das Tier
gerade ist, heißt `current_room`.

**Ruhiges Gerät:** Das Tier ruft nicht nach dem Spieler, weder mit Ton noch
mit Blinken. Seine Bedürfnisse zeigt es nur auf dem Display, über die Balken
und sein Verhalten. Töne gibt es ausschließlich als Rückmeldung auf das, was
der Spieler gerade tut, z. B. beim Fressen, im Minispiel, beim Schlüpfen oder
beim Reset.

**Stil: Pixel-Art, retro.** Kleine Figuren, groß hochskaliert, mit
begrenzter Farbpalette und wenigen Animationsphasen (etwa 2 bis 4 je
Bewegung). Das hält den Speicherbedarf klein, ist auf dem kleinen Display gut
lesbar und passt zum Genre: Die Speichergrenze wird zum Stil.

Die Grafiken entstehen prozedural in der Grafik-Bibliothek **LUXEL** des
Grafik-Entwicklers: Tiere aus Art und Seed, dazu Zimmer, Symbole, Menüs und
Screens, ohne gespeicherte Bitmaps ([[konzept_spiel_grafik]], [[arch_visu]]).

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

- Pflege-Minispiele (Sauber machen, Baden): Ablauf und Dauer
  ([[konzept_spiel_minispiele#Pflege-Minispiele]]).
- Engel-Ende: [[konzept_spiel_leben#Offene Fragen]].
- Spannungsbogen: Die letzten Stufen (Erwachsen, Alt) sind die ruhigsten.
  Reicht das, oder braucht das Alter mehr Gefahr?

## Ideen-Parkplatz

_Ideen, die noch keinen festen Platz haben oder bewusst zurückgestellt sind._

- **Erinnerungsalbum:** Nach jedem Ende (Engel oder Geist) kommt das Tier ins
  Album, mit Bild, Art, erreichter Altersstufe und Ende; Ansporn für weitere
  Leben. Vorerst nicht vorgesehen, wegen des knappen Speichers
  ([[decisions]]).
- **Charakterzug aus der Kindheit:** Wie das Tier als Kind gepflegt wurde,
  prägt es fürs Leben, z. B. verspielt (Spaß sinkt schneller, Minispiele
  bringen mehr), verfressen oder verschlafen. Umsetzbar als Faktoren auf die
  Raten wie bei den Altersstufen, ohne neue Grafik. Vorerst nicht vorgesehen,
  um den Umfang klein zu halten ([[#Entwicklung und Persönlichkeit]]).
