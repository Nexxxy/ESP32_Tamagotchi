---
type: spec
topic: system
status: aktuell
---

# Spec: Zeichen-Schnittstelle der Grafik-Engine

Der verbindliche Vertrag der Grafik-Engine (`src/gfx`, Namespace `gfx`): wie
eine Szene definiert wird, was die Zeichenbefehle bedeuten, die Palette, die
Ausgabe-Schnittstelle `PixelSink`, die Grenzen und die Sprite-Tabelle. Präsens,
datumsfrei. Aufbau und Datenfluss: [[arch_gfx]]; Bedienung der PC-Vorschau
und der Tests: [[howto_gfx_preview]]; das Warum steht in [[decisions]], was
noch kommt in [[plan_system_gfx]].

## Szene und Aufrufe

Die Anzeige sagt der Engine, **was** zu sehen ist, als geordnete Liste von
Zeichenbefehlen (Szene). Die Engine kennt den Spielzustand nicht.

```cpp
gfx::Engine engine(sink, &nowUs);        // PixelSink&, Zeitquelle in µs (monoton)
engine.clear(Color::Black);               // Hintergrund merken, Szene leeren
engine.beginScene();                      // Definition öffnen
engine.sprite({{0, 80},    SpriteId::ROOM_LAMP_ON});
engine.anim  ({{100, 100}, SpriteId::CAT_BABY_SLEEPING});
engine.endScene();                        // ganzes Bild zeichnen
```

| Aufruf | Wirkung |
|---|---|
| `clear(Color)` | speichert den Hintergrund (`None` zählt als `Black`) und leert die Szene; sendet nichts an die Ausgabe |
| `beginScene()` | öffnet die Definition einer neuen Szene; verwirft die vorige, behält den Hintergrund |
| `sprite`, `anim`, `box`, `text`, `bar` | hängen ein Element an die Szene |
| `endScene()` | schließt die Definition, merkt die Startzeit (Animationen zeigen jetzt Phase 1) und zeichnet das ganze Bild |
| `renderFull(nowUs)` | zeichnet die aktuelle Szene vollständig so, wie sie zum Zeitpunkt `nowUs` aussieht (gleiche Uhr wie die Zeitquelle); ändert die Startzeit nicht; für Vorschau und Tests |

- **Reihenfolge:** Jeder Pixel gehört dem letzten Befehl, der ihn zeichnet.
  Kein Durchscheinen, keine Mischfarben.
- **Zeichenbefehle außerhalb einer Szene** (vor `beginScene()` oder nach
  `endScene()` bzw. `clear()`) werden ignoriert und als Fehler gezählt.
- **Fehlerzähler:** `sceneErrors()` zählt die Fehler der aktuellen Szene,
  `totalErrors()` alle seit der Konstruktion. Fehler sind Überläufe der
  Grenzen (s. u.) und Aufrufe außerhalb einer Szene.
- **Zeit:** Die Engine liest die Zeit nur über die übergebene Zeitquelle
  (`uint64_t (*)()`, Mikrosekunden); sie kennt weder Arduino noch `esp_timer`.

## Koordinaten und Clipping

- Pixel, Ursprung links oben, x nach rechts, y nach unten. Das Bild ist
  240 × 280 Pixel (`kScreenW`, `kScreenH` in `screen.h`).
- Alles wird an den Bildrand geclippt; Elemente dürfen teilweise oder ganz
  außerhalb liegen. Die runden Ecken (`kCornerRadius`) sind nur eine
  Konstante für den sicheren Bereich, die Engine schneidet sie nicht ab.
- `Color::None` heißt „nicht zeichnen“ (Rahmen, Füllung, Texthintergrund,
  Textfarbe). Ein Pixel wird gezeichnet oder nicht; es gibt kein Durchscheinen.

## Datenobjekte (DTOs)

Alle in `src/gfx/types.h`. Die Engine kopiert sie beim Aufruf in die Szene;
der Aufrufer muss nichts über den Aufruf hinaus halten (auch Texte nicht).

| Typ | Felder | Bedeutung |
|---|---|---|
| `Vec2` | `int16_t x, y` | Position bzw. Größe in Pixeln |
| `Box2d` | `pos, size, border, fill` | Rechteck; `pos` links oben, `size` Breite und Höhe; Rahmen 1 Pixel; `fill = None` heißt nur Rahmen |
| `Text2d` | `pos, size, text, color, bg` | Text in der 5×7-Schrift; `size` ganzzahliger Vergrößerungsfaktor; `bg = None` ohne Hintergrund |
| `Bar2d` | `box, percent, full, empty, marks[2], showValue` | waagerechter Balken, s. u. |
| `Sprite2d` | `pos, sprite` | stehendes Bild (erste Phase); Größe aus der Sprite-Tabelle |
| `Anim2d` | `pos, sprite` | Animation; Größe, Phasen und fps aus der Sprite-Tabelle |

