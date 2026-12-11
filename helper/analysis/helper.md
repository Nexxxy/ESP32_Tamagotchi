# helper/analysis – Werkzeugkasten von Dr. Analyst

Lokal, gehört nicht ins Repo (Hinweis: `helper/` ist noch nicht in `.gitignore` eingetragen). Aufruf immer aus dem Projekt-Root, Node (nur Standardbibliothek, kein npm).

## Skripte

| Skript | Zweck | Aufruf |
|---|---|---|
| `common.js` | Gemeinsames Modul: Pflege-Simulator in vm laden (`loadSim`, optional mit In-Memory-Beobachtungs-Haken `A.h.*`; die Datei `tools/html-helper/pflege_sim.html` bleibt unverändert), Konfiguration laden, Argumente, Statistik, CSV/Markdown | `require('./common')` |
| `pflegefrequenz.js` | Pflege-Frequenz je Spieler-Profil x Lebensstufe: Anzahl je Aktion/Anlass/Mangel pro Tag, Abstände (Ø/Median/Min/Max), Pflegeminuten, Schonzeit-Verteilung; Selbstprüfung gegen den Original-Kern und den Simulator-Trace | `node helper/analysis/pflegefrequenz.js --profile aktiv,normal,faul --runs 100 --seed 1 --level normal` |

### Optionen pflegefrequenz.js

`--profile` (Komma-Liste aus aktiv,normal,faul), `--runs` (Standard: simulation.laeufe der Konfiguration = 100), `--seed` (Standard: simulation.seed = 1), `--level` (normal|schwer|ultra|0|1|2, Standard normal), `--config pfad.yml` (Standard: `S.defaults()` des Simulators; wird mit `sim-config.yml` verglichen), `--out ordner`, `--tag thema` (Ordnername-Suffix).

## Konventionen

- Ergebnisse unter `helper/analysis/out/<JJJJ-MM-TT>-<thema>/`; je Lauf: `tables.md` (Tabellen), `raw_counts.csv` / `intervals.csv` / `denominators.csv` (Rohzahlen, Trenner `;`), `params.json` (Parameter, Hash, Selbstprüfung).
- Instrumentierung: jeder Haken wird per Textersetzung genau einmal in den im Speicher gehaltenen sim-core eingesetzt; passt ein Muster nicht mehr (Simulator umgebaut), bricht `loadSim` mit Fehler ab. Neue Haken in `common.js` (`instrumentSimCore`) ergänzen.
- Ein Lauf eines Profils mit 100 Läufen dauert ca. 1-2 s; keine Zwischenspeicherung nötig.
- Simulator-Datei-Stand wird als SHA-256-Präfix in `tables.md`/`params.json` festgehalten (die Datei ist im Arbeitsbaum uncommitted verändert).
