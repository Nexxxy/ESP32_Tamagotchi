---
type: arch
topic: system
status: aktuell
---

# Architektur: Firmware-Gerüst

Wie die Firmware am Gerät verdrahtet ist: Einstieg, Hauptschleife, Scheduler,
Warten, Speicherbericht, Zeit, serielle Befehle, Tasten und der Spielablauf (Ei
wählen, Zimmer) samt seinem Log. Ist-Stand, datumsfrei. Die Zustandsmaschine des
Spiels steht in [[spec_state_machine]]. Das Display steht in [[arch_display]], die
Visualisierung in [[arch_visu]] (Vertrag [[spec_visu]]); die Uhrzeit in
[[arch_worldtime]] (Vertrag [[spec_worldtime]]), das WLAN in [[arch_wlan]]; der
Vertrag des Scheduler in
[[spec_sched]], das Bauen und Flashen in [[arch_build_firmware]] und
[[howto_build_flash]], die Prüfung des Spielablaufs am Gerät in
[[howto_build_flash#Spielablauf am Gerät prüfen]]; das Warum in [[decisions]], was noch
kommt, in [[todo]].

## Schichten

```text
src/main.cpp        setup(): app::boot();  loop(): app::run()
src/app.*           Verdrahtung: Serial, Logger, Speicherbericht, Display, Zeit, Befehle, Timer, Tasten, Spielablauf
src/timekeeping.*   Verdrahtung der Zeit-Lib: Quellen, Abgleich-Timer, Log (ESP32)
src/commands.*      serielle Befehle (ESP32)
src/core/sched/     Scheduler (plattformneutral, Zeitquelle von außen)
src/core/input/     Entprellung einer Taste, Halte-Erkenner für eine Tastenkombination, virtuelle Tasten und Tastenbefehl-Parser (plattformneutral, nur Header)
src/core/cmdline/   Zeilenleser und Wort-Zerleger für Befehle (plattformneutral)
src/core/pet/       Pet-Modell: Art, Stufe, Zustand, Übersetzer auf die Bild-ID (plattformneutral)
src/core/ui/        Ring-Menü und Screen-Maschine (plattformneutral)
src/visu/           Schnittstelle zur Anzeige (plattformneutral), bindet libs/LUXEL ein
src/hal/            power (Warten), display (ST7789), buttons (GPIO), wlan (WLAN-Station), system (NVS, Boot-Zähler, Reset)   - die Stellen mit FreeRTOS/IDF
src/hal/panel.h     Panel-Geometrie (plattformneutral, nur Header)
libs/LUXEL/         Grafik-Bibliothek (eigener Code, Grafik-Entwickler)
libs/WorldTime/     Zeit-Lib (eigener Code): Kern plattformneutral, Adapter für den ESP32
h/app_config.h      Baudrate, Pins von Display, Tasten und RTC, Werte des Displays, Zeit und WLAN
```

`src/core/sched`, `src/core/input`, `src/core/cmdline`, `src/core/pet`,
`src/core/ui`, `src/visu`, `src/hal/panel.h`, `libs/LUXEL` und der Kern von
`libs/WorldTime` enthalten weder
Arduino- noch IDF-Header und bauen auch als PC-Programm (Tests);
`src/app.*`, `src/timekeeping.*`, `src/commands.*` und `src/hal/*` (außer
`panel.h`) sowie die Adapter von `libs/WorldTime` (`:esp32`) gibt es nur für den
ESP32 (`target_compatible_with`).

**Schichtungsregel:** FreeRTOS und IDF ruft nur `src/hal` (und die ESP32-Adapter der
Libs). `src/timekeeping.*` und `src/commands.*` halten sich daran: Reset-Grund, Boot-Zähler,
NVS und Neustart kommen vom Modul `sys` ([[#System-Modul]]). Bekannte Ausnahme ist
`src/app.cpp`: Es ruft für die Zeit des Scheduler `esp_timer_get_time` und in
`reportMemory` die Heap-Abfragen (`esp_get_free_heap_size`, `heap_caps_*`) und die
Linker-Symbole direkt; Aufräumen steht in [[todo]].

| Pfad | Inhalt |
|---|---|
| `src/main.cpp` | Arduino-Einstieg: `setup()` ruft `app::boot()`, `loop()` ruft `app::run()` |
| `src/app.h`, `app.cpp` | `boot`, `run`, `scheduler()`, `displayReady()`; hält den einen `sched::Scheduler`, das `display::Display`, das Tier (`pet::Pet`) und die Screen-Maschine (`ui::Machine`); Speicherbericht, Timer, Tasten und Spielablauf |
| `src/hal/power.h`, `power.cpp` | `power::idle(ms)`: Warten bis zur nächsten Fälligkeit |
| `src/hal/display.h`, `display.cpp` | Display-HAL, implementiert `luxel::SceneOutput` ([[arch_display]]) |
| `src/hal/panel.h` | Größe und runde Ecken des Bildes ([[spec_visu#Panel-Geometrie]]) |
| `src/hal/buttons.h`, `buttons.cpp` | Tasten L, M, R: GPIO einlesen, entprellen, Druck melden und Haltezustand (`held`) liefern; `injectPress`/`injectHold` für virtuelle Tasten ([[#Tasten]]) |
| `src/hal/wlan.h`, `wlan.cpp` | WLAN-Station auf Anfrage von `src/timekeeping`, eigene API `wlan::Link` ohne Lib-Schnittstelle ([[arch_wlan]]) |
| `src/hal/system.h`, `system.cpp` | System-Modul `sys`: `init`, `nvsReady`, `bootId`, `resetReason`, `resetReasonName`, `restart` ([[#System-Modul]]) |
| `src/timekeeping.h`, `timekeeping.cpp` | `timekeeping::init`, `clock`, `describe`, `logStatus`, `setRtcFromNtp`: setzt die Quellen der Zeit-Lib ein, hält für NTP die WLAN-Verbindung (anfordern, freigeben), Abgleich-Timer, Log ([[arch_worldtime]]) |
| `src/commands.h`, `commands.cpp` | `commands::init`: Timer „serial“, Befehle samt Tastenbefehlen ([[#Konsole]]) |
| `src/core/cmdline/cmdline.h`, `cmdline.cpp` | `cmdline::LineReader` (Zeilenleser) und `splitWords`, `equals` |
| `src/core/input/debounce.h` | `input::Debouncer`: Entprellung einer Taste |
| `src/core/input/hold.h` | `input::HoldDetector`: meldet einmal je Griff, wenn eine Tastenkombination lange genug gehalten wird ([[spec_state_machine#Halte-Erkenner]]) |
| `src/core/input/virtual_buttons.h` | `input::VirtualButtons` (Druck und Halten, die die Konsole einspeist) und `input::parseButtonCommand` (Tastenbefehl-Parser, [[spec_state_machine#Virtuelle Tasten]]) |
| `src/core/pet/pet.h`, `pet.cpp` | `pet::Pet`, `Species`, `Stage`, `State`, Übersetzer `imageId` ([[spec_state_machine#Pet-Zustände]]) |
| `src/core/ui/ring_menu.h`, `machine.h`, `machine.cpp` | `ui::RingMenu`, `ui::Machine` mit `Screen`, `Event`, `Result` ([[spec_state_machine#Screen-Maschine]]) |
| `src/visu/image_id.h`, `image_id.cpp` | flache Bild-ID `visu::ImageId` ([[spec_state_machine#Bild-ID und Übersetzer]]) |
| `src/core/sched/sched.h`, `sched.cpp` | Scheduler „MicroTimerLib 2“ ([[spec_sched]]) |
| `src/visu/visu.h`, `visu.cpp` | Schnittstelle des Spiels zur Anzeige ([[arch_visu]]) |
| `h/app_config.h` | `APP_SERIAL_BAUD`, `APP_DISPLAY_*` (Pins, Takt, Größe, Zeilen-Offset, Farbreihenfolge, Invertierung), `APP_BUTTON_PIN_L/M/R`, `APP_RTC_*` (Pins, Adresse, I²C-Port, Takt, Zeitlimit, Prüfintervall), `APP_TIME_SYNC_HOUR`/`_MINUTE`/`_INTERVAL_S`, `APP_TIME_JUMP_THRESHOLD_S`, `APP_NTP_*`, `APP_WLAN_*` ([[arch_worldtime]], [[arch_wlan]]) |

Bauziele: `//src:app` (`cc_library`, `-std=gnu++17`) hängt an `//src/core/sched`,
`//src/core/cmdline`, `//src/core/input`, `//src/core/pet`, `//src/core/ui`,
`//src/core/balance` (Standardwerte des Balancings), `//src/visu`, `//src/visu:image_id`,
`//src/hal`, `//libs/WorldTime` (mit `:esp32`),
`//h:headers`, `@local_config//:config` (WLAN-Einstellung, [[arch_wlan#Einstellung WLAN ein oder aus]]),
dem Arduino-Core und dem Logger;
`//src/hal` ist eine `cc_library` nur für den ESP32 und hängt an `//libs/LUXEL`
(wegen `luxel::SceneOutput`), `//src/core/cmdline` (für die Abfrage der
WLAN-Zugangsdaten), `//src/core/input`, `@local_config//:config` und `:panel`; an der
Zeit-Lib hängt es nicht.

## Start (`app::boot`)

Reihenfolge in `setup()`:

1. `Serial.begin(APP_SERIAL_BAUD)`, dann `Log::setGlobalOutputDev(&Serial)`; das
   schreibt den Boot-Marker, an dem der debugMonitor den Boot erkennt (mit der
   Projekt-`id`, [[spec_build]]). Geloggt wird nur über NexLogMonitor, nie per
   `Serial.print`.
2. **System** (`sys::init`): NVS bereit machen und den Boot-Zähler erhöhen
   ([[#System-Modul]]).
3. **Speicherbericht** (zwei Zeilen): `heap: free=… min_free=… largest_block=…
   free_dma=…` (freier Heap, kleinster freier Heap seit dem Start, größter freier
   Block, freier DMA-fähiger Speicher) und `static ram: data=… bss=…` (Größe der
   Abschnitte aus dem Linker-Skript).
4. **Display** (`bootDisplay`): `Display::init()` räumt den Bildschirm schwarz und
   schaltet das Licht an; die Zeilen `display: init ok in … ms (280x240, rot 90,
   RGB, 40 MHz)` und `display: heap free=… free_dma=…`. Scheitert die
   Initialisierung, steht `display: init failed after … ms` als Fehler im Log und
   das Gerät läuft ohne Anzeige weiter.
5. **Zeit** (`timekeeping::init`): richtet die Zeit-Lib ein, macht den ersten
   Abgleich (`sync()`; ohne gültigen RTC folgt der NTP-Schritt, für den die Firmware
   das WLAN anfordert) und legt die Timer **„timesync“** (einmalig, auf den nächsten
   Abgleich um 02:00 `local_time` gesetzt) und **„rtcpoll“** an
   ([[arch_worldtime#Verdrahtung im Projekt]]). Der Abgleich kann blockieren (RTC-Zugriff;
   ohne gültigen RTC und mit WLAN auch Verbinden, Abfrage der Zugangsdaten und NTP,
   [[arch_wlan#Blockieren]]); das Display bleibt bis dahin schwarz.
6. **Befehle** (`commands::init`): Timer **„serial“** alle 50 ms ([[#Konsole]]).
7. **Timer „alive“**: zyklisch alle 1000 ms (wachhaltend), eine Log-Zeile je
   Sekunde ([[#Log-Zeilen]]).
8. **Tasten** (`buttons::init`) und Timer **„buttons“** alle 10 ms (wachhaltend,
   [[#Tasten]]); sie laufen unabhängig davon, ob das Display bereit ist.
9. **Spielablauf** (`gameStart`): Ist das Display bereit, bindet er die Anzeige
   (`visu::init(g_display)`), zeigt die Ei-Auswahl und legt den Timer **„frame“** an;
   sonst eine Warnung `game: display not ready, visualization not started`. Immer
   legt er den Timer **„gametick“** an ([[#Spielablauf]]).
10. **Boot fertig**: als letzte Zeile von `boot()` steht `boot: ready in <ms> ms`
    (Zeit seit dem Start in Millisekunden). Der Wortlaut ist ein fester Vertrag: Auf
    `boot: ready` wartet `guided_build.ps1` ([[howto_setup#Geführte Einrichtung und erster Build]]).

## System-Modul

`src/hal/system.*` (Namespace `sys`) bündelt die Plattformdienste, die weder Display,
Tasten, Energie noch Netz sind; andere Module rufen sie statt der IDF:

- **`init()`** läuft einmal (weitere Aufrufe tun nichts), früh in `app::boot` nach dem
  Logger; jede andere Funktion des Moduls ruft es selbst, falls es noch nicht lief. Es
  initialisiert das NVS (`nvs_flash_init`) und zählt den Boot. Das ist die einzige
  Stelle im Projekt, die das NVS initialisiert; der Arduino-Core tut es vor `setup()`
  ohnehin, dann bestätigt `init` nur. Ist der Speicher unbrauchbar (keine freien Seiten,
  neue Version), wird er gelöscht und neu angelegt.
- **`nvsReady()`**: das NVS ist initialisiert und benutzbar. Wer einen Namespace öffnet,
  fragt zuerst danach; in Gebrauch sind `system` (Schlüssel `boot`) und `wlan`
  ([[arch_wlan#Zugangsdaten]]).
- **`bootId()`**: Kennung dieses Starts, ein Zähler im NVS (Namespace `system`,
  Schlüssel `boot`), der pro Boot erhöht und geschrieben wird und nie 0 ist (0 heißt
  „unbekannt“; beim Überlauf wird 0 übersprungen). Funktioniert das NVS nicht, nimmt das
  Modul `esp_random()` (nie 0) und warnt einmal im Log; `bootIdFromNvs()` sagt, welcher
  Fall gilt. Die Zeit-Lib bekommt sie als `Config::bootId` ([[arch_worldtime#Zeiträume über einen Reset]]).
- **`resetReason()`, `resetReasonName()`**: Grund des letzten Resets als IDF-Wert und als
  Name (`ESP_RST_POWERON`, `ESP_RST_SW`, `ESP_RST_PANIC`, …; `ESP_RST_?` für einen
  unbekannten Wert); `time: …`-Zeilen tragen ihn als `reset=…`.
- **`restart()`**: Software-Reset (`esp_restart`), kehrt nicht zurück; der Aufrufer leert
  die Ausgabe zuerst (Befehl `reboot`, [[#Konsole]]).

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
| `buttons` | zyklisch | 10 ms | Tasten abfragen und entprellen, Druck und Halten als Ereignisse an die Screen-Maschine ([[#Spielablauf]]) |
| `gametick` | zyklisch | 5000 ms (`kGameTickMs`) | Spieltakt: Ereignis `Tick` an die Screen-Maschine; beim Wechsel ins Zimmer neu gestartet (`restart`) |
| `frame` | zyklisch | 50 ms | `visu::tick` mit der echten vergangenen Zeit; nur, wenn das Display bereit ist |
| `serial` | zyklisch | 50 ms | Zeichen von der seriellen Schnittstelle lesen und fertige Befehle ausführen ([[#Konsole]]) |
| `timesync` | einmalig, nach jedem Abgleich neu gesetzt | nächstes 02:00 `local_time` (`APP_TIME_SYNC_HOUR`/`_MINUTE`); ohne `world_time` `APP_TIME_SYNC_INTERVAL_S` (24 h) ab jetzt | Zeit abgleichen, ohne Abfrage der WLAN-Zugangsdaten ([[arch_worldtime#Termin des nächsten Abgleichs]]) |
| `rtcpoll` | zyklisch | `APP_RTC_PROBE_INTERVAL_S` (60 s) | einen fehlenden RTC prüfen, bei Antwort sofort abgleichen |

Alle außer `timesync` und `rtcpoll` sind wachhaltend (`wakes`). Der Scheduler läuft auf
`esp_time` (monoton), nicht auf der Weltzeit der Zeit-Lib ([[spec_sched]]).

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
- **Ereignis:** `buttons::poll` meldet nur den Druck (Wechsel von losgelassen auf
  gedrückt, nach der Entprellung) als Bitmaske der Tasten (`buttons::mask`: L = 1,
  M = 2, R = 4). Kein Loslassen, keine Wiederholung.
- **Haltezustand:** `buttons::held()` liefert den entprellten Zustand aller Tasten
  als Maske (gesetzt, solange die Taste gehalten wird; gültig ab dem letzten
  `poll`). Daraus macht `input::HoldDetector` (`src/core/input/hold.h`) das
  Ereignis „Kombination lange genug gehalten“ ([[spec_state_machine#Halte-Erkenner]]);
  die App füttert ihn im Timer „buttons“.
- **Virtuelle Tasten:** Die Konsole kann Tasten drücken und halten ([[#Konsole]]).
  `buttons::injectPress(mask)` und `buttons::injectHold(mask, ms)` füttern ein
  `input::VirtualButtons` (`src/core/input/virtual_buttons.h`); `buttons::poll` ODERt
  die gemerkten Drücke in sein Ergebnis, `buttons::held()` die virtuell gehaltenen
  Tasten in den Haltezustand. Ein virtuelles Halten dauert genau `ceil(ms / kPollMs)`
  Abfragen und erzeugt keine Drücke. Die App sieht sie auf demselben Weg wie echte Tasten
  und ist unverändert. Aufruf nur aus dem Scheduler-Task, der auch `poll` ruft.

Entprellung, Halte-Erkenner, virtuelle Tasten und der Tastenbefehl-Parser sind Teil der
Fachtests ([[#Fachtests]]).

## Konsole

Die Firmware nimmt Befehle von der seriellen Schnittstelle an (Terminal oder
`dbgmon send`). Der Timer „serial“ (`src/commands.*`, alle 50 ms) liest die
vorliegenden Zeichen und füttert damit den Zeilenleser `cmdline::LineReader`
(`src/core/cmdline`, plattformneutral, ohne Heap); das Antworten läuft über das Log.

- **Zeilenleser:** CR, LF, CR LF und LF CR sind **ein** Zeilenende, auch wenn die beiden
  Zeichen in verschiedenen Abfragen ankommen (der Leser merkt sich das letzte
  Zeilenende). Backspace (0x08, 0x7F) löscht das letzte Zeichen, andere Steuerzeichen
  fallen weg. Eine Zeile hat höchstens 95 Zeichen (`kMaxLine` 96 mit Abschluss); eine
  längere wird abgeschnitten (`command: line too long, cut`). Modus `kCommand`:
  eine leere Zeile ist kein Ereignis, Leerzeichen an den Rändern entfallen; Modus
  `kPrompt` (für die Abfrage der WLAN-Zugangsdaten, [[arch_wlan#Serielle Abfrage]]):
  eine leere Zeile ist eine Antwort, Leerzeichen bleiben. `wipe()` überschreibt den
  Puffer.
- **Befehle:** `splitWords` zerlegt die Zeile in höchstens sechs Wörter; verglichen wird
  mit Groß- und Kleinschreibung.

| Befehl | Wirkung |
|---|---|
| `time` | zeigt `world_time`, `local_time`, `quality`, RTC und letzten Abgleich ([[spec_worldtime#Konsolenbefehle]]) |
| `time ntp` | stellt den RTC per NTP, mit Abfrage der WLAN-Zugangsdaten, wenn nötig ([[spec_worldtime#Konsolenbefehle]]) |
| `reboot` | Software-Reset (`esp_restart`) nach dem Leeren der seriellen Ausgabe |
| `panic` | absichtlicher Absturz (`abort()`), mit Warnung im Log |
| `>L`, `>M`, `>R` | virtueller Tastendruck (`command: press R`), derselbe Weg wie eine echte Taste ([[#Tasten]]) |
| `>L+R 5s`, `>M 6s` | virtuelles Halten (`command: hold L+R 5000 ms`); Syntax: [[spec_state_machine#Virtuelle Tasten]] |
| `help` | `commands: time \| time ntp \| reboot \| panic \| >L >M >R \| >L+R 5s \| help` |

Zeilen, die mit `>` beginnen, gehen vor der Zerlegung in Wörter an den Tastenbefehl-Parser
(`input::parseButtonCommand`); ein Syntaxfehler gibt `command: usage: >L | >M | >R | >L+R 5s`
als Warnung aus.

`reboot` und `panic` lösen Resets aus, um zu prüfen, was sie überstehen (z. B. die
Zeit, [[arch_worldtime]]). Ein unbekannter Befehl wird **ohne Inhalt** geloggt
(`command: unknown (<n> chars)`) und danach folgt die Hilfe; ein versehentlich als
Befehl eingegebenes Passwort steht so weder im Log noch bleibt es im Speicher: Der
Puffer wird nach jedem Befehl überschrieben.

## Spielablauf

Die Firmware fährt die Vorführung „PoC 1“: Ei wählen, Zimmer, das Tier durchläuft
alle Stufen und Zustände, Reset. Zustände, Ereignisse und Verhalten stehen in
[[spec_state_machine]]; `src/app.cpp` verdrahtet nur und enthält keine Spiellogik. Es
hält ein `pet::Pet` und darauf eine `ui::Machine`, macht aus Tasten und Timern
`ui::Event` und ruft `handle()`. Nur bei einem `Result` mit Wirkung (`any()`)
schreibt es genau eine `ui:`-Zeile, zeigt den Zustand über `visu` und, beim
Wechsel ins Zimmer, startet es den Spieltakt neu.

| Quelle | Ereignis |
|---|---|
| Timer „buttons“ (10 ms): Druck | `L`, `M`, `R` (bei mehreren gleichzeitig in dieser Reihenfolge) |
| Timer „buttons“: `HoldDetector(L \| R, 5000 ms)` über `buttons::held()` | `HoldLR` |
| Timer „gametick“ (5 s) | `Tick` |

Druck und Halten kommen aus echten oder virtuellen Tasten ([[#Tasten]]); die App unterscheidet
sie nicht.

Der erste Schritt des Tieres kommt 5 s nach der Ei-Wahl, weil „gametick“ beim Eintritt
ins Zimmer neu startet.

**Anzeige** (`showState`, nur mit Display):

- Ei-Auswahl: `visu::setPet` mit der Art unter dem Cursor und `showEgg(Art, Select)`.
- Zimmer: `visu::setPet` (Art und Seed), `setFacing(Right)`, `showPetImage(imageId(pet))`.
  Passt die Bild-ID nicht zur gesetzten Art, loggt die App eine Warnung
  (`game: picture … does not fit the pet`).
- Debug-Text (`showText`): der Name des Screens in der Ei-Auswahl, im Zimmer der Name
  der Bild-ID (`CAT_BABY_NORMAL`); so ist jeder Schritt am Gerät prüfbar.
- Seeds der drei Tiere: Katze 1234, Hund 4321, Eule 2468.
- Zimmer: Lampe an, keine Häufchen. Das Fenster zeigt die Sonne von
  `schlaf.schonzeit_bis` bis vor `schlaf.schonzeit_ab` nach `local_time` (die
  Standardwerte des Balancings aus `//src/core/balance`, ein `static_assert` prüft
  sie), sonst den Mond; ohne gültige Weltzeit ist es Tag. Der Timer „alive“
  prüft das Fenster einmal je Sekunde und meldet einen Wechsel
  (`game: window -> day|night`).

Der Timer „frame“ (50 ms) ruft `visu::tick` mit der echten vergangenen Zeit seit
dem letzten Lauf; dabei misst er die Dauer jedes Takts (`max_frame_us`) und zählt
die Takte, in denen Pixel gesendet wurden (`frames`). Die Tasten und der Spieltakt
arbeiten ab dem Boot auch ohne Display; dann fehlt nur die Anzeige.

## Log-Zeilen

Alle Zeilen laufen über NexLogMonitor; der debugMonitor speichert sie mit Level und
Board-Zeitstempel (Abfrage: [[howto_build_flash#Spielablauf am Gerät prüfen]]).

| Zeile | Wann |
|---|---|
| `heap: …`, `static ram: …` | einmal beim Start |
| `boot: ready in <ms> ms` | einmal, als letzte Zeile des Starts (Vertrag „Boot fertig“) |
| `sys: …` (warn) | nur bei Problemen des NVS: Speicher unbrauchbar und gelöscht, Initialisierung gescheitert, Boot-Zähler nicht verfügbar |
| `display: …` | beim Start (Initialisierung, Heap); Fehler und Warnungen der HAL bei Bedarf |
| `time: …` | beim Start (mit `reset=` und `boot_id=`), bei den Abgleichen samt Termin des nächsten, bei Ereignissen der Zeit-Lib und für den Befehl `time` ([[arch_worldtime#Verdrahtung im Projekt]]) |
| `WLAN: …` | nur während einer Verbindung oder Abfrage ([[arch_wlan]]) |
| `command: …` | Befehle der Konsole ([[#Konsole]]) |
| `buttons: L=GPIO35 M=GPIO34 R=GPIO39 (poll 10 ms, pressed = LOW)` | einmal beim Start |
| `game: PoC 1 started, screen=<screen>` | einmal beim Start des Spielablaufs |
| `game: display not ready, visualization not started` (warn) | Display nicht bereit; der Spielablauf läuft ohne Anzeige |
| `game: window -> day\|night` | beim Wechsel des Fensters (Tag, Nacht) |
| `game: picture <ID> does not fit the pet` (warn) | Bild-ID und gesetzte Art passen nicht zusammen |
| `ui: <L\|M\|R> -> <screen>` bzw. `… -> ROOM pet=<ID>` | ein Druck mit Wirkung (Ei-Auswahl: Cursor bewegt, Ei gewählt) |
| `ui: tick pet=<ID> (<PET_…>)` | ein Schritt des Tieres |
| `ui: L+R 5s -> <screen> (reset)` | Reset aus dem Geist (oder Engel) zurück zur Ei-Auswahl |
| `ui: <Ereignis> ignored in <screen>` (debug) | ein Ereignis ohne Wirkung (außer dem Spieltakt in der Ei-Auswahl) |
| `alive #<n> visu=off screen=<screen> pet=<ID\|-> heap=<frei> utc=<UTC> local=<Ortszeit> tq=<quality>` | jede Sekunde, solange die Anzeige nicht läuft (Display ausgefallen) |
| `alive #<n> screen=<screen> pet=<ID\|-> frames=<n> max_frame_us=<µs> heap=<frei> utc=<UTC> local=<Ortszeit> tq=<quality>` | jede Sekunde, solange die Anzeige läuft |

`<screen>` ist `EGG_CAT`, `EGG_DOG`, `EGG_OWL` oder `ROOM`, `<ID>` der Name der
Bild-ID (`CAT_BABY_NORMAL`, [[spec_state_machine#Bild-ID und Übersetzer]]); ohne Tier
steht `-`. In der Sekundenzeile zählt `frames` die Takte der letzten Sekunde, in
denen `visu::tick` Pixel gesendet hat, und `max_frame_us` ist der längste Takt
(Zeichnen und Senden). Danach setzt die Zeile beide Werte zurück.
`utc`, `local` und `tq` (Qualität der Zeit: `rtc`, `ntp`, `retained`, `none`) kommen aus
der Zeit-Lib; ohne Weltzeit stehen `-` statt der Zeiten.

## Speicher

Die Visualisierung liegt im statischen RAM (`visu`-Zustand mit Szene und Tier,
[[arch_visu#Speicher]]); die beiden RGB565-Streifenpuffer des Displays (je
11200 Byte) kommen aus dem DMA-fähigen Heap ([[arch_display#DMA-Puffer]]). Der
Speicherbericht und die `heap=`-Werte der Sekundenzeile machen sichtbar, ob der
Heap über den Betrieb stabil bleibt.

## Fachtests

Der Scheduler, die Entprellung, der Halte-Erkenner, die virtuellen Tasten samt
Tastenbefehl-Parser, die Panel-Geometrie, der Zeilenleser der Konsole, der Kern der Zeit-Lib
([[spec_worldtime]]), die Bild-ID und das Pet-Modell sowie Ring-Menü und
Screen-Maschine ([[spec_state_machine]]) haben Fachtests in
`//tools/fw:test` (`bz run //tools/fw:test`, [[howto_build_flash#Fachtests ausführen]]).
`src/app.*`, `src/timekeeping.*`, `src/commands.*`, `src/visu` (außer der Bild-ID)
und `src/hal/*` (außer `panel.h`) sowie die ESP32-Adapter der Zeit-Lib sind nicht in Fachtests;
sie prüft der Nutzer am Gerät, den Spielablauf auch automatisch mit `tools/ps/test-poc1.ps1`
([[howto_build_flash#Spielablauf am Gerät prüfen]]).
