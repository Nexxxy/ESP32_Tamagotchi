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
- **Analyse:** `helper/analysis/pflegefrequenz.js` instrumentiert den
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
Läufe gegen das Gerät startet der Nutzer.

| ID | Task | Hängt ab von | Status | Beleg |
|---|---|---|---|---|
| S0 | MSYS2-GCC in `setup.ps1`, Umgebung und Bazel | — | offen | |
| S1 | C++-Gerüst: Zustand, Zufall, Rundung, Schema und Generator | S0 | offen | |
| S2 | Regeln portieren, gleiche Kennzahlen wie der JS-Kern | S1 | offen | |
| S3 | Kind-Modell, Läufe, Statistik, Trace, `pflege_sim.exe` | S2 | offen | |
| S4 | HTML über den lokalen Server anbinden | S3 | offen | |
| S5 | Tests nach C++, JS-Kern entfernen | S4 | offen | |
| S6 | Analyse-Skripte auf die Ausgabe von `pflege_sim.exe` umstellen | S3 | offen | |
| S7 | Konsolen-Protokoll und Test-Kind gegen das PC-Programm | S3, F2 | offen | |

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
  `//tools/sim:test`; der JS-Kern und die Node-Tests werden entfernt.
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
- **Bitgleichheit JS → C++:** Rundung, Reihenfolge von Rechnungen und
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
- **Balancing-Pause:** Während S2 bis S5 keine Regeländerungen im
  JS-Simulator, sonst muss doppelt portiert werden.

## Doku-Impact

- **arch:** [[arch_build_umgebung]] (MSYS2-GCC, `HOST_CC_*`, PATH),
  [[arch_build_firmware]] bzw. neue `arch_build_host` (Toolchain,
  Plattform-Übergang), `arch_firmware` (Spiellogik in `src/core/game`).
- **spec:** `spec_sim` (Aufruf und JSON von `pflege_sim.exe`,
  Schema-Format).
- **howto:** Simulator starten, MSYS2 einrichten; `CLAUDE.md`
  (Tech-Stack: zweite Toolchain, Test-Kommando unverändert).
- **decisions:** Simulator in C++, MSYS2-GCC, kein WebAssembly.

## Offene Entscheidungen

Keine; der Start mit S0 ist frei, sobald das Go kommt.
