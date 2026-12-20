---
type: arch
topic: system
status: aktuell
teil_von: arch_firmware
---

# Architektur Firmware: Log-Zeilen

Teil von [[arch_firmware]].

Alle Zeilen laufen über NexLogMonitor; der debugMonitor speichert sie mit Level und
Board-Zeitstempel (Abfrage: [[howto_build_flash_spielablauf]]).

| Zeile | Wann |
|---|---|
| `heap: …`, `static ram: …` | einmal beim Start |
| `boot: ready in <ms> ms` | einmal, als letzte Zeile des Starts (Vertrag „Boot fertig“) |
| `sys: …` (warn) | nur bei Problemen des NVS: Speicher unbrauchbar und gelöscht, Initialisierung gescheitert, Boot-Zähler nicht verfügbar |
| `display: …` | beim Start (Initialisierung, Heap); `display: sleep pins …` und `display: wake slept_ms=… panel=ok\|failed …` beim Ausschalten und Einschalten des Panels, dazu je `regs`- und `spi3`-Zeilen (`init`, `sleep`, `wake`, `check`); `display: picture on after_wake_ms=<ms>`, wenn das erste Bild nach dem Wecken das Licht eingeschaltet hat; Fehler und Warnungen der HAL bei Bedarf ([[arch_display#Diagnose des dunklen Displays]]) |
| `power: pins after sleep …`, `power: regs after sleep …`, `power: spi after sleep …` | nach jedem Wecken aus dem Light Sleep außer durch den Timer, vor jedem Zugriff auf das Display |
| `disp: <was> pins\|regs\|spi3 …` | der Befehl `disp` und seine Unterbefehle ([[arch_firmware_konsole]]) |
| `time: …` | beim Start (mit `reset=` und `boot_id=`), bei den Abgleichen samt Termin des nächsten, bei Ereignissen der Zeit-Lib und für den Befehl `time world` ([[arch_worldtime#Verdrahtung im Projekt]]) |
| `WLAN: …` | nur während einer Verbindung oder Abfrage ([[arch_wlan]]) |
| `command: …` | Befehle der Firmware (Tasten, `reboot`, `panic`, `wake`; [[arch_firmware_konsole]]) |
| `> ok …`, `> err …`, `#evt <min> <name> …` | die Antwortzeilen und Ereignisse der Spiel-Konsole, je eine Info-Zeile mit dem Wortlaut des Protokolls (`PROTOCOL.md`) |
| `buttons: L=GPIO35 M=GPIO34 R=GPIO39 (poll 10 ms, pressed = LOW)` | einmal beim Start |
| `game: PoC 3 started, screen=<screen> idle=<n> s speed=<f> start=<hh:mm\|local> seed=<n\|hw>` | einmal beim Start des Spielablaufs, mit Ruhezeit, Faktor und den Konstanten für Startuhrzeit und Seed; der Wortlaut „PoC 3“ ist fest (Boot-Zeile, auf die Skripte und Tests warten) und nennt nicht den Stand des Spielablaufs |
| `game: display not ready, visualization not started` (warn) | Display nicht bereit; der Spielablauf läuft ohne Anzeige |
| `game: life start species=<cat\|dog\|owl> seed=<n> clock=<hh:mm> speed=<f>` (mit ` by=console` bei `start`/`reset`) | ein Leben beginnt |
| `game: pet=<ID> (<PET_…>) min=<m> clock=<hh:mm>` | das Bild des Tieres hat sich geändert (Stufe oder Zustand), mit Spielminute und Uhrzeit des Spiels |
| `game: lamp=on\|off min=<m>` | das Licht des Kerns hat gewechselt |
| `game: poo=<n> min=<m>` | die Zahl der liegenden Häufchen hat sich geändert |
| `game: current_room=<name>` | `current_room` hat gewechselt (`playroom`, `kitchen`, `home`, `utility`, `bathroom`, `sickroom`) |
| `game: arrived current_room=<name>` | das Tier ist im Zimmer der Aktion angekommen, die Zeit des Ergebnisses beginnt (ohne laufende Frames sofort) |
| `game: poo to visu=<n> shown_room=<name>` (debug) | die Häufchen-Änderung ging an `visu`; beim Sauber machen erst, wenn `Home` nicht mehr gezeichnet wird |
| `game: speed=<f>` | der Faktor der Spieluhr wurde gestellt (`time speed`) |
| `game: window -> day\|night` | beim Wechsel des Fensters (Tag, Nacht) nach der Uhr des Spiels |
| `game: picture <ID> does not fit the pet` (warn) | Bild-ID und gesetzte Art passen nicht zusammen |
| `game: catch-up <s> s, <n> min -> <ID> (<PET_…>)` | die Nachberechnung beim Wecken (mit Leben), immer |
| `ui: <L\|M\|R> -> <screen>` bzw. `… -> ROOM pet=<ID>` | ein Druck mit Wirkung (Cursor bewegt, Ei gewählt, Status-Ansicht oder Menü geöffnet oder verlassen; R im Zimmer: `ui: R -> ROOM`, das Licht) |
| `ui: life -> <screen> pet=<ID>` | ein Konsolenbefehl hat ein Leben begonnen |
| `ui: M -> <MENU_…> -> <screen>` | M auf einem Menü-Eintrag außer `MENU_BACK`: zurück ins Zimmer; die Aktion folgt als `game: act=…` |
| `game: act=<aktion> done woke=<0\|1> -> <PET_…>` | eine Aktion mit den Tasten hat gewirkt; der Zustand ist das Bild, das folgt (Ergebnis-Bild oder was der Kern zeigt) |
| `game: act=<aktion> refused=<grund> symbol=<symbol>[ woke=1]` | eine Aktion wurde abgelehnt, mit Grund und Symbol (`none`: nur Kopfschütteln oder kein Bild); `woke=1`: sie hat ein schlafendes Tier geweckt (auch eine abgelehnte Fütterung; die abgelehnte Reinigung weckt nicht und zeigt bei schlafendem Tier nichts, `symbol=none`). Aktionen: `look feed cake play bath clean clean_all medicine light_off light_on light_toggle daycare_in daycare_out wake`; Gründe und Symbole: Kopfkommentar in `src/gameplay.h` |
| `game: look` (debug) | ein Tastendruck hat als Blick gezählt (eine Zeile je Druck, nur auf Debug-Ebene) |
| `ui: result -> RESULT`, `ui: result end -> ROOM` | das Ergebnis einer Aktion beginnt (Hinweg) bzw. ist vorbei (Heimweg) |
| `ui: L+R 5s -> <screen> (reset)` | Reset aus dem Geist (oder Engel) zurück zur Ei-Auswahl |
| `ui: idle -> DISPLAY_OFF`, `ui: wake -> <screen>` | Ruhezeit abgelaufen; Wecken |
| `ui: <Ereignis> ignored in <screen>` (debug) | ein Ereignis ohne Wirkung |
| `power: sleep (idle <n> s)` | das Display geht aus, das Gerät schläft |
| `power: wake after <s> s (button\|uart\|timer\|other)` | Wecken, mit der geschlafenen Zeit seit dem Einschlafen und der Ursache |
| `power: … failed: <Fehler>`, `power: light sleep did not start: …` (warn) | ein IDF-Aufruf der Weckquellen bzw. der Schlaf selbst ist gescheitert |
| `alive #<n> visu=off screen=<screen> pet=<ID\|-> [<Spielwerte>] heap=<frei> utc=<UTC> local=<Ortszeit> tq=<quality>` | jede Sekunde, solange die Anzeige nicht läuft (Display ausgefallen) |
| `alive #<n> screen=<screen> pet=<ID\|-> [<Spielwerte>] shown_room=<name> in_transit=<0\|1> frames=<n> max_frame_us=<µs> heap=<frei> utc=<UTC> local=<Ortszeit> tq=<quality>` | jede Sekunde, solange die Anzeige läuft |

`<Spielwerte>` stehen nur, solange ein Leben läuft: `min=<Spielminute> clock=<hh:mm>
speed=<Faktor> hp=<n> satt=<n> fit=<n> spass=<n> hyg=<n> poo=<n> current_room=<name>`.
`shown_room` ist das Zimmer, das `visu` gerade zeichnet, `in_transit` sagt, ob das Tier unterwegs ist.

`<screen>` ist `EGG_CAT`, `EGG_DOG`, `EGG_OWL`, `ROOM`, `STATUS`, `RESULT`, `MENU_PLAY` bis
`MENU_BACK` oder `DISPLAY_OFF`, `<ID>` der Name der
Bild-ID (`CAT_BABY_NORMAL`, [[spec_state_machine#Bild-ID und Übersetzer]]); ohne Tier
steht `-`. In der Sekundenzeile zählt `frames` die Takte der letzten Sekunde, in
denen `visu::tick` Pixel gesendet hat, und `max_frame_us` ist der längste Takt
(Zeichnen und Senden). Danach setzt die Zeile beide Werte zurück.
`utc`, `local` und `tq` (Qualität der Zeit: `rtc`, `ntp`, `retained`, `none`) kommen aus
der Zeit-Lib; ohne Weltzeit stehen `-` statt der Zeiten.
