---
type: arch
topic: system
status: aktuell
teil_von: arch_spielablauf
---

# Architektur Spielablauf: Spielstand, Aus-Zeit, Grad und Reset

Teil von [[arch_spielablauf]]. Wie das laufende Leben den Neustart übersteht, wie die Aus-Zeit
nachgerechnet wird und wie Grad und Reset verdrahtet sind. Ist-Stand, datumsfrei. Verhalten:
[[spec_state_machine]] und [[spec_state_machine_screens]]; Regeln der Aus-Zeit:
[[konzept_spiel_tag#Wenn das Gerät aus ist]]; das Warum: [[decisions]].

## Spielstand

| Teil | Aufgabe |
|---|---|
| `src/core/game/snapshot.cpp` | `Pet::snapshot()`/`restore()`: alle Felder des Tieres als feste Folge von 32-bit-Wörtern (ohne Zeiger auf Regeln und Zufall, `double` bitgleich) |
| `src/core/console` | `Console::save()`/`restore()` in `SaveData`: Formatversion, Prüfsumme (CRC-32), Flags und Zeitstempel des Gastgebers, Seed, Startuhrzeit, Grad, Zufallsstand, Lebenszähler und der Schnappschuss des Tieres; `restore` kompiliert die Regeln neu und ändert bei einem Fehler nichts |
| `src/hal/storage.*` | `storage::read/write/erase` für kleine Blobs in einem NVS-Namensraum; PC-Fassung `src/hal/pc/storage_pc.cpp` (Speicher bzw. Datei, [[arch_pcsim]]) |
| `src/gameplay.cpp` | NVS-Namensraum `game`: Schlüssel `save` (Spielstand des laufenden Lebens) und `level` (zuletzt gewählter Grad, ein Byte) |

Die Flags des Spielstands tragen außerdem den Merker „Stufenwechsel offen“, die noch gezeigte
Stufe, die Art des Tieres und den Merker „ruht im Krankenzimmer“ (Bit 10,
[[arch_spielablauf#Zimmer des Tieres]]). Nicht gespeichert werden der Faktor der Spieluhr (nach dem Boot `APP_GAME_SPEED`)
und per `set` geänderte Balancing-Parameter: Die Regeln kommen aus den Standardwerten und dem Grad.
Wer `Pet` ein Feld gibt, ergänzt es in `Pet::io` und erhöht `kSaveVersion`; ein Spielstand anderer
Version wird verworfen.

**Speicherpunkte** (Debug-Zeile `game: save <Grund>`, bei Fehlschlag eine Warnung). Ohne Leben wird
nichts geschrieben.

| Grund | Wann |
|---|---|
| `life start`, `life start (console)` | ein Leben beginnt (Tasten bzw. `start`/`reset`) |
| `act` | Aktion mit den Tasten, die gewirkt oder das Tier geweckt hat |
| `command` | nach den Konsolenbefehlen `act`, `set`, `time run`, `time warp`, `time off` |
| `sleep` | vor dem Light Sleep (`enterSleep()`); im Schlaf stehen die Spielminuten |
| `stage` | jeder Stufenwechsel des Kerns |
| `evolution` | ein vorgemerkter Wechsel wird freigegeben (entfällt, wenn `stage` ohnehin folgt) |
| `end` | das Leben ist zu Ende (Geist, Engel) |
| `command save` | `save now` |
| `reboot` | vor dem Befehl `reboot` |

Gelöscht wird der Spielstand beim Reset am Gerät, mit `save erase` und wenn er beim Laden
verworfen wird; `level` bleibt dabei, nur `save erase all` löscht auch den Grad.

## Boot mit Spielstand

`app::boot()` liest den Grad (`gameplay::init`), dann lädt `gameplay::load()` den Spielstand, sobald
die Zeit bekannt ist:

1. Kein Spielstand: `game: load none`, Ei-Auswahl.
2. Defekt oder fremde Version: Warnung `game: load rejected <Grund>` (`size`, `flags`, `bad_magic`,
   `bad_version`, `bad_checksum`, `invalid`, `no_life`), Spielstand gelöscht, Ei-Auswahl.
3. Sonst stellt `Console::restore` das Leben her. Die Aus-Dauer ist `world_time` jetzt minus
   Zeitstempel in ganzen Minuten Echtzeit ([[arch_worldtime]]); ohne `world_time`, ohne Stempel oder
   bei zurückgelaufener Uhr ist sie 0 (Warnung).
4. `Console::catchUp(off, false)` rechnet die Aus-Zeit mit den Schutzregeln (`Pet::restOff`,
   `src/core/game/off_time.cpp`), Log `game: load ok off=<n> min (run <n>) species=… level=… stage=…
   min=… clock=… [ended] [daycare]`.
5. `ui::Machine::restore(Art, in Betreuung)` setzt Zimmer oder Betreuungs-Szene,
   `gameplay::resume()` das Bild, die Häufchen, die Lampe, den Ruheort und die Spieluhr
   (Faktor `APP_GAME_SPEED`); ein vorgemerkter Stufenwechsel wartet weiter.

Ein Absturz oder das Ziehen des Stroms verliert höchstens, was nach dem letzten Speicherpunkt
geschah; diese Spanne zählt als Aus-Zeit.

**Die Aus-Zeit im Kern.** `Console::catchUp(minutes, powered)` ist der eine Weg für nachzureichende
Zeit: `powered = true` rechnet Spielminuten einzeln wie `time run`, `powered = false` rechnet die
Aus-Zeit in Blöcken (höchstens 60 min, enden an Phasengrenzen): Die Spielminute steht, nur der
Uhr-Versatz wächst. Der Konsolenbefehl `time off <dauer>` stellt das nach ([[arch_sim_konsole]]).

## Vorgemerkter Stufenwechsel

`trackStage()` merkt einen Wechsel des Kerns (`game: evolution pending stage=<n> shown=<alt>`), das
Bild bleibt über `pet::lookOf(…, shownStage)` auf der alten Stufe. `app.cpp`
`releaseEvolutionIfDue()` ruft nach jeder Änderung der Anzeige, nach `Hooks::changed` und im Timer
„alive“ `gameplay::releaseEvolution()`, wenn das Zimmer zu sehen und hell ist; das startet das
Overlay (`game: evolution start (hatching|evolution) stage=<n>`) und speichert. Regeln:
[[spec_state_machine#Schlüpfen und Entwicklung]].

## Reset und Grad

Die App hat drei Halte-Erkenner ([[spec_state_machine_screens#Halte-Erkenner]]) und zeigt den
Fortschritt selbst: Während L+R im Zimmer gehalten wird (ab 1 s), legt sie den Reset-Screen über das
Zimmer; in der Frage füttert sie `visu::setResetProgress` mit der Restfrist bzw. der Haltezeit von M
(Schritte von 5 %). Die Maschine bekommt nur die Ereignisse `HoldLRLong`, `HoldM` und `ResetTimeout`
(einmaliger Timer „resetask“, 10 s). Nach dem Reset löscht `gameplay::stopLife()` den Spielstand.

Den Grad hält `ui::Machine` für die Ei-Auswahl und `gameplay` für den Speicher: `M` im Grad-Ring
meldet `difficultyChosen`, die App ruft `gameplay::setChosenLevel()`. Jedes mit den Tasten begonnene
Leben bekommt ihn (`Console::setLevel` vor `begin`); ein geladenes oder per `start stufe=…`
begonnenes Leben behält seinen eigenen. Auf Leicht (`tama::game::kLevelEasy`) nimmt die App die
Betreuung aus dem Aktionsmenü (`setDaycareOffered`).
