# helper/analysis – Werkzeugkasten von Dr. Analyst

Skripte und diese Datei werden eingecheckt, `helper/analysis/out/` ist per `.gitignore` ausgenommen (Ergebnisse jederzeit neu erzeugbar). Aufruf immer aus dem Projekt-Root, Node (nur Standardbibliothek, kein npm).

## Voraussetzung: pflege_sim.exe

Der Pflege-Simulator ist das C++-Programm `tools/sim` (der JS-Kern in `pflege_sim.html` wird nicht mehr geladen). Vor der ersten Analyse und nach jeder Änderung an `tools/sim` / `src/core`:

```
.\bz.ps1 build //tools/sim:pflege_sim
```

Pfad der exe: `--exe <pfad>` > Umgebungsvariable `PFLEGE_SIM_EXE` > Cache `helper/analysis/out/.exe-path` > automatisch über `bz cquery --output=files //tools/sim:pflege_sim` + `bz info execution_root` (erster Aufruf 5-60 s, danach aus dem Cache; Cache löschen, wenn sich der Bazel-Output-Pfad ändert). Aktueller Pfad (Stand S6): `_build\<hash>\execroot\_main\bazel-out\x64_windows-fastbuild\bin\tools\sim\pflege_sim.exe`.

Konfiguration: ohne `--config` gelten die Standardwerte der exe (= `tools/html-helper/sim-config.yml`, geprüft: identische normalisierte Konfiguration). Konfiguration/Seed/Läufe/Stufe/Profil werden an die exe durchgereicht (`--config`, `--runs`, `--seed`, `--level`, `--profile`, `--set pfad=wert`); die exe klemmt Werte (Läufe 10-500, Seed 1-9999) und meldet das als Hinweis.

## Skripte

| Skript | Zweck | Aufruf |
|---|---|---|
| `common.js` | Gemeinsames Modul: exe finden (`findExe`), exe aufrufen und JSON lesen (`runSim`, `simArgs`), Argumente, Statistik (`mean`, `quantile`, `fmt`), CSV/Markdown (`csvLine`, `mdTable`, `readCsv`, `mkdirp`) | `require('./common')` |
| `pflegetrace.js` | Rekonstruktion der Pflege-Ereignisse je Minute aus dem Beispiel-Lauf (`traces.first`) von pflege_sim.exe: Zeilen-Definitionen (`ROWS`, Quelle E exakt / N Näherung / X nicht ableitbar), `analyseLife(trace, config, acc)` | `require('./pflegetrace')` |
| `pflegefrequenz.js` | Pflege-Frequenz je Spieler-Profil x Lebensstufe. Teil A (exakt, alle Läufe, aus `--agg`): je Stufe Tage, Blicke, Bedarfe, Pflegeminuten, Wach-Kennzahlen; über alle Stufen Minuten und (abgeleitete) Anzahl je Aktion. Teil B (aus Beispiel-Läufen): Anzahl je Aktion/Anlass/Mangel pro Tag und Stufe, Abstände, Pflegeminuten, Schonzeit-Verteilung | `node helper/analysis/pflegefrequenz.js --profile aktiv,normal,faul --runs 100 --seed 1 --level normal` |
| `vergleich.js` | Vergleich zweier Ergebnisordner: `exact` (Zelle für Zelle raw_counts/denominators), `agg` (Referenz raw_counts gegen exe-Aggregat agg_stage/agg_total), `stat` (raw_counts gegen raw_counts, andere Stichprobe, Differenz in %) | `node helper/analysis/vergleich.js --mode agg --ref helper/analysis/out/2026-12-11-d6 --new helper/analysis/out/2026-12-11-s6-pflegefrequenz` |

### Optionen pflegefrequenz.js

`--profile` (Komma-Liste aus aktiv,normal,faul), `--runs` (Standard: Konfiguration, 100), `--seed` (Standard: Konfiguration, 1), `--level` (normal|schwer|ultra|0|1|2, Standard normal; „alle“ nicht unterstützt), `--config pfad.yml`, `--set pfad=wert` (mehrfach), `--source agg|trace|both` (Standard both), `--lives N` (Zahl der Trace-Leben je Profil, Standard = Läufe; Seeds `--seed` bis `--seed+N-1`, Summe höchstens 9999), `--exe pfad`, `--out ordner`, `--tag thema` (Ordnername-Suffix).

### Was die exe liefert und was nicht (Stand S6)

- **Aggregat (`--agg`, alle Läufe, exakt):** Lebensminuten je Stufe (`aliveStage`), Blicke je Stufe, Bedarfs-Ereignisse je Stufe (Summe) und je Art (über alle Stufen), Pflegeminuten je Stufe (Summe inkl. Draufschauen), Minuten je Aktion (über alle Stufen, `kidAct[8]`), Zufallskrankheiten gesamt, Todesstufe/-ursache, Wach-Kennzahlen je Stufe. Nicht enthalten: Anzahl je Aktion (nur ableitbar als Minuten / Zeitaufwand, nur gesamt), Anzahl je Aktion und Stufe, Füttern/Kuchen und Abgabe/Abholen getrennt, Mängel, Schlaf, Häufchen, Schonzeit-/Wochenend-Verteilung, Betriebsart-Minuten, Abstände, Läufe-Streuung.
- **Trace (nur `traces.first` = Lauf 0 des Seeds und `traces.death` = erster Todes-Lauf):** Minuten-Reihen satt/fit/spass/hyg/hp, state (Betriebsart, Lampe, krank, Buff, unruhig, allein), acts (Minute/Code, Codes 0-8 Aktionen, 9 Zufallskrankheit, 10 Geweckt), poops (Beginn/Ende je Häufchen). Daraus rekonstruiert `pflegetrace.js` fast alles; keine Trace-Daten für Läufe 1..N-1.
- Folge: Teil B von `pflegefrequenz.js` verwendet die Beispiel-Läufe von `--lives` Aufrufen mit Seeds `--seed`..`--seed+lives-1` (je Aufruf 10 Läufe, Trace von Lauf 0) – andere Leben als die N Läufe des Seeds. `--lives 1` ist Lauf 0 des Seeds exakt.

## Konventionen

- Ergebnisse unter `helper/analysis/out/<JJJJ-MM-TT>-<thema>/`; je Lauf: `tables.md` (Tabellen), `raw_counts.csv` / `intervals.csv` / `denominators.csv` (Teil B, Trenner `;`, Spalte `quelle` E/N/X), `agg_stage.csv` / `agg_total.csv` (Teil A), `params.json` (Parameter, exe-Hash, Summary-Hash, Laufzeiten).
- exe-Stand: SHA-256-Präfix der exe und Summary-Hash der exe stehen in `tables.md`/`params.json`.
- Laufzeit: Aggregat 100 Läufe x 3 Profile ca. 0,15 s; Trace-Stichprobe 100 Aufrufe ca. 5 s.
- Validierung der Trace-Rekonstruktion (S6): `out/2026-12-11-s6-validierung/` – je Fall `ref_js_<seed>-<stufe>` (frühere JS-Instrumentierung, Lauf 0) gegen `neu_<seed>-<stufe>` (exe-Trace); Zeilen mit Quelle E sind in allen 10 Fällen identisch, N-Zeilen weichen um wenige Ereignisse ab, X-Zeilen fehlen.
- Referenzen früherer JS-Läufe: `out/2026-12-11-d6/` (Stand der jetzigen Regeln, Summary der exe identisch) und `out/2026-12-11-pflegefrequenz/` (älterer Regelstand, stimmt mit der aktuellen exe nicht mehr überein).
