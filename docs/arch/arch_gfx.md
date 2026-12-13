---
type: arch
topic: system
status: aktuell
---

# Architektur: Grafik-Engine

Wie die Grafik-Engine gebaut ist: Module, Rendern in Streifen, Abspielen mit
Teilbildern und eigenem Timer, Plattform-Neutralität, Schrift, Demo-Szenen,
PC-Vorschau und Fachtests. Ist-Stand, datumsfrei. Der Vertrag (Aufrufe, DTOs,
Palette, Grenzen, Abspielen, Zähler) steht in [[spec_gfx]], die Bedienung in
[[howto_gfx_preview]], das Warum in [[decisions]], die weitere Planung in
[[plan_system_gfx]].

## Überblick

Die Engine (`gfx::Engine`, `src/gfx`) nimmt eine Szene als geordnete Liste von
Zeichenbefehlen entgegen, zeichnet sie in waagerechten Streifen in eine Ausgabe
(`PixelSink`) und spielt danach die Animationen der Szene selbst ab. Sie kennt
weder Spielzustand noch Hardware: Die Anzeige sagt, was zu sehen ist, die
Ausgabe bringt die Pixel an ihr Ziel. Am Gerät ist die Ausgabe die Display-HAL
([[arch_display]]), die Firmware verdrahtet Engine, Scheduler und Demo in
`src/app.cpp` ([[arch_firmware]]); im PC-Programm ist es eine Ausgabe im Speicher.

```text
src/ui/demo      Demo-Szenen (clear, beginScene, sprite/anim/box/text/bar, endScene)
      |
src/gfx          Engine -> Scene (Elementliste + Text-Speicher)
                 Engine -> Rasterer (Index-Streifen) -> Palette -> PixelSink
                 Engine <-> Scheduler (ein Timer "gfx" für die nächste Phase)
      |
PixelSink        Gerät: display::Display (Display-HAL, DMA)
                 PC: tools/fw/mem_sink.h (Bild im Speicher)
```

## Module

| Pfad | Inhalt |
|---|---|
| `src/gfx/gfx.h`, `gfx.cpp` | `Engine`: `clear`, `beginScene`, Zeichenbefehle, `endScene`, `renderFull`, `tick`, `nextDueUs`, `attach`, Zähler (`Stats`), Fehlerzähler; hält Szene, Hintergrund, Startzeit, die gezeigten Phasen, den Timer und den Index-Streifen |
| `src/gfx/types.h` | DTOs (`Vec2`, `Color`, `Box2d`, `Text2d`, `Bar2d`, `Sprite2d`, `Anim2d`) |
| `src/gfx/scene.h`, `scene.cpp` | `Scene`: Elementliste fester Größe mit Operationscode je Element (`Op`) und Text-Speicher; zählt Überläufe |
| `src/gfx/raster.h`, `raster.cpp` | `renderStrip`: zeichnet die Szene in einen Streifen aus Palettenindizes (Clipping, Box, Text, Balken, Platzhalter); `animPhase` und `animNextChangeUs` (die Phasen-Formeln), `wrapLabel` (Namenszeilen der Platzhalter), `kNever` |
| `src/gfx/font.h`, `font.cpp`, `font5x7.cpp` | Schrift 5 × 7, UTF-8-Dekoder, Glyphsuche; `font5x7.cpp` ist erzeugt |
| `src/gfx/palette.h`, `palette.cpp` | Palette mit 256 Einträgen, als RGB565 mit vertauschten Bytes (zur Übersetzungszeit berechnet) |
| `src/gfx/sprites.def`, `sprites.h`, `sprites.cpp` | Sprite-Tabelle als X-Makro-Liste, daraus `SpriteId` und `SpriteInfo` |
| `src/gfx/sink.h` | Schnittstelle `PixelSink` |
| `src/gfx/screen.h` | Konstanten: Bildgröße, Streifenhöhe, Grenzen der Szene |
| `src/gfx/VERSION.md` | Herkunft der Schrift und Regenerierung |
| `src/ui/demo.h`, `demo.cpp` | Demo-Szenen (`ui::buildScene`, Schritte, Status-Werte, Galerie-Seiten) |
| `tools/fw/` | PC-Programme: Fachtests (`:test`), Vorschau (`:gfx_preview`), Speicher-Ausgabe `mem_sink.h`, Schrift-Konverter `bdf_to_c.py` |

