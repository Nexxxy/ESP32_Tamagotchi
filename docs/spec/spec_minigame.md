---
type: spec
topic: spiel
status: aktuell
---

# Minispiel-System

Der Vertrag zwischen Spielkern, Minispielen und Grafik: wie ein Minispiel
angeschlossen ist, was es liefert, was die Grafik daraus macht und wie das erste
Spiel, der Hindernislauf, funktioniert. Die Spielregeln aus Spielersicht stehen
in [[konzept_spiel_minispiele#Regeln für alle Minispiele]] und
[[konzept_spiel_minispiele#Ablauf einer Runde]], die Umsetzung am Gerät in
[[arch_minigame]].

## Abhängigkeitsregel

- Ein Minispiel ist reine Spiellogik (C++, ohne Arduino, ohne Heap, ohne
  Exceptions). Es kennt **weder `visu` noch LUXEL noch den Spielkern**.
- Die Grafik kennt die Spiellogik nicht: Sie bekommt nur Daten (die Bühne).
- Verbunden wird beides allein in der Anwendung (`src/app.cpp`).
- Zum Spielkern geht aus einer Runde nur **eine Zahl von 0 bis 100 %** (der
  Erfolg, als Geschick der Aktion Spielen). Die Runde selbst verbucht nichts.

## Schnittstelle eines Spiels

`src/core/minigame/minigame.h`, Namespace `minigame`:

| Teil | Inhalt |
|---|---|
| `Minigame::start(setup)` | neue Runde; `Setup::seed` ist die einzige Zufallsquelle |
| `Minigame::step(input)` | ein Schritt von `kStepMs` = 20 ms; `false`: das Spiel ist endgültig vorbei, die kurze Schlusspose eingerechnet |
| `Minigame::describe(stage)` | füllt die Bühne mit dem, was zu sehen ist |
| `Minigame::outcome()` | `scorePercent` (0 bis 100), `survivedMs`, `hits` |
| `Minigame::demoInput()` | was ein guter Spieler im nächsten Schritt drücken würde (Demo und Tests) |
| `Input` | `held` (in diesem Schritt unten) und `pressed` (gerade gedrückt), Masken `input::kBtnL` / `kBtnM` / `kBtnR` |
| `Entry` | `id` (Codename, etwa für die Konsole), `splash` (Codename des Titelbilds), `create` |

- **Fester Schritt:** Ein Spiel rechnet nur in Schritten von 20 ms, unabhängig
  von der Bildrate. Dieselbe Folge aus Seed und Tasten ergibt dieselbe Runde.
- **Fester Speicher:** Das Spielobjekt liegt in einem festen Bereich der
  Sitzung (`kArenaSize` = 128 Byte, `kArenaAlign` = 8), wird nie zerstört und
  muss trivial zerstörbar sein. `create<T>()` prüft das beim Übersetzen.
- **Registry** (`src/core/minigame/registry.h`): die Liste aller Spiele mit
  `count()`, `at(i)`, `find(id)` und `pick(zufallszahl)`.

## Ablauf der Sitzung

`minigame::Session` (`session.h`) hält das Spiel und führt es durch die Phasen.
Der Aufrufer gibt ihr die Zeit und die Tasten.

| Phase | Dauer | Was gilt |
|---|---|---|
| `Splash` | 3 s (`kSplashMs`) | Titelbild; Tastendrücke zählen nicht |
| `Play` | bis `step()` `false` liefert, höchstens 60 s (`kMaxPlayMs`, Sicherheitsgrenze) | das Spiel läuft |
| `Stars` | 3 s (`kStarsMs`) | Ergebnis in Sternen |
| `Done` | | die Runde ist vorbei |

- **Sterne** (`starsFor()`): unter 40 % ein Stern, unter 100 % zwei, 100 % drei.
- Dauert ein Durchlauf länger als ein Schritt, werden die fehlenden Schritte
  nachgeholt, höchstens 1 s je Aufruf (`kMaxGapMs`).
- Ein Druck vor dem nächsten fälligen Schritt bleibt für diesen Schritt
  vorgemerkt; jeder Druck gehört zu genau einem Schritt.
- `stop()` beendet die Runde sofort und ohne Ergebnis.
- Im Demo-Betrieb bekommt das Spiel `demoInput()` statt der Tasten.

## Bühne

Die Bühne (`src/core/minigame/stage.h`) benennt Dinge, Aktionen und Kulissen. Wie
sie aussehen, sagt sie nicht.

| `Stage`-Feld | Bedeutung |
|---|---|
| `backdrop` | Kulisse (`Backdrop::None`: keine) |
| `scroll` | so viele Pixel ist der Boden seit Rundenbeginn nach links gewandert |
| `groundY` | y der Bodenlinie |
| `hearts`, `maxHearts` | Herzen (`maxHearts` 0: keine Anzeige) |
| `timePercent` | Restzeit in Prozent, kleiner 0: kein Balken |
| `actors`, `count` | höchstens `kMaxActors` = 12 Akteure, **in Zeichenreihenfolge** |

| `Actor`-Feld | Bedeutung |
|---|---|
| `id` | bleibt demselben Ding, solange es auf der Bühne ist (daran hängt der Animationszustand der Grafik) |
| `thing` | `Runner`, `Crate`, `Bird`, `Stone` |
| `action` | `Run`, `Jump`, `Land`, `Duck`, `Brake`, `CatchUp`, `Hit`, `Win`, `Lose`, `Idle`, `Fly`, `Announce`, `Fall`, `Shatter` |
| `progress` | 0 bis 255, Fortschritt einer Aktion bekannter Länge |
| `flags` | `kInvulnerable`: gerade unverwundbar |
| `box` | **Trefferbox** in Bildschirmpixeln (`x`, `y`, `w`, `h`), darf außerhalb des Bildschirms liegen |

Die Namen für den Grafik-Katalog (`"Runner"`, `"Jump"`, `"Meadow"`) liefert
`nameOf()`.

## Regeln zwischen Spiellogik und Grafik

Der Core sagt, **was wo ist und was es tut**; LUXEL bestimmt, **wie es
aussieht**.

| Wer | entscheidet |
|---|---|
| Core | was erscheint, wann, wo und wie schnell; Größe der Trefferbox und was als Treffer zählt; wann, wo und wie lange eine Warnung steht; ob etwas ein Stein oder ein Ast ist |
| Grafik | Aussehen, Drehen, Zerbrechen; wie die Figur läuft, springt, sich duckt, landet, Staub aufwirbelt; wie eine Warnung aussieht (Schatten, Wackeln, Glitzern); Kulisse, Titelbild, Herzen, Sterne |

1. Die **Box ist die Trefferbox**. Das Bild darf leicht überstehen, muss aber
   zu ihr passen, sonst wirken Treffer unfair. Bodennahe Dinge schließen unten bündig mit der Box ab.
2. **Bewegung kommt vom Core.** LUXEL verschiebt nichts, was für Treffer zählt;
   Drehen, Wippen, Stauchen und Partikel sind frei.
3. **`progress`** läuft bei einmaligen Aktionen (Sprung, Fall, Zerspringen).
   Schleifen wie Laufen haben ihre eigene Uhr oder richten sich nach `scroll`,
   damit die Füße nicht rutschen.
4. **Keine Ereignisse.** „Gelandet“ oder „getroffen“ sind Aktionen. Der Core
   hält jede Aktion **mindestens 100 ms**. Ausnahme: Tastendruck, Treffer und
   Rundenende schneiden die laufende Aktion sofort ab.
5. Der Core sagt, wann und wo gewarnt wird, die Grafik gestaltet die Warnung.
   Bei `Announce` ist die Box der Landeplatz, bei `Fall` die aktuelle Lage.
6. Die **Reihenfolge der Akteure ist die Zeichenreihenfolge**; Schatten dürfen
   unter allen Dingen liegen.
7. **Fehlt eine Grafik, steht ein Kasten mit dem Namen da** (nächster
   Abschnitt). Kein Spiel wartet auf die Grafik.

## Fehlende Grafik

| Es fehlt | Zu sehen |
|---|---|
| ein Ding | ein Kasten in der Größe der `box` mit dem Namen in der Mitte (blinkt, wenn unverwundbar) |
| nur eine Aktion eines vorhandenen Dings | die Grundpose des Dings (in der Galerie ein Kasten mit Ding und Aktion) |
| die Kulisse | einfarbiger Himmel, einfarbiger Boden ab der Bodenlinie, der Name klein oben |
| das Titelbild | einfarbiges Bild, der Name groß in der Mitte |

Lange Namen stehen über den Kasten hinaus auf dunklem Grund; Tippfehler fallen
so als Kasten auf. Ein Kasten belegt zwei Elemente der Szene. Welche Namen noch
ohne Grafik sind, listet `bz run //tools/fw:catalog` (Dinge, Kulissen und
Titelbilder; informiert nur, schlägt nicht fehl).

## Trefferboxen anzeigen

Der Befehl `minigame boxes on|off` legt die Trefferboxen über die Bühne, auch
außerhalb einer Runde; die Einstellung bleibt, bis sie geändert wird. Alle
Befehle: [[arch_firmware_konsole]].

## Hindernislauf

Das erste Minispiel: `id` `obstacle_run`, Titelbild `ObstacleRun`, Kulisse
`Meadow` (Boden bei y = 192), Code `src/minigames/obstacle_run/`. Aus
Spielersicht: [[konzept_spiel_minispiele#Hindernislauf]].

### Dinge und Aktionen

| Ding | Trefferbox (B × H) | Lage | Aktionen |
|---|---|---|---|
| `Runner` (Figur) | 28 × 48, geduckt 40 × 24 | steht auf dem Boden, Mitte bei x = 140 | `Run`, `Jump`, `Land`, `Duck`, `Brake`, `CatchUp`, `Hit`, `Win`, `Lose` |
| `Crate` (Kiste) | 24 × 28 | auf dem Boden | `Idle` |
| `Bird` (Vogel) | 36 × 24 | Unterkante 30 px über dem Boden | `Fly` |
| `Stone` (Stein) | 22 × 22 | fällt an einen Landeplatz: Mitte (x = 140) oder links (x = 60) | `Announce`, `Fall`, `Shatter` |

### Steuerung und Figur

| Taste | Wirkung |
|---|---|
| L | springen: feste Höhe (74 px) und Dauer (750 ms). Ein Druck in den letzten 120 ms eines Sprungs springt bei der Landung erneut |
| R halten | ducken, nur am Boden, mindestens 100 ms |
| M halten | bremsen, am Boden und in der Luft, mindestens 100 ms: Die Figur fällt mit 100 px/s bis x = 60 zurück und holt danach mit demselben Tempo wieder auf |

### Treffer, Ende und Wertung

- Eine Berührung zählt, wenn sich die Boxen in beiden Richtungen mindestens
  4 px überlappen. Jedes Hindernis trifft höchstens einmal.
- **Zwei Herzen.** Nach dem ersten Treffer 300 ms Stolpern (`Hit`) und 1,5 s
  Unverwundbarkeit; ein in dieser Zeit berührtes Hindernis ist verbraucht. Der
  zweite Treffer beendet den Lauf.
- Ein Stein trifft nur beim Fallen.
- Der Lauf dauert 40 s. Wertung: Anteil der überstandenen Zeit, 100 % nur für den
  vollen Lauf (sonst höchstens 99 %).
- Nach dem Ende steht 1,2 s lang die Pose `Win` oder `Lose`.

### Zeitplan und Hindernisse

- Der Boden läuft anfangs mit 130 px/s und wird linear bis 200 px/s schneller.
- Geplant wird nach dem Schritt, in dem ein Hindernis bei der Figur ankommt
  (Kiste und Vogel: Mitte an der Mittelspalte; Stein: Aufschlag). Das erste ist
  eine Kiste, Ankunft 3,0 bis 3,6 s. Der Abstand zweier Ankünfte ist zufällig:
  anfangs 1,8 bis 2,8 s, am Ende 1,4 bis 2,2 s.
- Stufen: zuerst nur Kisten; ab 10 s auch Vögel (davor ist keiner im Bild); ab
  20 s auch Steine in der Mitte und links (davor wird keiner angekündigt).
- Ein Stein wird 900 ms angekündigt und fällt dann 1,2 s lang, beschleunigt.
  Nach dem Aufschlag zerspringt er 360 ms.
- Gezogen wird ohne Zurücklegen: Jede Art einer Stufe kommt bald dran.
- **Fairness:** Vor einem Stein in der Mitte liegen mindestens 2,3 s Abstand
  (außer nach einem anderen Stein in der Mitte), sodass sofortiges Bremsen immer
  sicher ist. Nach einem Stein vergehen bis zur nächsten Kiste oder zum nächsten
  Vogel mindestens 1,8 s (Zeit, um zur Mitte zurückzukommen).
- Höchstens sechs Hindernisse sind gleichzeitig auf der Bühne.

Alle Stellwerte stehen als Konstanten im Namespace `minigame::obstacle`
(`obstacle_run.h`) und dürfen nach Gefühl geändert werden. Der Demo-Spieler
springt über Kisten, duckt sich unter Vögeln und bremst vor einem Stein in der
Mitte; einen Stein links ignoriert er.

## Ein neues Spiel hinzufügen

1. Ordner `src/minigames/<name>/` mit einer Klasse, die `Minigame` erfüllt
   (Header, Quelle, `BUILD.bazel`). Abhängigkeiten nur auf die plattformneutralen
   Teile (`//src/core/minigame`, bei Bedarf `//src/core/input`,
   `//src/core/rng`).
2. Braucht es neue Dinge, Aktionen oder Kulissen: die Aufzählungen in `stage.h`
   und die Namen in `stage.cpp` ergänzen.
3. Eine Zeile in der Liste in `src/core/minigame/registry.cpp` und die
   Abhängigkeit im Ziel `//src/core/minigame:registry`.
4. Den Namen des Titelbilds in die Liste `kSplashNames` in `tools/fw/catalog.cpp`
   eintragen.
5. Fachtests in `tools/fw`, ein Usecase ([[spec_test]]).
6. Grafik bestellen: `bz run //tools/fw:catalog` zeigt dem Grafik-Entwickler, was
   fehlt. Bis die Grafik kommt, spielt sich das Spiel mit Kästen.

Spielkern, Sitzung, Anwendung und `visu` bleiben dabei unverändert.
