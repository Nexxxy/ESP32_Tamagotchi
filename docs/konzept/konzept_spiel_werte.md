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
| [[#Satt]] | satt | am Verhungern | −1 je 5 min |
| [[#Fitness]] | ausgeruht | erschöpft | −1 je 5 min |
| [[#Spaß]] | ausgelastet | sterbenslangweilig | sinkt, Rate **[offen]** |
| [[#Hygiene]] | sauber | schmutzig | sinkt durch Häufchen und ohne Baden, Raten **[offen]** |

Alle Werte sind ganze Zahlen von 0 bis 100 und bleiben in diesem Bereich.
Dazu kommt ein Zustand, der sich aus HP ergibt: [[#Krankheit]].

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
| 79–50 | noch okay | mag nicht spielen | Zeit ohne Mangel: HP erholt sich langsam |
| 49–20 | krank, schwach | liegt nur herum, bewegt sich kaum, mag nicht spielen; schläft ein, wenn man es in Ruhe lässt; Fitness sinkt schneller | Medizin, Schlaf |
| 19–1 | krank, im Sterben | wie „schwach“, Fitness sinkt noch schneller | Medizin und Schlaf |
| 0 | tot | — | nichts mehr, nur Reset ([[konzept_spiel#Lebenszyklus]]) |

### Was HP kostet

HP sinkt, solange ein Mangel anhält:

- **Hunger:** zu wenig gegessen, am stärksten beim Verhungern (Satt unter 10).
- **Müdigkeit:** zu lange zu müde gewesen.
- **Langeweile:** sterbenslangweilig (Spaß unter 10).
- **Hygiene:** ein Häufchen bleibt zu lange liegen, oder das Tier wurde zu
  lange nicht gebadet.
- **Kuchen:** Jede Leckerei hat ihren Preis ([[#Futter]]).

Die Verluste je Stunde: Verhungern 7 HP, Müdigkeit, Langeweile, ein zu lange
liegendes Häufchen und Schmutz je 4 HP. Der Schwierigkeitsgrad vervielfacht sie
je nach Stufe (Normal 100 %, Schwer 165 %, Ultra 200 %,
[[konzept_spiel#Anspruch und Schwierigkeit]]).

Zwei Schutzregeln dämpfen die Verluste: In der unruhigen Nacht kosten Mängel
nur 25 % und HP fällt nicht unter 40; wer das Tier zwei Stunden allein lässt,
zahlt nur 50 % und HP fällt nicht unter 30 ([[konzept_spiel_tag#Unruhige Nacht]],
[[konzept_spiel_tag#Allein gelassen]]).

Dazu kommt selten ein Zufall: Das Tier wird krank, obwohl es gut gepflegt ist
([[#Krankheit]]).

### Wie HP zurückkommt

- **Von selbst:** Besteht kein Mangel, erholt sich HP langsam, in jedem
  Bereich.
- **Medizin:** Ist das Tier krank, gibt Medizin einen **Heil-Buff**: Eine
  Stunde lang regeneriert das Tier deutlich schneller HP.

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
| 49–30 | guter Hunger | alles noch okay |
| 29–10 | starker Hunger | will nicht spielen (Essen vor Spielen) |
| 9–0 | am Verhungern | verliert HP |

**[offen]**

- Wie viel Satt bringen die Futtersorten ([[#Futter]])?
- Ab welchem Satt-Wert kostet Hunger HP, und wie viel schon vor dem
  Verhungern ([[#Was HP kostet]])?

### Futter

Gefüttert wird über ein Futter-Menü ([[konzept_spiel_bedienung#Futter-Menü]]);
das gewählte Futter wird dem Tier angeboten. Ein sattes Tier (Satt ab 80)
lehnt jedes Futter ab.

| Futter | Wirkung |
|---|---|
| Fisch (Kätzchen), Knochen (Hund) bzw. das Futter der Eule (**[offen]**) | die richtige Mahlzeit: viel Satt, sonst nichts |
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
| 59–10 | gelangweilt | will spielen |
| 9–0 | sterbenslangweilig | verliert HP |

Einmal spielen (ein Minispiel) bringt +30, dazu einen Bonus von bis zu +20 je
nach Ergebnis, also höchstens +50 ([[konzept_spiel_minispiele#Regeln für alle Minispiele]]).
Kuchen bringt schnell etwas Spaß ([[#Futter]]).

**[offen]** Wie schnell sinkt der Wert? Zur Wechselwirkung von
Langeweile und der Spielbedingung „HP ab 80“: Simulationsbefund
[[research_spiel_erstwerte#^9-31]].

## Hygiene

Wie sauber das Tier und sein Zimmer sind. Zwei Dinge drücken die Hygiene: Das
Tier macht Häufchen, die der Spieler wegmachen muss (Aktion Sauber machen),
und es muss ab und zu gebadet werden (Aktion Baden, [[konzept_spiel#Aktionen]]).
Bleibt ein Häufchen zu lange liegen oder wird das Tier zu lange nicht gebadet,
kostet das HP ([[#Was HP kostet]]).

**[offen]** Stufen der Skala; wann ein Häufchen kommt (mit der Zeit, nach dem
Fressen?); wie oft das Tier gebadet werden will; wie viel Hygiene ein Häufchen
kostet.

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
| Hungerrate | −1 Satt je 5 min |
| Fitness-Abbau | −1 Fitness je 5 min |
| Spaß-Abbau, Hygiene-Abbau | **[offen]** |
| HP-Verlust je Mangel | Verhungern 7 HP/h; Müdigkeit, Langeweile, Häufchen zu lange, dreckig je 4 HP/h |
| Unruhige Nacht (Licht an) | 21:00–6:59; Abbau Satt 60 %, Spaß 75 %, Hygiene 75 %, Fitness 25 % der Tagesrate; HP-Verlust 25 %; HP-Boden 40 (bzw. Stand bei Beginn); s. [[konzept_spiel_tag#Unruhige Nacht]] |
| Allein gelassen | nach 2 h ohne Interaktion, höchstens 6 h je Tag; HP-Verlust 50 %; HP-Boden 30 (bzw. Stand bei Beginn); s. [[konzept_spiel_tag#Allein gelassen]] |
| HP-Erholung ohne Mangel | **[offen]** |
| Spielen: Fitness | −20 |
| Spielen: Spaß | +30 Grundwert, Bonus bis +20 je nach Ergebnis (höchstens +50) |
| Spielen möglich | HP ab 80, Fitness ab 40, Satt ab 30 |
| Fisch/Knochen: Satt | **[offen]** |
| Kuchen: Satt / Spaß / HP | **[offen]** / **[offen]** / −10 (Vorschlag); nur ab HP 60 |
| Krank | unter HP 50; gesund ab **[offen]** (Vorschlag 60) |
| Zufallskrankheit | Wurf alle 15 min, sehr kleine Chance je Altersstufe **[offen]**; Wirkung −60 % der aktuellen HP |
| Heil-Buff (Medizin) | 1 h, HP-Regeneration **[offen]** |
| Schwierigkeitsstufen: Faktoren Abbau / HP-Verlust / Krankheitschance | Normal 100 / 100 / 100 % (Standard), Schwer 110 / 165 / 200 %, Ultra 115 / 200 / 200 %; Kuchen-HP, Wecken, Aktionswirkungen und HP-Erholung bleiben gleich; s. [[konzept_spiel#Anspruch und Schwierigkeit]] |
| Stufen-Faktoren (Hunger, Spieltrieb, Krankheit, Portion, Häufchen, Hygiene) | Baby: Hunger 180 %, Spieltrieb 50 %, Portion 50 %, Häufchen 50 %, Hygiene 200 %; übrige Stufen Portion, Häufchen, Hygiene 100 %; die weiteren Faktoren **[offen]**, s. [[konzept_spiel_leben#Stufen]] |
| Ei bis zum Schlüpfen | 15–30 min, zufällig |
| Dauer der Altersstufen | s. [[konzept_spiel_leben#Stufen]] |
| Minispiel: Höchstdauer | 40 s |
| Tag (Sonne) / Nacht (Mond) | 7:00–17:59 / 18:00–6:59 |
| Licht ausschalten möglich | ab 18:00 |
| Taghell, Lampe geht aus | spätestens 8:00 |
| Einschlafen nach Licht aus | 3–5 min |
| Aufwachen | Fitness über 90 und Licht (oder Tageslicht) länger als 1 min |
| Schonzeit im Nachtschlaf | 18:00–6:59; Werte stark gebremst **[offen]**, HP sinkt nie |
| Nickerchen | beginnt bei Fitness unter 40, wenn man das Tier lässt |
| Betreuung | einmal am Tag, höchstens 8 h; Untergrenzen Satt 40, Fitness 40, Spaß **[offen]** (Vorschlag 10) |
| Reset | nur im Zimmer: L + R 6 s halten, Piepton, dann M 6 s halten (Details **[offen]**) |
