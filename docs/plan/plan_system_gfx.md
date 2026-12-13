---
type: plan
topic: system
status: aktiv
---

# Plan: Basis-Renderer (erstes Bild am Display)

Teil von [[plan_system]]: der erste, sichtbare Ausschnitt aus F0, F13, F7 und
F8. Ziel ist eine Grafik-Engine, der die Anzeige nur sagt, **was** zu sehen
ist, als geordnete Liste von Zeichenbefehlen. Sprites gibt es noch nicht; an
ihrer Stelle zeichnet die Engine Platzhalter-Kästen mit dem Namen des Sprites.
Die Entscheidungen dazu stehen im [[decisions|Entscheidungs-Log]] (Fragerunden O und P).

**Status:** geplant, Umsetzung erst nach Go des Nutzers. Am erledigten Task
steht ein Abschluss-Beleg (Datum, Commit oder Verweis).

## Ziel

1. **Zeichen-Schnittstelle mit Szenen:** Die Anzeige-Schicht (`src/ui`,
   später die Screens aus [[plan_core]] CO8 bis CO15) definiert eine Szene
   einmal: Bild leeren, dann in Reihenfolge Sprites, Animationen, Kästen,
   Texte und Balken. Jedes Element ist ein Funktionsaufruf an einer
   Grafik-Klasse mit einem kleinen Datenobjekt (DTO); intern steht jedes
   Element mit einem Operationscode in einer Tabelle. Der Spielkern zeichnet
   nie selbst, er liefert nur den Zustand ([[plan_core#Ziel]], Punkt 4); aus
   dem Zustand (z. B. Zimmer, Katze schläft, ein Häufchen) wird die Szene.
2. **Reihenfolge entscheidet:** Jeder Pixel gehört dem letzten Befehl, der
   ihn zeichnet. Kein Durchscheinen, keine Mischfarben.
3. **Balken mit Prozent** für die Werte (HP, Satt, Fitness, Spaß, Hygiene),
   mit Marken an Grenzen ([[plan_core]] CO9).
4. **Platzhalter statt Sprites:** Eine Sprite-Kennung (Aufzählung) steht für
   jedes Bild aus [[konzept_spiel_grafik]]; bis es echte Grafiken gibt,
   zeichnet die Engine einen Kasten mit dem Namen der Kennung, bei
   Animationen mit der aktuellen Phase.
5. **Die Engine spielt die Szene selbst ab:** Eine Szene läuft, bis eine neue
   definiert wird oder das Display ausgeht; ihre Animationen wiederholen sich
   so lange endlos. Das erledigt die Engine allein: Sie weiß aus den fps ihrer Animationen, wann sie das nächste Mal
   aufgerufen werden muss, und stellt sich dafür einen Timer der
   „MicroTimerLib 2“ ([[plan_system_entwurf#Scheduler]]), die dafür als
   Erstes entsteht. Ohne Animation und ohne neues Bild tickt sie gar nicht.
6. **Speicher wie geplant:** kein voller Bildpuffer, Streifen-Renderer mit
   Teilbereichen ([[plan_system_entwurf#Grafik-Engine]]).

## Antworten auf die Fragen im Auftrag

- **Gibt es die MicroTimerLib 2 schon?** Nein. Entschieden und entworfen ist
  sie ([[decisions]], D1; [[plan_system_entwurf#Scheduler]]; Task F13), Code
  gibt es keinen. Die Version 1.0 liegt im Nachbarprojekt unter
  `D:\projekte\arduino\projekt_UHR\lib\MicroTimerLib` (`TimeManager`,
  `Timer`, `ToggleTimer`) und dient als Vorbild, nicht als Kopie.
- **Braucht es die RTC jetzt schon?** Nein. Renderer, Scheduler und Display
  laufen auf der Echtzeit aus `esp_timer`. Die RTC braucht erst die Wanduhr
  (F3, F4: Tag und Nacht, Aus-Zeit) und damit der Spielkern am Gerät
  ([[plan_core]] CO7). Ihre Pins (I²C an GPIO21/19) überschneiden sich nicht
  mit dem Display; beim Anstecken gilt [[arch_hardware]] (VCC an 3V3, bei
  CR2032 die Ladeschaltung entfernen).

## Ist-Zustand

- **Firmware:** [src/main.cpp:11](../../src/main.cpp#L11) ist ein
  Hello-World (`setup` mit `Serial.begin` und Boot-Marker, `loop` mit
  `delay(1000)` und einer Log-Zeile). Ein Ziel `:app` in
  [src/BUILD.bazel:44](../../src/BUILD.bazel#L44), gnu++17.
- **Kein Scheduler, kein Display-Code, keine Grafik:** `src/` enthält außer
  `main.cpp` nur den plattformneutralen Kern `src/core` (Spiellogik, Zufall,
  Balancing, Konsole).
- **Display-Treiber im SDK vorhanden:** `esp_lcd` (mit ST7789) und `driver`
  (SPI-Master mit DMA) werden schon gelinkt
  ([libs/pIO-IDF/BUILD.bazel:352](../../libs/pIO-IDF/BUILD.bazel#L352)); die
  Header liegen unter `libs/pIO-IDF/include/esp_lcd/include`. In IDF 4.4
  heißt die Farbreihenfolge `color_space` (`ESP_LCD_COLOR_SPACE_BGR`), nicht
  `rgb_endian` wie in IDF 5.
- **Display-Werte** (bewährt im PV-Monitor, [[arch_hardware#Display]]):
  ST7789 240 × 280, Zeilen-Offset 20, BGR, Invertierung an, 40 MHz; MOSI 23,
  SCK 18, CS 15, DC 2, RST 4, Backlight 22 (an bei HIGH); runde Ecken mit
  rund 26 px Radius.
- **Plattformneutraler Code für PC und Gerät:** `src/core/*` baut mit
  `CORE_COPTS` ([src/core/core.bzl:8](../../src/core/core.bzl#L8)) für den
  ESP32 und über `host_cc_binary`
  ([tools/toolchain/host_binary.bzl:69](../../tools/toolchain/host_binary.bzl#L69))
  als PC-Programm; Fachtests laufen mit `bz run //tools/sim:test`, nicht im
  Build-Kommando ([[decisions]], G14).
- **Schon entschieden:** Farben als 8-bit-Index in eine Palette mit 256
  Einträgen RGB565 (A5); kein Vektor-Renderer, Formen berechnet die Engine
  (A6); eigene Treiberschicht statt TFT_eSPI; Streifen statt Bildpuffer
  ([[plan_system#Bereits entschieden]]).

## Abgrenzung

Nicht in diesem Plan (bleiben in [[plan_system]] bzw. [[plan_core]]):
echte Sprites und Asset-Pipeline (F9), skalierte Bitmaps,
Palettentausch für die Nacht, Linien und Kreise, Screenshot über die Konsole
(F8, braucht F2), Start-Fenster mit OTA (F14), Tasten (F10), UI-Zustandsautomat
(F11), RTC und Wanduhr (F3, F4), Log-Hülle aus F1. Die Platzhalter-Kästen
ersetzen die Platzhalter-Grafiken; das Format echter Grafiken wird mit ihnen
geklärt.

## Lösungsskizze

Die Entscheidungen hinter den Punkten mit offener Fragenummer stehen noch
aus; die Skizze folgt dort der Empfehlung. Bezeichner und Kommentare im Code
sind englisch ([[decisions]]). Eine Szene entsteht mit drei Aufrufen:
`clear(background)` leert das Bild, `beginScene()` öffnet die Definition,
`endScene()` schließt sie ab; dann zeichnet die Engine und spielt ab.

**Module** (nach [[plan_system_entwurf#Schichten und Module]], nur was der
Renderer braucht):

```text
src/main.cpp        setup: app::boot(); loop: sched::run(); power::idle(sched::nextWakeMs())
src/app.*           Verdrahtung: Display, Grafik, Demo, Takte anmelden (noch ohne OTA-Fenster)
src/core/sched/     MicroTimerLib 2, plattformneutral, Zeitquelle von außen
src/gfx/            Grafik-Engine, plattformneutral: DTOs, Szene, Rasterer, Font, Palette
src/ui/demo.*       Demo-Szenen, plattformneutral (laufen auch in der PC-Vorschau)
src/hal/display.*   ST7789 über esp_lcd, implementiert die Ausgabe-Schnittstelle der Engine
src/hal/power.*     wach warten bis zur nächsten Fälligkeit (vTaskDelay); Schlaf erst in F12
tools/fw/           PC-Programme: Fachtests für sched und gfx, PC-Vorschau
```

**Zeichen-Schnittstelle:**

```cpp
namespace gfx {
struct Vec2     { int16_t x, y; };
enum class Color : uint8_t { Black = 0, White, DarkGray, LightGray, Red, DarkRed, Orange, Yellow,
                             Green, DarkGreen, Blue, DarkBlue, LightBlue, Purple, Brown, Pink,
                             None = 0xFF };   // 16..254 reserved for assets
struct Box2d    { Vec2 pos, size; Color border, fill;           // pos = top left; fill None = border only
                  static Box2d fromCorners(Vec2 topLeft, Vec2 botRight, Color border, Color fill); };
struct Text2d   { Vec2 pos; uint8_t size; const char* text; Color color, bg; };
struct Bar2d    { Box2d box; uint8_t percent; Color full, empty; uint8_t marks[2]; bool showValue; };
struct Sprite2d { Vec2 pos; SpriteId sprite; };                 // size from the sprite table
struct Anim2d   { Vec2 pos; SpriteId sprite; };                 // size, phases, fps from the sprite table

class Engine {
  void clear(Color background);   // empty screen
  void beginScene();              // start defining a new scene
  void sprite(const Sprite2d&);  void anim(const Anim2d&);
  void box(const Box2d&);  void text(const Text2d&);  void bar(const Bar2d&);
  void endScene();                // scene complete: full redraw, then the engine plays it
  void tick(uint64_t nowUs);      // own timer: redraw animations whose phase changed, set next due time
  uint64_t nextDueUs() const;     // next phase change, or "never" without animations
};
}
```

Beispiel (Zimmer, Katze schläft, ein Häufchen):

```cpp
engine.clear(Color::Black);
engine.beginScene();
engine.sprite({{0, 80},    SpriteId::ROOM_LAMP_ON});
engine.anim  ({{100, 100}, SpriteId::CAT_BABY_SLEEPING});
engine.anim  ({{0, 100},   SpriteId::ROOM_POO});
engine.endScene();
```

- **Szene:** Der Game Core (über die Anzeige-Schicht) definiert eine Szene
  einmal; die Engine speichert ihre Elemente als Liste in Reihenfolge. Am
  Ende der Definition zeichnet sie die ganze Szene einmal neu (Vollbild,
  rund 27 ms) und spielt danach nur noch die Animationen ab, endlos, bis
  eine neue Szene kommt oder das Display ausgeht. Eine neue Szene wird nicht
  mit der alten verglichen, sondern immer komplett gezeichnet; ändert sich
  ein Wert (z. B. ein Balken), definiert die Anzeige die Szene neu.
- **Farben:** `Color` ist ein Index in die Palette (256 Einträge RGB565,
  A5). Die Plätze 0 bis 15 sind die benannte Grundpalette, 16 bis 254 bleiben
  für die Grafiken frei, `None` (255) heißt „nicht zeichnen“. Die RGB-Werte
  der Grundpalette legt GFX3 fest; das Testbild aus GFX6 zeigt sie alle.
- **Balken:** füllt sich nach `percent`, trägt bis zu zwei Marken (z. B.
  bei 20 und 50, [[plan_core]] CO9) und blendet mit `showValue` die Zahl
  („73%“) selbst ein; im fertigen Spiel bleibt der Schalter aus, wenn das
  Kind nur Balken sehen soll.
- **Rendern in Streifen:** je zu zeichnendem Rechteck (ganzes Bild bzw.
  Rechteck einer Animation) Streifen von bis zu 20
  Zeilen: Hintergrund füllen, alle Befehle der Liste, die den Streifen
  schneiden, in Reihenfolge und geclippt als Palettenindex zeichnen, über die
  Palette in RGB565 (Byte-Reihenfolge fürs SPI getauscht) umsetzen und an
  die Ausgabe-Schnittstelle (`PixelSink`: Fenster setzen, Pixel senden,
  warten bis ein Puffer frei ist) geben. Am Gerät ist das `hal/display` mit
  zwei DMA-Puffern, auf dem PC ein Bild im Speicher, das die PC-Vorschau als BMP-Datei
  schreibt (SIL vor HIL).
- **Sprite-Kennungen:** englisch und mit Altersstufe, nach dem Schema
  `<ART>_<STUFE>_<ANIMATION>` (`CAT_BABY_IDLE`, `DOG_ADULT_SLEEPING`,
  `OWL_SENIOR_SICK`); Arten `CAT`, `DOG`, `OWL`, Stufen `BABY`, `CHILD`,
  `TEEN`, `ADULT`, `SENIOR`. Die Kennungen in [[konzept_spiel_grafik]] sind
  genau diese Code-Namen, eine Namenswelt für Liste, Grafiken und Code.
- **Animation:** Alle Animationen einer Szene beginnen mit dem Ende der
  Definition bei der ersten Phase
  (`phase = (now − start) * fps / 1000 mod Phasenzahl`, fps aus der
  Sprite-Tabelle). Wechselt die Phase einer Animation, zeichnet die Engine
  nur ihr Rechteck neu, mit allen Elementen der Szene, die es schneiden, in
  ihrer Reihenfolge; so bleibt „wer später kommt, liegt oben“ auch beim
  Teilbild richtig.
- **Platzhalter:** Die Sprite-Tabelle (eine Quelle, X-Makro) nennt je
  Kennung Name, Größe, Phasenzahl und fps. Gezeichnet wird ein Kasten mit Rahmen und dem
  Namen in kleiner Schrift; bei Animationen zählt darin eine große Zahl die
  Phase hoch (1, 2, 3, … bis zur Phasenzahl, dann wieder 1), bei 5 fps also
  fünfmal je Sekunde. Der Rahmen dient nur dem Ansehen des Layouts; echte
  Sprites (F9) haben keinen.
- **Font:** Pixel-Font 5 × 7 (Zelle 6 × 8), `size` ist ein ganzzahliger
  Vergrößerungsfaktor; ASCII plus ä, ö, ü, Ä, Ö, Ü, ß aus UTF-8. Quelle ist
  die 5×7-Schrift der X11-„misc-fixed“-Fonts (gemeinfrei), einmal in eine
  C-Tabelle umgesetzt, Herkunft in einer `VERSION.md` neben der Tabelle; ein
  eigener Font im Spielstil kann sie später ersetzen, ohne die Engine zu
  ändern.
- **Takt:** Die Engine hält genau einen einmaligen Echtzeit-Timer im
  Scheduler, der `Gfx::tick` ruft. `end()` stellt ihn auf „sofort“; nach
  jedem Tick stellt die Engine ihn auf den nächsten Phasenwechsel aller
  Animationen (`nextDueUs`) oder löscht ihn, wenn nichts animiert. Es gibt
  keinen festen Bildtakt; bei 1 bis 5 fps je Animation tickt sie nur so oft
  wie nötig. In `main` steht deshalb kein eigener Grafik-Aufruf: Der
  Scheduler kennt die eine nächste Weckzeit für alles, auch für den
  späteren Ruhezustand.
- **Speicher:** eine Szene mit bis zu 128 Elementen und einem
  Text-Speicher von 1 KB (Texte werden kopiert, damit die Anzeige ihre
  Puffer nicht halten muss), Streifenpuffer 240 × 20 Index (4,8 KB) plus 2 × 240 × 20
  RGB565 im DMA-fähigen RAM (19,2 KB), Palette 512 B. Zusammen rund 28 KB.

**Scheduler:** `src/core/sched` nach dem Entwurf: fester Pool mit 32
Plätzen, Handles aus Platz und Generation, Zeit in µs (64 bit) von außen,
einmalig/zyklisch/Wechsel-Timer, Startversatz, Priorität, feste Taktung mit
Zusammenfassen verpasster Läufe, Ändern und Löschen im eigenen Rückruf,
Gruppen mit `cancelGroup`, `nextWakeMs()`, Diagnose (Name, Restzeit, Zähler,
längste Laufzeit, Höchststand des Pools). Die Zeitbasis ist Teil der API;
gebaut wird jetzt nur die Echtzeit, Spielzeit und Uhrzeit folgen mit F4.

**Verworfen:**

- **Objekt-Pool mit Handles (retained) wie im Entwurf:** Die Anzeige müsste
  sich Handles merken und Objekte einzeln ändern; eine Szene je Zustand ist
  für Screens einfacher (O1).
- **Neue Szene mit der alten vergleichen und nur Geändertes zeichnen:**
  spart bei seltenen Szenenwechseln wenig und macht die Engine komplizierter
  (O1).
- **Direkt aufs Display zeichnen:** flackert bei überlappenden Befehlen
  ([[plan_system_entwurf#Verworfen]]).
- **Bei jedem Phasenwechsel das ganze Bild senden:** rund 27 ms je Vollbild
  ginge, aber Animationen im Zimmer würden dann ständig das ganze Bild
  schicken.

## Annahmen

Folgenarme Details, die der Plan selbst festlegt; Widerspruch genügt.

Vom Nutzer bestätigt: Rahmen 1 Pixel, `Color::None`, Clipping und die
exklusive rechte untere Ecke in `fromCorners`.

- Koordinaten in Pixeln ab links oben. Ein Kasten ist Position (links oben)
  plus Größe; `Box2d::fromCorners` nimmt zwei Ecken, `botRight` ist dabei
  **exklusiv** (`fromCorners({10,0},{50,10})` ist 40 × 10 Pixel). Alles wird an den
  Bildrand geclippt; die Engine kennt den sicheren Bereich (Ecken) nur als
  Konstante.
- Rahmen sind 1 Pixel breit. `Color::None` heißt „nicht zeichnen“ (Rahmen,
  Füllung oder Texthintergrund); das ist kein Durchscheinen, ein Pixel wird
  gezeichnet oder nicht.
- `fps` steht je Sprite in der Tabelle, eine ganze Zahl ab 1 (erwartet: 1
  bis 5, wird im Projekt nachjustiert).
- Text ohne Zeilenumbruch, zu lange Texte werden abgeschnitten; ein voller
  Text-Speicher oder eine volle Liste kürzt das Bild und zählt einen Fehler.
- Balken horizontal, Füllung von links, gerundet auf ganze Pixel, `percent`
  auf 0 bis 100 begrenzt.
- Wechseln mehrere Animationen im selben Tick die Phase, werden
  überlappende Rechtecke zusammengefasst; mehr als 8 führen zu einem
  Vollbild.
- `sched` und `gfx` loggen nicht selbst (die Log-Hülle für plattformneutralen
  Code kommt mit F1); sie liefern Zähler und Fehlercodes, `app` loggt über
  NexLogMonitor (Speicherbericht, Bildzeiten, Fehler).
- `app::boot` macht vorerst gleich die ganze Init; das Start-Fenster mit OTA
  kommt mit F14.
- Backlight nur an/aus über GPIO22; Dimmen über LEDC kommt mit F12.
- Gruppen-Präfixe der übrigen Kennungen nach den Abschnitten der
  Grafik-Liste: `EGG_<ART>_…`, `ANGEL_<ART>_…`, `ROOM_…`, `ICON_…`,
  `MENU_<MENÜ>_…`, `SCREEN_…`. Größe, Phasen und fps der Platzhalter: Tiere
  32 × 32, Symbole 16 × 16, Phasenzahl nach der Angabe [A n] der Liste
  (untere Grenze), 2 fps, bis echte Grafiken andere Werte bringen.
- Aus F0 kommt nur, was der Renderer braucht (die genannten Module und der
  Speicherbericht), nicht das ganze Ordner-Gerüst.

## Tasks

Alle Tasks setzt der Subagent `implementer` um, danach zieht `doc-sync` die
Doku nach, `git-cmdr` committet. Abnahme heißt immer auch: `.\bz.ps1 build //...`
ist grün. Flashen startet der Nutzer; Agenten prüfen nur im Dry-Run und
lesen die Logs über den debugMonitor.

| ID | Task | Hängt ab von | Status | Beleg |
|---|---|---|---|---|
| GFX1 | Gerüst: `app`, `hal/power`, Speicherbericht, Pins | — | offen | |
| GFX2 | Scheduler „MicroTimerLib 2“ (Echtzeit) mit Fachtests | GFX1 | offen | |
| GFX3 | Grafik-Kern: DTOs, Szene, Rasterer, Font, Platzhalter | GFX1 | offen | |
| GFX4 | Szene abspielen: Animationsphasen, Teilbilder, eigener Takt | GFX2, GFX3 | offen | |
| GFX5 | PC-Vorschau als Bilddatei | GFX3 | offen | |
| GFX6 | Display-HAL: ST7789 über esp_lcd, DMA, Testbild | GFX1, GFX3 | offen | |
| GFX7 | Demo-Szenen am Gerät und in der Vorschau | GFX4, GFX5, GFX6 | offen | |

GFX2 und GFX3 sind unabhängig voneinander; GFX5 und GFX6 ebenso.

### GFX1 Gerüst

- **Ziel:** `src/main.cpp` in der Form des Entwurfs (`app::boot`, dann in
  `loop` `sched::run` und `power::idle`; bis GFX2 steht, ein schlichtes
  Warten). `src/app.*` macht `Serial.begin`, `Log::setGlobalOutputDev` und
  einmal einen Speicherbericht: freier Heap, kleinster freier Heap, größter
  freier Block, freier DMA-fähiger Speicher. Pins und Display-Konstanten in
  `h/app_config.h`. Neue `cc_library`-Ziele, `:app` hängt daran.
- **Dateien:** `src/main.cpp`, `src/app.*`, `src/hal/power.*`,
  `src/BUILD.bazel` (bzw. `src/hal/BUILD.bazel`), `h/app_config.h`.
- **Abnahme:** Build grün; nach dem Flashen (Nutzer) steht der
  Speicherbericht im Log (`dbgmon lines --grep "heap"`).

### GFX2 Scheduler

- **Ziel:** `src/core/sched` wie in der Lösungsskizze; Zeitquelle als
  Funktionszeiger (Gerät: `esp_timer_get_time`, PC: eine Testuhr).
  `hal/power::idle(ms)` wartet per `vTaskDelay`, unter einem Tick gibt es nur
  `taskYIELD`. Ein Demo-Timer loggt jede Sekunde (ersetzt die Zeile des
  Hello-World).
- **Dateien:** `src/core/sched/*`, `src/hal/power.*`, `src/app.*`,
  `tools/fw/` (neues Paket mit `host_cc_binary` `:test`).
- **Abnahme:** `bz run //tools/fw:test` grün mit Fällen für: Reihenfolge und
  Priorität bei gleicher Fälligkeit, feste Taktung ohne Drift, verpasste
  Läufe zusammengefasst, Löschen und Neustarten im eigenen Rückruf, veraltetes
  Handle wirkungslos, voller Pool liefert ungültiges Handle, `cancelGroup`,
  `nextWakeMs`. Am Gerät läuft der Demo-Timer im Sekundentakt (Log).

### GFX3 Grafik-Kern

- **Ziel:** `src/gfx` plattformneutral (kein Arduino/IDF, `CORE_COPTS`, kein
  Heap zur Laufzeit): DTOs, Grundpalette, Sprite-Tabelle mit allen
  Kennungen aus [[konzept_spiel_grafik]] (alle Arten und Stufen; als
  Platzhalter kosten sie nur ihren Namen) plus den Zuständen, die der Nutzer
  genannt hat (schläft, krank, gelangweilt, hungrig, fröhlich), je mit Name,
  Größe, Phasenzahl und fps. Vorher stellt `doc-sync` die Kennungen in
  [[konzept_spiel_grafik]] auf die englischen Code-Namen um, die Tabelle
  übernimmt sie eins zu eins;
  Szene (Elementliste mit Text-Speicher); Rasterer für Sprite- und
  Animations-Platzhalter, Kasten, Text und Balken in einen Streifen mit
  Clipping; Font 5 × 7 aus X11 misc-fixed (mit `VERSION.md`); Ausgabe-Schnittstelle `PixelSink`. Das Ende der
  Definition zeichnet die ganze Szene.
- **Dateien:** `src/gfx/*` (z. B. `types.h`, `gfx.*`, `raster.*`,
  `font5x7.*`, `sprites.def`, `palette.*`), `src/gfx/BUILD.bazel`,
  `tools/fw/` (Tests).
- **Abnahme:** Fachtests pixelgenau gegen einen Speicher-Sink:
  Überdeckung nach Reihenfolge, Clipping an allen vier Rändern, exklusive
  Ecke, Balken bei 0, 19, 20, 50 und 100 % mit Marken, ein Zeichen mit
  Umlaut, Platzhalter mit Namen, Streifengrenze mitten durch einen Kasten.

### GFX4 Teilbereiche und Takt

- **Ziel:** Phasen ab dem Ende der Definition, fps aus der Sprite-Tabelle;
  `tick(nowUs)` zeichnet nur die Rechtecke der Animationen, deren Phase
  gewechselt hat (mit allen Elementen, die sie schneiden), fasst
  überlappende zusammen, ab 8 Vollbild; `nextDueUs()`; die Engine stellt
  ihren einen Scheduler-Timer selbst (zum nächsten Phasenwechsel, ohne
  Animation keiner); Zähler (Ticks, gerenderte Fläche, Rechtecke, Zeit je
  Tick).
- **Dateien:** `src/gfx/*`, `tools/fw/` (Tests).
- **Abnahme:** Fachtests: Phasenwechsel → nur das Animationsrechteck;
  ein Element, das über der Animation liegt, bleibt im Teilbild oben; eine
  neue Szene beginnt alle Animationen bei 1; `nextDueUs` bei zwei
  Animationen mit 2 und 5 fps ist der frühere Wechsel, ohne Animation
  „nie“; Teilbild gleich dem Ausschnitt des Vollbilds zum selben Zeitpunkt
  (Vergleich im Speicher-Sink).

### GFX5 PC-Vorschau

- **Ziel:** `bz run //tools/fw:gfx_preview '--' <szene> <datei.bmp>` rendert
  eine Demo-Szene aus `src/ui/demo` über einen Speicher-Sink in eine
  BMP-Datei (24 bit, Standardbibliothek), wahlweise mit vergrößerten Pixeln
  und eingezeichneten runden Ecken; `--time <ms>` wählt den Zeitpunkt für
  Animationsphasen.
- **Dateien:** `tools/fw/gfx_preview.cpp`, `tools/fw/BUILD.bazel`.
- **Abnahme:** Die Vorschau jeder Demo-Szene öffnet sich als Bild; der
  Nutzer vergleicht sie mit dem Display (GFX7).

### GFX6 Display-HAL

- **Ziel:** `src/hal/display` nach [[plan_system#F7 Display-HAL]]: SPI-Bus
  VSPI mit DMA, `esp_lcd` ST7789 (Reset, Offset 0/20, Invertierung, BGR über
  `color_space`), 40 MHz, Backlight an; `PixelSink` mit zwei DMA-Puffern
  (`heap_caps_malloc` mit `MALLOC_CAP_DMA`), Fertig-Meldung aus
  `on_color_trans_done`. Ein Testbild (Farbbalken der Grundpalette, Rahmen
  am sicheren Bereich) direkt über die HAL.
- **Dateien:** `src/hal/display.*`, `src/hal/BUILD.bazel`, `src/app.*`,
  `h/app_config.h`.
- **Abnahme:** Build grün, `bz run //src:flash '--' --dry-run` zeigt die
  Schritte; der Nutzer flasht, das Testbild erscheint ohne vertauschte
  Farben und ohne Versatz.

### GFX7 Demo-Szenen

- **Ziel:** `src/ui/demo.*` (plattformneutral) mit festen Demo-Szenen im
  Wechsel: Testbild (16 Grundfarben, sichere Ecken), Status-Ansicht mit fünf
  Balken, deren Werte langsam auf und ab laufen, ein Zimmer aus Platzhaltern
  (Lampe, Fenster, schlafendes Tier, Häufchen) und eine Galerie der
  Sprite-Kennungen; kein Spielkern;
  `app` startet die Engine (sie stellt ihren Timer selbst) und meldet einen
  Demo-Timer an, der die Szene neu aufbaut, wenn sich Werte ändern, bzw. alle
  paar Sekunden wechselt; das Log meldet je Sekunde die Zahl der Ticks, die
  längste Zeit je Tick und die gerenderte Fläche.
- **Dateien:** `src/ui/demo.*`, `src/ui/BUILD.bazel`, `src/app.*`.
- **Abnahme:** Am Display (Nutzer) laufen die Szenen ohne Flackern, die
  Balken bewegen sich, die Platzhalter-Animationen wechseln ihre Phase; die
  PC-Vorschau zeigt dieselben Bilder; die Bildzeiten stehen im Log.

## Tests und Risiken

- **Neue Fachtests:** `bz run //tools/fw:test` für `sched` und `gfx`
  (außerhalb des Build-Kommandos wie bei `tools/sim`); `.\bz.ps1 build //...`
  baut sie mit. Bestehende Ziele ändern sich nur in `src/main.cpp` und
  `src/BUILD.bazel`; `tools/sim:test` bleibt unberührt.
- **verify-image:** Nur `firmware.bin` ändert sich (ist schon heute nur für
  den Referenz-Sketch golden); die Partitionstabelle bleibt.
- **esp_lcd in IDF 4.4:** API-Namen weichen von IDF 5 ab (`color_space`,
  Bus-Handle als Cast der SPI-Host-Nummer); maßgeblich sind die Header unter
  `libs/pIO-IDF/include/esp_lcd`.
- **Byte-Reihenfolge RGB565:** SPI sendet das höhere Byte zuerst; falsch
  getauscht ergibt falsche Farben, nicht Rot/Blau vertauscht. Das Testbild
  aus GFX6 trennt beide Fehler.
- **DMA-Puffer:** müssen im internen, DMA-fähigen RAM liegen; ein Puffer
  darf erst nach der Fertig-Meldung wieder beschrieben werden, sonst
  zerreißen Streifen.
- **Strapping-Pin GPIO2 (DC):** Startet das Flashen nicht, ist er der erste
  Verdächtige ([[arch_hardware]]).
- **Häufige Szenenwechsel:** Jede neue Szene ist ein Vollbild (rund 27 ms).
  Ändert sich ein Wert oft (z. B. ein Balken im Sekundentakt), kostet das
  jedes Mal ein Vollbild; die Zähler aus GFX4 zeigen es. Reicht das nicht,
  ist ein späteres Aktualisieren einzelner Elemente der Ausweg.
- **Watchdog:** Ein Vollbild braucht rund 27 ms; der Tick der Engine läuft
  in der kooperativen Schleife, die durch `power::idle` regelmäßig abgibt.
- **Viele Animationen mit krummen fps:** Jede eigene fps bringt eigene
  Wechselzeiten, die Engine tickt dann öfter mit kleinen Teilbereichen. Bei
  1 bis 5 fps unkritisch; die Zähler aus GFX4 zeigen es.

## Doku-Impact

Für das spätere Nachziehen durch `doc-sync`:

- **arch:** neue Note für die Firmware-Module (`arch_firmware` bzw. eine
  eigene für Grafik und Scheduler, Topic `system`): Hauptschleife,
  Scheduler, Grafik-Engine, Display-HAL; [[arch_hardware#Display]]: Satz
  „bindet das Display noch nicht ein“ ersetzen; [[arch]]-Hub verlinkt.
- **spec:** `spec_gfx`: Zeichen-Schnittstelle (DTOs, Befehle, Reihenfolge,
  Koordinaten, `Color::None`, Grundpalette, Sprite-Kennungen, Grenzen der
  Liste).
- **howto:** PC-Vorschau und Fachtests (`bz run //tools/fw:…`), Demo am
  Gerät ansehen.
- **plan:** [[plan_system]]: F13 teilweise und F7 erledigt, F8 und F0 zum
  Teil, Verweis auf diesen Plan; [[plan_system_entwurf#Grafik-Engine]] auf
  Szenen umstellen (O1). [[konzept_spiel_grafik]]: alle Kennungen auf
  die englischen Code-Namen mit Altersstufe (O4, vor GFX3).
- **decisions:** Antworten aus den Runden O und P sind eingetragen.
- **CLAUDE.md:** `bz run //tools/fw:test` neben `//tools/sim:test` als
  optionaler Testlauf.

## Offene Entscheidungen

Keine; alle Fragen der Runden O und P sind beantwortet. Neue Fragen kommen
nach [[open-questions]].
