---
type: arch
topic: system
status: aktuell
---

# Architektur: Firmware-Gerüst

Wie die Firmware am Gerät verdrahtet ist: Einstieg, Hauptschleife, Scheduler,
Warten, Speicherbericht, Zeit, serielle Befehle, Tasten und das Log. Der Spielablauf
(Ei wählen, Zimmer, Menü, Status; der Spielkern mit Spielzeit; Anzeige; Ruhezustand mit
Light Sleep) steht in [[arch_spielablauf]].
Ist-Stand, datumsfrei. Die Zustandsmaschine des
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
src/app.*           Verdrahtung: Serial, Logger, Speicherbericht, Display, Zeit, Befehle, Timer, Tasten, Screens
src/gameplay.*      der Spielkern am Gerät: Konsole, Spieluhr, Timer „gameminute“ und „overlay“, Bild aus dem Kern (plattformneutral über src/platform)
src/timekeeping.*   Verdrahtung der Zeit-Lib: Quellen, Abgleich-Timer, Log (plattformneutral über src/platform)
src/commands.*      serielle Befehle der Firmware, Gastgeber der Spiel-Konsole (plattformneutral über src/platform)
src/platform/       Plattform-Naht platform.h: Zeit, Speicherzahlen, Konsole, Zufall, Zeitquellen; je Plattform eine Implementierung (ESP32, PC-Simulator)
src/core/sched/     Scheduler (plattformneutral, Zeitquelle von außen)
src/core/input/     Entprellung einer Taste, Einzeldruck beim Loslassen, Halte-Erkenner für eine Tastenkombination, virtuelle Tasten und Tastenbefehl-Parser (plattformneutral, nur Header)
src/core/cmdline/   Zeilenleser und Wort-Zerleger für Befehle (plattformneutral)
src/core/game/      Spielkern: Regeln und Tier (plattformneutral, bitgleich zum Simulator)
src/core/console/   Spiel-Konsole, Protokoll in PROTOCOL.md (plattformneutral, auch im Simulator)
src/core/gametime/  Spieluhr: Echtzeit mal Faktor zu ganzen Spielminuten (plattformneutral)
src/core/pet/       Pet-Modell: Art, Stufe, Zustand, Übersetzer auf die Bild-ID, Abbildung Spielkern -> Bild (plattformneutral)
src/core/ui/        Ring-Menü, Screen-Maschine als Tabelle und Abbildung einer Ablehnung auf ihr Symbol (plattformneutral)
src/visu/           Schnittstelle zur Anzeige (plattformneutral), bindet libs/LUXEL ein
src/hal/            power (Warten, Light Sleep), display (ST7789), buttons (GPIO), wlan (WLAN-Station), system (NVS, Boot-Zähler, Reset)   - die Stellen mit FreeRTOS/IDF
src/hal/panel.h     Panel-Geometrie (plattformneutral, nur Header)
libs/LUXEL/         Grafik-Bibliothek (eigener Code, Grafik-Entwickler)
libs/WorldTime/     Zeit-Lib (eigener Code): Kern plattformneutral, Adapter für den ESP32
h/app_config.h      Baudrate, Pins von Display, Tasten und RTC, Werte des Displays, Zeit und WLAN
```

`src/core/sched`, `src/core/input`, `src/core/cmdline`, `src/core/pet`,
`src/core/ui`, `src/core/game`, `src/core/console`, `src/core/gametime`, `src/visu`,
`src/hal/panel.h`, `libs/LUXEL` und der Kern von
`libs/WorldTime` enthalten weder
Arduino- noch IDF-Header und bauen auch als PC-Programm (Tests);
`src/hal/*` (außer `panel.h`), `src/platform/platform_esp32.cpp` sowie die Adapter von
`libs/WorldTime` (`:esp32`) gibt es nur für den ESP32 (`target_compatible_with`);
`src/hal/*` hat zusätzlich eine PC-Fassung in `src/hal/pc/`. `src/app.*`, `src/gameplay.*`,
`src/timekeeping.*` und `src/commands.*` binden weder Arduino- noch IDF-Header ein:
Sie bauen für den ESP32 (`//src:app`) und für den PC-Simulator (`//src:app_pc`,
[[arch_pcsim]]).

**Schichtungsregel:** FreeRTOS und IDF ruft nur `src/hal` und `src/platform`
(und die ESP32-Adapter der Libs). `src/app.cpp`, `src/timekeeping.*` und
`src/commands.*` halten sich daran: Zeit des Scheduler, Speicherzahlen, Konsole und
Zeitquellen kommen von der Plattform-Naht `platform` ([[arch_pcsim#Plattform-Naht]]),
Reset-Grund, Boot-Zähler, NVS und Neustart vom Modul `sys` ([[#System-Modul]]).

| Pfad | Inhalt |
|---|---|
| `src/main.cpp` | Arduino-Einstieg: `setup()` ruft `app::boot()`, `loop()` ruft `app::run()` |
| `src/app.h`, `app.cpp` | `boot`, `run`, `scheduler()`, `displayReady()`, `noteActivity()` (setzt die Ruhezeit zurück); hält den einen `sched::Scheduler`, das `display::Display`, das Bild-Modell des Tieres (`pet::Pet`) und die Screen-Maschine (`ui::Machine`); Speicherbericht, Timer, Tasten, Screens und Anzeige |
| `src/gameplay.h`, `gameplay.cpp` | Namespace `gameplay`: hält Balancing (Standardwerte), `tama::console::Console`, `gametime::GameClock` und die Overlays; `init`, `execute`, `startLife`, `stopLife`, `catchUp`, `act` (Aktion mit den Tasten über `Console::act`), `look` (Blick), `resultSymbol`, `setSpeed`/`speed`, `status`, `info`, `lampOn`, `poopCount`; meldet Änderungen über `Hooks` an die App ([[arch_spielablauf#Spielablauf]], [[arch_spielablauf#Aktionen mit den Tasten]]) |
| `src/hal/power.h`, `power.cpp` | `power::idle(ms)`: Warten bis zur nächsten Fälligkeit; `power::lightSleep(maxMs)`: Light Sleep bis zu einer Weckquelle, `WakeCause`, `kNoTimer` ([[arch_spielablauf#Ruhezustand und Light Sleep]]) |
| `src/hal/display.h`, `display.cpp` | Display-HAL, implementiert `luxel::SceneOutput`; `sleep()`/`wake()` ([[arch_display]]) |
| `src/platform/platform.h`, `platform_esp32.cpp` | Plattform-Naht (`platform::nowUs`, Heap-Zahlen, Konsole, Zeitquellen); ESP32-Fassung mit `esp_timer`, `heap_caps`, `Serial`, DS3231, SNTP; die PC-Fassung beschreibt [[arch_pcsim]] |
| `src/hal/panel.h` | Größe und runde Ecken des Bildes ([[spec_visu#Panel-Geometrie]]) |
| `src/hal/buttons.h`, `buttons.cpp` | Tasten L, M, R: GPIO einlesen, entprellen, Einzeldruck beim Loslassen melden und Haltezustand (`held`) liefern; `injectPress`/`injectHold` für virtuelle Tasten, `swallowPress` für den weckenden Druck ([[#Tasten]]) |
| `src/hal/wlan.h`, `wlan.cpp` | WLAN-Station auf Anfrage von `src/timekeeping`, eigene API `wlan::Link` ohne Lib-Schnittstelle ([[arch_wlan]]) |
| `src/hal/system.h`, `system.cpp` | System-Modul `sys`: `init`, `nvsReady`, `bootId`, `resetReason`, `resetReasonName`, `restart` ([[#System-Modul]]) |
| `src/timekeeping.h`, `timekeeping.cpp` | `timekeeping::init`, `clock`, `describe`, `logStatus`, `setRtcFromNtp`: setzt die Quellen der Zeit-Lib ein, hält für NTP die WLAN-Verbindung (anfordern, freigeben), Abgleich-Timer, Log ([[arch_worldtime]]) |
| `src/commands.h`, `commands.cpp` | `commands::init`: Timer „serial“; `commands::host()`: der Gastgeber (`tama::console::Host`) der Spiel-Konsole mit den Befehlen der Firmware samt Tastenbefehlen; `commands::noteUartWake` ([[#Konsole]]) |
| `src/core/cmdline/cmdline.h`, `cmdline.cpp` | `cmdline::LineReader` (Zeilenleser) und `splitWords`, `equals` |
| `src/core/input/debounce.h` | `input::Debouncer`: Entprellung einer Taste |
| `src/core/input/single_press.h` | `input::SinglePress`: macht aus dem entprellten Haltezustand der echten Tasten einen Einzeldruck beim Loslassen, ohne Druck bei einem Griff mit zweiter Taste; `swallow()` verwirft den laufenden Griff ([[#Tasten]]) |
| `src/core/input/hold.h` | `input::HoldDetector`: meldet einmal je Griff, wenn eine Tastenkombination lange genug gehalten wird ([[spec_state_machine#Halte-Erkenner]]) |
| `src/core/input/virtual_buttons.h` | `input::VirtualButtons` (Druck und Halten, die die Konsole einspeist) und `input::parseButtonCommand` (Tastenbefehl-Parser, [[spec_state_machine#Virtuelle Tasten]]) |
| `src/core/pet/pet.h`, `pet.cpp` | `pet::Pet` (Art, Stufe, Zustand, `set`), `Species`, `Stage`, `State`, Länge der Animationen `kHatchMs`/`kEvolutionMs` und der Ergebnisse `kResultMs`/`kRefuseMs`, Übersetzer `imageId` ([[spec_state_machine#Pet-Zustände]]) |
| `src/core/pet/from_game.h`, `from_game.cpp` | `pet::lookOf(Spielkern, Overlay)`: Stufe und Pet-Zustand des Bildes aus dem Zustand des Spielkerns, `Overlay`, `Look`; `pet::Room` und `pet::roomOf(Overlay)` (das Zimmer des Tieres) ([[spec_state_machine#Vom Spielkern zum Bild]], [[spec_state_machine#Zimmer des Tieres]]) |
| `src/core/gametime/gametime.h`, `gametime.cpp` | `gametime::GameClock`: Echtzeit mal Faktor zu ganzen Spielminuten (`reset`, `setFactor`, `factor`, `take`, `usToNextMinute`, `kNever`; Faktor 0 bis 1440) ([[arch_spielablauf#Spielzeit]]) |
| `src/core/game/`, `src/core/console/` | Spielkern (`tama::game`) und Spiel-Konsole (`tama::console::Console`), dieselben Quellen wie im Simulator ([[arch_sim]], [[arch_sim_konsole]]); `Console::act(Action, …)` ist der gemeinsame Weg für den Konsolenbefehl `act` und die Tasten (`ActResult`, `Refusal`) |
| `src/core/ui/ring_menu.h`, `machine.h`, `machine.cpp` | `ui::RingMenu`, `ui::Machine` mit `Screen`, `Event`, `MenuItem`, `Result` und der Tabelle der Übergänge ([[spec_state_machine#Screen-Maschine]]) |
| `src/core/ui/refusal.h` | `ui::refusalView(Refusal, cause)`: ob eine Ablehnung ein Ergebnis-Bild bekommt und welches Symbol ihren Grund zeigt ([[arch_spielablauf#Aktionen mit den Tasten]]) |
| `src/visu/symbol.h` | `visu::Symbol`, ohne LUXEL-Abhängigkeit ([[arch_visu]]) |
| `src/visu/image_id.h`, `image_id.cpp` | flache Bild-ID `visu::ImageId`: Tierbilder, Icons, Menü-Einträge ([[spec_state_machine#Bild-ID und Übersetzer]]) |
| `src/core/sched/sched.h`, `sched.cpp` | Scheduler „MicroTimerLib 2“ ([[spec_sched]]) |
| `src/visu/visu.h`, `visu.cpp` | Schnittstelle des Spiels zur Anzeige ([[arch_visu]]) |
| `h/app_config.h` | `APP_SERIAL_BAUD`, `APP_DISPLAY_*` (Pins, Takt, Größe, Zeilen-Offset, Farbreihenfolge, Invertierung), `APP_BUTTON_PIN_L/M/R`, `APP_IDLE_TIMEOUT_S` (Ruhezeit, [[arch_spielablauf#Ruhezustand und Light Sleep]]), `APP_GAME_START_CLOCK` (Startuhrzeit der Spieluhr als Minute des Tages, Standard 600 = 10:00; -1 = `local_time`) und `APP_GAME_SEED` (Seed eines Lebens, Standard 1; -1 = `esp_random`) ([[arch_spielablauf#Spielzeit]]), `APP_RTC_*` (Pins, Adresse, I²C-Port, Takt, Zeitlimit, Prüfintervall), `APP_TIME_SYNC_HOUR`/`_MINUTE`/`_INTERVAL_S`, `APP_TIME_JUMP_THRESHOLD_S`, `APP_NTP_*`, `APP_WLAN_*` ([[arch_worldtime]], [[arch_wlan]]) |

Bauziele: `//src:app` (`cc_library`, `-std=gnu++17`) hängt an `//src/core/sched`,
`//src/core/cmdline`, `//src/core/input`, `//src/core/pet`, `//src/core/pet:from_game`,
`//src/core/ui`, `//src/core/game`, `//src/core/console`, `//src/core/gametime`,
`//src/core/balance` (Standardwerte des Balancings), `//src/visu`, `//src/visu:image_id`,
`//src/hal`, `//src/platform:platform_esp32`, `//libs/WorldTime`,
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
6. **Spielkern** (`gameplay::init`): die Spiel-Konsole bekommt den Ereignisstrom, die
   Spieluhr den Faktor 1 ([[arch_spielablauf#Spielzeit]]). Es gibt noch kein Leben; das beginnt mit der
   Ei-Auswahl oder einem Konsolenbefehl `start`. Vor der ersten seriellen Zeile.
   **Befehle** (`commands::init`): Timer **„serial“** alle 50 ms ([[#Konsole]]).
7. **Timer „alive“**: zyklisch alle 1000 ms (weckt nicht aus dem Light Sleep), eine
   Log-Zeile je Sekunde ([[#Log-Zeilen]]).
8. **Tasten** (`buttons::init`) und Timer **„buttons“** alle 10 ms (weckt nicht,
   [[#Tasten]]); sie laufen unabhängig davon, ob das Display bereit ist.
9. **Spielablauf** (`gameStart`): Ist das Display bereit, bindet er die Anzeige
   (`visu::init(g_display)`), zeigt die Ei-Auswahl und legt den Timer **„frame“** an;
   sonst eine Warnung `game: display not ready, visualization not started`. Immer
   startet er die Ruhezeit (Timer **„idle“**, [[arch_spielablauf#Ruhezustand und Light Sleep]]) und
   loggt `game: PoC 3 started, …` ([[#Log-Zeilen]]); der Timer **„gameminute“** entsteht
   erst mit dem Leben ([[arch_spielablauf#Spielablauf]]).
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
g_sched.run();                                  // fällige Timer ausführen
if (Screen == DisplayOff)
    sleepStep();                                // Light Sleep bis zu einer Weckquelle
else
    power::idle(g_sched.nextWakeMs());          // bis zur nächsten Fälligkeit warten
```

`power::idle(ms)` begrenzt die Wartezeit auf `kMaxIdleMs` (100 ms), damit die
Schleife auch ohne anstehenden Timer ansprechbar bleibt. Es wartet mit
`vTaskDelay`; entspricht die Zeit weniger als einem RTOS-Tick, gibt es nur
`taskYIELD()` ab. Der Prozessor ruht dabei, schläft aber nicht. Wach zählen alle
Timer; der Parameter `wakes` der Timer wirkt nur im Light Sleep
([[arch_spielablauf#Ruhezustand und Light Sleep]]).

Eine Bildausgabe in `main` gibt es nicht; gezeichnet wird im Timer „frame“, der sich nach
`visu::nextTickMs()` richtet ([[arch_visu#Takt]]).

## Timer

Ein Scheduler (`app::scheduler()`) mit der Zeitquelle `platform::nowUs`
(am Gerät `esp_timer_get_time`, Mikrosekunden seit dem Start) läuft im Arduino-Loop-Task. Die Timer der Firmware:

| Name | Art | Takt | Zweck |
|---|---|---|---|
| `alive` | zyklisch | 1000 ms | eine Log-Zeile je Sekunde |
| `buttons` | zyklisch | 10 ms | Tasten abfragen und entprellen, Druck und Halten als Ereignisse an die Screen-Maschine; jeder Druck und jedes Halten setzt „idle“ zurück ([[arch_spielablauf#Spielablauf]]) |
| `gameminute` | einmalig, nach jedem Lauf neu gesetzt | bis zur nächsten vollen Spielminute der Spieluhr (`usToNextMinute`) | die fälligen Spielminuten im Kern rechnen und das Ergebnis zeigen ([[arch_spielablauf#Spielzeit]]); läuft auch in Menü und Status-Ansicht; entsteht mit dem Leben, entfällt bei Faktor 0, am Ende und beim Reset; weckt nicht |
| `overlay` | einmalig | `pet::kHatchMs` bzw. `kEvolutionMs` (2100 ms) nach einem Stufenwechsel; `kResultMs` (5000 ms) bzw. `kRefuseMs` (2000 ms) nach einer Aktion mit den Tasten, gerechnet ab der Ankunft des Tieres im Zimmer der Aktion (`gameplay::petArrived()`), nicht ab der Aktion | die Animation Schlüpfen bzw. Entwicklung oder das Ergebnis endet, das Bild folgt wieder dem Kern und das Tier geht nach `Home` ([[arch_spielablauf#Aktionen mit den Tasten]]); weckt nicht |
| `idle` | einmalig, bei jedem Druck und jeder seriellen Zeile neu gesetzt | `APP_IDLE_TIMEOUT_S` (`kIdleTimeoutMs`) | Ereignis `IdleTimeout` an die Screen-Maschine ([[arch_spielablauf#Ruhezustand und Light Sleep]]); angehalten, solange das Display aus ist |
| `frame` | einmalig, nach jedem Schritt auf `visu::nextTickMs()` neu gesetzt; `kickFrame()` setzt ihn bei jeder Änderung der Anzeige auf 0 ms | wenn `visu` es verlangt (höchstens 250 ms Abstand) | `visu::tick` mit der echten vergangenen Zeit; danach die Ankunftsprüfung (`gameplay::petArrived()`, sobald `visu` nicht mehr unterwegs ist und `current_room` zeigt) und die zurückgehaltene Häufchen-Änderung; nach dem Wecken schaltet das erste Bild das Licht ein; nur, wenn das Display bereit ist und nicht, solange es aus ist ([[arch_visu#Takt]], [[arch_spielablauf#Zimmer des Tieres]]) |
| `serial` | zyklisch | 50 ms | Zeichen von der seriellen Schnittstelle lesen und fertige Befehle ausführen ([[#Konsole]]) |
| `timesync` | einmalig, nach jedem Abgleich neu gesetzt | nächstes 02:00 `local_time` (`APP_TIME_SYNC_HOUR`/`_MINUTE`); ohne `world_time` `APP_TIME_SYNC_INTERVAL_S` (24 h) ab jetzt | Zeit abgleichen, ohne Abfrage der WLAN-Zugangsdaten ([[arch_worldtime#Termin des nächsten Abgleichs]]) |
| `rtcpoll` | zyklisch | `APP_RTC_PROBE_INTERVAL_S` (60 s) | einen fehlenden RTC prüfen, bei Antwort sofort abgleichen |
| `wakecheck` | einmalig, beim Wecken des Displays | 1000 ms | Diagnose: Pin-Pegel, Pad- und SPI-Register des Panels loggen ([[arch_display#Diagnose des dunklen Displays]]); weckt nicht |

Nur `timesync` ist ein weckender Timer (`wakes`): Er weckt das Gerät aus dem Light
Sleep, alle anderen nicht. Der Scheduler läuft auf `esp_time` (monoton), nicht auf der
Weltzeit der Zeit-Lib ([[spec_sched]]).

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
- **Ereignis:** `buttons::poll` meldet einen **Einzeldruck beim Loslassen** der Taste, gleich
  wie lang sie gehalten war (`input::SinglePress`, `src/core/input/single_press.h`), als
  Bitmaske der Tasten (`buttons::mask`: L = 1, M = 2, R = 4). Ein Griff dauert vom ersten
  Niederdrücken bis alle Tasten oben sind; war dabei irgendwann eine zweite Taste unten
  (L+R für den Reset oder das versteckte Menü), gibt der Griff keinen Einzeldruck. Keine
  Wiederholung. Eine beim Start gehaltene Taste zählt nicht.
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
  und ist unverändert; ein virtueller Druck zählt sofort (kein Loslassen). Aufruf nur aus
  dem Scheduler-Task, der auch `poll` ruft.
- **Weckender Druck:** Im Light Sleep wecken die drei Pins das Gerät
  ([[arch_spielablauf#Ruhezustand und Light Sleep]]). Der Druck, der geweckt hat, soll nur wecken:
  `buttons::swallowPress()` (`SinglePress::swallow`) lässt `poll` keinen echten Druck melden,
  bis alle echten Tasten wieder losgelassen sind, also auch nicht beim Loslassen der
  weckenden Taste (virtuelle Drücke zählen weiter). Als Blick des Spielers zählt der
  weckende Druck trotzdem ([[arch_spielablauf#Aktionen mit den Tasten]]).

Entprellung, Einzeldruck beim Loslassen, Halte-Erkenner, virtuelle Tasten und der Tastenbefehl-Parser sind Teil der
Fachtests ([[#Fachtests]]).

## Konsole

Die Firmware nimmt Befehle von der seriellen Schnittstelle an (Terminal oder
`dbgmon send`). Der Timer „serial“ (`src/commands.*`, alle 50 ms) liest die
vorliegenden Zeichen und füttert damit den Zeilenleser `cmdline::LineReader`
(`src/core/cmdline`, plattformneutral, ohne Heap). Jede fertige Zeile setzt die Ruhezeit
zurück (`app::noteActivity`) und geht **zuerst an die Spiel-Konsole**
(`gameplay::execute` → `tama::console::Console`, Protokoll `src/core/console/PROTOCOL.md`).
Die Konsole zerlegt die Zeile selbst, führt ihre Befehle aus (Spiel, Werte, Aktionen, Spielzeit)
und gibt, was sie nicht kennt, an den Gastgeber `commands::host()` (`Host::command`). Jede
Antwortzeile der Konsole (`> ok …`, `> err …`, Ereignisse `#evt …`) schreibt die Firmware als
Info-Zeile ins Log; die Ereignisse sind am Gerät von Anfang an an.

- **Zeilenleser:** CR, LF, CR LF und LF CR sind **ein** Zeilenende, auch wenn die beiden
  Zeichen in verschiedenen Abfragen ankommen (der Leser merkt sich das letzte
  Zeilenende). Backspace (0x08, 0x7F) löscht das letzte Zeichen, andere Steuerzeichen
  fallen weg. Eine Zeile hat höchstens 95 Zeichen (`kMaxLine` 96 mit Abschluss); eine
  längere wird abgeschnitten (`command: line too long, cut`). Modus `kCommand`:
  eine leere Zeile ist kein Ereignis, Leerzeichen an den Rändern entfallen; Modus
  `kPrompt` (für die Abfrage der WLAN-Zugangsdaten, [[arch_wlan#Serielle Abfrage]]):
  eine leere Zeile ist eine Antwort, Leerzeichen bleiben. `wipe()` überschreibt den
  Puffer.
- **Befehle der Konsole** (Auswahl; vollständig: `help` am Gerät und `PROTOCOL.md`): `start`,
  `reset`, `get`, `set`, `act <aktion>` (Pflege über die Konsole, derselbe Weg wie die Tasten
  (`Console::act`), wirkt auf Werte und Bild),
  `time` (Spielzeit der Konsole), `time run <dauer>`, `time warp <dauer>` (Spielminuten ohne
  Wartezeit; `esp_time` und `world_time` bleiben unberührt), `fmt`, `evt`, `state`, `info`,
  `help`. Verglichen wird mit Groß- und Kleinschreibung.
- **Befehle der Firmware** (`FirmwareHost`, nur am Gerät; `help` hängt sie an den Block der
  Konsole):

| Befehl | Wirkung |
|---|---|
| `time world` | zeigt `world_time`, `local_time`, `quality`, RTC und letzten Abgleich ([[spec_worldtime#Konsolenbefehle]]) |
| `time ntp` | stellt den RTC per NTP, mit Abfrage der WLAN-Zugangsdaten, wenn nötig ([[spec_worldtime#Konsolenbefehle]]) |
| `time speed [n]` | Spielgeschwindigkeit 0 bis 1440 (0 hält die Spielzeit an, 1 ist Echtzeit); ohne `n` wird sie angezeigt; Antwort `> ok speed=<n>`, Log `game: speed=<n>` ([[arch_spielablauf#Spielzeit]]) |
| `room [playroom\|kitchen\|home\|utility\|bathroom\|sickroom\|auto]` | Debug: zeigt das Tier in einem Zimmer, unabhängig vom Spiel (Wege zwischen den Zimmern testen). Das gesetzte Zimmer überdeckt `current_room` bis `room auto`; ein Ergebnis des Spiels wartet dann auf keinen Weg. Antwort `> ok room=<name\|auto> current_room=<Spiel> shown=<gezeichnet> in_transit=<0\|1>`; ohne Argument nur die Antwort |
| `disp [bl 0\|1 \| fill w\|k\|r\|g\|b \| reinit \| oe \| spi]` | Display-Diagnose ([[arch_display#Diagnose des dunklen Displays]]). Ohne Argument: Pins, Pad-Register und SPI3-Zustand als `disp: …`-Zeilen, Antwort `disp ready=<0\|1> asleep=<0\|1>`. `bl 0\|1`: Licht aus/an, mit den Pin-Pegeln. `fill w\|k\|r\|g\|b`: ganze Fläche weiß, schwarz, rot, grün, blau durch den rohen Streifen-Pfad (ohne LUXEL). `reinit`: Hardware-Reset, Neuaufbau, schwarz, Licht an, danach das ganze Bild neu. `oe`: Licht-Pad wieder als gewöhnlicher Ausgang. `spi`: SCK/MOSI-Pads zurück auf die Register nach `init()`, Antwort `disp spi changed=<n>`. `fill` und `reinit` brauchen ein waches Display; der Befehl weckt nichts über das hinaus, was jede serielle Zeile weckt |
| `reboot` | Software-Reset (`esp_restart`) nach dem Leeren der seriellen Ausgabe |
| `panic` | absichtlicher Absturz (`abort()`), mit Warnung im Log |
| `>L`, `>M`, `>R` | virtueller Tastendruck (`command: press R`), derselbe Weg wie eine echte Taste ([[#Tasten]]) |
| `>L+R 5s`, `>M 6s` | virtuelles Halten (`command: hold L+R 5000 ms`); Syntax: [[spec_state_machine#Virtuelle Tasten]] |
| `B_L`, `B_M`, `B_R`, `B_LR [ms]`, `btn <L\|M\|R\|LR> [ms]` | Taste der Konsole: bis 500 ms ein Druck, länger ein Halten, über denselben Weg |
| `wake` | tut nichts (Debug-Zeile `command: wake (no action: …)`, Antwort `> ok wake`): Die Zeile selbst weckt das Gerät aus dem Light Sleep; ihre ersten Zeichen gehen dabei verloren, danach folgen die echten Befehle ([[arch_spielablauf#Ruhezustand und Light Sleep]]) |

Zeilen, die mit `>` beginnen, gehen im Gastgeber an den Tastenbefehl-Parser
(`input::parseButtonCommand`); ein Syntaxfehler antwortet `> err button: Aufruf >L | >M | >R | >L+R 5s`.

**Weck-Schonfrist:** Hat die serielle Eingabe das Gerät geweckt, ruft die App
`commands::noteUartWake()`: Der Zeilenleser verwirft eine halbe Zeile, und 200 ms lang
bekommt eine unlesbare Zeile (der abgeschnittene Rest der weckenden Zeile) zusätzlich eine
Debug-Zeile (`command: unknown line … probably cut`, `command: unreadable button command …`).

`reboot` und `panic` lösen Resets aus, um zu prüfen, was sie überstehen (z. B. die
Zeit, [[arch_worldtime]]). Ein unbekannter Befehl antwortet **ohne Inhalt**
(`> err command: unbekannt (<n> Zeichen)`, eine Info-Zeile, keine Warnung); ein versehentlich als
Befehl eingegebenes Passwort steht so weder im Log noch bleibt es im Speicher: Der
Puffer des Zeilenlesers und die Kopie der Konsole werden nach jedem Befehl überschrieben.

## Spielablauf

Was am Gerät abläuft, sobald das Spiel läuft, steht in [[arch_spielablauf]]: die Screens
(Ei-Auswahl, Zimmer, Menü, Status) samt Verdrahtung in `src/app.cpp` und `src/gameplay.cpp`, die
Spielzeit (Spieluhr, Timer „gameminute“), die Anzeige und der Ruhezustand mit Light Sleep und
der Nachberechnung beim Wecken.

## Log-Zeilen

Alle Zeilen laufen über NexLogMonitor; der debugMonitor speichert sie mit Level und
Board-Zeitstempel (Abfrage: [[howto_build_flash#Spielablauf am Gerät prüfen]]).

| Zeile | Wann |
|---|---|
| `heap: …`, `static ram: …` | einmal beim Start |
| `boot: ready in <ms> ms` | einmal, als letzte Zeile des Starts (Vertrag „Boot fertig“) |
| `sys: …` (warn) | nur bei Problemen des NVS: Speicher unbrauchbar und gelöscht, Initialisierung gescheitert, Boot-Zähler nicht verfügbar |
| `display: …` | beim Start (Initialisierung, Heap); `display: sleep pins …` und `display: wake slept_ms=… panel=ok\|failed …` beim Ausschalten und Einschalten des Panels, dazu je `regs`- und `spi3`-Zeilen (`init`, `sleep`, `wake`, `check`); `display: picture on after_wake_ms=<ms>`, wenn das erste Bild nach dem Wecken das Licht eingeschaltet hat; Fehler und Warnungen der HAL bei Bedarf ([[arch_display#Diagnose des dunklen Displays]]) |
| `power: pins after sleep …`, `power: regs after sleep …`, `power: spi after sleep …` | nach jedem Wecken aus dem Light Sleep außer durch den Timer, vor jedem Zugriff auf das Display |
| `disp: <was> pins\|regs\|spi3 …` | der Befehl `disp` und seine Unterbefehle ([[#Konsole]]) |
| `time: …` | beim Start (mit `reset=` und `boot_id=`), bei den Abgleichen samt Termin des nächsten, bei Ereignissen der Zeit-Lib und für den Befehl `time world` ([[arch_worldtime#Verdrahtung im Projekt]]) |
| `WLAN: …` | nur während einer Verbindung oder Abfrage ([[arch_wlan]]) |
| `command: …` | Befehle der Firmware (Tasten, `reboot`, `panic`, `wake`; [[#Konsole]]) |
| `> ok …`, `> err …`, `#evt <min> <name> …` | die Antwortzeilen und Ereignisse der Spiel-Konsole, je eine Info-Zeile mit dem Wortlaut des Protokolls (`PROTOCOL.md`) |
| `buttons: L=GPIO35 M=GPIO34 R=GPIO39 (poll 10 ms, pressed = LOW)` | einmal beim Start |
| `game: PoC 3 started, screen=<screen> idle=<n> s speed=<f> start=<hh:mm\|local> seed=<n\|hw>` | einmal beim Start des Spielablaufs, mit Ruhezeit, Faktor und den Konstanten für Startuhrzeit und Seed; der Wortlaut „PoC 3“ ist fest (Boot-Zeile, auf die Skripte und Tests warten) und nennt nicht den Stand des Spielablaufs |
| `game: display not ready, visualization not started` (warn) | Display nicht bereit; der Spielablauf läuft ohne Anzeige |
| `game: life start species=<cat\|dog\|owl> seed=<n> clock=<hh:mm> speed=<f>` (mit ` by=console` bei `start`/`reset`) | ein Leben beginnt |
| `game: pet=<ID> (<PET_…>) min=<m> clock=<hh:mm>` | das Bild des Tieres hat sich geändert (Stufe oder Zustand), mit Spielminute und Uhrzeit des Spiels |
| `game: lamp=on\|off min=<m>` | das Licht des Kerns hat gewechselt |
| `game: poo=<n> min=<m>` | die Zahl der liegenden Häufchen hat sich geändert |
| `game: current_room=<name>` | `current_room` hat gewechselt (`playroom`, `kitchen`, `home`, `utility`, `bathroom`, `sickroom`) |
| `game: arrived current_room=<name>` | das Tier ist im Zimmer der Aktion angekommen, die Zeit des Ergebnisses beginnt (ohne laufende Frames sofort) |
| `game: poo to visu=<n> shown_room=<name>` (debug) | die Häufchen-Änderung ging an `visu`; beim Sauber machen erst, wenn `Home` nicht mehr gezeichnet wird |
| `game: speed=<f>` | der Faktor der Spieluhr wurde gestellt (`time speed`) |
| `game: window -> day\|night` | beim Wechsel des Fensters (Tag, Nacht) nach der Uhr des Spiels |
| `game: picture <ID> does not fit the pet` (warn) | Bild-ID und gesetzte Art passen nicht zusammen |
| `game: catch-up <s> s, <n> min -> <ID> (<PET_…>)` | die Nachberechnung beim Wecken (mit Leben), immer |
| `ui: <L\|M\|R> -> <screen>` bzw. `… -> ROOM pet=<ID>` | ein Druck mit Wirkung (Cursor bewegt, Ei gewählt, Status-Ansicht oder Menü geöffnet oder verlassen; R im Zimmer: `ui: R -> ROOM`, das Licht) |
| `ui: life -> <screen> pet=<ID>` | ein Konsolenbefehl hat ein Leben begonnen |
| `ui: M -> <MENU_…> -> <screen>` | M auf einem Menü-Eintrag außer `MENU_BACK`: zurück ins Zimmer; die Aktion folgt als `game: act=…` |
| `game: act=<aktion> done woke=<0\|1> -> <PET_…>` | eine Aktion mit den Tasten hat gewirkt; der Zustand ist das Bild, das folgt (Ergebnis-Bild oder was der Kern zeigt) |
| `game: act=<aktion> refused=<grund> symbol=<symbol>[ woke=1]` | eine Aktion wurde abgelehnt, mit Grund und Symbol (`none`: nur Kopfschütteln oder kein Bild); `woke=1`: sie hat ein schlafendes Tier geweckt (auch eine abgelehnte Fütterung; die abgelehnte Reinigung weckt nicht und zeigt bei schlafendem Tier nichts, `symbol=none`). Aktionen: `look feed cake play bath clean clean_all medicine light_off light_on light_toggle daycare_in daycare_out wake`; Gründe und Symbole: Kopfkommentar in `src/gameplay.h` |
| `game: look` (debug) | ein Tastendruck hat als Blick gezählt (eine Zeile je Druck, nur auf Debug-Ebene) |
| `ui: result -> RESULT`, `ui: result end -> ROOM` | das Ergebnis einer Aktion beginnt (Hinweg) bzw. ist vorbei (Heimweg) |
| `ui: L+R 5s -> <screen> (reset)` | Reset aus dem Geist (oder Engel) zurück zur Ei-Auswahl |
| `ui: idle -> DISPLAY_OFF`, `ui: wake -> <screen>` | Ruhezeit abgelaufen; Wecken |
| `ui: <Ereignis> ignored in <screen>` (debug) | ein Ereignis ohne Wirkung |
| `power: sleep (idle <n> s)` | das Display geht aus, das Gerät schläft |
| `power: wake after <s> s (button\|uart\|timer\|other)` | Wecken, mit der geschlafenen Zeit seit dem Einschlafen und der Ursache |
| `power: … failed: <Fehler>`, `power: light sleep did not start: …` (warn) | ein IDF-Aufruf der Weckquellen bzw. der Schlaf selbst ist gescheitert |
| `alive #<n> visu=off screen=<screen> pet=<ID\|-> [<Spielwerte>] heap=<frei> utc=<UTC> local=<Ortszeit> tq=<quality>` | jede Sekunde, solange die Anzeige nicht läuft (Display ausgefallen) |
| `alive #<n> screen=<screen> pet=<ID\|-> [<Spielwerte>] shown_room=<name> in_transit=<0\|1> frames=<n> max_frame_us=<µs> heap=<frei> utc=<UTC> local=<Ortszeit> tq=<quality>` | jede Sekunde, solange die Anzeige läuft |

`<Spielwerte>` stehen nur, solange ein Leben läuft: `min=<Spielminute> clock=<hh:mm>
speed=<Faktor> hp=<n> satt=<n> fit=<n> spass=<n> hyg=<n> poo=<n> current_room=<name>`.
`shown_room` ist das Zimmer, das `visu` gerade zeichnet, `in_transit` sagt, ob das Tier unterwegs ist.

`<screen>` ist `EGG_CAT`, `EGG_DOG`, `EGG_OWL`, `ROOM`, `STATUS`, `RESULT`, `MENU_PLAY` bis
`MENU_BACK` oder `DISPLAY_OFF`, `<ID>` der Name der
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

Der Scheduler, die Entprellung, der Einzeldruck beim Loslassen, der Halte-Erkenner, die virtuellen Tasten samt
Tastenbefehl-Parser, die Panel-Geometrie, der Zeilenleser der Konsole, der Kern der Zeit-Lib
([[spec_worldtime]]), die Bild-ID, das Pet-Modell, die Abbildung Spielkern → Bild (`lookOf`),
die Spieluhr, Ring-Menü, Screen-Maschine und die Abbildung der Ablehnung auf ihr Symbol
([[spec_state_machine]]) haben Fachtests in
`//tools/fw:test` (`bz run //tools/fw:test`, [[howto_build_flash#Fachtests ausführen]]); die
Spiel-Konsole testet der Simulator (`//tools/sim:test`, [[arch_sim_konsole#Tests]]).
`src/app.*`, `src/gameplay.*`, `src/timekeeping.*`, `src/commands.*`, `src/visu` (außer der Bild-ID)
und `src/hal/*` (außer `panel.h`) sowie die ESP32-Adapter der Zeit-Lib sind nicht in Fachtests;
sie prüft der Nutzer am Gerät, den Spielablauf samt Spielkern und Ruhezustand auch automatisch mit
`tools/ps/test-poc3.ps1` und die Pflege mit den Tasten mit `tools/ps/test-poc4.ps1`
([[howto_build_flash#Spielablauf am Gerät prüfen]]); ohne Board läuft derselbe Ablauf im
PC-Simulator ([[howto_pcsim]], Skript `tools/pcsim/scripts/poc4.txt`). Das Wecken
durch den Timer „timesync“ ist am Gerät noch nicht geprüft ([[todo]]).
