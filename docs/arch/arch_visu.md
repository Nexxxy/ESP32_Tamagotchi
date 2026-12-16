---
type: arch
topic: system
status: aktuell
---

# Architektur: Visualisierung (LUXEL und `visu`)

Wie alles, was das Display zeigt, entsteht: die Grafik-Bibliothek LUXEL, die
Schnittstelle `src/visu` zum Spiel, die Ausgabe über die Display-HAL, der Takt,
der Speicher, das Layout von Zimmer und Status-Ansicht und der Umgang mit Fehlendem. Ist-Stand,
datumsfrei. Der Vertrag von `visu` (Aufrufe, Wertebereiche, Abbildung auf LUXEL,
Ausgabe, Panel-Geometrie) steht in [[spec_visu]], die Display-HAL in
[[arch_display]], die Verdrahtung in der Firmware in [[arch_firmware]], die
Bildliste des Spiels in [[konzept_spiel_grafik]]; das Warum in [[decisions]],
was noch kommt, in [[todo]].

## Überblick

Das Spiel sagt `visu`, **was** zu sehen ist (Tier, Zimmer, Lampe …); LUXEL
entscheidet, **wie** es aussieht, und gibt das Bild in Streifen aus. Es gibt
keinen Zeichencode außerhalb von LUXEL und kein Spritesheet: Tiere, Zimmer,
Symbole und Menüs entstehen prozedural.

```text
src/app.cpp        Timer "frame" (50 ms): visu::tick(dt); Tasten: visu::set...()
      |
src/visu           Schnittstelle des Spiels (visu.h); einziger Code außer der HAL, der LUXEL einbindet
      |
libs/LUXEL         Scene (Elemente, Vergleich mit dem letzten Bild) + Creature (Tier)
      |            -> Streifen 280 x 20, nur geänderte Rechtecke
      v
luxel::SceneOutput = display::Display (src/hal/display.*, DMA)   [[arch_display]]
```

## Zuständigkeit

LUXEL ist **eigener Code im Repo** (`libs/LUXEL`, Namespace `luxel`) und gehört
dem Grafik-Entwickler: Er arbeitet direkt im Repo; Änderungen am Kern von LUXEL
gibt nur er frei, die Core-Entwickler fassen ihn nicht an. Die API steht in
[`libs/LUXEL/API.md`](../../libs/LUXEL/API.md) (Szene, Elemente, Ausgabe,
Teil-Updates, Tiere, Zustände, Bilder); sie wird hier nicht wiederholt. Die
Firmware nutzt LUXEL ausschließlich über `src/visu`: Nur `visu.cpp` und die
Display-HAL (sie implementiert `luxel::SceneOutput`) binden Header aus
`libs/LUXEL/LUXEL/` ein, `visu.h` selbst enthält keinen LUXEL-Typ. Was LUXEL
ändert, trifft deshalb nur `visu.cpp`.

## Aufbau von LUXEL (soweit die Firmware ihn nutzt)

- **`luxel::Scene`** hält eine Liste von Elementen (Bilder, Tiere, Rechtecke,
  Text, Balken) fester Größe, ohne Heap. Der Aufrufer beschreibt bei jedem
  Bild die **ganze** Liste neu (`begin`, `image`, `petInBox` …); die Szene
  vergleicht sie selbst mit dem zuletzt gesendeten Bild und `draw` sendet nur
  die geänderten Rechtecke, bei zu vielen das ganze Bild. Ein Element weiter
  hinten in der Liste überdeckt die davor.
- **`luxel::Creature`** ist das Tier: Art und Seed erzeugen ein Individuum
  (`generate`, gleiche Eingabe und gleiche Bibliotheksversion ergeben dasselbe
  Tier), Animationen und Zustände laufen über `update(dtMs)`. Es rendert in
  einen kleinen Puffer (`PetCanvas`, je Tier einer); die Szene skaliert ihn mit
  dem größten ganzzahligen Faktor, der in einen Kasten passt (`petInBox`).
- **Ausgabe in Streifen:** Es gibt keinen Bildpuffer. Die Szene rendert Streifen
  von 280 × 20 Pixeln in einen Puffer der Ausgabe (`luxel::SceneOutput`:
  `acquire`, `window`, `send`) und schickt jeden gleich ab; das Bild liegt nie
  vollständig im RAM. Die Pixel sind RGB565 mit vertauschten Bytes. Liefert
  `acquire` keinen Puffer, bricht `draw` ab und sendet beim nächsten Mal alles.
