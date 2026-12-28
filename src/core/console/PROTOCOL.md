# Konsolen-Protokoll der Spiellogik (Version 1)

Gilt für `pflege_sim.exe --console` (stdin/stdout, SIL) und für die Konsole der
Firmware (serielle Schnittstelle, Zeilen als Info-Zeilen im Log). Umsetzung:
`console.h/.cpp` (`tama::console::Console`), plattformneutral ohne Heap. Die Firmware
ist der Gastgeber (`Host`) und besitzt das Leben über die Konsole; was die Konsole nicht
kennt, geht an `Host::command` (siehe „Befehle der Firmware“).

## Zeilen

- Eingabe: eine Befehlszeile, ASCII, Wörter durch Leerzeichen getrennt, höchstens
  200 Zeichen und 16 Wörter; Zeilenende `\n` oder `\r\n`.
- Leere Zeilen und Zeilen, die mit `#` beginnen (Kommentare), ergeben **keine**
  Antwort; so lassen sich Befehlsdateien kommentieren (Replay).
- Jeder andere Befehl ergibt **genau eine** Antwortzeile, und zwar als letzte Zeile:
  - `> ok` gefolgt von Feldern `name=wert` (durch Leerzeichen getrennt)
  - `> err <befehl>: <meldung>`
- Davor können stehen:
  - Ereignisse `#evt <spielminute> <name> [wert]` (nur `time run` und `time off`, bei `evt on`)
  - Blöcke `#begin <name>`, Datenzeilen, `#end` (`help`, `state`)
- Leser sollen andere Zeilen überspringen (am Gerät z. B. Log-Zeilen).

## Zahlen

- `fmt dez` (Standard): höchstens zwei Nachkommastellen, für Menschen.
- `fmt exakt`: Hex-Gleitkomma wie `printf("%a")`, z. B. `0x1.8p+6` = 96,
  verlustfrei. Das Test-Kind arbeitet so, damit Vergleiche wie „Satt unter 70“
  genau wie im Simulator ausfallen.
- Eingaben: Dezimalzahl (`55.5`, `1e2`) oder Hex-Gleitkomma; Ganzzahlen dezimal,
  `rng`/`seed` auch `0x…`.
- Dauer: `90`, `90m`, `+2h`, `3d` (Minuten, Stunden, Tage).
- Uhrzeit: `hh:mm` oder Minute des Tages `0`–`1439`.

## Statuszeile

Antwort von `get` (ohne Namen), `start`, `act` und `time run`/`time warp`:

| Feld | Bedeutung |
|---|---|
| `min` | Spielminute seit Start (`-1` vor der ersten Minute) |
| `stufe` | Altersstufe 0 Ei, 1 Baby … 5 Alt |
| `modus` | 0 wach, 1 Nachtschlaf, 2 Nickerchen, 3 Betreuung, 4 Ei |
| `hp`, `satt`, `fit`, `spass`, `hyg` | Werte des Tieres |
| `haeufchen` | liegende Häufchen |
| `licht`, `krank` | 0/1 |
| `kann` | mögliche Aktionen: `M` Medizin, `B` Baden, `F` Füttern, `S` Spielen, `K` Kuchen, `L` Licht aus (jederzeit, wenn die Lampe an ist), `E` Licht an (ein), `H` Abholen aus der Betreuung (Mindestdauer um), `R` Spielen wäre ein ruhiges Spiel (HP unter `aktionen.spielen_ab_hp`, mit `aktionen.spielen_krank_spass` > 0; nur zusammen mit `S`); `-` keine bzw. keine Spielminute |
| `medizin_grund` | warum das kranke Tier die Medizin ablehnt (`hp.medizin_ablehnen`): `hunger`, `langeweile` oder `schmutz` (Mangel in der starken Zone nach den aktuellen Werten, Prüfreihenfolge Schmutz, Hunger, Langeweile; ruhende Langeweile zählt nicht); `-` nimmt sie bzw. nicht krank oder Medizin wirkt noch |
| `zustand` | Zustandswort der letzten Spielminute (siehe unten), hex |
| `rng` | Stand des Zufallsgenerators, hex |
| `tot`, `ende`, `ursache` | 0/1; Todesminute bzw. Lebensende als Engel; Ursache 0 Verhungern, 1 Müdigkeit, 2 Langeweile, 3 Häufchen, 4 Schmutz (−1 keine) |

