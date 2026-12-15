---
type: spec
topic: system
status: aktuell
---

# Spec: WorldTime (Zeit-Lib)

Der verbindliche Vertrag der Lib `libs/WorldTime` (Namespace `worldtime`): Typen,
Aufrufe, Schnittstellen der Quellen, Gültigkeitsregeln und die Konsolenbefehle der
Firmware dazu. Präsens, datumsfrei. Aufbau und Datenfluss: [[arch_worldtime]]; die
WLAN-Verbindung, die die Lib für NTP bekommt: [[arch_wlan]]; das Warum in
[[decisions]].

## Überblick

```cpp
#include <WorldTime/WorldTime.h>

worldtime::Clock clock(espTimer, {&rtc, &ntp, &net, &systemTime}, config);
clock.setEventHandler(&onEvent, nullptr);
clock.sync(true);                                  // Boot: Reihenfolge der Quellen
auto now = clock.now();                            // now.utc, now.quality; ohne Buszugriff
auto lt  = worldtime::toLocal(worldtime::kEuropeBerlin, now.utc);
```

Alle Zeiten sind `Seconds` (`int64_t`): UTC-Sekunden seit dem 1. Januar 1970 ohne
Schaltsekunden (wie POSIX). Der Kern hat keine Abhängigkeit von Arduino oder IDF, keinen Heap, keine
Ausnahmen und loggt nicht. Jede Quelle darf `nullptr` sein (kein RTC, kein Netz, keine
Systemzeit).

## Clock

| Aufruf | Verhalten |
|---|---|
| `sync(interactive)` | holt die Zeit in der Reihenfolge der Quellen (unten), kann blockieren (Bus, Verbindung, NTP); `interactive` geht an `NetworkLink::acquire`; liefert einen `SyncReport` |
| `pollRtc(report*)` | handelt nur, wenn mindestens ein `sync` lief, ein RTC konfiguriert ist und der RTC beim letzten `sync` als `Absent` bekannt war; sonst `false` ohne Buszugriff. Liest den RTC einmal; antwortet er (gültig oder ungültig), läuft `sync(false)` und der Aufruf liefert `true` |
| `setRtcFromNtp(interactive)` | holt ntp_time und schreibt sie in den RTC (löscht OSF), übernimmt sie als `world_time` mit `quality = ntp`; Ergebnis `SetRtcResult` |
| `now()` | `Now{utc, quality}` aus Anker und `esp_time`, ohne Buszugriff; `utc` gilt nur, wenn `valid()` |
| `uptimeMs()` | `esp_time` in Millisekunden seit dem Start |
| `stamp()` | `Stamp` für die Speicherung |
| `status()` | `Status` für die Anzeige |
| `setEventHandler(fn, ctx)` | Ereignisse `fn(ctx, event)`, synchron aus `sync`/`setRtcFromNtp` nach der Zustandsänderung |

**`Config`:** `jumpThresholdS` (2): ein Abgleich, der die `world_time` um mehr
verschiebt, meldet `Jump`. `ntpTimeoutMs` (10000): Limit einer NTP-Anfrage, ohne das
Verbinden. `minPlausible` (Beginn des Jahres 2024 UTC): Zeiten davor werden von RTC, NTP und
`retained` abgewiesen. `bootId` (0): Kennung dieses Starts für `Stamp`; der Aufrufer
macht sie von Boot zu Boot verschieden, 0 heißt „unbekannt“.

### Reihenfolge der Quellen

`sync` nimmt die erste Quelle, die gilt:

1. **rtc_time**, wenn der RTC `Valid` meldet (und die Zeit plausibel ist; sonst gilt er als
   `Invalid`).
2. **ntp_time**, wenn `NtpSource` und `NetworkLink` gesetzt sind und `available()`
   wahr ist: `acquire(interactive)`, `fetch(ntpTimeoutMs)`, `release()`. Ein
   `Invalid` gemeldeter RTC wird mit der NTP-Zeit gestellt (`rtcWritten`). Scheitert
   `acquire`, wird trotzdem `release()` gerufen.
3. **retained**, nur wenn noch keine Weltzeit bekannt ist, die Systemzeit sie
   liefert (`SystemTime::get`) und sie plausibel ist.
4. nichts: der alte Anker zählt weiter, oder `quality = none`.

Nach jedem guten Abgleich außer `retained` setzt die Lib `SystemTime::set`. Den Anker
setzt bei NTP der Zeitpunkt der Antwort (vor dem Freigeben der Verbindung, denn das
Abschalten des Funkmoduls dauert).

### Typen