- **Zeit:** `begin` bekommt die Zeit in Millisekunden und bestimmt damit die
  Phase animierter Bilder. `nextChangeMs()` nennt die Zeit bis zur nächsten
  Änderung durch Animationen; die Firmware nutzt es noch nicht, s. [[#Takt]].

## `visu`

`src/visu/visu.h` und `visu.cpp`: die einzige Schnittstelle des Spiels zur
Anzeige ([[spec_visu]]).

- **Zustand:** ein globales Objekt (`State`) mit Szene, Tier, Zeichenfläche des
  Tiers, Ausgabe-Zeiger, eigener Uhr und dem, was gezeigt werden soll (Tierart,
  Seed, Gehen, Lampe, Häufchen, Himmel, Status-Ansicht mit ihren Werten). Die `set…`-Aufrufe ändern nur diesen
  Zustand; gezeichnet wird in `tick`. Alles läuft im Loop-Task, nichts ist
  threadsicher.
- **`tick(dtMs)`:** addiert `dtMs` zur eigenen Uhr, lässt das Tier um `dtMs`
  weiterlaufen, beschreibt das Zimmer ([[#Das Zimmer]]) oder die Status-Ansicht
  ([[#Die Status-Ansicht]]) komplett neu und ruft `Scene::draw` auf die gebundene
  Ausgabe. Gesendet wird nur, was sich seit dem
  letzten Bild geändert hat (ein ruhiges Tier ändert das Bild selten).
  `init(output)` bindet die Ausgabe und erzwingt ein Vollbild; `invalidate()`
  erzwingt es ebenfalls, wenn etwas anderes ins Display geschrieben hat.
- **Tier wechseln:** `setPet` erzeugt das Tier neu, wenn Art oder Seed vom
  letzten Aufruf abweichen (das dauert spürbar und blockiert den Loop; bei
  gleichen Werten tut es nichts) und startet die Animation neu, damit das neue
  Tier mit seiner eigenen Gehgeschwindigkeit läuft.
- **Nicht unterstützt:** Was LUXEL für die Firmware noch nicht liefert
  (Altersstufen, Eier, Engel, Türzettel, Symbole, Menüs, andere Screens als das
  Zimmer, Text, die meisten Tierzustände), ist ein Stub: Der Aufruf liefert `false` und
  ändert nichts; `visu` malt dafür nichts selbst. Sobald LUXEL es kann, ändert
  sich nur `visu.cpp`. Die Regel, dass es außerhalb von LUXEL keinen
  Zeichencode gibt, steht in [[decisions]].

## Das Zimmer

`buildRoom` beschreibt die Szene in Zeichenreihenfolge (Hintergrund zuerst, das
Tier zuletzt). Die Lage ist als `constexpr` im Code festgelegt und über
`static_assert`s gegen die runden Ecken des Panels
([[spec_visu#Panel-Geometrie]]) und gegen Überlappung geprüft:

| Element | Bild (LUXEL) | Lage und Größe |
|---|---|---|
| Hintergrund | `RoomBackground` | (0, 0), ganzes Bild |
| Lampe | `LampOn` / `LampOff` | oben mittig, (124, 0), 32 × 64 |
| Fenster | `WindowSun` am Tag, `WindowMoon` in der Nacht | links in der oberen Hälfte, (24, 56), 64 × 64 |
| Sterne | `Star`, bis zu 4, nur in der Nacht | im Fenster, je Scheibe ein fester Versatz |
| Häufchen | `Poop`, 0 bis 2 | unten links, (8, 192) und (56, 192), je 40 × 40 |
| Tier | `petInBox` | Kasten (96, 40), 176 × 160 (zwei Drittel der Bildhöhe), rechts von Fenster und Häufchen |

Der Kasten überlappt weder Fenster (x 24 bis 87) noch Häufchen (x 8 bis 95);
nur die Lampe (y 0 bis 63) reicht in seine Oberkante. Das Tier füllt den Kasten
von unten und überdeckt nur, was es braucht. Das Element-Limit von LUXEL
(`Scene::kMaxItems`, `dropped()` zählt Überläufe) wird vom Zimmer bei Weitem
nicht erreicht.

## Die Status-Ansicht

`setStatusBars` schaltet von der Zimmer- auf die Status-Ansicht um, ein weiterer
Aufruf liefert neue Werte; `showScreen(Screen::Room)` schaltet zurück. Der
Zustand von Zimmer und Tier bleibt dabei erhalten, das Tier läuft weiter.
`buildStatus` beschreibt die Szene auf schwarzem Grund; die Lage ist wie beim
Zimmer als `constexpr` festgelegt und per `static_assert` gegen Ecken und
Überlappung geprüft:

| Element | Bild (LUXEL) | Lage und Größe |
|---|---|---|
| Fünf Zeilen zu 48 px: HP, Satt, Fitness, Spaß, Hygiene | `StatHp`, `StatSatiety`, `StatFitness`, `StatFun`, `StatHygiene` | Icon 48 × 48 bei x 28 |
| Balken je Zeile | `Scene::bar` (rot, orange, gelb, pink, hellblau) | (84, Zeilenmitte), 136 × 20 |
| Fieberthermometer, nur bei `StatusValues::sick` | `SymSick` | rechts der Balken, (232, 104), 32 × 32 |

Die Balken haben keine Marken an den Zonen-Grenzen. Die Firmware ruft die
Ansicht noch nicht auf ([[todo]]).

## Takt

LUXEL kann sagen, wann es wieder etwas zu zeichnen gibt (`nextChangeMs`); die
Anbindung an den Scheduler ([[spec_sched]]) ist noch nicht gebaut. Bis dahin
zeichnet ein **App-Timer** „frame“ (`src/app.cpp`) im festen Takt von 50 ms
(`kFrameMs`, rund 20 Bilder je Sekunde): Er misst die echte vergangene Zeit
seit dem letzten Lauf, behält den Rest unter einer Millisekunde und ruft
`visu::tick(dtMs)`. Die Bibliothek verlangt für `update` höchstens 256 ms je
Schritt; bei 50 ms Takt ist das nur nach einem sehr langen Rückruf in Gefahr.
Hat sich seit dem letzten Bild nichts geändert, sendet `tick` nichts und liefert
`false`. Der Timer zählt die gesendeten Bilder und die längste Dauer eines Takts
für die Sekundenzeile ([[arch_firmware#Log-Zeilen]]).

## Speicher

Alles ist statisch, die Bibliothek benutzt keinen Heap. Die großen Objekte
(Szene, Tier, Zeichenfläche des Tiers) liegen im globalen
`State` von `visu.cpp`, nie auf dem Stack. Einziger Heap-Verbraucher der
Anzeige sind die beiden DMA-Streifenpuffer der Display-HAL
([[arch_display#DMA-Puffer]]). Die Heap-Werte der Sekundenzeile machen sichtbar,
ob der freie Heap über den Betrieb konstant bleibt.

## Plattform-Neutralität und Bauziele

`src/visu` und `libs/LUXEL` enthalten weder Arduino- noch IDF-Header, keinen Heap
und keine Ausnahmen. Die Bauziele:

| Ziel | Inhalt |
|---|---|
| `//libs/LUXEL` | `cc_library` mit allen `*.cpp` und Headern der Bibliothek, `-std=gnu++17`; baut für den ESP32 und als Abhängigkeit eines `host_cc_binary` für den PC ([[arch_build_libs#LUXEL]]) |
| `//src/visu` | `cc_library` mit `CORE_COPTS`, hängt an `//libs/LUXEL` und `//src/hal:panel` |
| `//src/hal:panel` | nur Header (`panel.h`), plattformneutral |

Weil die Display-HAL die Ausgabe von LUXEL direkt implementiert, kennt `visu` die
HAL nicht: `app` übergibt `g_display` an `visu::init`.

## LUXEL aktualisieren

LUXEL wird direkt im Repo gepflegt: Der Grafik-Entwickler ändert die Dateien
selbst, auch die von Hand gepflegte `libs/LUXEL/BUILD.bazel`
([[decisions]]). Ein Versionsstand liegt in `libs/LUXEL/VERSION.txt`.

Nach einer Änderung an LUXEL muss `.\bz.ps1 build //...` grün bleiben;
Anpassungen der Anbindung gehören nach `src/visu/visu.cpp`.
