---
type: spec
topic: system
status: aktuell
---

# Spec: Schnittstelle `visu` und Ausgabe an die Anzeige

Der verbindliche Vertrag der Visualisierung: die Aufrufe von `src/visu`
(Namespace `visu`, `visu.h`), ihre Wertebereiche und Rückgaben, die Abbildung
auf LUXEL, die Ausgabe-Schnittstelle zur Display-HAL (`luxel::SceneOutput`) und
die Geometrie des Panels (`src/hal/panel.h`). Präsens, datumsfrei. Aufbau und
Datenfluss: [[arch_visu]]; die HAL, die die Ausgabe bedient: [[arch_display]];
die API der Bibliothek:
[`libs/LUXEL/API.md`](../../libs/LUXEL/API.md); die Bilder, die das Spiel
braucht: [[konzept_spiel_grafik]]; das Warum steht in [[decisions]], was noch
kommt, in [[todo]].

## Verwendung

```cpp
visu::init(display);                       // einmal; display ist ein luxel::SceneOutput
visu::setPet(visu::Species::Cat, 1234);    // sagen, was zu sehen ist
visu::setLamp(true);
visu::setPoo(2);
// danach in festem Takt:
visu::tick(50);                            // Zeit seit dem letzten Aufruf in ms
```

- **Nur sagen, was zu sehen ist.** Das Spiel kennt keinen LUXEL-Typ; `visu.h`
  deklariert die Ausgabe nur vor (`luxel::SceneOutput`). Wie etwas aussieht,
  entscheidet LUXEL.
- **Ein Bildschirm, ein globaler Zustand**, nicht threadsicher: alle Aufrufe
  kommen aus dem Loop-Task. Plattformneutral, kein Heap.
- Die `set…`-Aufrufe ändern nur den Zustand; `tick` zeichnet und sendet, was sich
  seit dem letzten Bild geändert hat.
- Bis `setPet` gerufen wurde, zeigt das Zimmer kein Tier.

## Rückgabewerte

Alle Aufrufe der Gruppen Tier, Zimmer, Overlays und Screens liefern `bool`:

- `true`: Die Anforderung wird gezeigt.
- `false`: Sie wird **nicht (vollständig)** gezeigt, weil LUXEL sie noch nicht
  kann oder weil sie die Grenzen des Zimmers übersteigt; der Zustand bleibt, wie
  er war, bzw. nimmt die Grenze an (s. die Tabellen). Das ist kein Fehler: Das
  Spiel darf die Aufrufe schon heute absetzen. Was `false` liefert, zeigt
  `visu` auch nicht als eigenen Platzhalter.

## Frame

| Aufruf | Wirkung |
|---|---|
| `init(output)` | bindet die Ausgabe (`luxel::SceneOutput&`, muss alle späteren Aufrufe überleben); der nächste `tick` zeichnet das ganze Bild |
| `invalidate()` | erzwingt das ganze Bild beim nächsten `tick` (etwas anderes hat in das Display geschrieben) |
| `tick(dtMs)` | lässt Uhr und Tier um `dtMs` Millisekunden weiterlaufen und sendet, was sich geändert hat; `true`, wenn Pixel gesendet wurden; `false`, wenn nichts zu senden war, `init` fehlt oder die Ausgabe keinen Puffer lieferte |

