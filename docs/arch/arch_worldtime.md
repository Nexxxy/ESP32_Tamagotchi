---
type: arch
topic: system
status: aktuell
---

# Architektur: WorldTime (Zeit-Lib und ihre Verdrahtung)

Wie die Firmware an die Uhrzeit kommt: die allgemeine Lib `libs/WorldTime`
(Namespace `worldtime`, ohne Bezug auf dieses Projekt) und die Verdrahtung im
Projekt (`src/timekeeping.*`). Ist-Stand, datumsfrei. Die Schnittstelle (Typen,
Aufrufe, Konsolenbefehle) steht in [[spec_worldtime]], das WLAN-Modul, das die
Verbindung für NTP liefert, in [[arch_wlan]]; die Einbindung in die Firmware in
[[arch_firmware]], die RTC-Hardware in [[arch_hardware]]; das Warum in
[[decisions]].

## Begriffe

| Begriff | Bedeutung |
|---|---|
| `rtc_time` | Zeit des RTC-Chips (DS3231), läuft mit Knopfzelle auch bei ausgeschaltetem Gerät weiter |
| `ntp_time` | Zeit von einem NTP-Server über WLAN |
| `esp_time` | Zeit des ESP32 selbst: `esp_timer` in Mikrosekunden seit dem Start; springt nie, beginnt nach jedem Reset wieder bei 0 |
| `world_time` | Datum und Uhrzeit in UTC (Sekunden seit 1970), die die Lib nach außen liefert |
| `local_time` | `world_time` umgerechnet in die Ortszeit (Zone mit Sommerzeit) |
| `quality` | woher eine `world_time` stammt: `rtc`, `ntp`, `retained`, `none` |
| `retained` | die Systemzeit der IDF (`gettimeofday`), wenn sie einen Reset überstanden hat |

## Aufbau der Lib

