---
type: arch
topic: spiel
status: aktuell
---

# Architektur: Spiellogik und Pflege-Simulator

Die Spielregeln liegen einmal in C++ (`src/core`) und laufen unverändert auf dem
ESP32 und auf dem PC. Darauf setzt der Pflege-Simulator `pflege_sim.exe` auf
(`tools/sim`); die HTML-Seite zeigt seine Ergebnisse an. Ist-Stand, datumsfrei.
Schnittstellen und Formate: [[spec_sim]], Konfigurationsformat:
[[spec_pflege_sim]]; Bedienung: [[howto_pflege_sim]]; die PC-Toolchain, mit der
alles baut: [[arch_build_host]]; das Warum: [[decisions]]; das
Spielkonzept, das gerechnet wird: [[konzept_spiel]]. Das
Konsolen-Protokoll und das Test-Kind: [[arch_sim_konsole]].

## Überblick

```text
params.json  --gen_schema.py-->  balance_gen.h      src/core/balance   tama::Balance
 (Schema)                        sim_params_gen.h   tools/sim          SimParams, kParams
                                 sim_schema.json    Regler der HTML-Seite

src/core/rng      Mulberry32, JS-Mathematik     --+
src/core/game     Pet, Rules, Minuten-Schritt   --+--> tools/sim (simlib): Kind, Auswertung, Job
src/core/console  Konsolen-Protokoll            --+      |-- pflege_sim.exe (Kommandozeile, JSON, --console)
                                                         |-- testkind.exe (Test-Kind über das Protokoll)
                                                         `-- test.exe (Tests)

pflege_sim.html <--HTTP--> sim_server.py --Prozess, stdin/stdout--> pflege_sim.exe
```

- `src/core` kennt weder Arduino noch Dateien noch Ausgabe; `tools/sim` gibt es
  nur auf dem PC.
- Alle Parameter stammen aus einer Datei, `params.json`; der Generator macht
  daraus die Balancing-Struktur der Spiellogik, die Parameter-Tabelle des
  Simulators und die Regler der Seite ([[spec_sim#Parameter-Schema]]).

## Spiellogik im Kern

Vier Bibliotheken, plattformneutral: kein Heap, keine Exceptions, keine
Ein-/Ausgabe, kein Arduino und kein IDF. Sie bauen unter `bz build //...` für
den ESP32 (Standard-Plattform) und über die PC-Programme für den PC.

| Paket | Inhalt |
|---|---|
| `src/core/balance` | `balance_gen.h`: `tama::Balance`, aus dem Schema erzeugt, mit den Standardwerten als `constexpr defaultBalance()`. Nur `double`-Felder. |
| `src/core/rng` | `rng.h`: `Mulberry32` und `seedFor`. `jsmath.h/.cpp`: `js::round`, `js::log`, `js::cos`, `js::toUint32`, `js::toInt32`. |
| `src/core/game` | `game.h/.cpp`: `Rules`, `compile()`, `Pet`, `MinuteInfo`; `off_time.cpp`: Aus-Zeit (`Pet::restOff`); `snapshot.cpp`: Spielstand (`Pet::snapshot`/`restore`). |
| `src/core/console` | `console.h/.cpp`: das Konsolen-Protokoll ([[arch_sim_konsole]]). |

`src/core/core.bzl` hält `CORE_COPTS` (`-std=gnu++17 -ffp-contract=off`), die
jedes Core-Paket und jedes Simulator-Ziel als `copts` bekommt.

### `game`

- **`Rules`** sind die kompilierten Regeln: `compile(const Balance&, Rules&)`
  rechnet aus der Balancing-Struktur für die gewählte Schwierigkeitsstufe alle
  Schwellen, Raten, Zeitfenster (als Minuten-Bitfelder `MinuteSet`) und
  Altersstufen-Faktoren vor. Neben 0 bis 2 gibt es `kLevelEasy` (4, Leicht: eigene Faktoren
  `schwierigkeit.leicht.*` plus Sonderregeln: Schlaf nach der Uhr ohne Wirkung der Lampe, keine
  unruhige Nacht, HP-Sicherung; die Betreuung lehnt die Konsole ab). Jede andere Zahl (die Auswahl
  „Alle“) rechnet wie Normal.
