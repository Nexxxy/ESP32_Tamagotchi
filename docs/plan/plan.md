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
  Persistenz, Debug-Konsole und Log), geplant, wartet auf das Go.
- [[plan_sim]]: Spiellogik und Pflege-Simulator in C++ (eine Quelle für
  Gerät und Simulator), MSYS2-GCC als PC-Toolchain (S0 bis S12 erledigt, offen
  nur S13, die Umstellung der Analyse-Skripte auf Python mit uv); kommt vor der
  Firmware-Spiellogik. Regeln und Balancing-Details: [[plan_sim_balancing]].

Der Bazel-Build für den ESP32 ([[plan_build]]) ist abgeschlossen und liegt im
[[archiv]]; Folge-Themen und Auffälligkeiten sammelt [[todo]].

## Backlog / zurückgestellt

Ideen und bewusst offene Folge-Tasks, noch nicht eingeplant:

- **OTA zur Laufzeit im fertigen Gerät** ([[plan_system]], nach F14): WLAN
  per Tasten-Kombination in einem Menü einschalten oder über einen eigenen
  Kippschalter, der einfach abgefragt wird (braucht einen freien GPIO,
  Schaltplan). Bis dahin ist WLAN in der Entwicklungsphase an, solange das
  Display an ist ([[plan_system_entwurf#Start und OTA]]).
