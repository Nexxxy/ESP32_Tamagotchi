---
type: spec
topic: system
status: aktuell
---

# Spec: Teststufen und Usecases

Was für die Tests gilt: die zwei Stufen, das Format der Usecases, die Abweichungen am Board,
die Exit-Codes, die Ausgabeordner und der Katalog. Präsens, datumsfrei. Bedienung:
[[howto_test]]; der Simulator: [[arch_pcsim]]; das Warum: [[decisions]].

## Stufen

| Stufe | Frage | Wo | Womit |
|---|---|---|---|
| 1 Unittest | Rechnet bzw. entscheidet diese Funktion richtig? | PC | `//tools/fw:test` ([[arch_firmware#Fachtests]]), `//tools/sim:test` |
| 2 Usecase | Erlebt der Spieler, was das Konzept verspricht? | SIL (`tamasim`) und HIL (Board) | die Dateien `tests/usecases/uc_*.txt` |

- **SIL** ist die Firmware-Verdrahtung auf dem PC in virtueller Zeit ([[arch_pcsim]]).
- **HIL** ist dieselbe Firmware auf dem Board, bedient mit virtuellen Tasten und
  Konsolenzeilen, beobachtet über den debugMonitor.
- Jede Prüfung steht auf der niedrigsten Stufe, die den Fehler finden kann: alle Zweige,
  Grenzwerte und Tabellen in Stufe 1; Stufe 2 prüft je Usecase einen typischen Weg und die
  wichtigste Ausnahme.
- Ein Usecase geht erst ans Board, wenn er im SIL grün ist (oder `only hil` trägt).
- Beide Stufen sind optional. Verbindliches Test-Kommando ist der Build ([[spec_build]]).

Startpunkt ist `tools/ps/test.ps1` ([[howto_test#Aufrufe]]).

## Dateien

| Ort | Inhalt |
|---|---|
| `tests/usecases/uc_<name>.txt` | ein Usecase |
| `tests/usecases/start/<name>.txt` | gemeinsame Anfänge (Startzustände), eingefügt mit `use` |
| `tests/format/` | Prüfdateien der beiden Leser des Formats |
| `tools/pcsim/scripts/smoke.txt` | Beispiel mit Screenshots, läuft im vollen PC-Lauf mit (`only sil`) |

Zwei Leser lesen dieselben Dateien: `tamasim` (SIL, `tools/pcsim/usecase_parse.cpp`) und
`tools/ps/usecase-format.ps1` (HIL). Beide liefern dieselbe kanonische Form bzw. dieselbe
Fehlermeldung. Die genauen Regeln des Formats stehen im Kopf von `tools/pcsim/script.h`.

## Format

Eine Anweisung je Zeile. Ein Kommentar beginnt mit `#` als erstem Zeichen der Zeile
(nach Leerraum) oder mit ` # ` mitten in der Zeile; `#evt` in einem Muster ist also kein
Kommentar. `<Zeit>` ist eine Zahl mit `s` oder `ms`, ohne Einheit Sekunden. `<Tasten>` ist
`L`, `M`, `R` oder eine Kombination wie `L+R`.

| Anweisung | Bedeutung |
|---|---|
| `usecase <Text>` | erste Anweisung der Datei, Titel im Bericht |
| `covers <Konzept-Abschnitt>` | Verweis auf das Konzept, mindestens einer je Usecase |
| `only sil` / `only hil` | läuft nur dort; der Grund steht im Kommentar |
| `use <Anfang>` | fügt `start/<Anfang>.txt` ein (dort kein `usecase`, `covers`, `only`, `use`) |
| `step <Text>` | benannter Schritt, erscheint im Bericht |
| `press <Tasten>` | Tasten antippen, danach 300 ms Pause |
| `hold <Tasten> <Zeit>` | Tasten halten, danach 500 ms Pause |
| `cmd <Zeile>` | Konsolenzeile; wartet auf die Antwort, `> err` ist ein Fehler. `reboot` und `panic` sind verboten (`restart`) |
| `cmd_err <Zeile>` | wie `cmd`, erwartet aber `> err` |
| `wait <Zeit>` | Zeit vergehen lassen |
| `expect log <Regex> [where <feld> <=\|>=\|== <Zahl>] [within <Zeit>]` | eine Zeile seit der letzten Eingabe passt, notfalls kommt sie noch in dieser Zeit (Vorgabe 2 s); `where` prüft zusätzlich `<feld>=<Zahl>` derselben Zeile |
| `expect nolog <Regex> [for <Zeit>]` | keine Zeile seit der letzten Eingabe passt, auch nicht in der angegebenen Zeit |
| `expect count <n> <Regex>` | genau `n` passende Zeilen im ganzen Usecase, über Neustarts hinweg; geprüft an seinem Ende |
| `allow log <Regex>` | diese Warnung bzw. dieser Fehler im Log ist erwartet |
| `state <Name>` | hält die exakte Antwort von `get` fest (`fmt exakt`, `get`, `fmt dez`); zählt nicht als Eingabe; der Name ist je Usecase eindeutig |
| `restart [after <Zeit>]` | Stromausfall und Neustart mit demselben Spielstand, ohne Speichern; `after` ist die Zeit ohne Strom |
| `shot <Datei>` | Screenshot (`.bmp` oder `.ppm`); nur SIL |

**Suchbereich:** Die **letzte Eingabe** ist `press`, `hold`, `cmd`, `cmd_err` oder
`restart`; vor der ersten zählt alles seit dem Start. `expect log` und `expect nolog` sehen
nur die Zeilen danach.

**Muster** sehen nur den Text der Meldung, ohne Level und Zeitstempel. Die Antworten auf
`alive on` und auf die Befehle von `state` sieht kein `expect`.

**Ohne Anweisung geprüft:** `boot: ready` und `game: load none` beim Start, `boot: ready`
nach `restart`, im ganzen Lauf keine Warnung und kein Fehler (außer der eigenen Warnung des
Simulators). Beim Start und nach `restart` senden beide Leser `alive on`, damit die
Zeilen `alive …` für `expect` da sind ([[arch_firmware_log]]).

**Unabhängigkeit:** Jeder Usecase beginnt mit leerem Speicher, läuft allein und in jeder
Reihenfolge, im SIL auch gleichzeitig mit anderen.

## Abweichungen am Board

Der HIL-Läufer (`tools/ps/test-hil.ps1`) folgt dem Format mit diesen Unterschieden:

| Punkt | HIL |
|---|---|
| Start eines Usecases | `wake`, `save erase all`, Reset durch den debugMonitor, `boot: ready`, `game: load none`, `game: level=0 (default)`, `alive on` |
| `press`, `hold` | virtuelle Tasten ([[spec_state_machine_screens#Virtuelle Tasten]]) |
| schlafendes Board | der Läufer weckt es mit `wake`; ein `press` oder `hold`, das geweckt hätte, tut sonst nichts |
| `expect log … within`, Antwort der Konsole | 3 s zusätzlich für den Weg über den Monitor |
| `expect nolog … for` | ohne Zuschlag: Das Fenster endet in Board-Zeit dort, wo es im SIL endet |
| `restart after` | höchstens 5 min; das Board bleibt so lange in Ruhe (ab 20 s schläft es, die Zeit zählt ab dann), dann Reset |
| `shot` | übersprungen |
| Zeilen mit `"` | lassen sich nicht senden |
| Ende des Laufs | Aufräumen: `time speed 1`, `save erase all`, Reset (auch nach Abbruch) |

Im SIL weckt eine Konsolenzeile das dunkle Display in virtueller Zeit nicht; Usecases wecken
deshalb mit einer Taste ([[todo]]).

## Vergleich der state-Punkte

Der SIL ist die Referenz: Ein `state`-Punkt am Board muss Zeichen für Zeichen dem gleichnamigen
Punkt im Bericht des SIL-Laufs entsprechen. Dafür steht die Spielzeit (`time speed 0`) und
Minuten kommen über `time warp`. Nach `restart after` weicht die echte Aus-Zeit ab: Die
Punkte danach gelten als nicht vergleichbar und werden nicht verglichen. Ohne SIL-Bericht
(`only hil`) wird nichts verglichen.

## Grenzen der `health`-Prüfung

Die Firmware schreibt die Zeile `health: …` ([[arch_firmware_log]]). Die Grenzen für
längsten Bildtakt, Zahl der Bilder und kleinsten freien Speicher stehen als `expect`-Zeilen
in `tests/usecases/uc_health.txt` (Dauerlauf, nur HIL) und `uc_board.txt` (kurzer Lauf). Der
Simulator hat keine Heap-Zahl (`min_heap=0`).

## Spielkern und Minispiele getrennt

- **Abläufe des Spiels** (Menü, Zimmer, Werte) hängen nicht am Minispiel: Ein Usecase, der
  nebenbei spielt, setzt zuerst `cmd minigame result 100`; dann verbucht Spielen sofort und ohne
  Runde (`a_day`, `care`, `rooms`).
- **Das Minispiel** prüfen die Fachtests von Sitzung und Spiel (fester Schritt, Seeds,
  Demo-Spieler, [[spec_minigame]]) und die Usecases `minigame` (Weg über das Menü samt
  Verbuchung) und `minigame_run` (Runde per Konsole, ohne Wertung).
- **Fehlende Grafiken** listet der volle PC-Lauf mit (`bz run //tools/fw:catalog`); die Liste
  informiert nur und ist kein Fehler.

## Exit-Codes

| Programm | Code | Bedeutung |
|---|---|---|
| `test.ps1` | 0 | bestanden (übersprungene Usecases zählen als bestanden) |
| `test.ps1` | 1 | ein Test oder der Build ist fehlgeschlagen, oder kein Usecase passt zum Muster |
| `test.ps1` | 2 | nur `-Hil`: debugMonitor oder Board nicht bereit bzw. verloren |
| `tamasim` mit `--script` | 0 / 1 | bestanden / fehlgeschlagen |
| `tamasim` | 2 | Aufruf- oder Lesefehler der Datei (`Datei:Zeile: Grund: Text`) |
| `tamasim` | 3, 4 | Fenster nicht geöffnet; die Anwendung hat einen Neustart verlangt |
| `tamasim` | 5 | übersprungen (`only hil`) |

## Ausgabeordner

Jeder Lauf leert und füllt seinen Ordner unter `_build/tests/`:

| Ordner | Inhalt |
|---|---|
| `<name>/` (ohne `uc_`) | SIL: `log.txt` (serielles Log), `err.txt`, `report.txt` (Ergebnis, Schritte, `state`-Punkte), Spielstand, Screenshots |
| `<name>/hil/` | HIL: `log.txt` (Zeilen mit ID, Quelle, Level), `report.txt` |
| `unit/`, `format/`, `parity/` | Unittests und Prüfungen des Testwerkzeugs |
| `info/catalog/` | Liste der Namen der Minispiel-Bühne ohne LUXEL-Grafik (nur Information) |

## Katalog

Am Board läuft ohne weitere Angabe nur `board` (kurzer Lauf, `test.ps1 -Hil`); die übrigen
laufen dort im Abschlusslauf (`-Hil -All`) oder einzeln (`-Hil -Usecase`).

| Usecase | Inhalt | SIL | HIL | kurzer Lauf |
|---|---|---|---|---|
| `board` | was der SIL nicht prüfen kann: Boot, virtuelle Tasten, ein Weg in echter Zeit, `state`-Vergleich, Neustart mit Flash, Schlafen und Wecken, Speicher und Bildzeit | ja | ja | ja |
| `new_life` | Ei wählen (alle drei Arten), Schlüpfen, erstes Füttern, Reset dazwischen, Baby-Mahlzeiten bis zur Ablehnung | ja | ja | – |
| `a_day` | ein Tag: Füttern, Spielen, Status, Sauber machen, Betreuung, Abend und Nacht | ja | ja | – |
| `care` | Pflege in ihren Zimmern, Häufchen verschwinden | ja | ja | – |
| `refusal` | Ablehnung im Zimmer der Aktion, im Ei in `Home`, stumm im Schlaf | ja | ja | – |
| `menus` | Aktions- und Futter-Menü als Ringe, „Zurück“, Status-Ansicht, Blick je Druck | ja | ja | – |
| `light` | Licht am Tag aus und an, auch im Ei | ja | ja | – |
| `rooms` | Wege zwischen allen sechs Zimmern, auch unterbrochen und nachts | ja | ja | – |
| `sick` | krank, Medizin, zweite Pille abgelehnt, gesund | ja | ja | – |
| `medicine_room` | Ruhezimmer `Sickroom`, solange die Medizin wirkt: Pflege in ihren Zimmern und zurück, Plus im Status, Betreuung, Ende der Wirkung | ja | ja | – |
| `medicine_sleep` | die Medizin in der Nacht: abgedunkelt, Schlaf über das Ende der Wirkung hinaus, Neustart, morgens wieder `Home` | ja | ja | – |
| `nap_and_wake` | Nickerchen, Wecken durch Pflege, Wiedereinschlafen | ja | ja | – |
| `wake_by_care` | Sauber machen, Kuchen und abgelehntes Füttern wecken | ja | ja | – |
| `night` | Lampe, Einschlafen, Kontroll-Blick, Aufwachen | ja | ja | – |
| `daycare` | Rückfrage, Sperrcode, Restzeit, Abholen, Höchstdauer, Ei | ja | ja | – |
| `daycare_night` | Abgabe und Abholen nachts, Heimkehr am Morgen | ja | ja | – |
| `neglect` | ohne Pflege zum Geist, dann Reset | ja | ja | – |
| `angel` | gepflegtes Leben bis zum Engel, auch aus der Betreuung | ja | – | – |
| `evolution` | Entwicklung wartet auf den Blick und läuft genau einmal | ja | ja | – |
| `easy` | verstecktes Menü, Grad Leicht mit eigenen Faktoren, keine Betreuung | ja | ja | – |
| `reset` | Rückfrage, Abbrüche, Reset, Grad bleibt | ja | ja | – |
| `power_off` | Spielstand, Aus-Zeit, Schonfrist | ja | ja | – |
| `display_off` | Ruhezeit, Wecken, Nachrechnen, weckender Druck ohne Wirkung | ja | ja | – |
| `display_off_keys` | die weckende Taste zählt als Blick | ja | – | – |
| `core_console` | Kern-Konsole bitgleich auf Simulator und Board, Firmware-Befehle | ja | ja | – |
| `health` | Dauerlauf: Bildtakt und Speicher gegen Grenzen | – | ja | – |
| `minigame` | Spielen über das Menü: Ablehnung, echte Runde mit Nachrechnen, festes Ergebnis, Abbruch | ja | ja | – |
| `minigame_run` | Runde des Hindernislaufs per Konsole: Verlieren, fremde Befehle, gehaltene Taste am Ende, Demo, Abbruch | ja | ja | – |
