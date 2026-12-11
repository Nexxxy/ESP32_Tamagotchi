---
type: plan
topic: system
status: aktiv
---

# Plan: Firmware-Architektur — Log, Debug-Konsole, Test-Kind

Teil von [[plan_system]] (Tasks F1, F2, F6, F15) und [[plan_sim]] (S7), neben dem technischen
Entwurf [[plan_system_entwurf]]. Ziel: Das Gerät lässt sich über die
serielle Schnittstelle vollständig steuern und beobachten, damit Testläufe
ohne Hand am Gerät und schneller als in Echtzeit gehen.

## Log

- **Live:** Textzeilen mit Stufe und Modul über `Serial` (115200 Baud), Stufe
  per Konsole umschaltbar.
- **Persistent:** Binär-Einträge zu 16 Byte (Wanduhr, Spielminute,
  Ereignis-Nummer, zwei Argumente) in einem Ringpuffer, der roh in der
  vorhandenen Partition `spiffs` liegt (Partitionstabelle unverändert), 256 KB, also rund 16.000 Einträge. Beim Start sucht das Gerät den
  Kopf über Sequenznummern. Protokolliert werden: Start mit Reset-Grund und
  Aus-Dauer, jede Aktion, Zustandswechsel, Debug-Eingriffe, Fehler, und alle
  15 Spielminuten ein Schnappschuss aller Werte. Damit lässt sich ein Tag
  ohne angeschlossenen Monitor im Nachhinein nachvollziehen.
- **Abstürze:** der Reset-Grund im Log, die letzten Textzeilen im
  `RTC_NOINIT`-RAM (überlebt Soft-Reset und Watchdog), dazu der
  Coredump in Flash, den das SDK schon schreibt.

## Debug-Konsole

Die Konsole ist in jeder Firmware einkompiliert, auch im Release; es gibt
keine Variante ohne Konsole. Zeilenbasiert über die USB-Seriell-Verbindung, lesbar im Monitor
(`bz run //src:monitor`) und für Skripte parsebar: Antworten beginnen mit
`> ok` oder `> err`, Datenblöcke stehen zwischen `#begin <name>` und
`#end`. Über die Konsole lässt sich alles tun, was am Gerät geht, und mehr.
Vorgesehene Befehle:

