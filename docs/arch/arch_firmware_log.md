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
| `> err <befehl>: Minispiel laeuft` | ein Befehl während einer Runde, der dort nicht erlaubt ist ([[arch_firmware_konsole]]) |
| `> ok …`, `> err …`, `#evt <min> <name> …` | die Antwortzeilen und Ereignisse der Spiel-Konsole, je eine Info-Zeile mit dem Wortlaut des Protokolls (`PROTOCOL.md`) |
| `buttons: L=GPIO35 M=GPIO34 R=GPIO39 (poll 10 ms, pressed = LOW)` | einmal beim Start |
| `buttons: esp_timer_create failed: <Fehler>`, `buttons: esp_timer_start_periodic failed: <Fehler>` (error) | der Timer der schnellen Tasten ließ sich nicht anlegen oder starten; die Runde tastet selbst ab |
| `minigame: start game=<id> seed=<n> mode=run\|demo\|play` | eine Runde beginnt (Titelbild); `play`: über den Menü-Eintrag Spielen ([[arch_minigame]]) |
| `minigame: play` | das Titelbild ist vorbei, das Spiel läuft |
| `minigame: hit hits=<n>` (debug) | ein Treffer |
| `minigame: result game=<id> seed=<n> score=<0-100> survived_ms=<ms> hits=<n> stars=<1-3>` | mit dem Wechsel zu den Sternen |
| `minigame: end reason=done\|stop frames=<n> fps_x10=<n> avg_us=<n> max_us=<n> min_heap=<n>` | die Runde ist vorbei (`stop`: abgebrochen). `frames`, `fps_x10`, `avg_us`, `max_us` gelten der Spielphase (Zeit für Bühne zeichnen und senden je Bild; ohne Spielphase 0, `fps_x10` auch unter 1 s 0); `min_heap` ist der kleinste freie Heap der ganzen Runde (im Simulator 0) |
| `minigame: game=<id> cannot be created` (error) | das Spiel passt nicht in den Speicher der Sitzung; es gibt keine Runde |
| `game: play begin woke=<0\|1>` | M auf Spielen ist erlaubt, das Tier geht in den Playroom (`woke=1`: es wurde geweckt) |
| `game: play skill=<0-100>` | die Runde wird verbucht; danach `game: act=play done …` |
| `game: play catch-up min=<n>` | die während der Runde fälligen Spielminuten werden nachgerechnet (nur wenn mehr als 0) |
| `game: play cancelled <stop\|display off>` | die Aktion wird ohne Wertung verworfen |
| `game: started, screen=<screen> idle=<n> s speed=<f> start=<hh:mm\|local> seed=<n\|hw>` | einmal beim Start des Spielablaufs, mit Ruhezeit, Faktor und den Konstanten für Startuhrzeit und Seed |
| `game: display not ready, visualization not started` (warn) | Display nicht bereit; der Spielablauf läuft ohne Anzeige |
| `game: life start species=<cat\|dog\|owl> seed=<n> clock=<hh:mm> speed=<f>` (mit ` by=console` bei `start`/`reset`) | ein Leben beginnt |
| `game: level=<n> (stored\|default)`, `game: level=<n> chosen` | beim Start gelesener bzw. im Grad-Ring gewählter Grad (0 Normal, 1 Schwer, 2 Ultra, 4 Leicht); Warnungen bei ungültigem oder nicht geschriebenem Wert |
| `game: save <Grund> min=<m> stamp=<UTC>` (debug), `game: save failed (<Grund>)` (warn) | der Spielstand wurde geschrieben ([[arch_spielablauf_speicher#Spielstand]]) |
| `game: save erased (<Grund>)`, `game: save erase failed (<Grund>)` (warn) | Spielstand gelöscht (`reset`, `command save`, `rejected`) |
| `game: load none`, `game: load ok off=<n> min (run <n>) species=… level=… stage=… min=… clock=…[ ended][ daycare]`, `game: load rejected <Grund>` (warn) | Laden beim Boot; dazu Warnungen, wenn die Aus-Dauer unbekannt ist |
| `game: resume pet=<ID> (<PET_…>) speed=<f>` | das geladene Leben läuft weiter |
| `game: evolution pending stage=<n> shown=<alt>`, `game: evolution start (hatching\|evolution) stage=<n>`, `game: evolution pending dropped (end of life)` | vorgemerkter Stufenwechsel |
| `game: pet=<ID> (<PET_…>) min=<m> clock=<hh:mm>` | das Bild des Tieres hat sich geändert (Stufe oder Zustand), mit Spielminute und Uhrzeit des Spiels |
| `game: lamp=on\|off min=<m>` | das Licht des Kerns hat gewechselt |
| `game: poo=<n> min=<m>` | die Zahl der liegenden Häufchen hat sich geändert |
| `game: current_room=<name>` | `current_room` hat gewechselt (`playroom`, `kitchen`, `home`, `utility`, `bathroom`, `sickroom`) |
| `game: arrived current_room=<name>` | das Tier ist im Zimmer der Aktion angekommen, die Zeit des Ergebnisses beginnt (ohne laufende Frames sofort) |
| `game: poo to visu=<n> shown_room=<name>` (debug) | die Häufchen-Änderung ging an `visu`; beim Sauber machen erst, wenn kein Zimmer mit Häufchen (`Home`, `Sickroom`) mehr gezeichnet wird |
| `game: speed=<f>` | der Faktor der Spieluhr wurde gestellt (`time speed`) |
| `game: window -> day\|night` | beim Wechsel des Fensters (Tag, Nacht) nach der Uhr des Spiels |
| `game: picture <ID> does not fit the pet` (warn) | Bild-ID und gesetzte Art passen nicht zusammen |
| `game: picture <ID> not reported done within 10000 ms, overlay ended` (warn) | der Wächter von Schlüpfen oder Entwicklung hat angeschlagen: `visu` hat das Bild nicht als fertig gemeldet ([[arch_spielablauf#Schlüpfen und Entwicklung]]) |
| `game: food=cake\|meal` (debug) | die App hat `visu` das Futter im Napf gesetzt (nur bei einer Änderung) |
| `game: showMenu <menü> cursor <n> refused` (warn) | `visu::showMenu` hat einen gültigen Cursor abgelehnt |
| `game: daycare=in\|out by=buttons\|console\|max` | das Tier ist in die Betreuung gegangen bzw. zurück; `by` sagt, wer es ausgelöst hat: die Tasten, ein Konsolenbefehl `act` oder der Minuten-Schritt (Höchstdauer, auch bei Nachrechnen und `time warp`) |
| `game: daycare info=wrong_code\|too_short return_in=<hh:mm>` | die Restzeit-Box startet: falscher Druck bzw. richtiger Code vor der Mindestdauer; `return_in` ist die Spielzeit bis zur Heimkehr |
| `game: catch-up <s> s, <n> min -> <ID> (<PET_…>)` | die Nachberechnung beim Wecken (mit Leben), immer |
| `ui: <L\|M\|R> -> <screen>` bzw. `… -> ROOM pet=<ID>` | ein Druck mit Wirkung (Cursor bewegt, Ei gewählt, Status-Ansicht oder Menü geöffnet oder verlassen; R im Zimmer: `ui: R -> ROOM`, das Licht) |
| `ui: life -> <screen> pet=<ID>` | ein Konsolenbefehl hat ein Leben begonnen |
| `ui: M -> <MENU_…> -> <screen>` | M auf einem Menü-Eintrag, der eine Aktion auslöst (nicht `MENU_FEED`, `MENU_DAYCARE`, `MENU_BACK`): zurück ins Zimmer; die Aktion folgt als `game: act=…` |
| `ui: M -> MENU_FOOD_MEAL\|MENU_FOOD_CAKE -> ROOM` | M auf Mahlzeit oder Kuchen im Futter-Menü; `game: act=feed …` bzw. `game: act=cake …` folgt |
| `ui: M -> MENU_CONFIRM_YES -> ROOM` | M auf „Ja“ der Rückfrage; `game: act=daycare_in done …` folgt |
| `ui: daycare in -> DAYCARE`, `ui: daycare out -> ROOM` | der Spielkern hat die Betreuung gewechselt (Abgabe bzw. Abholen oder Höchstdauer), die Maschine zieht nach |
| `ui: <L\|M\|R> -> DAYCARE code=<n>/3` | ein Schritt des Sperrcodes; der vollständige Code `code=3/3 pickup`, der erste falsche Druck `code=0/3 wrong` |
| `ui: <L\|M\|R\|L+R> ignored (door walk)` (debug) | ein Druck im Weg durch die Tür: zählt als Blick, erreicht die Maschine nicht |
| `game: act=<aktion> done woke=<0\|1> -> <PET_…>` | eine Aktion mit den Tasten hat gewirkt; der Zustand ist das Bild, das folgt (Ergebnis-Bild oder was der Kern zeigt) |
| `game: act=<aktion> refused=<grund> symbol=<symbol>[ woke=1]` | eine Aktion wurde abgelehnt, mit Grund und Symbol (`none`: nur Kopfschütteln oder kein Bild); `woke=1`: sie hat ein schlafendes Tier geweckt (auch eine abgelehnte Fütterung; die abgelehnte Reinigung weckt nicht und zeigt bei schlafendem Tier nichts, `symbol=none`). Aktionen: `look feed cake play bath clean clean_all medicine light_off light_on light_toggle daycare_in daycare_out wake`; Gründe und Symbole: Kopfkommentar in `src/gameplay.h` |
| `game: symbol=<symbol>` (debug) | das gezeigte Symbol einer Ablehnung hat gewechselt, ab der Ankunft des Tieres; `symbol=none`, wenn es geht |
| `game: level erased (<Grund>)`, `game: level erase failed (<Grund>)` (warn) | der gespeicherte Grad wurde gelöscht (`save erase all`) |
| `game: look` (debug) | ein Tastendruck hat als Blick gezählt (eine Zeile je Druck, nur auf Debug-Ebene) |
| `ui: result -> RESULT`, `ui: result end -> ROOM` | das Ergebnis einer Aktion beginnt (Hinweg) bzw. ist vorbei (Rückweg) |
| `ui: L+R 5s -> DIFF_<grad>` | der Grad-Ring öffnet (am Eulen-Ei) |
| `ui: difficulty <easy\|normal\|hard\|ultra>` | im Grad-Ring gewählt |
| `ui: reset hold`, `ui: reset confirm`, `ui: M 6s -> EGG_CAT (reset)`, `ui: reset done` | Reset: Halten (ab 1 s), Frage, ausgeführt |
| `ui: reset cancelled <released\|blocked\|timeout\|button\|idle\|life\|daycare>` | die Reset-Frage bzw. das Halten ist abgebrochen |
| `ui: reset progress <phase> <n>%` (debug) | Fortschritt ging an `visu` |
| `ui: idle -> DISPLAY_OFF`, `ui: wake -> <screen>` | Ruhezeit abgelaufen; Wecken |
| `ui: <Ereignis> ignored in <screen>` (debug) | ein Ereignis ohne Wirkung |
| `power: sleep (idle <n> s)` | das Display geht aus, das Gerät schläft |
| `power: wake after <s> s (button\|uart\|timer\|other)` | Wecken, mit der geschlafenen Zeit seit dem Einschlafen und der Ursache |
| `power: … failed: <Fehler>`, `power: light sleep did not start: …` (warn) | ein IDF-Aufruf der Weckquellen bzw. der Schlaf selbst ist gescheitert |
| `health: span=<s> s awake=<s> s frames=<n> max_frame_us=<µs> min_heap=<Byte> screen=<screen>` | je Minute wacher Zeit und auf den Befehl `health`, immer an: gesendete Bilder, längster Bildtakt und kleinster freier Heap der Sekunden-Proben (im Simulator 0) seit der letzten Zeile; `span` enthält die geschlafene Zeit, `awake` nicht |
| `alive #<n> visu=off screen=<screen> pet=<ID\|-> [<Spielwerte>] heap=<frei> utc=<UTC> local=<Ortszeit> tq=<quality> daycare=<0\|1>` | jede Sekunde, solange die Anzeige nicht läuft (Display ausgefallen); nur wenn die Zeile an ist |
| `alive #<n> screen=<screen> pet=<ID\|-> [<Spielwerte>] shown_room=<name> in_transit=<0\|1> frames=<n> max_frame_us=<µs> heap=<frei> utc=<UTC> local=<Ortszeit> tq=<quality> daycare=<0\|1>` | jede Sekunde, solange die Anzeige läuft; nur wenn die Zeile an ist |

Die Zeile `alive` ist nach dem Boot aus (`APP_ALIVE_LOG`, `h/app_config.h`); der Befehl
`alive on|off` schaltet sie bis zum Neustart ([[arch_firmware_konsole]]).

`<Spielwerte>` stehen nur, solange ein Leben läuft: `min=<Spielminute> clock=<hh:mm>
speed=<Faktor> hp=<n> satt=<n> fit=<n> spass=<n> hyg=<n> poo=<n> current_room=<name>`.
`shown_room` ist das Zimmer, das `visu` gerade zeichnet, `in_transit` sagt, ob das Tier unterwegs ist
(auch durch die Tür). `daycare=1` heißt: Das Tier ist in der Betreuung; das Feld steht immer am Zeilenende.

`<screen>` ist `EGG_CAT`, `EGG_DOG`, `EGG_OWL`, `ROOM`, `STATUS`, `RESULT`, `DAYCARE`, `MENU_PLAY` bis
`MENU_BACK` (Aktionsmenü), `MENU_FOOD_MEAL`, `MENU_FOOD_CAKE`, `MENU_FOOD_BACK` (Futter-Menü),
`MENU_CONFIRM_NO`, `MENU_CONFIRM_YES` (Rückfrage), `DIFF_EASY` bis `DIFF_ULTRA` und `DIFF_BACK` (Grad-Ring),
`RESET_CONFIRM` oder `DISPLAY_OFF`, `<ID>` der Name der
Bild-ID (`CAT_BABY_NORMAL`, [[spec_state_machine#Bild-ID und Übersetzer]]); ohne Tier
steht `-`. In der Sekundenzeile zählt `frames` die Takte der letzten Sekunde, in
denen `visu::tick` Pixel gesendet hat, und `max_frame_us` ist der längste Takt
(Zeichnen und Senden). Danach setzt die Zeile beide Werte zurück.
`utc`, `local` und `tq` (Qualität der Zeit: `rtc`, `ntp`, `retained`, `none`) kommen aus
der Zeit-Lib; ohne Weltzeit stehen `-` statt der Zeiten.
