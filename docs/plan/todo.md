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

- `[Vorhaben]` **Spielkern auf dem Gerät, Anzeige und Bedienung:** getrennte Zufallsströme, `GameSession` mit Tierart, Schwierigkeit und Engel-Zähler, Spielzeit und Wanduhr getrennt, Nachrechnen „Gerät an“/„Gerät aus“ samt Aus-Zeit-Boden, Spielstand-Format, Zimmer und Varianten, Status-Ansicht, Menüs, Betreuung mit Sperrcode, Ereignis-Bilder, Start/Ei-Auswahl/Reset, Platzhalter für die Minispiele (CO1–CO15). Dabei die Lampen-Prüfung (Taghell) als Übergang umsetzen (vorher vor 8:00, jetzt ab 8:00) statt „Uhrzeit == 8:00“; der Simulator-Kern macht das noch nicht. Offene Fragen: Runde M in [[open-questions]]. Stand: `plan_core`.
- `[Vorhaben]` **Firmware-Architektur, Rest:** Modul-Gerüst und Speicher-Messung (F0); Scheduler-Konsolenbefehl `timers` (F13); Log-Kern mit Reset-Grund und `RTC_NOINIT`-Ring (F1); Debug-Konsole: Balancing-Parameter nach Namen, Variablen-Registry und Host-Werkzeug (F2; die Spiel-Konsole läuft am Gerät); Spielzeit, Rest (F4; Spieluhr mit Faktor und `time warp` gibt es); Spielstand, Heartbeat, Aus-Zeit-Rahmen (F5); persistentes Ereignis-Log in der Partition `log` (F6); Backlight dimmen über LEDC (F7); Screenshot über die Konsole (F8); Asset-Pipeline (F9, mit LUXEL fraglich); Tasten-Rest: einzelner Druck erst beim Loslassen (F10; Haltezustand, Halte-Erkenner und Konsolen-Tastenbefehle gibt es); Test-Kind gegen das Gerät (F15). Gebaut sind Scheduler, Display-HAL, Tasten-Treiber, Partitionstabelle, die Grafik über LUXEL, Weltzeit samt RTC-Treiber und NTP über WLAN, die Screen-Maschine als Tabelle (F11) und der Ruhezustand mit Display aus, Light Sleep, Wecken und Nachrechnen der Spielminuten (F12) ([[arch_firmware]], [[arch_worldtime]], [[spec_state_machine]]). Stand: `git show 96fcddd:docs/plan/draft_firmware.md`, ältere Pläne unter `173edde` (`plan_system*`).
- `[Vorhaben]` **Game-Core-Loop PoC 4 – Aktionen über die Tasten:** Aktionsmenü wirkt auf den Kern (Spielen `play`, Füttern mit der Mahlzeit der Art, Sauber machen `clean`, Baden, Medizin; vorher `can…`, sonst Ablehnung `PET_REFUSE`), Ergebnis-Bild, R im Zimmer für das Licht (Ablehnung „noch Tag“), jeder Tastendruck als Blick (`noteLook`), einzelner Druck erst beim Loslassen (F10), Test `test-poc4.ps1`. Offene Fragen: Y5, Y6, Y8 in [[open-questions]] ([[spec_state_machine]], [[konzept_spiel_bedienung]]).
- `[Vorhaben]` **Game-Core-Loop PoC 5 – Untermenüs und Betreuung:** Futter-Menü mit Fisch bzw. Knochen, Kuchen (`kuchen_ab_hp`) und Zurück; Betreuung mit Nachfrage, Mindestdauer, Abholen mit Sperrcode L, R, M und Ende nach 8 h; Test `test-poc5.ps1` ([[konzept_spiel_bedienung#Futter-Menü]], [[konzept_spiel_bedienung#Betreuung und Sperrcode]]).
- `[Vorhaben]` **Tier-Detail am Gerät prüfen und verfeinern (LUXEL):** mit dem Standard `pet_detail=2` flashen und `max_frame_us` sowie den freien Heap im Log ansehen; bei Bedarf `--//libs/LUXEL:pet_detail=1` ([[arch_visu]]). Offen: Rumpf und Beine in Schritten des feinen Rasters bewegen (die Gang-Anpassung rechnet bisher mit Schritten des logischen Rasters); feinere Zeichnung von Brillen-Rahmen und Kleidungsmustern bei S ≥ 2; eigene Zeichnung der Augen und Effekte für S = 3.
- `[Aufräumen]` **Code auf Englisch umstellen** (eigener Task): Bezeichner, Parameter, Funktionsnamen und Kommentare in `src/`, `tools/`, Bazel-Regeln, PowerShell- und Python-Skripten englisch. Ausgenommen: Parameter-Pfade aus `tools/sim/schema/params.json` bzw. `sim-config.yml` und Texte, die Menschen lesen (Anzeige, Log- und Hilfetexte). Abnahme: Build grün, `bz run //tools/sim:test` grün mit unveränderten Hashes ([[decisions]]).

## Bestellungen

Was Kollegen für das Spiel liefern sollen. Eine Zeile je Bestellung, mit den
Code-Namen aus `src/visu/image_id.h` (Katalog: [[konzept_spiel_grafik]]) und
einem Status: offen → bestellt (Datum) → geliefert → im Spiel. Geliefertes, das
im Spiel ist, wird gelöscht.

### Grafik-Entwickler (LUXEL)

Schnittstelle: [[spec_visu]].

- offen — Die Menü-Icons des Aktionsmenüs (`MENU_PLAY` … `MENU_BACK`, heute 48 px) sind am Gerät zu klein; gewünscht ist etwa die dreifache Größe (rund 144 px). Wie LUXEL das löst, entscheidet der Grafik-Entwickler. Bis dahin ein 144-px-Rahmen mit dem 48-px-Icon als Platzhalter in `src/visu`.
- offen — Geist je Art (`CAT_GHOST`, `DOG_GHOST`, `OWL_GHOST`), bis dahin ein Platzhalter in `src/visu` ([[konzept_spiel_grafik#Geist]]).
- offen — Zustand „schmutzig“ am Tier (`<ART>_<STUFE>_DIRTY`), bis dahin ein Platzhalter.
- offen — Animation für das Fenster im Zimmer (die Lampe bleibt ein stehendes Bild).
- offen — Anbindung an den Scheduler nach `nextChangeMs()` statt festem 50-ms-Takt.
- offen — `API.md`, `examples/` und `VERSION.txt` aufräumen (die Zip-Einspielung ist entfallen).
- offen — von clang-format umbrochene Datentabellen (z. B. `Species.cpp`, `Art.cpp`) wieder ausrichten (`// clang-format off`).
- offen — klären, ob das Bild `ScreenSetClock` („Uhr stellen“, `libs/LUXEL/LUXEL/Assets.h`, `Art.cpp`) entfällt; die Firmware braucht es nicht mehr.

## Bugs

_(leer)_

## Ideen

- `[Idee]` Zielbild des ganzen Spiels als Diagramm im erweiterten Format; dabei die Abweichungen von `tools/html-helper/spielablauf_tasten_diagramm.md` zum Konzept beheben (Ei-Auswahl ohne Ring, Schwierigkeit und Eulen-Ei ohne Übergänge, Anbieten-Screens, Betreuung ohne Rückfrage, Licht ohne Rückweg; es fehlen Display aus, Reset, Ergebnis, Ablehnung, Spiel-Ereignisse).
- `[Idee]` Weitere Arduino-Libs als eigene `libs/`-Ordner: eingecheckte Original-Struktur plus `BUILD.bazel` und `VENDOR.md` wie beim Core; dazu `_FRAMEWORK_PREFIX_MAP` in `tools/toolchain/cc_toolchain_config.bzl` um deren Ordner erweitern und die `filegroup` `//libs` in `libs/BUILD.bazel` ergänzen.
- `[Idee]` Laufzeit-Autoerkennung des COM-Ports im Flash-Ziel (`tools/esp/flash_monitor.py.tpl`); bisher nur `ESP_PORT` aus `setup.ps1` oder `--port`.

- `[Idee]` RTC RV-3028-C7 statt DS3231, falls auf lange Akkulaufzeit optimiert wird: rund 45 nA, 32-bit-UNIX-Zähler (Aus-Dauer ohne Datumsrechnung), aber nicht temperaturkompensiert; braucht eine zweite Treiber-Variante (`src/hal/rtc`), s. [[decisions]].

- `[Idee]` Pflege-Simulator um einen Aus-Modus erweitern: Gerät stundenweise aus (z. B. über Nacht), nachgerechnet nach den Aus-Regeln mit Schonzeit-Raten für Nachtstunden ([[konzept_spiel_tag#Wenn das Gerät aus ist]]); prüft, ob Ausschalten nie bestraft und nie belohnt (`tools/html-helper/pflege_sim.html`, simuliert bisher „Gerät immer an“).

- `[Idee]` Aussehen je Tier aus Seed und Kleidung im Spiel nutzen: LUXEL erzeugt Tiere aus Art, Seed (DNA) und Outfit; offen ist, wie das Spiel Seed und Kleidung wählt (z. B. je Ei ein Seed, Kleidung als Belohnung), [[konzept_spiel_grafik]].

## UI / Anzeige

- `[UI]` Monitor-Optionen (DTR/RTS, `--raw`, `--eol`) nur bei Bedarf ergänzen; weitere esptool-Optionen (`--verify`, `erase_flash`) gibt es bewusst nicht (`tools/esp/flash.bzl`).

## Fragen

- `[Frage]` Erweiterter Editor `tools/html-helper/tasten_diagramm.html` (Pet-Knoten, Halten, Timer, Bedingung, Dialog „Übergang bearbeiten“) im Browser noch ungeprüft, bisher nur per Skript getestet ([[howto_tasten_diagramm]]).
- `[Frage]` Erzeugen der Eule am Gerät nachmessen: Am PC geschätzt rund 65 ms statt 151 ms, am Gerät nicht gemessen ([[decisions]]).
- `[Frage]` WorldTime am Gerät noch ungetestet: RTC abstecken (Erkennung „fehlt“, Prüfung jede Minute, Wiederkehr ohne Neustart), Kaltstart ohne Strom, beibehaltene Systemzeit nach Reset ohne RTC (PoC), Drift der RTC gegen NTP über mehrere Tage. Die RTC ist am Testgerät gerade verlötet ([[arch_worldtime]]).
- `[Frage]` Light Sleep: Das Wecken durch einen Timer (der nächtliche Zeitabgleich um 02:00, `wakes`) ist am Gerät noch ungetestet; Tasten und serielle Eingabe wecken nachweislich ([[arch_firmware]]).
- `[Frage]` Heap nach WLAN-Zyklen: Der erste `time ntp` kostet einmalig 5–9 KB Heap, jeder weitere rund 32 B. Über viele Zyklen beobachten, ob das ein Leck ist ([[arch_wlan]]).

- `[Frage]` Windows-Programme aus `System32` stehen in der aktivierten Sitzung vor MSYS2 (15 gleichnamige: `find`, `sort`, `tar`, `curl`, `timeout`, `more`, `tree`, `whoami`, `hostname`, `expand`, `ftp`, `klist`, `reset`, `edit`, `cmd`); Bazel erbt diesen PATH, künftige Bash-Genrules könnten die falschen Programme erwischen (`--incompatible_strict_action_env` bzw. `--action_env=PATH`), `tools/ps/esp-env.ps1`.
- `[Frage]` `ctx.actions.symlink` (`boot_app0.bin` in `tools/esp/image.bzl`) und die `bazel-*`-Convenience-Links ohne Entwicklermodus ungeprüft; der Entwicklermodus ist auf dem Entwicklerrechner an.
- `[Frage]` Ein Python-Pfad mit Umlaut scheitert in der generierten `.cmd` an der Konsolen-Codepage; ob Strg+C bei Flash oder Monitor die cmd-Rückfrage „Batchvorgang abbrechen (J/N)?" auslöst, ist ungetestet (`tools/esp/flash.bzl`).
- `[Frage]` Windows-Pfadbudget: `--experimental_platform_in_output_dir` würde den Konfigurationsordner `x64_windows-fastbuild` auf `esp32-fastbuild` kürzen (6 Zeichen, experimentell), falls das Budget knapp wird ([[research_build#^9-7]]).
- `[Frage]` `__DATE__`/`__TIME__` in eigenem Code macht Images zeitabhängig (die Toolchain redigiert nicht); der Firmware-Hash gilt nur beim Framework-Pfad der Referenz, der Benutzername steht im Image ([[spec_build]], `tools/ps/verify-image.ps1`).

- `[Frage]` Konzept: Dauer und Fitness-Gewinn des Nickerchens sind noch nicht festgelegt ([[konzept_spiel_tag]], [[konzept_spiel_werte]]).

## Aufräumen

- `[Aufräumen]` `src/app.cpp` ruft noch IDF direkt (esp_timer für die Scheduler-Zeit, Heap-Abfragen und Linker-Symbole in `reportMemory`); nach `src/hal/system` verschieben, z. B. `sys::uptimeUs()` und `sys::heapInfo()` (Fragerunde V, V4 in [[decisions]]).



- `[Aufräumen]` WorldTime: die Register-Logik des DS3231 (BCD, 12/24 h, Jahrhundert-Bit, OSF) als Codec in den Kern legen und auf dem Host testen; das Adapter-Ziel `:esp32` nur ans IDF statt an `//libs/arduino_esp32` hängen (`libs/WorldTime`).
- `[Aufräumen]` Zeitzone als Define in `h/app_config.h` statt fest `kEuropeBerlin` in `src/timekeeping.cpp`; Konsolenbefehle als Tabelle in `src/core/cmdline` statt if-Kette in `src/commands.cpp`.


- `[Aufräumen]` `DATUM_OK` (Ausnahme für `review-<Datum>`-Referenzen) in `docs/_hooks/check_links.py` ist ohne Reviews toter Code.
- `[Aufräumen]` Python-Installation und `penv`-Pakete (z. B. pyserial) sind nicht von Bazel verfolgt, nur über `python_version` und `esptool_version` abgesichert (`tools/esp/esp_tools.bzl`).
- `[Aufräumen]` `bz` lenkt `TMP`/`TEMP` für Aktionen nicht um: Abgebrochene Builds hinterlassen gcc-Temp-Dateien (`cc*.s`) in `%TEMP%`; der Bazel-Server legt `bazel-jni.*`-Ordner in `_build\tmp` an, die `clean --expunge` nicht entfernt (`bz.ps1`).
- `[Aufräumen]` `bz mod` geht ohne Netz nicht; `MODULE.bazel.lock` enthält eine maschinenabhängige Zeile (pybind11-Erweiterung, `FILE:@@//_build/...`), die auf einem anderen Klonpfad mit `--lockfile_mode=error` abbrechen könnte ([[research_build_betrieb#^9-26]]).