`start` ergänzt `seed`, `schwierigkeit`, `uhr`, `enden=<e0>,…,<e5>` (Ende von Ei
und Stufen 1–5 in Spielminuten) und `gesamt`; `act` ergänzt `act` und `geweckt`;
`time run` ergänzt `stop` und `lief` (gerechnete Minuten).

## Befehle

| Befehl | Wirkung, Antwort |
|---|---|
| `help` | Block `help` mit allen Befehlen; der Gastgeber (`Host::help`) hängt seine eigenen Zeilen an (Firmware: `time world`, `time ntp`, `time speed`, `save`, `alive`, `health`, `reboot`, `panic`, `wake`, `>L`/`>M`/`>R`/`>L+R 5s`) |
| `info` | `proto=1 leben=<0/1> seed schwierigkeit start evt fmt` |
| `fmt dez\|exakt` | Zahlformat der Antworten |
| `start [seed=<n>] [stufe=<leicht\|normal\|schwer\|ultra\|0-2>] [uhr=<hh:mm>]` | neues Leben (Ei); fehlende Angaben wie beim letzten `start` (PC-Vorgabe: Lauf 0 von `simulation.seed`, `simulation.start_uhrzeit`, `schwierigkeit.stufe`). `leicht` gibt es nur beim Namen (intern Stufe 4; die Ziffern 0–2 sind normal, schwer, ultra, die 3 ist im Simulator „Alle“); `schwierigkeit` in `start`, `info` und `get` nennt den Namen (`leicht`). Auf Leicht ist `act betreuung` abgelehnt (`keine Betreuung auf Leicht`). Parameter: `schwierigkeit.leicht.abbau`, `hp_verlust`, `krankheit` (eigene Faktoren wie bei den anderen Stufen), `hp_boden`, `tage_ohne_pflege`, `werte_unter` |
| `reset` | neues Leben mit den Angaben des letzten `start` |
| `state` | Block `state`: alle Werte `name=wert` (Namen wie bei `get`) |
| `get` | Statuszeile; vor dem ersten `start`: `> ok leben=0` |
| `get <name>` | ein Wert: `min tag uhr stufe modus hp satt fit spass hyg haeufchen licht krank medizin_bis medizin_grund unruhig allein mangel mangel_stark kann zustand rng tot ende ursache gesamt enden seed schwierigkeit start` (`mangel`, `mangel_stark`: Bitmaske je Ursache, hex), sonst Balancing-Parameter über den Gastgeber (Pfad wie in `sim-config.yml`, z. B. `hp.erholung`) |
| `set <name> <wert>` | `hp satt fit spass hyg` (0–100), `rng` (Zufallsstand), `seed` (für das nächste `start`/`reset`), Balancing-Parameter (mit den Grenzen des Schemas; wirken sofort, Stufendauern und Brutdauer ab dem nächsten `start`) |
| `act <aktion> [arg]` | Aktion ohne Menü in der aktuellen Spielminute: `blick` (Allein-Uhr zurück), `fuettern`, `kuchen` (abgelehnt: HP unter `aktionen.kuchen_ab_hp` → `nicht moeglich (zu schwach)`; sonst Satt zu hoch → `nicht moeglich (satt)` wie bei `fuettern`; trifft beides zu, gilt „zu schwach“), `spielen [geschick 0-1]` (Ergebnis des Minispiels, Standard 1; unter `aktionen.spielen_ab_hp` als ruhiges Spiel, siehe `R` in `kann`), `baden`, `sauber [index]` (Standard: jüngstes), `medizin` (nur mit `hp.medizin_ablehnen` 1, Standard 0: bei starkem Mangel abgelehnt: `> err act: medizin: abgelehnt (<grund>)`, Grund wie `medizin_grund`), `licht` bzw. `licht_aus` (jederzeit, wenn die Lampe an ist, auch am Tag; abgelehnt nur, wenn sie schon aus ist: `schon aus`; das Zeitfenster `schlaf.licht_aus_ab` bis `schlaf.taghell_ab` gehört nur dem simulierten Spieler, nicht dem Tier; einschlafen kann das Tier nur in der Schonzeit), `licht_an` (jederzeit, wenn aus; weckt nicht sofort, ein schlafendes Tier wacht wie beim Tageslicht auf), `abgabe` bzw. `betreuung`, `abholen` (erst nach `betreuung.min_dauer`), `wecken`. Nicht möglich (z. B. satt): `> err act: <aktion>: <grund>`. **Schlafendes Tier (Nickerchen und Nachtschlaf):** `fuettern`, `kuchen`, `baden`, `spielen` und `medizin` wecken es immer, auch wenn sie abgelehnt werden (das wache Tier schüttelt dann den Kopf; Kosten `schlaf.wecken_kosten` Fitness und `schlaf.wecken_spass` Spaß, nicht unter 0); bei Erfolg steht `geweckt=1` in der Antwort, bei einer Ablehnung bleibt der Fehlertext unverändert (`Console::act` meldet `woke=true`, an der Konsole sieht man es am Zustand, `modus`). `sauber` weckt es nur, wenn es ausgeführt wird (ein Häufchen liegt; Kosten wie oben; die Taste „Sauber machen“ reinigt alle Häufchen, die Kosten fallen nur einmal an); eine abgelehnte Reinigung (`kein Haeufchen`) weckt nicht und kostet nichts. Im Ei (Stufe 0) ist jede Aktion abgelehnt (`> err act: noch ein Ei`) – **außer** `licht`, `licht_aus` und `licht_an`: Die Lampe ist ein Zustand des Zimmers und lässt sich ab der ersten Spielminute auch im Ei schalten (das Ei merkt nichts, nach dem Schlupf wirkt der Lampenzustand auf das Tier; um `schlaf.taghell_ab` geht sie auch im Ei von selbst an). Die Tasten der Firmware gehen über denselben Weg (`Console::act`, schreibt keine Antwortzeile); die Antworttexte sind für Tasten und Konsole dieselben Gründe |
| `time` | `min tag uhr` |
| `time run <dauer> [until …] [draw <ab>]` | Lockstep: so schnell wie möglich rechnen, Ereignisse melden, dann anhalten |
| `time run until <bedingung>… [draw <ab>]` | Bedingungen: Spielminute (Halt nach dieser Minute), `rng` (die Spiellogik hat Zufallszahlen gezogen), `haeufchen` (erschienen), `krank` (Zufallskrankheit), `schlaf` (Nickerchen bzw. Nachtschlaf beginnt), `stufe`, `zustand` (Zustandswort geändert); mit Dauer gilt das Frühere |
| `time warp <dauer>` | rechnen ohne Ereignisse und Bedingungen |
| `time off <dauer>` | das Gerät war aus (`Console::catchUp(minuten, false)`): Die Uhr läuft um `<dauer>` weiter, die Spielminute steht still (kein Altern, keine Stufe). Satt, Hygiene (mit Schmutz je Häufchen) und Spaß sinken mit der Tagesrate, in der Schonzeit mit Bremse; Satt und Spaß nicht unter 20; HP bleibt, keine Krankheit, kein Tod; Fitness sinkt nicht und steigt in der Schonzeit wie im Nachtschlaf, wenn das Tier beim Ausschalten schlief; die Lampe geht um Taghell an; Häufchen: die Häufchen-Uhr läuft (Obergrenze `poopMax`); in der Betreuung gelten deren Regeln in Echtzeit bis zur Höchstdauer; im Ei nur Uhr und Lampe. Am Ende ist das Tier außerhalb der Schonzeit wach, innerhalb schläft es weiter; danach 30 Spielminuten ohne HP-Verlust durch Mangel. Antwort `> ok stop=aus lief=<dauer>` plus Statuszeile; ohne Leben bzw. nach dem Ende `> err time: …` |
| `evt on\|off` | Ereignisstrom; `evt` zeigt den Stand |
| `evt unter <hp\|satt\|fit\|spass\|hyg> <schwelle>` | Schwelle im Zustandswort melden (Bit 17 + Nummer, höchstens 4); `evt unter aus` löscht alle |
| `B_L`, `B_M`, `B_R`, `B_LR` `[ms]`, `btn <L\|M\|R\|LR> [ms]` | Taste; im SIL `> err …: im SIL nicht verfuegbar` (kein Menü-Modell). Firmware (`Host::button`): bis 500 ms ein Druck, länger ein Halten, derselbe Weg wie die echten Tasten |

