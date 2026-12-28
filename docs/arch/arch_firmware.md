---
type: arch
topic: system
status: aktuell
hub: true
---

# Architektur: Firmware-Gerüst

Wie die Firmware am Gerät verdrahtet ist: Einstieg, Hauptschleife, Scheduler,
Warten, Speicherbericht, Zeit, serielle Befehle, Tasten und das Log. Der Spielablauf
(Ei wählen, Zimmer, Menü, Status; der Spielkern mit Spielzeit; Anzeige; Ruhezustand mit
Light Sleep) steht in [[arch_spielablauf]], Spielstand, Aus-Zeit und Reset in
[[arch_spielablauf_speicher]]; eine Runde eines Minispiels in [[arch_minigame]]
(Vertrag [[spec_minigame]]).
Ist-Stand, datumsfrei. Die Zustandsmaschine des
Spiels steht in [[spec_state_machine]]. Das Display steht in [[arch_display]], die
Visualisierung in [[arch_visu]] (Vertrag [[spec_visu]]); die Uhrzeit in
[[arch_worldtime]] (Vertrag [[spec_worldtime]]), das WLAN in [[arch_wlan]]; der
Vertrag des Scheduler in
[[spec_sched]], das Bauen und Flashen in [[arch_build_firmware]] und
[[howto_build_flash]], die Prüfung des Spielablaufs am Gerät in
[[howto_build_flash_spielablauf]]; das Warum in [[decisions]], was noch
kommt, in [[todo]].

## Schichten

```text
src/main.cpp        setup(): app::boot();  loop(): app::run()
src/app.*           Verdrahtung: Serial, Logger, Speicherbericht, Display, Zeit, Befehle, Timer, Tasten, Screens
src/gameplay.*      der Spielkern am Gerät: Konsole, Spieluhr, Timer „gameminute“ und „overlay“, Bild aus dem Kern (plattformneutral über src/platform)
src/timekeeping.*   Verdrahtung der Zeit-Lib: Quellen, Abgleich-Timer, Log (plattformneutral über src/platform)
src/commands.*      serielle Befehle der Firmware, Gastgeber der Spiel-Konsole (plattformneutral über src/platform)
src/minigame_run.*  eine Runde eines Minispiels am Gerät: schnelle Tasten, Sitzung, Anzeige (plattformneutral über src/platform)
src/core/minigame/  Minispiel-Vertrag: Bühne, Schnittstelle eines Spiels, Sitzung, Liste der Spiele (plattformneutral)
src/minigames/      die Minispiele, je Spiel ein Ordner (reine Spiellogik, plattformneutral)
src/platform/       Plattform-Naht platform.h: Zeit, Speicherzahlen, Konsole, Zufall, Zeitquellen; je Plattform eine Implementierung (ESP32, PC-Simulator)
src/core/sched/     Scheduler (plattformneutral, Zeitquelle von außen)
src/core/input/     Entprellung einer Taste, Einzeldruck beim Loslassen, Halte-Erkenner für eine Tastenkombination, virtuelle Tasten und Tastenbefehl-Parser (plattformneutral, nur Header)
src/core/cmdline/   Zeilenleser und Wort-Zerleger für Befehle (plattformneutral)
src/core/game/      Spielkern: Regeln und Tier (plattformneutral, bitgleich zum Simulator)
src/core/console/   Spiel-Konsole, Protokoll in PROTOCOL.md (plattformneutral, auch im Simulator)
src/core/gametime/  Spieluhr: Echtzeit mal Faktor zu ganzen Spielminuten (plattformneutral)
src/core/health/    Minuten-Zusammenfassung für die Log-Zeile health (plattformneutral, nur Header)
src/core/pet/       Pet-Modell: Art, Stufe, Zustand, Übersetzer auf die Bild-ID, Abbildung Spielkern -> Bild (plattformneutral)
src/core/ui/        Ring-Menü, Screen-Maschine als Tabelle und Abbildung einer Ablehnung auf ihr Symbol (plattformneutral)
src/visu/           Schnittstelle zur Anzeige (plattformneutral), bindet libs/LUXEL ein
src/hal/            power (Warten, Light Sleep), display (ST7789), buttons (GPIO), wlan (WLAN-Station), system (NVS, Boot-Zähler, Reset), storage (Blobs im NVS)   - die Stellen mit FreeRTOS/IDF
src/hal/panel.h     Panel-Geometrie (plattformneutral, nur Header)
libs/LUXEL/         Grafik-Bibliothek (eigener Code, Grafik-Entwickler)
libs/WorldTime/     Zeit-Lib (eigener Code): Kern plattformneutral, Adapter für den ESP32
h/app_config.h      Baudrate, Pins von Display, Tasten und RTC, Werte des Displays, Zeit und WLAN
```

