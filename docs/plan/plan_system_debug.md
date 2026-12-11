---
type: plan
topic: system
status: aktiv
---

# Plan: Firmware-Architektur — Log, Debug-Konsole, Test-Kind

Teil von [[plan_system]] (Tasks F1, F2, F6, F15), neben dem technischen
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

## Test-Kind

Ein Host-Werkzeug spielt ein Kind nach den Profilen des Simulators (aktiv,
normal, faul aus `tools/html-helper/sim-config.yml`, Abschnitt `profile`)
gegen das echte Gerät, mit echter Firmware und echter Spiellogik, in bis zu
100-facher Zeit. Es prüft, ob das Gerät das Spiel so trägt, wie der
Simulator es vorhersagt: Überleben, Pflegeaufwand, Häufchen, Krankheit.

- **Ablauf:** Das Werkzeug stellt per Konsole Startzustand und Tempo ein
  (`wipe`, `time set`, `time scale 100`, `evt on`), dann „blickt“ es nach
  den Blick-Intervallen des Profils aufs Gerät und handelt nach dessen
  Reaktions-Regeln (Rangfolge Medizin, Häufchen, Baden, Füttern, Spielen;
  Vergessen, Betreuung, Licht aus). Alle Zeiten des Kindes laufen in
  Spielzeit, die es aus dem Ereignisstrom liest; das Werkzeug ist dadurch
  vom Tempo unabhängig.
- **Zwei Steuerarten:** *Tasten* (`B_L`/`B_M`/`B_R`): navigiert die echten
  Menüs und testet die Bedienung mit; das ist der Standard. *Aktionen*
  (`act …`): unabhängig vom Menü, für lange, schnelle Läufe der reinen
  Spiellogik.
- **Minispiele:** Im Tasten-Modus meldet das Gerät per Ereignis, wann
  gedrückt werden muss; das Werkzeug trifft mit der Geschick-Wahrscheinlichkeit
  des Profils. Im Aktions-Modus würfelt die Firmware das Ergebnis mit
  demselben Geschick-Wert.
- **Ereignisstrom:** `#evt <spielminute> <name> <werte>`, z. B. Häufchen,
  Bedarf beginnt/endet, Schlaf, Nickerchen, krank, Stufe, Tod, Screen,
  Minispiel-Signal, Zustand nach jeder Aktion. Das Werkzeug reagiert darauf,
  statt ständig `state` abzufragen.
- **Tempo:** Bei 100-fach dauert eine Spielminute 0,6 s, ein 17-Tage-Leben
  rund 4 h. Die Spiellogik rechnet eine Minute in Mikrosekunden, Grenze ist
  eher die Bildausgabe; die Engine zeichnet ohnehin höchstens 30 Bilder/s.
  Für noch schnellere reine Logik-Läufe bleibt `time warp`.
- **Ruhezustand im Test:** Das 2-min-Zeitlimit läuft in Echtzeit; bei
  100-fach schaut das Test-Kind öfter als alle 2 min, das Gerät schliefe nie.
  Für Testläufe lässt sich das Zeitlimit in Spielzeit umschalten, damit
  Schlaf, Wecken und Nachrechnen mitgetestet werden.
- **Protokoll und Vergleich:** Das Werkzeug schreibt je Lauf eine CSV
  (Spielminute, Werte, Aktionen, Ereignisse). Dieselbe Auswertung wie für
  den Simulator (`helper/analysis/pflegefrequenz.js`) rechnet daraus Pflege
  pro Tag; Gerät und Simulator lassen sich so direkt vergleichen.
- **Wiederholung (Replay):** Spielt das Werkzeug die Aktionsfolge eines
  Simulator-Laufs mit demselben Zufalls-Startwert ab, müssen die Werte
  Minute für Minute gleich sein. Das ist der schärfste Test, ob die
  C++-Spiellogik dem Simulator entspricht.
- **Umsetzung (Annahme):** Python mit pyserial aus der PlatformIO-Umgebung
  unter `tools/dbg/`, wie das übrige Host-Werkzeug; das Kind-Modell folgt dem
  des Simulators, die Profil-Werte liest es aus `sim-config.yml`. Den Lauf
  startet der Nutzer, denn er greift auf den COM-Port zu.
- **Später ohne Gerät:** Ein Host-Build der Spiellogik ([[todo]]) könnte
  dieselben Läufe auf dem PC noch schneller rechnen; das Test-Kind prüft
  dann zusätzlich Firmware, Tasten und Zeitverhalten.