**Befehle der Firmware** (nur am Gerät, über `Host::command`, in `help` am Ende des Blocks aufgeführt; der Simulator kennt sie nicht und antwortet `> err … unbekannter Befehl`):

| Befehl | Wirkung, Antwort |
|---|---|
| `time world` | `world_time`, `local_time`, Qualität, RTC (Zeit der Uhr-Lib, Log-Zeile `time: …`); `> ok world` |
| `time ntp` | RTC per NTP stellen (kann blockieren: WLAN-Abfrage); `> ok ntp` |
| `time speed [n]` | Spielgeschwindigkeit der Echtzeit-Spieluhr: ganze Zahl 0–1440 (0 hält die Spielzeit an, 1 ist Echtzeit); ohne `n` wird sie nur angezeigt; Antwort `> ok speed=<n>` |
| `disp` | Display-Diagnose (dunkles Display nach dem Light Sleep): Pegel, Pad-Register und SPI3-Zustand als Log-Zeilen `disp: state pins\|regs\|spi3 …`; `> ok disp ready=<0\|1> asleep=<0\|1>`. Unterbefehle: `disp bl 0\|1` (Licht; `> ok disp bl=<n> pins …`), `disp fill w\|k\|r\|g\|b` (ganze Fläche einfarbig über den rohen Strip-Weg ohne LUXEL; `> ok disp fill=<f> word=0x…`), `disp reinit` (Hardware-Reset, volles Panel-Setup, Schwarz, Licht an, dann das ganze Bild neu; `> ok disp reinit`), `disp oe` (Licht-Pad wieder als getriebener Ausgang; `> ok disp oe pins …`), `disp spi` (SCK/MOSI-Pads auf die Register nach `init()` zurück; `> ok disp spi changed=<n>`); `fill`/`reinit` bei schlafendem Display: `> err disp: …`; weckt nicht |
| `room [<name>\|auto]` | Debug (nur Firmware und PC-Simulator): zeigt das Tier in einem Zimmer statt in `current_room` des Spiels; `<name>` ist `playroom`, `kitchen`, `home`, `utility`, `bathroom` oder `sickroom` (das Tier läuft dorthin), `auto` gibt die Entscheidung dem Spiel zurück; ohne Argument nur der Zustand. Antwort `> ok room=<name\|auto> current_room=<zimmer> shown=<gezeichnetes zimmer> in_transit=<0\|1>`; ungültig: `> err room: Aufruf room [playroom\|kitchen\|home\|utility\|bathroom\|sickroom\|auto]`. Ein Ergebnis des Spiels braucht bei gesetztem Zimmer keinen Weg (seine Zeit läuft sofort) |
| `alive on\|off` | die Log-Zeile `alive #n …` je Sekunde ein- oder ausschalten, bis zum Neustart (danach gilt `APP_ALIVE_LOG`); `> ok alive on` / `> ok alive off`; ohne oder mit anderem Argument `> err alive: Aufruf alive on \| off`. Die Zeile `health: …` je Minute bleibt davon unberührt |
| `health` | schreibt die Zeile `health: …` des laufenden Fensters sofort (gleiches Format, `span`/`awake` = bisherige Dauer) und beginnt ein neues Fenster; `> ok health`; mit Argument `> err health: Aufruf health` |
| `save erase all` | wie `save erase`, löscht zusätzlich den gespeicherten Grad (Schlüssel `level`): Der nächste Start meldet `game: level=0 (default)` und `game: load none`; das laufende Programm behält seinen Grad. `> ok save erase all`; sonst `> err save: …` |
| `save now\|erase` | Spielstand (das laufende Leben im Flash, Namensraum `game`): `now` schreibt ihn jetzt, `erase` löscht ihn (das Leben läuft weiter, der nächste Boot beginnt bei der Ei-Auswahl); `> ok save now` / `> ok save erase`; sonst `> err save: …`. Gespeichert wird außerdem vor dem Light Sleep, nach jeder Aktion und nach den Befehlen `act`, `set`, `time run\|warp\|off`, beim Lebensstart (Tasten, `start`, `reset`), bei jedem Stufenwechsel, am Lebensende und vor `reboot`; der Reset am Gerät löscht ihn. Beim Boot wird er geladen (`game: load ok off=<min> min …`), die Aus-Zeit seit dem Speichern (Weltzeit, ganze Minuten Echtzeit) nach den Aus-Regeln von `time off` nachgerechnet. Im PC-Simulator hält die Option `--save <datei>` ihn über einen Neustart |
| `reboot`, `panic`, `wake` | Neustart (speichert vorher den Spielstand), absichtlicher `abort()`, keine Wirkung (die Zeile weckt das Gerät aus dem Light Sleep); `> ok <befehl>` |
| `>L`, `>M`, `>R`, `>L+R 5s`, `>M 6s` | virtuelle Taste drücken bzw. halten (Dauer 0–600 s); `> ok`; ungültig: `> err button: Aufruf >L \| >M \| >R \| >L+R 5s` |