`tick` wird in festem Takt gerufen; `dtMs` ist die echte vergangene Zeit seit dem
letzten Aufruf. LUXEL verlangt für die Animation höchstens 256 ms je Schritt,
größere Werte laufen langsamer ([[arch_visu#Takt]]).

## Tier

| Aufruf | Bedeutung | Rückgabe |
|---|---|---|
| `setPet(Species, seed)` | Tierart (`Cat`, `Dog`, `Owl`) und Seed; derselbe Seed ergibt mit derselben Bibliotheksversion dasselbe Individuum. Bei geänderter Art oder geändertem Seed teuer (erzeugt das Tier neu), sonst ohne Wirkung | `true` |
| `setPetState(PetState)` | Zustand des Tieres; unterstützt sind `Idle` und `Walking` | `true` für `Idle`, `Walking`; sonst `false` |
| `setFacing(Facing)` | Blickrichtung `Right` oder `Left` | `true` |
| `setStage(Stage)` | Altersstufe (`Baby` … `Senior`) | `false` |
| `showEgg(Species, EggPhase)` | Ei (`Select`, `Lying`, `Hatching`) | `false` |
| `showAngel(Species, AngelPhase)` | Engel (`Flying`, `Floating`) | `false` |

`PetState` kennt auch `Walking`, `Lying`, `Sick`, `Tired`, `Bored`, `Hungry`,
`Sleeping`, `FallingAsleep`, `WakingUp`, `Eating`, `HeadShake`, `Happy`,
`TakingPill`, `Bathing`, `Evolving`, `Dead`; außer `Idle` und `Walking`
liefern sie `false`.

## Zimmer

| Aufruf | Bedeutung | Rückgabe |
|---|---|---|
| `setLamp(on)` | Lampe an (`LampOn`) oder aus (`LampOff`) | `true` |
| `setPoo(count)` | Zahl der Häufchen, 0 bis `kMaxPoo` (3); das Zimmer hat Platz für 2: bei mehr zeigt es 2 | `true` für 0 bis 2, `false` darüber |
| `setSky(Sky, stars)` | Fenster: `Day` zeigt die Sonne, `Night` den Mond und bis zu 4 Sterne (einen je Engel); mehr als 4 Sterne zeigt das Zimmer nicht | `true` (auch bei mehr als 4 Sternen) |
| `setDoorNote(shown)` | Zettel an der Tür (Tier in der Tagesbetreuung) | `false` |

Die Lage der Elemente steht in [[arch_visu#Das Zimmer]].

## Overlays und Screens

Gezeigt werden die Status-Ansicht und die Rückkehr ins Zimmer; alles andere
liefert `false` und bleibt ohne Wirkung, solange LUXEL es nicht zeigt:

| Aufruf | Bedeutung | Rückgabe |
|---|---|---|
| `setStatusBars(StatusValues)` | wechselt in die Status-Ansicht: je Wert Icon und Balken in Prozent (`hp`, `satiety`, `fitness`, `fun`, `hygiene`, je 0 bis 100, größere Werte zeigt sie als 100), bei `sick` ein Fieberthermometer; keine Zonen-Marken. Erneuter Aufruf: neue Werte | `true` |
| `showSymbol(Symbol)` | Symbol für Grund oder Ursache (`Hunger`, `Boredom`, `Dirt`, `Full`, `Tired`, `Weak`, `Clean`, `NoPoo`, `StillDay`, `Clock`, `Disease`, `Sick`, `Zzz`); `Symbol::None` entfernt es | `false` |
| `showMenu(Menu, cursor)` | Menü (`Action`, `Food`, `Status`, `Difficulty`, `Confirm`, `Lock`) mit gewähltem Eintrag; bei `Lock` die gefüllten Punkte; `Menu::None` schließt es | `false` |
| `showScreen(Screen)` | Bildschirm (`Room`, `New`, `ComingSoon`, `Reset`); `Screen::Room` kehrt aus der Status-Ansicht ins Zimmer zurück | `true` für `Room`; sonst `false` |
| `showText(utf8)` | Text; `nullptr` oder `""` entfernt ihn | `false` |

Die Aufzählungen (`Species`, `Stage`, `PetState`, `Facing`, `EggPhase`,
`AngelPhase`, `Sky`, `Symbol`, `Menu`, `Screen`) und die Konstante `kMaxPoo` stehen
in `src/visu/visu.h`; sie sind vollständig für das, was das Konzept verlangt
([[konzept_spiel_grafik]]), auch wenn LUXEL noch nicht alles zeigt.

## Abbildung auf LUXEL

Welches LUXEL-Element zu welchem Aufruf gehört, legt `visu.cpp` fest; die Namen der
Kennungen stehen in `libs/LUXEL/LUXEL/Assets.h` (`ImageId`), `Types.h`
(`SpeciesId`, `Facing`) und `Animation.h` (`AnimationId`).

| `visu` | LUXEL |
|---|---|
| `Species::Cat`, `Dog`, `Owl` | `SpeciesId::Cat`, `Dog`, `Owl`; `Creature::generate(species, seed)` |
| `PetState::Idle`, `Walking` | `AnimationId::Idle`, `Walk` |
| `Facing` | `Creature::setFacing` (`Facing::Right`, `Left`) |
| Zimmer | `ImageId::RoomBackground` |
| Lampe | `ImageId::LampOn`, `LampOff` |
| Fenster | `ImageId::WindowSun` (Tag), `WindowMoon` (Nacht), `Star` |
| Häufchen | `ImageId::Poop` |
| Tier | `Scene::petInBox` mit Schatten in der Standardfarbe |
| Status-Ansicht | `ImageId::StatHp`, `StatSatiety`, `StatFitness`, `StatFun`, `StatHygiene`, `Scene::bar`; bei `sick` `ImageId::SymSick` ([[arch_visu#Die Status-Ansicht]]) |

## Ausgabe über `luxel::SceneOutput`

`luxel::SceneOutput` (`libs/LUXEL/LUXEL/Scene.h`) nimmt die fertigen Streifen
entgegen; am Gerät implementiert sie `display::Display`
([[arch_display]]). Je Streifen ruft die Szene in dieser Reihenfolge:

1. `acquire()`: ein freier Ausgabepuffer mit Platz für mindestens
   `luxel::kStripPixels` Pixel (280 × `luxel::kStripRows` = 280 × 20 = 5600). Der Aufruf
   darf blockieren, bis ein Puffer frei ist. `nullptr` bricht das Zeichnen ab;
   das nächste `draw` sendet dann das ganze Bild.
2. Die Szene füllt den Puffer.
3. `window(x, y, w, h)`: Zielfenster der folgenden Pixel (zeilenweise, `w * h`
   Stück, `h` höchstens `kStripRows`).
4. `send(buffer, pixels)`: sendet `pixels` Pixel an das Fenster. Danach fasst die
   Szene den Puffer nicht mehr an.

Die Pixel sind **RGB565 mit vertauschten Bytes** (das höhere Byte liegt zuerst
im Speicher; auf einer Little-Endian-CPU hält das `uint16_t` den vertauschten
Wert); die HAL schickt sie ohne zweiten Tausch an das Panel. Die Puffer gehören
der Ausgabe; am Gerät sind sie DMA-fähig, und ein Puffer ist wieder frei, sobald
die Ausgabe ihn gesendet hat. Auf jedes `acquire()` folgt genau ein `send()`,
bevor das nächste `acquire()` kommt; `window()` steht dazwischen. Die
Schnittstelle wird nicht über einen Basiszeiger gelöscht (der Destruktor ist
geschützt). Die Display-HAL prüft den Vertrag in `send` und verwirft einen
Verstoß mit einer Fehlerzeile ([[arch_display#DMA-Puffer]]).

`display::Display::acquire()` liefert `nullptr`, solange die Initialisierung nicht
gelungen ist; `visu::tick` meldet dann `false`.

Streifenhöhe und Bildbreite sind an zwei Stellen als `static_assert` gebunden
(`visu.cpp`, `display.cpp`): `luxel::kStripPixels` ist gleich
`panel::kWidth * luxel::kStripRows`, und `panel::kHeight` ist ein Vielfaches von
`luxel::kStripRows`.

## Panel-Geometrie

`src/hal/panel.h` (Namespace `panel`, Ziel `//src/hal:panel`) ist die eine
Stelle für die Größe des Bildes, wie das Spiel es sieht. Es ist plattformneutral
(`constexpr`, keine Arduino- oder IDF-Header) und im PC-Programm nutzbar.

| Konstante | Wert | Bedeutung |
|---|---|---|
| `kWidth` | 280 | Breite des Bildes im Querformat |
| `kHeight` | 240 | Höhe des Bildes |
| `kCornerRadius` | 26 | Radius der runden Display-Ecken in Pixeln |

- Pixel, Ursprung links oben, x nach rechts, y nach unten. Die Display-HAL dreht
  das Bild auf das native Hochformat des Panels ([[arch_display#Drehung]]);
  `APP_DISPLAY_WIDTH` und `APP_DISPLAY_HEIGHT` in `h/app_config.h` müssen mit
  `panel::kWidth` und `kHeight` übereinstimmen (`static_assert`).
- `panel::isVisible(x, y)` ist wahr für ein Pixel innerhalb des Bildes und
  innerhalb der Eckkreise mit Radius `kCornerRadius`, falsch außerhalb des Bildes
  und in den abgeschnittenen Ecken. Die Kreismittelpunkte liegen bei
  (r, r), (W − r, r), (r, H − r) und (W − r, H − r). Beurteilt wird der
  Pixelmittelpunkt gegen den Eckkreis, in ganzzahliger Form `u² + v² ≤ 4r²` mit
  `u = 2·dx + 1`, `v = 2·dy + 1` (`dx`, `dy`: Abstand in ganzen Pixeln vom
  Kreismittelpunkt).
- LUXEL zeichnet auch in die Ecken; was sichtbar sein soll, gehört in den
  sicheren Bereich. `visu.cpp` prüft die Lage jedes Elements von Zimmer und
  Status-Ansicht zur Übersetzungszeit mit `isVisible` auf die vier Eckpunkte seines Rechtecks.
- Die Geometrie ist Teil der Fachtests (`//tools/fw:test`, `test_panel.cpp`).
