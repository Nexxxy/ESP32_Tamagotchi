---
type: plan
status: aktiv
hub: true
---

# TODO — Sammelbecken

Der Zettel für alles, was auffällt, aber gerade nicht dran ist: Bugs,
Feature-Ideen, Schönheitsfehler, „das müsste man mal nachsehen".

**Hier wird nur gesammelt, nicht geplant.** Was konkret wird, startet mit
`/feature-start` (Entwurf, s. [[doc-guide#Entwürfe und Planungsmodus]]) und
wird hier gestrichen. Erledigtes wird gelöscht, nicht abgehakt — die
Historie steht in git.

Das ist der Backlog des Projekts: vom losen Rohmaterial (Bug, Idee) bis zum
durchgeplanten, noch offenen Vorhaben.

## So trägst du ein

Eine Zeile pro Sache, mit Präfix. Mehr Formalia gibt es nicht — unklare
Notizen sind besser als keine.

- `[Bug]` — funktioniert nicht wie erwartet
- `[Idee]` — Feature oder Erweiterung
- `[UI]` — Anzeige, Layout, Wording
- `[Frage]` — „stimmt das eigentlich?", noch kein Befund
- `[Aufräumen]` — Technische Schuld, Refactoring
- `[Vorhaben]` — durchdachtes, offenes Vorhaben; Details in git

Wenn du weißt, wo es steckt, häng die Datei dran — das spart die Suche.

## Vorhaben

Durchgeplante, noch offene Vorhaben aus den aufgelösten Plan-Notes; der alte Stand steht in git (`git show 173edde:docs/plan/<name>.md`). Beim nächsten `/feature-start` daraus einen Entwurf machen.

- `[Vorhaben]` **Firmware-Architektur, Rest nach dem Basis-Renderer** (der Renderer selbst ist gebaut, [[arch_gfx]], [[arch_firmware]], [[arch_display]]): Log-Kern mit Reset-Grund und `RTC_NOINIT`-Ring, Debug-Konsole mit Variablen-Registry (dazu Konsolenbefehl `timers` und Screenshot über die Konsole), RTC-Treiber DS1307/DS3231, Uhr und Spielzeit, Spielstand und Heartbeat, persistentes Ereignis-Log, Asset-Pipeline (braucht eine Entscheidung zum Grafikformat), Tasten, UI-Gerüst nach dem Tasten-Diagramm, Ruhezustand mit Dimmen des Backlights über LEDC, Test-Kind gegen das Gerät (F0–F15; Start einstufig ohne OTA, Partitionstabelle ohne OTA ist gebaut). Stand: `plan_system`, Entwurf `plan_system_entwurf`, Debug `plan_system_debug`.
- `[Vorhaben]` **Spielkern auf dem Gerät, Anzeige und Bedienung:** getrennte Zufallsströme, `GameSession` mit Tierart, Schwierigkeit und Engel-Zähler, Spielzeit und Wanduhr getrennt, Nachrechnen „Gerät an“/„Gerät aus“ samt Aus-Zeit-Boden, Spielstand-Format, Zimmer und Varianten, Status-Ansicht, Menüs, Betreuung mit Sperrcode, Ereignis-Bilder, Start/Ei-Auswahl/Reset/„Uhr stellen“, Platzhalter für die Minispiele (CO1–CO15). Dabei die Lampen-Prüfung (Taghell) als Übergang umsetzen (vorher vor 8:00, jetzt ab 8:00) statt „Uhrzeit == 8:00“; der Simulator-Kern macht das noch nicht. Offene Fragen: Runde M in [[open-questions]]. Stand: `plan_core`.
- `[Aufräumen]` **Code auf Englisch umstellen** (eigener Task): Bezeichner, Parameter, Funktionsnamen und Kommentare in `src/`, `tools/`, Bazel-Regeln, PowerShell- und Python-Skripten englisch. Ausgenommen: Parameter-Pfade aus `tools/sim/schema/params.json` bzw. `sim-config.yml` und Texte, die Menschen lesen (Anzeige, Log- und Hilfetexte). Abnahme: Build grün, `bz run //tools/sim:test` grün mit unveränderten Hashes ([[decisions]]).

## Bugs

_(leer)_

## Ideen

- `[Idee]` Weitere Arduino-Libs als eigene `libs/`-Ordner: eingecheckte Original-Struktur plus `BUILD.bazel` und `VENDOR.md` wie beim Core; dazu `_FRAMEWORK_PREFIX_MAP` in `tools/toolchain/cc_toolchain_config.bzl` um deren Ordner erweitern und die `filegroup` `//libs` in `libs/BUILD.bazel` ergänzen.
- `[Idee]` Laufzeit-Autoerkennung des COM-Ports im Flash-Ziel (`tools/esp/flash_monitor.py.tpl`); bisher nur `ESP_PORT` aus `setup.ps1` oder `--port`.

- `[Idee]` RTC RV-3028-C7 statt DS3231, falls auf lange Akkulaufzeit optimiert wird: rund 45 nA, 32-bit-UNIX-Zähler (Aus-Dauer ohne Datumsrechnung), aber nicht temperaturkompensiert; braucht eine zweite Treiber-Variante (`src/hal/rtc`), s. [[decisions]].

- `[Idee]` Pflege-Simulator um einen Aus-Modus erweitern: Gerät stundenweise aus (z. B. über Nacht), nachgerechnet nach den Aus-Regeln mit Schonzeit-Raten für Nachtstunden ([[konzept_spiel_tag#Wenn das Gerät aus ist]]); prüft, ob Ausschalten nie bestraft und nie belohnt (`tools/html-helper/pflege_sim.html`, simuliert bisher „Gerät immer an“).

- `[Idee]` Animationen über einen Szenen-Neuaufbau weiterlaufen lassen: Heute startet jedes `endScene()` alle Animationen wieder bei Bild 1 ([[decisions]], Runde Q). Idee: eine gemeinsame Animationsuhr seit dem Start der Engine statt seit Szenenbeginn; Animationen, die beim Erscheinen bei Bild 1 anfangen müssen, bekämen eine eigene Option am Element. Alternative: einzelne Elemente nachträglich ändern (`setBar(handle, wert)`). Wird relevant, sobald Werte öfter als etwa jede Sekunde neu gezeichnet werden ([[arch_gfx]]).

## UI / Anzeige

- `[UI]` Monitor-Optionen (DTR/RTS, `--raw`, `--eol`) nur bei Bedarf ergänzen; weitere esptool-Optionen (`--verify`, `erase_flash`) gibt es bewusst nicht (`tools/esp/flash.bzl`).

## Fragen

- `[Frage]` Windows-Programme aus `System32` stehen in der aktivierten Sitzung vor MSYS2 (15 gleichnamige: `find`, `sort`, `tar`, `curl`, `timeout`, `more`, `tree`, `whoami`, `hostname`, `expand`, `ftp`, `klist`, `reset`, `edit`, `cmd`); Bazel erbt diesen PATH, künftige Bash-Genrules könnten die falschen Programme erwischen (`--incompatible_strict_action_env` bzw. `--action_env=PATH`), `tools/ps/esp-env.ps1`.
- `[Frage]` `ctx.actions.symlink` (`boot_app0.bin` in `tools/esp/image.bzl`) und die `bazel-*`-Convenience-Links ohne Entwicklermodus ungeprüft; der Entwicklermodus ist auf dem Entwicklerrechner an.
- `[Frage]` Ein Python-Pfad mit Umlaut scheitert in der generierten `.cmd` an der Konsolen-Codepage; ob Strg+C bei Flash oder Monitor die cmd-Rückfrage „Batchvorgang abbrechen (J/N)?" auslöst, ist ungetestet (`tools/esp/flash.bzl`).
- `[Frage]` Windows-Pfadbudget: `--experimental_platform_in_output_dir` würde den Konfigurationsordner `x64_windows-fastbuild` auf `esp32-fastbuild` kürzen (6 Zeichen, experimentell), falls das Budget knapp wird ([[research_build#^9-7]]).
- `[Frage]` `__DATE__`/`__TIME__` in eigenem Code macht Images zeitabhängig (die Toolchain redigiert nicht); der Firmware-Hash gilt nur beim Framework-Pfad der Referenz, der Benutzername steht im Image ([[spec_build]], `tools/ps/verify-image.ps1`).

- `[Frage]` Konzept: Braucht es `SCREEN_START` (Ladebalken im Start-Fenster, [[konzept_spiel_grafik]]) noch? Der Balken gehörte zum OTA-Fenster, der Start ist jetzt einstufig ([[decisions]], Kein OTA).
- `[Frage]` Konzept: Dauer und Fitness-Gewinn des Nickerchens sind noch nicht festgelegt ([[konzept_spiel_tag]], [[konzept_spiel_werte]]).

## Aufräumen

- `[Aufräumen]` `DATUM_OK` (Ausnahme für `review-<Datum>`-Referenzen) in `docs/_hooks/check_links.py` ist ohne Reviews toter Code.
- `[Aufräumen]` Python-Installation und `penv`-Pakete (z. B. pyserial) sind nicht von Bazel verfolgt, nur über `python_version` und `esptool_version` abgesichert (`tools/esp/esp_tools.bzl`).
- `[Aufräumen]` `bz` lenkt `TMP`/`TEMP` für Aktionen nicht um: Abgebrochene Builds hinterlassen gcc-Temp-Dateien (`cc*.s`) in `%TEMP%`; der Bazel-Server legt `bazel-jni.*`-Ordner in `_build\tmp` an, die `clean --expunge` nicht entfernt (`bz.ps1`).
- `[Aufräumen]` `bz mod` geht ohne Netz nicht; `MODULE.bazel.lock` enthält eine maschinenabhängige Zeile (pybind11-Erweiterung, `FILE:@@//_build/...`), die auf einem anderen Klonpfad mit `--lockfile_mode=error` abbrechen könnte ([[research_build_betrieb#^9-26]]).
