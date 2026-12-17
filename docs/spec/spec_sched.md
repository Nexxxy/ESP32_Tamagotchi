---
type: spec
topic: system
status: aktuell
---

# Spec: Scheduler „MicroTimerLib 2“

Der verbindliche Vertrag des Scheduler (`src/core/sched`, Namespace `sched`):
Timer-Arten, Reihenfolge, Taktung, Handles, Grenzen und Diagnose. Präsens,
datumsfrei. Einbindung in die Firmware: [[arch_firmware]]; die Timer der Firmware
sind `alive`, `buttons`, `frame`, `serial`, `timesync` und `rtcpoll`
([[arch_firmware#Timer]]), die Grafik hängt
keinen eigenen Timer in den Scheduler ([[arch_visu#Takt]]); das Warum steht in
[[decisions]], was noch kommt, in [[todo]] (Vorhaben „Firmware-Architektur“).

## Überblick

```cpp
sched::Scheduler s(&nowUs);                    // uint64_t nowUs(): Mikrosekunden, monoton
s.every(1000, &tick, ctx);                     // jede Sekunde, feste Taktung
while (true) { s.run(); wait(s.nextWakeMs()); }
```

Der Scheduler ist plattformneutral (kein Arduino, kein IDF, kein Heap, keine
Ausnahmen); die Zeitquelle (`TimeSource`, Funktionszeiger) kommt von außen. Er
loggt nicht und schläft nicht: Die Schleife ruft `run()` und wartet danach selbst
bis `nextWakeMs()`. Alle Rückrufe laufen im Aufrufer von `run()`, kooperativ;
ein langer Rückruf verzögert die anderen (`maxRunUs` zeigt es).

**Nur Echtzeit.** Es gibt keinen Zeitbasis-Parameter. Zeitsprünge (Tests,
Nachrechnen) macht der Aufrufer über die Zeitquelle. Dauern sind Millisekunden
(`uint32_t`), intern rechnet der Scheduler mit 64-Bit-Mikrosekunden.

**Der Scheduler läuft auf `esp_time`, nicht auf der Weltzeit.** Die Zeitquelle der
Firmware ist `esp_timer_get_time` (Mikrosekunden seit dem Start, monoton, springt nie).
Datum und Uhrzeit (`world_time`, `local_time`) liefert die Lib WorldTime
([[spec_worldtime]], [[arch_worldtime]]); sie kann beim Abgleich springen und liefert
nur ganze Sekunden, beides taugt nicht für Timer. Es gibt keine Timer nach der Uhrzeit.

## Timer-Arten

| Aufruf | Art | Verhalten |
|---|---|---|
| `after(delayMs, cb, ctx, opt)` | einmalig | läuft einmal nach `delayMs` (+ `opt.offsetMs`) und wird danach freigegeben |
| `every(periodMs, cb, ctx, opt)` | zyklisch | läuft alle `periodMs`; erster Lauf bei jetzt + `offsetMs` + `periodMs`; Periode 0 zählt als 1 ms |
| `toggle(firstMs, secondMs, cb, ctx, opt)` | Wechsel (Blinken) | wechselt zwischen zwei Intervallen: erst `firstMs`, dann `secondMs`, dann wieder `firstMs`; der Rückruf bekommt den Zustand, in den er gerade eintritt (`false` = erstes Intervall läuft, `true` = zweites); Intervall 0 zählt als 1 ms |

`Options`: `name` (nur für die Diagnose; ein Literal, es muss den Timer
überleben), `priority` (höher läuft zuerst), `group` (0 = keine Gruppe),
`wakes` (nur weckende Timer zählen bei `nextWakeMs(true)`; so bestimmt der nächste
weckende Timer, wie lange das Gerät im Light Sleep bleibt), `offsetMs`
(Aufschlag auf die erste Fälligkeit).

## Reihenfolge und Taktung

- **Fällig** heißt: Fälligkeit liegt nicht nach der Zeit, die `run()` beim Start
  einmal liest. Bei gleicher Fälligkeit läuft der Timer mit der höheren
  Priorität zuerst, dann der ältere (Erzeugungsreihenfolge). Eine zeitlich weiter
  vorn liegende Fälligkeit geht der Priorität vor.
- **Feste Taktung:** Die nächste Fälligkeit eines zyklischen Timers ist die
  letzte plus die Periode, nicht „jetzt plus Periode“; der Raster driftet
  nicht. Liegt sie danach immer noch nicht in der Zukunft, werden ganze
  Perioden (bei Wechsel-Timern ganze Zyklen aus beiden Intervallen) übersprungen:
  verpasste Läufe fassen sich zu **einem** Lauf zusammen, der Raster bleibt
  erhalten. Ein Wechsel-Timer steht danach im Zustand, der zur aktuellen Zeit
  gehört. Die Fälligkeit rückt vor dem Rückruf weiter.
- **Neu oder neu gestartet in `run()`:** Ein Timer, der während `run()` erzeugt
  oder neu gestartet wird, läuft frühestens im **nächsten** `run()`. `run()` ist
  nicht verschachtelt (ein Aufruf aus einem Rückruf liefert 0) und liefert die
  Zahl der ausgeführten Rückrufe.
- **Zeit:** 64 Bit; ein Überlauf der Zeitquelle ist nicht vorgesehen.

## Handles und Pool

- Der Pool hat feste Größe: `kMaxTimers` = 32 Plätze, kein Heap.
- `Handle` (`uint32_t`) = Platz (untere 8 Bit) + Generation (obere 24 Bit,
  nie 0). `kInvalidHandle` = 0 ist nie gültig. Wird ein Platz frei, steigt seine
  Generation: ein altes Handle bleibt ungültig, auch wenn der Platz neu
  vergeben ist, und jede Operation darauf ist ein folgenloser Aufruf mit
  Ergebnis `false` bzw. 0.
- Ein voller Pool oder ein fehlender Rückruf (`nullptr`) liefert
  `kInvalidHandle` und erhöht `errors()`.

## Ändern und Löschen

| Aufruf | Wirkung |
|---|---|
| `cancel(h)` | stoppt und gibt den Timer frei; `false` bei ungültigem Handle |
| `cancelGroup(g)` | löscht alle Timer der Gruppe `g`, liefert die Zahl; Gruppe 0 tut nichts |
| `restart(h)` | startet ab jetzt mit dem gespeicherten Intervall neu; ein Wechsel-Timer beginnt wieder im Zustand `false` |
| `restart(h, ms)` | startet ab jetzt mit neuem Intervall neu (einmalig und zyklisch; `false` bei einem Wechsel-Timer; zyklisch mit 0 zählt als 1) |

Alle Aufrufe sind auch **im Rückruf** erlaubt, auch auf den laufenden Timer:

- Ein einmaliger Timer bleibt während seines Rückrufs gültig und kann sich
  selbst neu starten; danach wird er freigegeben, wenn er nicht neu gestartet
  wurde.
- Ein zyklischer Timer darf sich im Rückruf löschen oder neu starten.
- Löscht ein Rückruf andere Timer oder erzeugt neue (auch auf einem eben
  freigewordenen Platz), bleibt das Verhalten wohldefiniert; ein gelöschter Timer
  läuft nicht mehr.

## Nächste Weckzeit

`nextWakeMs(wakingOnly = false)`: Millisekunden bis zur nächsten Fälligkeit, auf
ganze Millisekunden **aufgerundet**; 0, wenn schon etwas fällig ist; `kNever`
(`0xFFFFFFFF`), wenn nichts ansteht (ein sehr großer Wert wird auf `kNever − 1`
begrenzt). Mit `wakingOnly` zählen nur Timer mit `options.wakes`. Das ist die
Zahl, mit der die Schleife wartet: wach mit allen Timern (`nextWakeMs()`), im Light
Sleep nur mit den weckenden (`nextWakeMs(true)`, [[arch_spielablauf#Ruhezustand und Light Sleep]]);
Details der Schleife: [[arch_firmware#Hauptschleife]].

## Diagnose

| Aufruf | Ergebnis |
|---|---|
| `valid(h)` | Handle ist gültig |
| `info(h, out)`, `infoAtSlot(i, out)` | `TimerInfo`: `handle`, `name`, `kind`, `priority`, `group`, `wakes`, `state` (Wechsel-Timer), `pending` (`false` für einen einmaligen Timer in seinem eigenen Rückruf), `remainingMs` (0 wenn überfällig oder nicht anstehend), `runCount`, `maxRunUs` (längste Rückruflaufzeit); `infoAtSlot` liefert `false` für einen freien Platz |
| `activeCount()` | Zahl der lebenden Timer |
| `highWater()` | größte gleichzeitige Zahl lebender Timer |
| `errors()` | Zähler für voller Pool und fehlenden Rückruf |
| `nowUs()` | die Zeit der Zeitquelle |

## Fachtests

`//tools/fw:test` enthält die Fachtests des Scheduler mit einer Testuhr
(`tools/fw/test_sched.cpp`): Reihenfolge und Priorität, feste Taktung ohne Drift,
zusammengefasste Läufe und sehr große Zeitsprünge, 64-Bit-Zeit,
Wechsel-Timer, Löschen und Neustarten im eigenen und in fremden Rückrufen,
Anlegen im Rückruf, Platzwiederverwendung, veraltete Handles und Generationsüberlauf,
voller Pool, fehlender Rückruf, Gruppen, `nextWakeMs` (Aufrunden, nur
weckende Timer), Startversatz und Diagnose. Bedienung: [[howto_build_flash#Fachtests ausführen]].
