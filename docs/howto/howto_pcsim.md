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
`tools/pcsim/main.cpp`, das Skriptformat im Kopf von `tools/pcsim/script.h`.

## Starten

1. Fenster: `bz run //tools/pcsim:tamasim`. Das Display erscheint 280×240 mit
   Faktor 3 und den runden Ecken des Panels.
2. Ohne Fenster mit Skript: `bz run //tools/pcsim:tamasim '--' --headless --script tools/pcsim/scripts/smoke.txt`.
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

## Optionen

| Option | Bedeutung |
|---|---|
| `--scale N` | Fenster-Faktor 1 bis 8 (Standard 3) |
| `--speed X` | simulierte Zeit X-mal schneller als echte Zeit (nur Fenster) |
| `--utc "YYYY-MM-DD HH:MM:SS"` | Weltzeit (UTC) beim Start, Standard die PC-Uhr; das Zimmer folgt der Ortszeit Europe/Berlin |
| `--headless` | ohne Fenster, virtuelle Zeit; braucht `--script`, `--shot` oder `--run` |
| `--script DATEI` | Skript ausführen; das Programm endet mit dem Skript |
| `--shot DATEI` | nach `--shot-after` Sekunden simulierter Zeit (Standard 1) einen Screenshot schreiben und enden |
| `--run SEK` | nach SEK Sekunden simulierter Zeit enden |
| `--out ORDNER` | Ordner für relative Screenshot-Namen (Standard `_build/pcsim/shots`) |
| `--state-dir ORDNER` | Ordner des nachgebildeten NVS (Standard `_build/pcsim`) |
| `--save DATEI` | Datei des Spielstands (relative Namen ab Repo-Ordner): Ein neuer Start mit derselben Datei setzt das Leben fort; ohne die Option liegt der Stand nur im Speicher |

Die Aus-Zeit ist die Weltzeit (`--utc`, sonst die PC-Uhr) beim Start minus die beim Speichern:
Ein späteres `--utc` simuliert die Pause, ebenso der Konsolenbefehl `time off`
([[arch_firmware_konsole]]).

Den Boot-Zähler und damit den Reset-Grund hält `_build/pcsim/nvs.txt`; Datei löschen
(oder anderen `--state-dir` nehmen) für einen frischen Start. Den Spielstand hält nur die
Datei aus `--save`.

## Skripte

Eine Anweisung je Zeile, `#` beginnt einen Kommentar, auch mitten in der Zeile (ein
Regex darf deshalb kein `#` enthalten; die `alive #<n>`-Zeilen trifft man mit `alive \S+ `).
Zeiten sind Zahlen mit `s` oder `ms` (`2s`, `0.5s`, `300ms`; ohne Einheit Sekunden).

| Anweisung | Wirkung |
|---|---|
| `wait <Zeit>` | simulierte Zeit vergehen lassen |
| `press <Tasten>` | Tasten antippen (150 ms): `L`, `M`, `R` oder `L+R` |
| `hold <Tasten> <Zeit>` | Tasten halten (Zurücksetzen: `hold L+R 6.2s`, dann `hold M 6.2s`) |
| `cmd <Zeile>` | Zeile auf der Konsole, wie seriell getippt |
| `shot <Datei>` | Screenshot (`.bmp` oder `.ppm`) |
| `expect log <Regex> [within <Zeit>]` | im bisherigen Log muss eine Zeile passen, mit `within` darf sie noch kommen |
| `expect nolog <Regex>` | keine geloggte Zeile darf passen |

