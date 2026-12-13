---
type: spec
topic: system
status: aktuell
---

# Spec: Zeichen-Schnittstelle der Grafik-Engine

Der verbindliche Vertrag der Grafik-Engine (`src/gfx`, Namespace `gfx`): wie
eine Szene definiert wird, was die Zeichenbefehle bedeuten, wie die Engine eine
Szene abspielt (Teilbilder, Takt, Zähler), die Palette, die Ausgabe-Schnittstelle
`PixelSink`, die Grenzen, die Sprite-Tabelle und die Demo-Szenen. Präsens,
datumsfrei. Aufbau und Datenfluss: [[arch_gfx]]; Bedienung der PC-Vorschau
und der Tests: [[howto_gfx_preview]]; der Scheduler, an den die Engine ihren
Timer hängt: [[spec_sched]]; das Warum steht in [[decisions]], was noch kommt in
[[plan_system_gfx]].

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
| `endScene()` | schließt die Definition, merkt die Startzeit (alle Animationen zeigen jetzt Phase 1, eine schon gemerkte Phase ist zurückgesetzt) und zeichnet das ganze Bild; mit einem Scheduler stellt sie den Timer der Engine auf den nächsten Phasenwechsel |
| `tick(nowUs)` | spielt die Szene ab: zeichnet die Rechtecke der Animationen, deren Phase gewechselt hat, s. [[#Abspielen]] |
| `nextDueUs()` | Zeitpunkt des nächsten Phasenwechsels oder `gfx::kNever`, s. [[#Abspielen]] |
| `attach(scheduler)` | hängt die Engine an einen Scheduler, der `tick` zur rechten Zeit ruft (`nullptr` löst sie), s. [[#Abspielen]] |
| `stats()`, `resetStats()` | Zähler des Abspielens, s. [[#Zähler]] |
| `renderFull(nowUs)` | zeichnet die aktuelle Szene vollständig so, wie sie zum Zeitpunkt `nowUs` aussieht (gleiche Uhr wie die Zeitquelle); ändert weder die Startzeit noch die gemerkten Phasen; für Vorschau und Tests |

- **Reihenfolge:** Jeder Pixel gehört dem letzten Befehl, der ihn zeichnet.
  Kein Durchscheinen, keine Mischfarben.
- **Zeichenbefehle außerhalb einer Szene** (vor `beginScene()` oder nach
  `endScene()` bzw. `clear()`) werden ignoriert und als Fehler gezählt.
- **Fehlerzähler:** `sceneErrors()` zählt die Fehler der aktuellen Szene,
  `totalErrors()` alle seit der Konstruktion. Fehler sind Überläufe der
  Grenzen (s. u.) und Aufrufe außerhalb einer Szene.
- **Zeit:** Die Engine liest die Zeit nur über die übergebene Zeitquelle
  (`uint64_t (*)()`, Mikrosekunden); sie kennt weder Arduino noch `esp_timer`.
- **Eine Szene neu definieren** (`clear` oder `beginScene`) verwirft die vorige
  und stoppt das Abspielen, bis `endScene()` wieder ein Bild zeichnet.
- **Eine Szene, die sich ändert, wird neu definiert.** `endScene()` startet alle
  Animationen der Szene wieder bei Phase 1, auch wenn sich nur ein Wert (z. B. ein
  Balken) geändert hat; die Engine vergleicht Szenen nicht. Eine neu aufgebaute
  Szene zeigt ihre Animationen deshalb von vorn, und jeder Aufbau ist ein Vollbild.

## Koordinaten und Clipping

- Pixel, Ursprung links oben, x nach rechts, y nach unten. Das Bild ist
  280 × 240 Pixel, Querformat (`kScreenW`, `kScreenH` in `screen.h`); die
  Display-HAL dreht es auf das native Hochformat des Panels
  ([[arch_display#Drehung]]).
- Alles wird an den Bildrand geclippt; Elemente dürfen teilweise oder ganz
  außerhalb liegen. Die Engine schneidet die runden Ecken des Displays nicht ab:
  Sie zeichnet auch dort Pixel, die am Gerät nicht zu sehen sind. Wo die Ecken
  liegen, sagt `gfx::isVisible(x, y)` (`screen.h`, plattformneutral, `constexpr`):
  wahr für ein Pixel innerhalb des Bildes und innerhalb der Eckkreise mit Radius
  `kCornerRadius` (26), falsch außerhalb des Bildes und in den abgeschnittenen
  Ecken. Beurteilt wird der Pixelmittelpunkt gegen den Eckkreis, in ganzzahliger
  Form `u² + v² ≤ 4r²` mit `u = 2·dx + 1`, `v = 2·dy + 1` (`dx`, `dy`: Abstand in
  ganzen Pixeln vom Kreismittelpunkt). Inhalte, die sichtbar sein sollen, gehören
  in den sicheren Bereich; die PC-Vorschau blendet die unsichtbaren Pixel aus
  ([[howto_gfx_preview#Szene als Bild ansehen]]).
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
  `White`, auf mehrere Zeilen umgebrochen ([[#Namenszeilen]]).
- Bei `anim` steht zusätzlich die Phasennummer (ab 1) unten rechts, `White`,
  2 Pixel Abstand zum Rahmen: Schriftgröße 3 bei einer Kastenhöhe ab 64 Pixeln,
  sonst Schriftgröße 1.
- Der Inhalt wird auf den Kasten geclippt. `sprite` mit der Kennung einer
  Animation zeichnet den statischen Kasten, `anim` mit einer statischen
  Kennung die Phase 1.
- Der Rahmen ist ein Hilfsmittel, um das Layout zu sehen; echte Sprites haben
  keinen.

### Namenszeilen

Der Name (ASCII, z. B. `ROOM_POO_FRESH`) wird so auf Zeilen verteilt, dass er im
Kasten bleibt:

- Eine Zeile fasst `(w − 3) / 6` Zeichen (`w` = Kastenbreite); es gibt so viele
  Zeilen, wie in die Höhe passen (`(h − 4) / 8`, 8 Pixel je Zeile).
- Der Name zerfällt in Stücke, die jeweils mit einem `_` enden (das letzte ohne).
  So viele ganze Stücke, wie passen, stehen auf einer Zeile.
- Passt von einem Stück nur sein endendes `_` nicht mehr auf die Zeile, wird das
  `_` nicht gezeichnet (`ICON_` auf einer Zeile mit 4 Zeichen ergibt `ICON`); die
  nächste Zeile beginnt danach.
- Ein Stück, das länger als eine Zeile ist, wird hart an der Zeilenbreite
  getrennt. Was nach der letzten möglichen Zeile übrig bleibt, entfällt.
- Bei `anim` liegt die Phasennummer in der unteren rechten Ecke: Zeilen, die in
  ihre Höhe reichen, sind so gekürzt, dass der Name nicht unter die Nummer läuft.

Die Funktion dazu ist `gfx::wrapLabel` (`src/gfx/raster.h`); sie liefert
Anfang und Länge jeder Zeile und hat eigene Fachtests.

**Phase einer Animation:** `phase = floor(vergangene µs * fps / 1 000 000) mod
Phasenzahl` (0-basiert; die Platzhalter-Nummer ist `phase + 1`), die vergangene
Zeit zählt ab der Startzeit der Szene (`endScene()`); bei `renderFull(nowUs)` ab
derselben Startzeit. Das ist die einzige Phasen-Formel (`gfx::animPhase`): Rendern
und Erkennen eines Wechsels nutzen sie beide.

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
   `kStripPixels` (5600) Pixel. Der Aufruf darf blockieren, bis ein Puffer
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
hat. Die Schnittstelle wird nicht über einen Basiszeiger gelöscht. Auf jedes
`acquireBuffer()` folgt genau ein `push()`, bevor die Engine den nächsten Puffer
holt; die Display-HAL verlässt sich darauf ([[arch_display#DMA-Puffer]]).

## Grenzen

| Grenze | Wert | Bei Überlauf |
|---|---|---|
| Elemente je Szene | 128 (`kMaxElements`) | das Element entfällt, Fehler gezählt |
| Text-Speicher je Szene | 1024 Bytes (`kTextArenaBytes`), Summe aller kopierten Texte | der Text wird gekürzt (ein geschnittenes UTF-8-Zeichen erscheint als `?`), Fehler gezählt; das Element bleibt |
| Streifenhöhe | 20 Zeilen (`kStripRows`) | — |

Die Engine nutzt keinen Heap; Szene, Text-Speicher und der Index-Streifen
(5,6 KB) liegen im `Engine`-Objekt.

## Abspielen

Nach `endScene()` steht Phase 1 jeder Animation auf dem Bild. Die Engine merkt je
Animation die Phase, die gerade gezeigt wird, und zeichnet später nur nach, was
sich geändert hat. Zwei Wege treiben sie an:

- **Abfragen:** Der Aufrufer ruft `tick(now)`, sobald `now >= nextDueUs()`.
- **Scheduler:** Mit `attach(&scheduler)` ruft ein Timer der Engine `tick` selbst;
  in der Firmware ist das der Weg ([[arch_firmware#Timer]]).

### `tick(nowUs)`

`nowUs` ist die Zeit der Zeitquelle und soll nicht abnehmen; eine Zeit vor dem
Szenenstart zählt als 0 vergangen.

1. Jeder Aufruf zählt als Tick (`ticks`). Ohne fertige Szene (vor dem ersten
   `endScene()`, nach `clear` oder `beginScene`) geschieht sonst nichts.
2. Für jede Animation mit mehr als einer Phase wird die Phase zur Zeit `nowUs`
   berechnet (Formel [[#Sprites und Platzhalter|oben]]). Weicht sie von der
   gemerkten ab, wird sie gemerkt und ihr Rechteck eingesammelt: Position und
   Größe aus der Sprite-Tabelle, auf das Bild geclippt; eine Animation ganz
   außerhalb des Bildes liefert kein Rechteck.
3. **Zusammenfassen:** Rechtecke, die sich überlappen oder berühren (gemeinsame
   Kante oder Ecke), werden zu ihrem umschließenden Rechteck vereinigt, so lange,
   bis keines mehr ein anderes berührt. Bleiben mehr als `Engine::kMaxRects`
   (8) übrig, zeichnet der Tick das ganze Bild (`fullRedraws`).
4. **Zeichnen:** Jedes Rechteck wird wie ein Vollbild in Streifen gezeichnet
   ([[arch_gfx#Rendern in Streifen]]), aber nur sein Ausschnitt, und mit **allen**
   Elementen der Szene, die ihn schneiden, in Szenenreihenfolge. Ein Element über
   der Animation bleibt deshalb oben; das Teilbild ist pixelgleich dem Ausschnitt
   eines Vollbilds zur selben Zeit.
5. Hat sich keine Phase geändert, geht nichts an die Ausgabe. Hat ein Tick mehrere
   Phasenwechsel verpasst, zeichnet er nur die aktuelle Phase, nachgeholt wird
   nichts.
6. Mit einem Scheduler stellt der Tick den Timer auf den nächsten Wechsel.

### `nextDueUs()`

Absolute Zeit (Uhr der Zeitquelle) des frühesten nächsten Phasenwechsels aller
Animationen mit mehr als einer Phase, deren Rechteck auf dem Bild liegt, gezählt
ab dem letzten `endScene()` bzw. `tick()`. `gfx::kNever` (`UINT64_MAX`, in
`raster.h`) heißt: nichts ist fällig, weil es keine Animation gibt, nur statische
Sprites oder keine fertige Szene. Der Wert kann in der Vergangenheit liegen, wenn
ein Tick überfällig ist. `gfx::kNever` ist nicht `sched::kNever` (das ist eine
Millisekundenzahl, [[spec_sched#Nächste Weckzeit]]).

**Zeitraster:** Eine Animation mit `fps` wechselt ihre Phase bei Szenenstart +
`ceil(i * 1 000 000 / fps)` µs für `i = 1, 2, 3, …`. Der nächste Wechsel nach der
vergangenen Zeit `e` ist bei `ceil((floor(e * fps / 1 000 000) + 1) * 1 000 000 /
fps)` (`gfx::animNextChangeUs`, reine Ganzzahlrechnung). Das Raster hängt am
Szenenstart, nicht am vorigen Tick: es gibt keinen Drift, auch wenn Ticks spät
laufen. Die Phase in `tick` und der Wechselzeitpunkt hier kommen aus
derselben Formel und stimmen deshalb überein.

### `attach(scheduler)`

- `attach(&s)` übergibt der Engine einen Scheduler ([[spec_sched]]); `attach(nullptr)`
  oder ein anderer Scheduler löst sie und löscht ihren Timer; auch der Destruktor
  löscht ihn. Der Scheduler muss dieselbe Uhr wie die Zeitquelle der Engine
  benutzen und die Engine überleben (oder zuerst gelöst werden).
- Die Engine hält **genau einen einmaligen Timer** mit dem Namen `gfx` (wachhaltend)
  im Scheduler. Er steht auf `nextDueUs()`: Verzögerung in ganzen Millisekunden,
  aufgerundet, mindestens 1 (ein überfälliger Tick läuft in 1 ms); gibt es nichts
  Fälliges, ist er gelöscht. Lebt der Timer schon, wird er neu gestartet, nicht neu
  angelegt (also auch aus seinem eigenen Rückruf heraus). Der Rückruf ruft
  `tick(Zeitquelle())`.
- Nachgestellt wird der Timer nach `attach`, `clear`, `beginScene`, `endScene` und
  nach jedem `tick`. Szenen ohne Animation und das Fehlen einer fertigen Szene
  brauchen keinen Timer: Die Engine tickt dann gar nicht.

## Zähler

`Engine::Stats` (`stats()`, `resetStats()` setzt alles auf 0) zählt, was das
Abspielen kostet. Die Firmware liest sie einmal je Sekunde und setzt sie zurück
([[arch_firmware#Log-Zeilen]]).

| Feld | Bedeutung |
|---|---|
| `ticks` | Aufrufe von `tick` |
| `renderedTicks` | Ticks, die etwas gezeichnet haben (Teilbild oder Vollbild) |
| `fullRedraws` | Ticks, die auf ein Vollbild ausgewichen sind (mehr als `kMaxRects` Rechtecke) |
| `sceneRedraws` | Vollbilder durch `endScene()` |
| `rects` | von Ticks gezeichnete Teilrechtecke (nach dem Zusammenfassen) |
| `pixels` | gezeichnete Fläche in Pixeln: Teilrechtecke, Vollbilder von Ticks und von `endScene()` |
| `lastTickUs`, `maxTickUs`, `totalTickUs` | Dauer des letzten, des längsten und aller Ticks zusammen (Renderanteil, gemessen mit der Zeitquelle) |
| `lastTickAtUs` | die Zeit, mit der der letzte Tick gerufen wurde |

## Demo-Szenen

`src/ui/demo.h` (Namespace `ui`) bietet:

| Aufruf | Bedeutung |
|---|---|
| `sceneCount()`, `sceneName(i)` | Zahl der Szenen und der Name der Szene `i` (`nullptr` außerhalb) |
| `buildScene(name, engine, step = 0)` | definiert die benannte Szene (mit `clear`, `beginScene` … `endScene`, also ein Vollbild); `false` für einen unbekannten Namen, ohne die Engine anzufassen |
| `sceneStepMs(name)` | wie oft (Millisekunden) der Aufrufer `step` erhöhen und die Szene neu aufbauen soll; 0 = nie |
| `statusValue(index, step)` | Wert (0 bis 100) des Balkens `index` der Status-Szene bei `step`; 0 außerhalb von `kStatusBars` (5) |
| `galleryPageCount()` | Zahl der Seiten der Galerie (mindestens 1), die zusammen jede Sprite-Kennung einmal zeigen |

`step` ist ein Fortschrittszähler der Demo; Szenen ohne Schritt-Intervall sehen für
jeden Wert gleich aus. Weil jeder Aufbau `endScene()` ruft, beginnen die
Animationen der Szene dabei von vorn ([[#Szene und Aufrufe]]); das Intervall der
Status-Szene ist deshalb ein Vielfaches der 500 ms Phasenzeit ihrer Animation.

Die Szenen, in der Reihenfolge von `sceneName(i)`:

| Name | Schritt-Intervall | Inhalt |
|---|---|---|
| `testpattern` | 0 | schwarzer Grund; 1 Pixel weißer Rahmen um das Bild (die runden Ecken schneidet das Display ab) und gelber Rahmen 8 Pixel eingerückt (sicherer Bereich); Überschrift „Testbild“ (Größe 2); 4 × 4 Felder zu 62 × 40 Pixeln (Raster 260 × 172 bei x 10 bis 269, y 34 bis 205) mit den 16 Grundfarben in Palettenreihenfolge, je mit Index (Größe 2) und Kurzname (Größe 1) und einem kontrastierenden Rand; unten eine Zeile mit Bildgröße und Eckenradius |
| `status` | 1000 ms | zwei Spalten unter der Überschrift „Status“: links die Animation `CAT_BABY_IDLE` (96 × 96 bei (16, 74)), rechts fünf beschriftete Balken (Hunger, Durst, Energie, Laune, Hygiene; Beschriftung ab x 140, Balken 82 × 20 Pixel bei x 190, y 52 mit 30 Pixeln Abstand, weißer Rand, Marke bei 25 %, Zahl eingeblendet) mit den Werten aus `statusValue` |
| `room` | 0 | fünf Elemente in dieser Zeichenreihenfolge, die Positionen folgen aus den Sprite-Größen und einem Rand von 8 Pixeln (hält alles frei von den runden Ecken): Fenster (`ROOM_WINDOW_SUN`, linke Kante bei x 50, senkrecht mittig, (50, 88)), Lampe (`ROOM_LAMP_ON`, oben mittig, (124, 0)), schlafende Katze (`CAT_BABY_SLEEPING`, 96 × 96, das große Element: rechts mittig, (176, 72)), zwei frische Häufchen (`ROOM_POO_FRESH`, unten links nebeneinander mit 4 Pixeln Abstand: (52, 192) und (8, 192)); nichts überlappt, bei Überlappung läge das zuletzt Gezeichnete oben |
| `gallery` | 2000 ms | eine Seite Platzhalter der Sprite-Tabelle, Seite `step mod galleryPageCount()` |

- **Status-Werte:** Jeder Balken läuft als Dreieckswelle zwischen 0 und 100 Prozent
  mit eigener Periode (30, 44, 58, 36 und 70 Schritte) und eigenem Startpunkt:
  mit `t = (step + Startpunkt) mod Periode` ist der Wert `min(t, Periode − t) * 100
  / (Periode / 2)`.
- **Galerie:** Die Sprites ab dem ersten der Seite stehen wie in einem Regal: von
  links nach rechts mit 2 Pixeln Abstand, eine neue Reihe, wenn das nächste nicht
  mehr in die Breite passt; die Seite endet, wenn das nächste nicht mehr in die
  Höhe passt (der Bereich ist das Bild ohne die unterste Fußzeile von 10 Pixeln).
  Das erste Sprite einer Seite steht immer. Animationen stehen als `anim`, statische
  Sprites als `sprite`. Die Fußzeile lautet `page <Seite>/<Seiten>  #<erste>-<letzte>`
  (Sprite-Nummern ab 1).
