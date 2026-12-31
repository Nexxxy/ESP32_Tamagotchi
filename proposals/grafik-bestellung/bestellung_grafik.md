# Bestellung an das Grafik-Team

Stand 31.12.2026, Branch `feature/poc8_shooter`, Commit `94e5754`. Nur dort gibt es die Namen des neuen Minispiels.

## Kurz gesagt

Am wichtigsten ist die Grafik für das zweite Minispiel, den **Weltraum-Shooter**. Er ist fertig spielbar, zeigt aber nur Kästen mit Namen. Dazu kommen eine Grafik für die wirkende Medizin, eine Lampe im Krankenzimmer, die man ausschalten kann, und zwei kleine Korrekturen.

| Nr. | Was | Art | Wichtigkeit |
|---|---|---|---|
| 1 | Weltraum-Shooter: 10 Dinge, Kulisse, Titelbild | neu | hoch |
| 2 | Grünes Plus für die wirkende Medizin | neu, ersetzt unseren Platzhalter | mittel |
| 3 | Krankenzimmer: Lampe an und aus | Änderung | mittel |
| 4 | Zzz am Bildrand abgeschnitten, Strich durch die Prozentzahl | Korrektur | klein |
| 5 | Flackern, langes Bild bei der Entwicklung, Minispiele bei Nacht | Fragen an euch | – |

Ihr könnt jeden Punkt einzeln liefern. Beim Shooter ersetzt jede fertige Grafik sofort ihren Kasten.

## 1. Weltraum-Shooter

Ein Raumschiff fliegt nach rechts durch den Weltraum und schießt von selbst. Der Spieler steuert nur die Höhe und zündet Superbomben. Gegner zerplatzen, Felsen muss man ausweichen. Nach 40 s kommt der Endgegner, spätestens nach 60 s ist die Runde vorbei.

**Vorgegeben:** Weltraum, Raumschiff, lustige Gegner, die zerplatzen, nichts Gruseliges. **Alles andere entscheidet ihr**, auch wie Gegner und Endgegner aussehen. Unsere Namen sagen nur, was ein Ding tut.

### Dinge

Die Größen sind die Trefferboxen (Breite × Höhe in Pixeln). Zeiten gelten für Aktionen mit `progress` 0 bis 255, ohne Zeit ist es eine Schleife.

| Name | Box | Aktionen | Was es tut |
|---|---|---|---|
| `Ship` | 32 × 20 | `Fly`, `Hit` (300 ms), `Win`, `Lose` (je 1,2 s) | schaut nach rechts, linke Kante immer bei x = 24 |
| `Flyer` | 26 × 20 | `Fly`, `Burst` (300 ms) | einfacher Gegner, fliegt gerade nach links |
| `Wobbler` | 28 × 22 | `Fly`, `Burst` (300 ms) | fliegt in Wellen: 30 px hoch und runter, einmal in 1,6 s |
| `Gunner` | 32 × 24 | `Fly`, `Shoot` (200 ms), `Burst` (300 ms) | langsam, schießt nach links |
| `Rock` | 28 × 28 | `Fly`, `Burst` (300 ms) | Schüsse prallen ab, nur die Superbombe zerstört ihn |
| `ExtraShot` | 24 × 24 | `Fly` | zum Einsammeln: Doppelschuss |
| `ExtraBomb` | 24 × 24 | `Fly` | zum Einsammeln: eine Superbombe |
| `ExtraHeart` | 24 × 24 | `Fly` | zum Einsammeln: ein Herz |
| `Boss` | 64 × 56 | `Fly`, `Announce` (500 ms), `Shoot` (300 ms), `Hit` (300 ms), `Burst` (1,2 s) | Endgegner am rechten Rand, schwebt auf und ab |
| `Blast` | 16 × 204 | `Fly` (400 ms) | Druckwelle der Superbombe, läuft vom Schiff zum rechten Rand |

