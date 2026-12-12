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
- **Höchstens 3 Häufchen liegen** (F1, Nutzerwahl der Empfehlung): Ist ein
  viertes fällig, erscheint es nicht und die Häufchen-Uhr startet neu.
- **Hygiene sinkt laufend je liegendem Häufchen** (Nutzerwahl): keine
  Einmalkosten beim Erscheinen mehr, stattdessen zusätzlicher Abbau je
  liegendem Häufchen und Stunde (Startwert 10 Pkt./h, Regler); „Sauber
  machen“ gibt +0 Hygiene (Regler bleibt) — Wegmachen stoppt nur den Abfluss,
  sauber wird das Tier durchs Baden. Display und Regel zeigen dasselbe,
  Liegenlassen schadet laufend, die Firmware braucht nur 3 Plätze. Umsetzung
  in S8, Konzept in [[konzept_spiel_werte#Hygiene]].
- **Richtung nach dem Review (Runde G, Nutzervorgabe):** Die Werte stammen aus
  der Balancing-Runde (Regler in S9, Standardwerte in S10).
  - **Spiel-Sperre:** `spielen_ab_hp` = 50 (Krank-Grenze, passt zu „krank,
    mag nicht spielen“); Langeweile-Falle unter HP 80 entfällt.
  - **Abgestufte Strafe:** Satt, Spaß und Hygiene kosten 0–20 viel HP, 20–50
    wenig, ab 50 nichts. So bleibt Zeit zum Reagieren, aber 0 ist schlimmer, als
    Medizin heilen kann.
  - **Medizin:** hält die HP höchstens an, solange Mängel bestehen. Erst Baden,
    Spielen und Sauber machen, dann hilft sie. Umsetzung (`medizin_modus` 1):
    - Ist Satt, Spaß oder Hygiene unter 20 (starker Mangel, Langeweile
      eingeschlossen), gleicht der Heil-Buff nichts aus.
    - Leichtere Mängel (Müdigkeit, Häufchen) gleicht er höchstens bis zum
      Stillstand aus.
    - Die leichte Strafe 20–50 sperrt die Heilung nicht.
    - Ohne Mangel heilt er voll.

    Das ist strenger als G2 (dort sperren nur Hunger und Schmutz); Medizin
    ersetzt die Pflege nicht.
  - **Kein Allein-Schutz mehr:** Der HP-Boden 30 nach 120 min ohne Blick
    entfällt ersatzlos; Nicht-Hinschauen darf nicht helfen.
  - **Nacht-Schutz:** Am Morgen liegt höchstens ein Häufchen, und dem Tier ist
    langweilig. In der Schonzeit ruhen Schmutz und Toleranz-Uhr (Häufchen
    dürfen entstehen, schaden aber nicht); außerhalb bleibt der Schmutz bei
    10 Pkt./h.
  - **Licht:** Das Kind schaltet es jederzeit ein, auch nachts. Licht länger
    als 3 min weckt das Tier (`schlaf.aufwachen_licht` = 3), damit auch ein
    Kontroll-Blick mit Medizin (3 min Licht) nicht weckt. Davor schläft das Tier sichtbar weiter, damit das Kind beruhigt
    ist. „Licht an“ wird eine Kern-Aktion und im Kind-Modell ein
    Morgenritual; Taghell bleibt 8:00. Ausschalten geht von 18:00 bis 8:00
    (Taghell), nicht nur bis 7:00. Ein nächtlicher Kontroll-Blick (Licht
    kurz an, schauen, wieder aus) weckt das Tier nicht und ändert keine Werte;
    das Kind-Modell bildet ihn nach. Die Lampen-Prüfung wird ein Übergang
    (vorher < 8:00, jetzt ≥ 8:00), nicht „Uhrzeit == 8:00“ (im Kern noch
    nicht umgesetzt; wird mit dem Nachrechnen der Aus-Zeit in der
    Firmware-Spiellogik nötig).
  - **Betreuung:** dauert mindestens 1 h, für Schule und Geburtstag ohne
    Missbrauch als Reset. Die Abgabe hebt keine Werte an und räumt nichts
    ab; in der Betreuung sinken die Werte langsam bis zu einem unteren
    Minimum (die Fitness darf mitsinken). Abgeben und sofort Abholen bringt
    so nichts. Die Minima für Satt und Fitness liegen über den Nickerchen-
    und Hunger-Grenzen (Satt 40, Fitness 50; als Regler im Balancing
    nachstellbar), das Tier kommt wach zurück. Spaß hat keine Untergrenze und
    sinkt in der Betreuung bis 0: Die Betreuung kostet spürbar, und nach dem
    Abholen ist erst Spielen dran. Die Abgabe geht immer (das Tier weigert
    sich nie, damit das Kind jederzeit zur Schule kann); „einmal am Tag“ gilt
    nur im Kind-Modell, nicht im Kern, und Aktionen bleiben in der Betreuung
    möglich. Die Abgabe fragt nach („Wirklich abgeben?“, Bedien-Aufgabe in
    [[plan_system]]). Nach höchstens 10 h ist das Tier von selbst zurück und
    zählt wieder normal; ein Ganztag von 7:30 bis 16:00 passt hinein (Regler
    für die Höchstdauer im Kern und im Sim).
  - **Müde und gelangweilt:** Solange das Tier müde ist (Fitness unter der
    Nickerchen-Grenze) oder ein Nickerchen macht, kostet Langeweile keine HP,
    in keiner Zone. So gibt es keine Sackgasse aus krank, müde und
    gelangweilt: Das Kind lässt das Tier schlafen, danach kann es wieder
    spielen. Hunger und Schmutz kosten weiter HP.
  - **Spaß in der Jugend:** Spieltrieb der Jugend 150 % statt 200 %
    (`alter.jugend.spieltrieb`). Die Todesrate bleibt gleich, die Jugend ist
    seltener gelangweilt und braucht etwas weniger Pflege. Die
    Fitness-Kosten des Spielens bleiben.
  - **Rückmeldung bei Medizin:** Bei starkem Mangel (Satt, Spaß oder
    Hygiene unter 20) lehnt das Tier die Pille ab und zeigt das fehlende
    Bedürfnis; die Pille wird nicht verbraucht. Der Kern sperrt die Medizin
    dann und nennt den Grund (welcher Wert fehlt). Die Balken bekommen Marken
    bei 20 und 50 (Display-Aufgabe in [[plan_system]]).
  - **Nickerchen am Abend:** Der Schutz der unruhigen Nacht (Böden,
    gebremster Abbau) gilt auch, wenn das Tier bei Licht an ein Nickerchen
    macht, nicht nur, solange es wach ist. Die unruhige Nacht beginnt
    weiter um 21:00: Zwischen 18 und 21 Uhr ist das Kind da, auf Normal
    stirbt in dieser Zeit ohne jede Aktion kein Tier, und auf Schwer und
    Ultra darf abendliches Vergessen Folgen haben.
  - **Aktionen im Nachtschlaf:** Jede Aktion weckt das Tier, auch Medizin;
    nur das Licht anmachen weckt es nicht (Kontroll-Blick, weckt erst nach
    mehr als 3 min Licht). Ein nachts gewecktes Tier schläft von selbst wieder
    ein: 15 min nach Licht aus, mit Licht an nach 1 h (beide Zeiten als
    Regler). Solange es wach ist, gilt der Schutz der unruhigen Nacht.
  - **Sauber machen:** bleibt „Häufchen weg, +0 Hygiene“. Ein liegendes
    Häufchen zeigt Gestank-Wölkchen und Fliegen, sobald der HP-Verlust nach
    60 min beginnt; beides verschwindet beim Wegmachen (Display-Aufgabe in
    [[plan_system]], keine Regeländerung).
  - **Schwierigkeit:** Erst die Regeln oben umsetzen (S9), dann stellt eine
    Balancing-Runde Schwer und Ultra über HP-Verlust-Faktor und Abbau-Faktor
    auf die Ziele 5/25/46 % Tod (Profil „normal“; „faul“ hat kein eigenes
    Ziel und darf immer sterben). Zusätzliches Ziel auf Normal: Vergisst das
    Kind einmal die Abgabe, überlebt das Tier den Schultag (7:30 bis 16:00
    ohne Betreuung, jede Lebensstufe), und zwar aus dem mittleren Morgenstand
    (Median) und aus einem schwächeren (25-%-Stand). Ein am Morgen krankes
    Tier gehört nicht dazu: Es braucht vor der Schule Medizin. Reicht es
    nicht, wird der Hunger der Jugend gesenkt (Wert aus der Messung) und
    Normal danach neu eingemessen. Der Sim prüft das mit einem eigenen
    Szenario (`helper/analysis/schultag.js`). Der Krankheits-Faktor wirkt nicht (Krankheit
    ist sofort mit Medizin heilbar) und steht auf allen Stufen auf 100 %; der
    Regler bleibt im Schema.
  - **Balancing-Paket:**
    - **Werte:**
      - Leichte Strafe von 20 bis 50 (`hp.mittel_unter` 50), ein Viertel der
        vollen (`mittel_faktor` 25).
      - Erholung trotz leichter Strafe (`mittel_erholung` 1).
      - Ruhiges Spiel unter HP 50 mit 50 % Spaß und 50 % Fitness-Kosten.
      - Nacht-Spaß 50 % der Tagesrate.
      - Betreuung „sinkt langsam“ mit 50 % Abbau, Minima 40/50 für Satt und
        Fitness, Spaß ohne Untergrenze (Spaß-Minimum 0, Wert nach J1 neu
        einmessen).
    - **Schwierigkeit mit den Regeln aus Runde J:** HP-Verlust-Faktor /
      Abbau-Faktor je Stufe: Normal 70 / 80 %, Schwer 85 / 115 %, Ultra
      85 / 160 % (gemessen 4,4 / 25,8 / 46,1 % Tod für „normal“, Pflege
      39 / 49 / 57 min am Tag). Der HP-Verlust ist nicht mehr auf allen
      Stufen gleich: Normal behält 70 %, damit ein Schultag ohne Abgabe zu
      überleben bleibt. Endgültige Werte nach K2/K3 mit neuen Seeds bestätigen.
    - **Vorher (Paket A ohne Runde J):** HP-Verlust-Faktor auf allen Stufen
      70 %, Abbau-Faktor 60 / 90 / 115 % (Ultra 115 statt 120 nach der
      Bestätigung, [[decisions]]).
    - **Ergebnis der Balancing-Runde zu Paket A:** bestätigt mit mehr Leben und anderen
      Seeds 5 / 27 / 44 % Tod für „normal“, Pflege 32 / 42 / 50 min am Tag.
    - **Folge:** Auf Normal sinken die Werte 40 % langsamer als die
      Konzeptwerte, z. B. Satt −1 je 8,3 statt 5 min.
    - **Festgeschrieben:** als Standard eingetragen, die Hashes neu
      eingefroren (S10).
  - **Fortschritt und Todesursache:** Ein Engel-Zähler (Sterne im
    Nachtfenster, wenige Bytes) überlebt das Leben des Tiers; das ist eine
    bewusste Ausnahme zu Säule 5 (Konzept zieht `doc-sync` nach). Jeder
    Stufenwechsel wird ein kleiner „Geburtstag“. Das Tot-Bild zeigt ein
    Ursachen-Symbol (Hunger, Schmutz, Langeweile, Krankheit); der Kern
    liefert dazu die Todesursache.
  - **Aus-Zeit:** Satt und Spaß sinken bei ausgeschaltetem Gerät höchstens
    bis 20; nach dem Einschalten gibt es 30 min Schonfrist ohne HP-Verlust.
  - **Getrennter Zufall:** Das Tier (in der `GameSession`) und das Sim-Kind
    haben je einen eigenen Zufallsstrom. Der „spekulative Lockstep“ mit
    `draw`, `stop=rng` und `set rng` entfällt, Protokoll und Test-Kind werden
    einfacher; die Hashes werden dabei einmal neu eingefroren (Aufgabe in
    `plan_core`, vor dem HIL-Test F15).
  - **Fachtests getrennt vom Build:** Sie laufen weiter nur mit
    `bz run //tools/sim:test`; das Test-Kommando `bz build //...` führt sie
    nicht aus (keine Stempel-Regel in Bazel).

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
| S0 | MSYS2-GCC in `setup.ps1`, Umgebung und Bazel | — | erledigt | `.\bz.ps1 build //...` grün (Firmware und `//tools/sim:hello`), `hello.exe` läuft ohne MSYS2 im PATH; Firmware-Images unverändert (`verify-image` grün); Umsetzung: [[arch_build_host]], [[arch_build_umgebung#PC-Compiler finden]], Entscheidungen in [[decisions]] |
| S1 | C++-Gerüst: Zustand, Zufall, Rundung, Schema und Generator | S0 | erledigt | `.\bz.ps1 build //...` grün; `bz run //tools/sim:test` alle Fälle ok (Zufall, Rundung, `log`/`cos` gegen die Testvektoren des JS); der erzeugte Header trägt alle Parameter mit Standardwert; Umsetzung: [[arch_sim]], [[arch_build_host#Parameter-Schema erzeugen]], [[spec_sim#Parameter-Schema]] |
| S2 | Regeln portieren, gleiche Kennzahlen wie der JS-Kern | S1 | erledigt | `.\bz.ps1 build //...` grün (der Kern baut für den ESP32 und den PC); `bz run //tools/sim:test` ok, die eingefrorenen Hashes und Kennzahlen aller Stufen stimmen; zusätzlich Vergleich mit dem JS-Kern ohne Abweichung (Vergleichsskript `parity.js`, mit S5 entfernt); Umsetzung: [[arch_sim#Spiellogik im Kern]] |
| S3 | Kind-Modell, Läufe, Statistik, Trace, `pflege_sim.exe` | S2 | erledigt | `.\bz.ps1 build //...` grün; Vergleich mit dem JS-Kern ohne Abweichung (Kennzahlen, Aggregate und Beispiel-Läufe Minute für Minute; Vergleichsskript `parity.js`, mit S5 entfernt); 300 Leben in rund 140 ms gegen rund 1,4 s im JS; Umsetzung: [[arch_sim#Simulator-Programm]], [[spec_sim#Kommandozeile]] |
| S4 | HTML über den lokalen Server anbinden | S3 | erledigt | `.\bz.ps1 build //...` grün; Server gegen den JS-Kern: dieselben Hashes und Traces; Seite headless geprüft (Ergebnisse, Fortschritt, Abbrechen, Hinweis ohne Server); Umsetzung: [[arch_sim#HTML-Seite und lokaler Server]], [[spec_sim#Lokaler Server]], [[howto_pflege_sim#Starten und rechnen]] |
| S5 | Tests nach C++, JS-Kern entfernen | S4 | erledigt | `bz run //tools/sim:test` grün mit den eingefrorenen Hashes; Node-Tests der Seite grün (nur noch YAML, `normalize`, `useSchema`, `sectionOf`, `SimClient`); Seite headless geprüft; `parity.js` und der Regel-Code samt eingebautem Schema aus `pflege_sim.html` entfernt; Umsetzung: [[arch_sim#Simulator-Programm]], [[arch_sim#HTML-Seite und lokaler Server]], [[howto_pflege_sim#Tests ausführen]] |
| S6 | Analyse-Skripte auf die Ausgabe von `pflege_sim.exe` umstellen | S3 | erledigt | `helper/analysis/` ruft `pflege_sim.exe` auf und lädt keinen JS-Kern mehr; das Aggregat der exe reproduziert die frühere JS-Analyse exakt (Vergleich `vergleich.js --mode agg`); Umsetzung: `helper/analysis/helper.md` ([[howto_pflege_sim#Analyse-Skripte benutzen]]) |
| S7 | Konsolen-Protokoll und Test-Kind gegen das PC-Programm | S3, F2 | erledigt | `testkind` bitgleich zum direkten Lauf für alle drei Profile (Kennzahlen und Aggregate); 100 Normal-Leben über das Protokoll in unter 2 s; Replay-Datei ergibt Zeichen für Zeichen dieselben Antworten; der Konsolen-Kern baut für den ESP32 (`bz build //...`); Umsetzung: [[arch_sim_konsole]], [[spec_sim#Konsolen-Protokoll]], [[spec_sim#testkind]] |
| S8 | Häufchen-Grenze und Hygiene-Abbau je Häufchen | S5 | erledigt | Tests für Obergrenze, Schmutz je Häufchen, Sauber machen, Migration alter Dateien und Aggregat je Altersstufe grün; Hashes neu eingefroren; `kMaxPoops` fest auf Gerät und PC, Exit-Code 3 entfällt; Umsetzung: [[arch_sim#Spiellogik im Kern]], [[spec_pflege_sim#Häufchen und Hygiene]], [[spec_sim#JSON-Ausgabe]] |
| S9 | Regeln aus Runde G als Regler (Zonen-Strafe, Medizin, Nacht, Licht an, Betreuung; Nachträge ruhiges Spiel, Erholung bei mittlerer Zone, Betreuung „sinkt langsam“, Kontroll-Blick) | S8 | erledigt | Fachtest je Regel in [`test_regler.cpp`](../../tools/sim/test_regler.cpp), die eingefrorenen Hashes laufen mit den Werten vor dem Balancing (`setPreBalancing`); das Konsolen-Protokoll kennt `licht_an`, `kann`-Buchstaben `E`, `H`, `R`, `mangel_stark` und die Zustandsbits 21–25; Umsetzung: [[arch_sim#Spiellogik im Kern]], [[spec_pflege_sim#Mittlere Zone, Erholung und Heil-Buff]], [[spec_sim#Konsolen-Protokoll]] |
| S10 | Paket A als Standard, Licht aus bis Taghell | S9 | erledigt | Hashes der Standardwerte in `test.cpp` neu eingefroren; [`params.json`](../../tools/sim/schema/params.json) und [`sim-config.yml`](../../tools/html-helper/sim-config.yml) tragen die Werte von Paket A; Umsetzung: [[spec_pflege_sim#Licht]], [[spec_pflege_sim#Betreuung]], [[konzept_spiel_werte#Balancing-Werte]], Entscheidungen in [[decisions]] |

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

### S8 Häufchen-Grenze und Hygiene-Abbau

- **Ziel:** beide Regeln aus „Bereits entschieden“ in `src/core/game`:
  Obergrenze als Schema-Parameter (Standard 3), die Listengröße
  (`game::kMaxPoops`, ersetzt `TAMA_MAX_POOPS`) auf Gerät und PC fest und
  gleich, Exit-Code 3 (Überlauf) entfällt;
  `haeufchen_kosten` wird durch den Abbau je Häufchen und Stunde ersetzt,
  `sauber` Standard 0; `sim-config.yml` und Schema nachziehen.
- **Abnahme:** Test mit vernachlässigtem Tier: nie mehr als 3 liegen, die
  Hygiene sinkt mit jedem liegenden Häufchen schneller; Sauber machen ändert
  die Hygiene nicht; neue Hashes eingefroren.

### S9 Regeln aus Runde G als Regler

- **Ziel:** Die Richtung aus „Bereits entschieden“ wird als Schema-Parameter in
  `src/core/game` und im Kind-Modell umgesetzt; `dr-analyst` rechnet die
  Varianten:
  - Zonen-Strafe für Satt, Spaß und Hygiene, Erholung bei mittlerer Zone
  - Medizin-Modus
  - Nacht-Häufchen-Grenze
  - Toleranz-Uhr und Schmutz in der Schonzeit
  - Spaß-Abbau in der Schonzeit
  - Aktion „Licht an“ im Kern, Morgen-Licht und Kontroll-Blick im Kind-Modell
  - Mindestdauer der Betreuung, Modus „sinkt langsam“
  - ruhiges Spiel unter der HP-Grenze
- **Abnahme:** Mit den Werten vor dem Balancing sind die Hashes unverändert.
  Jede neue Regel hat einen Fachtest. Das Konsolen-Protokoll kennt „Licht an“.

### S10 Paket A als Standard

Die Werte von Paket A („Balancing-Paket“ oben) werden Standard in Schema und
`sim-config.yml`, „Licht aus“ gilt bis Taghell; alte Kennzahlen halten Tests
mit `setPreBalancing`. Abnahme: Hashes der Standardwerte neu eingefroren.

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

Erledigt (S0 bis S10):

- **arch:** [[arch_build_umgebung]] (MSYS2-GCC, `HOST_CC_*`, PATH),
  [[arch_build_host]] (Toolchain, Plattform-Übergang, Schema-Generator),
  [[arch_sim]] (Spiellogik in `src/core`, Simulator, Tests, Aggregat, Server,
  HTML-Seite), [[arch_sim_konsole]] (Konsolen-Kern, Kind-Vorlage, Test-Kind).
- **spec:** [[spec_sim]] (Aufruf und JSON von `pflege_sim.exe` mit Aggregat je
  Altersstufe, Schema-Format, Server, Konsolen-Protokoll, `testkind`),
  [[spec_pflege_sim]] (Quelle des Schemas, Häufchen und Hygiene, Zonen-Strafe
  und Heil-Buff, ruhiges Spiel, Schonzeit, Licht, Betreuung, Migration).
- **konzept:** [[konzept_spiel]], [[konzept_spiel_werte]], [[konzept_spiel_tag]],
  [[konzept_spiel_bedienung]], [[konzept_spiel_minispiele]] (Runde G, Balancing).
- **howto:** [[howto_pflege_sim]] (Simulator starten, Analyse-Skripte,
  Test-Kind, Tests), [[howto_setup]] (MSYS2); `CLAUDE.md` (Tech-Stack: zweite
  Toolchain, Test-Kommando unverändert).
- **decisions:** Simulator in C++, MSYS2-GCC, kein WebAssembly; Umsetzung S0,
  S1 bis S4, S5 bis S7 und S9/S10; Fragerunden G, H und I.
- **plan:** das Konsolen-Protokoll steht in [[plan_system_debug]], was für die
  Firmware noch fehlt, in [[plan_system]] F2 und F15.

Archivierbar, sobald Engel-Zähler, Aus-Zeit-Boden und getrennte Zufallsströme
(„Bereits entschieden“) in den Plänen der Firmware-Spiellogik stehen; die
Firmware-Spiellogik beschreibt später eine eigene arch-Note.

## Offene Entscheidungen

Keine.