Jeder andere Befehl, den auch der Gastgeber nicht kennt, antwortet am Gerät
`> err command: unbekannt (<n> Zeichen)` **ohne Echo** des Befehls (ein versehentlich getipptes
Passwort bleibt aus dem Log). Auf dem Gerät gilt `time` allein als Spielzeit der Konsole
(`min tag uhr`); die Zeit der Wanduhr zeigt `time world`.

`time run` hält immer bei Tod (`stop=tod`) und am Lebensende als Engel
(`stop=ende`, letzte Minute); sonst `stop=ziel` bzw. der Name der Bedingung.
Das Lebensende wartet in der Betreuung: Ist das Tier am Ende der Lebenszeit
(`gesamt`) in der Betreuung, laufen die Minuten weiter und das Ende (Ereignis
`engel`, `stop=ende`, `ende=<minute>`) kommt im ersten Minuten-Schritt, in dem das
Tier nicht mehr in der Betreuung ist (Abholen oder Höchstdauer). Danach sind `time run` und `act` nicht mehr möglich (`> err`).

**Aktionen und Begrenzung:** Wie im Simulator begrenzen Spielen und Kuchen die
Werte nicht sofort (Spaß kann kurz über 100 liegen); vor der nächsten Spielminute
begrenzt die Konsole alle Werte auf 0–100 (HP nur nach oben).