- **`Pet`** ist ein Leben: `start()` würfelt die Brutdauer, `tick()` rechnet
  eine Spielminute (Kontext aus Uhr, Stufe, Licht, Betreuung und unruhiger
  Nacht; Abbau; Häufchen-Uhr; Allein-Schutz und HP mit dem Tod;
  Zufallskrankheit; Schlaf). Danach folgen in derselben Minute die Aktionen des
  Spielers (`feed`, `play`, `cake`, `bath`, `clean`, `giveMedicine`, `lightOff`,
  `lightOn`, `wake`, `daycareStart`/`daycareEnd`, `noteLook`), jeweils mit einer
  `can…()`-Prüfung (`canLightOn`, `canDaycareEnd` nach der Mindestdauer,
  `playIsQuiet` für das ruhige Spiel). Der Simulator ruft sie aus dem
  Kind-Modell auf, die Konsole aus Befehlen ([[arch_sim_konsole]]).
  `alive()` ist wahr, solange das Tier nicht tot ist und sein Ende nicht eingetreten
  ist; das Ende der Lebenszeit (`total()`, geplant) wartet in der Betreuung, `endMinute()` ist
  das tatsächliche Ende ([[spec_pflege_sim#Lebensende in der Betreuung]]);
  `daycareMinutesToReturn()` liefert lesend die Minuten bis zur Höchstdauer.
  `deficit(c)` sagt, ob der Mangel `c` gerade gilt (auch dort, wo er keine HP
  kostet), `deficitStrong(c)` ob er in der starken Zone liegt (Satt, Spaß und
  Hygiene unter ihrer Schwelle; Müdigkeit und Häufchen haben keine Zonen).
  `deficitNow(c)` ist die lesende Abfrage mit denselben Bedingungen wie der Mangel-Schritt
  des Minuten-Schritts, aber auf den aktuellen Werten (ohne Stand des letzten Schritts); im
  Ei und vor der ersten Minute ist sie `false`. Die Taghell-Prüfung des Minuten-Schritts
  (die Lampe geht an) liegt vor dem Ende des Schritts im Ei: Auch im Ei geht die Lampe um
  `taghell_ab` an.
- **`MinuteInfo`** liefert, was Auswertung und Kind pro Minute brauchen (Uhrzeit,
  Tag, Zustand, Häufchen-Ereignisse einschließlich Ausgang der Häufchen-Uhr
  (`poopAppeared`, `poopWaits`, `poopExpired`, `poopSkipped`), Krankheit, Tod,
  Beginn von Nickerchen (`napStart`) und Nachtschlaf (`nightStart`)).
- **Häufchen-Liste:** ein Feld fester Größe `game::kMaxPoops` im `Pet`, auf
  Gerät und PC dieselbe Größe; sie ist zugleich die Obergrenze des Parameters
  `hygiene.haeufchen_max`. Die Regel selbst steht in
  [[spec_pflege_sim#Aufbau]] bzw. im Parameter-Schema.
- **Regeln hinter Reglern:** Mittlere Zone und Heil-Buff-Modus (`midU`, `midF`,
  `midHeal`, `medMode`), Häufchen und Spaß im Schlaf der Schonzeit
  (`poopNightMax`, `poopRest`, `brakeSpass`), ruhiges Spiel (`quietSpass`,
  `quietFit`), Mindestdauer und Modus der Betreuung (`betrMin`, `betrMode`,
  `betrAbbau`), ruhende Langeweile bei Müdigkeit (`lwPause`), Ablehnung der
  Medizin (`medRefuse`), unruhige Nacht im Nickerchen (`lnNap`), die Spaß-Kosten
  des Weckens (`weckSpass`) und Wieder-Einschlafen
  (`reSleepOff`, `reSleepOn`) sind Parameter ([[spec_pflege_sim]]); `compile()` macht daraus
  Felder in `Rules`. Jede dieser Regeln lässt sich über ihren Regler
  abschalten; die Standardwerte stammen aus dem Balancing. Das Licht ist ein
  Zustand des Zimmers: `canLightOff()` gilt, solange die Lampe an ist, zu jeder
  Uhrzeit. Das Fenster `licht_aus_ab` bis `taghell_ab` gehört nur zum
  simulierten Spieler (`KidRules::lightWin`, `tools/sim`): Das Kind schaltet das
  Licht nur darin aus.
  Hält die Regel Minuten an (`poopRest`, Betreuung Modus 1), zählt das `Pet`
  die Liegezeit der Häufchen selbst (`poopAge_`); in der Betreuung Modus 1
  merkt es sich bei der Abgabe die Böden von Satt, Fitness und Spaß
  (`betrFloor_`). Aus dem Nachtschlaf durch eine Aktion geweckt, merkt es sich
  das Wecken (`nightWoke_`) und schläft in der Schonzeit nach den Fristen der
  Regler von selbst wieder ein; ist es bei Licht an wieder eingeschlafen
  (`sleepLit_`), weckt das Licht es nicht, bis das Licht aus- und wieder
  angeschaltet wird oder Taghell ist.
- **Medizin:** `canMedicine()` gilt für ein krankes Tier ohne laufenden
  Heil-Buff und ohne Ablehnung; `medicineBlockedBy()` liefert den Grund der
  Ablehnung (Ursache des starken Mangels, aus den aktuellen Werten) oder
  `kCauseNone`, `boredomPaused()` sagt, ob die Langeweile gerade ruht. Der
  Mangel-Satz je Minute (`eff`) lässt ruhende Langeweile aus: Sie zählt weder
  für HP-Verlust noch für Erholung, Heil-Buff, Ursachen-Zähler und
  Todesursache, bleibt aber über `deficit(c)` sichtbar. `giveMedicine()` setzt
  den Heil-Buff, der bis einschließlich Minute `minute + hp.medizin_dauer`
  wirkt, und weckt ein schlafendes Tier (Rückgabe: geweckt). `medicineActive()`
  sagt, ob der Heil-Buff noch Minuten vor sich hat (auch bei einem wieder gesunden
  Tier).
- Auswertung und Kind-Modell liegen nicht in `game`, sondern in `tools/sim`.

### Gleiche Zahlen

Dieselben Eingaben ergeben auf PC und ESP32 dieselben Bits. Dafür gilt:

- **`double` überall**, kompiliert mit `-ffp-contract=off` (keine zusammengefassten
  Multiplikationen und Additionen) und ohne `-ffast-math`. Die PC-Toolchain setzt
  die Flags selbst ([[arch_build_host|Toolchain-Flags]]), die ESP32-Toolchain
  bekommt sie über `CORE_COPTS`.
- **Zufall nur mit Ganzzahlen:** `Mulberry32` und `seedFor` rechnen mit
  `uint32_t` (Überlauf modulo 2^32); die einzige Gleitkomma-Operation ist die
  exakte Division durch 2^32.
- **Rundung:** `js::round` bildet `Math.round` nach (bei .5 Richtung plus
  Unendlich, auch bei negativen Zahlen, `-0` für −0,5 bis 0).
- **`log` und `cos`:** `js::log` und `js::cos` sind Portierungen der fdlibm-Fassungen
  (`__ieee754_log`, `cos` mit `__kernel_cos`, `__kernel_sin` und
  `__ieee754_rem_pio2`), die auch V8 benutzt. Die C-Laufzeiten (MinGW/UCRT,
  newlib) weichen im letzten Bit ab. `cos` reduziert Argumente bis rund
  `2^19 * pi/2`; der Simulator braucht nur `[0, 2 pi)`. `floor`, `sqrt` und die
  Grundrechenarten sind IEEE-exakt und brauchen keine eigene Fassung.
- **Reihenfolge:** die Rechnungen und Zufallsziehungen laufen in fester
  Reihenfolge; schon eine vertauschte Ziehung ändert alle folgenden Zahlen
  (die eingefrorenen Hashes der Tests zeigen das).

## Simulator-Programm

Die Bibliothek `//tools/sim:simlib` (nur Windows x86_64) und ihre Programme:

| Datei | Aufgabe |
|---|---|
| `value.h/.cpp` | Werte-Baum (Null, Bool, Zahl, Text, Liste, Objekt) mit JSON-Ausgabe und JSON-Leser |
| `jsfmt.h/.cpp` | Zahlen und Text mit JS-Semantik: `String(x)`, `toFixed`, `Number(s)`, kürzeste float32-Darstellung, `trim` und `\s` wie im JS, UTF-16-Längen |
| `yaml.h/.cpp` | Mini-YAML-Leser mit denselben Meldungen wie der JS-Parser ([[spec_pflege_sim#YAML-Teilmenge]]) |
| `config.h/.cpp` | Laden und Normalisieren: Standardwerte, Klemmen, Runden, Ordnungsketten, Zeitfenster, Hinweise; arbeitet über die erzeugte Parameter-Tabelle `kParams` |
| `sim.h/.cpp` | Bedarfs-Ereignisse, Aggregat, `summarize`, Beispiel-Läufe (Trace), der direkte Lauf `runLife`, `runJob` über Stufen, Profile und Leben, Vergleich, Hash |
| `kid.h` | Kind-Modell (Blicke, Reaktionen, Betreuung, Abend-Ritual, Morgen-Licht, Kontroll-Blick) als Vorlage `KidLife<P>` ([[arch_sim_konsole#Kind-Modell als Vorlage (kid.h)|Kind-Modell]]) |
| `cli.h/.cpp` | gemeinsame Kommandozeilen-Teile von `pflege_sim` und `testkind`: Konfiguration laden, Profil-Auswahl, Text-Zusammenfassung |
| `sim_console.h/.cpp`, `proto.h/.cpp`, `transport_win.cpp` | Konsole auf dem PC und Test-Kind über das Protokoll ([[arch_sim_konsole]]) |
| `main.cpp` | Kommandozeile `pflege_sim` ([[spec_sim#Kommandozeile]]), auch `--console` |
| `testkind.cpp` | Kommandozeile `testkind` ([[spec_sim#testkind]]) |
| `test.cpp`, `test_config.cpp`, `test_rules.cpp`, `test_regler.cpp`, `test_console.cpp`, `test_util.h` | Tests `test.exe`, gestartet mit `bz run //tools/sim:test` |

`sim_params_gen.h` entsteht in `//tools/sim` aus dem Schema (Regel
`sim_schema_gen`); `value`, `yaml` und `config` kennen nur diesen Header, nie den
Rohtext des Schemas. Die Bibliothek `simlib` hält alles bis auf Transport und
`ProtoPet` (`protolib`, [[arch_sim_konsole]]).

- **`runJob`:** rechnet je gewählter Stufe und Profil die Anzahl Leben
  (`simulation.laeufe`); der Seed eines Lebens ist `seedFor(seed, lauf)` und für
  alle Profile gleich. Bei der Auswahl „Alle“ rechnen alle Stufen
  (`levelsToRun`, Leicht, Normal, Schwer, Ultra) mit denselben Seeds. Der Lauf meldet seinen Fortschritt über einen Rückruf.
- **Trace:** der erste Lauf und der erste Lauf mit Tod werden Minute für Minute
  aufgezeichnet; die Wertereihen sind `float` (halbe Antwortgröße, reicht für die
  Anzeige).
- **Aggregat je Altersstufe:** neben den Gesamtzählern führt das Aggregat je
  Altersstufe Aktionen, Bedarfe je Art, Mangel-Minuten je Ursache, den Ausgang
  der Häufchen-Uhr, Krankheiten, Wecken, Minuten je Zustand sowie begonnene
  Nickerchen und Nachtschlaf-Phasen. Die Mangel-Minuten gibt es gesamt
  (`defMinStage`, starke und mittlere Zone) und für die starke Zone allein
  (`defStrongMinStage`). Die Analyse-Skripte unter
  `helper/analysis/` lesen es mit `--agg` ([[spec_sim#JSON-Ausgabe]]); die
  Bedeutung jedes Feldes steht in [`tools/sim/sim.h`](../../tools/sim/sim.h).
- **Tests:** `test.exe` hat je Thema eine Datei: `test.cpp` (Zufall,
  JS-Mathematik, Zahlformat, Schema, eingefrorene Kennzahlen-Hashes und
  Fingerabdrücke aller Stufen), `test_config.cpp` (YAML, Laden und
  Normalisieren, Migration alter Dateien), `test_rules.cpp` (Regeln, Läufe,
  Statistik, Beispiel-Läufe, Aggregat je Altersstufe), `test_regler.cpp` (je
  Regler hinter einer Regel ein Fachtest direkt an `game::Pet` bzw. im
  Kind-Modell) und `test_console.cpp` ([[arch_sim_konsole#Tests]]). Exit-Code 0
  heißt alles in Ordnung. Die Hashes sind gegen die Ergebnisse des Programms
  eingefroren; ändert sich eine Regel, werden sie bewusst neu eingefroren. Es
  gibt keinen zweiten Rechenkern, gegen den verglichen würde. Die Testhilfe
  `setPreBalancing` (`test_util.h`) setzt eine Konfiguration auf die Werte ohne
  die Regeln und Standardwerte des Balancings; Tests, die eine einzelne Regel
  prüfen oder alte Kennzahlen halten, nennen so ausdrücklich ihren Ausgangswert
  und hängen nicht an den Standardwerten.
- **Build:** die Programme sind `host_cc_binary`-Ziele ([[arch_build_host#PC-Programme im selben Build]]);
  `bz build //...` baut sie mit der Firmware in einem Lauf.

## HTML-Seite und lokaler Server

`pflege_sim.html` rechnet nicht selbst. `pflege_sim.ps1` baut `pflege_sim.exe`
und `sim_schema.json`, ermittelt ihre Pfade, startet `sim_server.py` und öffnet
die Seite ([[howto_pflege_sim#Starten und rechnen]]).

```text
Browser  --GET /pflege_sim.html, /sim-config.yml, /sim_schema.json-->  sim_server.py
         --POST /run {config: YAML-Text, job, trace}-->                  |
         <--200 JSON bzw. Fehler-JSON--                                  |  pflege_sim.exe
         --GET /progress?job=-->  Fortschritt aus stderr                 |  --config - --json -
         --POST /cancel?job=-->   Prozess beenden                        v  --quiet --progress
```

`sim_server.py` (Python-Standardbibliothek, `ThreadingHTTPServer`) startet je
Rechnung einen Prozess `pflege_sim.exe`, schreibt die Konfiguration auf dessen
stdin, liest stdout (das JSON) und liest stderr in einem eigenen Thread (Fortschritt
und Meldungen). Die laufenden Rechnungen stehen in einer Tabelle nach Kennung; so
kann `/progress` sie abfragen und `/cancel` sie beenden. Endpunkte, Statuscodes
und Schutz: [[spec_sim#Lokaler Server]].

Die Skriptblöcke der Seite:

| Block | Aufgabe |
|---|---|
| `yaml-core` | Mini-YAML-Parser und -Serializer (DOM-frei, Node: `MiniYaml`); die Seite schreibt damit die Konfiguration |
| `sim-core` | Parameter-Schema der Seite: kommt nur aus dem `sim_schema.json` des Servers (`useSchema(json)`), die Seite trägt kein eigenes; dazu `defaults()`, `normalize()`, `configToYaml()`, `sectionOf()` (Tagesabschnitte für die Anzeige). Regeln, Läufe und Kennzahlen stehen nicht in der Seite. DOM-frei, Node: `PflegeSim` |
| `sim-client` | die Anbindung an die exe, DOM-frei (Node: `SimClient`): `request()` baut den Rumpf für `POST /run`, `results()` und `trace()` bilden die Antwort auf die Strukturen der Anzeige ab (`byLevel[stufe][profil]`, Wertereihen als `Float32Array`, Zustand als `Uint8Array`), `errorInfo()` formuliert die Meldungen zu Status und Fehler-JSON |
| (Anwendung) | Regler aus dem Schema, Laden und Speichern, Start-Laden von `sim-config.yml`, Simulation über `fetch`, Diagramme als SVG |

- **Start:** über `http://` holt die Seite `/sim_schema.json` und übernimmt es
  mit `useSchema()`; danach liest sie `sim-config.yml`. `useSchema()` prüft das
  Schema vollständig und übernimmt es erst dann (Format, Beschriftungen, Stufen
  und Profile, Parameter, Ordnungsketten, Zeitfenster); bei einem Fehler
  bleibt alles unverändert, und das Schema gilt als unbrauchbar.
- **Simulieren:** die Seite serialisiert die Konfiguration mit `configToYaml()`
  zu YAML-Text und schickt sie als `config`; die exe liest sie dadurch wie eine
  gespeicherte Datei (Uhrzeiten als `"HH:MM"`, [[decisions]]). Während der
  Rechnung fragt die Seite regelmäßig `/progress` ab und zeigt den Balken;
  **Abbrechen** ruft `/cancel` und bricht die Anfrage ab. Es gibt keinen Web
  Worker.
- **Hinweis-Balken `#srvhint`:** erscheint bei `file://`, wenn der Server nicht
  antwortet, `/run` oder `/sim_schema.json` nicht kennt (ein einfacher
  Datei-Server) und wenn das Schema unbrauchbar ist; er nennt den Grund. Ohne
  Schema gibt es keine Regler, und Öffnen, Speichern und Simulieren sind
  gesperrt (die Seite meldet dann kurz „ohne Parameter-Schema vom Server nicht
  möglich“); die Seite zeigt nur den Hinweis.
- **Speichern** einer Konfiguration bleibt in der Seite (`configToYaml()`); die
  exe liest YAML nur.