| Befehl | Wirkung |
|---|---|
| `help`, `info` | Befehle; Version, Laufzeit, Reset-Grund, freier Heap (aktuell, Minimum, größter Block) |
| `get [name]`, `set <name> <wert>` | Variablen aus einer Registry lesen/setzen (Werte des Tieres, Zustände, Balancing), mit Grenzen geprüft |
| `state` | den ganzen Tierzustand ausgeben, als `name=wert`-Zeilen in einem Block |
| `B_L`, `B_M`, `B_R`, `B_LR` `[ms]` (Langform `btn <L\|M\|R\|LR> [ms]`) | Tastendruck einspeisen, mit Dauer auch lang; wirkt genau wie die echte Taste, inklusive Aufwecken |
| `act <aktion>` | Aktion direkt auslösen, ohne Menü (füttern, kuchen, spielen, baden, sauber, medizin, licht, betreuung); für schnelle Testläufe |
| `evt on\|off` | Ereignisstrom ein/aus: maschinenlesbare Zeilen `#evt <spielminute> <name> <werte>` (s. [[#Test-Kind]]) |
| `time`, `time set <datum> <uhrzeit>` | Uhr zeigen bzw. die RTC stellen |
| `time offset <dauer>`, `time scale <1–100>`, `time freeze on\|off`, `time warp <dauer>` | Debug-Eingriffe in die Zeit; Dauer als `+2h`, `90m`, `3d` |
| `time run <dauer>`, `time run until <spielminute>` | Lockstep: so schnell wie möglich bis dahin rechnen, Ereignisse melden, dann anhalten |
| `poweroff <dauer>` | Aus-Zeit simulieren und nachrechnen |
| `sleep now`, `sleep timeout <dauer> [spielzeit]`, `sleep off` | Ruhezustand auslösen, Zeitlimit setzen (wahlweise in Spielzeit), abschalten |
| `screen` | Screenshot als Index-Daten plus Palette |
| `log dump [n]`, `log clear`, `log level <stufe>` | persistentes Log auslesen bzw. leeren, Live-Stufe |
| `timers` | Scheduler-Timer mit Restzeit, Zähler, Laufzeit, Pool-Höchststand |
| `wifi set`, `ota [min]` | WLAN-Zugangsdaten setzen; OTA-Fenster öffnen |
| `save`, `load`, `wipe`, `reboot` | Spielstand speichern, laden, löschen; Neustart |

Das Host-Werkzeug `tools/dbg/` schickt Befehle, speichert das Log als
CSV/Text und Screenshots als PNG; es startet nur der Nutzer, denn es greift
auf den COM-Port zu.

## Testen: SIL vor HIL

Das meiste wird ohne Gerät getestet (Software in the Loop, SIL); das Gerät
(Hardware in the Loop, HIL) prüft nur, was nur am Gerät geht.

| Stufe | Was läuft | Prüft | Dauer je Leben |
|---|---|---|---|
| SIL: Simulator | `pflege_sim.exe` mit der C++-Spiellogik aus `src/core` (dieselbe wie auf dem Gerät) und den Kind-Profilen ([[plan_sim]]) | Balancing, Regeln, Pflegeaufwand, Konsolen-Protokoll | Millisekunden; 300 Leben in wenigen Sekunden |
| HIL, Lockstep | echtes Gerät, Test-Kind über die Konsole, Zeit springt von Blick zu Blick | Firmware im Ganzen: Tasten, Menüs, Speichern, Nachrechnen | unter 1 min (Aktionen) bzw. einige Minuten (Tasten) |
| HIL, Echtzeit | echtes Gerät, Tempo 1- bis 100-fach | Zeitverhalten, Ruhezustand, Wecken, Strom, Stabilität über Tage | 100-fach rund 4 h |

Grundsatz: Eine Regel wird im Simulator balanciert und getestet; weil
Simulator und Gerät denselben C++-Code rechnen, bestätigt das Gerät nur noch
Bedienung, Zeitverhalten, Schlaf und Speichern.

## Test-Kind

Ein Test-Werkzeug spielt ein Kind nach den Profilen des Simulators (aktiv,
normal, faul aus `tools/html-helper/sim-config.yml`, Abschnitt `profile`).
Es spricht immer dasselbe Konsolen-Protokoll, ob mit `pflege_sim.exe
--console` über stdin/stdout (SIL) oder mit dem Gerät über die serielle
Schnittstelle (HIL). Ein Werkzeug, zwei Ziele.

- **Ablauf:** Das Werkzeug stellt per Konsole den Startzustand ein (`wipe`,
  `time set`, `evt on`), „blickt“ nach den Blick-Intervallen des Profils aufs
  Tier und handelt nach dessen Reaktions-Regeln (Rangfolge Medizin,
  Häufchen, Baden, Füttern, Spielen; Vergessen, Betreuung, Licht aus).
- **Lockstep statt festem Tempo:** Mit `time run <dauer>` bzw.
  `time run until <spielminute>` rechnet das Ziel so schnell es kann bis zum
  nächsten Blick des Kindes, meldet die Ereignisse dazwischen und wartet dann
  auf die Aktionen. Ein Leben hat je nach Profil rund 800 bis 2000 Blicke;
  bei rund 10–20 ms je Rundlauf über USB dauert ein Leben am Gerät im
  Aktions-Modus unter einer Minute. Das feste Tempo (`time scale`) bleibt
  für Tests, die echtes Zeitverhalten brauchen.
- **Zwei Steuerarten:** *Aktionen* (`act …`): unabhängig vom Menü, für
  schnelle Läufe der Spiellogik; Standard im SIL. *Tasten*
  (`B_L`/`B_M`/`B_R`): navigiert die echten Menüs und testet die Bedienung
  mit. Tastendrücke, Entprellen, Animationen und Minispiele laufen in
  Echtzeit; ein Test-Modus kürzt Animationen ab, sonst dauert ein Leben im
  Tasten-Modus deutlich länger.
- **Minispiele:** Im Tasten-Modus meldet das Gerät per Ereignis, wann
  gedrückt werden muss; das Werkzeug trifft mit der
  Geschick-Wahrscheinlichkeit des Profils. Im Aktions-Modus würfelt die
  Spiellogik das Ergebnis mit demselben Geschick-Wert.
- **Ereignisstrom:** `#evt <spielminute> <name> <werte>`, z. B. Häufchen,
  Bedarf beginnt/endet, Schlaf, Nickerchen, krank, Stufe, Tod, Screen,
  Minispiel-Signal, Zustand nach jeder Aktion.
- **Ruhezustand im Test:** Das 2-min-Zeitlimit läuft in Echtzeit; für
  Testläufe lässt es sich in Spielzeit umschalten, damit Schlaf, Wecken und
  Nachrechnen mitgetestet werden.
- **Protokoll und Vergleich:** je Lauf eine CSV (Spielminute, Werte,
  Aktionen, Ereignisse); dieselbe Auswertung wie für den Simulator
  (`helper/analysis/pflegefrequenz.js`) rechnet daraus Pflege pro Tag.
- **Replay:** Die Aktionsfolge eines Simulator-Laufs mit demselben
  Zufalls-Startwert am Gerät abgespielt muss Minute für Minute dieselben
  Werte ergeben; das prüft Uhr, Speichern und Nachrechnen der Firmware.
- **Umsetzung:** C++ unter `tools/sim/`, mit dem Kind-Modell des
  Simulators ([[plan_sim]] S7), gebaut mit dem MSYS2-GCC. Läufe gegen das
  Gerät startet der Nutzer, denn sie greifen auf den COM-Port zu.
