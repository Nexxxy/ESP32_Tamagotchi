---
type: plan
topic: spiel
status: aktiv
---

# Entwurf: Game-Core-Loop PoC 3 – echter Spielkern auf dem Gerät

> **Entwurf.** Einzige Stelle, an der während der Planung geschrieben wird.
> Zeigt den aktuellen Stand der Idee (überschreiben, nicht anhängen) und wird
> bei `/feature-finish` aufgelöst.
> Branch `feature/game_core_loop_concept_3` · Basis `fae8aa1`

## Ziel / Problem

PoC 2 läuft am Gerät mit einer **festen Zeitachse**: Das Tier geht alle 10 s
einen Schritt bis zum Geist, das Aktionsmenü bewirkt nichts, die
Status-Ansicht zeigt Demo-Werte. Der Weg zum echten Spiel wird in drei PoCs
geteilt:

| PoC | Inhalt | Ergebnis am Gerät |
|---|---|---|
| **3 (dieser Entwurf)** | Spielkern, Spielzeit, Abbildung aufs Bild, Konsole | Das Tier lebt nach den echten Regeln: Werte sinken, es schläft, macht Häufchen, wird krank, stirbt oder wird Engel. Pflege nur über die Konsole (`act …`). |
| 4 | Aktionen über die Tasten | Das Aktionsmenü wirkt, Licht mit R, Ablehnung und Ergebnis-Bild. |
| 5 | Untermenüs und Betreuung | Futter-Menü mit Kuchen, Betreuung mit Nachfrage, Mindestdauer und Sperrcode. |

PoC 3 ersetzt die Zeitachse durch den **echten Spielkern** `src/core/game`
(bitgleich zum Simulator):

- Das Tier hat echte Werte (HP, Satt, Fitness, Spaß, Hygiene), die jede
  **Spielminute** nach den Regeln des Balancings sinken; Ei, Stufen, Schlaf,
  Häufchen, Krankheit, Geist und Engel kommen aus dem Kern.
- Die Spielzeit läuft in **Echtzeit**, mit einem **Zeitraffer-Faktor** über die
  Konsole und dem Sprung `time warp <dauer>` (Fragerunde W, W7; Fragerunde U,
  U2).
- Das Bild des Tieres, die Häufchen, die Lampe und die Status-Ansicht zeigen
  den Zustand des Kerns.
- Nachberechnung nach dem Light Sleep über Spielminuten statt der
  PoC-2-Zeitachse.
- Die Spiel-Konsole läuft am Gerät mit; darüber lässt sich das Tier schon
  pflegen und prüfen, bevor die Tasten in PoC 4 wirken.

## Lösungsskizze

### Was es schon gibt

- **Spielkern** `tama::game` (`Rules`, `Pet`): `start`, `tick()` je Spielminute,
  Aktionen, Abfragen `can…`, `deficit(c)`, `sick()`, `mode()`, `stage()`,
  `dead()`, `total()`, `poopCount()`. Plattformneutral, ohne Heap, baut schon
  für den ESP32.
- **Konsole** `tama::console::Console` (Protokoll `src/core/console/PROTOCOL.md`):
  `start`, `get`, `set`, `act`, `time run`/`time warp`, Ereignisse `#evt`,
  Tasten über `Host::button`. Läuft heute nur im Simulator
  (`pflege_sim --console`); gedacht als Debug-Konsole der Firmware (F2).
- **Balancing** `tama::defaultBalance()` auf dem Gerät (PoC 2 nimmt daraus die
  Marken der Status-Ansicht).
- **Firmware aus PoC 2:** Screen-Maschine als Tabelle, Aktionsmenü,
  Status-Ansicht, Light Sleep mit Nachberechnung über einen Weg
  (`advancePet`), Tasten- und Konsolenbefehle, `test-poc2.ps1`.

### Zeit

