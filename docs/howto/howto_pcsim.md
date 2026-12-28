---
type: howto
topic: system
status: aktuell
---

# PC-Simulator starten und bedienen

Die Firmware ohne Board am PC ausprobieren. Aufbau und Grenzen: [[arch_pcsim]];
Bauziele: [[spec_build]]. Befehle in PowerShell im Repo-Ordner (`bz` ist
`.\bz.ps1`); ein nacktes `--` wird als `'--'` gequotet. Voraussetzung ist der
MSYS2-GCC aus [[howto_setup]]. Die vollständige Optionsliste steht im Kopf von
`tools/pcsim/main.cpp`, das Format der Usecases in [[spec_test#Format]].

## Starten

1. Fenster: `bz run //tools/pcsim:tamasim`. Das Display erscheint 280×240 mit
   Faktor 3 und den runden Ecken des Panels.
2. Ohne Fenster mit Usecase-Datei: `bz run //tools/pcsim:tamasim '--' --headless --script tools/pcsim/scripts/smoke.txt`.
   Exit-Code 0 heißt: Alle Prüfungen hielten.
3. Hilfe: `bz run //tools/pcsim:tamasim '--' --help`.

## Feinheit der Tiere wählen

Wie fein die Tiere gezeichnet werden, stellt die Bazel-Einstellung `pet_detail` ein
(1 bis 6: 1 grob wie ursprünglich, 2 Standard, 6 am feinsten; [[arch_visu]]). Sie steht **vor**
dem `'--'`, Optionen des Simulators dahinter. `.\sim_start.ps1` fragt die Stufe ab (Enter = 3, oder
`-Detail <n>`) und startet das Fenster damit:

```powershell
bz run //tools/pcsim:tamasim --//libs/LUXEL:pet_detail=1
bz run //tools/pcsim:tamasim --//libs/LUXEL:pet_detail=3 '--' --headless --script tools/pcsim/scripts/smoke.txt
```

Jeder Wert baut in eine eigene Konfiguration; der erste Lauf mit einem neuen Wert
übersetzt LUXEL und den Simulator neu, der Wechsel zurück geht schnell. Dasselbe Flag
braucht das Flashen (`bz run //src:flash --//libs/LUXEL:pet_detail=1 '--' --port COM6`),
sonst wird das Image mit dem Standard gebaut. Ein Screenshot hat bei jedem Wert 280 × 240
Pixel; `pixelcheck` vergleicht immer mit dem Bild, das zum selben Wert gebaut wurde.

## Tasten und Konsole

| Eingabe | Wirkung |
|---|---|
| Pfeil links / unten / rechts oder A / S / D | Taste L / M / R |
| P | Pause (nur Fenster) |
| `.` | Einzelschritt von 50 ms bei Pause |
| F12 | Screenshot in den `--out`-Ordner |
| Zeilen im Konsolenfenster | wie am seriellen Anschluss: `>R`, `>L+R 5s`, `time`, `room kitchen`, `help` … |

`--no-console` schaltet das Lesen von stdin ab. Das Zurücksetzen des Tieres braucht L und R
6 s gehalten und danach M 6 s (Konsole: `>L+R 6.2s`, dann `>M 6.2s`). L+R 5 s auf dem
Eulen-Ei öffnet den Grad-Ring.

## Minispiel spielen

M auf „Spielen“ im Aktionsmenü beginnt nach dem Weg in den Playroom eine Runde
([[spec_minigame#Hindernislauf]]). In der Runde zählt ein Druck sofort, und die Tasten
gelten, solange sie gehalten sind: Pfeil links springt, Pfeil rechts (R) halten duckt,
Pfeil unten (M) halten bremst. Zum Ausprobieren ohne Tier dienen die Konsolenbefehle
`minigame run obstacle_run seed=7`, `minigame demo`, `minigame boxes on` und
`minigame stop` ([[arch_firmware_konsole]]).

## Optionen

| Option | Bedeutung |
|---|---|
| `--scale N` | Fenster-Faktor 1 bis 8 (Standard 3) |
| `--speed X` | simulierte Zeit X-mal schneller als echte Zeit (nur Fenster) |
| `--utc "YYYY-MM-DD HH:MM:SS"` | Weltzeit (UTC) beim Start, Standard die PC-Uhr; das Zimmer folgt der Ortszeit Europe/Berlin |
| `--headless` | ohne Fenster, virtuelle Zeit; braucht `--script`, `--shot` oder `--run` |
| `--script DATEI` | Usecase-Datei ausführen; das Programm endet mit ihr, Exit 0 = alle Prüfungen hielten |
| `--check` | mit `--script`: nur lesen und die kanonische Anweisungsliste ausgeben |
| `--report DATEI` | mit `--script`: Ergebnis maschinenlesbar schreiben |
| `--shot DATEI` | nach `--shot-after` Sekunden simulierter Zeit (Standard 1) einen Screenshot schreiben und enden |
| `--run SEK` | nach SEK Sekunden simulierter Zeit enden |
| `--out ORDNER` | Ordner für relative Screenshot-Namen (Standard `_build/pcsim/shots`) |
| `--state-dir ORDNER` | Ordner des nachgebildeten NVS (Standard `_build/pcsim`) |
| `--save DATEI` | Datei des Spielstands (relative Namen ab Repo-Ordner): Ein neuer Start mit derselben Datei setzt das Leben fort; ohne die Option liegt der Stand nur im Speicher |

Mit `--script` und ohne `--save` hat der Lauf eigene temporäre Spielstand- und NVS-Dateien; mit
`--save` wird die Datei zu Beginn geleert. Ohne `--utc` beginnt die Weltzeit bei einem festen
Wert (Kopf von `main.cpp`).

Die Aus-Zeit ist die Weltzeit (`--utc`, sonst die PC-Uhr) beim Start minus die beim Speichern:
Ein späteres `--utc` simuliert die Pause, ebenso der Konsolenbefehl `time off`
([[arch_firmware_konsole]]).

Den Boot-Zähler und damit den Reset-Grund hält `_build/pcsim/nvs.txt`; Datei löschen
(oder anderen `--state-dir` nehmen) für einen frischen Start. Den Spielstand hält nur die
Datei aus `--save`.

## Usecases

Alle Usecases samt Unittests laufen mit `.\tools\ps\test.ps1` ([[howto_test]]); Format,
Katalog und Exit-Codes: [[spec_test]]. Einen einzelnen ansehen:

```powershell
bz run //tools/pcsim:tamasim '--' --headless --script tests/usecases/uc_care.txt --out _build/pcsim/shots
```

Vorlagen: `tests/usecases/uc_*.txt` mit den Startzuständen in `tests/usecases/start/`;
`tools/pcsim/scripts/smoke.txt` zeigt Screenshots. `shot` schreibt relative Namen in den
`--out`-Ordner.

## Bild prüfen

`bz run //tools/pcsim:pixelcheck '--' <screenshot.ppm> <egg|room> <frames>` vergleicht
einen PPM-Screenshot des Simulators mit dem direkt über `visu`/LUXEL gerenderten Bild
(Exit 0 = identisch, 1 = Unterschiede, 2 = Aufruf- oder Dateifehler).

## Grenzen

Der Simulator bildet CPU- und SPI/DMA-Zeiten, RAM und Heap, den Light Sleep des Chips,
WLAN und NTP, I²C und DS3231, den Verlust des Weckzeichens an der seriellen
Schnittstelle und die Verdrahtung nicht nach ([[arch_pcsim#Was nicht nachgebildet wird]]).
Flashen und Prüfen am Gerät ([[howto_build_flash]]) bleibt die Abnahme.
