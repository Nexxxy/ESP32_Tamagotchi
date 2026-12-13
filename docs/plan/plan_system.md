---
type: plan
topic: system
status: aktiv
---

# Plan: Firmware-Architektur (Grafik, Zeit, Persistenz, Debug)

Das Fundament der Spiel-Firmware: Schichten und Module, eine speichersparende
Grafik-Engine, Uhr und Spielzeit, ein Spielstand, der Stromausfälle übersteht,
ein persistentes Log und eine Debug-Schnittstelle, über die sich Werte und
Zeit von außen verändern lassen. Die Spielregeln selbst stehen in
[[konzept_spiel]], die Hardware in [[arch_hardware]], der Build in
[[arch_build_firmware]].

**Status:** geplant, Umsetzung erst nach Go des Nutzers. Am erledigten Task
steht ein Abschluss-Beleg (Datum, Commit oder Verweis).

## Ziel

1. **Speicher sparen, wo er knapp ist.** Grafiken liegen als Konstanten im
   Flash und kosten kein RAM. Knapp ist das RAM (rund 300 KB freier Heap),
   und dort frisst ein voller 16-bit-Bildpuffer (134 KB) den größten Teil.
   Die Engine kommt ohne vollen Bildpuffer aus.
2. **Eine Grafik-Abstraktionsschicht** („Grafik-Engine“), die Grafikobjekte an
   die richtige Stelle setzt, nur geänderte Bereiche neu zeichnet (partielle
   Refreshes) und offen ist für Bitmaps, berechnete Formen (Vektoren) und
   Text. Die echten Grafiken kommen später; bis dahin einfache
   Platzhalter-Pixelgrafiken.
3. **Debug-Schnittstelle** über den seriellen Monitor: Log live mitlesen, ein
   persistentes Log auslesen, das auch ohne laufenden Monitor geschrieben
   wurde, und von außen Variablen, Uhrzeit und Spielzeit verändern sowie
   Tasten einspeisen.
