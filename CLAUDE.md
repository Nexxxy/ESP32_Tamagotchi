# ESP32_Tamagotchi — Arbeitsweise

## Modell- und Agenten-Aufteilung (verbindliche Baseline)

Die Arbeit in diesem Projekt ist nach Rollen auf Modelle verteilt:

| Rolle | Modell | Wer/Wo |
|---|---|---|
| Planung, Analyse, Task-Generierung | Fable | Hauptsession (kein Subagent) |
| Implementierung, Testing, Shell-Skripte | Sonnet | Subagent `implementer` |
| Dokumentation (README, docs/) nachziehen | Sonnet | Subagent `doc-sync` |
| Git-Operationen (Commit, Branch, Merge, Push) | Sonnet | Subagent `git-cmdr` |
| Release-Management (Version-Bump, Tagging, Release-Skripte) | Sonnet | Subagent `release-agent` |
| Datenanalysen (ungefiltert, ohne eigene Schlüsse) | Sonnet | Subagent `dr-analyst` |

Regeln für die Hauptsession:

- **Planung/Analyse selbst machen, nicht delegieren.** Die Hauptsession erkundet den Code, analysiert Probleme und zerlegt Aufgaben in konkrete, in sich abgeschlossene Tasks.
- **Implementierung an `implementer` delegieren**, sobald ein Task konkret genug ist (betroffene Dateien + gewünschtes Verhalten benannt). Dem Agenten den vollständigen Task-Kontext mitgeben — er startet ohne Vorwissen aus der Konversation.
- **Git-Operationen an `git-cmdr` delegieren** (Status, Commits, Branches, Merges, Pushes).
- **Release-Vorgänge an `release-agent` delegieren** — Version bumpen, taggen, veröffentlichen. Niemals manuell `git tag` setzen oder die Version in der Versionsdatei von Hand ändern; sobald es ein Release-Skript gibt, kennt `release-agent` es und nutzt ausschließlich dieses.
- **Nach jedem Fix/Feature `doc-sync` aufrufen**, damit die Doku im selben Zug aktuell bleibt. Die Doku ist ein **Obsidian-Vault** unter `docs/`, nach Dokument-Typen in Ordner geteilt (`arch/`, `spec/`, `decisions/`, `research/`, `plan/`, `howto/`, `konzept/`, `archive/`; das Spielkonzept liegt in `konzept/`, Einstieg `konzept/konzept_spiel.md`); Links sind Wikilinks (`[[arch]]`), jede Note trägt Frontmatter (`type`/`topic`/`status`). Die verbindlichen Regeln stehen in **`docs/doc-guide.md`** (u. a.: arch/spec datumsfrei und ohne Altstand, keine Testzahlen, Entscheidungen ins Log `decisions/decisions.md`, Notes unter ~400 Zeilen). Einstieg: `docs/index.md`.
- **Kein Changelog.** Die Änderungshistorie liefert das Git-Log — keine „Was hat sich geändert"-Notizen in der Doku.
- **Offene Fragen an den Nutzer** stehen immer gesammelt in `docs/plan/open-questions.md` — nummeriert je Fragerunde mit Buchstabe (`A1`, `A2` …, nächste Runde `B1` …, nach `Z` weiter mit `AA`, `AB` …; Nummern werden nie neu vergeben), je Frage Optionen + Empfehlung + nötige Zusatzinfos. Fragen im Chat tragen dieselbe Nummer. Beantwortete Fragen werden dort gelöscht; die Antwort geht ins Entscheidungs-Log bzw. in den betroffenen Plan. Interaktiv durchgehen (Auswahldialog je Frage, Rückschreiben inklusive): Skill `/quest [Runde|Nummern|Bereich]` (z. B. `/quest A`, `/quest A18-23`).
- Ausnahme: Trivialänderungen (Tippfehler, Einzeiler) darf die Hauptsession direkt machen; die Doku-Pflicht gilt trotzdem.

## Projekt-Konventionen