| Typ | Inhalt |
|---|---|
| `Quality` | `None`, `Retained`, `Ntp`, `Rtc` (aufsteigend nach Vertrauen); `qualityName()` = `none`, `retained`, `ntp`, `rtc`; `isReal(q)` = alles außer `None` |
| `RtcState` | `Absent` (antwortet nicht, kein RTC, Busfehler), `Invalid` (antwortet, aber keine gültige Zeit), `Valid`; `rtcStateName()` = `absent`, `invalid`, `valid` |
| `SyncReport` | `before`, `after` (Qualität), `rtc` (Zustand beim Abgleich), `ntp` (`NtpOutcome`), `rtcWritten`, `jumped`, `jumpS` (neue minus alte `world_time`) |
| `NtpOutcome` | `NotTried`, `NoNetwork`, `Ok`, `Timeout`, `Error`; `ntpOutcomeName()` = `not_tried`, `no_network`, `ok`, `timeout`, `error` |
| `SetRtcResult` | `Ok`, `NoNetwork`, `NoRtc`, `Timeout`, `Error`; `setRtcResultName()` = `ok`, `no_network`, `no_rtc`, `timeout`, `error` |
| `Event` | `Kind::SourceChanged` (die Qualität wechselt von `from` nach `to`) oder `Kind::Jump` (`world_time` bewegt sich um `deltaS` über die Schwelle) |
| `Status` | `quality`, `rtc` (Zustand beim letzten Abgleich), `synced`, `lastSyncUtc`, `lastSyncQuality`, `lastSyncAgoS`, `syncCount`, `uptimeS` |

`setRtcFromNtp` liefert `NoRtc` ohne Netz anzufassen, wenn der RTC nicht antwortet,
`NoNetwork`, wenn die Verbindung nicht verfügbar ist oder nicht zustande kommt,
`Timeout` bzw. `Error` bei der NTP-Anfrage oder beim Schreiben in den RTC. Die
NTP-Zeit wird auch dann `world_time`, wenn das Schreiben scheitert.

### Zeitstempel und Zeiträume

`Stamp` ist reine Daten ohne Zeiger: `world` (0 bei `None`), `uptimeMs`,
`bootId`, `quality`, drei reservierte Bytes. `elapsedSeconds(earlier, later, out)`
liefert den Zeitraum in ganzen Sekunden (negativ, wenn die Weltzeiten rückwärts laufen):

- gleiche `bootId` und nicht 0: Differenz der `uptimeMs`, immer bekannt;
- sonst bekannt nur, wenn beide Stempel eine echte Weltzeit tragen; Differenz der
  `world`-Werte;
- sonst `false` („unbekannt“), `out` bleibt unberührt.

## Schnittstellen der Quellen (`Sources.h`)

Die Lib kennt nur diese abstrakten Klassen; der Nutzer setzt Implementierungen ein
(ESP32-Adapter in `//libs/WorldTime:esp32`, Attrappen in den Fachtests).

| Klasse | Aufrufe | Pflichten |
|---|---|---|
| `MonotonicClock` | `nowUs()` | `esp_time`: monoton, Mikrosekunden, beginnt um 0 beim Start |
| `RtcSource` | `read(utc)`, `write(utc)` | `read`: `Valid` mit gesetztem `utc`, `Invalid` (`utc` kann die unzuverlässige Zeit enthalten), `Absent` (`utc` unberührt). `write` stellt die Zeit und macht sie gültig (löscht OSF), `false` bei jedem Fehler. Kein Absturz, kein Hängen bei Busfehlern |
| `NtpSource` | `fetch(timeoutMs, utc)` | die Verbindung steht schon; wartet höchstens `timeoutMs`; `Ok`, `Timeout`, `Error` |
| `NetworkLink` | `available()`, `acquire(interactive)`, `release()`, `connected()` | `available()` false: die Verbindung ist nie zu haben (`acquire` wird dann nicht gerufen). `acquire` blockiert, bis sie nutzbar ist oder scheitert; `interactive` erlaubt dem Anbieter, den Nutzer nach fehlenden Daten zu fragen. `release` gibt sie zurück (darf das Funkmodul abschalten), harmlos wenn sie nicht oben ist. Die Lib berührt keine Zugangsdaten |
| `SystemTime` | `get(utc)`, `set(utc)` | `get` liefert die Systemzeit der Plattform oder `false`, wenn man ihr nicht trauen kann (z. B. nach einem Power-on-Reset); `set` wird nach jedem guten Abgleich gerufen |

### Adapter für den ESP32

| Adapter | Verhalten |
|---|---|
| `Ds3231` | RTC über den I²C-Treiber der IDF (Master, nicht Wire; derselbe Port nicht gleichzeitig mit Wire). `Config`: `port` (0), `sdaPin` (21), `sclPin` (22), `address` (0x68), `speedHz` (100000), `timeoutMs` (30 je Übertragung), `internalPullups` (an). `begin()` installiert den Treiber (idempotent, bei Fehler kein neuer Versuch, dann jeder Aufruf `Absent`); `probe()` fragt, ob der Chip antwortet. `read`: Burst der Register `0x00`–`0x0F`; `Invalid`, wenn OSF gesetzt ist oder die Register kein gültiges Datum enthalten; 12- und 24-Stunden-Modus, Jahrhundert-Bit. `write`: 24-Stunden-Modus, Jahre 2000–2099 (sonst `false`), schaltet den Oszillator im Batteriebetrieb ein (EOSC = 0), löscht OSF und liest es zur Kontrolle zurück |
| `Esp32Sntp` | `NtpSource` über `esp_sntp` (zwei Server, sofortiger Sync-Modus); startet SNTP je Anfrage und stoppt es danach; liefert die Systemzeit nach dem Sync |
| `Esp32SystemTime` | `get` weist die Systemzeit nach `ESP_RST_POWERON` ab, sonst `gettimeofday`; `set` ruft `settimeofday` |
| `Esp32Timer` | `nowUs()` aus `esp_timer_get_time` |

