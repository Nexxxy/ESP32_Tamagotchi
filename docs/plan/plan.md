---
type: plan
status: aktiv
hub: true
---

# Plan: Aktive Vorhaben

Was läuft gerade, was ist als Nächstes dran. NUR aktive Vorhaben — Erledigtes
wandert ins [[archiv]], Entscheidungen ins
[[decisions|Entscheidungs-Log]]. Der verbindliche
Produkt-Scope steht in [[spec]]; Typ-Definitionen und
Pflege-Regeln in [[doc-guide]].

Was auffällt, aber noch nicht durchdacht ist — Bugs, Ideen, Schönheitsfehler
—, landet im Sammelbecken [[todo]] und wandert von dort hierher, sobald es
konkret wird.

Format-Regeln für Plan-Files:

- **Aktive Vorhaben** stehen als Zeile in der Tabelle unten.
- **Große Vorhaben** (eigener Design-/Entscheidungsteil, mehrere Konzepte)
  bekommen ein eigenes `plan_<topic>.md` nach der Vorlage in `_templates/` —
  mit Task-IDs, je Task Ziel, betroffene Dateien und Abnahme-Kriterium.

## Bestand

![[plan.base]]

## Stand der aktiven Vorhaben

- [[plan_system]]: Firmware-Architektur (Grafik-Engine, Uhr und Spielzeit,
  Persistenz, Debug-Konsole und Log), geplant, wartet auf das Go. Als
  erster Ausschnitt daraus der Basis-Renderer [[plan_system_gfx]]
  (Scheduler, Zeichen-Schnittstelle mit Szenen und Platzhaltern, Display,
  PC-Vorschau), Code fertig, die Abnahme am Gerät (Nutzer) steht aus.
- **Code auf Englisch umstellen** (eigener Task): Bezeichner, Parameter,
  Funktionsnamen und Kommentare im ganzen Bestand (`src/`, `tools/`,
  Bazel-Regeln, PowerShell- und Python-Skripte) englisch. Ausgenommen: die
  Parameter-Pfade aus `tools/sim/schema/params.json` bzw. `sim-config.yml`
  (Konzept und Doku zitieren sie) und Texte, die Menschen lesen (Anzeige am
  Gerät, Log- und Hilfetexte). Abnahme: Build grün, `bz run //tools/sim:test`
  grün mit unveränderten Hashes ([[decisions]], P2).
- [[plan_sim]]: Spiellogik und Pflege-Simulator in C++ (eine Quelle für
  Gerät und Simulator), MSYS2-GCC als PC-Toolchain (alle Tasks S0 bis S13
  erledigt, auch die Umstellung der Analyse-Skripte auf Python mit uv; die
  Restpunkte stehen in [[plan_core]], der Plan ist archivierbar). Regeln und
  Balancing-Details: [[plan_sim_balancing]].
- [[plan_core]]: Spielkern auf dem Gerät (`GameSession`, Spielzeit und
  Wanduhr, Nachrechnen der Aus-Zeit, Spielstand) und alle Aufgaben der
  Anzeige und Bedienung aus dem Konzept; Teil 1 läuft auf dem PC und ist ohne
  Hardware umsetzbar, offene Fragen in Runde M.

Der Bazel-Build für den ESP32 ([[plan_build]]) ist abgeschlossen und liegt im
[[archiv]]; Folge-Themen und Auffälligkeiten sammelt [[todo]].

## Backlog / zurückgestellt

Ideen und bewusst offene Folge-Tasks, noch nicht eingeplant:

- **OTA zur Laufzeit im fertigen Gerät** ([[plan_system]], nach F14): WLAN
  per Tasten-Kombination in einem Menü einschalten oder über einen eigenen
  Kippschalter, der einfach abgefragt wird (braucht einen freien GPIO,
  Schaltplan). Bis dahin ist WLAN in der Entwicklungsphase an, solange das
  Display an ist ([[plan_system_entwurf#Start und OTA]]).
- **Animationen über einen Szenen-Neuaufbau weiterlaufen lassen**
  ([[plan_system_gfx]]): Heute startet jedes `endScene()` alle Animationen
  wieder bei Bild 1. Idee: eine gemeinsame Animationsuhr seit dem Start der
  Engine statt seit Szenenbeginn; Animationen, die beim Erscheinen bei Bild 1
  anfangen müssen, bekämen eine eigene Option am Element. Alternative:
  einzelne Elemente nachträglich ändern (`setBar(handle, wert)`). Wird
  relevant, sobald Werte öfter als etwa jede Sekunde neu gezeichnet werden.