- Tech-Stack: Firmware für ESP32 NodeMCU-32S (Chip ESP32-D0WD-V3, 4 MB Flash) in C/C++ mit dem **Arduino-Core 2.0.17** (ESP-IDF 4.4.7); Build mit **Bazel 9.3.2** (portabel in `tools/bazel`, nur über den Wrapper `bz`); Compiler Xtensa-gcc 8.4.0, esptool und Python aus **PlatformIO** (`~/.platformio`, gepinnt in `tools/pio-pins.yaml`, nur Werkzeuge, kein PlatformIO-Build). zweite C++-Toolchain für PC-Programme (Simulator, Tests): **MSYS2-GCC** (UCRT64, mind. GCC 13 laut `tools/host-pins.yaml`, Version nicht gepinnt; `setup.ps1` findet ihn, der Pfad steht je Rechner in `.env.local.ps1` als `HOST_CC_DIR`/`HOST_CC_BIN`, ohne MSYS2 gibt es keinen Build). Analyse-Skripte unter `helper/analysis/`: **Python (nur Standardbibliothek) mit uv**, uv und das Python liegen gepinnt und projektlokal unter `tools/uv/` (Pins in `tools/uv-pins.yaml`, kein System-Python, kein Node), Aufruf `uv run --project helper/analysis helper/analysis/<skript>.py …` aus der aktivierten Umgebung. Skripte: PowerShell 7 (laufen auch unter Windows PowerShell 5.1). Quellen und Layout: `src/` (eigener Code), `h/` (eigene Header), `libs/` (Libs, je Unterordner mit `BUILD.bazel`), `tools/` (Werkzeuge), `_build/` (Bazel-Output).
- Einrichtung: einmal `.\setup.ps1` (Bazel, Pins, MSYS2-GCC, COM-Port, SDK-Kopie, `vendor/`, uv samt Python für die Analyse; MSYS2 an anderem Ort: `-Msys2Root <Ordner>`); danach das VS-Code-Terminalprofil "ESP32 env" bzw. `. .\start_env.ps1`. Bazel **nur über `.\bz.ps1`** (`bz`), nie `bazel.exe` direkt; unter PowerShell ein nacktes `--` als `'--'` quoten (z. B. `bz run //src:flash '--' --dry-run`).
- Test-Kommando: `.\bz.ps1 build //...` — exakt so, ohne Varianten; alle Ziele müssen bauen (Firmware und PC-Programme). (Es gibt keine `bazel test`-Ziele; `bazel test` braucht Bash und ist nicht eingerichtet. Optional und nicht Teil des Test-Kommandos: `.\bz.ps1 build //src:image` gefolgt von `.\tools\ps\verify-image.ps1` prüft die Images gegen die PlatformIO-Referenz; `.\bz.ps1 run //tools/sim:test` führt die Fachtests des Simulators aus.)
- Lint-Kommando: keines festgelegt (bewusste Entscheidung; weder buildifier noch PSScriptAnalyzer). Für die Doku gilt `python docs/_hooks/check_links.py`.
- Projekt-Umgebung nutzen, nichts global installieren. `pio upgrade`, `pio pkg update`, `pio system prune` nie ausführen; `~/.platformio` wird nur von `setup.ps1` mit gepinnten Versionen ergänzt. Pins (`tools/pio-pins.yaml`, `tools/bazel-pins.yaml`, `tools/host-pins.yaml`, `tools/uv-pins.yaml`, `.bazelversion`) nicht ohne ausdrücklichen Auftrag ändern.
- Quellen liegen vollständig im Repo (eingecheckt). Der vendorte Arduino-Core (`libs/arduino_esp32`) wird nie von Hand geändert, nur mit `tools/ps/vendor-arduino.ps1 -Update`. Nicht eingecheckt (git-ignoriert) sind SDK-Blobs (`libs/pIO-IDF`), `vendor/`, `_build/`, `tools/bazel/`, `tools/uv/`, `helper/analysis/.venv/` und `.env.local.ps1`; `setup.ps1` stellt sie wieder her.
- Gerätezugriff und lange externe Läufe startet der Nutzer selbst — nur vorbereiten: Flashen (`bz run //src:flash`), serieller Monitor (`bz run //src:monitor`) und jeder Zugriff auf COM-Ports. Agenten prüfen nur im Dry-Run (`'--' --dry-run`). Ausnahme nur, wenn der Nutzer im Einzelfall ausdrücklich freigibt.
- Repo-Pfad kurz halten: Der Xtensa-gcc kennt keine langen Pfade (Grenze 259 Zeichen), das Repo darf nicht tiefer verschachtelt werden als heute (`D:\projekte\arduino\ESP32_Tamagotchi`).
- Doku-Sprache: Deutsch.
- Doku-Werkzeuge (`docs/_hooks/*.py`) brauchen nur Python mit Standardbibliothek; der Link-Checker läuft als SubagentStop-Hook nach jedem `doc-sync`-Lauf.