- **Extras:** Man muss sie ohne Text unterscheiden können und sofort sehen, dass sie gut sind. Bombe und Herz sollten zur Anzeige oben links passen. Beim Einsammeln verschwinden sie ohne eigene Aktion.
- **Felsen:** Sie sollen klar anders aussehen als Gegner, denn darauf zu schießen hilft nicht.
- **Schiff:** `kActorInvulnerable` ist nach einem Treffer 1,5 s lang gesetzt, wie beim Hindernislauf. Hoch und runter melden wir nicht als eigene Aktion.
- **Endgegner:** `Announce` muss auffallen, daran erkennt das Kind die nächste Salve. `Hit` kommt nur bei der Superbombe, normale Treffer zeigt der Energiebalken. Den Balken zeichnen wir direkt über der Box, dort bitte nichts überstehen lassen.
- **Schüsse** starten auf halber Höhe der Box: beim Schiff rechts, bei `Gunner` und `Boss` links. Beim Doppelschuss sind es zwei, 6 px über und unter der Mitte.
- **Druckwelle:** ein schmales Band, bitte kein Blitz über das ganze Bild.
- **Schatten:** Es gibt keinen Boden (`groundY` = 240), die Schattenfunktionen bleiben also leer.

### Kulisse `Space`

- Dunkel und ruhig, mit wenigen Sternen. Jeder bewegte Stern kostet Bildrate, ein größtenteils stehender Himmel ist völlig in Ordnung.
- `scroll` wächst um 50 px pro Sekunde.
- Die Schiffsbahn reicht von y = 28 bis 232. Oben liegen Herzen, Bomben und Zeitbalken (y 10 bis 22).
- Unsere Schüsse sind gelb mit schwarzem Rand (10 × 5), die der Gegner rot mit weißem Rand (7 × 7). Beide müssen gut zu sehen sein.

### Titelbild `SpaceShooter`

Ganzes Bild, steht 3 s still und kommt ohne Text aus. Es soll zeigen, worum es geht: Schiff, Gegner, Schüsse.

### Platz in der Szene

Eine Szene fasst 64 Elemente (`Scene::kMaxItems`). Was nicht mehr passt, fehlt im Bild, und zwar zuerst die Schüsse und die Anzeige, weil sie zuletzt kommen.

| Elemente | höchstens |
|---|---|
| Schüsse | 20 |
| Herzen, Bomben, Zeitbalken, Energie des Endgegners | 6 |
| Dinge, bei einem Element je Ding | 12 |
| rote Trefferboxen zum Prüfen | 12 |
| **bleibt für die Kulisse** | **14** |

Zum Vergleich: Die Wiese im Hindernislauf braucht 19. Reicht euch der Platz nicht, erhöht ihr `kMaxItems`. Das kostet nach unserer Schätzung rund 50 Byte RAM je Element. Sagt uns dann bitte Bescheid.

### Bildrate

Mit Kästen auf ruhendem Grund läuft der Shooter am Board mit 50 Bildern pro Sekunde, das längste Bild braucht 29 ms. Mit eurer Grafik sollen es **im Mittel mindestens 30 Bilder pro Sekunde und höchstens 60 ms für das längste Bild** sein. Wir messen das nach der Lieferung am Board.

### Wenn ihr mögt

Schüsse, Bombenvorrat und Energiebalken zeichnen wir selbst in `src/visu`. Wollt ihr sie gestalten, gebt uns Funktionen dafür, etwa als Erweiterung von `buildHud`. Je Schuss darf es nur ein Element sein.

## 2. Grünes Plus für die wirkende Medizin

Nach der Pille bleibt das Tier im Krankenzimmer, bis sie nicht mehr wirkt. Solange steigen grüne Plus-Zeichen um das Tier auf, damit das Kind sieht: Es wird gesund. Das ist bisher ein Platzhalter aus Rechtecken (`buildHealing` und `drawPlus` in `src/visu/visu.cpp`).

Wir brauchen zwei Dinge:

1. **Ein Partikel**, zum Beispiel `ParticleKind::Plus`, das ruhig aufsteigt wie die Seifenblasen.
   - Etwa 16 bis 20 px groß, vier bis fünf gleichzeitig.
   - Gut zu sehen vor dem hellen Krankenzimmer, bei Nacht und vor dem grünlichen kranken Tier.
   - Es muss **gleichzeitig mit einem anderen Dauer-Effekt** laufen, etwa mit den Seifenblasen beim Baden. Heute hat ein `ParticleSystem` nur einen Erzeuger.
