---
type: arch
topic: system
status: aktuell
teil_von: arch_firmware
---

# Architektur Firmware: Konsole

Teil von [[arch_firmware]].

Die Firmware nimmt Befehle von der seriellen Schnittstelle an (Terminal oder
`dbgmon send`). Der Timer „serial“ (`src/commands.*`, alle 50 ms) liest die
vorliegenden Zeichen und füttert damit den Zeilenleser `cmdline::LineReader`
(`src/core/cmdline`, plattformneutral, ohne Heap). Jede fertige Zeile setzt die Ruhezeit
zurück (`app::noteActivity`) und geht **zuerst an die Spiel-Konsole**
(`gameplay::execute` → `tama::console::Console`, Protokoll `src/core/console/PROTOCOL.md`).
Die Konsole zerlegt die Zeile selbst, führt ihre Befehle aus (Spiel, Werte, Aktionen, Spielzeit)
und gibt, was sie nicht kennt, an den Gastgeber `commands::host()` (`Host::command`). Jede
Antwortzeile der Konsole (`> ok …`, `> err …`, Ereignisse `#evt …`) schreibt die Firmware als
Info-Zeile ins Log; die Ereignisse sind am Gerät von Anfang an an.

- **Zeilenleser:** CR, LF, CR LF und LF CR sind **ein** Zeilenende, auch wenn die beiden
  Zeichen in verschiedenen Abfragen ankommen (der Leser merkt sich das letzte
  Zeilenende). Backspace (0x08, 0x7F) löscht das letzte Zeichen, andere Steuerzeichen
  fallen weg. Eine Zeile hat höchstens 95 Zeichen (`kMaxLine` 96 mit Abschluss); eine
  längere wird abgeschnitten (`command: line too long, cut`). Modus `kCommand`:
  eine leere Zeile ist kein Ereignis, Leerzeichen an den Rändern entfallen; Modus
  `kPrompt` (für die Abfrage der WLAN-Zugangsdaten, [[arch_wlan#Serielle Abfrage]]):
  eine leere Zeile ist eine Antwort, Leerzeichen bleiben. `wipe()` überschreibt den
  Puffer.
- **Befehle der Konsole** (Auswahl; vollständig: `help` am Gerät und `PROTOCOL.md`): `start`,
  `reset`, `get`, `set`, `act <aktion>` (Pflege über die Konsole, derselbe Weg wie die Tasten
  (`Console::act`), wirkt auf Werte und Bild),
  `time` (Spielzeit der Konsole), `time run <dauer>`, `time warp <dauer>` (Spielminuten ohne
  Wartezeit; `esp_time` und `world_time` bleiben unberührt), `time off <dauer>` (Aus-Zeit nachstellen,
  [[arch_spielablauf_speicher#Boot mit Spielstand]]), `fmt`, `evt`, `state`, `info`,
  `help`. Verglichen wird mit Groß- und Kleinschreibung.
- **Befehle der Firmware** (`FirmwareHost`, nur am Gerät; `help` hängt sie an den Block der
  Konsole):

| Befehl | Wirkung |
|---|---|
| `time world` | zeigt `world_time`, `local_time`, `quality`, RTC und letzten Abgleich ([[spec_worldtime#Konsolenbefehle]]) |
| `time ntp` | stellt den RTC per NTP, mit Abfrage der WLAN-Zugangsdaten, wenn nötig ([[spec_worldtime#Konsolenbefehle]]) |
| `time speed [n]` | Spielgeschwindigkeit 0 bis 1440 (0 hält die Spielzeit an, 1 ist Echtzeit); ohne `n` wird sie angezeigt; Antwort `> ok speed=<n>`, Log `game: speed=<n>` ([[arch_spielablauf#Spielzeit]]) |
| `room [playroom\|kitchen\|home\|utility\|bathroom\|sickroom\|auto]` | Debug: zeigt das Tier in einem Zimmer, unabhängig vom Spiel (Wege zwischen den Zimmern testen). Das gesetzte Zimmer überdeckt `current_room` bis `room auto`; ein Ergebnis des Spiels wartet dann auf keinen Weg. Antwort `> ok room=<name\|auto> current_room=<Spiel> shown=<gezeichnet> in_transit=<0\|1>`; ohne Argument nur die Antwort |
| `disp [bl 0\|1 \| fill w\|k\|r\|g\|b \| reinit \| oe \| spi]` | Display-Diagnose ([[arch_display#Diagnose des dunklen Displays]]). Ohne Argument: Pins, Pad-Register und SPI3-Zustand als `disp: …`-Zeilen, Antwort `disp ready=<0\|1> asleep=<0\|1>`. `bl 0\|1`: Licht aus/an, mit den Pin-Pegeln. `fill w\|k\|r\|g\|b`: ganze Fläche weiß, schwarz, rot, grün, blau durch den rohen Streifen-Pfad (ohne LUXEL). `reinit`: Hardware-Reset, Neuaufbau, schwarz, Licht an, danach das ganze Bild neu. `oe`: Licht-Pad wieder als gewöhnlicher Ausgang. `spi`: SCK/MOSI-Pads zurück auf die Register nach `init()`, Antwort `disp spi changed=<n>`. `fill` und `reinit` brauchen ein waches Display; der Befehl weckt nichts über das hinaus, was jede serielle Zeile weckt |
| `save now \| erase \| erase all` | Spielstand jetzt schreiben bzw. löschen (das laufende Leben geht weiter; `erase`: der nächste Boot beginnt bei der Ei-Auswahl; `erase all` löscht zusätzlich den gespeicherten Grad); Antwort `> ok save now` / `> ok save erase` / `> ok save erase all`, sonst `> err save: …` |
| `alive on \| off` | die Sekundenzeile `alive` ein- oder ausschalten, bis zum Neustart ([[arch_firmware_log]]); Antwort `> ok alive on` / `> ok alive off` |
| `health` | schreibt die Zeile `health: …` des laufenden Fensters sofort und beginnt ein neues; Antwort `> ok health` |
| `reboot` | speichert den Spielstand, dann Software-Reset (`esp_restart`) nach dem Leeren der seriellen Ausgabe |
| `panic` | absichtlicher Absturz (`abort()`), mit Warnung im Log |
| `>L`, `>M`, `>R` | virtueller Tastendruck (`command: press R`), derselbe Weg wie eine echte Taste ([[arch_firmware#Tasten]]) |
| `>L+R 5s`, `>M 6s` | virtuelles Halten (`command: hold L+R 5000 ms`); Syntax: [[spec_state_machine_screens#Virtuelle Tasten]] |
| `B_L`, `B_M`, `B_R`, `B_LR [ms]`, `btn <L\|M\|R\|LR> [ms]` | Taste der Konsole: bis 500 ms ein Druck, länger ein Halten, über denselben Weg |
| `wake` | tut nichts (Debug-Zeile `command: wake (no action: …)`, Antwort `> ok wake`): Die Zeile selbst weckt das Gerät aus dem Light Sleep; ihre ersten Zeichen gehen dabei verloren, danach folgen die echten Befehle ([[arch_spielablauf#Ruhezustand und Light Sleep]]) |
| `minigame run\|demo [spiel] [seed=<n>]` | Runde eines Minispiels (`demo`: es spielt selbst); ohne Spiel eins aus der Liste, ohne Seed ein zufälliger. Geht auch ohne Tier und verbucht nichts. Antwort `> ok minigame run\|demo game=<id> seed=<n>`; abgelehnt: `> err minigame: unbekanntes Spiel`, `Display nicht bereit`, `Display ist aus`, `Minispiel laeuft`, `Spielen laeuft` ([[arch_minigame]]) |
| `minigame stop` | laufende Runde abbrechen; `> ok minigame stop`, ohne Runde `> err minigame: kein Minispiel laeuft` |
| `minigame boxes on\|off` | Trefferboxen über der Bühne zeigen, auch außerhalb einer Runde, bis zur nächsten Änderung; `> ok minigame boxes on\|off`, ohne Display `> err minigame: Display nicht bereit` |
| `minigame result [<0-100>\|real]` | Spielen über das Menü verbucht ohne Runde mit diesem Ergebnis bzw. wieder mit Runde (`real`); ohne Argument nur anzeigen; bis zum Neustart. Antwort `> ok minigame result=<n>\|real` |

Ein falscher Aufruf von `minigame` antwortet mit
`> err minigame: Aufruf minigame run|demo [spiel] [seed=n] | stop | boxes on|off | result [0-100|real]`.

Zeilen, die mit `>` beginnen, gehen im Gastgeber an den Tastenbefehl-Parser
(`input::parseButtonCommand`); ein Syntaxfehler antwortet `> err button: Aufruf >L | >M | >R | >L+R 5s`.

**Während einer Runde** läuft der Timer „serial“ nicht; die Runde liest selbst
(`commands::pollSerial()`). Ausgeführt werden nur die virtuellen Tasten (`>…` und
`B_L`, `B_M`, `B_R`, `B_LR`), `minigame stop`, `minigame boxes on|off` sowie leere
Zeilen und Kommentare (`#`). Alles andere antwortet `> err <befehl>: Minispiel
laeuft` (`<befehl>` ist das erste Wort, wenn es ein bekannter Befehl ist, sonst
`command`) und wird weder ausgeführt noch an die Spiel-Konsole gegeben.

**Weck-Schonfrist:** Hat die serielle Eingabe das Gerät geweckt, ruft die App
`commands::noteUartWake()`: Der Zeilenleser verwirft eine halbe Zeile, und 200 ms lang
bekommt eine unlesbare Zeile (der abgeschnittene Rest der weckenden Zeile) zusätzlich eine
Debug-Zeile (`command: unknown line … probably cut`, `command: unreadable button command …`).

`reboot` und `panic` lösen Resets aus, um zu prüfen, was sie überstehen (z. B. die
Zeit, [[arch_worldtime]]). Ein unbekannter Befehl antwortet **ohne Inhalt**
(`> err command: unbekannt (<n> Zeichen)`, eine Info-Zeile, keine Warnung); ein versehentlich als
Befehl eingegebenes Passwort steht so weder im Log noch bleibt es im Speicher: Der
Puffer des Zeilenlesers und die Kopie der Konsole werden nach jedem Befehl überschrieben.