```text
esp_time (µs, läuft im Light Sleep weiter)
  └─ Spielzeit = Σ (vergangene Echtzeit × Faktor)      Faktor 1 nach dem Start, `time speed`
       └─ volle Spielminuten → Pet::tick() je Minute (Aktionen dazwischen)
Uhrzeit des Spiels = Startuhrzeit + Spielminuten       Start: APP_GAME_START_CLOCK (PoC 10:00)
```

- Ein Timer „gameminute“ (einmalig, auf die nächste volle Spielminute)
  rechnet im Wachbetrieb; im Light Sleep weckt er nicht (wie der Takt in
  PoC 2). Beim Aufwachen rechnet derselbe Weg alle versäumten Minuten nach
  (B5 aus Fragerunde B: eine Nachrechen-Funktion).
- `time warp <dauer>` rechnet Spielminuten ohne Wartezeit vorwärts (U2);
  esp_time und world_time bleiben unberührt.

### Vom Kern zum Bild

Der Zustand des Kerns wird nach jeder Minute und jeder Aktion auf einen
Pet-Zustand (`PET_*`) und eine Stufe abgebildet; der Vorrang folgt
[[konzept_spiel_grafik#Welcher Zustand zu sehen ist]]:

| Kern | Pet-Zustand |
|---|---|
| Stufe 0 (`kEgg`) | `PET_EGG`; beim Schlüpfen einmal `PET_EGG_HATCH` |
| Stufenwechsel | `PET_EVOLUTION` (kurz) |
| `mode()` Nachtschlaf oder Nickerchen | `PET_SLEEPING` |
| `sick()` | `PET_SICK` |
| Mangel Hunger (`deficit`, ab mittlerer Zone) | `PET_HUNGRY` |
| Mangel Müdigkeit | `PET_TIRED` |
| Mangel Schmutz | `PET_DIRTY` |
| Mangel Langeweile (nicht ruhend) | `PET_BORED` |
| sonst | `PET_NORMAL` |
| `dead()` | `PET_DEAD_GHOST` |
| Lebensende (`total()` erreicht) | `PET_DEAD_ANGEL` |

Die Ergebnis-Bilder von Aktionen (`PET_EATING`, `PET_BATH`, `PET_MEDICINE`,
`PET_REFUSE`) kommen mit PoC 4; die Abbildung lässt dafür einen Platz mit
höchstem Vorrang nach der Entwicklung.

Dazu: Häufchen (`poopCount`) und Lampe (Licht des Kerns) gehen an `visu`,
die Status-Ansicht zeigt die echten Werte statt der Demo-Werte (Marken wie
in PoC 2).

### Konsole auf dem Gerät

Die Firmware hält eine `tama::console::Console`; sie besitzt das Leben (Pet,
Zufall, Start, Minuten). Jede serielle Zeile geht zuerst an sie, damit `get`,
`act`, `set`, `time warp` und die Ereignisse am Gerät genauso funktionieren
wie im Simulator. Befehle, die sie nicht kennt (`wake`, `log`, Zeit, WLAN
aus `src/commands.cpp`) und `time speed <faktor>` gibt sie an den Gastgeber
(`Host::command`). Neu in der Konsole: zwei öffentliche Funktionen
(Spielminuten vorrücken, Leben starten) für Echtzeit-Takt, Nachberechnung und
Ei-Auswahl; das Bild liest `console.pet()`. Aktionen über `act` wirken in
PoC 3 schon auf Werte und Bild (ohne Ergebnis-Bild).

### Was bleibt wie in PoC 2

- Aktionsmenü öffnet und navigiert, bewirkt nichts (Log-Zeile); Wirkung in
  PoC 4.
- Ei-Auswahl, Status-Ansicht über die Tasten, Display aus und Light Sleep,
  Reset nur am Ende (L+R 5 s bei Geist bzw. Engel).

### Test

`tools/ps/test-poc3.ps1` über den debugMonitor (Muster `test-poc2.ps1`):
Ei wählen (Seed und Startuhrzeit aus den Konstanten bzw. über `start`), `time warp` bis zum Schlupf, Pflege über
`act`, Werte über `get` prüfen, Light Sleep mit Nachberechnung, Faktor,
Ende. Dieselbe Befehlsfolge läuft gegen den Simulator
(`pflege_sim --console`); die Statuszeilen (`fmt exakt`) müssen gleich sein.

### Verworfen

- Eigene Spiellogik in der Firmware neben `src/core/game`: zwei Regelwerke,
  die auseinanderlaufen.
- Alles in einem PoC (Kern, Aktionen, Untermenüs, Betreuung): zu groß für
  einen Schritt (Vorgabe des Nutzers).

## Ausblick: PoC 4 und PoC 5

Nicht Teil dieses Entwurfs; beim Abschluss gehen sie als Zeilen nach
[[todo]], ihre Fragen (unten „Folgefragen“) nach [[open-questions]].

**PoC 4 – Aktionen über die Tasten**

| Eintrag | Kern | danach |
|---|---|---|
| Spielen | `canPlay` → `play(skill)` (Y5) | „coming soon“ |
| Füttern | `canFeed` → `feed()` mit der Mahlzeit des Tieres (Fisch/Knochen) | `PET_EATING` |
| Sauber machen | `clean(q)` (Y8) | „coming soon“ |
| Baden | `canBath` → `bath()` | `PET_BATH` |
| Medizin | `canMedicine` → `giveMedicine()`; Ablehnung mit Grund | `PET_MEDICINE` |
| abgelehnt | `can…` false | `PET_REFUSE` (Symbol für den Grund: Bestellung) |

Dazu R im Zimmer für das Licht (`lightOff`, `lightOn`; Ablehnung „noch Tag“),
jeder Tastendruck als Blick (`noteLook`, B3), Ergebnis-Bild (Y6),
Einzeldruck beim Loslassen (F10). Test `test-poc4.ps1`.

**PoC 5 – Untermenüs und Betreuung**

- Futter-Menü: Fisch bzw. Knochen, Kuchen (`cake`, `kuchen_ab_hp`), Zurück
  ([[konzept_spiel_bedienung#Futter-Menü]]).
- Betreuung: Abgabe mit Nachfrage, Mindestdauer, Abholen mit Sperrcode
  L, R, M, Ende nach 8 h ([[konzept_spiel_bedienung#Betreuung und Sperrcode]]).
- Test `test-poc5.ps1`.

Danach offen (eigene Features): Spielstand und Heartbeat (F5), Minispiele,
Schwierigkeit über das versteckte Menü.

## Entscheidungen (vorläufig)

- **Branch und Entwurf:** `feature/game_core_loop_concept_3` vom PoC-2-Branch
  (`main` bleibt bis zum Merge unberührt), Größe „groß“ (Vorgabe des Nutzers).
- **Schnitt in drei PoCs:** PoC 3 Kern und Zeit, PoC 4 Aktionen über die
  Tasten, PoC 5 Futter-Menü und Betreuung. Warum: Vorgabe des Nutzers, der
  Umfang war für einen Schritt zu groß; jeder PoC ist am Gerät für sich
  prüfbar, und die Konsole macht den Kern schon in PoC 3 bedienbar.
- **Spielkern unverändert nutzen:** `src/core/game` bleibt bitgleich zum
  Simulator; die Firmware treibt ihn nur (Zeit, Abbildung aufs Bild, später
  Aktionen). Warum: Balancing und Simulator gelten dann auch am Gerät.
- **Zeitraffer-Faktor:** Nach jedem Start gilt Faktor 1 (Echtzeit); der
  Konsolenbefehl `time speed <faktor>` (ganze Zahl, 1–1440) stellt ihn um,
  `time speed` zeigt ihn. Warum: Empfehlung übernommen – das Gerät verhält
  sich nach jedem Start wie im Spiel, Tests setzen den Faktor selbst.
- **Tag und Nacht nach der Spieluhr:** Die Uhrzeit des Spiels ist
  Startuhrzeit + Spielminuten (so rechnet der Kern); im Zeitraffer laufen
  Schonzeit, Licht-Fenster, Schlaf und das Fenster (Sonne/Mond) mit, bei
  Faktor 1 entspricht sie der Wanduhr. Verworfen: Tag/Nacht immer nach
  local_time. Warum: Empfehlung übernommen – der Kern bleibt bitgleich zum
  Simulator, Nacht und Schlaf lassen sich im Zeitraffer testen.
- **Startuhrzeit über eine Konstante, im PoC 10:00:** `APP_GAME_START_CLOCK`
  in `h/app_config.h` legt die Uhrzeit fest, mit der die Spieluhr beim Wählen
  des Eis startet (PoC: 10:00); der Wert -1 heißt local_time (ohne gültige
  Zeit `simulation.start_uhrzeit`), das wird später eingeschaltet. Tests
  können die Uhrzeit zusätzlich über `start uhr=hh:mm` setzen. Warum:
  Vorschlag des Nutzers für bessere Testbarkeit – jeder Handtest beginnt am
  Vormittag, weit weg von Nacht und Licht-Fenster; die Ortszeit bleibt ohne
  Umbau möglich. Löst die vorher gewählte Ortszeit ab.
- **Mangel am Bild ab der mittleren Zone:** Hunger, Langeweile und Schmutz
  zeigt das Tier, sobald `deficit(c)` gilt (starke oder mittlere Zone,
  Standard Wert unter `hp.mittel_unter` 50); Müdigkeit und Häufchen ohne
  Zonen, sobald der Mangel besteht. Verworfen: erst in der starken Zone.
  Warum: Empfehlung übernommen – das Kind sieht den Mangel, sobald er HP
  kostet, bevor es ernst wird.
- **Konsole besitzt das Spiel:** Die Firmware hält eine
  `tama::console::Console`, die das Leben besitzt (Pet, Zufall, Start,
  Minuten). Jede serielle Zeile geht zuerst an sie; die bisherigen Befehle aus
  `src/commands.cpp` und `time speed` laufen über `Host::command`. Die Konsole
  bekommt zwei öffentliche Funktionen (Spielminuten vorrücken, Leben starten)
  für Echtzeit-Takt, Nachberechnung und Ei-Auswahl; das Bild liest
  `console.pet()`. Balancing-Parameter nach Namen kommen später. Verworfen:
  Pet in der Firmware mit eigenen Befehlen. Warum: Empfehlung übernommen –
  Gerät und Simulator sprechen dieselbe Sprache, das Tier ist in PoC 3 über
  `act` pflegbar, F2 ist zur Hälfte gebaut.
- **Gerätetest mit Vergleich gegen den Simulator:** `test-poc3.ps1` schickt
  dieselbe Befehlsfolge (Seed, Uhrzeit, `time warp`, `act`) an das Gerät und
  an `pflege_sim --console` und vergleicht die Statuszeilen in `fmt exakt`.
  Verworfen: nur Plausibilität am Gerät. Warum: Empfehlung übernommen – das
  beweist, dass der ESP32 bitgleich zum Simulator rechnet.
- **Seed über eine Konstante, im PoC fest:** `APP_GAME_SEED` in
  `h/app_config.h` legt den Seed beim Wählen des Eis fest (PoC: 1 wie
  `simulation.seed`, *Annahme* zum Wert); der Wert -1 heißt Seed aus der
  Hardware (`esp_random`), das wird später eingeschaltet. Der Seed steht im
  Log; Tests setzen ihn zusätzlich über `set seed` bzw. `start seed=…`.
  Verworfen: Seed immer aus der Hardware (Empfehlung), immer fest. Warum:
  Entscheidung des Nutzers, passend zur Startuhrzeit – jeder Handtest im PoC
  verläuft gleich, die Hardware-Quelle bleibt ohne Umbau möglich.
- *Annahme:* `time speed 0` hält die Spielzeit an (Vergleich mit dem
  Simulator ohne Echtzeit-Minuten).
- *Annahme:* Der bisherige Befehl `time` (Weltzeit) heißt `time world`; `time`
  allein zeigt die Spielzeit der Konsole. Jede serielle Zeile setzt die
  Leerlaufzeit zurück. Unbekannte Befehle antworten mit
  `> err command: unbekannt (<n> Zeichen)` ohne Echo (Passwortschutz), als
  Info-Zeile statt Warnung.
- *Annahme:* Die Schwierigkeit bleibt bis zum nächsten `start stufe=…` der
  Konsole (Vorgabe Normal); Entwicklung und Schlupf werden auch nach der
  Nachberechnung 2,1 s gezeigt.
- *Annahme:* Kein Spielstand in PoC 3: Nach einem Neustart beginnt das Spiel
  bei der Ei-Auswahl (Spielstand, Heartbeat, Aus-Zeit: F5).
- *Annahme:* Schwierigkeit Normal.
- *Annahme:* Log nur bei Ereignissen des Kerns (Schlupf, Stufe, Häufchen,
  krank, Schlaf, Tod, Engel, Zustandswechsel), nicht jede Spielminute; die
  Sekundenzeile `alive` bekommt die Werte dazu.

## Offene Fragen

(keine)

## Folgefragen (PoC 4)

Nicht nötig für PoC 3; wandern beim Abschluss nach [[open-questions]].

### Y5 Spielen ohne Minispiel

- **A:** zählt als voll gelungen (`play(1)`), kurz „coming soon“ – wie der
  Platzhalter im Konzept.
- **B:** Geschick zufällig.
- **C:** Geschick fest 0,5.

**Empfehlung:** A, so steht es im Konzept ([[konzept_spiel_bedienung#Platzhalter „coming soon“]]).

### Y6 Ergebnis-Bild nach einer Aktion

- **A:** etwa 2 s Ergebnis-Bild im Zimmer (`PET_EATING`, `PET_BATH`,
  `PET_MEDICINE`, `PET_REFUSE`; Spielen und Sauber machen „coming soon“ als
  Text), dann das Zimmer.
- **B:** sofort zurück ins Zimmer wie in PoC 2 (X2), nur eine Log-Zeile.

**Empfehlung:** A. Das Konzept verlangt das Ergebnis-Bild; die Bilder gibt es
in LUXEL schon. Das Symbol für den Grund einer Ablehnung fehlt noch
(Bestellung), bis dahin nur Kopfschütteln.

### Y8 Sauber machen

- **A:** entfernt alle liegenden Häufchen auf einmal.
- **B:** entfernt eines je Auswahl (das älteste).

**Empfehlung:** A. Bis zum Saubermach-Minispiel ist „einmal sauber machen“
die natürliche Erwartung; der Kern räumt je Häufchen (`clean(q)`) – die
Firmware ruft es für alle.

## Erkenntnisse

- **Spielkern und Konsole sind plattformneutral** und bauen schon unter
  `//...` für den ESP32; die Firmware nutzt sie noch nicht.
- **Brutdauer** (Standard 15–30 min) und **Stufendauern** (Baby 24 h, Kind
  72 h …) sind in Echtzeit lang: Für Tests braucht es Faktor und `time warp`.
- Die Konsole besitzt das Leben und steht vorne (unbekannte Befehle an
  `Host::command`); für den Echtzeit-Takt fehlen nur zwei öffentliche
  Funktionen.
- Die Zeit der Konsole ist heute nur der Lockstep (`time run`/`warp`); die
  Echtzeit mit Faktor ist neu.

- **Stand der Umsetzung:** Kern-Module (`src/core/gametime`,
  `src/core/pet:from_game`, Konsole mit `begin`/`advance`/`lifeCount`/
  `setEvents`/`Host::help`, `ui::Event::LifeStarted`), Firmware-Modul
  `src/gameplay.*` (Konsole, Spieluhr, Timer „gameminute“ und „overlay“),
  `tools/ps/test-poc3.ps1` (ersetzt `test-poc2.ps1`) und
  `tools/html-helper/poc3_state_machine.md` (ersetzt poc2) gebaut; Build,
  Fachtests und Simulator-Tests grün; der Gerätetest `test-poc3.ps1` läuft am
  Board vollständig durch (Antworten bitgleich zum Simulator, Bild folgt dem
  Kern, Zeitraffer, Light Sleep mit Nachberechnung, Tod und Reset, keine
  warn/error-Zeilen). Auch Echtzeit-Minuten und Nachberechnung sind bitgleich
  zum Simulator (gleiche Vorgeschichte plus `time warp <n>`); der Test stellt
  am Ende Faktor 1 wieder her, auch bei Abbruch.
- Tag/Nacht des Fensters schaltet bis zu 1 s verzögert (Prüfung im
  Sekundentakt); die Schlupf-Anzeige verdeckt einen Mangel bis zu 2,1 s (Vorrang).
- Ein schlafendes Board verschluckt die erste Zeile (sie weckt es nur): Der
  Gerätetest schickt vor dem `reboot` ein `wake`. Der PoC-2-Test hatte dieselbe
  Lücke und lief nur bei wachem Board.
- `set hp 0` tötet das Tier nicht sofort (der Kern macht es krank); der
  Gerätetest erreicht den Tod mit `time warp 7d` ohne Pflege.
- Mehr als zwei Häufchen zeigt das Zimmer nicht (`visu::setPoo`, Platz für 2).
- `simulation.start_uhrzeit` steht nicht in der Firmware-Balance; der
  Rückfall ohne Uhr nimmt den Schema-Standard 15:00 als Konstante.

## Doku-Impact

Beim Abschluss voraussichtlich betroffen:

- [[spec_state_machine]] (Pet-Zustand aus dem Kern statt Zeitachse, Vorrang)
- [[arch_firmware]] (Spielzeit, Timer „gameminute“, Faktor, Nachberechnung,
  Konsole, Log-Zeilen, `test-poc3.ps1`)
- [[arch_visu]], [[spec_visu]] (Status mit echten Werten, Häufchen, Lampe)
- Spielkern/Konsole: Konsole am Gerät, Befehl für den Faktor
  (`PROTOCOL.md`)
- [[howto_build_flash]] (Test PoC 3, `PoC 3 started`), [[howto_tasten_diagramm]],
  [[spec_tasten_diagramm]] (Link auf `poc3_state_machine.md`), `PROTOCOL.md`
  (Gastgeber-Haken `help`, Firmware-Befehle, `B_*` bis 500 ms Druck, sonst
  Halten), [[decisions]], [[todo]] (PoC 4 und 5),
  [[open-questions]] (Y5, Y6, Y8)

## Tasks

T1–T6 umgesetzt (Go des Nutzers), Gerätetest am Board bestanden.

- **T1 Diagramm** – `tools/html-helper/poc3_state_machine.md` (Screens wie
  PoC 2; Pet-Ebene aus dem Kern statt Zeitachse).
- **T2 Spielzeit** – Modul in `src/core` (plattformneutral): Echtzeit µs ×
  Faktor → volle Spielminuten, Rest mitführen; Fachtests.
- **T3 Abbildung Kern → Bild** – reine Funktion (Kern-Zustand → `PET_*`,
  Stufe), Fachtests mit dem Vorrang.
- **T4 Firmware** – `h/app_config.h`: `APP_GAME_START_CLOCK` (10:00) und
  `APP_GAME_SEED` (1), je -1 = local_time bzw. `esp_random`.
  `src/app.cpp`: Kern statt Zeitachse, Timer „gameminute“,
  Nachberechnung nach dem Light Sleep, Status mit echten Werten, Häufchen
  und Lampe an `visu`; Aktionsmenü unverändert ohne Wirkung.
- **T5 Konsole am Gerät** – `src/core/console`: öffentliche Funktionen
  Minuten vorrücken und Leben starten (Fachtests im Simulator unverändert
  grün); Firmware-Gastgeber mit `Host::command` für die Befehle aus
  `src/commands.cpp` und `time speed`.
- **T6 Gerätetest** – `tools/ps/test-poc3.ps1` (ersetzt `test-poc2.ps1`)
  mit Vergleich der Statuszeilen gegen `pflege_sim --console`.