## Zone

`Zone.h` rechnet UTC in Ortszeit mit Sommerzeit nach einer POSIX-TZ-Regel, ohne
newlib. `parsePosixTz(tz, zone)` nimmt Zeichenketten der Form
`std offset [dst [offset] [,start[/time],end[/time]]]`:

- Namen: drei oder mehr Buchstaben oder beliebige Zeichen in `<…>`; sie werden auf
  sieben Zeichen gekürzt.
- Offsets: `[+|-]hh[:mm[:ss]]` im POSIX-Vorzeichen (`CET-1` ist UTC+1); intern Sekunden
  **östlich** von UTC.
- Regeln nur in der Form `Mm.w.d[/time]` (Monat, Woche 1–5 mit 5 = letzte, Wochentag
  0 = Sonntag). Die Formen `Jn` und `n` werden nicht unterstützt; ein Fehler liefert
  `false` und lässt die Zone unberührt.
- Ohne Sommerzeit-Teil gibt es keine Umstellung (`hasDst` false). Folgt dem
  Sommerzeit-Namen keine Regel, gilt wie bei glibc die US-Regel (zweiter Sonntag im
  März bis erster Sonntag im November, 02:00); ohne Offset des Sommerzeit-Namens
  ist er eine Stunde vor der Normalzeit.

`toLocal(zone, utc)` liefert `LocalTime`: Datum und Uhrzeit, Offset, `dst`, Namensabkürzung.
`kEuropeBerlin` ist `CET-1CEST,M3.5.0,M10.5.0/3`. `Civil.h` bietet Schaltjahr,
`daysInMonth`, `isValid`, `toSeconds`/`fromSeconds` (mit Wochentag) und
`formatDateTime` (`YYYY-MM-DD HH:MM:SS`).

## Konsolenbefehle

Die Firmware liest Befehle von der seriellen Schnittstelle ([[arch_firmware#Konsole]]).
Zur Zeit gehören diese dazu; die Ausgabe läuft als Log-Zeilen:

| Befehl | Wirkung |
|---|---|
| `time` | gibt `world_time` (UTC), `local_time`, `quality`, die `esp_time` in Sekunden, den RTC-Zustand (jetzt gelesen, mit `rtc_time`), die Einstellung WLAN und den letzten Abgleich (Quelle und Alter) aus |
| `time ntp` | stellt den RTC per NTP (`setRtcFromNtp(true)`: die Abfrage der Zugangsdaten ist erlaubt, [[arch_wlan#Serielle Abfrage]]); loggt `time: set RTC from NTP: <Ergebnis>` und danach die Ausgabe von `time` |

Ein `time` mit anderen Argumenten meldet `command: usage: time | time ntp`.
Die Befehle `reboot`, `panic` und `help` sowie unbekannte Eingaben stehen in
[[arch_firmware#Konsole]].

Die Zeilen von `time`:

```text
time: utc=<YYYY-MM-DD HH:MM:SS> local=<YYYY-MM-DD HH:MM:SS CET|CEST> quality=<rtc|ntp|retained|none> uptime=<s> s
time: rtc=<absent|invalid|valid> rtc_time=<YYYY-MM-DD HH:MM:SS|-> wlan=<enabled|disabled>
time: last sync <s> s ago via <Quelle> (<UTC>), syncs=<n>
```

Ohne Weltzeit stehen `-` statt der Zeiten; hat noch kein Abgleich eine Zeit
geliefert, lautet die dritte Zeile `time: no sync has given a world time yet, syncs=<n>`.
Mit `wlan=disabled` meldet `time ntp` `no_network`, ohne WLAN anzufassen (antwortet der
RTC nicht, kommt zuerst `no_rtc`).

## Fachtests

`tools/fw/test_worldtime.cpp` in `//tools/fw:test` prüft den Kern auf dem PC mit
Attrappen der Quellen: Kalenderrechnung, Zone und Sommerzeit, Reihenfolge der Quellen,
Anker und Sprung, `pollRtc`, `setRtcFromNtp`, Zeitstempel und `elapsedSeconds`
([[howto_build_flash#Fachtests ausführen]]). Die ESP32-Adapter prüft der Nutzer am Gerät.