**`draw <ab>`** (Würfel des Test-Kinds): Ab Spielminute `<ab>` verwirft die Konsole
nach jeder gerechneten Minute eine Zufallszahl, außer in der Minute, in der sie
anhält. Damit bleibt der gemeinsame Zufallsstrom von Tier und Kind gleich, ohne
dass jede Minute ein Befehl nötig ist (siehe Test-Kind).

## Ereignisse

`#evt <spielminute> <name> [wert]`, je Minute in dieser Reihenfolge:

| Name | Wert | Bedeutung |
|---|---|---|
| `schlupf` | – | Ei geschlüpft |
| `stufe` | neue Stufe | Altersstufe gewechselt |
| `haeufchen_plan` | Abstand (min) | Häufchen-Uhr neu gestellt |
| `haeufchen` | Anzahl | Häufchen erschienen |
| `haeufchen_wartet` | – | Uhr abgelaufen ohne Mahlzeit seit dem letzten: wartet |
| `haeufchen_verfallen` | – | abgelaufen in der Betreuung |
| `haeufchen_voll` | – | abgelaufen, aber Obergrenze erreicht |
| `krank` | – | Zufallskrankheit |
| `nickerchen`, `nachtschlaf` | – | Schlaf beginnt |
| `tod` | Ursache | Tod in dieser Minute |
| `engel` | – | Lebensende als Engel |
| `zustand` | Wort (hex) | Zustandswort hat sich gegenüber der letzten Meldung geändert (nach `start`, `evt on` und `evt unter` immer) |
| `aus` | `dauer=<min> haeufchen=<neue> wach=<0\|1> betreuung_ende=<0\|1>` | Aus-Zeit (`time off`, `catchUp(…, false)`) gerechnet; `wach=1`: das Tier ist am Ende aufgewacht; danach ggf. `zustand` |