`src/core/sched`, `src/core/input`, `src/core/cmdline`, `src/core/pet`,
`src/core/ui`, `src/core/game`, `src/core/console`, `src/core/gametime`,
`src/core/minigame`, `src/minigames`, `src/visu`,
`src/hal/panel.h`, `libs/LUXEL` und der Kern von
`libs/WorldTime` enthalten weder
Arduino- noch IDF-Header und bauen auch als PC-Programm (Tests);
`src/hal/*` (außer `panel.h`), `src/platform/platform_esp32.cpp` sowie die Adapter von
`libs/WorldTime` (`:esp32`) gibt es nur für den ESP32 (`target_compatible_with`);
`src/hal/*` hat zusätzlich eine PC-Fassung in `src/hal/pc/`. `src/app.*`, `src/gameplay.*`,
`src/timekeeping.*`, `src/minigame_run.*` und `src/commands.*` binden weder Arduino- noch IDF-Header ein:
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
| `src/gameplay.h`, `gameplay.cpp` | Namespace `gameplay`: hält Balancing (Standardwerte), `tama::console::Console`, `gametime::GameClock` und die Overlays; `init`, `execute`, `startLife`, `stopLife`, `load`, `resume`, `save`, `eraseSave`, `releaseEvolution`, `setChosenLevel`, `catchUp`, `act` (Aktion mit den Tasten über `Console::act`), `look` (Blick), `resultSymbol`, `setSpeed`/`speed`, `status`, `info`, `lampOn`, `poopCount`, `medicineActive`, `currentRoom`; meldet Änderungen über `Hooks` an die App ([[arch_spielablauf#Spielablauf]], [[arch_spielablauf#Aktionen mit den Tasten]]) |
| `src/hal/power.h`, `power.cpp` | `power::idle(ms)`: Warten bis zur nächsten Fälligkeit; `power::lightSleep(maxMs)`: Light Sleep bis zu einer Weckquelle, `WakeCause`, `kNoTimer` ([[arch_spielablauf#Ruhezustand und Light Sleep]]) |
| `src/hal/display.h`, `display.cpp` | Display-HAL, implementiert `luxel::SceneOutput`; `sleep()`/`wake()` ([[arch_display]]) |
| `src/platform/platform.h`, `platform_esp32.cpp` | Plattform-Naht (`platform::nowUs`, Heap-Zahlen, Konsole, Zeitquellen); ESP32-Fassung mit `esp_timer`, `heap_caps`, `Serial`, DS3231, SNTP; die PC-Fassung beschreibt [[arch_pcsim]] |
| `src/hal/panel.h` | Größe und runde Ecken des Bildes ([[spec_visu#Panel-Geometrie]]) |
| `src/hal/buttons.h`, `buttons.cpp` | Tasten L, M, R: GPIO einlesen, entprellen, Einzeldruck beim Loslassen melden und Haltezustand (`held`) liefern; `injectPress`/`injectHold` für virtuelle Tasten, `swallowPress` für den weckenden Druck ([[#Tasten]]); `beginFast`/`takeFast`/`endFast` für Minispiele, `swallowed` ([[#Schnelle Tasten in der Runde]]) |
| `src/minigame_run.h`, `minigame_run.cpp` | eine Runde eines Minispiels: Tasten, `minigame::Session`, `visu`, Bildzahlen und Log ([[arch_minigame]]) |
| `src/core/minigame/`, `src/minigames/obstacle_run/` | Vertrag der Minispiele und der Hindernislauf ([[spec_minigame]]) |
| `src/core/input/fast_buttons.h` | schnelle Tasten der Minispiele: `FastButtons`, `FastVirtual`, `SampleClock`, `blockKeys` ([[#Schnelle Tasten in der Runde]]) |
| `src/hal/wlan.h`, `wlan.cpp` | WLAN-Station auf Anfrage von `src/timekeeping`, eigene API `wlan::Link` ohne Lib-Schnittstelle ([[arch_wlan]]) |
| `src/hal/system.h`, `system.cpp` | System-Modul `sys`: `init`, `nvsReady`, `bootId`, `resetReason`, `resetReasonName`, `restart` ([[#System-Modul]]) |
| `src/timekeeping.h`, `timekeeping.cpp` | `timekeeping::init`, `clock`, `describe`, `logStatus`, `setRtcFromNtp`: setzt die Quellen der Zeit-Lib ein, hält für NTP die WLAN-Verbindung (anfordern, freigeben), Abgleich-Timer, Log ([[arch_worldtime]]) |
| `src/commands.h`, `commands.cpp` | `commands::init`: Timer „serial“; `commands::host()`: der Gastgeber (`tama::console::Host`) der Spiel-Konsole mit den Befehlen der Firmware samt Tastenbefehlen; `commands::noteUartWake` ([[arch_firmware_konsole]]) |
| `src/core/cmdline/cmdline.h`, `cmdline.cpp` | `cmdline::LineReader` (Zeilenleser) und `splitWords`, `equals` |
| `src/core/input/debounce.h` | `input::Debouncer`: Entprellung einer Taste |
| `src/core/input/single_press.h` | `input::SinglePress`: macht aus dem entprellten Haltezustand der echten Tasten einen Einzeldruck beim Loslassen, ohne Druck bei einem Griff mit zweiter Taste; `swallow()` verwirft den laufenden Griff ([[#Tasten]]) |
| `src/core/input/hold.h` | `input::HoldDetector`: meldet einmal je Griff, wenn eine Tastenkombination lange genug gehalten wird, und liefert die bisherige Haltezeit ([[spec_state_machine_screens#Halte-Erkenner]]) |
| `src/hal/storage.h`, `storage.cpp` | `storage::read/write/erase`: kleine Blobs in einem NVS-Namensraum (Spielstand, gewählter Grad) ([[arch_spielablauf_speicher#Spielstand]]) |
| `src/core/input/virtual_buttons.h` | `input::VirtualButtons` (Druck und Halten, die die Konsole einspeist) und `input::parseButtonCommand` (Tastenbefehl-Parser, [[spec_state_machine_screens#Virtuelle Tasten]]) |
| `src/core/pet/pet.h`, `pet.cpp` | `pet::Pet` (Art, Stufe, Zustand, `set`), `Species`, `Stage`, `State`, Dauer der Ergebnisse `kResultMs`/`kRefuseMs` (Schlüpfen und Entwicklung haben keine feste Dauer, sie enden mit „Bild fertig“), Übersetzer `imageId` ([[spec_state_machine#Pet-Zustände]]) |
| `src/core/pet/from_game.h`, `from_game.cpp` | `pet::lookOf(Spielkern, Overlay, gezeigte Stufe)`: Stufe und Pet-Zustand des Bildes aus dem Zustand des Spielkerns, `Overlay`, `Look`; `pet::Room`, `pet::roomOf(Overlay, abgelehnt, Ruheort)` und `pet::restsInSickroom` (das Zimmer des Tieres) ([[spec_state_machine#Vom Spielkern zum Bild]], [[spec_state_machine#Zimmer des Tieres]]) |
| `src/core/gametime/gametime.h`, `gametime.cpp` | `gametime::GameClock`: Echtzeit mal Faktor zu ganzen Spielminuten (`reset`, `setFactor`, `factor`, `take`, `usToNextMinute`, `kNever`; Faktor 0 bis 1440) ([[arch_spielablauf#Spielzeit]]) |
| `src/core/game/`, `src/core/console/` | Spielkern (`tama::game`) und Spiel-Konsole (`tama::console::Console`), dieselben Quellen wie im Simulator ([[arch_sim]], [[arch_sim_konsole]]); `Console::act(Action, …)` ist der gemeinsame Weg für den Konsolenbefehl `act` und die Tasten (`ActResult`, `Refusal`) |
| `src/core/ui/ring_menu.h`, `machine.h`, `machine.cpp` | `ui::RingMenu`, `ui::Machine` mit `Screen`, `Event`, `MenuItem`, `FoodItem`, `ConfirmItem`, `Result` und der Tabelle der Übergänge ([[spec_state_machine_screens]]) |
| `src/core/ui/refusal.h` | `ui::refusalView(Refusal, cause)`: ob eine Ablehnung ein Ergebnis-Bild bekommt und welches Symbol ihren Grund zeigt ([[arch_spielablauf#Aktionen mit den Tasten]]) |
| `src/visu/symbol.h` | `visu::Symbol`, ohne LUXEL-Abhängigkeit ([[arch_visu]]) |
| `src/visu/image_id.h`, `image_id.cpp` | flache Bild-ID `visu::ImageId`: Tierbilder, Icons, Menü-Einträge ([[spec_state_machine#Bild-ID und Übersetzer]]) |
| `src/core/sched/sched.h`, `sched.cpp` | Scheduler „MicroTimerLib 2“ ([[spec_sched]]) |
| `src/visu/visu.h`, `visu.cpp` | Schnittstelle des Spiels zur Anzeige ([[arch_visu]]) |
| `h/app_config.h` | `APP_SERIAL_BAUD`, `APP_DISPLAY_*` (Pins, Takt, Größe, Zeilen-Offset, Farbreihenfolge, Invertierung), `APP_BUTTON_PIN_L/M/R`, `APP_IDLE_TIMEOUT_S` (Ruhezeit, [[arch_spielablauf#Ruhezustand und Light Sleep]]), `APP_GAME_START_CLOCK` (Startuhrzeit der Spieluhr als Minute des Tages, Standard 600 = 10:00; -1 = `local_time`), `APP_GAME_SPEED` (Faktor der Spieluhr nach dem Boot, Standard 5 zum Ausprobieren, im fertigen Spiel 1) und `APP_GAME_SEED` (Seed eines Lebens, Standard 1; -1 = `esp_random`) ([[arch_spielablauf#Spielzeit]]), `APP_RTC_*` (Pins, Adresse, I²C-Port, Takt, Zeitlimit, Prüfintervall), `APP_TIME_SYNC_HOUR`/`_MINUTE`/`_INTERVAL_S`, `APP_TIME_JUMP_THRESHOLD_S`, `APP_NTP_*`, `APP_WLAN_*` ([[arch_worldtime]], [[arch_wlan]]) |

Bauziele: `//src:app` (`cc_library`, `-std=gnu++17`) hängt an `//src/core/sched`,
`//src/core/cmdline`, `//src/core/input`, `//src/core/pet`, `//src/core/pet:from_game`,
`//src/core/ui`, `//src/core/game`, `//src/core/console`, `//src/core/gametime`,
`//src/core/health`, `//src/core/balance` (Standardwerte des Balancings), `//src/core/minigame` mit
`:registry`, `:session` und `:stage`, `//src/visu`, `//src/visu:image_id`,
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
   Spieluhr den Faktor `APP_GAME_SPEED` ([[arch_spielablauf#Spielzeit]]), der zuletzt gewählte Grad wird gelesen.
   Vor der ersten seriellen Zeile. **Spielstand** (`gameplay::load`): ein gespeichertes Leben wird
   geladen, die Aus-Zeit nachgerechnet und die Screen-Maschine auf Zimmer bzw. Betreuung gesetzt
   ([[arch_spielablauf_speicher#Boot mit Spielstand]]); sonst gibt es noch kein Leben, das beginnt mit
   der Ei-Auswahl oder einem Konsolenbefehl `start`.
   **Befehle** (`commands::init`): Timer **„serial“** alle 50 ms ([[arch_firmware_konsole]]).
7. **Timer „alive“**: zyklisch alle 1000 ms (weckt nicht aus dem Light Sleep): Fenster
   und vorgemerkten Stufenwechsel prüfen, die Zahlen der Zeile `health` sammeln und die
   Sekundenzeile `alive` schreiben, wenn sie an ist ([[#Timer]], [[arch_firmware_log]]).
8. **Tasten** (`buttons::init`) und Timer **„buttons“** alle 10 ms (weckt nicht,
   [[#Tasten]]); sie laufen unabhängig davon, ob das Display bereit ist.
9. **Spielablauf** (`gameStart`): Ist das Display bereit, bindet er die Anzeige
   (`visu::init(g_display)`), zeigt den Screen der Maschine (Ei-Auswahl bzw. geladenes Zimmer) und legt den Timer **„frame“** an;
   sonst eine Warnung `game: display not ready, visualization not started`. Immer
   startet er die Ruhezeit (Timer **„idle“**, [[arch_spielablauf#Ruhezustand und Light Sleep]]) und
   loggt `game: started, …` ([[arch_firmware_log]]); der Timer **„gameminute“** entsteht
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
  ([[arch_wlan#Zugangsdaten]]) und `game` (Schlüssel `save`, `level`; `src/hal/storage`,
  [[arch_spielablauf_speicher]]).
- **`bootId()`**: Kennung dieses Starts, ein Zähler im NVS (Namespace `system`,
  Schlüssel `boot`), der pro Boot erhöht und geschrieben wird und nie 0 ist (0 heißt
  „unbekannt“; beim Überlauf wird 0 übersprungen). Funktioniert das NVS nicht, nimmt das
  Modul `esp_random()` (nie 0) und warnt einmal im Log; `bootIdFromNvs()` sagt, welcher
  Fall gilt. Die Zeit-Lib bekommt sie als `Config::bootId` ([[arch_worldtime#Zeiträume über einen Reset]]).
- **`resetReason()`, `resetReasonName()`**: Grund des letzten Resets als IDF-Wert und als
  Name (`ESP_RST_POWERON`, `ESP_RST_SW`, `ESP_RST_PANIC`, …; `ESP_RST_?` für einen
  unbekannten Wert); `time: …`-Zeilen tragen ihn als `reset=…`.
- **`restart()`**: Software-Reset (`esp_restart`), kehrt nicht zurück; der Aufrufer leert
  die Ausgabe zuerst (Befehl `reboot`, [[arch_firmware_konsole]]).

## Hauptschleife

`app::run()` ist ein Durchlauf von `loop()`:

```text
if (Spielen: Tier im Playroom angekommen)       // Runde vormerken
    startPlayRound();
if (minigame_run::active())                     // exklusiver Betrieb: nur die Runde
    { roundPass(); return; }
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

Während einer Runde eines Minispiels läuft der Scheduler nicht: kein Timer feuert,
die fälligen holt er danach einmal nach ([[arch_minigame#Exklusiver Betrieb]]).

## Timer

Ein Scheduler (`app::scheduler()`) mit der Zeitquelle `platform::nowUs`
(am Gerät `esp_timer_get_time`, Mikrosekunden seit dem Start) läuft im Arduino-Loop-Task. Die Timer der Firmware:

| Name | Art | Takt | Zweck |
|---|---|---|---|
| `alive` | zyklisch | 1000 ms | Fenster (Tag/Nacht) und vorgemerkten Stufenwechsel prüfen; freien Heap für `health` abtasten; die Zeile `alive` schreiben, wenn sie an ist (nach dem Boot `APP_ALIVE_LOG`, Befehl `alive on\|off`) |
| `buttons` | zyklisch | 10 ms | Tasten abfragen und entprellen, Druck und Halten als Ereignisse an die Screen-Maschine; jeder Druck und jedes Halten setzt „idle“ zurück ([[arch_spielablauf#Spielablauf]]) |
| `gameminute` | einmalig, nach jedem Lauf neu gesetzt | bis zur nächsten vollen Spielminute der Spieluhr (`usToNextMinute`) | die fälligen Spielminuten im Kern rechnen und das Ergebnis zeigen ([[arch_spielablauf#Spielzeit]]); läuft auch in Menü und Status-Ansicht; entsteht mit dem Leben, entfällt bei Faktor 0, am Ende und beim Reset; weckt nicht |
| `overlay` | einmalig | `kResultMs` (5000 ms) bzw. `kRefuseMs` (2000 ms) nach einer Aktion mit den Tasten (auch die Restzeit-Box der Betreuung), gerechnet ab der Ankunft des Tieres im Zimmer der Aktion (`gameplay::petArrived()`), nicht ab der Aktion; nach einem Stufenwechsel (Schlüpfen, Entwicklung) nur ein Wächter von `kImageGuardMs` (10 s, bei Ablauf eine Warnung), denn diese Bilder enden, sobald `visu` sie als fertig meldet | das Ergebnis bzw. die Animation Schlüpfen oder Entwicklung endet, das Bild folgt wieder dem Kern und das Tier geht nach `Home` ([[arch_spielablauf#Aktionen mit den Tasten]], [[arch_spielablauf#Schlüpfen und Entwicklung]]); weckt nicht |
| `idle` | einmalig, bei jedem Druck und jeder seriellen Zeile neu gesetzt | `APP_IDLE_TIMEOUT_S` (`kIdleTimeoutMs`) | Ereignis `IdleTimeout` an die Screen-Maschine ([[arch_spielablauf#Ruhezustand und Light Sleep]]); angehalten, solange das Display aus ist |
| `resetask` | einmalig, nach der Reset-Frage | 10 s | `ResetTimeout`, falls M nicht gehalten wird; weckt nicht |
| `frame` | einmalig, nach jedem Schritt auf `visu::nextTickMs()` neu gesetzt; `kickFrame()` setzt ihn bei jeder Änderung der Anzeige auf 0 ms | wenn `visu` es verlangt (höchstens 250 ms Abstand) | `visu::tick` mit der echten vergangenen Zeit; danach die Ankunftsprüfung (`gameplay::petArrived()`, sobald `visu` nicht mehr unterwegs ist und `current_room` zeigt), das Ende der Türweg-Sperre, die Prüfung „Bild fertig“ für Schlüpfen und Entwicklung (`visu::petImageDone()`, `gameplay::imageDone()`) und die zurückgehaltene Häufchen-Änderung; nach dem Wecken schaltet das erste Bild das Licht ein; nur, wenn das Display bereit ist und nicht, solange es aus ist ([[arch_visu#Takt]], [[arch_spielablauf#Zimmer des Tieres]]) |
| `serial` | zyklisch | 50 ms | Zeichen von der seriellen Schnittstelle lesen und fertige Befehle ausführen ([[arch_firmware_konsole]]) |
| `timesync` | einmalig, nach jedem Abgleich neu gesetzt | nächstes 02:00 `local_time` (`APP_TIME_SYNC_HOUR`/`_MINUTE`); ohne `world_time` `APP_TIME_SYNC_INTERVAL_S` (24 h) ab jetzt | Zeit abgleichen, ohne Abfrage der WLAN-Zugangsdaten ([[arch_worldtime#Termin des nächsten Abgleichs]]) |
| `rtcpoll` | zyklisch | `APP_RTC_PROBE_INTERVAL_S` (60 s) | einen fehlenden RTC prüfen, bei Antwort sofort abgleichen |
| `wakecheck` | einmalig, beim Wecken des Displays | 1000 ms | Diagnose: Pin-Pegel, Pad- und SPI-Register des Panels loggen ([[arch_display#Diagnose des dunklen Displays]]); weckt nicht |

**Minuten-Zusammenfassung:** `health::MinuteStats` (`src/core/health`, plattformneutral, nur
Header) zählt Bilder und längsten Bildtakt (im Timer „frame“) und den kleinsten freien Heap
(im Timer „alive“). Nach 60 s **wacher** Zeit schreibt die App die Zeile `health: …`; im Light
Sleep steht die Zeit (`pause` beim Einschlafen, `resume` beim Wecken), es gibt keine
nachgeholten Zeilen. Der Befehl `health` schreibt das laufende Fenster sofort und beginnt ein
neues.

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
  (L+R für den Reset oder den Grad-Ring), gibt der Griff keinen Einzeldruck. Keine
  Wiederholung. Eine beim Start gehaltene Taste zählt nicht.
- **Haltezustand:** `buttons::held()` liefert den entprellten Zustand aller Tasten
  als Maske (gesetzt, solange die Taste gehalten wird; gültig ab dem letzten
  `poll`). Daraus macht `input::HoldDetector` (`src/core/input/hold.h`) das
  Ereignis „Kombination lange genug gehalten“ ([[spec_state_machine_screens#Halte-Erkenner]]);
  die App füttert ihn im Timer „buttons“.
- **Virtuelle Tasten:** Die Konsole kann Tasten drücken und halten ([[arch_firmware_konsole]]).
  `buttons::injectPress(mask)` und `buttons::injectHold(mask, ms)` füttern ein
  `input::VirtualButtons` (`src/core/input/virtual_buttons.h`); `buttons::poll` ODERt
  über `input::pollButtons` die echten und virtuellen Tasten zusammen, `buttons::held()`
  ODERt die virtuell gehaltenen Tasten in den Haltezustand. Ein virtuelles Halten dauert genau
  `ceil(ms / kPollMs)` Abfragen und gehört zum Griff wie eine echte Taste: Das Halten einer
  einzelnen Taste zählt beim Loslassen als ein Druck, eine Kombination oder eine zweite Taste
  nicht. Ein virtueller Druck ohne Dauer zählt sofort; während eine andere Taste gehalten wird,
  ist er nur die zweite Taste jenes Griffs. Die App sieht alles auf demselben Weg wie echte
  Tasten. Aufruf nur aus dem Scheduler-Task, der auch `poll` ruft.
- **Weckender Druck:** Im Light Sleep wecken die drei Pins das Gerät
  ([[arch_spielablauf#Ruhezustand und Light Sleep]]). Der Druck, der geweckt hat, soll nur wecken:
  `buttons::swallowPress()` (`SinglePress::swallow`) lässt `poll` keinen Druck des laufenden
  Griffs melden, bis alle Tasten wieder losgelassen sind, also auch nicht beim Loslassen der
  weckenden Taste oder am Ende eines laufenden virtuellen Haltens (virtuelle Drücke ohne
  Dauer zählen weiter). Als Blick des Spielers zählt der
  weckende Druck trotzdem ([[arch_spielablauf#Aktionen mit den Tasten]]).

Entprellung, Einzeldruck beim Loslassen, Halte-Erkenner, virtuelle Tasten, die schnellen Tasten und der Tastenbefehl-Parser sind Teil der
Fachtests ([[#Fachtests]]).

### Schnelle Tasten in der Runde

Ein Spiel braucht den Druck sofort, nicht beim Loslassen. Zwischen
`buttons::beginFast()` und `endFast()` gilt deshalb (`src/core/input/fast_buttons.h`):

- Ein eigener periodischer `esp_timer` („fastbtn“, alle 5 ms) tastet die Pins ab,
  unabhängig von der Bildzeit; `buttons::poll` wird nicht gerufen. Kann der Timer
  nicht angelegt oder gestartet werden, tastet `takeFast()` selbst ab.
- **Der erste LOW-Wert ist sofort ein Druck**; losgelassen ist eine Taste erst
  nach 20 ms HIGH (kein zweiter Druck durch Prellen). Die Tasten sind voneinander
  unabhängig.
- `takeFast()` liefert den Haltezustand und die seit dem letzten Aufruf neu
  gedrückten Tasten. Die virtuellen Tasten der Konsole kommen ebenfalls hier an;
  ein virtueller Druck ohne Dauer gilt mindestens 20 ms als gehalten.
- `endFast()` verwirft offene virtuelle Drücke. Eine noch gehaltene echte Taste
  zählt nicht (kein Druck, kein Teil eines Haltens), bis sie losgelassen ist;
  `buttons::swallowed()` nennt sie, damit der Spieler nicht als untätig gilt.


## Spielablauf

Was am Gerät abläuft, sobald das Spiel läuft, steht in [[arch_spielablauf]]: die Screens
(Ei-Auswahl, Zimmer, Menü, Futter-Menü, Betreuung, Status) samt Verdrahtung in `src/app.cpp` und `src/gameplay.cpp`, die
Spielzeit (Spieluhr, Timer „gameminute“), die Anzeige und der Ruhezustand mit Light Sleep und
der Nachberechnung beim Wecken.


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
die Spieluhr, die Minuten-Zusammenfassung (`src/core/health`), Ring-Menü, Screen-Maschine, die
Abbildung der Ablehnung auf ihr Symbol ([[spec_state_machine]]) sowie Sitzung, Liste der Spiele
und Hindernislauf ([[spec_minigame]]) haben Fachtests in
`//tools/fw:test` (`bz run //tools/fw:test`, [[howto_build_flash#Fachtests ausführen]]); die
Spiel-Konsole testet der Simulator (`//tools/sim:test`, [[arch_sim_konsole#Tests]]).
`src/app.*`, `src/gameplay.*`, `src/timekeeping.*`, `src/commands.*`, `src/minigame_run.*`, `src/visu` (außer der Bild-ID)
und `src/hal/*` (außer `panel.h`) sowie die ESP32-Adapter der Zeit-Lib sind nicht in Fachtests;
sie prüft der Nutzer am Gerät, den Spielablauf auch automatisch mit den Usecases im
Simulator und am Board ([[spec_test]], [[howto_test]]). Das Wecken
durch den Timer „timesync“ ist am Gerät noch nicht geprüft ([[todo]]).

## Teil-Notes

- [[arch_firmware_konsole]] — Konsole: Befehle und Antworten
- [[arch_firmware_log]] — Log-Zeilen der Firmware
