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
Lösungsskizze und Annahmen: [[plan_system_gfx_entwurf]].

**Status:** Code fertig auf dem Branch `feature/basic_renderer`: alle Tasks
GFX0 bis GFX7. Der Ist-Stand steht in [[arch_gfx]], [[spec_gfx]] (Engine),
[[arch_firmware]], [[spec_sched]] (Gerüst, Scheduler) und [[arch_display]]
(Display-HAL), die Bedienung in [[howto_gfx_preview]]. **Offen ist der Rest der Abnahme am
Gerät** durch den Nutzer: Querformat, Offset und Demo-Lauf sind geprüft, die
Farben (nach der Umstellung auf RGB) nach dem nächsten Flashen noch einmal
([[howto_gfx_preview#Demo am Gerät prüfen]], Einzelheiten unter „Abnahme am
Gerät“). Danach lässt sich der Plan archivieren. Am erledigten Task steht ein
Abschluss-Beleg (Datum, Commit oder Verweis).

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
   Erstes entsteht. Ohne Animation und ohne neues Bild tickt sie gar nicht
   (GFX4, [[spec_gfx#Abspielen]]).
6. **Speicher wie geplant:** kein voller Bildpuffer, Streifen-Renderer mit
   Teilbereichen ([[plan_system_entwurf#Grafik-Engine]]); Streifen und
   Teilbereiche sind gebaut.

## Antworten auf die Fragen im Auftrag

- **Gibt es die MicroTimerLib 2 schon?** Sie entstand mit GFX2
  ([[spec_sched]]; entschieden und entworfen in [[decisions]], D1, und
  [[plan_system_entwurf#Scheduler]]; Task F13). Die Version 1.0 liegt im
  Nachbarprojekt unter `D:\projekte\arduino\projekt_UHR\lib\MicroTimerLib`
  (`TimeManager`, `Timer`, `ToggleTimer`) und diente als Vorbild, nicht als Kopie.
- **Braucht es die RTC jetzt schon?** Nein. Renderer, Scheduler und Display
  laufen auf der Echtzeit aus `esp_timer`. Die RTC braucht erst die Wanduhr
  (F3, F4: Tag und Nacht, Aus-Zeit) und damit der Spielkern am Gerät
  ([[plan_core]] CO7). Ihre Pins (I²C an GPIO21/19) überschneiden sich nicht
  mit dem Display; beim Anstecken gilt [[arch_hardware]] (VCC an 3V3, bei
  CR2032 die Ladeschaltung entfernen).

## Ist-Zustand

- **Firmware:** `src/main.cpp` ruft nur `app::boot()` und `app::run()`;
  `src/app.*` verdrahtet Logger, Speicherbericht, Display, Scheduler, Engine und
  Demo, `src/hal/power.*` wartet, `src/hal/display.*` ist das Display
  ([[arch_firmware]], [[arch_display]]). Das Ziel `:app` in `src/BUILD.bazel`
  (gnu++17) bindet Scheduler, Engine, Demo und HAL ein.
- **Plattformneutral daneben:** der Kern `src/core` (Spiellogik, Zufall,
  Balancing, Konsole, Scheduler `src/core/sched`), die Grafik-Engine `src/gfx` und
  die Demo-Szenen `src/ui`.
- **Display-Treiber im SDK:** `esp_lcd` (mit ST7789) und `driver`
  (SPI-Master mit DMA) werden schon gelinkt
  ([libs/pIO-IDF/BUILD.bazel:352](../../libs/pIO-IDF/BUILD.bazel#L352)); die
  Header liegen unter `libs/pIO-IDF/include/esp_lcd/include`. In IDF 4.4
  heißt die Farbreihenfolge `color_space` (`ESP_LCD_COLOR_SPACE_BGR`), nicht
  `rgb_endian` wie in IDF 5.
- **Display-Werte** (bewährt im PV-Monitor, [[arch_hardware#Display]]):
  ST7789 240 × 280 nativ, im Querformat 280 × 240 betrieben (GFX8),
  Zeilen-Offset 20, Invertierung an, 40 MHz; MOSI 23,
  SCK 18, CS 15, DC 2, RST 4, Backlight 22 (an bei HIGH); runde Ecken mit
  rund 26 px Radius. Die Farbreihenfolge ist RGB (`APP_DISPLAY_BGR` 0): Das
  Testbild auf dem Panel zeigte mit BGR Rot und Blau vertauscht
  ([[decisions]]).
- **Plattformneutraler Code für PC und Gerät:** `src/core/*` und `src/gfx`
  bauen mit `CORE_COPTS` ([src/core/core.bzl:8](../../src/core/core.bzl#L8))
  für den ESP32 und über `host_cc_binary`
  ([tools/toolchain/host_binary.bzl:69](../../tools/toolchain/host_binary.bzl#L69))
  als PC-Programm; Fachtests laufen mit `bz run //tools/sim:test` (Spielkern,
  Simulator) und `bz run //tools/fw:test` (Grafik, Scheduler), nicht im Build-Kommando
  ([[decisions]], G14).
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

## Lösungsskizze und Annahmen

Stehen in [[plan_system_gfx_entwurf]]: Module, Zeichen-Schnittstelle mit
Beispiel, die Punkte zu Szene, Farben, Balken, Streifen, Sprite-Kennungen,
Animation, Platzhaltern, Font, Takt und Speicher, der Scheduler, die
verworfenen Alternativen und die Annahmen des Plans. Wo Skizze und Code
abweichen, gilt der Code ([[spec_gfx]], [[spec_sched]]).

## Tasks

Alle Tasks setzt der Subagent `implementer` um, danach zieht `doc-sync` die
Doku nach, `git-cmdr` committet. Abnahme heißt immer auch: `.\bz.ps1 build //...`
ist grün. Flashen startet der Nutzer; Agenten prüfen nur im Dry-Run und
lesen die Logs über den debugMonitor.

| ID | Task | Hängt ab von | Status | Beleg |
|---|---|---|---|---|
| GFX0 | Sprite-Kennungen der Grafik-Liste englisch mit Altersstufe (`doc-sync`) | — | erledigt | 2026-12-13, [[konzept_spiel_grafik]] |
| GFX1 | Gerüst: `app`, `hal/power`, Speicherbericht, Pins | — | erledigt | 2026-12-13, Commit `ffe3f65`; Speicherbericht im Log am Gerät (Nutzer) noch zu prüfen |
| GFX2 | Scheduler „MicroTimerLib 2“ (Echtzeit) mit Fachtests | GFX1 | erledigt | 2026-12-13, Commit `ffe3f65`, Fachtests in `//tools/fw:test`; Takt des Demo-Timers am Gerät (Nutzer) noch zu prüfen |
| GFX3 | Grafik-Kern: DTOs, Szene, Rasterer, Font, Platzhalter | GFX0 | erledigt | 2026-12-13, Branch `feature/basic_renderer` |
| GFX4 | Szene abspielen: Animationsphasen, Teilbilder, eigener Takt | GFX2, GFX3 | erledigt | 2026-12-13, Commit `46b6297`, Fachtests in `//tools/fw:test` |
| GFX5 | PC-Vorschau als Bilddatei | GFX3 | erledigt | 2026-12-13, Branch `feature/basic_renderer`, Testbild der Szene `room` |
| GFX6 | Display-HAL: ST7789 über esp_lcd, DMA, Testbild | GFX1, GFX3 | erledigt | 2026-12-13, Commit `d6a6a48`; ohne Versatz am Gerät geprüft; Farben stimmen mit RGB, erneute Prüfung nach dem nächsten Flashen (Nutzer) |
| GFX7 | Demo-Szenen am Gerät und in der Vorschau | GFX4, GFX5, GFX6 | erledigt | 2026-12-13, Commit `e18b63b`, Vorschau mit `--step`; Demo am Gerät stabil (keine Warnungen, Heap konstant), Bildzeiten im Log geprüft; Farben der Szenen nach dem nächsten Flashen noch einmal ansehen (Nutzer) |
| GFX8 | Querformat 280 × 240 (Drehung 90° nach links), Testbild und Demo-Szenen neu aufgebaut | GFX6, GFX7 | erledigt | 2026-12-13, Commit `c4a90e3`; Drehung 90 und Offset am Gerät geprüft |

GFX2 und GFX3 sind unabhängig voneinander; GFX5 und GFX6 ebenso. GFX3 braucht
GFX1 nicht: `src/gfx` ist plattformneutral und baut ohne Firmware-Gerüst.

**Erster Lauf (Branch `feature/basic_renderer`):** GFX0, GFX3 und GFX5 bis zum
ersten Testbild auf dem PC. Testszene ist das Zimmer aus dem Beispiel des
Nutzers (Lampe bei (0,80), schlafende Katze bei (100,100), Häufchen bei
(0,100), als Szene `room` in `src/ui/demo`); das Häufchen liegt über der
Lampe und zeigt so die Reihenfolge. GFX1, GFX2, GFX4, GFX6 und GFX7 folgten
auf demselben Branch.

**Abnahme am Gerät (Nutzer, teilweise erledigt):** Der Code aller Tasks baut, die
Fachtests decken Scheduler, Abspielen und Szenen ab. Am Gerät geprüft:

- **Querformat:** Die Drehung 90 stimmt; das Bild steht aufrecht, wenn das Board
  nach links gedreht ist (Pins rechts).
- **Offset:** stimmt; der Rahmen ist an allen Kanten sichtbar.
- **Demo:** läuft stabil (rund 17 Minuten): keine Warnungen, der Heap bleibt
  konstant; ein Vollbild braucht rund 27 ms, Teilbilder (Ticks) 4 bis 17 ms.
- **Farben:** stimmen erst mit der Farbreihenfolge RGB (mit BGR waren Rot und Blau
  vertauscht, [[decisions]]). **Erneute Prüfung nach dem nächsten Flashen steht
  aus:** Testbild (5. Balken Rot, 11. Blau) und alle vier Demo-Szenen.
- **Runde Ecken:** Inhalt in den Ecken ist am Gerät unsichtbar (Anfang der
  Galerie-Beschriftung oben links); die PC-Vorschau blendet diese Pixel nun aus
  ([[spec_gfx#Koordinaten und Clipping]]). Die Szene `room` ist neu angeordnet
  und hält alle Elemente frei von den Ecken; ob die Galerie umgelegt wird, ist
  nicht entschieden.
- **Neuer Flash (RGB, neues `room`):** geflasht mit Farbreihenfolge RGB und dem
  neuen Zimmer-Layout; Init-Zeile im Log `display: init ok in 150 ms (280x240,
  rot 90, RGB, 40 MHz)`, keine Warnungen. **Die Sichtprüfung der Farben durch
  den Nutzer steht noch aus.**

Ablauf der Prüfung: [[howto_gfx_preview#Demo am Gerät prüfen]].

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

- **Ziel:** `src/core/sched` wie in der Lösungsskizze
  ([[plan_system_gfx_entwurf]]); Zeitquelle als
  Funktionszeiger (Gerät: `esp_timer_get_time`, PC: eine Testuhr).
  `hal/power::idle(ms)` wartet per `vTaskDelay`, unter einem Tick gibt es nur
  `taskYIELD`. Ein Demo-Timer loggt jede Sekunde (ersetzt die Zeile des
  Hello-World).
- **Dateien:** `src/core/sched/*`, `src/hal/power.*`, `src/app.*`,
  `tools/fw/` (Paket besteht; neue Fälle neben denen der Grafik im `:test`).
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
  Definition zeichnet die ganze Szene. Die Zeit kommt von außen (Zeitquelle als
  Funktionszeiger wie beim Scheduler); `renderFull(nowUs)` zeichnet die Szene
  zu einem beliebigen Zeitpunkt (für Vorschau und Tests).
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
  Bilddatei, BMP (24 bit) oder PNG (unkomprimiert), nur mit der
  Standardbibliothek; die Endung wählt das Format; wahlweise mit vergrößerten Pixeln
  und eingezeichneten runden Ecken; die Pixel außerhalb der Ecken blendet sie
  standardmäßig aus (`gfx::isVisible`, `--no-mask` schaltet das ab); `--time <ms>`
  wählt den Zeitpunkt für Animationsphasen.
- **Dateien:** `tools/fw/gfx_preview.cpp`, `tools/fw/BUILD.bazel`.
- **Abnahme:** Die Vorschau jeder Demo-Szene öffnet sich als Bild; der
  Nutzer vergleicht sie mit dem Display (GFX7).

### GFX6 Display-HAL

- **Ziel:** `src/hal/display` nach [[plan_system#F7 Display-HAL]]: SPI-Bus
  VSPI mit DMA, `esp_lcd` ST7789 (Reset, Offset 0/20, Invertierung, Farbreihenfolge über
  `color_space`, RGB), 40 MHz, Backlight an; `PixelSink` mit zwei DMA-Puffern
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

### GFX8 Querformat

- **Ziel:** Das Gerät zeigt das Bild im Querformat 280 × 240, 90° nach links
  gedreht gegenüber dem nativen Hochformat des Panels. Die Display-HAL dreht über
  `APP_DISPLAY_ROTATION` (0/90/180/270, Standard 90) per Achsentausch und
  Spiegelung; der Zeilen-Offset folgt dem Tausch
  (`APP_DISPLAY_NATIVE_ROW_OFFSET`). Die Grafik-Engine, die Platzhalter-Größen
  der Vollbilder und die Streifen (12 Streifen zu 5600 Pixeln) sind auf 280 × 240
  umgestellt. Das HAL-Testbild und die Demo-Szenen sind für das Querformat neu
  aufgebaut: Status in zwei Spalten, das Zimmer nach dem Beispiel des Nutzers
  (Fenster, Lampe, schlafende Katze, Häufchen). Das Warum steht im
  Entscheidungs-Log ([[decisions]]).
- **Dateien:** `h/app_config.h`, `src/hal/display.*`, `src/gfx/screen.h`,
  `src/gfx/sprites.def`, `src/ui/demo.*`, `src/app.cpp`, `tools/fw/test_gfx*.cpp`.
- **Abnahme:** Build grün und Fachtests der Grafik-Engine; am Gerät (Nutzer)
  steht das Testbild aufrecht im Querformat, sonst `APP_DISPLAY_ROTATION` auf 270
  ([[howto_gfx_preview#Demo am Gerät prüfen]]). Beschreibung des Ist-Stands:
  [[arch_display#Drehung]].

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
- **Bekannte Grenze (Animationen starten bei jedem Umbau neu):** `endScene()`
  startet alle Animationen der Szene wieder bei Phase 1. Eine Szene, die für einen
  geänderten Wert neu aufgebaut wird, setzt deshalb auch ihre Animationen zurück.
  Die Status-Szene der Demo baut darum nur alle 1000 ms neu auf, ein Vielfaches
  der 500 ms Phasenzeit ihrer Animation (2 fps), damit die Phasen einmal
  durchlaufen. Bei schnelleren Werten oder langsameren Animationen bliebe die
  Animation auf Phase 1 stehen. Festgelegt: Das bleibt vorerst so, jede neue
  Szene startet alle Animationen neu; für das Spiel (Zustand ändert sich selten)
  genügt das. Eine gemeinsame Animationsuhr, die über Neuaufbauten weiterläuft,
  steht im Backlog von [[plan]] (Beschreibung des Ist-Verhaltens:
  [[spec_gfx#Szene und Aufrufe]]).
- **Watchdog:** Ein Vollbild braucht rund 27 ms; der Tick der Engine läuft
  in der kooperativen Schleife, die durch `power::idle` regelmäßig abgibt.
- **Viele Animationen mit krummen fps:** Jede eigene fps bringt eigene
  Wechselzeiten, die Engine tickt dann öfter mit kleinen Teilbereichen. Bei
  1 bis 5 fps unkritisch; die Zähler aus GFX4 zeigen es.

## Doku-Impact

Für das Nachziehen durch `doc-sync`:

- **Nachgezogen (GFX0, GFX3, GFX5):** [[arch_gfx]], [[spec_gfx]],
  [[howto_gfx_preview]], [[konzept_spiel_grafik]] (Code-Namen), `CLAUDE.md`
  (`//tools/fw:test` neben `//tools/sim:test`), Zeiger in [[plan_system]] (F8,
  F13, F7).
- **Nachgezogen (GFX1, GFX2, GFX4, GFX6, GFX7):** [[arch_firmware]] (Gerüst,
  Hauptschleife, Timer, Demo, Log), [[arch_display]] (Display-HAL),
  [[spec_sched]] (Scheduler), [[arch_gfx]] und [[spec_gfx]] (Abspielen, Zähler,
  Platzhalter-Layout, Demo-Szenen), [[arch_hardware#Display]],
  [[howto_gfx_preview]] (Demo am Gerät prüfen, `--step`), die Firmware-Hinweise in
  [[arch_build_firmware]], [[arch_build]], [[spec_build]] und [[howto_build_flash]]
  sowie die Zeiger in [[plan_system]] (F7, F8, F13).
- **Nachgezogen (GFX8):** [[arch_display#Drehung]], [[arch_hardware#Display]],
  [[arch_gfx]], [[arch_firmware]], [[spec_gfx]] (Bildgröße, Demo-Szenen),
  [[howto_gfx_preview]] (Testbild im Querformat, Drehung 90 ↔ 270) und die
  Format-Angaben in den Entwürfen ([[plan_system]], [[plan_system_entwurf]],
  [[plan_system_gfx_entwurf]]).
- **plan:** [[plan_system_entwurf#Grafik-Engine]] auf Szenen umstellen (O1).
- **decisions:** Antworten aus den Runden O und P sind eingetragen.

## Offene Entscheidungen

Keine; alle Fragen der Runden O und P sind beantwortet. Neue Fragen kommen
nach [[open-questions]].