### Box

- `Box2d::fromCorners(topLeft, botRight, border, fill)` nimmt zwei Ecken;
  `botRight` ist **exklusiv**: `fromCorners({10,0},{50,10})` ist 40 × 10
  Pixel groß.
- Gezeichnet wird zuerst die Füllung über die ganze Fläche, dann der 1 Pixel
  breite Rahmen darüber. Breite oder Höhe 0 oder kleiner zeichnet nichts.

### Text

- Schrift 5 × 7 in einer Zelle von 6 × 8 Pixeln; bei `size = n` ist die Zelle
  6n × 8n. `size = 0` zählt als 1. `pos` ist die linke obere Ecke der ersten
  Zelle.
- Kein Zeilenumbruch; was über den Bildrand ragt, wird abgeschnitten. `bg`
  füllt die ganze Textfläche (Zeichenzahl × Zellbreite, eine Zelle hoch).
- Der Text ist UTF-8. Dargestellt werden ASCII 32 bis 126 sowie Ä, Ö, Ü, ä, ö,
  ü und ß; jedes andere Zeichen, ungültige und abgeschnittene UTF-8-Folgen
  erscheinen als `?`. Herkunft der Schrift: [[arch_gfx#Schrift]].

### Balken

- `box.border` ist die Farbe des 1 Pixel breiten Außenrahmens (`None` = ohne
  Rahmen); `box.fill` wird nicht benutzt. Das Innere bekommt `full` (links)
  und `empty` (rechts).
- Breite des gefüllten Teils: `(iw * pct + 50) / 100` Pixel (`iw` = innere
  Breite, `pct` = `percent`, auf 0 bis 100 begrenzt), also auf ganze Pixel
  gerundet.
- `marks`: bis zu zwei senkrechte Linien von 1 Pixel Breite bei den
  angegebenen Prozentwerten (0 = unbenutzt). Die Linie liegt auf dem ersten
  Pixel rechts der Prozentposition (`(iw * m + 50) / 100`, höchstens das
  letzte innere Pixel); damit unterscheiden sich 19 % und 20 %. Farbe der
  Marke: Weiß, bei einem Balken mit Weiß als `full` oder `empty` Schwarz.
- `showValue` zeichnet „NN%“ weiß und zentriert über den ganzen Balken
  (auf dessen Rechteck geclippt); Schriftgröße 2 bei innerer Höhe ab 16
  Pixeln, sonst 1.
- Breite oder Höhe 0 oder kleiner, oder ein Inneres ohne Fläche, zeichnet
  nichts bzw. nur den Rahmen.

## Sprites und Platzhalter

Echte Grafiken gibt es nicht. Jede Sprite-Kennung (`SpriteId`) steht für ein
Bild aus [[konzept_spiel_grafik]]; die Engine zeichnet an seiner Stelle einen
**Platzhalter** der Größe aus der Sprite-Tabelle:

- Füllung `DarkGray`, 1 Pixel Rahmen. Bei `sprite` ist der Rahmen `White`;
  bei `anim` wechselt er je Phase durch `Yellow`, `Orange`, `LightBlue`,
  `Pink` (Phase 1 gelb, dann der Reihe nach, danach wieder von vorn).
- Der Name der Kennung steht in Schriftgröße 1 links oben (2 Pixel Abstand),
  nach jedem `_` umgebrochen, `White`.
- Bei `anim` steht zusätzlich die Phasennummer (ab 1) in Schriftgröße 3
  unten rechts, `White` (2 Pixel Abstand).
- Der Inhalt wird auf den Kasten geclippt. `sprite` mit der Kennung einer
  Animation zeichnet den statischen Kasten, `anim` mit einer statischen
  Kennung die Phase 1.
- Der Rahmen ist ein Hilfsmittel, um das Layout zu sehen; echte Sprites haben
  keinen.

**Phase einer Animation:** `phase = (vergangene µs * fps / 1 000 000) mod
Phasenzahl`, die vergangene Zeit zählt ab der Startzeit der Szene
(`endScene()`); bei `renderFull(nowUs)` ab derselben Startzeit.

### Sprite-Tabelle

Die einzige Quelle ist [`src/gfx/sprites.def`](../../src/gfx/sprites.def), eine
X-Makro-Liste `X(NAME, Breite, Höhe, Phasen, fps)`; daraus entstehen die
Aufzählung `SpriteId` und die Tabelle `SpriteInfo` (`name`, `width`,
`height`, `phases`, `fps`).

- Größen sind Bildschirm-Pixel; Phasenzahl 1 heißt statisch; fps ist eine
  ganze Zahl ab 1 (Animationen tragen 2, statische Einträge 1 und
  ignorieren sie).
- Eine ungültige Kennung liefert einen kleinen Eintrag `?` (16 × 16, statisch).
- **Namensschema:** `<ART>_<STUFE>_<ANIMATION>` für Tiere (Arten `CAT`, `DOG`,
  `OWL`; Stufen `BABY`, `CHILD`, `TEEN`, `ADULT`, `SENIOR`; je Art und Stufe
  16 Zustände, 96 × 96), dazu `EGG_<ART>_…`, `ANGEL_<ART>_…`, `ROOM_…`,
  `ICON_…`, `MENU_…`, `SCREEN_…`. Die Namen sind genau die Code-Namen aus
  [[konzept_spiel_grafik]]; die Liste dort ist die Bestellung, die Tabelle in
  `sprites.def` ihr Abbild.

## Palette

`Color` ist ein Index in eine Palette mit 256 Einträgen RGB565.

- **0 bis 15:** die benannten Grundfarben in der Reihenfolge der Aufzählung
  (`Black`, `White`, `DarkGray`, `LightGray`, `Red`, `DarkRed`, `Orange`,
  `Yellow`, `Green`, `DarkGreen`, `Blue`, `DarkBlue`, `LightBlue`, `Purple`,
  `Brown`, `Pink`). Die RGB-Werte stehen in
  [`src/gfx/palette.cpp`](../../src/gfx/palette.cpp).
- **16 bis 254:** reserviert für Grafiken; bis dahin als Magenta dargestellt,
  damit ein falscher Index auffällt.
- **255 (`None`):** nie gezeichnet.

Die Ausgabe ist RGB565 mit vertauschten Bytes, wie es das SPI des Displays
erwartet (s. [[#Ausgabe über PixelSink]]).

## Ausgabe über PixelSink

`gfx::PixelSink` (`src/gfx/sink.h`) nimmt die fertigen Streifen entgegen. Die
Engine ruft je Streifen in dieser Reihenfolge:

1. `acquireBuffer()`: ein freier Ausgabepuffer mit Platz für mindestens
   `kStripPixels` (4800) Pixel. Der Aufruf darf blockieren, bis ein Puffer
   frei ist.
2. Die Engine füllt den Puffer.
3. `setWindow(x, y, w, h)`: Zielfenster der folgenden Pixel (zeilenweise,
   `w * h` Stück).
4. `push(buffer, count)`: sendet `count` Pixel an das Fenster. Danach fasst
   die Engine den Puffer nicht mehr an.

Die Pixel sind RGB565 mit vertauschten Bytes (das höhere Byte liegt zuerst im
Speicher; auf einer Little-Endian-CPU hält das `uint16_t` den vertauschten
Wert). Die Puffer gehören der Ausgabe, nicht der Engine; am Gerät müssen sie
DMA-fähig sein, ein Puffer ist wieder frei, sobald die Ausgabe ihn gesendet
hat. Die Schnittstelle wird nicht über einen Basiszeiger gelöscht.

## Grenzen

| Grenze | Wert | Bei Überlauf |
|---|---|---|
| Elemente je Szene | 128 (`kMaxElements`) | das Element entfällt, Fehler gezählt |
| Text-Speicher je Szene | 1024 Bytes (`kTextArenaBytes`), Summe aller kopierten Texte | der Text wird gekürzt (ein geschnittenes UTF-8-Zeichen erscheint als `?`), Fehler gezählt; das Element bleibt |
| Streifenhöhe | 20 Zeilen (`kStripRows`) | — |

Die Engine nutzt keinen Heap; Szene, Text-Speicher und der Index-Streifen
(4,8 KB) liegen im `Engine`-Objekt.

## Demo-Szenen

`src/ui/demo.h` bietet `ui::sceneCount()`, `ui::sceneName(i)` und
`ui::buildScene(name, engine)`; das definiert die benannte Szene (mit
`clear`, `beginScene` … `endScene`) und liefert `false` für einen unbekannten
Namen, ohne die Engine anzufassen. Die Szene `room` zeigt die Lampe
(`ROOM_LAMP_ON` bei (0, 80)), die schlafende Katze (`CAT_BABY_SLEEPING` bei
(100, 100)) und ein frisches Häufchen (`ROOM_POO_FRESH` bei (0, 100)), das
über der Lampe liegt und die Reihenfolge sichtbar macht.
