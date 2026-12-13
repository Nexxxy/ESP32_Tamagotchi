---
type: plan
topic: system
status: aktiv
---

# Plan: Firmware-Architektur — Entwurf

Teil von [[plan_system]]: der technische Entwurf hinter den Tasks F0 bis F14;
Log, Debug-Konsole und Test-Kind stehen in [[plan_system_debug]]. Die Tasks
stehen in [[plan_system]], die offenen Fragen in [[open-questions]].

## Schichten und Module

```text
src/main.cpp     setup/loop: nur boot, run und idle (s. Hauptschleife)
src/app.*        Verdrahtung: Start in zwei Stufen, meldet die Takte der Module an
src/core/        plattformneutral, kein Arduino/IDF-Include (später auf dem PC testbar)
  sched          Scheduler „MicroTimerLib 2“: Timer-Pool, Zeitbasen, nächste Fälligkeit
  game/          Tierzustand, Regeln im Minutentakt, Aktionen, Aus-Zeit-Nachrechnung
  clock          Spielzeit und Wanduhr, Debug-Eingriffe (Versatz, Tempo, Sprung)
  balance        Balancing-Struktur im RAM; Standardwerte beim Build aus
                 tools/html-helper/sim-config.yml erzeugt, per Konsole änderbar
  savestate      Format des Spielstands (Version, CRC), ohne Speicherzugriff
src/gfx/         Grafik-Engine: Palette, Objekte, Dirty-Rects, Streifen-Renderer, Font
src/ui/          Screens als Zustandsautomat nach dem Tasten-Diagramm
src/hal/         einzige Schicht mit Hardwarezugriff
  display        ST7789 über esp_lcd (SPI, DMA), Fenster + Pixelstreifen senden
  buttons        GPIO 34/35/39 abfragen, entprellen, lang/kurz, Kombinationen
  rtc            DS1307/DS3231 über IDF-I2C
  storage        NVS (Spielstand, Heartbeat), Rohpartition (Log-Ring)
  power          warten bis zur nächsten Fälligkeit, Light Sleep, Weckquellen
  ota            WLAN und OTA-Empfang (Start-Fenster; Entwicklung: solange das Display an ist)
  sound          MP3-Modul über UART2 (später)
src/debug/       serielle Konsole, Variablen-Registry, Log-Ausgabe
assets/          Quelldateien der Grafiken (Format mit den echten Grafiken zu klären)
tools/assets/    Konverter Grafik -> C-Header (Python-Standardbibliothek), Bazel-Regel
tools/dbg/       Host-Werkzeug: Befehle senden, Log und Screenshot holen (über debugMonitor, REST)
```

Jedes Modul ist ein eigenes `cc_library` in Bazel; `core` hängt nicht am
Arduino-Core. Arduino-Bibliotheken werden nicht vendort; Hardwarezugriff geht
direkt über die ESP-IDF-Treiber.

