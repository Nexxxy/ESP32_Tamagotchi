---
type: spec
topic: spiel
status: aktuell
teil_von: spec_state_machine
---

# Screen-Maschine

`ui::Machine(pet::Pet&)` hält den Screen und verändert das Tier. Sie startet auf
der Ei-Auswahl (Kätzchen) und entfernt das Tier. Ein geladener Spielstand setzt sie mit
`restore(species, inDaycare)` statt dessen direkt auf das Zimmer bzw. die Betreuungs-Szene (kein
Ereignis; das Ei-Cursor steht auf der Art). Ein Aufruf `handle(Event)`
liefert ein `Result`. Das Verhalten ist eine **Tabelle** `kRows[]` (Screen ×
Ereignis × Bedingung → Aktion, Ziel-Screen) in `machine.cpp`; die erste passende
Zeile gilt, ein Ereignis ohne Zeile tut nichts.

**Screens** (`ui::Screen`) und ihre Namen im Diagramm und Log (`screenName()`):

| Screen | Name | Was zu sehen ist |
|---|---|---|
| `EggSelect` | `EGG_CAT`, `EGG_DOG`, `EGG_OWL` (je nach Cursor) | Ei-Auswahl als Ring ([[spec_visu#Tier]], `showEgg`) |
| `DifficultyMenu` | `DIFF_EASY`, `DIFF_NORMAL`, `DIFF_HARD`, `DIFF_ULTRA`, `DIFF_BACK` (je nach Cursor) | der versteckte Grad-Ring (`showMenu(Difficulty, Cursor)`) |
| `ResetConfirm` | `RESET_CONFIRM` | die Reset-Frage (`showScreen(Reset)`, Balken) |
| `Room` | `ROOM` | das Zimmer `current_room` mit dem Tier (meist `Home`, bei wirkender Medizin `Sickroom`, auch auf dem Weg dorthin); während L+R für den Reset gehalten wird, liegt der Reset-Screen darüber |
| `Status` | `STATUS` | Status-Ansicht ([[spec_visu#Overlays und Screens]], `showStatus`) |
| `ActionMenu` | `MENU_PLAY`, `MENU_FEED`, `MENU_CLEAN`, `MENU_BATH`, `MENU_MEDICINE`, `MENU_DAYCARE`, `MENU_BACK` (je nach Cursor) | Aktionsmenü als Ring (`showActionMenu`) |
| `FoodMenu` | `MENU_FOOD_MEAL`, `MENU_FOOD_CAKE`, `MENU_FOOD_BACK` (je nach Cursor, unabhängig von der Art) | Futter-Menü als Ring (`showMenu(Food, Cursor)`) |
| `Confirm` | `MENU_CONFIRM_NO`, `MENU_CONFIRM_YES` (je nach Cursor) | die Rückfrage „Wirklich abgeben?“ als Ring (`showMenu(Confirm, Cursor)`) |
| `Daycare` | `DAYCARE` | die Betreuungs-Szene: das Zimmer ohne Tier mit dem Zettel an der Tür und den Punkten des Sperrcodes (`setDoorNote`, `showMenu(Lock, Fortschritt)`); der Fortschritt steht im Log (`code=<n>/3`) |
| `Result` | `RESULT` | das Ergebnis einer Aktion: das Zimmer der Aktion mit dem Tier im Ergebnis-Zustand (Fressen, Baden, Medizin, Spielen, Ablehnung; bei Sauber machen der normale Zustand) und dem Symbol des Grundes; auch während des Hinwegs. Beim Spielen dazwischen die Runde eines Minispiels ([[#Spielen]]). In der Betreuung die Restzeit-Box (`showInfoBox`) in der Szene |
| `DisplayOff` | `DISPLAY_OFF` | nichts: Display aus, Gerät im Light Sleep |

**Ereignisse** (`ui::Event`): `L`, `M`, `R` (Druck), `HoldLR` (L und R zusammen
5 s gehalten, [[#Halte-Erkenner]]), `HoldLRLong` (L und R 6 s), `HoldM` (M 6 s, nur in der Reset-Frage),
`ResetTimeout` (die Frage wartet 10 s ohne gehaltenes M), `IdleTimeout` (die Ruhezeit ohne Tastendruck ist
abgelaufen), `Wake` (Wecken ohne Druck, z. B. durch die serielle Eingabe),
`LifeStarted` (ein Befehl der Konsole, `start` oder `reset`, hat ein Leben begonnen; die App
speist es ein, wenn sich `Console::lifeCount()` ändert) und die zwei Enden des
Ergebnis-Bildes: `ResultShown` (eine Aktion hat ein Ergebnis-Bild gestartet, Zimmer → Result) und
`ResultDone` (das Bild ist vorbei, Result → Zimmer bzw. Betreuungs-Szene; die App speist es ein, wenn `gameplay`
das Ende meldet). Dazu die zwei Wechsel der Betreuung, die der Spielkern vollzieht: `DaycareStarted` (das Tier ist
abgegeben) und `DaycareEnded` (es ist zurück, durch Abholen oder die Höchstdauer). Die Maschine merkt sich
„in Betreuung“ ausschließlich über diese zwei Ereignisse; ein neues Leben (`LifeStarted`) und der Reset löschen es.
Die App speist sie ein, gleich ob die Tasten, ein Konsolenbefehl `act abgabe`/`abholen` oder die Höchstdauer den
Wechsel ausgelöst haben ([[arch_spielablauf#Futter-Menü und Betreuung]]).

Ein **Druck** (`L`, `M`, `R`) zählt beim Loslassen der Taste, nicht beim Drücken
([[#Halte-Erkenner]]); ein virtueller Druck ohne Dauer zählt sofort, ein virtuelles Halten wie ein echtes
([[#Virtuelle Tasten]]).

**Bedingungen** der Zeilen, gegen das Tier zum Zeitpunkt des Ereignisses:
*lebt* (es gibt ein Tier, nicht am Ende), *am Ende* (Geist oder Engel), *hat Tier*
(lebend oder am Ende), *kein Tier*; am Cursor: *auf Füttern*, *auf Betreuung*, *auf Zurück* (im
Aktionsmenü bzw. im Futter-Menü), *auf Nein* (in der Rückfrage), *auf dem Eulen-Ei* (Ei-Auswahl), *auf
Zurück* im Grad-Ring; *in Betreuung* (die gemerkte Betreuung).

**Verhalten** (die erste passende Zeile der Tabelle gilt: die Zeilen mit Cursor oder Betreuung stehen vor den allgemeinen):

| Screen | Ereignis | Bedingung | Wirkung |
|---|---|---|---|
| Ei-Auswahl | `L` / `R` | – | Cursor zurück / weiter (mit Umlauf) |
| Ei-Auswahl | `M` | – | Tier als Ei der gewählten Art starten, weiter zum Zimmer |
| Zimmer | `L` | lebt | Status-Ansicht |
| Zimmer | `M` | lebt | Aktionsmenü, Cursor auf Spielen |
| Zimmer | `R` | lebt | bleibt im Zimmer; `Result::lightToggle` meldet „Licht schalten“ (die App führt es aus, auch im Ei) |
| Ei-Auswahl | `HoldLR` | auf dem Eulen-Ei | Grad-Ring, Cursor auf dem gültigen Grad |
| Grad-Ring | `L` / `R` | – | Cursor zurück / weiter (mit Umlauf) |
| Grad-Ring | `M` | auf Zurück | Ei-Auswahl, der Grad bleibt |
| Grad-Ring | `M` | sonst | Grad übernehmen (`difficultyChosen`), Ei-Auswahl auf dem Eulen-Ei |
| Zimmer | `HoldLRLong` | hat Tier (lebend oder am Ende) | Reset-Frage |
| Reset-Frage | `HoldM` | – | Reset: Tier entfernen, Ei-Auswahl auf dem Kätzchen (der Grad bleibt) |
| Reset-Frage | `L`, `M`, `R`, `ResetTimeout` | – | zurück ins Zimmer, nichts passiert (auch M zu früh losgelassen ist ein Druck) |
| Reset-Frage | `DaycareStarted` | – | „in Betreuung“ merken, Betreuungs-Szene |
| Zimmer | `R`, `L`, `M` am Ende | – | nichts |
| Zimmer | `ResultShown` | – | Ergebnis-Bild (Screen `Result`) |
| Ergebnis-Bild | `ResultDone` | in Betreuung | zurück in die Betreuungs-Szene |
| Ergebnis-Bild | `ResultDone` | – | zurück ins Zimmer |
| Ergebnis-Bild | `L`, `M`, `R`, `HoldLR` | – | nichts (das Ergebnis läuft vollständig, auch auf dem Hinweg) |
| Status-Ansicht | `L`, `M`, `R` | – | zurück ins Zimmer |
| Aktionsmenü | `L` / `R` | – | Cursor zurück / weiter (mit Umlauf) |
| Aktionsmenü | `M` | auf Füttern | Futter-Menü, Cursor auf der Mahlzeit |
| Aktionsmenü | `M` | auf Betreuung | Rückfrage, Cursor auf „Nein“ |
| Aktionsmenü | `M` | auf Zurück | zurück ins Zimmer |
| Aktionsmenü | `M` | sonst | zurück ins Zimmer; der Eintrag wird im `Result` gemeldet (die App führt die Aktion aus, [[arch_spielablauf#Aktionen mit den Tasten]]) |
| Futter-Menü | `L` / `R` | – | Cursor zurück / weiter (mit Umlauf) |
| Futter-Menü | `M` | auf Zurück | Aktionsmenü, Cursor auf Füttern |
| Futter-Menü | `M` | sonst | zurück ins Zimmer; Mahlzeit oder Kuchen wird im `Result` gemeldet (`foodChosen`, `food`; die App füttert) |
| Rückfrage | `L` / `R` | – | Cursor zurück / weiter (mit Umlauf) |
| Rückfrage | `M` | auf Nein | Aktionsmenü, Cursor auf Betreuung |
| Rückfrage | `M` | sonst („Ja“) | zurück ins Zimmer; die Abgabe wird im `Result` gemeldet (`daycareChosen`; die App gibt ab) |
| Zimmer, Status-Ansicht, Aktionsmenü, Futter-Menü, Rückfrage, Ergebnis-Bild | `DaycareStarted` | – | „in Betreuung“ merken, Betreuungs-Szene (Code 0) |
| Betreuungs-Szene | `L`, `M`, `R` | – | ein Schritt des Sperrcodes (s. u.) |
| Betreuungs-Szene | `ResultShown` | – | Ergebnis-Bild (die Restzeit-Box) |
| Betreuungs-Szene, Ergebnis-Bild | `DaycareEnded` | – | „in Betreuung“ löschen, Zimmer |
| Betreuungs-Szene | `HoldLR`, `ResultDone` | – | nichts (kein Reset in der Betreuung) |
| Ei-Auswahl, Grad-Ring, Zimmer, Reset-Frage, Status-Ansicht, Aktionsmenü, Futter-Menü, Rückfrage, Betreuungs-Szene, Ergebnis-Bild | `IdleTimeout` | – | Display aus (`DisplayOff`); der Screen wird nicht gemerkt, der Sperrcode steht wieder auf 0 |
| Display aus | `DaycareStarted`, `DaycareEnded` | – | nur „in Betreuung“ setzen bzw. löschen, der Screen bleibt `DisplayOff` |
| Display aus | `L`, `M`, `R`, `Wake` | in Betreuung | Betreuungs-Szene, Code 0; der Druck zählt nicht für den Code |
| Display aus | `L`, `M`, `R`, `Wake` | hat Tier | Zimmer; der Druck tut sonst nichts |
| Display aus | `L`, `M`, `R`, `Wake` | kein Tier | Ei-Auswahl, der Ei-Cursor bleibt auf dem zuletzt gewählten Ei |
| Ei-Auswahl, Grad-Ring | `LifeStarted` | – | Tier als Ei der gewählten Art starten, Zimmer |
| Zimmer, Reset-Frage, Status-Ansicht, Aktionsmenü, Futter-Menü, Rückfrage, Betreuungs-Szene, Ergebnis-Bild | `LifeStarted` | – | Tier neu starten (gleiche Art), „in Betreuung“ löschen, Zimmer |
| Display aus | `LifeStarted` | – | Tier starten (gleiche Art, ohne Tier das gewählte Ei), der Screen bleibt `DisplayOff` |

Das Aktionsmenü und die Status-Ansicht sind in jeder Zimmer-Variante erreichbar
(Ei, Schlüpfen, alle lebenden Zustände), nicht am Ende. Das Wecken führt immer ins
Zimmer, in die Betreuungs-Szene bzw. in die Ei-Auswahl; ein offenes Menü ist danach geschlossen.

**Sperrcode:** In der Betreuungs-Szene zählen `L`, `M` und `R` nur für den Code **L, R, M**. Jeder Druck ist
ein Schritt (`codeChanged`, der Fortschritt 0 bis 3 steht in `codeProgress()`). Der vollständige Code
meldet `pickupRequested` (die App entscheidet, ob das Tier abgeholt wird: erst nach der Mindestdauer,
sonst zeigt sie die Restzeit-Box); der **erste falsche Druck** meldet sofort `codeWrong` (die Restzeit-Box).
Nach beidem steht der Code wieder auf 0. Der Code lebt nur in der Szene: Display aus, ein Ergebnis-Bild und ein neues Leben
setzen ihn zurück. Die Szene sitzt nicht fest: Das Lebensende wartet in der Betreuung bis zur Rückkehr
([[spec_pflege_sim#Lebensende in der Betreuung]]), Mindest- und Höchstdauer laufen normal ab.

**`Result`** (die Struktur, nicht der Screen) meldet, was sich beim `handle` geändert hat:
`screenChanged` (anderer
Screen), `selectionChanged` (ein Ring-Cursor bewegt, oder beim Reset
zurückgesetzt), `petChanged` (Tier gestartet oder entfernt), `woke` (das Display ist
wieder an: `DisplayOff` verlassen), `menuItemChosen` mit `chosenItem` (M auf einem
Eintrag, den die App ausführt: nicht `Feed`, `Daycare`, `Back`, die ein Menü öffnen oder schließen),
`lightToggle` (R im Zimmer), `difficultyChosen` (ein Grad im Grad-Ring), `foodChosen` mit `food` (Mahlzeit oder Kuchen), `daycareChosen` („Ja“ der
Rückfrage), `pickupRequested` (der Sperrcode ist vollständig), `codeWrong` (der erste falsche Druck) und
`codeChanged` (jeder Druck des Sperrcodes, damit er als Änderung zählt); `any()` ist wahr, wenn eines gilt. Die
App zeigt und loggt nur bei `any()`.

**Reihenfolge in der App** bei jedem Druck: Nachrechnen (falls das Display aus war), Blick
([[arch_spielablauf#Aktionen mit den Tasten]]), dann die Maschine. Ein Druck, den die Maschine
ignoriert (z. B. in `Result`), zählt trotzdem als Blick und setzt die Ruhezeit zurück; er
hat nur keine Wirkung auf den Screen. **Im Weg durch die Tür** (Abgabe und Heimkehr) erreichen `L`, `M`, `R`,
`HoldLR`, `HoldLRLong` und `HoldM` die Maschine gar nicht: Die App hält sie vor der Maschine zurück, der Druck zählt nur als Blick; so
zählt kein Schritt des Sperrcodes, bevor seine Punkte zu sehen sind. Die Wege zwischen den Zimmern sperren die
Tasten nicht.

Die App loggt (Details [[arch_firmware_log]]): `ui: R -> ROOM` (R im Zimmer),
`ui: result -> RESULT` (Ergebnis-Bild beginnt), `ui: result end -> ROOM` (es ist vorbei),
`ui: daycare in -> DAYCARE` bzw. `ui: daycare out -> ROOM` (Wechsel der Betreuung), `ui: L -> DAYCARE code=1/3`
(Schritt des Sperrcodes) und auf Debug-Ebene `ui: L ignored in RESULT` für einen Druck ohne Wirkung bzw.
`ui: L ignored (door walk)` für einen Druck im Weg durch die Tür.

## Grad-Ring

Der Ring ist am Eulen-Ei versteckt (`HoldLR`; an den anderen Eiern wirkungslos). Er öffnet auf dem
gültigen Grad, ohne Wahl auf Normal. Die App schreibt einen gewählten Grad in den Speicher
(`ui: difficulty <easy|normal|hard|ultra>`); er gilt für jedes danach mit den Tasten begonnene
Leben, auch nach Reset und Neustart. Das Grad-Symbol steht klein in der Ei-Auswahl (gewählter Grad)
und in der Status-Ansicht (Grad des laufenden Lebens). Auf Leicht hat das Aktionsmenü sechs
Einträge ohne „Betreuung“.

## Reset

Der Reset gilt im Zimmer mit Tier, lebend oder am Ende (Engel, Geist), nicht in Menü, Status,
Ergebnis-Bild oder Betreuung. Ablauf:

1. L und R 6 s halten. Ab 1 s zeigt die Anzeige den Reset-Screen mit Fortschrittsbalken über dem
   Zimmer (`ui: reset hold`); Loslassen davor bricht ab.
2. Bei 6 s kommt die Frage (`ui: reset confirm`); der Balken zählt die 10 s Frist ab.
3. M 6 s halten: Leben und Spielstand sind gelöscht, der Grad bleibt, Ei-Auswahl (`ui: reset done`).
   Das Loslassen von M zählt nicht als Druck. Die Frist gilt nicht, solange M gehalten wird.

Jeder Druck, die 10 s ohne M, Ruhezeit (Display aus), ein von außen begonnenes Leben, eine Abgabe
und ein zu frühes Loslassen brechen ab, nichts passiert
(`ui: reset cancelled <released|blocked|timeout|button|idle|life|daycare>`).

## Spielen

M auf `MENU_PLAY` führt ins Zimmer und, wenn die Aktion erlaubt ist, sofort in den Screen `Result`
(`ResultShown`). Er bleibt `Result` vom Druck bis zum Ende, die Screen-Maschine kennt dafür weder einen
eigenen Screen noch ein eigenes Ereignis:

1. Overlay `PlayWalk`: Das Tier geht in den Playroom. Die Tasten tun nichts, sie zählen als Blick.
2. Die Runde eines Minispiels ([[spec_minigame]]): Die Tasten steuern das Spiel und erreichen die
   Screen-Maschine nicht. Das Display bleibt an, die Ruhezeit läuft nicht.
3. Nach der Runde verbucht der Kern, das Tier freut sich (Overlay `Play`, `PET_HAPPY`) und geht mit
   `ResultDone` an seinen Ruheort zurück ([[spec_state_machine#Zimmer des Tieres]]).

Geht das Display auf dem Hinweg aus oder wird die Runde abgebrochen, ist die Aktion nicht verbucht.
Eine Ablehnung läuft wie bei jeder anderen Aktion, ohne Runde. Ablauf und Verbuchung:
[[arch_minigame#Spielen über das Menü]].

## Nachberechnung nach dem Schlaf

Im Light Sleep rechnet der Kern nicht von selbst weiter (der Timer „gameminute“ weckt
das Gerät nicht, [[arch_spielablauf#Ruhezustand und Light Sleep]]). Beim Wecken fragt die
Firmware die Spieluhr, wie viele ganze Spielminuten seit der letzten Rechnung fällig
sind (`esp_time` läuft im Light Sleep weiter), und lässt den Kern sie in einem Zug
rechnen, **bevor** sie das Ereignis `Wake` bzw. den Druck an die Screen-Maschine gibt.
Es ist derselbe Minutenschritt wie im Wachbetrieb und bei `time warp` (s. „Eine Zeit,
ein Weg“ oben); das Tier trifft danach den Zustand, den es nach der Uhr haben muss,
auch wenn die Zeit mehrere Stufen oder das Ende überspannt (in der Betreuung wartet das
Lebensende bis zur Rückkehr). Ein Stufenwechsel, der dabei auftritt, wird vorgemerkt und gezeigt,
sobald das Zimmer zu sehen und hell ist ([[spec_state_machine#Schlüpfen und Entwicklung]]).

**Aus-Zeit.** Nach einem Neustart mit Spielstand rechnet der Kern die Zeit seit dem letzten
Speichern mit den Schutzregeln nach (Spielminute steht, Bedürfnisse sinken gebremst, kein HP-Verlust,
kein Altern, danach Schonfrist, Betreuung endet nach echter Zeit). Die Aus-Dauer sind ganze Minuten
Echtzeit aus der `world_time`; ist sie unbekannt oder läuft die Uhr zurück, zählt sie als 0
([[arch_spielablauf_speicher#Boot mit Spielstand]], Regeln: [[konzept_spiel_tag#Wenn das Gerät aus ist]]).

## Halte-Erkenner

`input::HoldDetector(buttonMask, holdMs)` (`src/core/input/hold.h`, nur Header,
plattformneutral) erkennt das Halten einer Tastenkombination. Die Masken sind die
von `buttons::mask`: L = 1, M = 2, R = 4.

- `update(heldMask, dtMs)` bekommt den entprellten Haltezustand aller Tasten
  (`buttons::held()`) und die seit dem letzten Aufruf vergangene Zeit.
- Es liefert `true` **genau einmal je Griff**: wenn **genau** die konfigurierte
  Kombination (keine weitere Taste) ununterbrochen mindestens `holdMs` gehalten
  wird. Danach schweigt es, bis die Kombination verlassen und erneut gehalten wird.
- Die verstrichene Zeit sättigt bei `holdMs`; eine leere Maske löst nie aus.
- `reset()` vergisst den laufenden Griff.

`elapsedMs()` liefert die bisherige Haltezeit (für den Balken), `fired()`, ob sie erreicht ist.
Die Firmware nutzt drei Erkenner: L+R 5000 ms (`HoldLR`), L+R 6000 ms (`HoldLRLong`) und M 6000 ms
(`HoldM`, nur in der Reset-Frage gefüttert, ein vorher gehaltenes M zählt nicht).
**Einzeldruck beim Loslassen:**
Der Tasten-Treiber meldet einen einzelnen Druck erst, wenn die Taste losgelassen wird,
gleich wie lang sie gehalten war (`input::SinglePress`, `src/core/input/single_press.h`,
[[arch_firmware#Tasten]]). Ein Griff, bei dem zu irgendeinem Zeitpunkt eine zweite
Taste unten war (L+R für den Reset oder das versteckte Menü), ergibt keinen Einzeldruck:
Beim Greifen von L und R entstehen kein `L` und kein `R`. `HoldLR` hat im Zimmer keine Wirkung,
`HoldLRLong` im Ergebnis-Bild, in Menüs und in der Betreuungs-Szene nicht.

## Virtuelle Tasten

Die serielle Konsole drückt und hält Tasten über denselben Weg wie die echten
(`buttons::injectPress`/`injectHold`, [[arch_firmware#Tasten]]); die Screen-Maschine
und der Halte-Erkenner sehen keinen Unterschied; ein virtueller Druck ohne Dauer zählt sofort
(es gibt kein Loslassen). Die Befehle haben die Schreibweise der
Auslöser im [[spec_tasten_diagramm|Tasten-Diagramm]] mit einem führenden `>`
(Parser `input::parseButtonCommand`, `src/core/input/virtual_buttons.h`):

| Befehl | Wirkung |
|---|---|
| `>L`, `>M`, `>R` | Druck der Taste |
| `>L+R 5s`, `>M 6s` | Halten der Taste bzw. Kombination für n Sekunden |
| `>L+R` | Kombination ohne Dauer: Halten für 5 s |

- **Dauer:** größer 0 und höchstens 600 s; Dezimalpunkt erlaubt, höchstens drei
  Nachkommastellen; das `s` ist optional. Eine einzelne Taste mit Dauer ist ein Halten,
  ohne Dauer ein Druck.
- **Schreibweise:** Tasten ohne Groß-/Kleinschreibung, Reihenfolge egal (`>R+L` ist `>L+R`);
  eine wiederholte oder unbekannte Taste ist ein Fehler. Kein Leerzeichen zwischen `>` und den
  Tasten; die Dauer ist das zweite Wort.
- **Halten:** dauert genau `ceil(ms / Abfrageperiode)` Abfragen und gehört zum Griff wie eine
  echte Taste: Das Halten **einer** Taste zählt beim Loslassen als ein Druck, das einer
  Kombination oder mit einer zweiten (echten oder virtuellen) Taste nicht
  ([[#Halte-Erkenner]]). Der weckende Griff zählt auch virtuell nicht (`swallowPress`). Ein
  neues Halten ersetzt ein laufendes.
- **Fehler:** ungültige Eingabe antwortet `> err button: Aufruf >L | >M | >R | >L+R 5s`.
- **Konsolenbefehle `B_L`, `B_M`, `B_R`, `B_LR [ms]` und `btn <L|M|R|LR> [ms]`:** gleicher
  Weg; bis 500 ms ein Druck, länger ein Halten ([[arch_firmware_konsole]]).
- **In der Runde eines Minispiels** zählt ein Druck beim Drücken, nicht beim Loslassen; `>…` und
  `B_…` steuern dann das Spiel, ein Druck ohne Dauer gilt mindestens 20 ms als gehalten, ein Halten
  genau seine Dauer ([[arch_firmware#Schnelle Tasten in der Runde]]). `btn` ist in der Runde nicht
  erlaubt.
