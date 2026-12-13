---
type: howto
topic: system
status: aktuell
---

# Grafik-Engine: Tests, PC-Vorschau und Demo am Gerät

Anleitung. Imperativ, ausführbar, ohne Hintergrunderklärung — den Aufbau
beschreibt [[arch_gfx]] (am Gerät [[arch_firmware]] und [[arch_display]]), den
Vertrag [[spec_gfx]] und [[spec_sched]], das Warum steht in [[decisions]].
Voraussetzungen und Wrapper wie in [[howto_build_flash]].

## Voraussetzungen

- `setup.ps1` ist gelaufen, die Umgebung ist geladen (`. .\start_env.ps1`
  oder das Terminalprofil `ESP32 env`); der MSYS2-GCC ist gefunden
  ([[howto_setup]]). Ohne ihn gibt es keine PC-Programme.
- Befehle in PowerShell im Repo-Ordner; `bz` ist `.\bz.ps1`. Ein nacktes `--`
  quoten: `'--'`.
- Für die PC-Programme kein Board nötig; für [[#Demo am Gerät prüfen]] ein
  geflashtes Board.

## Ablauf

### Fachtests ausführen

1. `.\bz.ps1 run //tools/fw:test`
2. Jeder Fall meldet `ok` oder `FAIL` mit den ersten fehlgeschlagenen Prüfungen
   (Pixelposition, Ist- und Soll-Farbe, Zeitpunkt). Exit-Code 0 heißt: alle Fälle
   grün. Das Ziel prüft die Grafik-Engine (Zeichnen, Abspielen mit Teilbildern) und
   den Scheduler.

Die Tests gehören nicht zum Test-Kommando `.\bz.ps1 build //...`; das baut sie
nur mit.

### Szene als Bild ansehen

1. Aufruf: `.\bz.ps1 run //tools/fw:gfx_preview '--' <szene> <datei.png|.bmp>
   [--time <ms>] [--step <n>] [--scale <n>] [--corners] [--no-mask]`, z. B.
   `.\bz.ps1 run //tools/fw:gfx_preview '--' room C:/tmp/room.png --time 500 --scale 2 --corners`
   oder `.\bz.ps1 run //tools/fw:gfx_preview '--' status C:/tmp/status.png --step 20`
2. Die Datei öffnen (PNG oder BMP, 280 × 240 Pixel mal `--scale`, Querformat). Die
   dunkelgrauen Ecken sind die Stellen, die am Gerät unsichtbar bleiben: Inhalt
   dort (z. B. der Anfang der Beschriftung in der Galerie oben links) ist am
   Gerät abgeschnitten; die Szene `room` hält ihre Elemente frei davon.

| Argument | Bedeutung |
|---|---|
| `<szene>` | Name einer Demo-Szene aus `src/ui/demo`: `testpattern`, `status`, `room` oder `gallery`; ein unbekannter Name listet die vorhandenen Szenen |
| `<datei>` | Ausgabe; die Endung `.png` (unkomprimiert) oder `.bmp` (24 Bit) wählt das Format; ein relativer Pfad gilt ab dem Ordner, in dem `bz` aufgerufen wurde |
| `--time <ms>` | Zeitpunkt in Millisekunden nach dem Szenenstart; wählt die Phase der Animationen (Standard 0) |
| `--step <n>` | Schritt der Demo (Standard 0): bei `status` laufen die Balkenwerte mit, bei `gallery` ist es die Seite (`n` modulo Seitenzahl); die anderen Szenen ändern sich nicht |
| `--scale <n>` | jeden Pixel `n`-fach vergrößern, 1 bis 16 (Standard 1) |
| `--corners` | die runden Display-Ecken (Radius 26 Pixel) zusätzlich als magentafarbene Linie einzeichnen, zeigt den sicheren Bereich |
| `--no-mask` | die Pixel außerhalb der runden Ecken nicht ausblenden; ohne die Option sind sie dunkelgrau (0x202020), weil das Display sie nicht zeigt |

3. `.\bz.ps1 run //tools/fw:gfx_preview '--' --help` zeigt die Hilfe mit der
   Liste der Szenen.

Exit-Code: 0 ok; 1 Datei nicht schreibbar oder unvollständiges Bild; 2
falsche Aufrufform oder unbekannte Szene.

### Neue Demo-Szene anlegen

1. In `src/ui/demo.cpp` eine Funktion nach dem Muster von `room` schreiben
   (`clear`, `beginScene`, Zeichenbefehle, `endScene`; zweiter Parameter ist der
   Schritt) und in die Tabelle `kScenes` eintragen: Name, Funktion und
   Schritt-Intervall in Millisekunden (0 = die Szene ändert sich nicht).
2. Mit `gfx_preview` ansehen, dann `.\bz.ps1 run //tools/fw:test` und
   `.\bz.ps1 build //...` ausführen. Die Demo am Gerät nimmt die Szene
   automatisch in ihre Reihenfolge auf (höchstens 8 Szenen).

### Demo am Gerät prüfen

Die Firmware zeigt nach dem Start die Demo ([[arch_firmware#Demo]]). Den Build und
das Flashen startet der Nutzer, Agenten prüfen nur im Dry-Run.

1. `.\bz.ps1 build //...` muss grün sein; `.\bz.ps1 run //src:flash '--' --dry-run`
   zeigt die Schritte, ohne etwas zu ändern.
2. Der Nutzer flasht: `.\bz.ps1 run //src:flash` (Ablauf und Port:
   [[howto_build_flash]]; mit laufendem debugMonitor gibt das Ziel den Port selbst
   frei).
3. **Testbild der HAL** (die ersten 3 Sekunden): Der Bildschirm wird schwarz, dann
   erscheint dieses Bild ([[arch_display#Testbild]]), das Gerät im **Querformat**
   (280 × 240, breiter als hoch):
   - ein weißer Rahmen von 1 Pixel an allen vier Kanten; keine Kante fehlt oder ist
     doppelt (sonst stimmt der Zeilen-Offset nicht);
   - gelbe Viertelbögen in den vier runden Ecken;
   - ein weißer Block oben links (Orientierung: liegt er woanders, ist das Bild
     gedreht oder gespiegelt). Steht das Bild **auf dem Kopf** (Block unten
     rechts), `APP_DISPLAY_ROTATION` in `h/app_config.h` von 90 auf 270 stellen
     (Breite und Höhe bleiben); liegt es im Hochformat oder seitenverkehrt, stimmen
     Drehung und Maße nicht zusammen ([[arch_display#Drehung]]);
   - 16 senkrechte Farbbalken unter dem Block (Zeilen 40 bis 199), von links in der
     Reihenfolge der Grundpalette; der **5. Balken von links ist Rot**, der **11. Blau**. Sind Rot
     und Blau vertauscht, stimmt die Farbreihenfolge nicht (`APP_DISPLAY_BGR` in
     `h/app_config.h` umstellen; der Standard ist 0 = RGB, die Init-Zeile im Log
     nennt den Wert, [[arch_display#Initialisierung]]); sind die Farben insgesamt invertiert, die Invertierung
     (`APP_DISPLAY_INVERT`); passen die Farben zu keiner Palettenfarbe, ist die
     Byte-Reihenfolge falsch.
4. **Szenen der Demo:** Danach zeigt das Display jede Szene 8 Sekunden lang, in
   dieser Reihenfolge, und fängt dann von vorn an:
   - `testpattern`: 16 Farbfelder mit Index und Namen, zwei Rahmen (Bildrand und
     sicherer Bereich);
   - `status`: Titel, links eine Tier-Animation und rechts fünf Balken, deren Werte jede Sekunde
     einen Schritt weiterlaufen; mit jedem Schritt wird das ganze Bild neu gezeichnet,
     die Tier-Animation beginnt dabei wieder bei Phase 1;
   - `room`: Fenster links mittig, Lampe oben mittig, schlafende Katze rechts
     mittig, zwei Häufchen unten links; nichts überlappt, alles liegt frei von
     den runden Ecken; die
     drei Animationen (Katze, zwei Häufchen) wechseln im 500-ms-Takt ihre Phasennummer und die Rahmenfarbe,
     nur ihre Rechtecke werden dabei neu gezeichnet;
   - `gallery`: eine Seite beschrifteter Platzhalter, alle zwei Sekunden die nächste
     Seite; unten `page <n>/<m>  #<von>-<bis>`.
   Die PC-Vorschau zeigt dieselben Bilder ([[#Szene als Bild ansehen]]) und dient als
   Vergleich.
5. **Log lesen** (nur lesend, der Monitor muss laufen; Agenten dürfen das):
   `.\tools\ps\dbgmon.ps1 lines --grep "demo:|alive" --last 50`. Erwartet:
   - beim Start `demo: test pattern for 3000 ms, then 4 scenes of 8000 ms`, nach dem
     Testbild je Szene eine Zeile `demo: scene -> <name> (step <n>) built in <µs> us`;
   - jede Sekunde eine Zeile `alive #<n> scene=… step=… ticks=… rendered=… full=…
     rects=… px=… max_tick_us=… scene_redraws=… build_max_us=… heap=…`
     (Felder: [[arch_firmware#Log-Zeilen]]). `ticks` entspricht dem Phasentakt der
     Animationen der Szene (2 Wechsel je Sekunde bei 2 fps), `rects` und `px` zeigen,
     wie wenig bei einem Tick gezeichnet wird, `scene_redraws` zählt die Vollbilder
     durch den Szenenaufbau, `build_max_us` ist die Dauer eines kompletten
     Szenenaufbaus und `heap` bleibt über die ganze Demo stabil. In `testpattern`
     gibt es keine Ticks, in `gallery` darf `full` über 0 liegen: Wechseln mehr als
     8 getrennte Animationen zugleich, zeichnet der Tick das ganze Bild.
   - Weitere Zeilen zum Start: `.\tools\ps\dbgmon.ps1 lines --grep "heap|display:" --last 20`
     (Speicherbericht, Init- und Testbild-Zeit). Warnungen und Fehler:
     `.\tools\ps\dbgmon.ps1 lines --session current --level warn`.
6. Bleibt das Display schwarz: Im Log steht `display: init failed …` (Fehler) und
   `demo: display not ready …` (Warnung); GPIO2 (DC) ist ein Strapping-Pin und der
   erste Verdächtige, wenn das Flashen nicht startet ([[arch_hardware]]).

### Schrift neu erzeugen

Nur nötig, wenn die Glyphtabelle sich ändern soll. Der Aufruf und die
Sicherheitsregeln für die heruntergeladene `.bdf` stehen in
[`src/gfx/VERSION.md`](../../src/gfx/VERSION.md).

## Wenn etwas schiefgeht

- **`@host_gcc` fehlt oder der Build findet keinen PC-Compiler:** `setup.ps1`
  erneut ausführen ([[howto_setup]]).
- **`gfx_preview` meldet „unknown scene“:** Name prüfen, `--help` listet die
  Szenen.
- **Test `FAIL` mit einer Pixelposition:** Der Fall nennt den ersten
  abweichenden Pixel; die Soll-Werte stehen in `tools/fw/test_gfx.cpp`.
