---
type: arch
topic: system
status: aktuell
---

# Architektur: Firmware-Gerüst

Wie die Firmware am Gerät verdrahtet ist: Einstieg, Hauptschleife, Scheduler,
Warten, Speicherbericht, Tasten und die Zimmer-Demo samt ihrem Log. Ist-Stand,
datumsfrei. Das Display steht in [[arch_display]], die Visualisierung in
[[arch_visu]] (Vertrag [[spec_visu]]); der Vertrag des Scheduler in
[[spec_sched]], das Bauen und Flashen in [[arch_build_firmware]] und
[[howto_build_flash]], die Prüfung der Demo am Gerät in
[[howto_build_flash#Demo am Gerät prüfen]]; das Warum in [[decisions]], was noch
kommt, in [[todo]].

## Schichten

```text
src/main.cpp        setup(): app::boot();  loop(): app::run()
src/app.*           Verdrahtung: Serial, Logger, Speicherbericht, Display, Timer, Tasten, Demo
src/core/sched/     Scheduler (plattformneutral, Zeitquelle von außen)
src/core/input/     Entprellung einer Taste (plattformneutral, nur Header)
src/visu/           Schnittstelle zur Anzeige (plattformneutral), bindet libs/LUXEL ein
src/hal/            power (Warten), display (ST7789), buttons (GPIO)   - die einzigen Stellen mit FreeRTOS/IDF
src/hal/panel.h     Panel-Geometrie (plattformneutral, nur Header)
libs/LUXEL/         Grafik-Bibliothek (eigener Code, Grafik-Entwickler)
h/app_config.h      Baudrate, Pins von Display und Tasten, Werte des Displays
```

`src/core/sched`, `src/core/input`, `src/visu`, `src/hal/panel.h` und `libs/LUXEL`
enthalten weder Arduino- noch IDF-Header und bauen auch als PC-Programm (Tests);
`src/app.*` und `src/hal/*` (außer `panel.h`) gibt es nur für den ESP32
(`target_compatible_with`).

| Pfad | Inhalt |
|---|---|
| `src/main.cpp` | Arduino-Einstieg: `setup()` ruft `app::boot()`, `loop()` ruft `app::run()` |
| `src/app.h`, `app.cpp` | `boot`, `run`, `scheduler()`, `displayReady()`; hält den einen `sched::Scheduler` und das `display::Display`; Speicherbericht, Timer, Tasten und Demo |
| `src/hal/power.h`, `power.cpp` | `power::idle(ms)`: Warten bis zur nächsten Fälligkeit |
| `src/hal/display.h`, `display.cpp` | Display-HAL, implementiert `luxel::SceneOutput` ([[arch_display]]) |
| `src/hal/panel.h` | Größe und runde Ecken des Bildes ([[spec_visu#Panel-Geometrie]]) |
| `src/hal/buttons.h`, `buttons.cpp` | Tasten L, M, R: GPIO einlesen, entprellen, Druck melden ([[#Tasten]]) |
| `src/core/input/debounce.h` | `input::Debouncer`: Entprellung einer Taste |
| `src/core/sched/sched.h`, `sched.cpp` | Scheduler „MicroTimerLib 2“ ([[spec_sched]]) |
| `src/visu/visu.h`, `visu.cpp` | Schnittstelle des Spiels zur Anzeige ([[arch_visu]]) |
| `h/app_config.h` | `APP_SERIAL_BAUD`, `APP_DISPLAY_*` (Pins, Takt, Größe, Zeilen-Offset, Farbreihenfolge, Invertierung), `APP_BUTTON_PIN_L/M/R` |

Bauziele: `//src:app` (`cc_library`, `-std=gnu++17`) hängt an `//src/core/sched`,
`//src/visu`, `//src/hal`, `//h:headers`, dem Arduino-Core und dem Logger;
`//src/hal` ist eine `cc_library` nur für den ESP32 und hängt an `//libs/LUXEL`
(wegen `luxel::SceneOutput`), `//src/core/input` und `:panel`.

## Start (`app::boot`)

Reihenfolge in `setup()`:

1. `Serial.begin(APP_SERIAL_BAUD)`, dann `Log::setGlobalOutputDev(&Serial)`; das
   schreibt den Boot-Marker, an dem der debugMonitor den Boot erkennt (mit der
   Projekt-`id`, [[spec_build]]). Geloggt wird nur über NexLogMonitor, nie per
   `Serial.print`.
2. **Speicherbericht** (zwei Zeilen): `heap: free=… min_free=… largest_block=…
   free_dma=…` (freier Heap, kleinster freier Heap seit dem Start, größter freier
   Block, freier DMA-fähiger Speicher) und `static ram: data=… bss=…` (Größe der
   Abschnitte aus dem Linker-Skript).
3. **Display** (`bootDisplay`): `Display::init()` räumt den Bildschirm schwarz und
   schaltet das Licht an; die Zeilen `display: init ok in … ms (280x240, rot 90,
   RGB, 40 MHz)` und `display: heap free=… free_dma=…`. Scheitert die
   Initialisierung, steht `display: init failed after … ms` als Fehler im Log und
   das Gerät läuft ohne Anzeige weiter.
4. **Timer „alive“**: zyklisch alle 1000 ms (wachhaltend), eine Log-Zeile je
   Sekunde ([[#Log-Zeilen]]).
5. **Tasten** (`buttons::init`) und Timer **„buttons“** alle 10 ms (wachhaltend,
   [[#Tasten]]); sie laufen unabhängig davon, ob das Display bereit ist.
6. Ist das Display bereit: `demoStart` bindet die Anzeige (`visu::init(g_display)`),
   zeigt das Zimmer und legt den Timer **„frame“** an ([[#Zimmer-Demo]]). Sonst
   eine Warnung `demo: display not ready, visualization not started`.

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

Eine Bildausgabe in `main` gibt es nicht; gezeichnet wird im Timer „frame“. Die
Anbindung der Bibliothek an den Scheduler nach ihrer nächsten Änderung ist noch
nicht gebaut ([[arch_visu#Takt]]).

## Timer

Ein Scheduler (`app::scheduler()`) mit der Zeitquelle `esp_timer_get_time`
(Mikrosekunden seit dem Start) läuft im Arduino-Loop-Task. Die Timer der Firmware:

| Name | Art | Takt | Zweck |
|---|---|---|---|
| `alive` | zyklisch | 1000 ms | eine Log-Zeile je Sekunde |
| `buttons` | zyklisch | 10 ms | Tasten abfragen und entprellen, Druck an die Demo melden |
| `frame` | zyklisch | 50 ms | `visu::tick` mit der echten vergangenen Zeit; nur, wenn das Display bereit ist |

Alle sind wachhaltend (`wakes`).

## Tasten

`src/hal/buttons.*` liest die drei Tasten L, M und R an GPIO35, GPIO34 und GPIO39
(`APP_BUTTON_PIN_L/M/R` in `h/app_config.h`; Schaltung: [[arch_hardware]]). Die
Pins sind reine Eingänge ohne internen Pull-up; ein externer 10-kΩ-Widerstand nach
3,3 V hält sie ungedrückt auf HIGH, gedrückt liegt LOW. `buttons::init` stellt sie
als einfache Eingänge ohne Pull-up/-down und ohne Interrupt ein.

- **Abfrage, keine Interrupts:** Der Timer „buttons“ ruft alle 10 ms `buttons::poll`.
- **Entprellung:** `input::Debouncer` (`src/core/input/debounce.h`, plattformneutral)
  übernimmt einen neuen Zustand erst nach drei gleichen Abtastungen in Folge
  (30 ms). Die erste Abtastung setzt nur den Anfangszustand: eine beim Start
  gehaltene Taste zählt nicht als Druck.
- **Ereignis:** Gemeldet wird nur der Druck (Wechsel von losgelassen auf gedrückt,
  nach der Entprellung) als Bitmaske der Tasten (`buttons::mask`). Kein Loslassen,
  kein langer Druck, keine Wiederholung.

Die Entprellung ist Teil der Fachtests ([[#Fachtests]]).

## Zimmer-Demo

Bis der Spielkern steht, zeigt die Firmware das Zimmer ([[arch_visu#Das Zimmer]])
und lässt es über die Tasten ändern. `demoStart` zeigt direkt nach dem Display die
Katze (Seed 1234, ruhig, nach rechts schauend) mit 2 Häufchen, Lampe an, am Tag;
von selbst ändert sich nichts. Jede Taste (R, L, M) ändert den Zustand, reicht ihn
an `visu` weiter und schreibt genau eine Log-Zeile:

| Taste | Wirkung | `visu`-Aufruf |
|---|---|---|
| R | Tierart der Reihe nach: Katze → Hund → Eule → Katze | `setPet` |
| L | Häufchen: 2 → 0 → 1 → 2 | `setPoo` |
| M | Lampe an/aus | `setLamp` |

Der Timer „frame“ (50 ms) ruft `visu::tick` mit der echten vergangenen Zeit seit
dem letzten Lauf; dabei misst er die Dauer jedes Takts (`max_frame_us`) und zählt
die Takte, in denen Pixel gesendet wurden (`frames`). Die Tasten arbeiten ab dem
Boot; der Zustand liegt in `visu`.

## Log-Zeilen

Alle Zeilen laufen über NexLogMonitor; der debugMonitor speichert sie mit Level und
Board-Zeitstempel (Abfrage: [[howto_build_flash#Demo am Gerät prüfen]]).

| Zeile | Wann |
|---|---|
| `heap: …`, `static ram: …` | einmal beim Start |
| `display: …` | beim Start (Initialisierung, Heap); Fehler und Warnungen der HAL bei Bedarf |
| `buttons: L=GPIO35 M=GPIO34 R=GPIO39 (poll 10 ms, pressed = LOW)` | einmal beim Start |
| `demo: room with <tier>, poo=<n>, lamp=<on\|off>, day (set up in <µs> us)` | einmal beim Start der Demo |
| `button <L\|M\|R> (GPIO<n>): pet=<tier> (set up in <µs> us)`, `…: poo=<n>`, `…: lamp=<on\|off>` | je Tastendruck, eine Zeile |
| `alive #<n> visu=off heap=<frei>` | jede Sekunde, solange die Anzeige nicht läuft (Display ausgefallen) |
| `alive #<n> pet=<tier> poo=<n> lamp=<on\|off> frames=<n> max_frame_us=<µs> heap=<frei>` | jede Sekunde, solange die Demo läuft |

In der Sekundenzeile zählt `frames` die Takte der letzten Sekunde, in denen
`visu::tick` Pixel gesendet hat, und `max_frame_us` ist der längste Takt
(Zeichnen und Senden). Danach setzt die Zeile beide Werte zurück. `set up in` bei
einem Tierwechsel ist die Dauer, das neue Tier zu erzeugen; sie hängt von der Art ab.

## Speicher

Die Visualisierung liegt im statischen RAM (`visu`-Zustand mit Szene und Tier,
[[arch_visu#Speicher]]); die beiden RGB565-Streifenpuffer des Displays (je
11200 Byte) kommen aus dem DMA-fähigen Heap ([[arch_display#DMA-Puffer]]). Der
Speicherbericht und die `heap=`-Werte der Sekundenzeile machen sichtbar, ob der
Heap über den Betrieb stabil bleibt.

## Fachtests

Der Scheduler, die Entprellung der Tasten und die Panel-Geometrie haben Fachtests
in `//tools/fw:test` (`bz run //tools/fw:test`, [[howto_build_flash#Fachtests ausführen]]).
`src/app.*`, `src/visu` und `src/hal/*` (außer `panel.h`) sind nicht in Fachtests;
sie prüft der Nutzer am Gerät.
