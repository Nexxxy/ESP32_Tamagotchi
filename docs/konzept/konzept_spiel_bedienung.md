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

- Gibt es einen Spielstand, geht das Leben beim Einschalten dort weiter
  ([[konzept_spiel_tag#Wenn das Gerät aus ist]]). Ohne Spielstand beginnt das
  Spiel direkt mit der Ei-Auswahl.
- Die Ei-Auswahl zeigt ein Ei: L und R blättern zwischen Kätzchen-, Hunde- und
  Eulen-Ei, am Ende geht es auf der anderen Seite weiter; M wählt das
  gezeigte Ei und führt ins Zimmer ([[konzept_spiel_leben#Ei-Auswahl]]). Die
  Ei-Auswahl hat kein „Zurück“.
- Beim Eulen-Ei gibt es zusätzlich ein verstecktes Menü für den
  Schwierigkeitsgrad ([[#Schwierigkeitsgrad]]).

## Schwierigkeitsgrad

Der Grad (Leicht, Normal, Schwer, Ultra;
[[konzept_spiel#Anspruch und Schwierigkeit]]) wird in einem versteckten Menü
gewählt, das es nur beim Eulen-Ei der Ei-Auswahl gibt:

1. Beim Eulen-Ei L und R zusammen 5 s halten.
2. Ein Ring mit Leicht, Normal, Schwer, Ultra und Zurück erscheint, je Grad ein
   Symbol; er öffnet auf dem gerade gültigen Grad. L und R wandern durch die
   Einträge.
3. M übernimmt den gezeigten Grad („Zurück“ lässt ihn, wie er ist) und führt
   zurück zum Eulen-Ei. Der Grad gilt für jedes Ei, das danach gewählt wird,
   nicht nur für die Eule.

Wer den Griff nie macht, spielt auf Normal. Der Grad gilt für das ganze Leben;
ein neuer Grad ist erst nach dem Reset möglich. Der zuletzt gewählte Grad bleibt
über den Reset hinweg eingestellt: Eltern stellen ihn nur einmal ein.

Das Menü ist versteckt, der gültige Grad nicht: Sein Symbol steht klein rechts
unten in der Ei-Auswahl und in der Status-Ansicht, auch bei Normal. Für das Kind
ist es unwichtig, Eltern sehen, was gilt.

## Zimmer

Der Hauptbildschirm ([[konzept_spiel#Präsentation]]). Er zeigt das Tier in
`current_room`: meist `Home`, während eines Ergebnisses das Zimmer der Aktion
([[#Ergebnis und Ausgang]]). Solange die Medizin wirkt, ruht das Tier zwischen
den Aktionen im `Sickroom` statt in `Home`; grüne Plus-Zeichen steigen um es
auf, in jedem Zimmer, außer während eines Wegs. Schläft es dort, wenn die
Wirkung endet, bleibt es bis zum Aufwachen. Im Ei, in der Betreuung und nach
dem Lebensende ist es nie dort. Häufchen liegen sichtbar in `Home` und im
`Sickroom`, und bei Licht aus ist es nachts auch im `Sickroom` so dunkel wie in
`Home`. Beim Einschalten und wenn das Display wieder angeht, steht das Tier
direkt in seinem Zimmer. Ei-Phase, Schlaf und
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
| L | Status-Ansicht: vier Balken für HP, Satt, Fitness und Spaß, je mit Icon und Prozent und mit Marken an den Zonen-Grenzen: starker Mangel (`hp.verhungern_unter`, `hp.langeweile_unter`) und leichter Mangel (`hp.mittel_unter`); ist das Tier krank, steht das Thermometer darunter; solange die Medizin wirkt, links daneben ein grünes Plus, auch wenn das Tier schon gesund ist. Hygiene hat keinen Balken, der Schmutz ist am Tier zu sehen ([[konzept_spiel_grafik#Menüs]]). Jede Taste führt zurück ins Zimmer |
| M | öffnet das Aktionsmenü, Auswahl steht auf „Spielen“ |
| R | Licht an/aus umschalten, jederzeit (Tag, Nacht, Ei, schlafendes Tier); es gibt keine Ablehnung und kein Ergebnis-Bild ([[konzept_spiel_tag#Das Licht]]) |

## Aktionsmenü

Ein Ring mit sieben Einträgen; L und R wandern in beide Richtungen, am Ende
geht es auf der anderen Seite weiter. M wählt aus. Auf Leicht fehlt
„Betreuung“, der Ring hat dann sechs Einträge
([[konzept_spiel#Anspruch und Schwierigkeit]]).

```mermaid
flowchart LR
    Spielen <--> Füttern <--> Sauber["Sauber machen"] <--> Baden <--> Medizin <--> Betreuung <--> Zurück <--> Spielen
```

| Eintrag | M führt zu |
|---|---|
| Spielen | ein zufälliges Minispiel ([[konzept_spiel_minispiele#Ablauf einer Runde]]) |
| Füttern | das Futter-Menü ([[#Futter-Menü]]) |
| Sauber machen | das Saubermach-Minispiel ([[konzept_spiel_minispiele#Pflege-Minispiele]]); vorerst ein Platzhalter ([[#Platzhalter „coming soon“]]) |
| Baden | das Bade-Minispiel ([[konzept_spiel_minispiele#Pflege-Minispiele]]); vorerst ein Platzhalter |
| Medizin | „Pille anbieten“; vorerst ein Platzhalter |
| Betreuung | gibt das Tier in die Betreuung ([[#Betreuung und Sperrcode]]) |
| Zurück | zurück ins Zimmer |

Geht eine Aktion gerade nicht (z. B. Spielen bei Satt unter
`aktionen.spielen_ab_satt`, Kuchen unter HP `aktionen.kuchen_ab_hp`, Abholen
aus der Betreuung vor Ablauf der Mindestdauer `betreuung.min_dauer`), lehnt das
Tier ab ([[#Ablehnungen]]). Unter HP `aktionen.spielen_ab_hp` geht Spielen nur
als ruhiges Spiel ([[konzept_spiel_werte#Spaß]]).

**Medizin:** Ein krankes Tier nimmt die Pille immer, auch hungrig, gelangweilt
oder schmutzig; die Medizin geht Futter und Spielen vor. Nur solange die letzte
Pille noch wirkt (Uhr) oder wenn das Tier gesund ist, lehnt es ab
([[konzept_spiel_werte#Wie HP zurückkommt]]).

### Ablehnungen

Jede Ablehnung sieht gleich aus: Das Tier geht in das Zimmer der Aktion,
schüttelt dort den Kopf und zeigt ein kleines Symbol für den Grund
([[#Ergebnis und Ausgang]]). So lernt das Kind die Regeln am Spiel selbst und
muss nicht raten, warum etwas nicht geht. Beispiele: ein voller Bauch für
„satt“, Zzz für „zu müde“, ein Kreuz für „geht noch nicht“ (jede Aktion im
Ei, auch die Abgabe in die Betreuung). Das Abholen vor der Mindestdauer ist
keine Ablehnung mit Kopfschütteln: Das Tier ist ja nicht da, es erscheint die
Restzeit-Box ([[#Betreuung und Sperrcode]]). Das Licht
lehnt nie ab: Es lässt sich jederzeit ein- und ausschalten
([[konzept_spiel_tag#Das Licht]]). Bei der Medizin ist das Symbol eine Uhr,
solange die letzte Pille noch wirkt; einem gesunden Tier gibt man keine Pille:
nur Kopfschütteln, kein Symbol.

**Schläft das Tier**, kann es kein „Nein“ zeigen, ohne wach zu sein: Füttern,
Kuchen, Baden, Spielen und Medizin wecken es, auch wenn sie abgelehnt werden;
das wache Tier schüttelt dann den Kopf mit dem Symbol wie gewohnt. Das Wecken
kostet Fitness und Spaß (`schlaf.wecken_kosten`, `schlaf.wecken_spass`). **Sauber
machen** weckt das Tier nur, wenn es ausgeführt wird (dieselben Kosten): Ein
schlafendes Tier kann nicht nach `Utility` gehen. Gibt es nichts zu reinigen,
bleibt die Ablehnung stumm, das Tier schläft weiter, weder Kopfschütteln noch
Symbol noch Ergebnis-Bild ([[konzept_spiel_tag#Aktionen in der Nacht]]).

### Ergebnis und Ausgang

Eine Aktion wirkt sofort beim Auswählen, nur das Spielen erst nach der Runde
([[konzept_spiel_minispiele#Ablauf einer Runde]]). Danach geht das Tier in das Zimmer
der Aktion: Spielen in den `Playroom`, Füttern in die `Kitchen`, Sauber machen
in den `Utility`, Baden in den `Bathroom`, Medizin in den `Sickroom`. Es läuft
aus dem Bild, das Zimmer wechselt, es kommt herein. Erst **ab der Ankunft**
läuft das Ergebnis-Bild, 5 s für alle fünf Aktionen, wie lange der Weg auch
dauert (langsame Arten und Babys laufen länger): Das Kind soll das Ergebnis
sehen und wartet dafür. Beim Spielen folgt auf die Ankunft zuerst die Runde, das
Ergebnis-Bild läuft nach den Sternen. Fressen (mit der Mahlzeit bzw. dem Kuchen im Napf),
Baden und die Pille haben ihr Pflege-Bild, beim Spielen ist das Tier fröhlich;
bei Sauber machen zeigt es im Zimmer seinen normalen Zustand
([[konzept_spiel_grafik#Welcher Zustand zu sehen ist]]). Beim Sauber machen
sind die Häufchen weg, wenn das Tier zurückkommt.

Auch eine **Ablehnung** findet im Zimmer der Aktion statt: Das Tier läuft
dorthin wie zur ausgeführten Aktion, schüttelt etwa 2 s lang den Kopf und läuft
zurück; das Symbol erscheint erst mit der Ankunft. So sieht das Kind die Zimmer
auch bei einem frisch geschlüpften, satten Tier. Keinen eigenen Raum haben: das
**Ei**, weil es nicht läuft (jedes Ergebnis bleibt in `Home`, solange das Ei zu
sehen ist), die Abgabe in die Betreuung (aus dem `Sickroom` geht das Tier erst
nach `Home` und dann durch die Tür) und das Licht (R), das nie ein Bild zeigt
und das Tier dort lässt, wo es ruht.

Solange das Ergebnis-Bild steht, auch auf dem Hinweg, tun die Tasten nichts
(auch L und R zusammen nicht): Das Kind soll das Ergebnis sehen, statt es
wegzudrücken. In der Runde selbst gehören die Tasten dem Minispiel. Danach geht es zurück auf den Screen Zimmer, nicht ins Menü, und
das Tier läuft zurück an seinen Ruheplatz (`Home`, solange die Medizin wirkt
`Sickroom`). Auf dem Rückweg wirken die Tasten schon wieder;
wählt das Kind eine neue Aktion, geht das Tier nach der Ankunft dort weiter
in deren Zimmer. Nach dem Rückweg zeigt das Zimmer, was die Aktion bewirkt hat (nach
einer reichlichen Mahlzeit kein Hunger mehr; reicht eine kleine Portion nicht,
bleibt das Tier hungrig und will noch einmal gefüttert werden); unterwegs läuft
das Tier nur und zeigt keinen Zustand. M öffnet das Aktionsmenü bei Bedarf
wieder. Schlüpft das Tier oder entwickelt es sich gerade, ersetzt dieses Bild
das Ergebnis-Bild, und das Tier ist sofort wieder dort, wo es ruht.

### Platzhalter „coming soon“

Bis die Pflege-Minispiele feststehen, haben Baden, Sauber machen und Medizin
keinen eigenen Ablauf: Die Aktion wirkt sofort und gelingt, Sauber machen
entfernt alle Häufchen auf einmal. Alle drei zeigen ihr Ergebnis im Zimmer der
Aktion ([[#Ergebnis und Ausgang]]); Baden und Medizin mit ihrem Pflege-Bild
(Baden, Pille), Sauber machen ohne eigenes Bild. Ein eigenes „coming soon“ erscheint nicht.
Lehnt das Tier ab, gilt die Ablehnung unverändert (Kopfschütteln und Symbol).

## Futter-Menü

Ein Ring mit drei Einträgen: **Fisch** (Kätzchen und Eule; der
Fisch der Eule hat ein eigenes Bild, das später ersetzt werden kann),
**Knochen** (Hund), dazu **Kuchen** und **Zurück**. Beim
Öffnen steht die Auswahl auf der Mahlzeit des Tieres. M bietet das gewählte Futter dem Tier an; „Zurück“ führt ins
Aktionsmenü, die Auswahl steht dann auf „Füttern“. Was die Sorten bewirken:
[[konzept_spiel_werte#Futter]].

## Betreuung und Sperrcode

Die Abgabe fragt nach („Wirklich abgeben?“), damit ein versehentliches M das
Tier nicht in die Betreuung schickt. Die Rückfrage steht beim Öffnen auf
„Nein“; „Nein“ führt zurück ins Aktionsmenü auf „Betreuung“, „Ja“ gibt ab. „Ja“
geht immer, außer im Ei (Kreuz, [[#Ablehnungen]]): Ein Ei braucht keine
Betreuung.

Bei der Abgabe geht das Tier durch die Tür hinaus; danach ist das Zimmer leer,
an der Tür hängt ein Zettel, liegende Häufchen bleiben liegen. Beim Abholen
und nach der Höchstdauer kommt es durch die Tür herein; wirkt die Medizin noch,
geht es danach in den `Sickroom`. Solange es durch die
Tür geht, tun die Tasten nichts.

Ist die Betreuung aktiv, holt nur ein Sperrcode das Tier zurück: **L, dann R,
dann M**. Drei Punkte über dem Zimmer zeigen, wie weit der Code eingegeben
ist. So holt man das Tier nicht aus Versehen ab, z. B. wenn das Gerät in der
Schultasche liegt. In der Szene zählen alle drei Tasten nur für den Code: Das
Licht ist dort nicht mit R schaltbar, und einen Reset gibt es in der Betreuung
nicht.

- **Falsche Taste:** Schon der erste falsche Druck (z. B. L, L) gilt als
  falsch; der Code steht danach wieder am Anfang.
- **Restzeit-Box:** Ein falscher Code und der richtige Code vor Ablauf der
  Mindestdauer (`betreuung.min_dauer`) zeigen 5 s lang eine Box „Restzeit:
  hh:mm“ mit der Spielzeit, bis das Tier von selbst heimkommt (Ende der
  Höchstdauer); danach steht wieder die Szene da. Die Mindestdauer bleibt: Vor
  ihrem Ablauf holt auch der richtige Code das Tier nicht ab
  ([[konzept_spiel_tag#Betreuung]]).
- **Abholen:** Der richtige Code nach der Mindestdauer holt das Tier ab; es
  steht danach im Zimmer.

## Display aus

Nach 2 Minuten ohne Tastendruck geht das Display aus, damit das Gerät
Strom spart. Das Tier lebt in dieser Zeit ganz normal weiter. Jede Taste
schaltet das Display wieder ein und zeigt das Zimmer (in der Betreuung, bei
Engel und Geist deren eigene Szene); dieser erste Druck löst sonst nichts aus
(er zählt aber als Blick), ein offenes Menü ist danach geschlossen, ein
angefangener Sperrcode steht wieder am Anfang.

Das gilt in jedem Screen. Nur in einem Minispiel bleibt das Display an: Die Runde
ist nach kurzer Zeit von selbst vorbei. Geht das Display schon auf dem Weg ins
Spielzimmer aus, gibt es keine Runde (kein Spaß, keine Fitness-Kosten).

## Reset

Der Reset beendet das laufende Leben, löscht den Spielstand und führt zur
Ei-Auswahl. Er geht nur im Zimmer sowie in der Engel- und der Geist-Szene und ist
bewusst schwer auszulösen, damit er nicht aus Versehen passiert:

1. L und R zusammen 6 s halten,
2. die Rückfrage „Reset?“ erscheint,
3. innerhalb von 10 s M 6 s lang halten.

Ein Fortschrittsbalken zeigt in beiden Halte-Phasen, dass das Halten wirkt; er
erscheint erst nach etwa 1 s, damit ein normaler Griff nichts zeigt. Lässt das
Kind zu früh los, drückt es in der Rückfrage kurz eine Taste, oder geschieht 10 s
lang nichts, geht es zurück ins Zimmer, und nichts ist passiert. Geht das Display
in der Rückfrage aus, ist der Reset ebenfalls abgebrochen. Der eingestellte Grad
bleibt ([[#Schwierigkeitsgrad]]).

## Offene Fragen

- **Minispiele:** die Belegung von L, M und R für Wolken-Schießen und Flatterflug;
  beim Hindernislauf steht sie fest ([[konzept_spiel_minispiele#Hindernislauf]]).