Bauziele: `//src/gfx` (`cc_library`, `CORE_COPTS`, hängt an `//src/core/sched`,
weil die Engine den Scheduler als Zeiger kennt) und `//src/ui:demo`; die PC-
Programme in `tools/fw/BUILD.bazel` sind `host_cc_binary`-Ziele
([[arch_build_host#PC-Programme im selben Build]]), die Speicher-Ausgabe
`:memsink` eine `cc_library` nur für den PC (`HOST_ONLY`).

## Szene

`Engine::clear` speichert den Hintergrund und leert die Szene; `beginScene`
öffnet die Definition. Jeder Zeichenaufruf hängt ein `Element` (Operationscode
plus DTO) an die `Scene`; Texte werden in den Text-Speicher der Szene kopiert,
der Aufrufer hält nichts. Elementliste (128) und Text-Speicher (1 KB) haben
feste Größe; was nicht passt, entfällt bzw. wird gekürzt und erhöht den
Fehlerzähler der Szene (`sceneErrors`), der beim Verwerfen der Szene in den
Gesamtzähler (`totalErrors`) übergeht. Zeichenaufrufe außerhalb einer Definition
zählen ebenfalls einen Fehler. Genaue Regeln: [[spec_gfx#Szene und Aufrufe]],
[[spec_gfx#Grenzen]].

`endScene` merkt die Startzeit aus der Zeitquelle, setzt die gemerkten Phasen
aller Animationen zurück und zeichnet das ganze Bild; jedes `endScene` ist ein
Vollbild, die Engine vergleicht Szenen nicht. Alle Animationen starten damit bei
Phase 1. Eine Szene, die nur einen Wert ändern soll (ein Balken), wird deshalb
vollständig neu definiert, und ihre Animationen beginnen dabei von vorn; das
Aktualisieren einzelner Elemente ohne Neustart gibt es nicht.

## Rendern in Streifen

Das ganze Bild (280 × 240, Querformat) liegt nie als Bildpuffer im RAM. `renderRect`
(intern; `renderFull` ruft es mit dem ganzen Bild, `tick` mit dem Rechteck einer
Animation) zerlegt das Rechteck in
Streifen von bis zu 20 Zeilen (5600 Pixel bei voller Breite, 12 Streifen je
Vollbild) und macht je Streifen:

1. `renderStrip` füllt den Index-Streifen (8 Bit je Pixel, im `Engine`-Objekt)
   mit dem Hintergrund und zeichnet alle Elemente der Szene, die den Streifen
   schneiden, in Reihenfolge und auf den Streifen geclippt. Elemente, deren
   Umriss den Streifen nicht berührt, werden übersprungen.
2. Die Engine holt sich mit `acquireBuffer()` einen Ausgabepuffer der Ausgabe
   und setzt jeden Index über die Palette in RGB565 mit vertauschten Bytes um.
3. `setWindow` und `push` übergeben den Streifen.

Der Rasterer arbeitet mit einer Zeichenfläche (`Canvas`) aus Streifen und
Clip-Rechteck. Ein Rechteck füllt zeilenweise mit `memset`; Text zeichnet je
Glyph zusammenhängende Pixelläufe als Rechtecke, was auch die Vergrößerung
(`size`) abdeckt. Platzhalter und Balken verengen das Clip-Rechteck auf ihren
Kasten, damit ihr Inhalt nicht überläuft.

Die Zeit zur Phasenberechnung (`animPhase`) kommt als vergangene Zeit seit
`endScene` in `renderStrip`. Jedes `endScene` und jedes `renderFull` zeichnet das
ganze Bild, `tick` nur die Rechtecke geänderter Animationen
([[#Abspielen und Teilbilder]]).

## Abspielen und Teilbilder

Der Rasterer wählt die Phase einer Animation aus der vergangenen Zeit; damit
daraus ein laufendes Bild wird, ruft jemand `tick` zur rechten Zeit. Die Engine
sagt selbst, wann das ist, und stellt dafür einen Timer des Scheduler
([[spec_sched]]). Der Vertrag steht in [[spec_gfx#Abspielen]]; der Aufbau:

- **Gemerkte Phasen:** `shown_[i]` hält je Szenenelement die Phase, die auf dem
  Bild steht (nur Animationen). `endScene` setzt alle auf Phase 1 zurück, `tick`
  schreibt die neue Phase fort, auch wenn deren Rechteck ganz außerhalb des Bildes
  liegt oder die Rechteckliste überläuft.
- **Ein Tick:** Er berechnet für jede Animation mit mehr als einer Phase die Phase
  zur Zeit `nowUs` (`animPhase`) und sammelt die geclippten Rechtecke der
  geänderten ein. `addMerged` vereinigt beim Einfügen alles, was sich überlappt
  oder berührt, zum umschließenden Rechteck und wiederholt das, bis das gewachsene
  Rechteck nichts mehr berührt. Die Liste fasst `kMaxRects + 1` Rechtecke; wächst sie
  darüber hinaus, wird das Sammeln abgebrochen und der Tick zeichnet das ganze Bild.
  Danach zeichnet `renderRect` jedes Rechteck in Streifen mit allen Elementen,
  die es schneiden; weil der Rasterer die Szene in Reihenfolge durchläuft, liegen
  Elemente über der Animation auch im Teilbild oben. Die Zähler (`Stats`) laufen
  nebenher, die Dauer misst die Engine mit der Zeitquelle.
- **Nächste Fälligkeit:** `nextDueUs` bildet über alle Animationen mit Rechteck im
  Bild das Minimum von `animNextChangeUs`, bezogen auf den Zeitpunkt des
  letzten `endScene`/`tick`; die Zeiten liegen auf dem festen Raster ab dem
  Szenenstart und driften nicht ([[spec_gfx#Abspielen]]).
- **Timer:** Mit `attach` hält die Engine genau einen einmaligen Timer „gfx“
  (`wakes`) im Scheduler. `rearm` berechnet aus `nextDueUs()` die Verzögerung
  (Millisekunden, aufgerundet, mindestens 1), startet den lebenden Timer neu
  (`restart`, auch im eigenen Rückruf) oder legt ihn an und löscht ihn, wenn
  nichts fällig ist. `rearm` läuft nach `attach`, `clear`, `beginScene`,
  `endScene` und jedem `tick`; der Rückruf `onTimer` ruft `tick` mit der Zeit der
  Zeitquelle. Das Warten übernimmt die Hauptschleife der Firmware
  ([[arch_firmware#Hauptschleife]]); die Engine kennt nur den Scheduler-Zeiger.
- **Ohne Scheduler** (Tests, Vorschau) ruft der Aufrufer `tick` selbst, wenn
  `nextDueUs()` erreicht ist.

## Plattform-Neutralität

`src/gfx` und `src/ui` enthalten weder Arduino- noch IDF-Header, keinen Heap
zur Laufzeit und keine Ausnahmen; Zeitquelle (Funktionszeiger), Ausgabe
(`PixelSink`) und Scheduler werden von außen übergeben. Derselbe Code baut
deshalb mit dem Xtensa-gcc für den ESP32 (Standard-Plattform von
`.\bz.ps1 build //...`; die Firmware bindet ihn ein, [[arch_firmware]]) und über
`host_cc_binary` mit dem MSYS2-GCC für den PC. Gemeinsame Flags aus `CORE_COPTS`
(`src/core/core.bzl`), wie bei `src/core`
([[arch_build_host#PC-Programme im selben Build]]).
Logging gibt es in `src/gfx` nicht; die Engine liefert Fehlerzähler und `Stats`,
die `app` loggt.

## Schrift

Die Glyphtabelle `src/gfx/font5x7.cpp` ist erzeugt, nicht von Hand
geschrieben: `tools/fw/bdf_to_c.py` (Python, nur Standardbibliothek) liest
die gemeinfreie X11-Schrift `5x7.bdf` aus misc-fixed und schreibt je Glyph
7 Zeilen-Bytes (oberste Zeile zuerst, Bit 7 = linke Spalte). Enthalten sind
ASCII 32 bis 126 und Ä, Ö, Ü, ä, ö, ü, ß (kleine Zusatztabelle, nach Codepunkt
sortiert, binär durchsucht). Quelle, Prüfsumme, Lizenz und der Aufruf zum
Neuerzeugen stehen in [`src/gfx/VERSION.md`](../../src/gfx/VERSION.md). Der
UTF-8-Dekoder (`nextCodepoint`) liefert für Unbekanntes und ungültige Folgen
`?`. Eine eigene Schrift im Spielstil kann die Tabelle später ersetzen, ohne
die Engine zu ändern.

## Sprite-Tabelle und Platzhalter

`sprites.def` ist die einzige Quelle der Sprite-Kennungen. `sprites.h` und
`sprites.cpp` binden sie mit je eigener Definition des Makros `X` ein: einmal
als Aufzählung `SpriteId`, einmal als Tabelle `SpriteInfo`; eine
`static_assert` hält beide gleich lang. Weil es noch keine Grafiken gibt,
zeichnet der Rasterer je Kennung einen Platzhalter-Kasten
([[spec_gfx#Sprites und Platzhalter]]). Echte Grafiken kommen später in die
Tabelle und den Rasterer, die Aufrufe der Anzeige bleiben gleich.

## Demo-Szenen

`src/ui/demo.cpp` führt eine Tabelle (`kScenes`) aus Name, Aufbau-Funktion und
Schritt-Intervall; die Szenen sind `testpattern`, `status`, `room` und `gallery`
([[spec_gfx#Demo-Szenen]]). Jede Szene ruft `clear`, `beginScene`, ihre
Zeichenbefehle und `endScene` auf dem übergebenen `Engine`. Eine Aufbau-Funktion
bekommt zusätzlich den Schritt `step`: Die Status-Szene leitet daraus die
Balkenwerte ab, die Galerie ihre Seite. Die Galerie legt die Sprites der Tabelle
in einem Regal aus (`layoutPage` rechnet dieselbe Aufteilung einmal ohne und einmal
mit Zeichnen, so liefert `galleryPageCount` die Seitenzahl). Weil die Szenen
plattformneutral sind, laufen sie unverändert am Gerät ([[arch_firmware#Demo]])
und in der PC-Vorschau; die Zeit der Schritte bestimmt der Aufrufer.

## PC-Programme (`tools/fw`)

| Ziel | Aufgabe |
|---|---|
| `//tools/fw:test` | Fachtests der Engine und der Demo-Szenen (`test_gfx.cpp`), des Abspielens (`test_gfx_tick.cpp`: Ticks, Fälligkeit, Zusammenfassen, Zähler, Scheduler-Timer) und des Scheduler (`test_sched.cpp`, [[spec_sched]]): pixelgenau gegen die Speicher-Ausgabe bzw. mit einer Testuhr, Soll-Werte von Hand aufgeschrieben; Exit 0 = alles ok |
| `//tools/fw:gfx_preview` | rendert eine Demo-Szene (wahlweise zu einem Zeitpunkt und Schritt der Demo) über die Speicher-Ausgabe in eine PNG- oder BMP-Datei |

`mem_sink.h` (`fw::MemorySink`) ist die PC-Ausgabe: Sie sammelt die Streifen in
einem Bild im Speicher, prüft Fenster und Pixelzahl jedes `push` und zählt,
wie oft jedes Pixel beschrieben wurde (ein Vollbild schreibt jedes Pixel genau
einmal). Aus den vertauschten RGB565-Werten liest sie Grundfarben (für die
Tests) oder RGB888 (für die Bilddatei) zurück. `gfx_preview` schreibt BMP
(24 Bit) oder PNG (8 Bit RGB, unkomprimierte Deflate-Blöcke) mit der
Standardbibliothek, wahlweise vergrößert. Standardmäßig färbt sie die Pixel
außerhalb der runden Ecken (`gfx::isVisible`, [[spec_gfx#Koordinaten und Clipping]])
dunkelgrau (0x202020, die Blende) ein, weil das Display sie nicht zeigt; `--no-mask`
schaltet das ab, `--corners` legt zusätzlich die Eckkreise (`kCornerRadius`) als
magentafarbene Linie darüber. Bedienung: [[howto_gfx_preview]]. Die Tests
laufen wie die des Simulators ([[arch_sim]]) nicht im Test-Kommando
`.\bz.ps1 build //...`, das sie nur baut.
