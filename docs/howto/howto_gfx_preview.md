---
type: howto
topic: system
status: aktuell
---

# Grafik-Engine: Tests und PC-Vorschau

Anleitung. Imperativ, ausführbar, ohne Hintergrunderklärung — den Aufbau
beschreibt [[arch_gfx]], den Vertrag [[spec_gfx]], das Warum steht in
[[decisions]]. Voraussetzungen und Wrapper wie in [[howto_build_flash]].

## Voraussetzungen

- `setup.ps1` ist gelaufen, die Umgebung ist geladen (`. .\start_env.ps1`
  oder das Terminalprofil `ESP32 env`); der MSYS2-GCC ist gefunden
  ([[howto_setup]]). Ohne ihn gibt es keine PC-Programme.
- Befehle in PowerShell im Repo-Ordner; `bz` ist `.\bz.ps1`. Ein nacktes `--`
  quoten: `'--'`.
- Kein Board nötig.

## Ablauf

### Fachtests ausführen

1. `.\bz.ps1 run //tools/fw:test`
2. Jeder Fall meldet `ok` oder `FAIL` mit den ersten fehlgeschlagenen Prüfungen
   (Pixelposition, Ist- und Soll-Farbe). Exit-Code 0 heißt: alle Fälle grün.

Die Tests gehören nicht zum Test-Kommando `.\bz.ps1 build //...`; das baut sie
nur mit.

### Szene als Bild ansehen

1. Aufruf: `.\bz.ps1 run //tools/fw:gfx_preview '--' <szene> <datei.png|.bmp>
   [--time <ms>] [--scale <n>] [--corners]`, z. B.
   `.\bz.ps1 run //tools/fw:gfx_preview '--' room C:/tmp/room.png --time 500 --scale 2 --corners`
2. Die Datei öffnen (PNG oder BMP, 240 × 280 Pixel mal `--scale`).

| Argument | Bedeutung |
|---|---|
| `<szene>` | Name einer Demo-Szene aus `src/ui/demo`, z. B. `room`; ein unbekannter Name listet die vorhandenen Szenen |
| `<datei>` | Ausgabe; die Endung `.png` (unkomprimiert) oder `.bmp` (24 Bit) wählt das Format; ein relativer Pfad gilt ab dem Ordner, in dem `bz` aufgerufen wurde |
| `--time <ms>` | Zeitpunkt in Millisekunden nach dem Szenenstart; wählt die Phase der Animationen (Standard 0) |
| `--scale <n>` | jeden Pixel `n`-fach vergrößern, 1 bis 16 (Standard 1) |
| `--corners` | die runden Display-Ecken (Radius 26 Pixel) als magentafarbene Linie einzeichnen, zeigt den sicheren Bereich |

3. `.\bz.ps1 run //tools/fw:gfx_preview '--' --help` zeigt die Hilfe mit der
   Liste der Szenen.

Exit-Code: 0 ok; 1 Datei nicht schreibbar oder unvollständiges Bild; 2
falsche Aufrufform oder unbekannte Szene.

### Neue Demo-Szene anlegen

1. In `src/ui/demo.cpp` eine Funktion nach dem Muster von `room` schreiben
   (`clear`, `beginScene`, Zeichenbefehle, `endScene`) und in die Tabelle
   `kScenes` eintragen.
2. Mit `gfx_preview` ansehen, dann `.\bz.ps1 run //tools/fw:test` und
   `.\bz.ps1 build //...` ausführen.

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