4. **Persistenz:** Nach einem Reboot (Stromausfall, Absturz, Ausschalten)
   kennt das Gerät den letzten Zustand. Es gilt die bestehende Regel
   ([[konzept_spiel_tag#Wenn das Gerät aus ist]]): In der Aus-Zeit altert
   das Tier nicht, stirbt nicht, wird nicht müde, HP bleibt gleich; Satt,
   Hygiene und Spaß sinken weiter. Stecker ziehen bringt also keinen Vorteil.
   Dafür muss das Gerät wissen, wie lange es aus war: Eine batteriegepufferte
   Uhr (RTC) kommt dazu, zum Testen ein vorhandenes DS1307-Modul, später ein
   DS3231.

## Ist-Zustand

- **Firmware:** [src/main.cpp](../../src/main.cpp) ist ein Hello-World
  (Zähler, geloggt über NexLogMonitor mit Boot-Marker, [[arch_build_firmware]]),
  [h/app_config.h](../../h/app_config.h) enthält nur
  Baudrate und Text. Ein einziges Ziel `:app` in
  [src/BUILD.bazel:39](../../src/BUILD.bazel#L39) (`cc_library`, gnu++17).
- **Arduino-Core ohne Bibliotheken:** Vendort sind nur `cores/esp32` und die
  Variante ([libs/arduino_esp32/VENDOR.md:18](../../libs/arduino_esp32/VENDOR.md#L18)),
  also **kein** `SPI`, `Wire`, `Preferences`, `LittleFS`. Jede
  Arduino-Bibliothek müsste erst vendort werden. Als Libs liegen nur die
  Logging-Libs NexLogMonitor, SoftwareSerial und ghostl im Repo
  ([[arch_build_libs#Logging-Libs]]).
- **ESP-IDF-Komponenten sind gelinkt** (SDK-Kopie `libs/pIO-IDF`, Header unter
  `include/`): `esp_lcd` mit ST7789-Treiber
  (`esp_lcd_panel_vendor.h`), `driver` (SPI-Master mit DMA, I2C, UART, LEDC),
  `nvs_flash`, `spi_flash`/`esp_partition`, `esp_timer`, `espcoredump`,
  `esp_littlefs`; der Linker nimmt nur, was gebraucht wird. WLAN, lwIP,
  `esp_http_server` und `app_update` werden nicht benutzt. Damit geht alles
  Nötige ohne Vendoring.
- **sdkconfig:** Coredump in den Flash ist an
  ([libs/pIO-IDF/sdkconfig:1051](../../libs/pIO-IDF/sdkconfig#L1051)),
  Loop-Stack 8 KB (Zeile 221), RTC-Takt intern (Zeile 769). Kein PSRAM auf
  dem Modul (ESP32-WROOM-32), auch wenn der Support einkompiliert ist
  (Zeile 671).
- **Partitionstabelle:** Der Build nutzt noch die `default.csv` des
  Frameworks (`nvs` 20 KB, `otadata`, `app0`/`app1` je 1,25 MB, `spiffs`
  1,375 MB, `coredump` 64 KB); `tools/ps/verify-image.ps1` vergleicht
  `partitions.bin` exakt mit der PlatformIO-Referenz ([[arch_build_firmware]]).
  F17 ersetzt sie durch eine eigene Tabelle ohne OTA.
- **Hardware** ([[arch_hardware#Pinbelegung]]): Display ST7789 (Panel 240×280, im
  Querformat 280×240 betrieben) an
  VSPI (MOSI 23, SCK 18, CS 15, DC 2, RST 4, BLK 22), Taster an GPIO39/34/35
  (reine Eingänge, Zuordnung L/M/R offen, [[arch_hardware#Offene Punkte]]),
  MP3-Modul an UART2 (16/17). **Keine RTC.** Bewährte Display-Werte aus dem
  PV-Monitor: Invertierung an, 40 MHz, Zeilen-Offset 20; die Farbreihenfolge der
  Display-HAL ist RGB (am Gerät geprüft, [[arch_display]]).
- **Spielregeln** rechnet der Pflege-Simulator im Minutentakt, in C++ unter
  `src/core` ([[arch_sim]]); seine Konfiguration
  [sim-config.yml](../../tools/html-helper/sim-config.yml) füllt auch Werte, die
  im Konzept noch **[offen]** sind (z. B. Spaß −1 je 6 min, Hygiene −1 je
  10 min). Das Gerät-aus-Nachrechnen simuliert er nicht („Gerät immer an“).
- **Bedienung:** Screens und Übergänge stehen im Tasten-Diagramm
  [spielablauf_tasten_diagramm.md](../../tools/html-helper/spielablauf_tasten_diagramm.md),
  inklusive Eulen-Ei und Schwierigkeits-Auswahl.
- **Tests:** keine Unit-Tests; Test-Kommando ist `.\bz.ps1 build //...`.
  Spiellogik und Simulator in C++ plant [[plan_sim]].

## Bereits entschieden

Begründungen im [[decisions|Entscheidungs-Log]].

- **Grafiken sind nicht das Speicherproblem:** Sie liegen als Konstanten im
  Flash. Knapp ist das RAM; deshalb braucht es eine eigene Grafik-Engine mit
  einem Renderer, der partielle Refreshes kann, statt eines vollen
  Bildpuffers.
- **Gerät aus:** Die bestehende Regel bleibt (s. Ziel 4), keine volle Pause.
- **Uhr:** RTC nachrüsten; zum Testen DS1307, später DS3231. Beide liegen auf
  I2C-Adresse `0x68` und haben dieselben Zeitregister `0x00`–`0x06` (BCD),
  ein Treiber deckt beide ab.
- **Grafik:** eigene Engine als Abstraktionsschicht mit partiellen Refreshes;
  Farben intern 8 bit statt 16 bit.
- **Treiber:** eigene, schlanke Grafik-Bibliothek statt TFT_eSPI; nur
  Funktionen, die gebraucht werden.
- **Aus-Zeit über Nacht:** Beim Nachrechnen der Aus-Zeit gelten für
  Nachtstunden die Schonzeit-Raten des Nachtschlafs, für Tagstunden die
  Tagesraten; mit dem Simulator zu prüfen (Aus-Modus dort, eigener Task
  außerhalb dieses Plans).
- **Ruhezustand:** Nach 2 min ohne Tastendruck geht das Display aus und das
  Gerät in einen Stromsparmodus. Jede Taste weckt es und führt ins Zimmer;
  der Weck-Druck löst keine Aktion aus. Beim Aufwachen wird die Zwischenzeit
  nachgerechnet — mit derselben Funktion, die nach dem Einschalten die
  Aus-Zeit nachrechnet, nur mit den normalen Regeln statt der Aus-Regeln
  ([[plan_system_entwurf#Ruhezustand und Nachrechnen]]).
- **Scheduler (D1):** „MicroTimerLib 2“ nach dem Vorbild der MicroTimerLib
  aus `projekt_UHR`, ohne Heap, Zeiger und 32-bit-Überlauf; das Gerät wartet
  bzw. schläft bis zur nächsten Fälligkeit, die RTC ist Referenz für die
  Wanduhr ([[plan_system_entwurf#Scheduler]]).
- **Kein OTA:** Firmware-Updates nur per USB, kein WLAN. Die App bekommt einen
  großen Slot (F17); Grund: Platz für Grafiken ([[decisions]]). Der Start ist
  einstufig ([[plan_system_entwurf#Start]]).
- **Firmware-Spiellogik in eigenem Plan:** Die Spiellogik am Gerät
  (`GameSession` mit Regeln, Zufall und Tier, Wanduhr von außen mit
  EU-Sommerzeit, Aus-Modus, Speichern/Laden, „Licht an“, SIL-Tests) bekommt einen eigenen Plan [[plan_core]], der vor F5, F12 und F15
  steht. Dieser Plan führt sie nicht als Tasks.
- **Scheduler nur mit Echtzeit:** Die MicroTimerLib 2 kennt keine Spielzeit-
  und keine Uhrzeit-Basis. Die Spielminute ist ein Echtzeit-Timer (alle
  60 s), Tageszeit-Regeln liest der Spielkern aus der Wanduhr. Zum Testen
  springt die Zeit über die Nachrechen-Funktion (`time warp <dauer>`, z. B.
  `+30m`); Zeitraffer und Einfrieren gibt es vorerst nicht
  ([[plan_system_entwurf#Scheduler]], [[decisions]]).
- **Strom nur per Software sparen:** Light Sleep und Display aus, wann
  immer möglich. Keine Hardware-Maßnahmen vorerst: kein abschaltbares
  MP3-Modul (MOSFET), kein Spannungsteiler und keine Akku-Anzeige; es gibt
  keinen Task „Strom und Akku“.

## Offene Fragen

Alle offenen Fragen stehen nummeriert in [[open-questions]], für den
Basis-Renderer in Runde P ([[plan_system_gfx]]). Durchgehen mit
`/quest` ([[howto_quest]]). **Konzept** im Titel heißt: Die Antwort gehört
ins Spielkonzept, nicht nur in die Technik.

## Lösungsskizze

Der Entwurf (Schichten und Module, Speicherbudget, Grafik-Engine, Zeit,
Scheduler, Start, Persistenz, verworfene Alternativen) steht in
[[plan_system_entwurf]]; Log, Debug-Konsole und das Test-Kind in
[[plan_system_debug]].

## Tasks

Alle Tasks setzt der Subagent `implementer` um, danach zieht `doc-sync` die
Doku nach, `git-cmdr` committet. Abnahme heißt immer auch: `.\bz.ps1 build //...`
ist grün. Flashen und Monitor startet der Nutzer; Agenten prüfen nur im
Dry-Run.

| ID | Task | Hängt ab von | Status | Beleg |
|---|---|---|---|---|
| F0 | Modul-Gerüst und Speicher-Messung | — | offen | |
| F13 | Scheduler „MicroTimerLib 2“, schlanke `main.cpp` | F0 | teilweise erledigt | GFX1, GFX2 in [[plan_system_gfx]]; Konsolenbefehl `timers` offen (F2); Abnahme am Gerät offen |
| F1 | Log-Kern (live, Reset-Grund, `RTC_NOINIT`-Ring) | F0 | offen | |
| F2 | Debug-Konsole, Variablen-Registry, Host-Werkzeug | F1 | offen | |
| F3 | RTC-Treiber DS1307/DS3231 | F0 | offen | |
| F4 | Uhr und Spielzeit mit Debug-Eingriffen | F2, F3 | offen | |
| F5 | Spielstand, Heartbeat, Aus-Zeit-Rahmen | F4, F13 | offen | |
| F6 | Persistentes Ereignis-Log | F2, F17 | offen | |
| F7 | Display-HAL (esp_lcd, DMA) | F0 | teilweise erledigt | GFX6 in [[plan_system_gfx]]; Dimmen des Backlights offen; Abnahme am Gerät offen |
| F8 | Grafik-Engine | F7, F13 | teilweise erledigt | GFX3, GFX4, GFX5, GFX7 in [[plan_system_gfx]]; Screenshot über die Konsole offen |
| F9 | Asset-Pipeline für die echten Grafiken | F8, F17 | offen | |
| F10 | Tasten | F2 | offen | |
| F11 | UI-Gerüst nach dem Tasten-Diagramm | F8, F9, F10 | offen | |
| F12 | Ruhezustand: Display aus, Light Sleep, Wecken, Nachrechnen | F5, F7, F10, F13 | offen | |
| F14 | Start in zwei Stufen, OTA-Fenster | — | entfällt (kein OTA, [[decisions]]) | Der Start ist einstufig: `app::boot` initialisiert direkt |
| F15 | Test-Kind gegen das Gerät (Lockstep über die Konsole) | F2, F4, [[plan_sim]] S7 | offen | |
| F16 | Host-Build: aufgegangen in [[plan_sim]] S0 und S7 | — | verschoben | |
| F17 | Partitionstabelle ohne OTA (eine App, Rohpartition `log`) | — | offen | vor F6 und F9 |

F13 folgt direkt auf F0: Die übrigen Tasks melden ihre Takte dort an.

Danach folgt die Spiellogik (Regeln im Minutentakt aus dem Simulator,
Aktionen, Aus-Zeit-Regeln, Balancing beim Build aus `sim-config.yml`
erzeugt) in einem eigenen Plan; die Nachrechen-Funktion
aus F5/F12 rechnet dann mit den echten Regeln. Sound (MP3-Modul) ist zurückgestellt.

### F0 Modul-Gerüst und Speicher-Messung

- **Ziel:** die Ordner aus [[plan_system_entwurf#Schichten und Module]] mit je einem
  `cc_library`; `core` ohne Arduino-Abhängigkeit. `main.cpp` startet die
  Module (zunächst leer) und gibt einmal einen Speicherbericht aus: freier
  Heap, kleinster freier Heap, größter freier Block, freier DMA-fähiger
  Speicher, Größe von `.data`/`.bss`.
- **Dateien:** `src/BUILD.bazel`, `src/main.cpp`, neue Unterordner unter
  `src/`, `h/app_config.h` (Pins und Konstanten an einer Stelle).
- **Abnahme:** Build grün; der Nutzer flasht und liest den Bericht im
  Monitor; die Werte werden als research-Befund festgehalten und ersetzen die
  Schätzung im Speicherbudget.

### F1 Log-Kern

- **Schon geliefert (debugMonitor-Anbindung):** `libs/NexLogMonitor` (Kern
  byte-identisch zur Referenz) samt `libs/SoftwareSerial` und `libs/ghostl`;
  `src/main.cpp` loggt über NexLogMonitor (`Log::setGlobalOutputDev(&Serial)`
  schreibt den Boot-Marker), Flash-Hook und Monitor-Ziel sprechen mit dem
  debugMonitor ([[arch_build_libs#Logging-Libs]],
  [[arch_build_firmware#debugMonitor-Anbindung]]).
- **Ziel (fehlt noch):** Log-API mit Stufe und Modul auf Basis von NexLogMonitor
  (`libs/NexLogMonitor`, Kern unverändert; Boot-Marker mit Reset-Grund kommt
  aus der Lib): eigene Hülle außerhalb des Kerns für Modul-Präfix (der
  Modul-Wrapper) und Laufzeit-Stufe (`log level`); beim Start die letzten Zeilen aus dem
  `RTC_NOINIT`-Ring des vorigen Laufs. Plattformneutrale Aufrufe in
  `src/core` loggen über eine schmale Schnittstelle, die auf dem PC auf
  stdout bzw. nichts zeigt ([[plan_system_debug#Log]]).
- **Dateien:** `src/debug/` (bzw. `src/core/` für die plattformneutrale
  Schnittstelle), `libs/NexLogMonitor` (nur Nicht-Kern-Dateien, falls nötig).
- **Abnahme:** Nach einem Soft-Reset (Konsole `reboot`, ab F2) zeigt der
  Monitor die Zeilen vor dem Reset.

### F2 Debug-Konsole

- **Schon geliefert (S7):** Konsolen-Kern `src/core/console` (`Console` mit
  `execute()`/`feed()`, Antwortformat, `get`/`set`/`state`, `act`, `time run`,
  `evt`; [[plan_system_debug#Protokoll im SIL festgelegt]]), im SIL als
  `pflege_sim --console`.
- **Schon geliefert (debugMonitor-Anbindung):** Der Transport über den
  debugMonitor steht als Grundlage: Logging über NexLogMonitor, Flash-Hook,
  `//src:monitor` über die REST-API und der Aufruf der `dbgmon`-CLI über
  `tools/ps/dbgmon.ps1` ([[arch_build_firmware#debugMonitor-Anbindung]],
  [[arch_build_umgebung#debugMonitor finden]]). Das Host-Werkzeug `tools/dbg/`
  und die Firmware-Seite der Konsole fehlen noch.
- **Ziel (fehlt noch):** nicht blockierender UART0-Leser, der `feed()` ruft;
  Firmware-`Host` (Tasten über `Host::button`); Parameter-Registry nach Namen
  (Vorschlag: Pfad-Tabelle aus dem Schema-Generator); Firmware-Befehle über
  `Host::command` (`reboot`, `log level`, `time set`/`warp`, `sleep`, `save`
  …, [[plan_system_debug#Debug-Konsole]]); Host-Werkzeug `tools/dbg/` (Python,
  Standardbibliothek): Befehl über debugMonitor senden (`POST /api/send`),
  Antwort ab der letzten Zeilen-`id` lesen, Block speichern
  ([[plan_system_debug#debugMonitor]]). Die Konsolen-Ausgabe ist Protokoll
  ohne Log-Format (in debugMonitor `raw`).
- **Abnahme:** Build grün, Host-Werkzeug zeigt seine Hilfe ohne Gerät; der
  Nutzer prüft `info` und `set` am Gerät.

### F3 RTC-Treiber

- **Ziel:** I2C über den IDF-Treiber, SDA an GPIO21, SCL an GPIO19
  ([[arch_hardware]]); Erkennung DS1307 oder
  DS3231, Zeit lesen und schreiben (BCD), Gültigkeit prüfen (Clock Halt bzw.
  Oscillator Stop), fehlendes Modul sauber melden.
- **Dateien:** `src/hal/rtc.*`, `h/app_config.h`.
- **Abnahme:** Konsole `time` zeigt die RTC-Zeit, `time set` stellt sie; nach
  Stromtrennung läuft die Uhr weiter (Nutzer, mit DS1307).

### F4 Uhr und Spielzeit

- **Ziel:** Wanduhr (RTC plus `esp_timer`, stündlicher Abgleich), Zeitzone
  Europe/Berlin mit Sommerzeit (newlib `TZ`, RTC in UTC), Spielzeit in Minuten
  (Echtzeit-Timer alle 60 s); Befehle `time offset|warp` (Versatz der Wanduhr,
  Sprung z. B. `time warp +30m` über die Nachrechen-Funktion). Der Sprung
  rechnet in Paketen mit Watchdog-Pause. Kein Zeitraffer, kein Einfrieren.
- **Dateien:** `src/core/clock.*`, `src/debug/`.
- **Abnahme:** `time warp +30m` rechnet 30 Spielminuten nach und das Tier
  steht danach wie nach 30 min Echtzeit; `time warp 3d` läuft durch, ohne
  dass der Watchdog auslöst.

### F5 Spielstand und Heartbeat

- **Ziel:** Format nach [[plan_system_entwurf#Persistenz]] in `core/savestate`, Speichern und
  Laden über NVS in `hal/storage`, Heartbeat jede Minute, Ermittlung der
  Aus-Dauer beim Start, Schnittstelle zur Spiellogik für das Nachrechnen
  (Regeln selbst im Spiellogik-Plan). Befehle `save`, `load`, `wipe`,
  `state`, `poweroff <dauer>`.
- **Abnahme:** Werte per `set` ändern, Strom trennen, wieder einschalten: Die
  Werte sind da, das Log meldet die Aus-Dauer. Ein absichtlich beschädigter
  Spielstand führt zu „Neu“ mit Log-Eintrag.

### F6 Persistentes Ereignis-Log

- **Ziel:** Ringpuffer mit 16-Byte-Einträgen in der Rohpartition `log`
  (256 KB, aus F17), Kopfsuche beim Start, Ereignis-Katalog als Header, Schnappschuss alle
  15 Spielminuten; `log dump|clear`; Dekoder im Host-Werkzeug (Text/CSV).
- **Abnahme:** Gerät ohne Monitor eine Weile laufen lassen, danach liefert
  `log dump` die Einträge lückenlos mit Uhrzeit; nach dem Umlauf des Rings
  verschwinden nur die ältesten.

### F7 Display-HAL

- **Umgesetzt in [[plan_system_gfx]] (GFX6):** Display-HAL mit `PixelSink`,
  zwei DMA-Puffern und Testbild ([[arch_display]]); Backlight nur an/aus, das
  Dimmen über LEDC bleibt hier offen. Die Abnahme am Gerät ist bis auf die erneute
  Farbprüfung erledigt ([[plan_system_gfx]], Abschnitt „Abnahme am Gerät“).
- **Ziel:** ST7789 über `esp_lcd` (SPI 40 MHz, DMA): Init mit RGB,
  Invertierung, Offset 20, Querformat 280×240 (Panel 240×280, gedreht); Fenster setzen, Pixelstreifen senden
  (asynchron, mit Fertig-Meldung); Backlight an GPIO22, dimmbar über LEDC.
- **Dateien:** `src/hal/display.*`, `h/app_config.h`.
- **Abnahme:** Testbild (Farbbalken, Rahmen am sicheren Bereich) erscheint
  ohne vertauschte Farben (Nutzer).

### F8 Grafik-Engine

- **Teilweise erledigt in [[plan_system_gfx]]:** Szenen-Engine mit
  Streifen-Renderer, Palette, Font, Platzhaltern und PC-Vorschau stehen
  (GFX3, GFX5; [[arch_gfx]], [[spec_gfx]]), ebenso Teilbilder mit eigenem
  Takt (GFX4) und die Demo-Szenen am Gerät (GFX7); der Screenshot über die
  Konsole bleibt hier.
- **Ziel:** Palette, Objekt-Pool, Dirty-Rects, Streifen-Renderer mit
  Doppelpuffer, Objekt-Typen nach [[plan_system_entwurf#Grafik-Engine]], Pixel-Font,
  Screenshot über die Konsole (`screen`), PNG-Umsetzung im Host-Werkzeug.
- **Dateien:** `src/gfx/`, `tools/dbg/`.
- **Abnahme:** eine Demo-Szene mit bewegtem Sprite und Balken läuft
  flackerfrei; Bildrate und Zeit je Vollbild stehen im Log; der Screenshot
  gleicht dem Display.

### F9 Asset-Pipeline

- **Ziel:** Grafikformat der echten Grafiken (wird geklärt, wenn sie
  kommen), Konverter nach C-Header mit `const`-Arrays (landen im Flash),
  Bazel-Regel, die den Konverter mit dem Python der Toolchain aufruft. Bis
  dahin zeichnet die Engine für jede Sprite-Kennung einen beschrifteten
  Platzhalter-Kasten ([[plan_system_gfx]]); eigene Platzhalter-Grafiken gibt
  es nicht.
- **Dateien:** `assets/`, `tools/assets/`, `src/gfx/`.
- **Abnahme:** Build grün; die Flash-Größe der Assets steht in der Map-Datei
  bzw. im Log von F0.

### F10 Tasten

- **Ziel:** Abfrage von GPIO34/35/39 im Takt (keine Interrupts, s. Risiken),
  Entprellung, kurz/lang, Kombinationen (L+R 5 s bzw. 6 s), Einspeisen per
  `btn`. Jeder Druck mit GPIO-Nummer im Log, um die offene Zuordnung L/M/R
  zu klären.
- **Abnahme:** Der Nutzer drückt L, M, R; das Log zeigt die Zuordnung, die in
  [[arch_hardware]] nachgezogen wird.

### F11 UI-Gerüst

- **Ziel:** Screens als tabellengetriebener Zustandsautomat (Zustand × Taste →
  Folgezustand und Aktion) nach dem Tasten-Diagramm; jeder Screen zunächst
  als Platzhalter (Titel, Auswahl, Rückweg). Aktionen rufen noch keine
  Spielregeln, nur Log-Einträge.
- **Dateien:** `src/ui/`.
- **Abnahme:** Mit `btn` bzw. echten Tasten lassen sich alle Übergänge des
  Diagramms abgehen; der Screenshot jedes Screens liegt als PNG vor.

### F12 Ruhezustand

- **Ziel:** Nach 2 min ohne Tastendruck (einstellbar, gilt in jedem Screen, ein laufendes
  Minispiel wird abgebrochen und zählt nicht)
  Display in den Schlafmodus, Backlight aus, Gerät in den Light Sleep. Wecken durch jede Taste (der Druck wird verbraucht, Ziel ist das
  Zimmer) und per Timer für den Heartbeat (alle 5 min, einstellbar). Bei jedem
  Aufwachen: Wanduhr aus der RTC, Nachrechnen der Minuten im Modus
  „Gerät an“, Heartbeat schreiben. Konsolenbefehle `sleep now` und
  `sleep timeout <dauer>`; die Konsole selbst hält das Gerät wach, solange
  Zeichen ankommen.
- **Dateien:** `src/core/` (Nachrechnen, Zeitlimit), `src/hal/` (Schlafmodus,
  Weckquellen, Display-Schlaf), `src/ui/`.
- **Abnahme:** Das Display geht nach 2 min aus; ein Tastendruck zeigt das
  Zimmer mit nachgerechneten Werten; das Log zeigt Schlaf- und
  Weckereignisse mit Ursache (Taste oder Timer).

### F13 Scheduler

- **Umgesetzt in [[plan_system_gfx]] (GFX1, GFX2):** Scheduler (Echtzeit,
  [[spec_sched]]), `power::idle`, `main.cpp` und `app.*` ([[arch_firmware]]);
  der Konsolenbefehl `timers` fehlt bis F2, die Abnahme am Gerät steht aus.
- **Ziel:** `src/core/sched` nach [[plan_system_entwurf#Scheduler]];
  `hal/power` wartet wach per `vTaskDelay` bis zur nächsten Fälligkeit
  (Schlaf in F12); `main.cpp` in der Form aus dem Entwurf, Verdrahtung in
  `src/app.*`; Konsolenbefehl `timers`, sobald F2 steht.
- **Dateien:** `src/core/sched.*`, `src/hal/power.*`, `src/app.*`, `src/main.cpp`.
- **Abnahme:** Build grün; Demo-Timer laufen; Löschen bzw. Neustarten im
  eigenen Rückruf und ein voller Pool führen nicht zum Absturz.

### F17 Partitionstabelle ohne OTA

- **Ziel:** eigene Partitions-CSV im Repo (Ort so, dass das Attribut
  `partition_table` der Build-Regel darauf zeigt statt auf
  `@esp_tools//:partitions/default.csv`, [[arch_build_firmware]]);
  `gen_esp32part.py` baut `partitions.bin`. Aufteilung: `nvs` 0x9000 (20 KB), kein
  `otadata`, `factory`-App ab 0x10000 mit 0x3A0000 (3,625 MB), Rohpartition
  `log` (Typ `data`, eigener Subtyp) ab 0x3B0000 mit 0x40000 (256 KB, Ring des
  persistenten Ereignis-Logs, F6), `coredump` ab 0x3F0000 mit 0x10000. Die
  sdkconfig-Option für den Bootloader-Rollback wird damit gegenstandslos.
- **Dateien:** neue CSV (z. B. `tools/esp/partitions.csv`), `src/BUILD.bazel`
  bzw. die Build-Regel, `tools/ps/verify-image.ps1`.
- **Abnahme:** Build grün; `partitions.bin` entsteht aus der neuen CSV;
  `verify-image.ps1` vergleicht `partitions.bin` mit der eigenen CSV statt mit
  der PlatformIO-Referenz (`firmware.bin` war nie golden); der Flash-Dry-Run
  zeigt dieselben Offsets; der Nutzer flasht einmal per USB (ein vollständiges
  Löschen ist nicht nötig, der alte Inhalt von `app1` und `spiffs` bleibt
  ungenutzt); das Boot-Log ist unverändert.

### F15 Test-Kind

- **Schon geliefert (S7):** `testkind` gegen `pflege_sim --console`
  (Transport-Schnittstelle, Lockstep, `--compare`, `--log`; [[arch_sim_konsole]]).
- **Schon geliefert (debugMonitor-Anbindung):** Die Anbindung des Repos an den
  debugMonitor ist die Grundlage für den Transport ([[arch_build_umgebung#debugMonitor finden]],
  [[arch_build_firmware#debugMonitor-Anbindung]]); der Transport selbst fehlt.
- **Ziel (fehlt noch):** Transport zum Gerät über debugMonitor (Standard),
  wahlweise direkt seriell nach `release` des Ports; Tasten-Modus des
  Test-Kinds, CSV-Protokoll ([[plan_system_debug#Test-Kind]]).
- **Dateien:** `tools/sim/`, `src/debug/`.
- **Abnahme:** ein Leben am Gerät im Lockstep ohne Hand am Gerät; die
  Kennzahlen gleichen dem Lauf gegen das PC-Programm.

## Tests und Risiken

- **Test:** `.\bz.ps1 build //...` nach jedem Task. Funktion prüft der Nutzer
  am Gerät (Abnahmen oben); `core` bleibt plattformneutral und läuft als
  C++-Simulator auf dem PC ([[plan_sim]]).
- **verify-image:** `firmware.bin` ist nur für den Referenz-Sketch golden;
  `partitions.bin` wird ab F17 gegen die eigene CSV geprüft.
- **RTC-Modul:** Das DS3231-Modul (ZS-042) läuft an 3,3 V, die Pull-ups
  ziehen dann nur auf 3,3 V. Seine Ladeschaltung lädt die Knopfzelle; mit
  einer CR2032 muss sie raus ([[arch_hardware]]). Ein DS1307 bräuchte 5 V und
  einen Pegelausgleich auf I2C.
- **Gangfehler:** DS1307 rund ±20 ppm (etwa eine Minute im Monat), DS3231
  ±2 ppm. Für Tests unkritisch.
- **GPIO36/39-Erratum:** GPIO39 kann bei aktivem ADC falsche Interrupts
  auslösen; deshalb Abfrage statt Interrupt.
- **DMA-Speicher:** Die Streifenpuffer müssen in internem, DMA-fähigem RAM
  liegen (`heap_caps_malloc` mit `MALLOC_CAP_DMA`).
- **Strapping-Pins:** GPIO2 und GPIO15 hängen am Display; startet das Flashen
  nicht, ist GPIO2 der erste Verdächtige (bekannt).
- **Spielstand-Format ändert sich:** Es gibt keine Migration; nach jedem
  Formatwechsel beginnt ein neues Spiel, auch auf dem fertigen Gerät.
  Firmware-Updates, die das Format ändern, beenden also das laufende Leben.
- **Debug-`set` umgeht Regeln:** Die Registry klemmt auf gültige Bereiche;
  jede Änderung landet im persistenten Log, damit Testläufe erkennbar sind.
- **Schlaf und serielle Konsole:** Im Schlaf hört der ESP32 nicht auf die
  USB-Seriell-Verbindung; Befehle gehen erst nach einem Tastendruck oder
  Timer-Wecken. Für Testläufe lässt sich der Ruhezustand per Konsole
  abschalten.
- **Lange Sprünge:** `time warp` über Tage braucht Pakete mit Pausen, sonst
  löst der Task-Watchdog aus.
- **App-Größe:** Die App hat einen Slot von rund 3,6 MB (F17); Grafiken
  liegen als Konstanten in der Firmware, komprimiert (Format in F9).

## Doku-Impact

Für das spätere Nachziehen durch `doc-sync`, je Task:

- **arch:** `arch_firmware` (Schichten, Module, Hauptschleife, Scheduler,
  Start), bei Bedarf geteilt in Grafik, Zeit, Debug;
  [[arch_hardware]]: Taster-Zuordnung aus F10; [[arch]]-Hub verlinkt.
- **spec:** `spec_debug_konsole` (Firmware-Befehle; das Protokoll steht
  schon in [[spec_sim#Konsolen-Protokoll]]),
  `spec_spielstand` (Binärformat, Version, CRC), `spec_log`
  (16-Byte-Eintrag, Ereignis-Katalog), `spec_assets` (Grafikformat).
- **howto:** `howto_debug` (Konsole, Host-Werkzeug, Log, Screenshot, Zeit,
  Test-Kind).
- **CLAUDE.md:** Test-Kind-Läufe sind Gerätezugriff wie Flashen.
- **research:** Speicher-Basis aus F0 als Befund 9.x.
- **Topics:** Firmware-Notes tragen vorerst `topic: system`; ein eigenes
  Topic nur nach Eintrag in [[topics]] und [[index]].

Entscheidungen und Konzept-Folgen sind schon eingetragen ([[decisions]],
[[konzept_spiel_tag#Wenn das Gerät aus ist]], [[konzept_spiel_bedienung]]).

## Offene Entscheidungen

Stehen in [[open-questions]]. Für den Start von F0 bis F2 und F7 bis F8
blockiert keine davon; F9 braucht eine Entscheidung zum Grafikformat,
sobald echte Grafiken kommen. Die Asset-Liste enthält für die Eule einen eigenen
Fisch (Platzhalter in anderer Farbe oder anderem Modell, später ersetzbar).
