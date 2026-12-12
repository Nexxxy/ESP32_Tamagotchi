---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Werte des Tieres

Teil von [[konzept_spiel]]. Die Werte bestimmen, wie es dem Tier geht, wie es
sich verhält und was der Spieler tun kann. Für Kätzchen, Hund und Eule
gelten dieselben Werte und Regeln.

## Überblick

| Wert | 100 heißt | 0 heißt | ohne Pflege |
|---|---|---|---|
| [[#HP]] | gesund | tot | sinkt bei jedem Mangel ([[#Was HP kostet]]) |
| [[#Satt]] | satt | am Verhungern | Grundrate −1 je 5 min |
| [[#Fitness]] | ausgeruht | erschöpft | Grundrate −1 je 5 min |
| [[#Spaß]] | ausgelastet | sterbenslangweilig | sinkt, Rate **[offen]** |
| [[#Hygiene]] | sauber | schmutzig | sinkt durch Häufchen und ohne Baden, Raten **[offen]** |

Alle Werte sind ganze Zahlen von 0 bis 100 und bleiben in diesem Bereich.
Dazu kommt ein Zustand, der sich aus HP ergibt: [[#Krankheit]]. Die
Grundraten gelten für den Abbau-Faktor 100 %; die Schwierigkeitsstufe skaliert
sie (Normal 80 %, [[konzept_spiel#Anspruch und Schwierigkeit]]).

**Stufengrenzen:** Ein Grenzwert gehört zur besseren Stufe, z. B. zählt
HP 80 noch als „alles okay“, HP 79 als „noch okay“. Alle Tabellen hier sind
danach aufgeteilt.

Im Nachtschlaf, in der unruhigen Nacht, in der Betreuung, wenn das Tier allein
gelassen ist, und bei ausgeschaltetem Gerät gelten Schutzregeln für die Werte
([[konzept_spiel_tag]]).

## HP

Die Lebenspunkte. Bei 0 stirbt das Tier.

| HP | Zustand | Verhalten | Was hilft |
|---|---|---|---|
| 100–80 | alles okay | dem Tier geht es gut | — |
| 79–50 | noch okay | spielt wie gewohnt (volles Spiel geht ab HP 50) | Zeit ohne Mangel: HP erholt sich langsam |
| 49–20 | krank, schwach | liegt nur herum, bewegt sich kaum, mag nicht richtig spielen (nur ein ruhiges Spiel, [[#Spaß]]); Fitness sinkt schneller; ist es müde, macht es ein Nickerchen ([[konzept_spiel_tag#Nickerchen am Tag]]) | Medizin, Schlaf |
| 19–1 | krank, im Sterben | wie „schwach“, Fitness sinkt noch schneller | Medizin und Schlaf |
| 0 | tot | — | nichts mehr, nur Reset ([[konzept_spiel#Lebenszyklus]]) |

### Was HP kostet

HP sinkt, solange ein Mangel anhält:

- **Hunger:** zu wenig gegessen (Satt unter 50), am stärksten beim
  Verhungern (Satt unter 20).
- **Müdigkeit:** zu lange zu müde gewesen.
- **Langeweile:** zu wenig Spaß (unter 50), am stärksten bei
  sterbenslangweilig (Spaß unter 20). Ist das Tier müde (Fitness unter 40)
  oder macht es ein Nickerchen, ruht dieser Mangel (s. u.).
- **Hygiene:** ein Häufchen bleibt zu lange liegen, oder das Tier ist zu
  schmutzig (Hygiene unter 50, am stärksten unter 20).
- **Kuchen:** Jede Leckerei hat ihren Preis ([[#Futter]]).

**Abgestufte Strafe:** Satt, Spaß und Hygiene kosten HP in zwei Zonen:

| Wert | Zone | HP-Verlust |
|---|---|---|
| unter 20 | stark | der volle Verlust |
| 20–49 | mittel | ein Viertel davon |
| ab 50 | — | nichts |

So bleibt dem Kind Zeit zum Reagieren, aber ein leerer Wert ist schlimmer, als
Medizin heilen kann. Müdigkeit und liegende Häufchen haben keine Zonen.

Die vollen Verluste je Stunde: Verhungern 7 HP, Müdigkeit, Langeweile, ein zu
lange liegendes Häufchen und Schmutz je 4 HP. Der HP-Verlust-Faktor der
Schwierigkeitsstufe wirkt darauf (Normal 70 %, Schwer und Ultra 85 %); dazu
kommt der Abbau-Faktor der Stufe
([[konzept_spiel#Anspruch und Schwierigkeit]]).

**Langeweile bei Müdigkeit:** Solange das Tier müde ist (Fitness unter der
Nickerchen-Grenze von 40) oder ein Nickerchen macht, kostet Langeweile keine HP,
in keiner Zone. Sie sperrt dann auch die Erholung nicht und zählt weder für die
Medizin noch für die Todesursache; der Balken zeigt sie weiter an. So gibt es
keine Sackgasse aus krank, müde und gelangweilt: Das Kind lässt das Tier
schlafen, danach kann es wieder spielen. Hunger, Schmutz, Müdigkeit und
Häufchen kosten weiter HP.

Eine Schutzregel dämpft die Verluste: In der unruhigen Nacht kosten Mängel nur
25 % und HP fällt nicht unter 40, auch im Nickerchen
([[konzept_spiel_tag#Unruhige Nacht]]). Wer das Tier lange nicht ansieht,
bekommt keinen Schutz: Nicht-Hinschauen darf nie helfen.

Dazu kommt selten ein Zufall: Das Tier wird krank, obwohl es gut gepflegt ist
([[#Krankheit]]).

### Wie HP zurückkommt

- **Von selbst:** Besteht kein Mangel, erholt sich HP langsam, in jedem
  Bereich. Ein Mangel nur der mittleren Zone (Satt, Spaß oder Hygiene von 20
  bis 49) sperrt die Erholung nicht; sie läuft weiter, abzüglich des Verlusts
  dieser Zone.
- **Medizin:** Ist das Tier krank, gibt Medizin einen **Heil-Buff**: Eine
  Stunde lang regeneriert das Tier deutlich schneller HP. Medizin ersetzt die
  Pflege aber nicht, solange ein Mangel besteht:
  - Bei starkem Mangel (Satt, Spaß oder Hygiene unter 20) **lehnt das Tier die
    Pille ab** und zeigt, was ihm fehlt: Hunger, Langeweile oder Schmutz. Die
    Pille wird nicht verbraucht; erst die Pflege, dann Medizin. Ruhende
    Langeweile (müdes Tier) zählt nicht. Entsteht der starke Mangel erst
    während eines laufenden Heil-Buffs, gleicht der nichts aus; HP sinkt
    weiter.
  - Müdigkeit und liegende Häufchen gleicht der Heil-Buff höchstens bis zum
    Stillstand aus: HP steigt nicht, solange sie bestehen.
  - Ein Mangel nur der mittleren Zone (20 bis 49) sperrt den Heil-Buff nicht:
    Er wirkt voll, die kleinen Verluste dieser Zone gehen normal ab.
  - Ohne Mangel wirkt der Heil-Buff voll.

  Medizin allein rettet das Tier also nicht. Erst Füttern, Baden, Spielen und
  Sauber machen, dann hilft Medizin.

**[offen]**

- Ab wann zählt ein Mangel („zu lange“)?
- Wie schnell erholt sich HP von selbst, wie viel bringt der Heil-Buff in der
  Stunde? Kann man ihn stapeln oder verlängern?
- „Medizin und Schlaf“ bei 19–1: Braucht es beides, oder hilft jedes allein
  nur langsamer?
- Um wie viel schneller sinkt die Fitness bei „schwach“ und bei „im Sterben“?

## Satt

Wie satt das Tier ist. Der Wert sinkt mit einer festen Hungerrate
([[#Balancing-Werte]]).

| Satt | Zustand | Verhalten |
|---|---|---|
| 100–80 | satt | frisst nichts |
| 79–50 | leichter Hunger | bester Zeitpunkt zum Füttern |
| 49–30 | guter Hunger | kostet wenig HP (mittlere Zone) |
| 29–20 | starker Hunger | will nicht spielen (Essen vor Spielen); kostet wenig HP |
| 19–0 | am Verhungern | verliert viel HP (starke Zone, [[#Was HP kostet]]) |

**[offen]** Wie viel Satt bringen die Futtersorten ([[#Futter]])?

### Futter

Gefüttert wird über ein Futter-Menü ([[konzept_spiel_bedienung#Futter-Menü]]);
das gewählte Futter wird dem Tier angeboten. Ein sattes Tier (Satt ab 80)
lehnt jedes Futter ab.

| Futter | Wirkung |
|---|---|
| Fisch (Kätzchen und Eule, die Eule mit eigenem Bild), Knochen (Hund) | die richtige Mahlzeit: viel Satt, sonst nichts |
| Kuchen | Leckerei: wenig Satt, dafür schnell Spaß; kostet HP (Vorschlag: −10) |

Kuchen ist eine taktische Wahl, z. B. für ein gelangweiltes Tier, aber nie
umsonst: „gesund oder lecker“. Unter HP 60 nimmt das Tier keinen Kuchen an;
so kann Kuchen es weder krank machen noch töten.

**[offen]** Wie viel Satt und Spaß bringen die Sorten?

## Fitness

Wie ausgeruht das Tier ist; niedrige Fitness heißt müde. „Müdigkeit steigt“
bedeutet: Fitness sinkt.

| Fitness | Zustand | Verhalten |
|---|---|---|
| 100–70 | nicht müde | — |
| 69–40 | leicht müde | — |
| 39–0 | müde | will schlafen, will nicht spielen; macht tagsüber ein Nickerchen, wenn man es lässt |

Einmal spielen kostet 20 Fitness. Zurück kommt Fitness im Nachtschlaf und im
Nickerchen ([[konzept_spiel_tag#Schlafen und Aufwachen]],
[[konzept_spiel_tag#Nickerchen am Tag]]).

**[offen]**

- Wie schnell kommt Fitness im Schlaf zurück?
- Hat „leicht müde“ eine sichtbare Wirkung?
- Ab wann kostet Müdigkeit HP ([[#Was HP kostet]]), schon unter 40 oder erst
  bei 0?

## Spaß

Wie gut unterhalten das Tier ist: 100 heißt, es hatte viel Spaß und ist
ausgelastet, 0 heißt, es ist sterbenslangweilig.

| Spaß | Zustand | Verhalten |
|---|---|---|
| 100–60 | ausgelastet | — |
| 59–50 | gelangweilt | will spielen |
| 49–20 | sehr gelangweilt | will spielen; kostet wenig HP (mittlere Zone) |
| 19–0 | sterbenslangweilig | verliert viel HP (starke Zone, [[#Was HP kostet]]) |

Einmal spielen (ein Minispiel) bringt +30, dazu einen Bonus von bis zu +20 je
nach Ergebnis, also höchstens +50 ([[konzept_spiel_minispiele#Regeln für alle Minispiele]]).
Kuchen bringt schnell etwas Spaß ([[#Futter]]).

**Ruhiges Spiel:** Unter HP 50 (krank) ist das Tier zum Spielen zu schwach,
darf aber ein ruhiges Spiel machen, solange Fitness und Satt reichen: Die Runde
bringt nur die Hälfte des Spaßes und kostet nur die Hälfte der Fitness. So
kommt Spaß auch bei niedriger HP wieder hoch, und die Langeweile wird keine
Falle (Hintergrund: [[research_spiel_erstwerte#^9-31]]).

Im Nachtschlaf sinkt Spaß mit der Hälfte der Tagesrate, sodass das Tier am
Morgen gelangweilt ist ([[konzept_spiel_tag#Schonzeit]]).

**[offen]** Wie schnell sinkt der Wert am Tag? (Startwert der Simulation:
−1 je 6 min als Grundrate.)

## Hygiene

Wie sauber das Tier und sein Zimmer sind. Zwei Dinge drücken die Hygiene: Das
Tier macht Häufchen, die der Spieler wegmachen muss (Aktion Sauber machen),
und es muss ab und zu gebadet werden (Aktion Baden, [[konzept_spiel#Aktionen]]).
Bleibt ein Häufchen zu lange liegen oder wird das Tier zu lange nicht gebadet,
kostet das HP ([[#Was HP kostet]]).

**Häufchen:** Ein Häufchen kommt nach dem Fressen. Höchstens drei liegen
gleichzeitig; ist ein viertes fällig, erscheint es nicht. Jedes liegende
Häufchen senkt die Hygiene laufend um 10 Punkte je Stunde, es kostet beim
Erscheinen nichts. Sauber machen beendet nur diesen Abfluss und gibt keine
Hygiene zurück; sauber wird das Tier durch Baden. Das Display macht das
Liegenlassen sichtbar: Nach rund einer Stunde, wenn das Häufchen zu schaden
beginnt, zeigt es Gestank-Wölkchen und Fliegen, die beim Wegmachen
verschwinden. Nachts ruhen Schmutz und Liegezeit der Häufchen, und höchstens
eines entsteht in der Nacht ([[konzept_spiel_tag#Schonzeit]]).

**[offen]** Stufen der Skala; wie oft das Tier gebadet werden will.

## Krankheit

Krankheit ist kein eigener Wert, sondern ein Zustand, der sich aus HP ergibt:
**Unter HP 50 ist das Tier krank.** Krank wird es also vor allem durch
schlechte Pflege ([[#Was HP kostet]]).

**Zufallskrankheit:** Sehr selten wird das Tier auch krank, obwohl es gut
gepflegt ist. Dann verliert es auf einen Schlag 60 % seiner aktuellen HP. So
ist es danach immer krank, aber der Zufall tötet nie. Gewürfelt wird alle
15 Minuten; die Chance ist sehr klein und hängt von der Altersstufe ab,
Jugendliche und alte Tiere trifft es öfter ([[konzept_spiel_leben#Stufen]]).

**Gesund werden:** Medizin gibt einen Heil-Buff, der eine Stunde lang HP
regeneriert ([[#Wie HP zurückkommt]]). Steigt HP wieder über eine Schwelle,
ist das Tier gesund.

**[offen]**

- Die Schwelle zum Gesundwerden: genau 50 oder etwas höher (Vorschlag: 60),
  damit das Tier nicht an der Grenze ständig zwischen krank und gesund
  wechselt?
- Wie selten ist „sehr selten“, z. B. etwa einmal im ganzen Leben?
- Zeigt das Tier Krankheit mit einem eigenen Symbol?

## Balancing-Werte

Alle Raten und Beträge sind einstellbar, damit sich das Spiel ohne neue Regeln
nachjustieren lässt.

| Größe | Startwert |
|---|---|
| Hungerrate (Grundrate) | −1 Satt je 5 min; Normal 80 % davon, also −1 je 6,25 min |
| Fitness-Abbau (Grundrate) | −1 Fitness je 5 min |
| Spaß-Abbau, Hygiene-Abbau | **[offen]**; Startwerte der Simulation: Spaß −1 je 6 min, Hygiene −1 je 10 min (Grundraten) |
| Schmutz je liegendem Häufchen | 10 Hygiene-Punkte je Stunde (mit dem Abbau-Faktor der Stufe); höchstens 3 Häufchen; Sauber machen +0 Hygiene, Baden +50 |
| HP-Verlust je Mangel (voll) | Verhungern 7 HP/h; Müdigkeit, Langeweile, Häufchen zu lange, dreckig je 4 HP/h; mal HP-Verlust-Faktor der Stufe (Normal 70 %, Schwer und Ultra 85 %) |
| Abgestufte Strafe | Satt, Spaß, Hygiene unter 20: voller Verlust; 20–49: 25 % davon; ab 50: keiner; Erholung läuft in der mittleren Zone weiter |
| Medizin bei Mängeln | starker Mangel: das Tier lehnt die Pille ab und zeigt das Bedürfnis; Müdigkeit, Häufchen: höchstens Stillstand; nur mittlere Zone oder ohne Mangel: voll |
| Langeweile bei Müdigkeit | im Nickerchen oder bei Fitness unter der Nickerchen-Grenze kostet Langeweile keine HP, sperrt nichts und zählt nicht zur Todesursache |
| Balken-Marken | bei 20 und 50 (starker bzw. leichter Mangel) |
| Unruhige Nacht (Licht an) | 21:00–6:59; Abbau Satt 60 %, Spaß 75 %, Hygiene 75 %, Fitness 25 % der Tagesrate; HP-Verlust 25 %; HP-Boden 40 (bzw. Stand bei Beginn); gilt auch im Nickerchen; s. [[konzept_spiel_tag#Unruhige Nacht]] |
| Allein gelassen | kein Schutz: Nicht-Hinschauen schont das Tier nie |
| HP-Erholung ohne Mangel | **[offen]** |
| Spielen: Fitness | −20 |
| Spielen: Spaß | +30 Grundwert, Bonus bis +20 je nach Ergebnis (höchstens +50) |
| Spielen möglich | HP ab 50, Fitness ab 40, Satt ab 30 |
| Ruhiges Spiel (HP unter 50) | 50 % des Spaßes, 50 % der Fitness-Kosten; sonst dieselben Bedingungen |
| Fisch/Knochen: Satt | **[offen]** |
| Kuchen: Satt / Spaß / HP | **[offen]** / **[offen]** / −10 (Vorschlag); nur ab HP 60 |
| Krank | unter HP 50; gesund ab **[offen]** (Vorschlag 60) |
| Zufallskrankheit | Wurf alle 15 min, sehr kleine Chance je Altersstufe **[offen]**; Wirkung −60 % der aktuellen HP |
| Heil-Buff (Medizin) | 1 h, HP-Regeneration **[offen]** |
| Schwierigkeitsstufen: Faktoren Abbau / HP-Verlust / Krankheitschance | Normal 80 / 70 / 100 % (Standard), Schwer 120 / 85 / 100 %, Ultra 165 / 85 / 100 %; Kuchen-HP, Wecken, Aktionswirkungen und HP-Erholung bleiben gleich; s. [[konzept_spiel#Anspruch und Schwierigkeit]] |
| Stufen-Faktoren (Hunger, Spieltrieb, Krankheit, Portion, Häufchen, Hygiene) | Baby: Hunger 180 %, Spieltrieb 50 %, Portion 50 %, Häufchen 50 %, Hygiene 200 %; Jugend: Hunger 130 %, Spieltrieb 150 %; übrige Stufen Portion, Häufchen, Hygiene 100 %; die weiteren Faktoren **[offen]**, s. [[konzept_spiel_leben#Stufen]] |
| Ei bis zum Schlüpfen | 15–30 min, zufällig |
| Dauer der Altersstufen | s. [[konzept_spiel_leben#Stufen]] |
| Minispiel: Höchstdauer | 40 s |
| Tag (Sonne) / Nacht (Mond) | 7:00–17:59 / 18:00–6:59 |
| Licht einschalten möglich | jederzeit |
| Licht ausschalten möglich | von 18:00 bis Taghell (8:00) |
| Taghell, Lampe geht aus | spätestens 8:00 |
| Einschlafen nach Licht aus | 3–5 min, nur in der Schonzeit |
| Aufwachen | Fitness über 90 und Licht (oder Tageslicht) länger als 3 min |
| Nachts geweckt (jede Aktion außer Licht an) | schläft in der Schonzeit von selbst wieder ein: 15 min nach Licht aus bzw. nach der letzten Aktion, bei Licht an nach 60 min; Licht weckt es dann nicht, bis es aus- und wieder angeschaltet wird oder Taghell ist; s. [[konzept_spiel_tag#Aktionen in der Nacht]] |
| Schonzeit im Nachtschlaf | 18:00–6:59; Satt und Hygiene mit 25 % der Tagesrate (Vorschlag), Spaß mit 50 %, Schmutz und Toleranz-Uhr der Häufchen ruhen, höchstens 1 Häufchen über Nacht; HP sinkt nie |
| Nickerchen | beginnt bei Fitness unter 40, wenn man das Tier lässt |
| Betreuung | Abgabe jederzeit; mindestens 1 h, höchstens 10 h; Werte sinken mit 50 % der Tagesrate, aber nicht unter min(Wert bei der Abgabe, Satt 40 / Fitness 50); Spaß sinkt bis 0 |
| Aus-Zeit (Gerät aus) | Satt und Spaß sinken höchstens bis 20; nach dem Einschalten 30 min Schonfrist ohne HP-Verlust |
| Reset | nur im Zimmer: L + R 6 s halten, Piepton, dann M 6 s halten (Details **[offen]**) |
