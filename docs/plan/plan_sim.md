---
type: plan
topic: system
status: aktiv
---

# Plan: Spiellogik und Simulator in C++

Die Spielregeln gibt es nur noch einmal, in C++. Firmware, Pflege-Simulator
und Test-Kind nutzen denselben Code; die HTML-Seite des Simulators wird zur
reinen Anzeige. Dazu wird der MSYS2-GCC als zweite Toolchain sauber in die
Projekt-Umgebung eingebunden.

Die Regeln und Werte aus den Fragerunden G bis K und die Details der Tasks S8
bis S12 stehen in [[plan_sim_balancing]].

## Ziel

1. **Eine Quelle für die Regeln:** Spiellogik, Balancing-Struktur, Uhr und
   Scheduler liegen plattformneutral in `src/core` und laufen unverändert auf
   dem ESP32 und auf dem PC. Was im Simulator balanciert ist, läuft genau so
   auf dem Gerät.
2. **Simulator in C++:** Kind-Modell, viele Leben am Stück, Statistik und
   Trace als PC-Programm `pflege_sim.exe`, mindestens so schnell wie heute.
3. **HTML nur Anzeige:** Regler, Diagramme und Tabellen bleiben; gerechnet
   wird im PC-Programm.
4. **Test-Kind in C++:** dasselbe Kind-Modell spielt gegen das PC-Programm
   (SIL) und über die serielle Schnittstelle gegen das Gerät (HIL)
   ([[plan_system_debug#Testen: SIL vor HIL]]).
5. **PC-Compiler aus MSYS2,** von `setup.ps1` gefunden und eingebunden,
   auf jedem Rechner mit beliebigem MSYS2-Pfad.

## Ist-Zustand

- **Simulator:** [tools/html-helper/pflege_sim.html](../../tools/html-helper/pflege_sim.html),
  rund 3400 Zeilen; der Kern (`<script id="sim-core">`, rund 1300 Zeilen)
  enthält Parameter-Schema (Standard, Bereich, Schritt, Hilfetext),
  Regeln im Minutentakt, Kind-Profile und Auswertung. Tests:
  [pflege_sim.test.js](../../tools/html-helper/pflege_sim.test.js) (Node,
  mit eingefrorenen Kennzahlen und Hashes je Schwierigkeit). Werte:
  [sim-config.yml](../../tools/html-helper/sim-config.yml).
  `pflege_sim.ps1` startet einen lokalen Python-Server (`http.server`).
- **Analyse:** `helper/analysis/pflegefrequenz.py` instrumentiert den
  JS-Kern im Speicher.
- **Compiler:** Auf dem Entwicklerrechner liegt MSYS2 unter
  `G:\programmierung\msys2` mit GCC 16.2 (UCRT64); im PATH der
  Projekt-Sitzung ist er nicht. Weder MSVC noch clang ist installiert.
- **Bazel:** Die Host-C++-Erkennung ist abgeschaltet
  (`BAZEL_DO_NOT_DETECT_CPP_TOOLCHAIN=1` in `.bazelrc`); `//platforms:x86`
  ist nur als Plattform definiert, eine Toolchain fehlt. Die Xtensa-Toolchain
  ist eine eigene Repo-Regel (`tools/toolchain/esp_toolchain.bzl`), die ihren
  Pfad aus `ESP_TOOLCHAIN_DIR` liest, das `setup.ps1` in `.env.local.ps1`
  schreibt.

## Bereits entschieden

Begründungen im [[decisions|Entscheidungs-Log]].

- **Simulator in C++, HTML als Anzeige** (Nutzerwahl); das Test-Kind ist
  damit ebenfalls C++ (E1 entfällt).
- **PC-Compiler: MSYS2-GCC** (E2), eingebunden über `setup.ps1`, ohne festen
  Pfad.
- **Kein WebAssembly:** bräuchte clang oder Emscripten; der lokale Server
  reicht.
- **Portierung zuerst ohne Regeländerung:** Die C++-Fassung muss die
  eingefrorenen Kennzahlen der JS-Tests exakt treffen; erst danach wird der
  JS-Kern entfernt. Das Balancing ruht so lange.
- **Höchstens 3 Häufchen liegen** (F1, Nutzerwahl der Empfehlung): Ist ein
  viertes fällig, erscheint es nicht und die Häufchen-Uhr startet neu.
- **Hygiene sinkt laufend je liegendem Häufchen** (Nutzerwahl): keine
  Einmalkosten beim Erscheinen mehr, stattdessen zusätzlicher Abbau je
  liegendem Häufchen und Stunde (Startwert 10 Pkt./h, Regler); „Sauber
  machen“ gibt +0 Hygiene (Regler bleibt) — Wegmachen stoppt nur den Abfluss,
  sauber wird das Tier durchs Baden. Display und Regel zeigen dasselbe,
  Liegenlassen schadet laufend, die Firmware braucht nur 3 Plätze. Umsetzung
  in S8, Konzept in [[konzept_spiel_werte#Hygiene]].
- **Regeln und Werte aus den Fragerunden G bis K** (Spiel-Sperre, abgestufte
  Strafe, Medizin und ihre Ablehnung, Nacht-Schutz und Nacht-Aktionen, Licht,
  Betreuung, Müdigkeit und Langeweile, Schwierigkeit und Schultag-Ziel,
  Engel-Zähler, Aus-Zeit, getrennte Zufallsströme, Fachtests):
  [[plan_sim_balancing#Entschiedene Regeln und Werte (Runden G bis K)]].

## Offene Fragen

Derzeit keine; neue kommen nach [[open-questions]].

## Lösungsskizze

**MSYS2-GCC in der Projekt-Umgebung** (S0):

- **Finden** (`setup.ps1`, neuer Schritt, Hilfsskript `tools/ps/host-gcc.ps1`):
  in dieser Reihenfolge (1) Parameter `-Msys2Root` bzw. Umgebungsvariable
  `MSYS2_ROOT`, (2) die Deinstallations-Einträge der Registry (der
  MSYS2-Installer trägt `InstallLocation` ein), (3) `g++`/`gcc` im PATH, die
  in einem `ucrt64\bin` bzw. `mingw64\bin` liegen, (4) `<Laufwerk>:\msys64`
  auf allen Laufwerken. Bevorzugt UCRT64, sonst MINGW64.
- **Prüfen:** `g++ -dumpmachine` ist `x86_64-w64-mingw32`, die Version
  erfüllt die Mindestversion aus `tools/host-pins.yaml` (z. B. GCC 13), ein
  kleines Testprogramm baut und läuft. Fehlt der Compiler, bricht
  `setup.ps1` mit klarer Anleitung ab (MSYS2 installieren bzw.
  `pacman -S mingw-w64-ucrt-x86_64-gcc`, oder `-Msys2Root` angeben).
- **Festhalten:** `HOST_CC_DIR` (z. B. `<msys2>\ucrt64`) und `HOST_CC_BIN` in
  `.env.local.ps1`, wie die ESP-Pfade. Nichts im Repo kennt einen festen
  Pfad.
- **Umgebung:** `tools/ps/esp-env.ps1` prüft beim Aktivieren, dass
  `HOST_CC_BIN` existiert, und hängt es **hinten** an den PATH (so ist
  `g++` in der Sitzung aufrufbar, ohne Windows-Programme oder die
  Xtensa-Toolchain zu verdecken); `deactivate-esp` nimmt es wieder heraus.
- **Bazel:** eine Repo-Regel `host_toolchain` nach dem Muster von
  `esp_toolchain` liest `HOST_CC_DIR`, prüft die Version und legt eine
  `cc_toolchain` für `//platforms:x86` an. Die Compile- und Link-Aktionen
  bekommen `HOST_CC_BIN` über die Toolchain-Konfiguration in ihren PATH,
  denn `cc1plus` braucht die DLLs aus diesem Ordner; die Sitzung muss dafür
  nichts tun. Gelinkt wird statisch (`-static`), die Programme laufen ohne
  MSYS2 im PATH. Ändert sich `HOST_CC_DIR`, baut Bazel die Regel neu.
- **Ein Test-Kommando:** PC-Programme bekommen über einen Plattform-Übergang
  die Plattform `x86`, damit `.\bz.ps1 build //...` Firmware und
  PC-Programme in einem Lauf baut; das Test-Kommando bleibt unverändert.

**Code-Aufteilung:**

```text
src/core/game/     Spiellogik: Zustand, Minuten-Schritt, Aktionen (Firmware und PC)
src/core/balance   Balancing-Struktur; Standardwerte aus dem Schema erzeugt
src/core/rng       Zufallsgenerator, bitgleich zum heutigen JS-Generator
tools/sim/         nur PC: Kind-Modell, Läufe, Statistik, Trace, pflege_sim.exe, Tests
tools/sim/schema   Parameter-Schema (Standard, Bereich, Schritt, Hilfetext, Einheit)
tools/html-helper/ pflege_sim.html als Anzeige, pflege_sim.ps1 als Server
```

- **Parameter-Schema** als eigene Datei; ein Generator (Python-Standardbibliothek)
  erzeugt daraus den C++-Header der Balancing-Struktur und eine JSON-Liste
  für die Regler im HTML. `sim-config.yml` bleibt das Format für
  Wertesätze.
- **Gleiche Zahlen überall:** `double` wie im JS-Simulator, kompiliert mit
  `-ffp-contract=off` und ohne `-ffast-math`, auf PC und ESP32 gleich;
  Rundung wie JS `Math.round` (bei .5 aufwärts) als eigene Funktion; der
  Zufallsgenerator rechnet nur mit Ganzzahlen. Der ESP32 rechnet `double`
  in Software; bei einer Rechnung je Spielminute unkritisch.
- **Anbindung des HTML:** `pflege_sim.ps1` startet statt `http.server` ein
  kleines Python-Skript (Standardbibliothek), das die Seite ausliefert und
  `POST /run` an `pflege_sim.exe` weiterreicht (Konfiguration als JSON
  hinein, Ergebnis und Trace als JSON zurück).
- **Konsolen-Protokoll:** `pflege_sim.exe --console` spricht auf
  stdin/stdout dieselben Befehle wie die Debug-Konsole des Geräts (`state`,
  `act`, `time run`, `evt`); das Test-Kind bedient so PC-Programm und Gerät
  gleich ([[plan_system_debug#Test-Kind]]).

## Tasks

Umsetzung durch `implementer`, Abnahme immer mit `.\bz.ps1 build //...`;
Läufe gegen das Gerät startet der Nutzer. Details zu S8 bis S12:
[[plan_sim_balancing#Tasks im Detail]].

| ID | Task | Hängt ab von | Status | Beleg |
|---|---|---|---|---|
| S0 | MSYS2-GCC in `setup.ps1`, Umgebung und Bazel | — | erledigt | `.\bz.ps1 build //...` grün (Firmware und `//tools/sim:hello`), `hello.exe` läuft ohne MSYS2 im PATH; Firmware-Images unverändert (`verify-image` grün); Umsetzung: [[arch_build_host]], [[arch_build_umgebung#PC-Compiler finden]], Entscheidungen in [[decisions]] |
| S1 | C++-Gerüst: Zustand, Zufall, Rundung, Schema und Generator | S0 | erledigt | `.\bz.ps1 build //...` grün; `bz run //tools/sim:test` alle Fälle ok (Zufall, Rundung, `log`/`cos` gegen die Testvektoren des JS); der erzeugte Header trägt alle Parameter mit Standardwert; Umsetzung: [[arch_sim]], [[arch_build_host#Parameter-Schema erzeugen]], [[spec_sim#Parameter-Schema]] |
| S2 | Regeln portieren, gleiche Kennzahlen wie der JS-Kern | S1 | erledigt | `.\bz.ps1 build //...` grün (der Kern baut für den ESP32 und den PC); `bz run //tools/sim:test` ok, die eingefrorenen Hashes und Kennzahlen aller Stufen stimmen; zusätzlich Vergleich mit dem JS-Kern ohne Abweichung (Vergleichsskript `parity.js`, mit S5 entfernt); Umsetzung: [[arch_sim#Spiellogik im Kern]] |
| S3 | Kind-Modell, Läufe, Statistik, Trace, `pflege_sim.exe` | S2 | erledigt | `.\bz.ps1 build //...` grün; Vergleich mit dem JS-Kern ohne Abweichung (Kennzahlen, Aggregate und Beispiel-Läufe Minute für Minute; Vergleichsskript `parity.js`, mit S5 entfernt); 300 Leben in rund 140 ms gegen rund 1,4 s im JS; Umsetzung: [[arch_sim#Simulator-Programm]], [[spec_sim#Kommandozeile]] |
| S4 | HTML über den lokalen Server anbinden | S3 | erledigt | `.\bz.ps1 build //...` grün; Server gegen den JS-Kern: dieselben Hashes und Traces; Seite headless geprüft (Ergebnisse, Fortschritt, Abbrechen, Hinweis ohne Server); Umsetzung: [[arch_sim#HTML-Seite und lokaler Server]], [[spec_sim#Lokaler Server]], [[howto_pflege_sim#Starten und rechnen]] |
| S5 | Tests nach C++, JS-Kern entfernen | S4 | erledigt | `bz run //tools/sim:test` grün mit den eingefrorenen Hashes; Node-Tests der Seite grün (nur noch YAML, `normalize`, `useSchema`, `sectionOf`, `SimClient`); Seite headless geprüft; `parity.js` und der Regel-Code samt eingebautem Schema aus `pflege_sim.html` entfernt; Umsetzung: [[arch_sim#Simulator-Programm]], [[arch_sim#HTML-Seite und lokaler Server]], [[howto_pflege_sim#Tests ausführen]] |
| S6 | Analyse-Skripte auf die Ausgabe von `pflege_sim.exe` umstellen | S3 | erledigt | `helper/analysis/` ruft `pflege_sim.exe` auf und lädt keinen JS-Kern mehr; das Aggregat der exe reproduziert die frühere JS-Analyse exakt (Vergleich `vergleich.py --mode agg`); Umsetzung: `helper/analysis/helper.md` ([[howto_pflege_sim#Analyse-Skripte benutzen]]) |
| S7 | Konsolen-Protokoll und Test-Kind gegen das PC-Programm | S3, F2 | erledigt | `testkind` bitgleich zum direkten Lauf für alle drei Profile (Kennzahlen und Aggregate); 100 Normal-Leben über das Protokoll in unter 2 s; Replay-Datei ergibt Zeichen für Zeichen dieselben Antworten; der Konsolen-Kern baut für den ESP32 (`bz build //...`); Umsetzung: [[arch_sim_konsole]], [[spec_sim#Konsolen-Protokoll]], [[spec_sim#testkind]] |
| S8 | Häufchen-Grenze und Hygiene-Abbau je Häufchen | S5 | erledigt | Tests für Obergrenze, Schmutz je Häufchen, Sauber machen, Migration alter Dateien und Aggregat je Altersstufe grün; Hashes neu eingefroren; `kMaxPoops` fest auf Gerät und PC, Exit-Code 3 entfällt; Umsetzung: [[arch_sim#Spiellogik im Kern]], [[spec_pflege_sim#Häufchen und Hygiene]], [[spec_sim#JSON-Ausgabe]] |
| S9 | Regeln aus Runde G als Regler (Zonen-Strafe, Medizin, Nacht, Licht an, Betreuung; Nachträge ruhiges Spiel, Erholung bei mittlerer Zone, Betreuung „sinkt langsam“, Kontroll-Blick) | S8 | erledigt | Fachtest je Regel in [`test_regler.cpp`](../../tools/sim/test_regler.cpp), die eingefrorenen Hashes laufen mit den Werten vor dem Balancing (`setPreBalancing`); das Konsolen-Protokoll kennt `licht_an`, `kann`-Buchstaben `E`, `H`, `R`, `mangel_stark` und die Zustandsbits 21–25; Umsetzung: [[arch_sim#Spiellogik im Kern]], [[spec_pflege_sim#Mittlere Zone, Erholung und Heil-Buff]], [[spec_sim#Konsolen-Protokoll]] |
| S10 | Paket A als Standard, Licht aus bis Taghell | S9 | erledigt | Hashes der Standardwerte in `test.cpp` neu eingefroren; [`params.json`](../../tools/sim/schema/params.json) und [`sim-config.yml`](../../tools/html-helper/sim-config.yml) tragen die Werte von Paket A; Umsetzung: [[spec_pflege_sim#Licht]], [[spec_pflege_sim#Betreuung]], [[konzept_spiel_werte#Balancing-Werte]], Entscheidungen in [[decisions]] |
| S11 | Runde J im Kern (Betreuung kostet Spaß, Langeweile ruht bei Müdigkeit, Medizin-Ablehnung, Nacht-Wecken und Wieder-Einschlafen, Nickerchen-Schutz, Heil-Buff-Fix) | S10 | erledigt | Fachtests in [`test_regler.cpp`](../../tools/sim/test_regler.cpp) und [`test_console.cpp`](../../tools/sim/test_console.cpp), Hashes neu eingefroren; die Konsole kennt `medizin_grund` und das Zustandsbit 26; Umsetzung: [[spec_pflege_sim#Langeweile bei Müdigkeit und Medizin-Ablehnung]], [[spec_pflege_sim#Medizin und Wieder-Einschlafen in der Nacht]], [[spec_pflege_sim#Betreuung]], [[arch_sim#Spiellogik im Kern]], [[arch_sim_konsole#Kind-Modell als Vorlage (kid.h)]], [[spec_sim#Konsolen-Protokoll]], Konzept: [[konzept_spiel_werte#Was HP kostet]], [[konzept_spiel_tag#Aktionen in der Nacht]], Entscheidungen in [[decisions]] |
| S12 | Werte aus Runde K bestätigen, Hunger der Jugend für das Schultag-Ziel einmessen, als Standard eintragen | S11 | erledigt | Bestätigung mit neuen Leben je Stufe und mit dem Schultag-Szenario aus echten Morgenständen ([[research_spiel_balancing#^9-39]]); [`params.json`](../../tools/sim/schema/params.json) und [`sim-config.yml`](../../tools/html-helper/sim-config.yml) tragen die Werte, die Hashes sind neu eingefroren; Umsetzung: [[konzept_spiel#Anspruch und Schwierigkeit]], [[konzept_spiel_werte#Balancing-Werte]], [[konzept_spiel_leben#Stufen]], Entscheidung in [[decisions]] |
| S13 | Analyse-Skripte `helper/analysis/` von Node auf Python mit uv umstellen (uv über `setup.ps1` und gepinnt bereitstellen, Skripte nach und nach) | S12 | erledigt | 2026-12-12: uv und Python gepinnt und projektlokal über `setup.ps1` Schritt 11 (`tools/uv-pins.yaml`, `tools/uv/`), alle 29 Skripte als Python (nur Standardbibliothek) in einem uv-Projekt, Ergebnisse byte-gleich zur Node-Fassung geprüft; Node bleibt nur für die Seiten-Tests; Umsetzung: [[arch_build_umgebung#uv und Python für die Analyse-Skripte]], [[howto_pflege_sim#Analyse-Skripte benutzen]], [[howto_setup#uv und Analyse-Python aktualisieren]], Entscheidung in [[decisions]] |

S0 bis S5 laufen vor der Firmware-Spiellogik; [[plan_system]] F16 geht in S0
und S7 auf, F15 (Test-Kind gegen das Gerät) baut auf S7 auf.

### S0 MSYS2-GCC einbinden

- **Ziel:** wie in der Lösungsskizze: Suche, Prüfung, `.env.local.ps1`,
  Umgebung, Repo-Regel und `cc_toolchain`, Plattform-Übergang; ein
  Hallo-Welt-Programm `//tools/sim:hello` baut mit `bz build //...` und läuft
  mit `bz run`.
- **Dateien:** `setup.ps1`, `tools/ps/host-gcc.ps1`, `tools/ps/esp-env.ps1`,
  `start_env.ps1`, `tools/host-pins.yaml`, `tools/toolchain/`
  (Repo-Regel, Konfiguration), `MODULE.bazel`, `platforms/BUILD.bazel`,
  `.bazelrc`, `tools/sim/BUILD.bazel`.
- **Abnahme:** Build grün; `setup.ps1` findet MSYS2 auf dem Entwicklerrechner
  ohne Angabe; mit `-Msys2Root` auf einen anderen Pfad bzw. ohne MSYS2
  verhält es sich wie beschrieben; `hello.exe` läuft auch in einer Shell
  ohne MSYS2 im PATH.

### S1 C++-Gerüst

- **Ziel:** `src/core/game` (Zustand), `src/core/rng` (bitgleich zum
  JS-Generator, mit Testvektoren aus dem JS), Rundungs-Helfer, Schema-Datei
  und Generator (C++-Header, JSON für die Regler), Test-Programm
  `//tools/sim:test` (per `bz run`).
- **Abnahme:** Die Testvektoren von Zufall und Rundung stimmen mit dem JS
  überein; der erzeugte Header enthält alle Parameter mit Standardwert.

### S2 Regeln portieren

- **Ziel:** Minuten-Schritt mit allen Regeln (Abbau, Schlaf, Nickerchen,
  Häufchen-Uhr, Krankheit, HP, Stufen, Betreuung, Schwierigkeit), Aktionen;
  ohne Heap, ESP-tauglich.
- **Abnahme:** Mit Standardwerten und Seed 1 trifft die C++-Fassung die
  eingefrorenen Hashes und Kennzahlen der JS-Tests aller Schwierigkeiten
  exakt; der Kern baut auch für den ESP32.

### S3 `pflege_sim.exe`

- **Ziel:** Kind-Profile, Läufe je Profil, Kennzahlen wie im heutigen
  Simulator, Beispiel-Trace; Aufruf mit Konfiguration (YAML bzw. JSON) und
  Ausgabe als JSON.
- **Abnahme:** gleiche Ergebnisse wie der JS-Simulator; 300 Leben schneller
  als heute (rund 3 s).

### S4 HTML anbinden

- **Ziel:** Server-Skript mit `POST /run`, HTML ruft es statt des JS-Kerns
  auf; Regler kommen aus der Schema-JSON.
- **Abnahme:** Die Seite zeigt dieselben Ergebnisse wie vorher; ohne
  laufenden Server erscheint ein klarer Hinweis.

### S5 Tests und Abbau

- **Ziel:** die Fälle aus `pflege_sim.test.js` als C++-Tests in
  `//tools/sim:test`; der JS-Kern wird entfernt, die Node-Tests behalten nur
  das verbleibende JS (YAML, Schema, Anbindung).
- **Abnahme:** alle Fälle grün; kein Regel-Code mehr in JS.

### S6 Analyse umstellen

- **Ziel:** `helper/analysis` liest die Trace-Ausgabe von `pflege_sim.exe`
  statt den JS-Kern zu instrumentieren (Subagent `dr-analyst`).
- **Abnahme:** Die Pflegefrequenz-Auswertung liefert dieselben Zahlen wie
  vorher.

### S7 Konsole und Test-Kind (SIL)

- **Ziel:** `pflege_sim.exe --console` mit den Konsolen-Befehlen aus
  [[plan_system_debug#Debug-Konsole]], soweit sie die Spiellogik betreffen;
  Test-Kind als C++-Programm, das über dieses Protokoll spielt (Lockstep).
- **Abnahme:** 100 Normal-Leben über das Protokoll in unter einer Minute,
  Ergebnis gleich dem direkten Lauf.

## Tests und Risiken

- **Test:** `.\bz.ps1 build //...` baut Firmware und PC-Programme; die
  Fachtests laufen mit `bz run //tools/sim:test`.
- **Bitgleichheit PC und ESP32:** Rundung, Reihenfolge von Rechnungen und
  Zufallsziehungen müssen exakt stimmen, sonst weichen die Hashes ab. Die
  eingefrorenen Kennzahlen zeigen jede Abweichung; Fehlersuche über den
  Trace Minute für Minute.
- **DLLs von `cc1plus`:** Ohne `HOST_CC_BIN` im PATH der Bazel-Aktionen
  bricht der Compiler ohne Meldung ab; deshalb setzt die Toolchain den PATH
  selbst.
- **MSYS2-Version nicht gepinnt:** Ein `pacman -Syu` kann GCC wechseln;
  `setup.ps1` prüft nur die Mindestversion. Die Spiellogik hängt nicht an
  Compiler-Eigenheiten, solange die Gleitkomma-Schalter stimmen.
- **Rechner ohne MSYS2:** `bz build //...` scheitert dann an der
  PC-Toolchain; `setup.ps1` sagt vorher, was fehlt.

## Doku-Impact

Erledigt (S0 bis S13):

- **arch:** [[arch_build_umgebung]] (MSYS2-GCC, `HOST_CC_*`, PATH, uv und
  Python für die Analyse-Skripte),
  [[arch_build_host]] (Toolchain, Plattform-Übergang, Schema-Generator),
  [[arch_sim]] (Spiellogik in `src/core`, Simulator, Tests, Aggregat, Server,
  HTML-Seite), [[arch_sim_konsole]] (Konsolen-Kern, Kind-Vorlage, Test-Kind).
- **spec:** [[spec_sim]] (Aufruf und JSON von `pflege_sim.exe` mit Aggregat je
  Altersstufe, Schema-Format, Server, Konsolen-Protokoll, `testkind`),
  [[spec_pflege_sim]] (Quelle des Schemas, Häufchen und Hygiene, Zonen-Strafe
  und Heil-Buff, Medizin-Ablehnung, Langeweile bei Müdigkeit, ruhiges Spiel,
  Schonzeit, Nacht-Aktionen, Licht, Betreuung, Migration).
- **konzept:** [[konzept_spiel]], [[konzept_spiel_werte]], [[konzept_spiel_tag]],
  [[konzept_spiel_leben]], [[konzept_spiel_bedienung]],
  [[konzept_spiel_minispiele]] (Runden G bis K, Balancing).
- **howto:** [[howto_pflege_sim]] (Simulator starten, Analyse-Skripte,
  Test-Kind, Tests), [[howto_setup]] (MSYS2, uv); `CLAUDE.md` (Tech-Stack:
  zweite Toolchain, uv mit projektlokalem Python, Test-Kommando unverändert).
- **research:** [[research_spiel_balancing#^9-39]] (Balancing nach den Runden J
  und K).
- **decisions:** Simulator in C++, MSYS2-GCC, kein WebAssembly; Umsetzung S0,
  S1 bis S4, S5 bis S7 und S9/S10; Fragerunden G bis K; Balancing-Werte nach
  Runde K.
- **plan:** das Konsolen-Protokoll steht in [[plan_system_debug]], was für die
  Firmware noch fehlt, in [[plan_system]] F2 und F15.

Alle Tasks (S0 bis S13) sind erledigt. Engel-Zähler, Aus-Zeit-Boden und
getrennte Zufallsströme („Bereits entschieden“) stehen jetzt in [[plan_core]];
damit ist dieser Plan archivierbar (die Archivierung steht aus). Die
Firmware-Spiellogik beschreibt später eine eigene arch-Note.

## Offene Entscheidungen

Keine.
