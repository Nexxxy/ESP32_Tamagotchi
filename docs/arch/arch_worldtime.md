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
plattformneutral; die Quellen sind abstrakte Schnittstellen, die der Nutzer einsetzt
(`Sources.h`). Es gibt zwei Bauziele ([[arch_build_libs#WorldTime]]):

| Ziel | Inhalt |
|---|---|
| `//libs/WorldTime` | Kern, kein Arduino, kein IDF, kein Heap, kein Logging: `Civil` (Kalenderrechnung ohne `<ctime>`), `Zone` (POSIX-TZ-Parser und Umrechnung, `kEuropeBerlin`), `Clock` (Quellen-Reihenfolge, Anker, Zeitstempel, Ereignisse), `Sources.h` (die Schnittstellen). Baut für den ESP32 und, über `//tools/fw`, für den PC |
| `//libs/WorldTime:esp32` | Adapter auf den IDF-Treibern, nur ESP32: `Ds3231` (RTC über `driver/i2c.h`), `Esp32Sntp` (`NtpSource` über `esp_sntp`), `Esp32SystemTime` (`gettimeofday`/`settimeofday`), `Esp32Timer` (`MonotonicClock` über `esp_timer_get_time`) |

Die Lib loggt nicht und entscheidet nicht, wann abgeglichen wird; beides tut der
Aufrufer ([[#Verdrahtung im Projekt]]). Sie kennt kein Netz: weder WLAN noch
Zugangsdaten noch eine Schnittstelle, die eine Verbindung anfordert. Wer eine
NTP-Funktion der Lib aufruft, hält die Verbindung selbst, solange der Aufruf läuft;
die Lib prüft und verwaltet sie nicht. Die Logik (Rang der Quellen, Weiterzählen, Qualität, Zeiträume,
Sprünge) hat Fachtests auf dem PC mit Attrappen der Quellen
(`tools/fw/test_worldtime.cpp` in `//tools/fw:test`).

## Quellen und Reihenfolge

`Clock::sync` braucht kein Netz und holt die Zeit in dieser Reihenfolge; es nimmt die
erste Quelle, die gilt:

1. **rtc_time**, wenn der RTC antwortet und eine gültige Zeit hat: Oszillator-Stopp-Bit
   (OSF) gelöscht, die Register enthalten ein gültiges Datum, das Jahr ist
   mindestens 2024 (`Config::minPlausible`). Der Adapter liest dazu die Register
   `0x00`–`0x0F` in einem Zug.
2. **retained**, nur wenn bis dahin noch keine Weltzeit bekannt war: die Systemzeit
   der IDF, die nach einem Reset **ohne Stromverlust** weiterläuft
   (`Esp32SystemTime::get` weist sie nach einem Power-on-Reset ab). Die Lib setzt
   die Systemzeit nach jedem guten Abgleich selbst (außer nach `retained`), damit
   sie einen Software-Reset oder Absturz übersteht.
3. **keine**: die alte Zeit zählt weiter, oder `quality = none`, wenn es nie eine gab;
   dann ist nur `esp_time` bekannt.

**ntp_time** ist ein eigener Schritt, den der Aufrufer macht: Hat der RTC keine gültige
Zeit geliefert (fehlt oder ungültig) und ist eine `NtpSource` gesetzt, setzt `sync`
`SyncReport::wantsNtp`. Der Aufrufer bringt dann das Netz hoch und ruft
`Clock::syncFromNtp`; die NTP-Zeit ersetzt die Systemzeit als `world_time`
(`quality = ntp`, Ereignisse `SourceChanged` und ggf. `Jump`). Ist ein RTC da, aber
ungültig, schreibt `syncFromNtp` die NTP-Zeit hinein (das löscht OSF). Eine Zeit vor dem
Plausibilitäts-Jahr zählt als Fehler.

Die Zeit von Hand zu stellen gibt es nicht. Ist der RTC mit gültiger Zeit gesteckt,
bleibt WLAN die ganze Zeit aus: Der Abgleich liest nur den RTC und `wantsNtp` bleibt
false.

**RTC per NTP stellen** ist ein eigener Aufruf (`Clock::setRtcFromNtp`, Konsolenbefehl
`time ntp`): ntp_time holen und in den RTC schreiben. Das Netz hält dabei der Aufrufer
(`src/timekeeping.cpp`: anfordern, aufrufen, freigeben). Das Ergebnis (`ok`,
`no_ntp_source`, `no_rtc`, `timeout`, `error`) kommt als Rückgabewert; ohne antwortenden
RTC wird gar keine NTP-Anfrage gemacht.

## Anker: einmal lesen, dann weiterzählen

Ein Abgleich merkt sich „world_time X entsprach esp_time Y“ (der Anker) und rechnet
danach nur mit `esp_time` weiter; `Clock::now()` greift auf keinen Bus zu und kostet
eine Rechnung. Der Anker erscheint nicht in der Schnittstelle. Der RTC wird nur
beim Abgleich gelesen (ein Lesezugriff ist eine I²C-Übertragung von rund
0,3–1 ms und liefert nur volle Sekunden).

- **Sprung:** Verschiebt ein Abgleich die `world_time` um mehr als
  `Config::jumpThresholdS` (Lib-Vorgabe 2 s, das Projekt setzt `APP_TIME_JUMP_THRESHOLD_S`
  = 5 s) gegenüber dem Wert, den der Anker erwarten ließ, meldet die Lib
  ein Ereignis `Jump` mit der Differenz; ändert sich die `quality`, ein Ereignis
  `SourceChanged`. `esp_time` selbst springt nie. Die Abweichung des `esp_time`-Quarzes
  über einen Tag (rund 1–2 s) bleibt unter der Schwelle.
- **Genauigkeit des RTC:** Der DS3231 hält ±2 ppm bei 0–40 °C, also rund 0,2 s am Tag
  oder rund 1 min im Jahr; ein regelmäßiger NTP-Abgleich bei vorhandenem RTC ist
  unnötig. Billige Module können weniger genau sein (andere Chip-Revision).

## Abgleich im Betrieb

Der Aufrufer ruft `sync`, bei `wantsNtp` `syncFromNtp`, und `pollRtc`; im Projekt
sind das der Boot und zwei Timer:

| Zeitpunkt | Aufruf | Verhalten |
|---|---|---|
| Boot | `sync()`, bei `wantsNtp` `syncFromNtp()` | Quellen-Reihenfolge; der NTP-Schritt läuft „interaktiv“: das WLAN-Modul darf SSID und Passwort abfragen ([[arch_wlan#Serielle Abfrage]]) |
| Timer `timesync` (einmalig, nachts um `APP_TIME_SYNC_HOUR`:`APP_TIME_SYNC_MINUTE` = 02:00 `local_time`) | `sync()`, bei `wantsNtp` `syncFromNtp()` | wie oben, nie eine Abfrage; ohne RTC versucht er NTP erneut; blockiert dabei, was nachts hingenommen ist ([[arch_wlan#Blockieren]]) |
| Timer `rtcpoll`, alle `APP_RTC_PROBE_INTERVAL_S` (60 s) | `pollRtc`, bei `wantsNtp` `syncFromNtp()` | handelt nur, solange der Abgleich den RTC als fehlend kennt: ein Lesezugriff; antwortet er, folgt sofort ein `sync()`; nie eine Abfrage |

`pollRtc` löst so einen nachträglich gesteckten RTC ohne Neustart aus; ein vorhandener
RTC verursacht keinen zusätzlichen Buszugriff. Ein RTC, der da, aber ungültig ist,
bleibt dem nächtlichen Abgleich überlassen (kein NTP jede Minute); ein RTC, der später
verschwindet, fällt erst beim nächsten Abgleich auf. Der Bus-Adapter hat kurze
Zeitlimits (`APP_RTC_TIMEOUT_MS`); ein fehlendes Modul hängt den Start nicht auf.

### Termin des nächsten Abgleichs

`timesync` ist ein einmaliger Timer (`Scheduler::after`, danach `restart`), der nach
**jedem** Abgleich neu angesetzt wird: nach dem Boot, nach dem nächtlichen Abgleich, nach
einem Abgleich durch `rtcpoll` und nach `time ntp` (`scheduleNextSync` in
`src/timekeeping.cpp`). Der Termin hängt davon ab, ob eine `world_time` bekannt ist:

- **Mit `world_time`:** die nächste `local_time` `APP_TIME_SYNC_HOUR`:`APP_TIME_SYNC_MINUTE`
  (02:00) in der Zone `kEuropeBerlin`, berechnet mit `worldtime::nextLocalTime`
  ([[spec_worldtime#Zone]]). Fehlt 02:00 am Tag der Umstellung auf Sommerzeit (März), gilt
  der Umstellungszeitpunkt (03:00); kommt 02:00 beim Zurückstellen im Oktober doppelt vor,
  zählt nur das erste Auftreten. Zur Wartezeit kommt eine Sekunde Spielraum
  (`kSyncMarginMs`), damit der Abgleich nie knapp vor der Zielsekunde läuft und denselben
  Termin noch einmal setzt (die `world_time` zählt ganze Sekunden, der Timer
  Millisekunden).
- **Ohne `world_time`:** `APP_TIME_SYNC_INTERVAL_S` (86400 s = 24 h) ab jetzt.

## Zeiträume über einen Reset

Wichtig sind vor allem Zeiträume. `Clock::stamp()` liefert einen `Stamp` (reine Daten,
zum Speichern gedacht): `world`, `uptimeMs` (esp_time), `bootId` und
`quality`. `elapsedSeconds(earlier, later, out)` bestimmt den Zeitraum zwischen zwei
Stempeln:

- gleiche `bootId` (nicht 0): `esp_time` entscheidet, der Zeitraum ist immer bekannt;
- sonst nur, wenn beide Stempel eine echte Zeit hatten (`rtc`, `ntp`, `retained`);
- sonst **unbekannt** (`false`, `out` bleibt unberührt).

Was bei „unbekannt“ geschieht, entscheidet der Aufrufer, nicht die Lib. Das Projekt
setzt `bootId` beim Start auf `sys::bootId()` ([[arch_firmware#System-Modul]]): ein Zähler
im NVS, der von Boot zu Boot wächst und nie 0 ist; nur wenn das NVS nicht funktioniert,
dient eine Zufallszahl (nie 0) als Ersatz, mit Warnung im Log.

## Aus-Dauer des Spiels

Der Spielstand trägt als Zeitstempel die `world_time` (UTC-Sekunden, 0 = unbekannt) des
Speicherns. Beim Boot bildet `gameplay::load()` daraus und aus `timekeeping::clock().now()` die
Aus-Dauer in ganzen Minuten; ohne Zeit oder bei zurückgelaufener Uhr zählt sie als 0
([[arch_spielablauf_speicher#Boot mit Spielstand]]). Deshalb läuft `timekeeping::init` vor dem Laden.

## Zone und local_time

`local_time` rechnet eine eigene Umsetzung einer POSIX-TZ-Regel (`Zone.h`), nicht
newlib (`setenv`/`tzset`/`localtime`), damit ESP32 und PC dasselbe liefern. Das
Projekt benutzt `kEuropeBerlin` (`CET-1CEST,M3.5.0,M10.5.0/3`, Sommerzeit nach der
EU-Regel). Der Umfang des Parsers steht in [[spec_worldtime#Zone]].

## Verdrahtung im Projekt

`src/timekeeping.*` (Namespace `timekeeping`) setzt die Quellen ein: `Ds3231` mit den
`APP_RTC_*`-Werten aus `h/app_config.h` ([[arch_hardware#Pinbelegung]]), `Esp32Sntp` mit
`APP_NTP_SERVER_1/2` und `APP_NTP_TIMEOUT_MS`, die Systemzeit, `Esp32Timer` als
`esp_time`. Das Netz kapselt `src/timekeeping.cpp` selbst: `withNetwork(interactive, fn)`
ruft `fn` nur, wenn `APP_WLAN_STATUS` an ist und `wlan::link()` verfügbar ist
([[arch_wlan]]); es fordert die Verbindung an (`acquire`), führt `fn` aus und gibt sie
danach **immer** frei (`release`, auch wenn sie nicht zustande kam). Ohne Verbindung
bleibt `fn` ungerufen. Die Lib weiß davon nichts. `init` läuft einmal
aus `app::boot` ([[arch_firmware]]) nach dem Display, richtet die
Uhr ein, macht den ersten Abgleich (`sync()`, bei `wantsNtp` `syncFromNtp()` über
`withNetwork(true, …)`; blockiert, solange RTC, WLAN-Verbindung, Zugangsdaten-Abfrage
und NTP-Anfrage dauern, [[arch_wlan#Blockieren]]) und legt die Timer `timesync` und
`rtcpoll` an; beide fragen nie nach Zugangsdaten ([[#Termin des nächsten Abgleichs]]).
`src/timekeeping.cpp` ruft keine IDF-Funktion selbst; Reset-Grund und `bootId` kommen
vom System-Modul `sys` ([[arch_firmware#System-Modul]]). Der Scheduler bleibt bei `esp_time`
([[spec_sched]]).

`time ntp` (`timekeeping::setRtcFromNtp`) prüft zuerst den RTC (antwortet er nicht:
`no_rtc`, ohne das Netz anzufassen) und ruft dann `Clock::setRtcFromNtp` in
`withNetwork(true, …)`; kommt keine Verbindung zustande (WLAN aus oder Verbindung
gescheitert), lautet das Ergebnis `no_network`.

Warum der Scheduler nicht auf `world_time` läuft: Timer brauchen eine billige, fein
aufgelöste Zeit, die nie springt; `world_time` hat nur Sekunden, kann beim Abgleich
springen und kostet beim RTC einen Buszugriff.

Log-Zeilen der Verdrahtung (NexLogMonitor):

| Zeile | Wann |
|---|---|
| `time: wlan=<enabled\|disabled> rtc=I2C<n> sda=<pin> scl=<pin> reset=<Grund> boot_id=<n>` | einmal beim Start |
| `time: boot sync: quality=… rtc=… ntp=… utc=… local=… reset=…` | nach dem ersten Abgleich |
| `time: daily sync: …`, `time: rtc found, sync: …` | nach den Abgleichen der Timer; ein fehlender RTC bleibt still |
| `time: next sync at <local_time> (in <h>h<m>m)` | nach jedem Abgleich und nach `time ntp`: Termin des nächsten Abgleichs, wenn eine `world_time` bekannt ist |
| `time: next sync in <h>h, no world time` | wie oben, ohne `world_time` (Ersatzintervall) |
| `time: no timer left for the next sync` (error) | der Scheduler hat keinen freien Timer für `timesync` |
| `time: source changed <alt> -> <neu>` (info), `time: jump <±s> s (<alt> -> <neu>)` (warn) | Ereignisse der Lib |
| `time: RTC bus setup failed, no RTC` (warn) | der I²C-Treiber ließ sich nicht installieren |

`ntp=` in der Abgleich-Zeile zeigt `not_tried` (kein NTP nötig), `no_network` (keine
Verbindung zustande gekommen oder WLAN aus) oder das Ergebnis der NTP-Anfrage (`ok`,
`timeout`, `error`). `rtc_written=yes` steht in der Abgleich-Zeile, wenn ein ungültiger
RTC aus NTP gestellt wurde. Die Sekundenzeile `alive` (an nach `alive on`) trägt `utc=…`, `local=…` und `tq=<quality>`
([[arch_firmware_log]]); `-` heißt: keine `world_time`. Die Konsolenbefehle `time`
und `time ntp` stehen in [[spec_worldtime#Konsolenbefehle]].
