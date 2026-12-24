---
type: arch
topic: system
status: aktuell
---

# Architektur: PC-Simulator der Firmware

Der Simulator `tamasim` lässt die Firmware ohne Board auf dem PC laufen: dieselbe
Verdrahtung (`src/app.cpp`, `commands.cpp`, `gameplay.cpp`, `timekeeping.cpp`), derselbe Spielkern
(`src/core`), dieselbe Visualisierung (`src/visu`, `libs/LUXEL`) und derselbe
Logger, nur auf PC-Fassungen der Hardware-Schicht und der Plattform-Naht. Das Display
erscheint in einem Fenster (Win32 GDI, keine zusätzliche Bibliothek) oder als
Screenshot. Ist-Stand, datumsfrei. Bedienung: [[howto_pcsim]]; Bauziele:
[[spec_build]]; das Gerüst, das er nachbildet: [[arch_firmware]]; das Warum:
[[decisions]].

Der Simulator ersetzt den Test am Gerät **nicht**: Er zeigt, ob die Logik und das
Bild stimmen, nicht, ob die Hardware sich gleich verhält ([[#Was nicht nachgebildet wird]]).

## Aufbau

```text
tools/pcsim/main.cpp      Programm: Optionen, Hauptschleife, Konsole (stdin), Fenster oder Headless
tools/pcsim/window.*      Fenster (Win32 GDI): Bild mit ganzzahligem Faktor und runden Ecken des Panels, Tasten
tools/pcsim/script.*      Formatbeschreibung (Kopf von script.h) und Text-Helfer
tools/pcsim/usecase*      Leser (usecase_parse.cpp) und Läufer (usecase_run.cpp) der Usecase-Dateien (--script)
tools/pcsim/capture.*     fängt stdout ab, um das Level jeder Log-Zeile zu lesen
tools/pcsim/shot.*        Screenshots (PPM, BMP)
tools/pcsim/pixelcheck.cpp  Bildvergleich
src/app.*, commands.*, timekeeping.*, gameplay.*, minigame_run.*   unverändert die Firmware-Verdrahtung (//src:app_pc)
src/hal/pc/               PC-Fassung der Hardware-Schicht
src/platform/             Plattform-Naht platform.h, PC-Zustand pchost, Arduino-Ersatz shim
libs/NexLogMonitor        Logger, Kern unverändert (//libs/NexLogMonitor:NexLogMonitor_host)
```

`tamasim` ruft `app::boot()` und `app::run()` auf, wie `main.cpp` am Gerät `setup()`
und `loop()`; eine eigene `main.cpp` der Firmware gibt es für den PC nicht.

## Plattform-Naht

`src/platform/platform.h` (Namespace `platform`) bündelt, was die Verdrahtung außer
der Hardware-Schicht und dem Logger vom Chip braucht:

- **Zeit:** `nowUs()`, `nowMs()` (Zeitquelle des Scheduler), `cpuUs()` (echte Zeit zum
  Messen von Rechendauern), `delayMs()`.
- **Speicherzahlen** für den Speicherbericht im Log: freier Heap, kleinster freier
  Heap, größter freier Block, freier DMA-Speicher, `.data`- und `.bss`-Größe.
- **Serielle Konsole:** `serialBegin`, `attachLogger` (verbindet den Logger, schreibt
  den Boot-Marker), `serialAvailable`, `serialRead`, `serialFlush`.
- **Zeitquellen** für WorldTime: monotone Uhr, RTC, NTP, behaltene Systemzeit sowie
  `rtcBegin()` und `rtcDescription()`.
- `kIsSimulator`: `true` nur in der PC-Fassung.

Es gibt zwei Implementierungen:

| Datei | Plattform | Inhalt |
|---|---|---|
| `platform_esp32.cpp` | ESP32 | `esp_timer`, `heap_caps`, `Serial`, DS3231, SNTP, behaltene Systemzeit |
| `platform_pc.cpp` | PC | simulierte Zeit, Konsolen-Warteschlange, Heap-Zahlen 0, der PC-Takt als RTC, kein NTP |

Dadurch binden `app.cpp`, `commands.cpp`, `gameplay.cpp` und `timekeeping.cpp` weder `Arduino.h` noch
`esp_*.h` ein.

### pchost und shim

- **`pchost`** (`pchost.h`, nur Windows-API) ist der PC-Zustand, den Plattform-Naht,
  PC-Hardware-Schicht und das Programm teilen: simulierte Zeit, Tastenzustand,
  Konsolen-Warteschlange (gefüllt vom Lese-Thread für stdin und vom Skript), Neustart,
  Pfade (Zustandsordner), Farbausgabe und der Haken `pump()`, über den Fenster oder
  Skript-Läufer bedient werden, während die Anwendung wartet.
- **`shim`** (`src/platform/shim/`) ist ein kleiner Arduino-Ersatz (`Arduino.h` mit
  `String`, `millis`, `Serial`; `SoftwareSerial.h`; `esp_system.h`). Mit ihm baut der
  Logger NexLogMonitor als `NexLogMonitor_host` **ohne Änderung**: Kern-Dateien und
  `LogOut_ESP32.cpp` werden mit `__ESP32__` übersetzt, nur die Arduino-freien Teile
  (kein `LogOut_ArduinoRS232`). `Serial` schreibt nach stdout und reicht jede Zeile
  an `pchost::deliverLine` (für `expect` im Usecase).

## PC-Hardware-Schicht (`src/hal/pc`)

Dieselben Schnittstellen wie `src/hal` (Header unverändert, `display.h` ist
plattformneutral, [[arch_display]]), Ziel `//src/hal:hal_pc`:

| Datei | Verhalten |
|---|---|
| `display_pc.*` | `display::Display` schreibt die RGB565-Streifen (Bytes vertauscht, wie am SPI) in einen Bildpuffer 280×240; wie der ST7789 behält er das Bild bei `sleep()` |
| `buttons_pc.cpp` | die „Pins“ sind die Tasten des Fensters bzw. des Usecases; Entprellung, Einzeldruck beim Loslassen (`input::SinglePress`), virtuelle Tasten der Konsole und Verschlucken des weckenden Drucks sind derselbe Code wie am Gerät; im schnellen Betrieb der Minispiele ([[arch_firmware#Schnelle Tasten in der Runde]]) läuft kein Timer, `takeFast()` tastet die seit dem letzten Aufruf fälligen Werte ab (in virtueller Zeit deterministisch) |
| `power_pc.cpp` | `idle` und `lightSleep` sind Wartezeiten, in denen Fenster, Konsole und Zeit bedient werden; Weckgrund Taste, Konsole (`Uart`) oder Timer |
| `system_pc.cpp` | NVS als Textdatei `_build/pcsim/nvs.txt` (Ordner mit `--state-dir`), Boot-Zähler darin; Reset-Grund POWERON beim ersten Start, SW nach `reboot` (der Simulator startet sich neu) |
| `storage_pc.cpp` | Blobs (Spielstand, gewählter Grad) im Speicher; mit `--save <datei>` zusätzlich in dieser Textdatei (`namespace/key=<hex>`), ein neuer Start findet sie |
| `wlan_pc.cpp` | kein Netz: die Schnittstelle meldet „aus“, die Firmware läuft wie mit `APP_WLAN_STATUS=0` |

## Zeit

Zwei Betriebsarten, gewählt mit `--headless`:

- **Fenster, Echtzeit:** Die simulierte Zeit läuft mit der PC-Uhr mal `--speed`.
  Anhalten (P) und Einzelschritt (`.`, 50 ms) sind möglich. Die Anwendung wartet
  wirklich.
- **Headless, virtuell:** Die Zeit rückt nur, während die Anwendung wartet (`idle`,
  `lightSleep`); das Warten springt sofort zum nächsten Ereignis. Läufe sind
  deterministisch und so schnell, wie der PC rechnet. Der Skript-Läufer setzt die Zeit
  seines nächsten Schritts als Grenze.

Die Weltzeit der simulierten RTC beginnt bei `--utc` oder der PC-Uhr; das Zimmer folgt
der Ortszeit Europe/Berlin wie am Gerät. Die Aus-Zeit eines Spielstands (`--save`) ist die Differenz
zweier Weltzeiten; ein späteres `--utc` simuliert eine Pause.

## Usecases und Screenshots

`--script` führt eine Usecase-Datei in simulierter Zeit aus: Tasten, Konsolenzeilen,
Wartezeiten, Screenshots und Prüfungen der geloggten Zeilen ([[spec_test]]); Exit-Code 0,
wenn alle Prüfungen hielten, `--check` nur liest, `--report` schreibt das Ergebnis. Warnungen
und Fehler erkennt der Läufer am Level der Zeile: Der Logger nennt es nur als Farbcode, deshalb
läuft stdout durch `capture.*` und der Simulator erzwingt Farbcodes
(`pchost::forceColorOutput`). Für `restart` startet das Programm sich selbst neu und übergibt
dem nächsten Teil den Stand der Prüfung. Screenshots
sind der rohe 280×240-Bildpuffer (PPM oder BMP, ohne Skalierung und ohne Eckenmaske).

### Bildvergleich

`//tools/pcsim:pixelcheck` rendert einen Zustand (Ei-Auswahl oder Zimmer) direkt über
`visu` und LUXEL, wie `src/app.cpp` es tut, aber ohne Plattform- und Hardware-Schicht,
und vergleicht ihn Pixel für Pixel mit einem Screenshot des Simulators. Er belegt, dass
das Bild des Simulators das der Bibliothek ist.

## Was nicht nachgebildet wird

Der Simulator ist keine Garantie für gleiches Verhalten am Gerät. Nicht nachgebildet
sind:

- **CPU-Geschwindigkeit und SPI/DMA-Zeiten des ESP32:** Rechenintensives (z. B. das
  Erzeugen der Eule) läuft am PC viel schneller; Zeiten stimmen nicht.
- **RAM und Heap:** Die Speicherzahlen im Log sind 0; Speichergrenzen und
  Fragmentierung zeigen sich nur am Gerät.
- **Light Sleep des Chips:** Er ist nur eine Wartezeit mit denselben Weckgründen; der
  Stromsparmodus selbst und sein Verhalten (z. B. Uhr im Schlaf) nicht.
- **WLAN und NTP:** keine Verbindung, kein Abgleich; Zugangsdaten und Verbindungsaufbau
  bleiben ungeprüft.
- **I²C und DS3231:** Die RTC ist die PC-Uhr; Bus, Adresse und Batteriepufferung sind
  nicht geprüft.
- **Verlust des Weckzeichens an der seriellen Schnittstelle** und alles Elektrische:
  Verdrahtung, Tastenprellen der echten Taster, Display-Anschluss, Spannung.

Der Test am Gerät (Flashen, [[howto_build_flash]]) bleibt die Abnahme.
