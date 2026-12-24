---
type: meta
status: aktuell
hub: true
---

# Doku-Index

Einstieg in die Projekt-Doku von **ESP32_Tamagotchi**. Die Doku ist ein
Obsidian-Vault, nach **Dokument-Typen** in Ordner geteilt. Jeder Ordner hat
eine Hub-Note, die ihren Bestand per Base auflistet — Index-Tabellen werden
nicht von Hand gepflegt.

Die Spielregeln stehen in [[doc-guide]]. Wer daran arbeitet, liest sie zuerst.

## Die Ordner

| Hub | Frage | Zeitform | Datum im Text? |
|---|---|---|---|
| [[arch]] | WIE ist es gebaut? (Module, Datenflüsse, Mechanik) | Präsens | nein |
| [[spec]] | WAS gilt verbindlich? (Scope, Verträge, Formate) | Präsens | nein |
| [[decisions]] | WARUM so und nicht anders? (append-only Log) | Vergangenheit | ja, Kern des Formats |
| [[research]] | Was wurde gemessen/gelernt? (9.x-Befunde) | Vergangenheit | ja |
| [[plan]] | Was kommt? (offener Entwurf, Backlog, offene Fragen) | Futur | nein |
| [[howto]] | Wie führe ich X aus? | Imperativ | nein |
| [[konzept]] | Wie soll das Spiel sein? (Spielidee, Mechaniken, Erlebnis) | Präsens, Zielbild | nein |

**Historie steht in git**, nicht in der Doku. Es gibt bewusst keinen
Changelog — `git log` beantwortet „was hat sich wann geändert" vollständiger,
als eine handgepflegte Liste es je könnte.

## Schnellorientierung

- Neu im Projekt? → [[arch]] (System), dann [[spec]] (Scope); der Build:
  [[arch_build]], Bauen und Flashen: [[howto_build_flash]]
- Schaltplan, Pinbelegung, Stromversorgung? → [[arch_hardware]]
- Firmware am Gerät (Start, Hauptschleife, Timer, Tasten, Display, Spielablauf)? →
  [[arch_firmware]], [[arch_spielablauf]], [[arch_display]], Scheduler [[spec_sched]]; Visualisierung
  (LUXEL und `visu`) [[arch_visu]], [[spec_visu]]; Spielablauf am Gerät prüfen
  [[howto_build_flash_spielablauf]], Fachtests [[howto_build_flash]]
- Minispiele (Vertrag, Hindernislauf, ein neues Spiel hinzufügen)? → [[spec_minigame]],
  Runde am Gerät [[arch_minigame]], Spielregeln [[konzept_spiel_minispiele]]
- Firmware ohne Board am PC ausprobieren (Simulator mit Fenster und Skripten)? →
  [[howto_pcsim]], Aufbau und Grenzen [[arch_pcsim]]
- Tests laufen lassen, Usecase schreiben? → [[howto_test]], Stufen, Format und Katalog [[spec_test]]
- State Machine des Spiels (Screen- und Pet-Zustände, Bild-ID, Ring-Menü, Halten)? →
  [[spec_state_machine]]
- Uhrzeit (RTC, NTP, Zeiträume über Resets) und WLAN? → [[arch_worldtime]],
  Vertrag und Konsolenbefehle [[spec_worldtime]], WLAN-Modul [[arch_wlan]], RTC stellen
  [[howto_build_flash_geraet]], WLAN ein-/ausschalten [[howto_setup]]
- „Warum ist das so?" → [[decisions]], bei empirischen Fragen [[research]]
- „Woran wird gearbeitet?" → [[plan]]
- Spielidee, Mechaniken, Spielerlebnis? → [[konzept_spiel]]
- Zustands-/Tastendiagramm des Spiels zeichnen? → [[howto_tasten_diagramm]],
  Dateiformat [[spec_tasten_diagramm]]
- Pflege des Tieres durchrechnen (Pflege-Simulator)? → [[howto_pflege_sim]],
  Konfigurationsformat [[spec_pflege_sim]], Programm, Schema und Server
  [[spec_sim]], Aufbau [[arch_sim]], Befunde [[research_spiel]]
- Etwas fällt dir auf (Bug, Idee, Schönheitsfehler)? → [[todo]]
- „Was ist noch offen, was muss ich beantworten?" → [[open-questions]], interaktiv per `/quest` ([[howto_quest]])
- Wiederkehrender Ablauf? → [[howto]]
- „Wie pflege ich die Doku?" → [[doc-guide]]

## Subsysteme quer durch die Typen

Jede Note trägt ein `topic` im Frontmatter. Das verbindet die Typ-Ordner:
Wer alles zu einem Subsystem sucht, findet Architektur, Spec, Befunde und
Pläne über dieselbe Eigenschaft statt über sieben Ordner. Die Übersicht
liegt in [[topics]].

| Topic | Was dahinter steckt |
|---|---|
| `system` | Schichtenübergreifend (Verzeichnisbaum, Import-Regeln, Gesamtarchitektur) |
| `betrieb` | Betriebsabläufe (Start, Release, Wartung) |
| `build` | Bazel-Build, Toolchain, Repo-Layout (`libs/`, `src/`, `h/`, `tools/`), Image-Erzeugung und Flashen |
| `spiel` | Das Spiel selbst: Spielkonzept und Spiellogik des virtuellen Haustiers (Werte, Lebenszyklus, Aktionen) |
| `hardware` | Die Geräte-Hardware: Schaltplan, Pinbelegung, Stromversorgung, Board-Layouts |

Weitere Topics kommen dazu, sobald die Subsysteme von ESP32_Tamagotchi feststehen —
erst hier und in [[topics]] eintragen, dann vergeben.
