---
type: howto
topic: system
status: aktuell
---

# Tests laufen lassen und Usecases schreiben

Anleitung. Format, Katalog und Grenzen: [[spec_test]]. Befehle in PowerShell im Repo-Ordner.

## Voraussetzungen

- Am PC: `setup.ps1` ist gelaufen ([[howto_setup]]), mit MSYS2-GCC.
- Am Board (`-Hil`) zusätzlich:
  - Der debugMonitor läuft (der Nutzer startet ihn).
  - Das Board gehört dem Projekt (`board: own`) und ist verbunden.
  - Die Firmware ist auf dem Stand des Repos geflasht ([[howto_build_flash#Flashen]]).
  - Kein zweiter Lauf zur selben Zeit.
- `-Hil` **sendet ans Board**: Der Lauf setzt es zurück und **löscht den Spielstand**
  samt Grad. Am Ende räumt er auf (`time speed 1`, `save erase all`, Reset). Der Nutzer
  startet ihn oder gibt ihn im Einzelfall frei.

## Aufrufe

| Aufruf | Was läuft | Wann |
|---|---|---|
| `.\tools\ps\test.ps1` | Build, Unittests, alle Usecases im SIL | während der Entwicklung |
| `.\tools\ps\test.ps1 -Usecase refusal,daycare*` | nur diese Usecases im SIL | an einem Thema |
| `.\tools\ps\test.ps1 -Tools` | zusätzlich die Prüfungen des Testwerkzeugs | nach Änderungen an Format oder Läufern |
| `.\tools\ps\test.ps1 -Hil` | nur der Usecase `board`, erst im SIL, dann am Board | während der Entwicklung, kurz |
| `.\tools\ps\test.ps1 -Hil -Usecase reset` | einzelne Usecases, erst SIL, dann Board | ein betroffener Ablauf am Gerät |
| `.\tools\ps\test.ps1 -Hil -All` | alles am PC samt Prüfungen, dann alle Usecases am Board | Abschluss eines Features |

`-All` ohne `-Hil` entspricht `-Tools`. `-TimeoutS` begrenzt die echte Zeit je Prozess am PC
(Standard 180). Das verbindliche Test-Kommando bleibt `.\bz.ps1 build //...`.

Der volle PC-Lauf zeigt nach den Unittests unter `info/catalog` die Namen der Minispiel-Bühne,
für die LUXEL noch keine Grafik hat (Bestellliste, kein Fehler).

Einen Usecase einzeln im Fenster ansehen:

```powershell
bz run //tools/pcsim:tamasim '--' --script tests/usecases/uc_care.txt
```

## Fehlerausgabe lesen

1. Jede Zeile des Laufs beginnt mit `OK`, `FEHLER` oder `uebersprungen`; am Board steht
   `hil/` vor dem Namen.
2. Bei `FEHLER` folgen Schritt (`step`), Stelle (`Datei:Zeile`), Erwartung, Grund und der
   Pfad des Logs.
3. Das Log (`_build/tests/<name>/log.txt`, am Board `<name>/hil/log.txt`) um die erwartete
   Zeile ansehen; der Bericht `report.txt` daneben nennt die `state`-Punkte.
4. „im Simulator nicht gruen“ am Board heißt: erst den SIL-Fehler beheben.
5. Exit 2: debugMonitor oder Board nicht bereit; `.\tools\ps\dbgmon.ps1 handshake` prüfen
   ([[howto_build_flash_geraet#debugMonitor]]). Bricht das Aufräumen ab, am Board
   `time speed 1` und `save erase all` senden und zurücksetzen.

## Einen Usecase schreiben

1. Datei `tests/usecases/uc_<name>.txt` anlegen: `usecase <Titel>`, mindestens ein
   `covers <Konzept-Abschnitt>`, dann benannte Schritte (`step`). Der Titel beschreibt, was
   der Spieler erlebt.
2. Mit einem Startzustand beginnen (`use baby`, `egg`, `morning`, `night` …,
   `tests/usecases/start/`). Die Spielzeit steht dort; Minuten mit `cmd time warp` vorrücken.
3. Für beide Stufen schreiben. `only sil` oder `only hil` nur mit Grund, als Kommentar.
4. Kurz halten: keine festen Wartezeiten, wo `expect log … within` genügt; `press` und
   `hold` bringen ihre Pause mit.
5. Bei Wegen des Tieres keine feste Dauer annehmen (`within 15s`).
   Spielt der Ablauf nebenbei, vorher `cmd minigame result 100`: Spielen verbucht dann ohne Runde
   ([[spec_test#Spielkern und Minispiele getrennt]]). Die Runde selbst prüft man mit `cmd minigame
   run <spiel> seed=<n>` bzw. `minigame demo`.
6. `state <name>` an Stellen setzen, an denen der Kern am Board mit dem SIL übereinstimmen
   muss, nicht bei laufender Spielzeit.
7. Im SIL grün bekommen (`test.ps1 -Usecase <name>`), dann am Board prüfen.
8. Den Katalog in [[spec_test#Katalog]] ergänzen.

## Was in `board` gehört

- **Hinein:** nur, was der SIL nicht prüfen kann (Boot, virtuelle Tasten, echte Zeit,
  Flash über einen Reset, Light Sleep und Wecken, Speicher, Bildtakt) und wenige
  `state`-Vergleiche (Rechenkern, Spielstand nach dem Neustart).
- **Nicht hinein:** Spielverhalten. Das gehört in die übrigen Usecases.
- Kurz halten: Der Lauf soll rund eine Minute dauern; kein Warten, das ein anderer Schritt
  nutzen könnte, das Einschlafen nur einmal am Ende.

## Wenn etwas schiefgeht

- **Build schlägt fehl:** `.\bz.ps1 build //...` zeigt den Fehler.
- **„kein Usecase passt zu …“:** Muster prüfen, mit oder ohne `uc_`.
- **Die Datei lässt sich nicht lesen:** Die Meldung `Datei:Zeile: Grund: Text` nennt die
  Zeile; nur prüfen: `bz run //tools/pcsim:tamasim '--' --check --script <Datei>`.