**Zustandswort** (Stand nach dem Minuten-Schritt, vor Aktionen):

| Bits | Bedeutung |
|---|---|
| 0–2 | Zustand nach Schritt 1 (wie `modus`) |
| 3–5 | Zustand nach dem Minuten-Schritt |
| 6 | Uhrzeit in der Schonzeit |
| 7 | Licht an |
| 8 | unruhige Nacht |
| 9 | allein gelassen |
| 10–14 | Mangel: Hunger, Müdigkeit, Langeweile, Häufchen, Schmutz (bei Hunger, Langeweile, Schmutz starke oder mittlere Zone) |
| 15 | Häufchen liegen |
| 16 | Medizin möglich |
| 17–20 | Schwelle 0–3 (`evt unter`) unterschritten |
| 21–25 | Mangel in der starken Zone, Reihenfolge wie 10–14 (nur Hunger, Langeweile, Schmutz; Müdigkeit und Häufchen haben keine Zonen, Bits 22 und 24 sind immer 0) |
| 26 | Medizin abgelehnt (krank, aber `medizin_grund` ist nicht `-`) |

Mit den Ereignissen kennt ein Leser für jede Minute zwischen zwei Halten alles,
was die Auswertung des Simulators je Minute braucht, ohne jede Minute zu fragen.

## Test-Kind (Lockstep mit gemeinsamem Zufallsstrom)

Im Simulator ziehen Tier und Kind aus **einem** Zufallsstrom: das Tier im
Minuten-Schritt (Brutdauer, Häufchen-Uhr, Zufallskrankheit), das Kind jede Minute
seinen Blick-Würfel und beim Blick seine Reaktionen. Damit das Test-Kind über das
Protokoll genau dieselben Leben spielt, läuft es so:

1. Einrichten: `fmt exakt`, `evt on`, `set <parameter> <wert>` für alle
   Balancing-Parameter, `evt unter satt|spass|hyg <bedarfsschwelle>`.
2. Je Leben `start seed=<seedFor(seed, lauf)> stufe=<s> uhr=<startuhrzeit>`; das
   Kind übernimmt `rng` aus der Antwort.
3. Das Kind sagt mit seinem Stand des Zufallsstroms den nächsten Halt voraus: die
   erste Minute, in der sein Blick-Würfel trifft, in der es den Zustand braucht
   (Abgabe vor der Schule, Abend-Ritual) oder in der es nicht mehr würfelt. Dann
   `time run until <halt> rng draw <erste-würfel-minute>`.
4. Die Konsole hält am Halt oder früher, sobald die Spiellogik selbst würfelt
   (`stop=rng`). Das Kind übernimmt dort `rng` aus der Statuszeile, wertet die
   Minuten bis zum Halt aus den Ereignissen aus und handelt am Halt mit `act …`
   (Antworten mit Statuszeile).
5. Hat das Kind beim Blick gewürfelt, schreibt es den Strom mit `set rng <stand>`
   zurück; weiter bei 3.

Ergebnis: dieselben Kennzahlen und Aggregate wie der direkte Lauf
(`testkind --compare`). Die gesendeten Befehle ergeben eine Replay-Datei
(`testkind --log`), abspielbar mit `pflege_sim --console < datei`.