Vorlagen: `tools/pcsim/scripts/smoke.txt` (Start, Ei-Auswahl, Zimmer, Zurücksetzen,
Konsolenbefehl, Display-aus-Schlaf und Wecken) und `tools/pcsim/scripts/poc4.txt` (Pflege mit
den Tasten: Einzeldruck beim Loslassen, Ablehnungen mit Symbol im Zimmer der Aktion, Ergebnisse samt Weg in das Zimmer
der Aktion, Licht im Ei und am Mittag, schlafendes Tier, Blick je Druck; Kopf des Skripts nennt die
Szenen). `tools/pcsim/scripts/poc5.txt` (Futter-Menü, Kuchen und Betreuung mit Sperrcode, Restzeit-Box,
Weg durch die Tür ohne wirksame Tasten, Höchstdauer, Lebensende in der Betreuung und die Nacht ab 20:30
mit Screenshots von Lampe an und aus, schlafendem Tier und Betreuungs-Szene; Aufruf mit
`bz run //tools/pcsim:tamasim '--' --headless --script tools/pcsim/scripts/poc5.txt`).
`tools/pcsim/scripts/rooms.txt` schickt das Tier mit dem Befehl `room` durch alle
Zimmer (`Playroom`, `Kitchen`, `Home`, `Utility`, `Bathroom`, `Sickroom`): jedes Zimmer von `Home`
aus und zurück, Wege von Zimmer zu Zimmer, ein unterbrochener Weg, die Nacht, ein Ergebnis des
Spiels bei gesetztem Zimmer und die Rückkehr mit `room auto`.
`tools/pcsim/scripts/poc6_ui.txt` (Grad-Ring und Reset, ohne Spielstand-Datei) und drei Skript-Paare,
deren zweiter Teil den Spielstand des ersten findet (gleiche `--save`-Datei, späteres `--utc`):
`poc6.txt` und `poc6_load.txt` (Leben auf „Leicht“, vorgemerkter Stufenwechsel, Aus-Zeit),
`poc6_evo.txt` und `poc6_evo_load.txt` (eine gezeigte Entwicklung bleibt über den Neustart gezeigt) sowie
`poc6_evo_daycare.txt` und `poc6_evo_daycare_load.txt` (Entwicklung in der Betreuung, Animation nach dem Abholen).
Vor Teil 1 die Datei löschen:

```powershell
Remove-Item _build/pcsim/poc6.save -ErrorAction SilentlyContinue
bz run //tools/pcsim:tamasim '--' --headless --utc "2026-03-02 09:00:00" --save _build/pcsim/poc6.save --script tools/pcsim/scripts/poc6.txt
bz run //tools/pcsim:tamasim '--' --headless --utc "2026-03-02 12:00:00" --save _build/pcsim/poc6.save --script tools/pcsim/scripts/poc6_load.txt
```

Die beiden anderen Paare laufen ebenso mit `_build/pcsim/poc6_evo.save` bzw.
`_build/pcsim/poc6_evo_daycare.save`, `09:00` und `09:10`.

Beim Schreiben von Skripten:

- `expect log` sucht im **ganzen** bisherigen Log, nicht erst ab der letzten Anweisung. Eine
  Szene lässt sich nur über den Inhalt der Zeile von einer früheren unterscheiden: Spielminute
  und Uhrzeit in den Regex nehmen, die Spielzeit anhalten (`cmd time speed 0`) und mit
  `cmd time warp 1` Minute für Minute vorrücken.
- Drücke brauchen etwa 300 ms Abstand (`wait 300ms`). Ein Druck direkt nach dem Loslassen
  eines L+R-Griffs gehört wegen der Entprellung noch zum Griff; nach dem Griff kurz warten.
- Ein Einzeldruck (`press`, `hold` einer Taste) zählt beim Loslassen, ein Griff mit zwei
  Tasten (`hold L+R`) ergibt kein `L` und kein `R` ([[spec_state_machine_screens#Halte-Erkenner]]).
- Ein Weg des Tieres in ein Zimmer hat keine feste Dauer (einige Sekunden): `expect log … within 15s`
  statt einer festen Wartezeit; die Ergebnis-Zeit (5 s bzw. 2 s) beginnt erst bei
  `game: arrived current_room=<zimmer>`. Der Befehl `room <name>` schickt das Tier unabhängig vom
  Spiel in ein Zimmer, `room auto` gibt die Entscheidung dem Spiel zurück
  ([[arch_firmware_konsole]]).
- `shot` schreibt relative Namen in den `--out`-Ordner, Standard `_build/pcsim/shots`.
- `set` setzt in der Firmware (und damit im PC-Simulator) nur Zustandswerte des Tieres (`hp`,
  `satt`, `fit`, `spass`, `hyg`, `rng`, `seed`), keine Balancing-Parameter.

## Bild prüfen

`bz run //tools/pcsim:pixelcheck '--' <screenshot.ppm> <egg|room> <frames>` vergleicht
einen PPM-Screenshot des Simulators mit dem direkt über `visu`/LUXEL gerenderten Bild
(Exit 0 = identisch, 1 = Unterschiede, 2 = Aufruf- oder Dateifehler).

## Grenzen

Der Simulator bildet CPU- und SPI/DMA-Zeiten, RAM und Heap, den Light Sleep des Chips,
WLAN und NTP, I²C und DS3231, den Verlust des Weckzeichens an der seriellen
Schnittstelle und die Verdrahtung nicht nach ([[arch_pcsim#Was nicht nachgebildet wird]]).
Flashen und Prüfen am Gerät ([[howto_build_flash]]) bleibt die Abnahme.
