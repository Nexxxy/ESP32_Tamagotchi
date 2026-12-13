---
type: arch
topic: system
status: aktuell
---

# Architektur: Firmware-Gerüst

Wie die Firmware am Gerät verdrahtet ist: Einstieg, Hauptschleife, Scheduler,
Warten, Speicherbericht und die Grafik-Demo samt ihrem Log. Ist-Stand,
datumsfrei. Das Display steht in [[arch_display]], die Grafik-Engine in
[[arch_gfx]]; der Vertrag des Scheduler in [[spec_sched]], das Bauen und Flashen
in [[arch_build_firmware]] und [[howto_build_flash]], die Prüfung der Demo am
Gerät in [[howto_gfx_preview#Demo am Gerät prüfen]]; das Warum in [[decisions]],
die weitere Planung in [[plan_system_gfx]].

## Schichten

```text
src/main.cpp        setup(): app::boot();  loop(): app::run()
src/app.*           Verdrahtung: Serial, Logger, Speicherbericht, Display, Timer, Demo
src/core/sched/     Scheduler (plattformneutral, Zeitquelle von außen)
src/gfx, src/ui     Grafik-Engine und Demo-Szenen (plattformneutral)
src/hal/            power (Warten), display (ST7789)   - die einzigen Stellen mit FreeRTOS/IDF
h/app_config.h      Baudrate, Pins und Werte des Displays
```

`src/core/sched`, `src/gfx` und `src/ui` enthalten weder Arduino- noch
IDF-Header und bauen auch als PC-Programm (Tests, Vorschau); `src/app.*` und
`src/hal/*` gibt es nur für den ESP32 (`target_compatible_with`).

| Pfad | Inhalt |
|---|---|
| `src/main.cpp` | Arduino-Einstieg: `setup()` ruft `app::boot()`, `loop()` ruft `app::run()` |
| `src/app.h`, `app.cpp` | `boot`, `run`, `scheduler()`, `displaySink()`, `displayReady()`; hält den einen `sched::Scheduler`, das `display::Display` und die `gfx::Engine`; Speicherbericht, Timer und Demo |
| `src/hal/power.h`, `power.cpp` | `power::idle(ms)`: Warten bis zur nächsten Fälligkeit |
| `src/hal/display.h`, `display.cpp` | Display-HAL und Testbild ([[arch_display]]) |
| `src/core/sched/sched.h`, `sched.cpp` | Scheduler „MicroTimerLib 2“ ([[spec_sched]]) |
| `h/app_config.h` | `APP_SERIAL_BAUD`, `APP_DISPLAY_*` (Pins, Takt, Größe, Zeilen-Offset, Farbreihenfolge, Invertierung) |

Bauziele: `//src:app` (`cc_library`, `-std=gnu++17`) hängt an `//src/core/sched`,
`//src/gfx`, `//src/ui:demo`, `//src/hal`, `//h:headers`, dem Arduino-Core und
dem Logger; `//src/hal` ist eine `cc_library` nur für den ESP32 und hängt an
`//src/gfx` (wegen `PixelSink`).

## Start (`app::boot`)

Reihenfolge in `setup()`:

1. `Serial.begin(APP_SERIAL_BAUD)`, dann `Log::setGlobalOutputDev(&Serial)`; das
   schreibt den Boot-Marker, an dem der debugMonitor den Boot erkennt. Geloggt
   wird nur über NexLogMonitor, nie per `Serial.print`.
2. **Speicherbericht** (zwei Zeilen): `heap: free=… min_free=… largest_block=…
   free_dma=…` (freier Heap, kleinster freier Heap seit dem Start, größter freier
   Block, freier DMA-fähiger Speicher) und `static ram: data=… bss=…` (Größe der
   Abschnitte aus dem Linker-Skript).
3. **Display** (`bootDisplay`): `Display::init()` und das HAL-Testbild; die Zeilen
   `display: init ok in … ms (280x240, rot 90, RGB, 40 MHz)`, `display: test pattern sent in …
   ms` und `display: heap free=… free_dma=…`. Scheitert die Initialisierung,
   steht `display: init failed after … ms` als Fehler im Log und das Gerät läuft
   ohne Grafik weiter.
4. **Timer „alive“**: zyklisch alle 1000 ms (wachhaltend), eine Log-Zeile je
   Sekunde ([[#Log-Zeilen]]).
5. Ist das Display bereit: einmaliger Timer **„demo-start“** nach 3000 ms
   (wachhaltend) und die Zeile `demo: test pattern for 3000 ms, then 4 scenes of
   8000 ms`. Sonst eine Warnung `demo: display not ready, graphics engine not
   started`.

## Hauptschleife

`app::run()` ist ein Durchlauf von `loop()`:

```text
g_sched.run();                        // fällige Timer ausführen
power::idle(g_sched.nextWakeMs());    // bis zur nächsten Fälligkeit warten
```

`power::idle(ms)` begrenzt die Wartezeit auf `kMaxIdleMs` (100 ms), damit die
Schleife auch ohne anstehenden Timer ansprechbar bleibt. Es wartet mit
`vTaskDelay`; entspricht die Zeit weniger als einem RTOS-Tick, gibt es nur
`taskYIELD()` ab. Der Prozessor ruht dabei, schläft aber nicht; Light Sleep
ist nicht eingebaut. Der Parameter `wakes` der Timer ist für den Schlaf
vorgesehen und ohne Wirkung auf die Schleife: `app::run` fragt `nextWakeMs()` ohne
Filter ab.

Eine Bildausgabe in `main` gibt es nicht. Die Grafik-Engine hängt ihren eigenen
Timer in den Scheduler ([[arch_gfx#Abspielen und Teilbilder]]); so gibt es die
eine nächste Weckzeit für alles.

## Timer

Ein Scheduler (`app::scheduler()`) mit der Zeitquelle `esp_timer_get_time`
(Mikrosekunden seit dem Start) läuft im Arduino-Loop-Task. Die Timer der Firmware:

| Name | Art | Takt | Zweck |
|---|---|---|---|
| `alive` | zyklisch | 1000 ms | eine Log-Zeile je Sekunde |
| `demo-start` | einmalig | 3000 ms nach dem Start | beendet das Testbild, startet Engine und Demo |
| `demo` | zyklisch | 500 ms | zählt die Zeit der Szene, schaltet Schritte und Szenen weiter |
| `gfx` | einmalig, von der Engine neu gestellt | zum nächsten Phasenwechsel | spielt die Animationen ab ([[arch_gfx#Abspielen und Teilbilder]]) |

Alle sind wachhaltend (`wakes`). Der Scheduler und die Engine nutzen dieselbe
Uhr, wie es die Engine verlangt ([[spec_gfx#Abspielen]]).

## Demo

Die Demo zeigt die Szenen aus `src/ui/demo` ([[spec_gfx#Demo-Szenen]]) der Reihe
nach und läuft endlos. Ablauf:

1. Nach dem Start steht das **HAL-Testbild** 3000 ms ([[arch_display#Testbild]]).
2. `demo-start` hängt die Engine an den Scheduler (`attach`), baut die erste
   Szene auf und legt den Timer `demo` an.
3. Jede Szene steht 8000 ms (`kSceneSlotMs`). `demo` zählt in 500-ms-Schritten
   die Zeit in der Szene; am Ende des Fensters folgt die nächste Szene
   (nach der letzten wieder die erste).
4. Hat die Szene ein Schritt-Intervall (`ui::sceneStepMs`, ungleich 0), erhöht
   `demo` bei jedem vollen Intervall den Schritt der Szene und baut sie neu auf
   (`ui::buildScene`, also ein Vollbild). Die Schritte bleiben über die Runden
   erhalten; kommt eine Szene mit Schritt-Intervall erneut an die Reihe, geht sie
   einen Schritt weiter (die Galerie zeigt die nächste Seite, die Status-Werte
   laufen weiter).
5. Der Szenenaufbau misst seine Dauer (`build_max_us` je Sekunde).

**Grenze der Demo:** Jedes `endScene()` startet alle Animationen der Szene wieder
bei Phase 1 ([[spec_gfx#Szene und Aufrufe]]). Baut die Demo die Status-Szene neu
auf, damit sich ein Balken ändert, beginnen die Animationen der Szene von vorn.
Die Status-Szene baut deshalb nur alle 1000 ms neu auf, ein Vielfaches der 500 ms
Phasenzeit ihrer Animation (2 fps); die Phasen laufen so einmal durch, bevor
der Umbau sie wieder auf 1 setzt.

## Log-Zeilen

Alle Zeilen laufen über NexLogMonitor; der debugMonitor speichert sie mit Level und
Board-Zeitstempel (Abfrage: [[howto_gfx_preview#Demo am Gerät prüfen]]).

| Zeile | Wann |
|---|---|
| `heap: …`, `static ram: …` | einmal beim Start |
| `display: …` | beim Start (Initialisierung, Testbild, Heap); Fehler und Warnungen der HAL bei Bedarf |
| `demo: test pattern for … ms, then … scenes of … ms` | einmal beim Start |
| `demo: scene -> <name> (step <n>) built in <µs> us` | bei jedem Szenenwechsel |
| `alive #<n> gfx=off heap=<frei>` | jede Sekunde, solange die Engine nicht läuft (Testbild-Phase oder Display ausgefallen) |
| `alive #<n> scene=<name> step=<s> ticks=… rendered=… full=… rects=… px=… max_tick_us=… scene_redraws=… build_max_us=… heap=<frei>` | jede Sekunde, solange die Demo läuft |

Die Zähler der Sekundenzeile stammen aus `gfx::Engine::stats()`
([[spec_gfx#Zähler]]) und gelten für die letzte Sekunde: `ticks` Aufrufe von
`tick`, `rendered` davon mit Ausgabe, `full` Rückfälle auf das Vollbild, `rects`
gezeichnete Teilrechtecke, `px` gezeichnete Fläche in Pixeln (Teilbilder und
Szenen-Vollbilder), `max_tick_us` längster Tick (Renderzeit), `scene_redraws`
Vollbilder durch `endScene`, `build_max_us` längster Szenenaufbau der Demo
(Vollbild eingeschlossen). Danach setzt die Zeile die Zähler (`resetStats`) und
`build_max_us` zurück.

## Speicher

Die Engine (`g_engine`) liegt als globales Objekt im statischen RAM (Szene mit bis
zu 128 Elementen, Text-Speicher 1 KB, Index-Streifen 5,6 KB); die beiden
RGB565-Streifenpuffer des Displays (je 11200 Byte) kommen aus dem DMA-fähigen
Heap ([[arch_display#DMA-Puffer]]). Der Speicherbericht und die `heap=`-Werte der
Sekundenzeile machen sichtbar, ob der Heap über die Demo stabil bleibt.

## Fachtests

Der Scheduler hat Fachtests mit einer Testuhr in `//tools/fw:test`
(`bz run //tools/fw:test`, [[howto_gfx_preview#Fachtests ausführen]]). `src/app.*`
und `src/hal/*` sind nicht in Fachtests; sie prüft der Nutzer am Gerät.