Wer die Lib nutzt, fragt „wie spät ist es“ bzw. „wie lange ist das her“ und muss
nicht wissen, ob RTC, WLAN oder nur der ESP32 selbst die Zeit liefert. Der Kern ist
plattformneutral; Quellen und Netz-Verbindung sind abstrakte Schnittstellen, die der
Nutzer einsetzt (`Sources.h`). Es gibt zwei Bauziele ([[arch_build_libs#WorldTime]]):

| Ziel | Inhalt |
|---|---|
| `//libs/WorldTime` | Kern, kein Arduino, kein IDF, kein Heap, kein Logging: `Civil` (Kalenderrechnung ohne `<ctime>`), `Zone` (POSIX-TZ-Parser und Umrechnung, `kEuropeBerlin`), `Clock` (Quellen-Reihenfolge, Anker, Zeitstempel, Ereignisse), `Sources.h` (die Schnittstellen). Baut für den ESP32 und, über `//tools/fw`, für den PC |
| `//libs/WorldTime:esp32` | Adapter auf den IDF-Treibern, nur ESP32: `Ds3231` (RTC über `driver/i2c.h`), `Esp32Sntp` (`NtpSource` über `esp_sntp`), `Esp32SystemTime` (`gettimeofday`/`settimeofday`), `Esp32Timer` (`MonotonicClock` über `esp_timer_get_time`) |

Die Lib loggt nicht und entscheidet nicht, wann abgeglichen wird; beides tut der
Aufrufer ([[#Verdrahtung im Projekt]]). Sie kennt kein WLAN-Detail und keine
Zugangsdaten: Das Netz kommt als `NetworkLink` (anfordern, freigeben,
verbunden?). Die Logik (Rang der Quellen, Weiterzählen, Qualität, Zeiträume,
Sprünge) hat Fachtests auf dem PC mit Attrappen der Quellen
(`tools/fw/test_worldtime.cpp` in `//tools/fw:test`).

## Quellen und Reihenfolge

`Clock::sync` holt die Zeit in dieser Reihenfolge und nimmt die erste, die gilt:

1. **rtc_time**, wenn der RTC antwortet und eine gültige Zeit hat: Oszillator-Stopp-Bit
   (OSF) gelöscht, die Register enthalten ein gültiges Datum, das Jahr ist
   mindestens 2024 (`Config::minPlausible`). Der Adapter liest dazu die Register
   `0x00`–`0x0F` in einem Zug.
2. **ntp_time** über den `NetworkLink`, nur wenn die Verbindung überhaupt verfügbar ist
   (`available()`). Ist ein RTC da, aber ungültig, schreibt der Abgleich die
   NTP-Zeit hinein (das löscht OSF). Eine Zeit vor dem Plausibilitäts-Jahr zählt als Fehler.
3. **retained**, nur wenn bis dahin noch keine Weltzeit bekannt war: die Systemzeit
   der IDF, die nach einem Reset **ohne Stromverlust** weiterläuft
   (`Esp32SystemTime::get` weist sie nach einem Power-on-Reset ab). Die Lib setzt
   die Systemzeit nach jedem guten Abgleich selbst (außer nach `retained`), damit
   sie einen Software-Reset oder Absturz übersteht.
4. **keine**: die alte Zeit zählt weiter, oder `quality = none`, wenn es nie eine gab;
   dann ist nur `esp_time` bekannt.

Die Zeit von Hand zu stellen gibt es nicht. Ist der RTC mit gültiger Zeit gesteckt,
bleibt WLAN die ganze Zeit aus: Der Abgleich liest nur den RTC.

**RTC per NTP stellen** ist ein eigener Aufruf (`Clock::setRtcFromNtp`, Konsolenbefehl
`time ntp`): Verbindung anfordern, ntp_time holen, in den RTC schreiben, Verbindung
freigeben. Das Ergebnis (`ok`, `no_network`, `no_rtc`, `timeout`, `error`) kommt als
Rückgabewert; ohne antwortenden RTC wird gar kein Netz angefordert.

## Anker: einmal lesen, dann weiterzählen

Ein Abgleich merkt sich „world_time X entsprach esp_time Y“ (der Anker) und rechnet
danach nur mit `esp_time` weiter; `Clock::now()` greift auf keinen Bus zu und kostet
eine Rechnung. Der Anker erscheint nicht in der Schnittstelle. Der RTC wird nur
beim Abgleich gelesen (ein Lesezugriff ist eine I²C-Übertragung von rund
0,3–1 ms und liefert nur volle Sekunden).

- **Sprung:** Verschiebt ein Abgleich die `world_time` um mehr als
  `Config::jumpThresholdS` (2 s) gegenüber dem Wert, den der Anker erwarten ließ, meldet die Lib
  ein Ereignis `Jump` mit der Differenz; ändert sich die `quality`, ein Ereignis
  `SourceChanged`. `esp_time` selbst springt nie. Die Abweichung des `esp_time`-Quarzes
  über einen Tag (rund 1–2 s) bleibt unter der Schwelle.
- **Genauigkeit des RTC:** Der DS3231 hält ±2 ppm bei 0–40 °C, also rund 0,2 s am Tag
  oder rund 1 min im Jahr; ein regelmäßiger NTP-Abgleich bei vorhandenem RTC ist
  unnötig. Billige Module können weniger genau sein (andere Chip-Revision).

## Abgleich im Betrieb

Der Aufrufer ruft `sync` und `pollRtc`; im Projekt sind das zwei Timer:

| Zeitpunkt | Aufruf | Verhalten |
|---|---|---|
| Boot | `sync(true)` | Quellen-Reihenfolge; „interaktiv“: der `NetworkLink` darf SSID und Passwort abfragen ([[arch_wlan#Serielle Abfrage]]) |
| Timer `timesync`, alle `APP_TIME_SYNC_INTERVAL_S` (86400 s) | `sync(false)` | wie oben, nie eine Abfrage; ohne RTC versucht er NTP erneut |
| Timer `rtcpoll`, alle `APP_RTC_PROBE_INTERVAL_S` (60 s) | `pollRtc` | handelt nur, solange der Abgleich den RTC als fehlend kennt: ein Lesezugriff; antwortet er, folgt sofort `sync(false)` |

`pollRtc` löst so einen nachträglich gesteckten RTC ohne Neustart aus; ein vorhandener
RTC verursacht keinen zusätzlichen Buszugriff. Ein RTC, der da, aber ungültig ist,
bleibt dem täglichen Abgleich überlassen (kein NTP jede Minute); ein RTC, der später
verschwindet, fällt erst beim nächsten Abgleich auf. Der Bus-Adapter hat kurze
Zeitlimits (`APP_RTC_TIMEOUT_MS`); ein fehlendes Modul hängt den Start nicht auf.

## Zeiträume über einen Reset

Wichtig sind vor allem Zeiträume. `Clock::stamp()` liefert einen `Stamp` (reine Daten,
zum Speichern gedacht): `world`, `uptimeMs` (esp_time), `bootId` und
`quality`. `elapsedSeconds(earlier, later, out)` bestimmt den Zeitraum zwischen zwei
Stempeln:

- gleiche `bootId` (nicht 0): `esp_time` entscheidet, der Zeitraum ist immer bekannt;
- sonst nur, wenn beide Stempel eine echte Zeit hatten (`rtc`, `ntp`, `retained`);
- sonst **unbekannt** (`false`, `out` bleibt unberührt).

Was bei „unbekannt“ geschieht, entscheidet der Aufrufer, nicht die Lib. Das Projekt
setzt `bootId` beim Start auf eine Zufallszahl (`esp_random() | 1`, nie 0), damit sie
von Boot zu Boot verschieden ist.

## Zone und local_time

`local_time` rechnet eine eigene Umsetzung einer POSIX-TZ-Regel (`Zone.h`), nicht
newlib (`setenv`/`tzset`/`localtime`), damit ESP32 und PC dasselbe liefern. Das
Projekt benutzt `kEuropeBerlin` (`CET-1CEST,M3.5.0,M10.5.0/3`, Sommerzeit nach der
EU-Regel). Der Umfang des Parsers steht in [[spec_worldtime#Zone]].

## Verdrahtung im Projekt

`src/timekeeping.*` (Namespace `timekeeping`) setzt die Quellen ein: `Ds3231` mit den
`APP_RTC_*`-Werten aus `h/app_config.h` ([[arch_hardware#Pinbelegung]]), `Esp32Sntp` mit
`APP_NTP_SERVER_1/2` und `APP_NTP_TIMEOUT_MS`, die Systemzeit, `Esp32Timer` als
`esp_time` und die WLAN-Verbindung `wlan::link()` ([[arch_wlan]]). `init` läuft einmal
aus `app::boot` ([[arch_firmware]]) nach dem Display, richtet die
Uhr ein, macht den ersten Abgleich (blockiert, solange RTC, WLAN-Verbindung,
Zugangsdaten-Abfrage und NTP-Anfrage dauern, [[arch_wlan#Blockieren]]) und legt die
Timer `timesync` und `rtcpoll` an. Der Scheduler bleibt bei `esp_time`
([[spec_sched]]).

Warum der Scheduler nicht auf `world_time` läuft: Timer brauchen eine billige, fein
aufgelöste Zeit, die nie springt; `world_time` hat nur Sekunden, kann beim Abgleich
springen und kostet beim RTC einen Buszugriff.

Log-Zeilen der Verdrahtung (NexLogMonitor):

| Zeile | Wann |
|---|---|
| `time: wlan=<enabled\|disabled> rtc=I2C<n> sda=<pin> scl=<pin> reset=<Grund>` | einmal beim Start |
| `time: boot sync: quality=… rtc=… ntp=… utc=… local=… reset=…` | nach dem ersten Abgleich |
| `time: daily sync: …`, `time: rtc found, sync: …` | nach den Abgleichen der Timer; ein fehlender RTC bleibt still |
| `time: source changed <alt> -> <neu>` (info), `time: jump <±s> s (<alt> -> <neu>)` (warn) | Ereignisse der Lib |
| `time: RTC bus setup failed, no RTC` (warn) | der I²C-Treiber ließ sich nicht installieren |

`rtc_written=yes` steht in der Abgleich-Zeile, wenn ein ungültiger RTC aus NTP
gestellt wurde. Die Sekundenzeile `alive` trägt `utc=…`, `local=…` und `tq=<quality>`
([[arch_firmware#Log-Zeilen]]); `-` heißt: keine `world_time`. Die Konsolenbefehle `time`
und `time ntp` stehen in [[spec_worldtime#Konsolenbefehle]].
