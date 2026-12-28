---
type: arch
topic: spiel
status: aktuell
---

# Architektur: Konsolen-Kern und Test-Kind

Die Konsole ist die Befehlsschnittstelle der Spiellogik: ein zeilenbasiertes
Protokoll, das `pflege_sim.exe --console` auf stdin/stdout spricht und das die
Firmware als Konsole der seriellen Schnittstelle spricht
([[arch_firmware_konsole]]). Das Test-Kind `testkind` spielt darüber
ein Leben, genau wie der Simulator es direkt rechnet. Ist-Stand, datumsfrei.
Das Protokoll selbst (Befehle, Ereignisse, Zahlen): [[spec_sim#Konsolen-Protokoll]];
Spiellogik und Simulator: [[arch_sim]]; das Warum: [[decisions]].

## Überblick

```text
src/core/console   tama::console::Console   Befehle, Antworten, Ereignisse   (ESP32 und PC)
tools/sim          sim_console              ConfigHost, runConsole           pflege_sim --console
                   proto, transport_win     Transport, Client, ProtoPet      testkind
                   kid.h                    KidLife<P>, DirectPet            Simulator und testkind

testkind --Pipes--> pflege_sim.exe --console --> Console --> game::Pet
```

## Konsolen-Kern (`src/core/console`)

`console.h/.cpp` und `BUILD.bazel`; die Befehls- und Antwortformate stehen in
[PROTOCOL.md](../../src/core/console/PROTOCOL.md) neben dem Code. Das Paket baut
unter `bz build //...` für den ESP32 (zugleich Compile-Prüfung für die Firmware)
und über die PC-Programme für den PC; es braucht weder Heap noch Exceptions
noch stdio.

- **`Console(Balance&, Output&, Host*)`:** die Konsole führt Befehle auf einem
  `game::Pet` aus, den sie selbst hält. Die Balancing-Werte gehören dem
  Gastgeber; `set` schreibt über den `Host` hinein, danach rechnet die Konsole
  die Regeln neu.
- **Eingabe:** `execute(line)` führt eine fertige Zeile aus, `feed(char)` nimmt
  Zeichen einzeln (UART-Leser der Firmware) und führt die Zeile bei `\n` bzw.
  `\r` aus. Zeilen sind höchstens 200 Zeichen lang, zu lange meldet die Konsole
  als Fehler.
- **`Output`:** Senke der Antworten (`write(data, len)`); der Gastgeber
  entscheidet, wohin sie gehen (stdout, UART, ein String im Test).
- **`Host`:** optionale Erweiterungspunkte des Gastgebers: `setParam`/`getParam`
  (Balancing-Parameter nach Pfad, mit Grenzen), `button` (Tasten), `command`
  (Befehle, die die Konsole nicht kennt) und `help` (eigene Zeilen im Block
  `help`). Ohne `button` antworten die Tasten-Befehle mit „im SIL nicht
  verfügbar“, nicht still.
- **Aufrufe für den Gastgeber (Firmware):** Die Konsole besitzt das Leben.
  `begin(seed, uhr)` startet ein Leben ohne Antwortzeile, `catchUp(minuten, powered)` reicht Zeit nach:
  `powered = true` rechnet Spielminuten wie `time run` je Minute (Ereignisse bei `setEvents(true)`, ohne
  Halte-Bedingungen und Antwort), `powered = false` die Aus-Zeit (`Pet::restOff`, Befehl `time off`,
  Ereignis `aus`; die Spielminute steht). `setMinuteHook()` ruft den Gastgeber nach jeder gerechneten
  Spielminute (`catchUp` mit `powered = true`, `time run`, `time warp`); die Funktion darf die Konsole
  nicht zurückrufen. `setLevel()` setzt den Grad des nächsten Lebens,
  `save()`/`restore()` schreiben und lesen den Spielstand (`SaveData`). `lifeCount()` zählt die begonnenen Leben (der
  Gastgeber sieht so ein Leben, das `start` oder `reset` begonnen hat), `seed()` und
  `startClock()` liefern die Angaben des laufenden Lebens. `time run`/`time warp` und
  `catchUp(…, true)` teilen sich den Minutenschritt.
- **Zustandswort:** je Minute fasst die Konsole Zustand, Licht, unruhige Nacht,
  Allein-Schutz, Mängel (je Ursache, dazu der Mangel der starken Zone in eigenen
  Bits), die Medizin-Ablehnung, liegende Häufchen und die unterschrittenen
  Schwellen in ein Wort
  (`StateBits`); ein Ereignis meldet jede Änderung. Damit kennt ein Leser jede
  Minute zwischen zwei Halten, ohne zu fragen.
- **Aktionen und `kann`:** `Console::act(Action, Geschick, Index)` ist der eine Weg, auf dem
  eine Aktion ausgeführt wird: Es prüft die Ablehnung (`Refusal`: kein Leben, noch keine
  Spielminute, tot, Ei – dort sind nur die Lampen-Aktionen erlaubt –, dann die Regeln der
  Aktion) und führt sie aus, ohne eine Antwortzeile zu schreiben (`ActResult`: ausgeführt,
  Grund, geweckt, schlief, Ursache; beim Kuchen sind die Gründe `CakeWeak` (HP unter
  `kuchenAbHp`, wird zuerst geprüft) und `Full`; ein schlafendes Tier weckt jede Ablehnung von Füttern,
  Kuchen, Baden, Spielen und Medizin sowie eine ausgeführte Reinigung (`Pet::clean`, bei
  `CleanAll` nur die erste), nicht aber die Ablehnung der Reinigung). `cmdAct` baut daraus die Antworttexte des Protokolls; die
  Firmware ruft dieselbe Funktion für ihre Tasten auf ([[arch_spielablauf#Aktionen mit den Tasten]]).
  Für Spielen mit Minispiel gibt es daneben `check(Action, Index)`, dieselben Prüfungen ohne Ausführung
  (nichts ändert sich, niemand wird geweckt), und `bookPlay(Geschick)`, das nur noch prüft, ob es ein
  lebendes, geschlüpftes Tier gibt, dann wie `act(Play)` wirkt und die Werte sofort begrenzt
  ([[arch_minigame#Spielen über das Menü]]).
  Neben den Menü-Aktionen kennt `act` `licht_an` und `licht_aus` (jederzeit, je nach
  Lampenzustand), auch im Ei; `abholen` prüft die Mindestdauer
  der Betreuung und antwortet davor mit einem Fehler. Auf Leicht lehnt `abgabe` ab (`NoDaycare`). Die Buchstaben von `kann`
  bilden `Pet::can…()` ab; `E` (Licht an), `H` (Abholen möglich) und `R` (Spielen
  wäre ruhig) kommen zu den übrigen hinzu. `M` (Medizin) fehlt, solange
  `Pet::medicineBlockedBy()` einen Grund nennt; der Grund steht im Statusfeld
  `medizin_grund`, und `act medizin` antwortet dann mit einem Fehler.
- **Späte Begrenzung:** Aktionen begrenzen Werte erst vor der nächsten Minute,
  wie der Simulator; Spaß kann kurz über 100 liegen.
- **`time run` mit Bedingungen:** `until` hält bei Spielminute, `rng`, Häufchen,
  Krankheit, Schlaf, Stufe und Zustandswort; `draw <ab>` verwirft nach jeder
  Minute eine Zufallszahl (die Fehlwürfe des Kindes).

## Gastgeber auf dem PC (`tools/sim`)

| Datei | Aufgabe |
|---|---|
| `sim_console.h/.cpp` | `ConfigHost`: Balancing-Parameter einer `SimConfig` nach YAML-Pfad (`hp.erholung`), mit den Grenzen der Parameter-Tabelle; `runConsole(cfg, in, out)`: Zeilen von stdin lesen, Antworten nach jedem Befehl leeren. Vorgaben für `start`: Seed `seedFor(simulation.seed, 0)`, Startuhrzeit und Stufe aus der Konfiguration |
| `cli.h/.cpp` | von `pflege_sim` und `testkind` gemeinsam genutzt: Konfiguration aus Datei plus `--set`-Werten laden, Profil-Auswahl, Text-Zusammenfassung |

`pflege_sim --console` lädt die Konfiguration wie sonst, schaltet stdin und
stdout auf Binärmodus und ruft `runConsole`. Der Ablauf ist Lockstep: die Zeit
läuft nur mit `time run`/`time warp`.

## Kind-Modell als Vorlage (`kid.h`)

Das Kind eines Lebens ist die Vorlage `KidLife<P>`; `P` ist die Anbindung an
das Tier mit der Schnittstelle von `game::Pet`:

- **`DirectPet`** rechnet `game::Pet` im selben Prozess; `runLife` des
  Simulators und die Tests benutzen es.
- **`ProtoPet`** (`proto.h/.cpp`) spricht das Konsolen-Protokoll.

Dieselbe Kind-Logik läuft so in beiden Fällen, nur die Tier-Anbindung wechselt.

Das Kind schaltet das Licht abends nur im Fenster `schlaf.licht_aus_ab` bis
`schlaf.taghell_ab` aus (`KidRules::lightWin`); das Tier selbst lässt es jederzeit
zu. Zwei weitere Rituale betreffen das Licht:

- **Morgen-Licht:** Beim ersten Blick des Tages (nicht nachts) schaltet das Kind
  das Licht an, wenn es aus ist, mit der Wahrscheinlichkeit `licht_morgen`
  (einmal je Tag gewürfelt). Das weckt ein fittes Tier wie das Tageslicht.
- **Kontroll-Blick:** Nachts (Nachtschlaf in der Schonzeit, Licht aus) macht das
  Kind mit der Wahrscheinlichkeit `nacht_licht` Licht an, schaut und schaltet
  das Licht am Ende des Blicks wieder aus (eine zweite Licht-Aktion mit
  Zeitaufwand; die Prognose des Lockstep hält an dieser Minute). Das Licht brennt
  so lang, wie der Blick dauert, und weckt das Tier nur, wenn es länger als
  `aufwachen_licht` brennt. Das Morgen-Licht hat Vorrang.

Würfel fallen nur bei einer Wahrscheinlichkeit über 0, damit eine ausgeschaltete
Regel den Zufallsstrom nicht verschiebt. Vor dem Ablauf der Mindestdauer der
Betreuung blickt das Kind nicht auf das abgegebene Tier. Parameter:
[[spec_pflege_sim#Aufbau]].

Weitere Regeln des Kind-Modells:

- **Medizin und Ablehnung:** Ist das Tier krank, versucht das Kind beim Blick
  die Medizin (außer mit der Vergessens-Wahrscheinlichkeit für Medizin). Geht
  sie, weckt sie ein schlafendes Tier; lehnt das Tier sie ab
  (`Pet::medicineBlockedBy()`, [[spec_pflege_sim#Langeweile bei Müdigkeit und Medizin-Ablehnung]]),
  kümmert sich das Kind um das gezeigte Bedürfnis (Baden, Füttern oder Spielen,
  auch nachts bzw. bei respektiertem Schlaf, ohne zu vergessen und
  unabhängig von seinen Schwellen) und gibt die Medizin danach einmal, wenn sie
  jetzt geht, in demselben Blick. Die Ablehnung selbst kostet keine Zeit. Ein
  krankes Tier ohne Heil-Buff zählt für das Kind als offener Bedarf Krank, auch
  wenn es die Medizin ablehnt.
- **Abgabe in die Betreuung:** „Einmal am Tag“ ist eine Regel des Kind-Modells:
  Es gibt das Tier an einem Schultag zu Schulbeginn höchstens einmal je
  Kalendertag ab, mit der Wahrscheinlichkeit `verhalten.betreuung` des Profils;
  der Kern lässt die Abgabe immer zu. Auf Leicht gibt das Kind nie ab (dort gibt
  es keine Betreuung).
- **Lebensende in der Betreuung:** Das Kind-Modell fragt `alive()` und rechnet bis
  zum tatsächlichen Ende (`endMinute()`), das später als die geplante Lebenszeit
  (`total()`) liegen kann ([[spec_pflege_sim#Lebensende in der Betreuung]]); der Plan
  des Lockstep deckt die Minuten darüber tageweise ab, und die Aufzeichnung wächst
  mit. Das `ProtoPet` leitet das Ende aus dem Ereignis `engel` des Ziels ab.

## Test-Kind über das Protokoll

| Datei | Aufgabe |
|---|---|
| `proto.h/.cpp` | `Transport` (Schnittstelle: `write`, `flush`, `readLine`), `LoopbackTransport` (Kern-Konsole im selben Prozess), `Client` (Befehl senden, `> ok`/`> err` prüfen, Ereignisse weiterreichen, Replay-Datei mitschreiben), `Status` (Statuszeile lesen), `setupTarget` (Ziel einrichten), `ProtoPet` |
| `transport_win.cpp` | `startProcess`: `pflege_sim.exe --console` als Kindprozess über anonyme Pipes |
| `testkind.cpp` | Kommandozeile ([[spec_sim#testkind]]); Leben je Stufe und Profil, Vergleich mit dem direkten Lauf, Zusammenfassung |

Die `Transport`-Schnittstelle ist so geschnitten, dass daneben eine serielle
Schnittstelle (Gerät) dieselben Zeilen tragen kann; das Test-Kind spricht heute
nur mit dem Simulator. Das Gerät wird mit dem PC-Simulator der Firmware verglichen: Die
`state`-Punkte der Usecases müssen am Board bitgleich herauskommen ([[spec_test#Vergleich der state-Punkte]]).

### Spekulativer Lockstep

Im Simulator ziehen Tier und Kind aus **einem** Zufallsstrom: das Tier im
Minuten-Schritt (Brutdauer, Häufchen-Uhr, Zufallskrankheit), das Kind jede Minute
seinen Blick-Würfel und beim Blick seine Reaktionen. Soll das Test-Kind über das
Protokoll dieselben Leben spielen, ohne je Minute einen Befehl zu schicken, gilt:

1. **Einrichten:** `fmt exakt`, `evt on`, alle Balancing-Parameter per `set`,
   `evt unter` für die Bedarfsschwellen. Je Leben `start`; das Kind übernimmt
   `rng` aus der Antwort.
2. **Prognose:** das Kind sagt mit einer Kopie seines Zufallsstroms den
   nächsten Halt voraus (`KidScheduler::plan`): die erste Minute, in der sein
   Blick-Würfel trifft, in der es den Zustand braucht (Abgabe vor der Schule,
   Abend-Ritual) oder in der es nicht mehr würfelt.
3. **Abschnitt:** `time run until <halt> rng draw <ab>`. Die Konsole verwirft
   ab `<ab>` je Minute eine Zahl (die Fehlwürfe des Kindes) und hält schon
   vor dem Halt, sobald die Spiellogik selbst würfelt (`stop=rng`).
4. **Halt:** das Kind übernimmt `rng` aus der Statuszeile, wertet die Minuten
   aus den Ereignissen aus und handelt mit `act …`. Hat es beim Blick gewürfelt,
   schreibt es den Strom mit `set rng` zurück; weiter bei 2.

Das Ergebnis ist bitgleich zum direkten Lauf (Kennzahlen und Aggregate) bei
rund tausend Rundläufen je Leben statt einem je Minute. `ProtoPet` baut die
Minuten eines Abschnitts aus den Ereignissen; Werte des Tieres gibt es nur am
Halt und nach Aktionen.

Zusätzlich:

- **`--compare`** rechnet dieselben Leben direkt und prüft Gleichheit.
- **`--log <datei>`** schreibt die gesendeten Befehle als Replay-Datei; sie
  lässt sich mit `pflege_sim --console < datei` abspielen und ergibt dieselben
  Antworten.
- **`--loopback`** rechnet die Kern-Konsole im selben Prozess statt in einem
  Kindprozess (Tests, Messung).

## Tests

`//tools/sim:test` prüft in `test_console.cpp` Zahlen, Befehle und
Antwortformat, Aktionen und späte Begrenzung, `time run` mit Bedingungen und
Ereignissen, das Test-Kind über das Protokoll (gleiche Kennzahlen und Aggregate
wie direkt, für alle drei Profile) und das Replay.
