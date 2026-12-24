---
type: arch
status: aktuell
hub: true
---

# Architektur: ESP32_Tamagotchi

Die tatsächlich umgesetzte Software: Schichten, Module, Datenflüsse —
Ist-Stand, datumsfrei. Das Warum steht im
[[decisions|Entscheidungs-Log]], verbindliche Verträge/Formate in [[spec]],
empirische Befunde in [[research]], Historie im Git-Log. Pflege-Regeln:
[[doc-guide]].

## Subsysteme

Einstieg über den jeweiligen Subsystem-Hub; jeder verlinkt seine Teil-Notes.

| Hub | Zuständig für |
|---|---|
| [[arch_build]] | Bazel-Build der ESP32-Firmware: Einrichtung und Umgebung, Toolchain, Libs, Images, Flash und Monitor |
| [[arch_firmware]] | Firmware am Gerät: Start, Hauptschleife, Scheduler, Timer, Tasten, Konsole ([[arch_firmware_konsole]]) und Log ([[arch_firmware_log]]); dazu [[arch_spielablauf]] (Spielablauf am Gerät: Screens, Spielzeit, Anzeige, Ruhezustand mit Light Sleep), [[arch_minigame]] (Minispiele: Runde, exklusiver Betrieb, Verbuchung), [[arch_display]] (Display-HAL), [[arch_visu]] (Visualisierung: LUXEL und `visu`), [[arch_worldtime]] (Uhrzeit: RTC, NTP, Zeiträume) und [[arch_wlan]] (WLAN für NTP) |
| [[arch_pcsim]] | PC-Simulator der Firmware (`tamasim`): Plattform-Naht `src/platform`, PC-HAL, Fenster, Skripte; was er nicht nachbildet |

## Bestand

![[arch.base]]

## 1. Systemüberblick

Das Repo ist ein Bazel-Monorepo für die Firmware eines ESP32 NodeMCU-32S;
Aufbau, Werkzeugherkunft und Datenfluss vom Quelltext bis zum Flash beschreibt
[[arch_build]].
