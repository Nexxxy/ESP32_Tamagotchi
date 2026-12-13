---
type: plan
topic: system
status: aktiv
---

# Plan: Basis-Renderer — Lösungsskizze und Annahmen

Teil von [[plan_system_gfx]] (dort Ziel, Ist-Zustand, Tasks, Tests und
Risiken). Diese Note trägt die Lösungsskizze und die Annahmen des Plans. Was
gebaut ist, beschreiben [[arch_gfx]] und [[spec_gfx]] (Engine), [[arch_firmware]],
[[arch_display]] und [[spec_sched]] (Gerüst, Display, Scheduler); wo Skizze und
Code abweichen, gilt der Code.

Alle Tasks GFX0 bis GFX7 sind gebaut; offen ist nur die Abnahme am Gerät
([[plan_system_gfx]]). Die Punkte „Animation“, „Takt“ und „Speicher“ unten sind der
Entwurf dazu.

Bezeichner und Kommentare im Code sind englisch ([[decisions]]). Eine Szene
entsteht mit drei Aufrufen: `clear(background)` setzt den Hintergrund und
leert die Szene, `beginScene()` öffnet die Definition, `endScene()` schließt
sie ab; dann zeichnet die Engine und spielt die Animationen ab.

## Lösungsskizze

**Module** (nach [[plan_system_entwurf#Schichten und Module]], nur was der
Renderer braucht):

```text
src/main.cpp        setup: app::boot(); loop: sched::run(); power::idle(sched::nextWakeMs())   (GFX1)
src/app.*           Verdrahtung: Display, Grafik, Demo, Takte anmelden (noch ohne OTA-Fenster)   (GFX1)
src/core/sched/     MicroTimerLib 2, plattformneutral, Zeitquelle von außen                      (GFX2)
src/gfx/            Grafik-Engine, plattformneutral: DTOs, Szene, Rasterer, Font, Palette        (GFX3, gebaut)
src/ui/demo.*       Demo-Szenen, plattformneutral (laufen auch in der PC-Vorschau)              (GFX3/GFX5, gebaut)
src/hal/display.*   ST7789 über esp_lcd, implementiert die Ausgabe-Schnittstelle der Engine     (GFX6)
src/hal/power.*     wach warten bis zur nächsten Fälligkeit (vTaskDelay); Schlaf erst in F12     (GFX1)
tools/fw/           PC-Programme: Fachtests für sched und gfx, PC-Vorschau                       (gfx gebaut)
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
  void clear(Color background);   // set background, empty the scene (sends nothing)
  void beginScene();              // start defining a new scene
  void sprite(const Sprite2d&);  void anim(const Anim2d&);
  void box(const Box2d&);  void text(const Text2d&);  void bar(const Bar2d&);
  void endScene();                // scene complete: full redraw
  void renderFull(uint64_t nowUs);// full redraw at a given time (preview, tests)
  void tick(uint64_t nowUs);      // GFX4: redraw animations whose phase changed
  uint64_t nextDueUs() const;     // GFX4: next phase change, or "never"
  void attach(sched::Scheduler*); // GFX4: the engine keeps one timer "gfx" in it
};
}
```

Beispiel (Zimmer, Katze schläft, ein Häufchen):

```cpp
engine.clear(Color::Black);
engine.beginScene();
engine.sprite({{0, 80},    SpriteId::ROOM_LAMP_ON});
engine.anim  ({{100, 100}, SpriteId::CAT_BABY_SLEEPING});
engine.anim  ({{0, 100},   SpriteId::ROOM_POO_FRESH});
engine.endScene();
```

- **Szene:** Der Game Core (über die Anzeige-Schicht) definiert eine Szene
  einmal; die Engine speichert ihre Elemente als Liste in Reihenfolge. Am
  Ende der Definition zeichnet sie die ganze Szene einmal neu (Vollbild,
  rund 27 ms) und spielt danach nur noch die Animationen ab (GFX4),
  endlos, bis eine neue Szene kommt oder das Display ausgeht. Eine neue Szene
  wird nicht mit der alten verglichen, sondern immer komplett gezeichnet;
  ändert sich ein Wert (z. B. ein Balken), definiert die Anzeige die Szene
  neu.
- **Farben:** `Color` ist ein Index in die Palette (256 Einträge RGB565,
  A5). Die Plätze 0 bis 15 sind die benannte Grundpalette, 16 bis 254 bleiben
  für die Grafiken frei, `None` (255) heißt „nicht zeichnen“. Die RGB-Werte
  der Grundpalette stehen in `src/gfx/palette.cpp`; das Testbild aus GFX6
  zeigt sie alle.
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
  zwei DMA-Puffern, auf dem PC ein Bild im Speicher, das die PC-Vorschau als
  Bilddatei schreibt (SIL vor HIL).
- **Sprite-Kennungen:** englisch und mit Altersstufe, nach dem Schema
  `<ART>_<STUFE>_<ANIMATION>` (`CAT_BABY_IDLE`, `DOG_ADULT_SLEEPING`,
  `OWL_SENIOR_SICK`); Arten `CAT`, `DOG`, `OWL`, Stufen `BABY`, `CHILD`,
  `TEEN`, `ADULT`, `SENIOR`. Die Kennungen in [[konzept_spiel_grafik]] sind
  genau diese Code-Namen, eine Namenswelt für Liste, Grafiken und Code.
- **Animation (GFX4):** Alle Animationen einer Szene
  beginnen mit dem Ende der Definition bei der ersten Phase
  (`phase = floor((now − start) * fps / 1 000 000) mod Phasenzahl`, fps aus der
  Sprite-Tabelle). Wechselt die Phase einer Animation, zeichnet die Engine
  nur ihr Rechteck neu, mit allen Elementen der Szene, die es schneiden, in
  ihrer Reihenfolge; so bleibt „wer später kommt, liegt oben“ auch beim
  Teilbild richtig. Grenze: Jedes `endScene()` startet alle Animationen wieder
  bei Phase 1, auch beim Neuaufbau für einen geänderten Wert
  ([[plan_system_gfx#Tests und Risiken]]).
- **Platzhalter:** Die Sprite-Tabelle (eine Quelle, X-Makro) nennt je
  Kennung Name, Größe, Phasenzahl und fps. Gezeichnet wird ein Kasten mit
  Rahmen und dem Namen in kleiner Schrift; bei Animationen steht darin eine
  große Zahl für die Phase (1, 2, 3, … bis zur Phasenzahl, dann wieder 1) und
  der Rahmen wechselt mit der Phase die Farbe. Der Rahmen dient nur dem
  Ansehen des Layouts; echte Sprites (F9) haben keinen.
- **Font:** Pixel-Font 5 × 7 (Zelle 6 × 8), `size` ist ein ganzzahliger
  Vergrößerungsfaktor; ASCII plus ä, ö, ü, Ä, Ö, Ü, ß aus UTF-8. Quelle ist
  die 5×7-Schrift der X11-„misc-fixed“-Fonts (gemeinfrei), einmal in eine
  C-Tabelle umgesetzt, Herkunft in einer `VERSION.md` neben der Tabelle; ein
  eigener Font im Spielstil kann sie später ersetzen, ohne die Engine zu
  ändern.
- **Takt (GFX4):** Die Engine hält genau einen einmaligen Echtzeit-Timer im
  Scheduler, der `tick` ruft. Nach `endScene()` und nach jedem Tick stellt die
  Engine ihn auf den nächsten Phasenwechsel aller
  Animationen (`nextDueUs`) oder löscht ihn, wenn nichts animiert. Es gibt
  keinen festen Bildtakt; bei 1 bis 5 fps je Animation tickt sie nur so oft
  wie nötig. In `main` steht deshalb kein eigener Grafik-Aufruf: Der
  Scheduler kennt die eine nächste Weckzeit für alles, auch für den
  späteren Ruhezustand.
- **Speicher:** eine Szene mit bis zu 128 Elementen und einem
  Text-Speicher von 1 KB (Texte werden kopiert, damit die Anzeige ihre
  Puffer nicht halten muss), Streifenpuffer 280 × 20 Index (5,6 KB) plus 2 × 280 × 20
  RGB565 im DMA-fähigen RAM (22,4 KB), Palette 512 B. Zusammen rund 32 KB.
  Index-Streifen und Szene liegen in der Engine, die RGB565-Puffer gehören
  der Ausgabe.

**Scheduler (GFX2):** `src/core/sched` nach dem Entwurf: fester Pool mit 32
Plätzen, Handles aus Platz und Generation, Zeit in µs (64 bit) von außen,
einmalig/zyklisch/Wechsel-Timer, Startversatz, Priorität, feste Taktung mit
Zusammenfassen verpasster Läufe, Ändern und Löschen im eigenen Rückruf,
Gruppen mit `cancelGroup`, `nextWakeMs()`, Diagnose (Name, Restzeit, Zähler,
längste Laufzeit, Höchststand des Pools). Es gibt nur Echtzeit, keinen
Parameter für eine Zeitbasis; Zeitsprünge zum Testen laufen über die
Nachrechen-Funktion ([[decisions]]).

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
  überlappende oder sich berührende Rechtecke zusammengefasst; mehr als 8 führen zu einem
  Vollbild (GFX4).
- `sched` und `gfx` loggen nicht selbst (die Log-Hülle für plattformneutralen
  Code kommt mit F1); sie liefern Zähler und Fehlercodes, `app` loggt über
  NexLogMonitor (Speicherbericht, Bildzeiten, Fehler).
- `app::boot` macht vorerst gleich die ganze Init; das Start-Fenster mit OTA
  kommt mit F14.
- Backlight nur an/aus über GPIO22; Dimmen über LEDC kommt mit F12.
- Gruppen-Präfixe der übrigen Kennungen nach den Abschnitten der
  Grafik-Liste: `EGG_<ART>_…`, `ANGEL_<ART>_…`, `ROOM_…`, `ICON_…`,
  `MENU_<MENÜ>_…`, `SCREEN_…`. Größe, Phasen und fps der Platzhalter: Tiere,
  Eier und Engel 96 × 96, Symbole 32 × 32, Menü-Symbole 48 × 48 (Sperrpunkt
  16 × 16), Zimmer-Teile und Screens nach Gebrauch (Screens 280 × 240),
  Phasenzahl nach der Angabe [A n] der Liste (untere Grenze), 2 fps, bis echte
  Grafiken andere Werte bringen.
- Aus F0 kommt nur, was der Renderer braucht (die genannten Module und der
  Speicherbericht), nicht das ganze Ordner-Gerüst.
