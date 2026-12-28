---
type: spec
topic: spiel
status: aktuell
---

# Spec: Pflege-Simulator (Programm, Parameter-Schema, lokaler Server)

Die verbindlichen Schnittstellen des Simulators: der Aufruf von
`pflege_sim.exe` und sein JSON, das Parameter-Schema und der lokale Server, der
die HTML-Seite mit dem Programm verbindet. Präsens, datumsfrei. Aufbau und
Zusammenspiel der Teile: [[arch_sim]]; Bedienung: [[howto_pflege_sim]]; das
YAML-Format der Konfiguration (Schlüssel, Werte, Laden und Speichern):
[[spec_pflege_sim]]; das Warum: [[decisions]].

## Kommandozeile

```text
pflege_sim [--config <datei|->] [--runs N] [--seed S] [--level <stufe>]
           [--profile <name>] [--set <pfad>=<wert>]... [--json <datei|->]
           [--no-trace] [--agg] [--progress] [--quiet] [--console] [--help]
```

Gebaut wird mit `bz build //tools/sim:pflege_sim`, gestartet mit
`bz run //tools/sim:pflege_sim '--' <Optionen>`.

| Option | Wirkung |
|---|---|
| `--config <datei\|->` | Konfiguration lesen; `-` ist stdin. Ohne Option gelten die Standardwerte. |
| `--runs <n>` | Leben je Profil (`simulation.laeufe`) |
| `--seed <n>` | Startwert (`simulation.seed`) |
| `--level <stufe>` | `0` bis `4` bzw. `leicht` (4), `normal` (0), `schwer` (1), `ultra` (2), `alle` (3) (`schwierigkeit.stufe`) |
| `--profile <name>` | nur dieses Profil (`aktiv`, `normal`, `faul`); mehrfach oder mit Komma getrennt |
| `--set <pfad>=<wert>` | einen Parameter setzen; Pfad ist der YAML-Pfad des Schemas (z. B. `hp.erholung`), der Wert wird als YAML-Skalar gelesen |
| `--json <datei\|->` | Ergebnis als JSON in eine Datei bzw. auf stdout (`-`) |
| `--no-trace` | ohne Beispiel-Läufe (`traces` bleibt leer) |
| `--agg` | je Profil das Rohdaten-Aggregat (`agg`) ins JSON |
| `--progress` | Fortschritt auf stderr |
| `--quiet` | keine Text-Zusammenfassung |
| `--console` | statt der Läufe das Konsolen-Protokoll auf stdin/stdout sprechen ([[#Konsolen-Protokoll]]) |

- **Format der Konfiguration:** JSON, wenn der Dateiname auf `.json` endet oder
  der Text (nach BOM und Leerraum) mit `{` oder `[` beginnt, sonst YAML im
  Format von [[spec_pflege_sim]].
- **Reihenfolge:** erst die Datei, dann überschreiben `--runs`, `--seed`,
  `--level` und `--set` in der Reihenfolge der Kommandozeile. Alle Werte
  durchlaufen dieselbe Prüfung (Klemmen, Runden, Meldungen,
  [[spec_pflege_sim#Laden]]). Ohne `--config` meldet das Programm die
  fehlenden Schlüssel nicht.
- **JSON-Konfiguration:** Zahlen für Uhrzeiten werden nach der Regel in
  [[spec_pflege_sim#Werte]] gedeutet (H.MM, ganze Zahl ab 24 als Minuten) und
  mit Hinweis gemeldet; eindeutig ist nur der String `"HH:MM"`. Der lokale
  Server reicht darum YAML-Text durch.
- **Ausgabe:** Text-Zusammenfassung auf stdout (nicht bei `--quiet` und nicht
  bei `--json -`, dort trägt stdout das JSON), Meldungen auf stderr als
  `Fehler: …` und `Hinweis: …`.
- **Fortschritt:** `--progress` schreibt bei jeder Änderung `\r<n> %` (0 bis
  100) auf stderr.
- **Beispiel-Läufe** (`traces`) entstehen nur mit `--json` und ohne
  `--no-trace`.
- **Schreiben von YAML** gibt es nicht; das Speichern einer Konfiguration
  übernimmt die HTML-Seite.

### Exit-Codes

| Code | Bedeutung |
|---|---|
| 0 | Lauf fertig |
| 1 | Aufruf- bzw. Lesefehler: unbekannte Option, fehlender Wert, `--set` ohne `=`, unbekanntes Profil, Datei nicht lesbar bzw. nicht schreibbar |
| 2 | Fehler in der Konfiguration: Fehler des Parsers (JSON, YAML), nicht lesbarer `--set`-Wert; mit `--json` steht das JSON mit `errors` trotzdem in der Ausgabe |

Andere Codes liefert das Programm nicht. Mit `--console` endet es mit 0, wenn
stdin zu Ende ist.

## JSON-Ausgabe

Oberste Ebene (`format` ist immer `pflege_sim`):

| Schlüssel | Inhalt |
|---|---|
| `format`, `version` | `"pflege_sim"` und `1` |
| `config` | die normalisierte Konfiguration als Objekt (Schema-Reihenfolge, Uhrzeiten als Minuten) |
| `errors`, `warnings` | Meldungen als Textlisten |
| `levels` | die gerechneten Stufen als Zahlen (`schwierigkeit.stufe`: `0`, `1`, `2`, `4`), bei „Alle“ in der Reihenfolge Leicht, Normal, Schwer, Ultra |
| `profiles` | die gerechneten Profile (`aktiv`, `normal`, `faul`) |
| `byLevel` | `{ "<stufe>": { "<profil>": { summary, traces, agg? } } }` |
| `comparison` | bei Stufe „Alle“ der Vergleich (`{ levels: [{ stufe, profiles, factors }] }`), sonst `null` |
| `hashes` | `{ "<stufe>": "<hash>" }` über die Kennzahlen aller drei Profile einer Stufe; fehlt für Stufen, in denen nicht alle Profile gerechnet wurden |
| `ms` | Rechenzeit in Millisekunden |

Je Stufe und Profil:

- **`summary`:** die Kennzahlen (u. a. `runs`, `deaths`, `angels`, `deathRate`,
  `angelRate`, `lifeDays`, `minPerDay`, `looksPerDay`, `eventsPerDay`,
  `openMinPerDay`, `meanWait`, `deathLightNightRate`); der Umfang ist durch
  `summarize()` in [`tools/sim/sim.cpp`](../../tools/sim/sim.cpp) festgelegt.
- **`traces`:** `{ first, death, deathRun }`. `first` ist der erste Lauf,
  `death` der erste Lauf mit Tod (oder `null`), `deathRun` dessen Nummer
  (`-1` ohne Tod). Ein Trace trägt `len`, `startMin`, `startDow`, `ends`,
  die Wertereihen `satt`, `fit`, `spass`, `hyg`, `hp`, den Zustand `state`
  je Minute, `acts`, `poops`, `poopPlans`, `nights`, `morning`, das Ende
  (`end`: `engel` oder `tod`), `cause` und `stage`.
- **Float32:** die Wertereihen eines Traces sind float32-Werte in kürzester
  Darstellung.
- **`agg`:** das Rohdaten-Aggregat (nur mit `--agg`): Summen über alle Leben des
  Profils. Neben den Gesamtzählern (u. a. `alive`, `events`, `looks`, `kidAct`,
  `deathStage`, `deathCause`) trägt es je Altersstufe Zähler als Liste von 6
  Listen (erster Index: Stufe 0 Ei, 1 Baby bis 5 Alt):

  | Feld | Form | Inhalt (Spalten) |
  |---|---|---|
  | `actStage` | 6×10 | Anzahl Aktionen: Füttern, Spielen (je Runde), Baden, Sauber machen (je Häufchen), Medizin, Licht schalten (an und aus), Abgabe in die Betreuung, Blick ohne Aktion, Kuchen, Abholung |
  | `eventsKindStage` | 6×5 | Bedarfs-Ereignisse je Art: Hunger, Langeweile, Hygiene, Häufchen, Krank |
  | `defMinStage` | 6×5 | Minuten mit aktivem Mangel je Ursache: Verhungern, Müdigkeit, Langeweile, Häufchen, Schmutz (auch in Betreuung und Schonzeit-Schlaf, wo der Mangel keine HP kostet); bei Satt, Spaß und Hygiene starke und mittlere Zone |
  | `defStrongMinStage` | 6×5 | davon Minuten in der starken Zone; dieselben Spalten, Müdigkeit und Häufchen haben keine Zonen (Spalten 1 und 3 immer 0) |
  | `poopStage` | 6×4 | Ausgang der Häufchen-Uhr: erschienen, wartet auf die nächste Mahlzeit, verfallen (in der Betreuung), übersprungen (Obergrenze erreicht) |
  | `illnessStage` | 6 | Zufallskrankheiten |
  | `wokeStage` | 6 | schlafendes Tier durch eine Aktion geweckt |
  | `modeStage` | 6×5 | Minuten je Zustand am Minutenende: wach, Nachtschlaf, Nickerchen, Betreuung, Ei |
  | `napStartStage` | 6 | begonnene Nickerchen |
  | `nightStartStage` | 6 | begonnene Nachtschlaf-Phasen (auch aus dem Nickerchen) |

  Die genaue Bedeutung jeder Spalte steht in [`tools/sim/sim.h`](../../tools/sim/sim.h).

Gleiche Konfiguration und gleicher Seed liefern dieselben Zahlen und Hashes,
auch zwischen PC und Firmware-Regelwerk ([[arch_sim#Gleiche Zahlen]]).

## Parameter-Schema

Quelle der Wahrheit für alle Parameter ist
[`tools/sim/schema/params.json`](../../tools/sim/schema/params.json). Der Generator
[`gen_schema.py`](../../tools/sim/schema/gen_schema.py) (nur Python-Standardbibliothek)
erzeugt daraus drei Dateien; die Bazel-Regel `sim_schema_gen` ruft ihn auf
([[arch_build_host#Parameter-Schema erzeugen]]).

### Aufbau von `params.json`

| Schlüssel | Inhalt |
|---|---|
| `version` | Format des Schemas (`1`) |
| `labels` | Beschriftungen der Auswertung (Wochentage, Tagesabschnitte, Altersstufen, Aktionen, Todesursachen, Bedarfe, Zustände) und `stage_help`, die Erklärung der Spalten der Altersstufen |
| `levels` | die Schwierigkeitsstufen: `list` in Anzeige- und Rechen-Reihenfolge (`key`, `label`, `number` = Wert von `schwierigkeit.stufe`, `legacy` = Bezugswert für den nicht mehr gültigen Schlüssel `simulation.schwierigkeit`, [[spec_pflege_sim#Laden]], bzw. `null`) und `all` (`number`, `label` der Auswahl „Alle“) |
| `profiles` | Schlüssel und Beschreibung der Kinder-Profile |
| `targets` | welche Wurzel-Schlüssel in `Balance` (Spiellogik, Firmware) und welche in `SimParams` (nur Simulator) landen |
| `ctypes` | C++-Typnamen für gleich gebaute Unterbäume (`*` steht für einen beliebigen Schlüssel) |
| `order_chains` | Ketten, in denen die Werte aufsteigend geordnet bleiben |
| `window_rules` | ein Parameter wird in ein Zeitfenster aus zwei anderen geklemmt |
| `groups` | die Gruppen der Regler |

Eine Gruppe trägt `id`, `tab`, `title`, `help`, `yaml` (Schlüsselpfad der Gruppe,
oder `null`), `profile` und `params`. Ein Parameter trägt `path` (YAML-Pfad),
`label`, `def` (Standard), `min`, `max`, `step`, `unit`, `type` und `help`;
optional `choices` und `sub`. Der `type` ist `num`, `time`, `weekday`, `choice`
oder `text`.

Der Generator prüft: jeder Pfad kommt nur einmal vor, jeder Pfadteil ist ein
gültiger C++-Name (`[a-z_][a-z0-9_]*`, kein Schlüsselwort), der Typ ist bekannt,
Standard, Grenzen und Schritt sind Zahlen (bei `text` ist der Standard ein
String). In `levels` sind die Schlüssel eindeutig, `legacy` ist angegeben, die
`number`-Werte (mit `all`) sind ab 0 lückenlos, und `choices`, `min` und `max`
von `schwierigkeit.stufe` passen dazu (Namen in der Reihenfolge der Zahlen).
Ein Fehler bricht mit `gen_schema: FEHLER: …` ab. Zahlen sind überall
`double`; Standardwerte werden mit der kürzesten exakten Darstellung
übernommen.

### Erzeugte Dateien

| Ausgabe (`--part`) | Ziel | Inhalt |
|---|---|---|
| `balance_gen.h` (`balance`) | `//src/core/balance` | `tama::Balance` für die Wurzel-Schlüssel aus `targets.balance`, die Standardwerte als `constexpr defaultBalance()`; plattformneutral, für Firmware und PC |
| `sim_params_gen.h` (`sim`) | `//tools/sim` | nur PC: `tama::SimParams` (Wurzel-Schlüssel aus `targets.sim`), `tama::SimConfig`, die Parameter-Tabelle `tama::schema::kParams` (Pfad, Typ, Bereich, Schritt, Zugriff) samt Konstanten (Wochentage, Stufen, Profile, Ordnungsketten, Zeitfenster) |
| `sim_schema.json` (`json`) | `//tools/sim/schema:sim_schema_json` | die Regler der HTML-Seite |

Generator-Aufruf von Hand:
`python gen_schema.py --schema params.json --part balance|sim|json --out <datei>`;
nur für `sim` gibt es zusätzlich `--balance-include <pfad>` (Include-Pfad des
Balance-Headers).

### `sim_schema.json`

Die Seite übernimmt die Datei mit `useSchema()`; sie ist die einzige Quelle der
Seite für Regler, Beschriftungen, Stufen und Profile (die Seite trägt kein
eigenes Schema). Schlüssel: `version`, `labels`, `levels`, `profiles`,
`order_chains`, `window_rules` und `groups`. `labels` trägt neben den Listen der
Auswertung `stage_help`, die Erklärung der Spalten der Altersstufen. Die Gruppen
tragen `id`, `tab`, `title`, `help`, `yaml`, `profile` und `params`; jeder
Parameter trägt alle Felder aus `params.json` und zusätzlich `group` (Id der
Gruppe) und `decimals` (Nachkommastellen aus dem Schritt). Passt die Datei nicht
zum erwarteten Format (Version, Listenlängen, fehlende Pfade, unbekannte Pfade
in Ordnungsketten und Zeitfenstern), übernimmt die Seite sie nicht und zeigt den
Hinweis ([[arch_sim#HTML-Seite und lokaler Server]]).

## Lokaler Server

[`tools/html-helper/sim_server.py`](../../tools/html-helper/sim_server.py)
(Python-Standardbibliothek) liefert die Seite aus und reicht Rechnungen an
`pflege_sim.exe` weiter. Er lauscht nur auf `127.0.0.1`. Gestartet wird er von
`pflege_sim.ps1` ([[howto_pflege_sim#Starten und rechnen]]); die Argumente sind
`--exe` (Pfad der `pflege_sim.exe`), `--schema` (Pfad der `sim_schema.json`),
`--root` (auszuliefernder Ordner, Standard der Ordner des Skripts) und `--port`
(Standard 8765).

### Endpunkte

| Endpunkt | Wirkung |
|---|---|
| `GET /` | Weiterleitung (302) auf `/pflege_sim.html` |
| `GET /sim_schema.json` | die Datei aus `--schema` |
| `GET /<datei>` | Datei aus dem Ordner `--root` (z. B. `pflege_sim.html`, `sim-config.yml`) |
| `POST /run` | eine Rechnung (s. u.) |
| `GET /progress?job=<k>` | `{ "job", "running", "pct" }`; `pct` ist 0 bis 100 oder `null`, `running` ist `false` für eine unbekannte Kennung |
| `POST /cancel?job=<k>` | beendet die laufende Rechnung: `{ "job", "cancelled": true\|false }` |

`HEAD` verhält sich wie `GET`. Jede Antwort trägt `Cache-Control: no-store`.

### `POST /run`

Anfrage: `Content-Type: application/json`, Rumpf höchstens 4 MiB, ein
JSON-Objekt:

| Feld | Inhalt |
|---|---|
| `config` | Pflicht: ein Objekt (wird als JSON-Text durchgereicht) oder ein String mit YAML- bzw. JSON-Text |
| `runs`, `seed` | Zahl bzw. Text, wie die Kommandozeilen-Optionen |
| `level` | `0` bis `4` oder ein Stufenwort |
| `profile` | String mit Kommas oder Liste von Profilnamen |
| `agg` | `true` schaltet `--agg` ein |
| `trace` | `false` schaltet `--no-trace` ein |
| `job` | Kennung der Rechnung (`[A-Za-z0-9_.-]`, 1 bis 64 Zeichen); ohne Angabe vergibt der Server eine |

Der Server ruft `pflege_sim.exe --config - --json - --quiet --progress` mit den
übrigen Optionen auf und gibt die Konfiguration über stdin hinein. Werte der
Optionen dürfen nur `[A-Za-z0-9_,.+-]` enthalten (höchstens 64 Zeichen) und
nicht mit `-` beginnen. Eine zweite Rechnung mit derselben Kennung beendet die
erste.

Antwort bei Erfolg: das JSON der exe unverändert ([[#JSON-Ausgabe]]). Fehler
kommen immer als JSON `{ "error", "exit", "stderr", "result" }`; `result` ist
das JSON der exe, falls sie eines geschrieben hat, `stderr` ihre Meldungen ohne
Fortschritt.

| Status | Ursache |
|---|---|
| 200 | Exit-Code 0 und gültiges JSON |
| 400 | Anfrage ungültig (falscher `Content-Type`, Rumpf leer oder zu groß, kein JSON-Objekt, `config` fehlt, ungültige Option oder Kennung) oder Exit-Code 1 |
| 403 | `Host` bzw. `Origin` nicht erlaubt ([[#Schutz]]) |
| 404 | unbekannter `POST`-Endpunkt |
| 409 | die Rechnung wurde abgebrochen (`POST /cancel` oder eine neue Rechnung mit derselben Kennung); `{ "error", "exit", "cancelled": true }` |
| 422 | Exit-Code 2: Fehler in der Konfiguration |
| 500 | Exit-Code 0 ohne gültiges JSON, ein anderer Exit-Code als 0 bis 2, `pflege_sim.exe` nicht startbar oder `sim_schema.json` nicht lesbar |
| 503 | mehr als 4 gleichzeitige Rechnungen |

Der Text in `error` nennt die Ursache und hängt bei Konfigurationsfehlern die
ersten Meldungen aus `result.errors` an.

### Schutz

- Der Server bindet nur `127.0.0.1`.
- Der `Host`-Kopf muss `127.0.0.1` oder `localhost` mit dem eigenen Port sein
  (gegen DNS-Rebinding); sonst 403, auch bei `GET`.
- Ein `POST` mit fremdem `Origin` bekommt 403; ohne `Origin` (andere Programme)
  ist er erlaubt.
- `POST /run` nimmt nur `application/json` an.
- Die Optionswerte und die Kennung werden vor dem Aufruf der exe geprüft; die
  exe bekommt sie als einzelne Argumente, nie über eine Shell.
- Beim Beenden des Servers (Strg+C) beendet er laufende Rechnungen.

## Konsolen-Protokoll

`pflege_sim --console` spricht auf stdin/stdout das Konsolen-Protokoll der
Spiellogik; dasselbe Protokoll spricht die Konsole der Firmware an der seriellen
Schnittstelle ([[arch_firmware_konsole]]), ergänzt um Befehle der Firmware. Die vollständige Beschreibung (alle
Befehle, Felder, Ereignisse, Zustandswort) steht in
[PROTOCOL.md](../../src/core/console/PROTOCOL.md) neben dem Code; hier nur das
Verbindliche im Überblick. Aufbau der Umsetzung: [[arch_sim_konsole]].

- **Zeilen:** eine Befehlszeile je Eingabe (ASCII, höchstens 200 Zeichen und
  16 Wörter, `\n` oder `\r\n`). Leere Zeilen und Zeilen mit `#` am Anfang
  ergeben keine Antwort (Befehlsdateien lassen sich kommentieren).
- **Antwort:** jeder andere Befehl ergibt genau eine letzte Zeile, `> ok` mit
  Feldern `name=wert` oder `> err <befehl>: <meldung>`. Davor können
  Ereignisse `#evt <spielminute> <name> [wert]` (bei `evt on`, in `time run` und `time off`)
  und Blöcke `#begin <name>` … `#end` (`help`, `state`) stehen. Leser
  überspringen andere Zeilen.
- **Zahlen:** `fmt dez` (Standard) für Menschen, `fmt exakt` als Hex-Gleitkomma
  (verlustfrei; Schwellen-Vergleiche fallen so aus wie im Simulator).
  Dauer `90`, `90m`, `+2h`, `3d`; Uhrzeit `hh:mm`.
- **Befehle:** `help`, `info`, `fmt`, `start`/`reset` (neues Leben), `state`,
  `get`/`set` (Werte des Tieres, `rng`, `seed`, Balancing-Parameter nach
  YAML-Pfad wie `hp.erholung`, mit den Grenzen des Schemas), `act <aktion>`
  (Aktion ohne Menü, darunter `licht_an` und `licht_aus` jederzeit; im Ei
  ist jede Aktion abgelehnt (`> err act: noch ein Ei`) außer `licht`, `licht_aus` und
  `licht_an`; `abholen` erst nach `betreuung.min_dauer`; `medizin` lehnt das Tier nur mit
  `hp.medizin_ablehnen` 1 bei starkem Mangel ab, mit `> err act: medizin: abgelehnt (<grund>)`; `kuchen` lehnt
  ab, wenn die HP unter `aktionen.kuchen_ab_hp` liegen (`nicht moeglich (zu schwach)`,
  Grund `cake_weak`), sonst wenn Satt zu hoch ist (`nicht moeglich (satt)`, Grund `full`
  wie beim Füttern); trifft beides zu, gilt „zu schwach“; Füttern, Kuchen,
  Baden, Spielen und Medizin wecken ein schlafendes Tier auch bei Ablehnung, dann
  meldet die Antwort `geweckt=1`; eine ausgeführte Reinigung weckt ebenfalls, eine abgelehnte
  (kein Häufchen) nicht), `time` (`time run <dauer> [until …] [draw <ab>]`,
  `time warp <dauer>`, `time off <dauer>`: das Gerät war aus, die Uhr läuft, die Spielminute
  steht), `evt on|off` und `evt unter <wert> <schwelle>`. `start` nimmt `stufe=leicht|normal|schwer|ultra`
  (bzw. 0 bis 2); Leicht gibt es nur beim Namen, `act abgabe` ist dort abgelehnt. Die
  Tasten `B_L`, `B_M`, `B_R`, `B_LR` und `btn` kennt die Konsole, im SIL
  antwortet sie „im SIL nicht verfügbar“ (kein Menü-Modell); ein Gastgeber mit
  `Host::button` führt sie aus. Unbekannte Befehle gehen an `Host::command`.
- **Statusfelder:** `kann` nennt die möglichen Aktionen als Buchstaben (`M`
  Medizin, `B` Baden, `F` Füttern, `S` Spielen, `K` Kuchen, `L` Licht aus, `E`
  Licht an, `H` Abholen aus der Betreuung, `R` Spielen wäre ein ruhiges Spiel,
  nur zusammen mit `S`). `M` fehlt, solange das Tier die Medizin ablehnt.
  `medizin_grund` nennt dann den Grund (`hunger`, `langeweile` oder
  `schmutz`), sonst `-`. `mangel` und `mangel_stark` sind Bitmasken je
  Ursache (hex); `mangel_stark` trägt nur die starke Zone. Das Zustandswort
  hat dazu die Bits 21 bis 25 (Mangel der starken Zone, Reihenfolge wie die
  Mangel-Bits 10 bis 14) und das Bit 26 (Medizin abgelehnt: krank, aber
  `medizin_grund` ist nicht `-`). `act abholen` vor Ablauf der Mindestdauer
  antwortet mit `> err act: abholen: …`.
- **`time run`:** rechnet so schnell wie möglich, meldet Ereignisse und hält
  bei der Dauer oder schon an einer Bedingung davor (`until`: Spielminute —
  Halt nach dieser Minute —, `rng`, `haeufchen`, `krank`, `schlaf`, `stufe`,
  `zustand`). Tod und Lebensende als Engel halten immer; in der Betreuung wartet das
  Lebensende bis zur Rückkehr ([[spec_pflege_sim#Lebensende in der Betreuung]]).
- **Gemeinsamer Zufallsstrom:** `rng` (Stand, hex) steht in der Statuszeile und
  lässt sich mit `set rng` zurückschreiben; `draw <ab>` verwirft ab der Minute
  eine Zahl je Minute. Darauf baut der Lockstep des Test-Kinds
  ([[arch_sim_konsole#Spekulativer Lockstep]]).
- **Begrenzung:** Aktionen begrenzen Werte erst vor der nächsten Spielminute.

## testkind

`bz run //tools/sim:testkind '--' <Optionen>` spielt Leben mit dem Kind-Modell
(Profile `aktiv`, `normal`, `faul`) gegen ein Ziel, das das Konsolen-Protokoll
spricht ([[arch_sim_konsole]]). Standardziel ist `pflege_sim.exe --console` als
Kindprozess neben `testkind.exe`.

| Option | Wirkung |
|---|---|
| `--target <exe>` | anderes Ziel-Programm (gestartet als `<exe> --console`) |
| `--loopback` | Ziel im selben Prozess (Kern-Konsole ohne Pipes) |
| `--config <datei>` | Konfiguration wie bei `pflege_sim`; die Balancing-Parameter gehen per `set` ans Ziel |
| `--runs`, `--seed`, `--level`, `--profile`, `--set` | wie bei `pflege_sim` |
| `--log <datei>` | gesendete Befehle als Replay-Datei mitschreiben (`pflege_sim --console < datei`) |
| `--compare` | dieselben Leben zusätzlich direkt rechnen und vergleichen (Kennzahlen und Aggregat) |
| `--quiet` | keine Zeile je Leben |
| `--help` | Hilfe |

- **Ausgabe:** je Leben Alter, Ende (Tod mit Ursache bzw. Engel) und
  Pflegeaufwand; je Profil Rechenzeit, Befehle, Rundläufe und der Hash der
  Kennzahlen; am Ende dieselbe Zusammenfassung wie `pflege_sim`.
- **Ergebnis:** gleiche Konfiguration, Seed und Profile ergeben dieselben
  Kennzahlen und Aggregate wie der direkte Lauf.

| Exit-Code | Bedeutung |
|---|---|
| 0 | fertig (mit `--compare`: Ergebnis gleich dem direkten Lauf) |
| 1 | Aufruf- bzw. Lesefehler: unbekannte Option, fehlender Wert, unbekanntes Profil, Konfiguration oder Log-Datei nicht lesbar bzw. schreibbar, `pflege_sim.exe` nicht gefunden |
| 2 | Fehler in der Konfiguration |
| 3 | Protokollfehler: Ziel nicht gestartet, Antwort `> err`, Verbindung zu |
| 4 | Abweichung vom direkten Lauf (`--compare`) |