**Hauptschleife:** eine kooperative Schleife in `loop()`, keine eigenen
FreeRTOS-Tasks (die internen Tasks von WLAN und HTTP-Server im
Start-Fenster ausgenommen). Alles, was regelmäßig oder später passieren
soll, meldet sich beim Scheduler an ([[#Scheduler]]); die Schleife führt nur
fällige Timer aus und wartet dann bis zur nächsten Fälligkeit. Eine Schleife
braucht keine Sperren und bleibt nachvollziehbar; die DMA des Displays läuft
im Hintergrund. Skizze:

```cpp
// src/main.cpp
void setup() {
    app::boot();                        // Stufe 1: Log, WLAN, OTA-Fenster; plant app::start in 5 s
}

void loop() {
    sched::run();                       // fällige Timer ausführen
    power::idle(sched::nextWakeMs());   // wach warten oder schlafen bis zur nächsten Fälligkeit
}

// src/app.cpp, Stufe 2 (einmalig)
void app::start() {
    ota::afterWindow();                 // Release: WLAN aus; Entwicklung: an, solange das Display an ist
    rtc::init(); clock::init(); savestate::load(); display::init(); gfx::init(); ui::init();
    sched::every(10, "tasten", buttons::poll);
    sched::every(33, "bild", gfx::frame);
    sched::everyGame(1, "spielminute", game::minute);
    sched::every(60000, "heartbeat", savestate::heartbeat, sched::WAKES);
    sched::after(60000, "ota-ok", ota::confirmImage);
}
```

## Speicherbudget (Schätzung, F0 misst nach)

| Posten | Ort | Größe |
|---|---|---|
| Freier Heap nach dem Start, ohne WLAN/Bluetooth | RAM | rund 280–300 KB (Messung in F0) |
| Palette 256 × RGB565 | RAM | 512 B |
| Render-Streifen: 2 × 240×20 Pixel RGB565 (DMA, Doppelpuffer) plus 240×20 Index | RAM (DMA-fähig) | rund 24 KB |
| Szene: fester Objekt-Pool (z. B. 64 Objekte), Dirty-Rect-Liste | RAM | unter 2 KB |
| Tierzustand, Uhr, Balancing-Struktur | RAM | unter 1 KB |
| Konsole (Zeilenpuffer), Log-Ring für Soft-Resets (`RTC_NOINIT`) | RAM | rund 3 KB |
| Scheduler: 32 Plätze zu rund 40 B | RAM | rund 1,3 KB |
| WLAN-Stack: im Start-Fenster; in der Entwicklungsphase, solange das Display an ist | RAM | rund 50 KB |
| Tier-Sprites: 3 Arten × 5 Stufen × ~8 Animationen × 3 Phasen, 32×32 bei 4 bit | Flash | rund 180 KB |
| Zimmer als 8×8-Kacheln, Icons, Pixel-Font 5×7 | Flash | unter 30 KB |
| App-Partition (zwei Slots für OTA) | Flash | je 1,25 MB |
| App mit WLAN-Stack (rund 500–600 KB), Spiel und Platzhaltern | Flash | rund 1 MB (F14 misst) |

Zum Vergleich: ein voller Bildpuffer in 16 bit kostet 134 KB RAM, ein
gespeicherter Vollbild-Hintergrund in 16 bit 134 KB Flash. Beides vermeidet
die Engine.

## Grafik-Engine

- **Kein voller Bildpuffer, sondern Streifen.** Für jeden geänderten Bereich
  (Dirty-Rect) rendert die Engine Streifen von z. B. 20 Zeilen: Hintergrund
  füllen, alle Objekte zeichnen, die den Streifen schneiden (nach Ebene
  sortiert, geclippt), Palette auf RGB565 umsetzen, per DMA in das
  Display-Fenster schicken. Während die DMA einen Streifen sendet, rechnet
  die CPU den nächsten. Das Bild entsteht im Puffer, bevor es gesendet wird:
  kein Flackern, und der ST7789 kann Fenster nativ, also sind partielle
  Refreshes umsonst.
- **8 bit als Palettenindex.** Das Panel selbst kennt nur 12, 16 oder
  18 bit; die Umsetzung passiert beim Senden über eine Tabelle mit 256
  Einträgen. Vorteile gegenüber RGB332: frei wählbare Farben (Pixel-Art lebt
  von wenigen, gut gewählten Tönen), und ein Palettentausch färbt das ganze
  Bild um, ohne neu zu zeichnen (Nacht, Blinken, Krank-Tönung). Assets
  speichern 1, 2 oder 4 bit je Pixel plus eine kleine Abbildung auf die
  globale Palette, das spart Flash zusätzlich.
- **Szenen statt Objekt-Pool:** Die Anzeige definiert je Zustand eine Szene
  (`clear`, `beginScene`, Elemente in Reihenfolge, `endScene`); die Engine
  zeichnet sie komplett und spielt ihre Animationen selbst ab, bis eine neue
  Szene kommt. Element-Typen: Sprite, Animation, Kasten, Text, Balken;
  Linie, Kreis, skalierte Bitmaps und Vektoren kommen bei Bedarf als weitere
  Typen dazu. Fester Speicher ohne `new`/`malloc` zur Laufzeit. Einzelheiten
  in [[plan_system_gfx_entwurf]] und [[spec_gfx]] (Entscheidung O1 in
  [[decisions]]).
- **Takt:** Die Engine stellt ihren Scheduler-Timer selbst auf den nächsten
  Phasenwechsel (Animationen mit 1 bis 5 fps), ohne festen Bildtakt; bei
  einem Phasenwechsel wird nur das Rechteck der Animation neu gezeichnet. Ein
  Vollbild braucht bei 40 MHz rund 27 ms.
- **Sicherer Bereich:** Die Glasfläche hat gerundete Ecken (Radius rund
  26 px); die Engine kennt den sicheren Bereich als Konstante.
- **Screenshot:** Dieselben Streifen gehen statt an das Display als Indizes
  über die Konsole; das Host-Werkzeug baut daraus ein PNG. So lassen sich
  Screens ohne Kamera prüfen und dokumentieren.

## Zeit

- **Wanduhr:** Beim Start aus der RTC gelesen, dazwischen über `esp_timer`
  fortgeschrieben und stündlich mit der RTC abgeglichen. RTC in UTC, Anzeige
  und Tag/Nacht in Ortszeit über die Zeitzone Europe/Berlin mit
  Sommerzeit-Regel (newlib `TZ`); die Umstellung passiert automatisch. Ist die RTC ungültig (DS1307: Bit „Clock
  Halt“, DS3231: Flag „Oscillator Stop“), geht das Gerät in „Uhr stellen“;
  gestellt wird vorerst über die Debug-Konsole (`time set`), ein Stell-Screen
  kommt mit der Bedien-Feinplanung.
- **Spielzeit:** zählt nur Minuten mit eingeschaltetem Gerät; daraus folgen
  Alter und die Uhren des Tieres (Ei, Heil-Buff, Einschlafen, Nickerchen);
  in der Aus-Zeit pausieren sie. Das Ende der Betreuung nach 10 h läuft nach
  der Wanduhr; Kalender-Regeln gibt es im Kern keine mehr („einmal am Tag“
  gilt nur im Kind-Modell des Simulators).
- **Spiellogik im Minutentakt** wie der Simulator: Eine Funktion rechnet eine
  Minute; Laufen, Nachrechnen und Zeitsprung nutzen sie alle. So bleiben
  Gerät und Simulator vergleichbar.
- **Debug-Eingriffe:** Versatz der Wanduhr (Nacht testen, ohne die RTC zu
  verstellen), Tempo (z. B. ×60: eine Spielstunde je Minute), Einfrieren,
  Sprung um N Minuten (gerechnet in Paketen, damit der Watchdog nicht
  auslöst) und eine simulierte Aus-Zeit („Stecker ziehen“ ohne Stecker).

## Scheduler

„MicroTimerLib 2“: Aufbau und Begriffe der MicroTimerLib aus `projekt_UHR`
bleiben, die Schwachstellen ersetzt die Architektur.

| MicroTimerLib 1.0 | MicroTimerLib 2 |
|---|---|
| `TimeManager` mit `tick()` in `loop()` | bleibt: `sched::run()` |
| `Timer`, `ToggleTimer`; einmalig, zyklisch, Startversatz, Priorität bei gleicher Fälligkeit | bleibt (Wechsel-Timer z. B. fürs Blinken) |
| `new` je Timer, `std::list` | fester Pool mit 32 Plätzen, kein Heap |
| `Timer*`, Einmal-Timer löschen sich selbst | Handle (Platz plus Generation); ein veraltetes Handle ist wirkungslos statt gefährlich |
| `millis()` in 32 bit, Überlauf nach 49,7 Tagen | `esp_timer_get_time()` in 64 bit (µs), läuft auch im Light Sleep weiter |
| Rückruf `int (*)()` ohne Kontext | `void (*)(void* ctx)` |
| zyklisch ab „jetzt“ neu gestartet (Drift) | feste Taktung: nächste Fälligkeit = letzte + Periode; verpasste Läufe werden zu einem zusammengefasst |
| Ändern im Rückruf (`Restart`, `Delete`) bringt die Liste durcheinander | erlaubt, auch am eigenen Timer |
| `VT_TICK` (virtuelle 5-s-Ticks) | Zeitbasis Spielzeit |
| hängt an der eigenen Log-Lib und `__ESP32__` | Kern plattformneutral in `core`, Zeitquelle von außen |

Neu dazu:

- **Drei Zeitbasen.** *Echtzeit* für kurze Abstände (Tasten, Bild,
  Zeitlimit). *Spielzeit* in Spielminuten: folgt `time scale`, `freeze` und
  `warp` von selbst (Spielminute, Autospeichern alle 5 Spielminuten). Bei
  einem Sprung feuert ein Spielzeit-Timer einmal, nachgerechnet wird über die
  Nachrechen-Funktion. *Uhrzeit* nach der Wanduhr, z. B. „20:00“ oder
  „Mitternacht“ für Kalender-Regeln; sie vergleicht direkt mit der Wanduhr
  und bleibt so auch nach `time set`, Zeitumstellung und Schlaf richtig.
- **Weck-Kennung.** Nur Timer mit `WAKES` (Heartbeat) bestimmen, wann das
  Gerät aus dem Light Sleep aufwacht; alle anderen warten, bis es ohnehin
  wach ist, und laufen dann einmal. Das Bild-Timing weckt also nie.
- **Gruppen.** Ein Screen meldet seine Animations-Timer unter seiner Gruppe
  an; beim Verlassen räumt `sched::cancelGroup()` sie ab, so bleibt kein
  Timer liegen.
- **Nächste Fälligkeit.** `nextWakeMs()` liefert die Zeit bis zum nächsten
  Timer; `power::idle()` wartet wach per `vTaskDelay` (die CPU ruht statt zu
  kreisen) oder schläft mit Display aus bis zum nächsten Weck-Timer.
- **Diagnose.** `timers` zeigt je Timer Name, Basis, Restzeit, Zähler und die
  längste Laufzeit des Rückrufs, dazu den Höchststand des Pools. Ein voller
  Pool liefert ein ungültiges Handle und einen Log-Fehler, keinen Absturz.

**Wie viele Plätze:** gleichzeitig aktiv sind geschätzt rund 25 Timer:
Tasten, Konsole, Bild, Zeitlimit Display, 4–6 Animationen je Screen, 2–3 im
Minispiel, Meldungen, Spielminute, Autospeichern, Heartbeat, RTC-Abgleich,
Log-Puffer, 3–4 Uhrzeit-Timer, OTA-Fenster und Image-Bestätigung, später
Sound. 16 Plätze wären knapp; 32 kosten rund 1,3 KB. Die Uhren des Tieres
(Ei, Heil-Buff, Nickerchen) sind keine Scheduler-Timer, sondern Teil des
Spielstands, weil sie Neustarts überleben müssen.

**Was die RTC beiträgt:**

- **Referenz für die Uhrzeit.** Der Scheduler misst mit `esp_timer`
  (Quarz) genau, aber im Light Sleep zählt der ESP32 mit seinem internen
  RC-Takt weiter, der um mehrere Prozent abweichen kann. Deshalb liest
  `clock` nach jedem Aufwachen und stündlich die DS3231 (±2 ppm) und
  korrigiert die Wanduhr; Uhrzeit-Timer und das Nachrechnen nutzen diese.
- **Kein Alarm als Weckquelle.** Die Alarme der DS3231 (Ausgang INT/SQW)
  bleiben unbeschaltet. Sie sparen im Light Sleep keinen Strom, denn der
  Schlaf-Timer des ESP32 läuft ohnehin; seine Ungenauigkeit (Sekunden je
  5 min) gleicht der RTC-Abgleich nach jedem Aufwachen aus. Nutzen hätte der
  Alarm erst, wenn die RTC einen ganz stromlosen ESP32 wieder einschaltet;
  das passt nicht, weil jede Taste wecken muss.
- **Nicht genutzt:** der 1-Hz-Takt an SQW (würde jede Sekunde wecken) und das
  EEPROM AT24C32 (4 KB, Reserve, z. B. für den Heartbeat ohne
  NVS-Schreibzugriffe).

## Start und OTA

Firmware-Updates per WLAN, abgesichert gegen eine Firmware, die schon beim
Start abstürzt.

- **Stufe 1, sofort** (`app::boot`): Serial und Log, Reset-Grund, NVS, WLAN
  als Station mit den Zugangsdaten aus NVS, OTA-Empfang, Ladebalken. Kein
  Spielcode. Ohne gespeicherte Zugangsdaten läuft nur der Ladebalken.
- **Ladebalken:** Das Display startet schon in Stufe 1 über die Display-HAL
  (F7), ohne Grafik-Engine: ein Rahmen und ein Balken aus gefüllten
  Rechtecken, der sich in 5 s füllt. Läuft ein Upload, zeigt er dessen
  Fortschritt in einer zweiten Farbe. Der Code in Stufe 1 bleibt bewusst
  klein und ändert sich selten, denn ein Fehler dort kostet das Fenster.
- **Fenster:** 5 s ab dem Einschalten. Damit das reicht, merkt sich das
  Gerät nach jeder Verbindung Kanal und BSSID des Routers in NVS und
  verbindet sich beim nächsten Mal ohne Suche (meist unter 1 s; optional
  feste IP statt DHCP). Läuft beim Ablauf ein Upload, wartet Stufe 2 bis zu
  seinem Ende.
- **Stufe 2, einmalig per Timer** (`app::start`): im Release OTA-Empfang
  und WLAN ganz aus (`esp_wifi_stop`, `esp_wifi_deinit`, gibt rund 50 KB RAM
  frei), dann RTC, Uhr, Spielstand, Display, Grafik, UI, Takte anmelden.
- **Entwicklungsphase:** WLAN und OTA-Empfang bleiben an, solange das
  Display an ist. Vor dem Light Sleep geht WLAN aus, nach dem Aufwachen
  verbindet es sich mit gemerktem Kanal und BSSID neu (unter 1 s). Die
  Hauptschleife fragt per Scheduler-Timer den OTA-Zustand ab: Beginnt ein
  Upload, hält sie das Spiel an, verhindert den Ruhezustand und zeigt den
  Fortschritt. Umgeschaltet wird beim Build (Schalter `ota_runtime`, in der
  Entwicklung an); die Grafik plant ihren RAM so, dass beides passt. Kostet
  wach rund 100 mA mehr, für die Entwicklung egal. Für das fertige Gerät
  stehen Tasten-Kombination oder Kippschalter im Backlog ([[plan]]).
- **Sicherheitsnetz 1:** Stürzt Stufe 2 ab, startet das Gerät neu und hat
  wieder 5 s Fenster für eine reparierte Firmware.
- **Sicherheitsnetz 2, Rollback:** Der Bootloader des SDK kann es schon
  (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`). Der Arduino-Core bestätigt
  ein neues Image sonst sofort beim Start; die Firmware überschreibt dafür
  die schwache Funktion `verifyRollbackLater()` und bestätigt erst nach
  Stufe 2 und 60 s stabilem Lauf. Stürzt die neue Firmware vorher ab, startet
  beim nächsten Reset die alte. Gilt nur für per WLAN eingespielte Images;
  nach dem Flashen per USB greift nur das Fenster.
- **Hänger:** Der Watchdog überwacht die Hauptschleife, sonst griffe bei
  einer hängenden Firmware keines der beiden Netze.
- **Wann es einen Neustart gibt:** Einschalten bzw. Akku leer, Absturz oder
  Watchdog, `reboot` über die Konsole, nach einem Update. Der Ruhezustand
  (Light Sleep) ist kein Neustart: RAM und Zustand bleiben, es gibt kein
  Fenster und keinen Ladebalken; im Release kostet WLAN also nur beim
  Einschalten rund 5 s Strom.
- **Zur Laufzeit:** `ota [min]` auf der Konsole öffnet das Fenster ohne
  Neustart; solange bleibt der Ruhezustand aus.
- **Übertragung (D4): eigener HTTP-Flasher.** Auf dem Gerät nimmt
  `esp_http_server` `POST /update` mit Token an und schreibt über
  `esp_ota_ops` in den freien App-Slot. Auf dem PC baut
  `bz run //src:ota` das Image und fragt das Gerät alle 200 ms an, bis es
  antwortet; dann lädt es sofort hoch. Ablauf: Befehl starten, dann das
  Gerät einschalten oder per `reboot` neu starten. Zieladresse und Token
  stehen in der git-ignorierten `.env.local.ps1`. Der PC baut die Verbindung
  auf, eine Firewall-Freigabe wie bei espota entfällt.
- **Zugangsdaten:** SSID, Passwort und OTA-Token in NVS, gesetzt per
  `wifi set` über die Konsole; das Token für den PC steht in der
  git-ignorierten `.env.local.ps1`.
- **Platz:** `default.csv` hat schon `otadata` und zwei App-Slots je
  1,25 MB; die Partitionstabelle bleibt. Das heutige Image hat 261 KB, der
  WLAN-Stack kommt mit geschätzt 500–600 KB dazu.

## Persistenz

- **Spielstand** als Binärblock in NVS (`nvs_flash`, im SDK vorhanden): Magic,
  Format-Version, Sequenznummer, CRC32, dann Tierart, Schwierigkeit, Stufe,
  Alter in Spielminuten, die fünf Werte mit Nachkomma-Anteil (Festkomma),
  Zustände (Licht, Schlaf, krank, Häufchen, Betreuung, Buff), Timer, Zustand
  des Zufallsgenerators, Zeitstempel. Unter 128 Byte.
- **Wann gespeichert wird:** sofort nach jeder Aktion des Spielers und jedem
  Zustandswechsel (Schlaf, Stufe, Tod), sonst alle 5 Spielminuten. Ein
  Ausschalten direkt nach einer Aktion macht sie also nicht rückgängig.
- **Heartbeat:** Im Wachbetrieb schreibt das Gerät jede Minute den
  Zeitstempel „zuletzt an“, im Ruhezustand bei jedem Timer-Wecken (Intervall
  alle 5 min, einstellbar). Annahme: in NVS; ein Eintrag von 32 Byte, der
  Verschleiß bei 20 KB NVS liegt rechnerisch weit über der Lebensdauer des
  Geräts. Beim Start ist die Aus-Dauer = RTC-Zeit − Heartbeat; der Fehler ist
  höchstens ein Heartbeat-Intervall.
- **Start:** Spielstand laden und prüfen (CRC, Version). Ist er ungültig oder
  hat eine fremde Version, beginnt ein neues Spiel („Neu“), und das Log
  vermerkt den Grund. Eine Migration alter Formate gibt es nicht, auch
  nicht nach dem ersten Release.
  Danach die Aus-Zeit nachrechnen (Aus-Regeln, s. [[#Ruhezustand und Nachrechnen]]), dann normal
  weiter. Ein Absturz oder Watchdog-Reset wird wie ein kurzes Ausschalten
  behandelt.
- NVS schreibt Einträge atomar; ein Stromausfall mitten im Schreiben lässt
  den letzten gültigen Stand stehen.

## Ruhezustand und Nachrechnen

**Eine Nachrechen-Funktion für alle Lücken.** Die Spiellogik rechnet in
Minuten; jede Lücke, in der nicht live gerechnet wurde, holt dieselbe
Funktion nach. Sie bekommt Beginn, Ende und einen **Modus**:

| Lücke | Modus | Regeln |
|---|---|---|
| Display aus, Gerät schläft (Ruhezustand) | Gerät an | die normalen Regeln, inklusive HP-Verlust, Einschlafen bei Licht aus, Lampe um 8 Uhr, Tod |
| Strom weg, Absturz, Ausschalten | Gerät aus | Aus-Regeln: kein Altern, kein Tod, HP und Fitness fest, Satt/Hygiene/Spaß sinken; Nachtstunden mit den Schonzeit-Raten, Tagstunden mit Tagesraten ([[konzept_spiel_tag#Wenn das Gerät aus ist]]) |
| Debug: `time warp`, `poweroff` | je nach Befehl | wie oben |

Die Funktion läuft Minute für Minute mit der echten Uhrzeit jeder Minute, so
dass Tag/Nacht-Grenzen, 18 Uhr und 8 Uhr innerhalb der Lücke richtig fallen.
Lange Lücken (Tage) rechnet sie in Paketen, damit der Watchdog nicht auslöst.

**Ruhezustand.** Nach 2 min ohne Tastendruck (einstellbar) geht das Display
in den Schlafmodus, das Backlight aus und der ESP32 in den Schlafmodus (Light Sleep:
Speicher und Zustand bleiben erhalten, jede der drei Tasten weckt einzeln
per GPIO-Wakeup; Deep Sleep scheidet aus, weil der ESP32 mit den Tasten,
gedrückt = LOW, nicht auf eine beliebige Taste aufwachen kann und der
Ruhestrom des Boards ohnehin an anderen Bauteilen hängt). Weckquellen:

- **Taste:** jede der drei Tasten. Der Druck weckt nur, löst keine Aktion
  aus, und der Screen ist das Zimmer (bzw. die Zimmer-Variante, z. B. das
  leere Zimmer in der Betreuung). Das Aufwecken zählt als Interaktion
  (Blick aufs Tier, setzt „allein gelassen“ zurück). Das Zeitlimit gilt in
  jedem Screen; ein laufendes Minispiel wird abgebrochen und zählt nicht.
- **Timer:** alle 5 min (einstellbar), um nachzurechnen und den Heartbeat
  zu schreiben. Ohne dieses Wecken könnte das Gerät nach einem Stromausfall
  nicht unterscheiden, wie viel der Lücke Schlaf (Gerät an) und wie viel
  Aus-Zeit war.

Beim Aufwachen: Wanduhr aus der RTC lesen (der interne Takt im Schlaf ist
ungenau), Lücke im Modus „Gerät an“ nachrechnen, Heartbeat schreiben, je nach
Ursache Display an oder weiterschlafen.

## Log und Debug-Konsole

Stehen in [[plan_system_debug]], zusammen mit dem Test-Kind, das das Gerät
über die Konsole spielt.

## Verworfen

- **TFT_eSPI:** müsste samt Arduino-`SPI` vendort werden und bringt viele
  Funktionen mit, die eine eigene Engine nicht braucht (Nutzerwahl).
- **Voller 16-bit-Bildpuffer:** 134 KB RAM, und mit WLAN wird es eng.
- **Direkt aufs Display zeichnen ohne Puffer:** flackert bei überlappenden
  Objekten.
- **Volle Pause bei Stromausfall:** Die Konzept-Regel bleibt (Nutzerwahl).
- **Arduino-`Preferences`/`LittleFS` für Spielstand und Log:** nicht
  vendort; NVS und die Partition-API aus dem SDK leisten dasselbe direkt.
- **MicroTimerLib 1.0 unverändert:** Heap je Timer, Überlauf nach
  49,7 Tagen, selbstlöschende Zeiger; die Reparaturen wären eine Neufassung.
- **`esp_timer`- bzw. FreeRTOS-Timer als Scheduler:** Die Rückrufe laufen in
  einem eigenen Task; das bricht die eine kooperative Hauptschleife und
  bräuchte Sperren.
- **Fertige Scheduler-Libs (`arduino-timer`, `TaskScheduler`):** Fremdcode
  ohne Handles, Zeitbasen und Konsolenanbindung; der eigene Kern ist rund
  150 Zeilen.

