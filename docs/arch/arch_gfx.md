---
type: arch
topic: system
status: aktuell
---

# Architektur: Grafik-Engine

Wie die Grafik-Engine gebaut ist: Module, Rendern in Streifen, Plattform-
Neutralität, Schrift, Demo-Szenen, PC-Vorschau und Fachtests. Ist-Stand,
datumsfrei. Der Vertrag (Aufrufe, DTOs, Palette, Grenzen) steht in
[[spec_gfx]], die Bedienung in [[howto_gfx_preview]], das Warum in
[[decisions]], die weitere Planung in [[plan_system_gfx]].

## Überblick

Die Engine (`gfx::Engine`, `src/gfx`) nimmt eine Szene als geordnete Liste von
Zeichenbefehlen entgegen und zeichnet sie in waagerechten Streifen in eine
Ausgabe (`PixelSink`). Sie kennt weder Spielzustand noch Hardware: Die Anzeige
sagt, was zu sehen ist, die Ausgabe bringt die Pixel an ihr Ziel. Am Gerät
ist das Display noch nicht eingebunden (`src/main.cpp` benutzt die Engine
nicht, [[arch_hardware#Display]]); die Engine läuft im PC-Programm mit einer
Ausgabe im Speicher.

```text
src/ui/demo      Demo-Szenen (clear, beginScene, sprite/anim/box/text/bar, endScene)
      |
src/gfx          Engine -> Scene (Elementliste + Text-Speicher)
                 Engine -> Rasterer (Index-Streifen) -> Palette -> PixelSink
      |
PixelSink        tools/fw/mem_sink.h (PC: Bild im Speicher); am Gerät später die Display-HAL
```

## Module

| Pfad | Inhalt |
|---|---|
| `src/gfx/gfx.h`, `gfx.cpp` | `Engine`: `clear`, `beginScene`, Zeichenbefehle, `endScene`, `renderFull`, Fehlerzähler; hält Szene, Hintergrund, Startzeit und den Index-Streifen |
| `src/gfx/types.h` | DTOs (`Vec2`, `Color`, `Box2d`, `Text2d`, `Bar2d`, `Sprite2d`, `Anim2d`) |
| `src/gfx/scene.h`, `scene.cpp` | `Scene`: Elementliste fester Größe mit Operationscode je Element (`Op`) und Text-Speicher; zählt Überläufe |
| `src/gfx/raster.h`, `raster.cpp` | `renderStrip`: zeichnet die Szene in einen Streifen aus Palettenindizes (Clipping, Box, Text, Balken, Platzhalter), `animPhase` |
| `src/gfx/font.h`, `font.cpp`, `font5x7.cpp` | Schrift 5 × 7, UTF-8-Dekoder, Glyphsuche; `font5x7.cpp` ist erzeugt |
| `src/gfx/palette.h`, `palette.cpp` | Palette mit 256 Einträgen, als RGB565 mit vertauschten Bytes (zur Übersetzungszeit berechnet) |
| `src/gfx/sprites.def`, `sprites.h`, `sprites.cpp` | Sprite-Tabelle als X-Makro-Liste, daraus `SpriteId` und `SpriteInfo` |
| `src/gfx/sink.h` | Schnittstelle `PixelSink` |
| `src/gfx/screen.h` | Konstanten: Bildgröße, Streifenhöhe, Grenzen der Szene |
| `src/gfx/VERSION.md` | Herkunft der Schrift und Regenerierung |
| `src/ui/demo.h`, `demo.cpp` | Demo-Szenen (`ui::buildScene`) |
| `tools/fw/` | PC-Programme: Fachtests (`:test`), Vorschau (`:gfx_preview`), Speicher-Ausgabe `mem_sink.h`, Schrift-Konverter `bdf_to_c.py` |

Bauziele: `//src/gfx` (`cc_library`, `CORE_COPTS`) und `//src/ui:demo`; die PC-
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

`endScene` merkt die Startzeit aus der Zeitquelle und zeichnet das ganze Bild;
jedes `endScene` ist ein Vollbild, die Engine vergleicht Szenen nicht. Alle
Animationen starten damit bei Phase 1.

## Rendern in Streifen

Das ganze Bild (240 × 280) liegt nie als Bildpuffer im RAM. `renderRect`
(intern; `renderFull` ruft es mit dem ganzen Bild) zerlegt das Rechteck in
Streifen von bis zu 20 Zeilen (4800 Pixel) und macht je Streifen:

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
`endScene` in `renderStrip`; die Engine selbst läuft nicht von allein. Jedes
`endScene` und jedes `renderFull` zeichnet das ganze Bild; Teilbilder und ein
eigener Takt sind geplant ([[plan_system_gfx]]).

## Plattform-Neutralität

`src/gfx` und `src/ui` enthalten weder Arduino- noch IDF-Header, keinen Heap
zur Laufzeit und keine Ausnahmen; Zeitquelle (Funktionszeiger) und Ausgabe
(`PixelSink`) werden von außen übergeben. Derselbe Code baut deshalb mit dem
Xtensa-gcc für den ESP32 (Standard-Plattform von `.\bz.ps1 build //...`) und
über `host_cc_binary` mit dem MSYS2-GCC für den PC; die Firmware bindet ihn
nicht ein. Gemeinsame Flags aus `CORE_COPTS` (`src/core/core.bzl`),
wie bei `src/core` ([[arch_build_host#PC-Programme im selben Build]]).
Logging gibt es in `src/gfx` nicht; die Engine liefert Fehlerzähler.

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

`src/ui/demo.cpp` führt eine Tabelle aus Name und Aufbau-Funktion; die Szene
`room` ist das Testbild. Jede Szene ruft `clear`, `beginScene`, ihre
Zeichenbefehle und `endScene` auf dem übergebenen `Engine`. Weil die Szenen
plattformneutral sind, laufen sie später unverändert am Gerät und in der
PC-Vorschau.

## PC-Programme (`tools/fw`)

| Ziel | Aufgabe |
|---|---|
| `//tools/fw:test` | Fachtests der Engine und der Demo-Szenen: pixelgenau gegen die Speicher-Ausgabe, Soll-Pixel von Hand aufgeschrieben; Exit 0 = alles ok |
| `//tools/fw:gfx_preview` | rendert eine Demo-Szene über die Speicher-Ausgabe in eine PNG- oder BMP-Datei |

`mem_sink.h` (`fw::MemorySink`) ist die PC-Ausgabe: Sie sammelt die Streifen in
einem Bild im Speicher, prüft Fenster und Pixelzahl jedes `push` und zählt,
wie oft jedes Pixel beschrieben wurde (ein Vollbild schreibt jedes Pixel genau
einmal). Aus den vertauschten RGB565-Werten liest sie Grundfarben (für die
Tests) oder RGB888 (für die Bilddatei) zurück. `gfx_preview` schreibt BMP
(24 Bit) oder PNG (8 Bit RGB, unkomprimierte Deflate-Blöcke) mit der
Standardbibliothek, wahlweise vergrößert und mit den runden Ecken
(`kCornerRadius`) als Linie. Bedienung: [[howto_gfx_preview]]. Die Tests
laufen wie die des Simulators ([[arch_sim]]) nicht im Test-Kommando
`.\bz.ps1 build //...`, das sie nur baut.