2. **Ein stehendes Bild, 24 × 24 px**, für die Status-Ansicht links neben dem Fieberthermometer, auf dunkelblauem Grund.

Der Effekt läuft lange, im normalen Spiel eine Stunde am Stück. Er soll deshalb wenig Rechenzeit kosten.

## 3. Krankenzimmer: Lampe an und aus

Das Tier hält sich jetzt länger im Krankenzimmer auf und schläft dort auch. Die Lampe ist aber fest ins Bild gezeichnet: Ob das Licht an ist, sieht man nachts nur daran, dass das Zimmer etwas dunkler ist, und tagsüber gar nicht.

**Wunsch:** `RoomSickroom` mit ausgeschalteter Lampe und dazu die leuchtende Lampe als eigenes Bild, wie `LampOff` und `LampOn` im Wohnzimmer. Zwei fertige Zimmerbilder gehen auch. Das Umschalten und den Lichtschein bei Nacht bauen wir ein. Die übrigen Zimmer können bleiben, dort ist das Tier nur für ein paar Sekunden.

## 4. Kleine Korrekturen

- **Zzz abgeschnitten:** Beim Schlafen ragt das zweite Z rechts aus dem Bild. Gesehen bei `CAT_BABY`, `DOG_BABY` und `DOG_CHILD`, beim Hunde-Baby bleibt fast nichts übrig. `CAT_CHILD` und beide jungen Eulen sind in Ordnung, ältere Stufen haben wir nicht geprüft. Stelle: `PetState::Sleeping` in `States.cpp`.
- **Strich durch die Zahl:** In der Status-Ansicht läuft die Marke bei 50 % mitten durch die Prozentzahl. Die Zahl soll frei lesbar sein, zum Beispiel indem die Marke dort unterbrochen wird. Stelle: `Kind::Bar` in `Scene.cpp`.

## 5. Fragen an euch

1. **Flackern im Zimmer:** Seit ihr nur noch die geänderten Stellen zeichnet, ist es schwächer, aber noch leicht zu sehen. Im Menü und im Hindernislauf flackert nichts. Unsere Vermutung: Im Zimmer kommt der Bereich um das Tier in langsam gerechneten Streifen an. Würde es helfen, ihn erst im Speicher fertig zu zeichnen und dann in einem Stück zu senden? Wir schätzen dafür rund 35 KB RAM. Oder habt ihr eine bessere Idee? Messwerte: [Vorschlag zum Teilzeichnen](../anti-flicker/vorschlag_luxel-teilzeichnen.md).
2. **Entwicklung vom Baby zum Kind:** Dort braucht das längste Bild am Board rund 140 ms. Könnt ihr das verkürzen?
3. **Minispiele bei Nacht:** Titelbild und Wiese des Hindernislaufs sind auch nachts taghell. Was haltet ihr von einer Nacht-Fassung, und wie aufwendig wäre sie?

## Das braucht ihr nicht zu machen

- **Schon geliefert, wir müssen es nur einbauen:** Gestank (`Stink`) und Fliegen (`Flies`) über alten Häufchen, das Symbol für die Todesursache beim Geist (`SymIllnessDeath`).
- **Noch nicht entschieden, bitte nicht anfangen:** eigene Minispiele für Baden und Saubermachen, Wolken-Schießen, Flatterflug.

## Ausprobieren

Im Repo-Ordner, aus der aktivierten Umgebung (`. .\start_env.ps1`):

```powershell
.\bz.ps1 run //tools/fw:catalog       # welche Namen noch keine Grafik haben
.\bz.ps1 run //tools/pcsim:tamasim    # Simulator am PC
```

Im Konsolenfenster des Simulators:

```text
minigame demo space_shooter seed=7    spielt sich selbst, auch den Endgegner
minigame run space_shooter seed=7     selbst spielen: Pfeil links = hoch, rechts = runter, unten = Superbombe
minigame boxes on                     Trefferboxen einblenden
```

## Fertig ist es, wenn

- `//tools/fw:catalog` beim Shooter nichts mehr als fehlend meldet,
- die Bilder zu den Trefferboxen passen (`minigame boxes on`),
- `.\bz.ps1 build //...` und `.\tools\ps\test.ps1` fehlerfrei laufen.

Die Messung am Board und den Einbau in `src/visu` übernehmen wir.
