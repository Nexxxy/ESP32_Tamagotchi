---
type: plan
topic: spiel
status: aktiv
---

# Entwurf: Game-Core-Loop PoC 5 – Futter-Menü und Betreuung

> **Entwurf.** Einzige Stelle, an der während der Planung geschrieben wird.
> Zeigt den aktuellen Stand der Idee (überschreiben, nicht anhängen) und wird
> bei `/feature-finish` aufgelöst.
> Branch `feature/poc5_food_daycare` · Basis `c9d24c9`

## Ziel / Problem

Der dritte Schritt des Game-Core-Loops (PoC 3 Spielkern, PoC 4 Aktionen über
die Tasten, PoC 5 Untermenüs). Am Gerät soll mit den drei Tasten gehen:

- **Futter-Menü:** „Füttern“ im Aktionsmenü füttert nicht mehr sofort, sondern
  öffnet einen Ring mit der Mahlzeit des Tieres (Fisch für Kätzchen und Eule,
  Knochen für den Hund), Kuchen und Zurück. Die Auswahl steht beim Öffnen auf
  der Mahlzeit; M bietet das Futter an, „Zurück“ führt ins Aktionsmenü auf
  „Füttern“ ([[konzept_spiel_bedienung#Futter-Menü]],
  [[konzept_spiel_werte#Futter]]).
- **Betreuung:** neuer Eintrag „Betreuung“ im Aktionsmenü (zwischen Medizin und
  Zurück, dann sieben Einträge), Rückfrage „Wirklich abgeben?“, danach die
  Betreuungs-Szene (leeres Zimmer, Zettel an der Tür). Dort zählen alle drei
  Tasten nur für den Sperrcode L, R, M; vor der Mindestdauer
  (`betreuung.min_dauer`) nimmt das Gerät den Code nicht an; nach der
  Höchstdauer (`betreuung.max_dauer`) steht das Tier von selbst wieder im
  Zimmer ([[konzept_spiel_bedienung#Betreuung und Sperrcode]],
  [[konzept_spiel_tag#Betreuung]]).
- **Nacht-Szene:** Die Tests erreichen die Nacht bisher nur in Teilen
  (`rooms.txt` alle Zimmer bei Lampe an, `poc4.txt` die Lampe im Ei,
  `test-poc3.ps1` nur die Log-Zeile `game: window -> night`; `test-poc4.ps1`
  bleibt am Tag). PoC 5 prüft Lampe aus und an in `Home`, Nachtschlaf,
  Fressen in der `Kitchen` und die Betreuung nachts und macht das gedimmte
  Zimmer sichtbar (Screenshots im PC-Simulator, Pause zum Hinsehen im
  Gerätetest).
- Ein Gerätetest `test-poc5.ps1` und ein PC-Skript `poc5.txt` wie bei PoC 4.

## Lösungsskizze

### Spielkern und Konsole

Bleiben im Wesentlichen, wie sie sind: Kuchen (`Pet::cake`, `canCake`), Abgabe
(`daycareStart`), Abholen (`canDaycareEnd`, `daycareEnd`) und das Ende nach der
Höchstdauer (im Minuten-Schritt, also auch beim Nachrechnen nach dem Light
Sleep) gibt es schon. Tasten und Konsole gehen weiter über `Console::act`
(PoC-4-Regel: eine Tasten-Aktion bleibt bitgleich zur Konsolen-Aktion). Drei
Ergänzungen:

- **Lebensende wartet in der Betreuung** (AE7, Regeländerung, T1): das Ende
  tritt erst im ersten Minuten-Schritt nach der Rückkehr ein.
- `Pet::daycareMinutesToReturn()` (nur lesend) für die Restzeit-Box.
- Kuchen-Grund geteilt in `cake_weak` (zuerst) und `full` (T3).

### Screen-Maschine (`src/core/ui`)

- `MenuItem` um `Daycare` erweitert: Spielen, Füttern, Sauber machen, Baden,
  Medizin, Betreuung, Zurück.
- **`FoodMenu`**: eigener Ring mit drei Einträgen `Meal`, `Cake`, `Back`;
  welche Mahlzeit (Fisch oder Knochen) zu sehen ist, entscheidet die Anzeige
  nach der Art, der Ring ist für alle gleich. Öffnen auf `Meal`.
- **`Confirm`**: eigener Ring `No`, `Yes`; öffnet auf `No`, „Nein“ führt ins
  Aktionsmenü auf „Betreuung“, „Ja“ gibt ab.
- **`Daycare`**: die Szene; L, R, M gehen in den Sperrcode (Fortschritt 0..3).
  Der vollständige Code meldet „abholen“ an die App; der erste falsche Druck
  meldet sofort „falsch“; danach steht der Code auf 0. Beides kann in die
  Restzeit-Box führen (s. Gameplay).
- Die Maschine merkt sich „in Betreuung“ (`daycare_`), gesetzt nur über die
  Ereignisse von außen **`DaycareStarted`** und **`DaycareEnded`**. Die App
  meldet sie, sobald der Spielkern den Modus wechselt, gleich ob durch die
  Tasten, die Konsole (`act abgabe`/`abholen`) oder die Höchstdauer.
  `RestartPet` und `ResetPet` löschen `daycare_` in jedem
  Screen.
- Die Tabelle bekommt neben den Tier-Bedingungen Bedingungen am Cursor
  (`OnFeed`, `OnDaycare`, `OnBack` im Aktionsmenü, `OnBack`/`OnNo` in den neuen
  Ringen) und die Bedingung `InDaycare`. Die Wahl des Rings in
  `Machine::handle` richtet sich nach dem Screen (Eier, Aktionsmenü, Futter,
  Rückfrage).
- `Result` bekommt die Felder `daycareChosen` (Rückfrage „Ja“),
  `foodChosen` (Meal/Cake), `pickupRequested`, `codeWrong` und `codeChanged` (damit ein
  Code-Schritt als Änderung zählt und `ui: … code=<n>/3` nicht als „ignored“
  im Log steht).

Tabelle (neue und geänderte Zeilen; **Reihenfolge zählt**, die erste passende
Zeile gewinnt: die `InDaycare`- und Cursor-Zeilen stehen vor den allgemeinen):

| von | Ereignis | Bedingung | Aktion | nach |
|---|---|---|---|---|
| ActionMenu | M | OnFeed | Futter-Cursor auf `Meal` | FoodMenu |
| ActionMenu | M | OnDaycare | Rückfrage-Cursor auf `No` | Confirm |
| ActionMenu | M | OnBack | – | Room |
| ActionMenu | M | sonst | meldet den Eintrag | Room |
| FoodMenu | L / R | – | Cursor | FoodMenu |
| FoodMenu | M | OnBack | Aktionsmenü-Cursor auf Füttern | ActionMenu |
| FoodMenu | M | sonst | meldet Meal bzw. Cake | Room |
| Confirm | L / R | – | Cursor | Confirm |
| Confirm | M | OnNo | Aktionsmenü-Cursor auf Betreuung | ActionMenu |
| Confirm | M | sonst | meldet die Abgabe | Room |
| Room, Status, ActionMenu, FoodMenu, Confirm, Result | DaycareStarted | – | `daycare_` an, Code 0 | Daycare |
| Daycare | L / R / M | – | Code-Schritt; richtig bei 3: meldet Abholen; falsch: meldet falsch; dann Code 0 | Daycare |
| Daycare, Result | DaycareEnded | – | `daycare_` aus | Room |
| Daycare | ResultShown | – | – | Result |
| Result | ResultDone | InDaycare | – | Daycare |
| DisplayOff | DaycareStarted / DaycareEnded | – | `daycare_` an / aus (kein Log als Änderung) | DisplayOff |
| DisplayOff | L, M, R, Wake | InDaycare | aufwachen, Code 0 | Daycare |
| FoodMenu, Confirm, Daycare | IdleTimeout | – | (Code 0) | DisplayOff |
| FoodMenu, Confirm, Daycare | LifeStarted | – | Tier neu, `daycare_` aus | Room |

Halten L+R hat in `Daycare` keine Zeile (kein Reset in der Betreuung); die
Szene sitzt nicht fest, weil das Lebensende in der Betreuung wartet und
Mindest- und Höchstdauer normal ablaufen. `ResultDone` in `Daycare` (Ergebnis endet durch die
Abgabe) hat keine Zeile und wird ignoriert.

Knotennamen für Log und Diagramm nach der Konvention „Name des gezeigten
Menü-Bilds“, aber unabhängig von der Art: `MENU_DAYCARE`, `MENU_FOOD_MEAL`,
`MENU_FOOD_CAKE`, `MENU_FOOD_BACK`, `MENU_CONFIRM_NO`, `MENU_CONFIRM_YES`,
`DAYCARE`; der Code-Fortschritt steht in der Log-Zeile (`code=2/3`).

### Gameplay und App

- **Kuchen:** `act(Cake)` bekommt das Overlay `Eating` (Zimmer `Kitchen`,
  Ergebnis 5 s ab der Ankunft) wie Füttern; die Ablehnung läuft über
  `refusal.h` (`cake_weak` → `Weak`, `full` → voller Bauch).
- **Abgabe:** `act(DaycareIn)` nach `daycareChosen`; ausgeführt → kein
  Ergebnis-Bild, der Modus-Wechsel wird gemeldet; im Ei abgelehnt → Kreuz wie
  jede Aktion im Ei (die Konsole lehnt `act abgabe` dort schon ab).
- **Abholen:** `pickupRequested` → `act(DaycareOut)`; ausgeführt →
  Modus-Wechsel, das Tier steht im Zimmer. `daycare_too_short` (richtiger Code
  vor der Mindestdauer) und `codeWrong` → **Restzeit-Box**: 5 s
  (`kResultMs`) eine zentrierte Box „Restzeit: hh:mm“ mit der Zeit bis zur
  Heimkehr (`daycareMinutesToReturn()`, Spielzeit), dann zurück in die Szene.
  Technisch ein Ergebnis wie bisher (`ResultShown` → `Result`, Tasten ohne
  Wirkung, `ResultDone` → `Daycare`) mit einem neuen Overlay `DaycareInfo` ohne
  eigenes Tier-Bild, Zimmer `Home`. Platzhalter bis zur Lieferung: die
  Debug-Zeile „Restzeit: hh:mm“ (die zentrierte Box wird bestellt).
- **Modus-Wechsel:** Der Vergleich des Kern-Modus mit dem gemerkten Stand sitzt
  an drei Stellen: im Minuten-Schritt (`advance`, deckt auch `catchUp` und
  `time warp` ab → `by=max`), nach einem `act` der Tasten (`by=buttons`) und
  nach einem Konsolen-Befehl `act` (`by=console`). Ein Wechsel meldet
  `Hooks::changed(kDaycareChange)` (neues Bit; der Name unterscheidet sich von
  `tama::game::kDaycare`), die App speist `DaycareStarted`/`DaycareEnded` in die
  Maschine. Der gemerkte Stand wird in `beginTracking()` und `stopLife()` neu
  gesetzt (kein falsches `DaycareEnded` zu Beginn eines Lebens). Eine Abgabe
  über die Konsole nach dem Lebensende (die Konsole prüft dort nur den Tod)
  zeigt die Firmware nicht als Szene.
- **Ergebnis bei der Abgabe:** `refresh()` beendet ein laufendes Ergebnis auch
  bei `mode == kDaycare` (heute nur bei `!alive()`); `changed()` kommt vor
  `resultEnded()`, die Maschine steht dann schon in `Daycare`.
- **Entwicklung in der Betreuung:** Kein Evolutions-Overlay, solange das Tier in
  der Betreuung ist; nach dem Abholen steht es in der neuen Stufe da (Annahme).
- **Bild in der Betreuung:** `pet::lookOf` bleibt, wie die Spec es sagt: Die
  Betreuung ist kein Zustand des Tieres, sie wird wie wach abgebildet. Dass das
  Zimmer leer ist, ist Sache der Anzeige (`setDoorNote`, AE1).
- **Häufchen, Lampe:** Liegende Häufchen bleiben im Zimmer zu sehen (sie liegen
  dort, Annahme); die Lampe ist in der Szene nur über die Konsole schaltbar (R
  zählt für den Code), das automatische Licht um 08:00 wirkt weiter.
- **Log-Zeilen:** `game: act=cake …`, `game: act=daycare_in done`,
  `game: act=daycare_out refused=daycare_too_short symbol=none`,
  `game: daycare info=wrong_code|too_short return_in=<hh:mm>`,
  `game: daycare=in|out by=buttons|console|max`,
  `ui: <Taste> -> DAYCARE code=<n>/3`, für die Futterwahl
  `ui: M -> MENU_FOOD_CAKE -> ROOM` (wie bisher im Aktionsmenü). Die
  `alive`-Zeile bekommt `daycare=0|1` **am Zeilenende** (bestehende Muster
  binden `poo=… current_room=…` aneinander).
- **Blick:** Jeder Druck in der Szene zählt wie sonst als Blick (Annahme); die
  Allein-Uhr rechnet nach dem Abholen ab dem letzten Druck.

### Anzeige

`visu` hat die Schnittstelle schon (`showMenu(Menu::Food | Confirm | Lock,
cursor)`, `setDoorNote`), aber nur als Stubs, die `false` liefern. Es fehlen das
Bild `MENU_DAYCARE` (`src/visu/image_id.h`, Tabelle in `visu.cpp`) und ein
leeres Zimmer. Die Menü-Screens zeigen keine Nacht (Schleier, Mond und Lampe
gibt es nur im Zimmer).

Bis zur Lieferung (AE1 A): Die App ruft schon die endgültige Schnittstelle
(`showMenu`, `setDoorNote`); solange sie `false` liefert, steht ein Platzhalter
nur über die vorhandene API da — das nächstliegende Menü-Bild (`MENU_FEED` im
Futter-Menü, `MENU_BACK` für „Betreuung“ und die Rückfrage) plus der
Knotenname als Debug-Zeile (`showText`, z. B. „MENU_FOOD_CAKE“, „DAYCARE
2/3“); die App schreibt den Knotennamen schon heute dort hin. In der Betreuung
bleibt das Tier sichtbar. `ui::menuImage(Daycare)` liefert bis zur Lieferung
`MENU_BACK`; die Tests, die „ein Menü-Bild je Eintrag“ prüfen
(`kMenuItemCount == kMenuImageCount`), erlauben bis dahin diese eine Lücke. Mit
der Lieferung kommen `MENU_DAYCARE` in `image_id.h` und eine Zeile in
`menuImage()`; sonst ändert sich an der Firmware nichts. Kein Eingriff in
`src/visu`. Die Bestellung muss die Reihenfolge der Cursor-Werte von
`showMenu` festlegen (Food: Mahlzeit, Kuchen, Zurück; Confirm: Nein, Ja; Lock:
Zahl der gefüllten Punkte).

### Weg durch die Tür

Abgabe: das Tier geht durch die Tür hinaus, danach ist das Zimmer leer und der
Zettel hängt. Abholen: das Tier kommt durch die Tür herein in `Home`. Bis
`visu` das kann (Bestellung), wechselt das Bild sofort. Mit der Lieferung
(Task 7) gilt für den Weg dasselbe wie für die Wege zwischen den Zimmern:
`visu` meldet die Ankunft (wie `inTransit()`), während des Wegs tun die Tasten
nichts; die Einzelheiten (Tasten beim Hinausgehen, Display aus mitten im Weg)
werden mit der Schnittstelle festgelegt.

### Nacht-Szene

- **PC-Simulator (`poc5.txt`):** neues Leben um 20:30 (`cmd start … uhr=20:30`),
  Schlupf nach 2–4 Minuten; Screenshots (`shot`) von `Home` mit Lampe an und
  aus und vom schlafenden Tier, von der `Kitchen` beim Fressen und von der
  Betreuungs-Szene. Abgabe eines schlafenden Tieres nachts (kein Wecken, keine
  Kosten); Abholen nachts nach der Mindestdauer: das Tier ist wach, schläft bei
  Lampe aus nach dem nächsten Minuten-Schritt in der Schonzeit wieder ein (bei
  Lampe an bleibt es wach). Ende nach der Höchstdauer über die Nacht: die
  Reihenfolge von `game: daycare=out by=max` und `game: window -> day` (07:00)
  hängt vom Abgabe-Zeitpunkt ab; die `expect`-Zeilen werden danach gebaut, der
  Fenster-Wechsel kommt mit der `alive`-Zeile bis zu 1 s später.
- **Gerät (`test-poc5.ps1`):** dieselben Schritte über Log-Zeilen; das Leben der
  Nacht beginnt über die Konsole (`start seed=1 stufe=normal uhr=20:30`,
  Replay-Zeile für den Vergleich mit dem Simulator). Mit `-NightPauseS <n>` hält
  der Test an drei Stellen (Lampe aus, Lampe an, Betreuung) n Sekunden an, sagt
  in der Konsole, was zu sehen sein soll, und schickt währenddessen alle 10 s
  eine harmlose Zeile (`time`), damit das Display nicht nach 20 s Ruhe ausgeht.
  Das Hinsehen bleibt beim Nutzer.

### Verworfen

- Futter-Menü und Sperrcode in der App statt in der Screen-Maschine
  nachbauen — die Maschine ist die eine Stelle für Tasten-Wirkungen und am PC
  getestet (`//tools/fw:test`).
- Die Restzeit in der Firmware aus Konstanten nachrechnen — eine Regel
  an einer Stelle; der Kern hat die Minuten.
- Ein eigener Bild-Zustand „nicht da“ in `pet::lookOf` — widerspricht der Spec
  („Die Betreuung ist kein Pet-Zustand“) und hätte kein Bild in `image_id.h`.

## Entscheidungen (vorläufig)

- **AE1 A:** Anzeige bis zur Lieferung nur über die vorhandene `visu`-API
  (nächstliegendes Menü-Bild plus Knotenname als Debug-Zeile, Tier in der
  Betreuung sichtbar, `menuImage(Daycare)` = `MENU_BACK`), dazu Bestellungen an
  den Grafik-Entwickler — Empfehlung übernommen: kein Eingriff in fremden Code,
  die Logik ist über Log, PC-Simulator und Gerätetest voll prüfbar.
- **AE3 A mit Vorrang HP:** Die Konsole teilt `cake_not_possible`: HP zu
  niedrig → `cake_weak` (Symbol „schwach“), Satt zu hoch → `full` (voller
  Bauch); trifft beides zu, gilt `cake_weak` — Entscheidung des Nutzers: die
  Unterscheidung an einer Stelle (Konsole, wie empfohlen), aber HP zu niedrig
  wiegt schwerer als zu satt (die Empfehlung hatte „satt“ zuerst).
- **AE4:** Ein richtiger Code nach der Mindestdauer holt das Tier ab (zurück ins
  Zimmer). Ein richtiger Code vor der Mindestdauer und eine falsche Eingabe
  zeigen 5 s eine zentrierte Box „Restzeit: hh:mm“ mit der Zeit bis zur
  Heimkehr (Ende der Höchstdauer), dann zurück in die Betreuungs-Szene; die
  Mindestdauer bleibt. Entscheidung des Nutzers statt der Empfehlung (Uhr-Symbol
  2 s mit der Rest-Mindestdauer): eine einfache Rückmeldung für jede Eingabe,
  die nicht abholt; die Box ersetzt das Uhr-Symbol mit Restzeit aus dem Konzept.
- **AE5 A:** Im Ei wird die Abgabe abgelehnt (Kreuz), wie jede Aktion im Ei;
  das Konzept bekommt „außer im Ei“ — Empfehlung übernommen: ein Ei braucht
  keine Betreuung, die Ei-Regel bleibt ausnahmslos, kein Eingriff in den Kern.
- **AE6 B:** Das Tier geht bei der Abgabe durch die Tür hinaus und kommt beim
  Abholen (auch nach der Höchstdauer) durch sie herein — Entscheidung des
  Nutzers statt der Empfehlung (keine Animation). Der Weg braucht eine neue
  Funktion in `visu` (Bestellung); bis zur Lieferung wird alles andere gebaut
  (Zimmer sofort leer bzw. Tier sofort in `Home`), der Türweg folgt als eigener
  Task 7, und PoC 5 ist erst danach fertig.
- **AE7:** Das Lebensende wartet in der Betreuung bis zur Rückkehr (Abholen
  oder Höchstdauer); dann wird das Tier im Zimmer zum Engel bzw. Geist —
  Entscheidung des Nutzers statt der Empfehlung (Firmware beendet die Szene):
  das Kind soll das Lebensende nicht versäumen. Kernänderung, der Simulator
  rechnet mit.
- **AE8 A:** Eine Eingabe ist beim ersten falschen Druck falsch (z. B. L, L):
  sofort Restzeit-Box, Code auf Anfang — Empfehlung übernommen: kürzeste
  Rückmeldung, wörtlich wie im Konzept.
- **AE2 A:** Die Rückfrage öffnet auf „Nein“; „Nein“ führt zurück ins
  Aktionsmenü auf „Betreuung“, „Ja“ gibt ab — Empfehlung übernommen: die
  Rückfrage soll ein versehentliches M abfangen, ein doppeltes M gibt so nicht
  ab.
- Nacht-Szene in PC-Skript und Gerätetest: der Nutzer will das gedimmte
  Zimmer sehen; die bisherigen Tests erreichen die Nacht nur in Teilen.
- Annahme: Jeder Tastendruck in der Betreuungs-Szene zählt als Blick.
- Annahme: Display aus setzt den Fortschritt des Codes zurück; der weckende
  Druck zählt nicht für den Code.
- Annahme: Endet die Betreuung, während das Display aus ist, bleibt es aus; der
  nächste Druck zeigt das Zimmer mit dem Tier.
- Annahme: Die Restzeit der Box zählt in Spielzeit (bei `time speed` schneller
  als die Wanduhr).
- Annahme: Eine Abgabe über die Konsole während eines Ergebnis-Bildes beendet
  das Bild.
- Annahme: Keine Entwicklungs-Animation in der Betreuung.
- Annahme: Häufchen bleiben in der Szene sichtbar.

## Offene Fragen

(keine)

## Erkenntnisse

- Der Spielkern hat alles für PoC 5: `cake`/`canCake`, `daycareStart`,
  `canDaycareEnd`/`daycareEnd`, das Ende nach `betreuung.max_dauer` im
  Minuten-Schritt (auch nach dem Light Sleep); die Konsole kennt
  `act kuchen`, `abgabe`, `abholen` samt Gründen; `gate()` lehnt Abgabe und
  Abholen im Ei ab. Kuchen hat in `gameplay.cpp` noch kein Overlay,
  `actionOf` in `app.cpp` kennt weder Kuchen noch Betreuung.
- Eine Abgabe aus dem Schlaf kostet im Kern nichts (kein Wecken; der Modus
  springt vom Schlaf direkt in die Betreuung). Nach dem Abholen ist das Tier
  wach, schläft nachts bei Lampe aus aber im nächsten Minuten-Schritt wieder
  ein.
- `visu` liefert alle Anzeigen der Bestellungen ([[spec_visu]]),
  `MENU_DAYCARE` ist im Menü; T8 ist damit frei. Die noch offenen Aufrufe im
  Core stehen in [[todo]] (Bestellungen › Grafik-Entwickler).
- Nacht in `visu`: dunkelblauer Schleier über dem Zimmer (stärker bei Lampe
  aus), Mond und Sterne im Fenster von `Home`, Lichtkegel der Lampe; die
  Screens ohne Zimmer sind nachts abgedunkelt. Die Firmware schaltet Tag und Nacht nach der Spieluhr
  (07:00–18:00 Tag), gibt immer 0 Sterne; die Lampe geht um 08:00 von selbst an.
- T1/T3 umgesetzt: `alive()` = nicht tot und nicht `over_`; der Minuten-Schritt
  setzt `over_` erst ab `total`, wenn das Tier nicht in der Betreuung ist —
  der Engel kommt im ersten Schritt nach dem Abholen bzw. im Rückkehr-Schritt
  der Höchstdauer (dort ändern sich Modus und Lebensende im selben Schritt).
  `endMinute()` ist das tatsächliche Ende, `total()` das geplante; die App
  prüft das Lebensende über `alive()`. Zwei Fingerabdrücke des Simulators neu
  eingefroren (Standard Normal: 14 von 100 Leben enden später; neutral Normal:
  1 von 100), die übrigen unverändert.
- T2 (Balancing, Standardwerte, je Zelle rund 10000 Leben): betroffen nur das
  Kind-Profil „normal“; dort endet bei 4–6,5 % der Leben die Lebenszeit in der
  Betreuung, verlängert um 1–149 min (Mittel gut 1 h). Tod- und Engel-Anteil,
  Todesursachen, Krankheiten, Median/p10/p90 der Lebensdauer unverändert;
  Pflege-Minuten, Blicke und Ereignisse je Tag ändern sich erst in der dritten
  Nachkommastelle. Skript `helper/analysis/lebensende_vergleich.py`.
- T5–T7 umgesetzt und geprüft: PC-Tests grün, am Gerät `test-poc5.ps1` und
  `test-poc4.ps1` bestanden (Replay gleich dem Simulator, keine Warnungen).
  Abweichungen vom Plan: Ein laufendes Ergebnis endet im Moment des Wechsels
  in oder aus der Betreuung (`syncDaycare`), nicht in `refresh()` — sonst
  bräche die Restzeit-Box sich selbst ab. Der Sperrcode loggt `code=3/3 pickup`
  bzw. `code=0/3 wrong`. Kuchen hebt Spaß kurz über 100 (`get` zeigt den Wert
  vor der Begrenzung); begrenzt wird wie im Simulator erst vor dem nächsten
  Minuten-Schritt — kein Fehler. Prüfungen auf `window -> night/day` im
  PC-Skript sind schwach (die Zeile kann auch ohne Spielminute kommen). Am
  Gerät bestätigt: Wecken aus Display aus über eine serielle Zeile führt in
  die Szene mit Code 0.
- T8/T9 umgesetzt (Lieferung 4bbbd28 angeschlossen), PC-Tests, PC-Skripte und
  `test-poc4/5.ps1` am PC und am Gerät grün (Replay gleich dem Simulator,
  keine Warnungen, kein Wächter). Der Türweg dauert am Gerät nur gut 1 s:
  `test-poc5.ps1` schickt den Druck im Weg darum direkt hinter der
  auslösenden Taste (`Send-Key -FollowKey`); `-SimOnly` sendet nichts und
  deckt solches Timing nicht ab. Neu in `gameplay`:
  `waitingForImage()`, `imageDone()`, `eatingCake()`, Wächter
  `kImageGuardMs` (10 s, Warnung). Schlupf am PC rund 2,05–2,09 s über
  `petImageDone()`; am Gerät hängt die Dauer an der Bildrate. Neue
  Debug-Zeilen `ui: <Taste> ignored (door walk)`, `game: food=cake|meal`.
  Skripte müssen nach `daycare in/out` auf `in_transit=0` warten, bevor die
  nächste Taste zählt (`poc5.txt`, `Wait-DoorWalkEnd` in `test-poc5.ps1`);
  `rooms.txt` wartet nach dem Spielen 8 s statt 8,5 s. Für den Abschluss:
  Doku nennt noch 2,1 s bzw. `kHatchMs`/`kEvolutionMs` (auch „T 2.1s“ in
  `tools/html-helper/poc3/4/5_state_machine.md`), `PET_HAPPY` beim Spielen
  ist neu, die Restzeit-Box ist eine visu-Box; `test-poc3.ps1` erwartet
  weiter 2100 ms ± 600 ms (passt).
- Konzept-Abgleich (Hauptsession, nach den Antworten AE1–AE8):
  - Passt: Futter-Menü (Ring, Start auf der Mahlzeit, Zurück auf „Füttern“,
    Eulen-Fisch je Art), Aktionsmenü mit sieben Einträgen, Rückfrage,
    Sperrcode L, R, M mit Rücksetzen bei falscher Taste, Tasten in der
    Betreuung nur für den Code, Display aus zeigt die Szene, kein Reset in der
    Betreuung, „keine Anhebung, kein Aufräumen“ (Modus 1), Häufchen bleiben
    liegen, Kuchen in der `Kitchen` und weckend, Ergebnis-Regeln aus PoC 4.
  - Bewusst anders als das heutige Konzept, wird bei `/feature-finish`
    nachgezogen: Abgabe „jederzeit“ → außer im Ei (AE5), auch in der Rückfrage
    („Ja geht immer“); Uhr-Symbol mit Restzeit → Restzeit-Box bis zur Heimkehr
    (AE4, [[konzept_spiel_bedienung#Ablehnungen]] und
    [[konzept_spiel_grafik#Symbole]]); die offene Frage zur Abhol-Animation →
    Weg durch die Tür (AE6, Bedienung und Grafik); „altert normal weiter“ und
    der Engel am Ende der Lebenszeit → Lebensende wartet bis zur Rückkehr (AE7,
    [[konzept_spiel_tag#Betreuung]], [[konzept_spiel_leben#Enden]]).
  - Kein Widerspruch, aber zu beachten: Das Licht „jederzeit mit R“ gilt nicht in
    der Betreuung (die Szene hat ihre eigene Belegung, so steht es schon im
    Konzept); nach AE7 ist in der Betreuung nur der Engel möglich (HP sinkt dort
    nicht, kein Geist); „das Zimmer ist leer“ heißt ohne Tier, die Häufchen
    bleiben (Bestellung so formulieren).
  - Folge für das Balancing: Das Kind des Pflege-Simulators gibt das Tier an
    Schultagen ab; AE7 verlängert damit einen Teil der Leben. Darum der
    Vergleich T2 vor dem Abschluss.

## Bestellungen an das Grafik-Team (PoC 5)

Stehen auf Wunsch des Nutzers schon in [[todo]] (Bestellungen › Grafik-Entwickler). Alle
über `visu` ([[spec_visu]]); die Firmware ruft die Schnittstelle ab PoC 5.

1. `showMenu(Menu::Food, cursor)`: Ring Mahlzeit, Kuchen, Zurück (Cursor 0, 1,
   2); Mahlzeit nach Art: `MENU_FOOD_FISH` (Katze), `MENU_FOOD_FISH_OWL`,
   `MENU_FOOD_BONE` (Hund); `MENU_FOOD_CAKE`, `MENU_BACK`.
2. `showMenu(Menu::Confirm, cursor)`: „Wirklich abgeben?“ mit
   `MENU_CONFIRM_NO` (0) und `MENU_CONFIRM_YES` (1).
3. `showMenu(Menu::Lock, n)`: drei Punkte (`MENU_LOCK_DOT`), n gefüllt (0..3).
4. `MENU_DAYCARE` im Aktionsmenü (Name „Betreuung“, zwischen `MENU_MEDICINE`
   und `MENU_BACK`; sieben Menü-Bilder).
5. `setDoorNote(true)`: Zimmer ohne Tier, Häufchen bleiben, Zettel an der Tür
   (`ROOM_DOOR_NOTE`); die Nacht dimmt wie sonst.
6. Restzeit-Box: zentrierte Box mit Text („Restzeit: 09:12“), ein- und
   ausblendbar (neue Funktion).
7. Weg durch die Tür: hinaus bei der Abgabe, herein beim Abholen, mit
   Ankunftsmeldung wie `inTransit()` (neue Funktion).
8. Futter-Sprite vor dem fressenden Tier (Fisch, Eulen-Fisch, Knochen, Kuchen);
   die Firmware muss dafür sagen können, welches Futter.
9. Nur bei Bedarf: Nacht auch in den Menü-Screens.

## Doku-Impact

- [[konzept_spiel_bedienung]] (Futter-Menü, Betreuung und Sperrcode, Display
  aus in der Betreuung, Rückfrage, Restzeit-Box, Weg durch die Tür), ggf.
  [[konzept_spiel_tag#Betreuung]] (außer im Ei; das Lebensende wartet bis zur
  Rückkehr), [[konzept_spiel_leben]] (Lebensende), [[spec_pflege_sim]] und
  [[spec_sim]] (Regel im Kern), Ergebnis des Vergleichs T2 im Entscheidungs-Log.
- [[konzept_spiel_grafik]] (Platzhalter bis zur Lieferung; die Restzeit-Box
  statt `ICON_CLOCK` mit Restzeit beim Abholen).
- [[spec_state_machine]] (neue Screens, Ereignisse, Bedingungen; die Betreuung
  bleibt kein Pet-Zustand), [[spec_tasten_diagramm]] und
  [[howto_tasten_diagramm]] (`poc5_state_machine.md` wird das aktuelle
  Diagramm, `poc4_state_machine.md` bleibt als Stand von PoC 4).
- [[arch_spielablauf]], [[arch_firmware]], [[arch_firmware_log]] (Log-Zeilen,
  `alive` mit `daycare=`).
- [[howto_build_flash_spielablauf]] (Test PoC 5 mit `-NightPauseS`),
  [[howto_pcsim]] (Skript `poc5.txt`); Kommentar in `tools/pcsim/BUILD.bazel`.
- [[spec_visu]]/[[arch_visu]] erst mit der Lieferung (`MENU_DAYCARE`, Türweg, Restzeit-Box; Sache des Grafik-Entwicklers).
- Kuchen-Grund geteilt: [[spec_sim]], `src/core/console/PROTOCOL.md`, [[arch_sim_konsole]].
- [[todo]]: Vorhaben PoC 5 streichen (dort steht noch „Ende nach 8 h“, der
  Standard ist 10 h); die Bestellungen aus „Bestellungen an das Grafik-Team“
  unter „Bestellungen › Grafik-Entwickler“ eintragen.
- [[decisions]]: Zeilen zu PoC 5 und Runde AE.

## Tasks

Erst nach dem Go des Nutzers. Reihenfolge: T1 → T2 → T3 → T4 → T5 → T6 → T7;
T8 und T9 nach der Lieferung von `visu` (4bbbd28, Go des Nutzers da). Nach jedem Task: `.\bz.ps1 build //...`
und die Tests des Tasks; Code englisch, Zeilen bis 150 Zeichen, nichts in
`src/visu` und `libs/LUXEL`.

### T1 Spielkern: Lebensende wartet in der Betreuung

- **Dateien:** `src/core/game/game.h`, `game.cpp`; `tools/sim/proto.h`
  (`ProtoPet::alive()` spiegelt die Regel), Tests in `tools/sim/test_rules.cpp`.
- **Verhalten:** `Pet::alive()` ist in der Betreuung auch nach `total_` wahr
  (`!dead_ && (minute_ + 1 < total_ || mode_ == kDaycare)`); die Stufe bleibt
  nach der letzten Grenze auf der letzten Stufe (heute schon so). Endet die
  Betreuung (Abholen oder Höchstdauer) nach `total_`, endet das Leben im
  ersten Minuten-Schritt danach als Engel (Konsole: Ereignis `engel`).
- **Dazu lesend:** `Pet::daycareMinutesToReturn()` (Höchstdauer minus Minuten
  seit der Abgabe, mindestens 0).
- **Tests:** Ende in der Betreuung ohne Lebensende; Rückkehr durch Abholen →
  Engel im nächsten Schritt; Rückkehr durch die Höchstdauer → Engel;
  `daycareMinutesToReturn()` an Abgabe, Mitte, Ende.
- **Fertig, wenn:** `bz run //tools/sim:test` grün; geänderte Fingerabdrücke
  nur mit Begründung neu eingefroren (Liste der betroffenen Hashes im Bericht).

### T2 Balancing-Vergleich zu T1 (dr-analyst)

- Vorher/nachher mit `pflege_sim` (Standardwerte, alle Stufen, alle
  Kind-Profile, wie beim Vergleich „Sauber machen weckt“): Lebensdauer,
  Engel-Anteil, Anteil der Leben mit Ende in der Betreuung, verlängerte Zeit.
  Ergebnis ungefiltert an die Hauptsession; die Bewertung macht der Nutzer.

### T3 Konsole: Kuchen-Grund teilen

- **Dateien:** `src/core/console/console.h`, `console.cpp`, `PROTOCOL.md`;
  `tools/sim/test_console.cpp`; `src/gameplay.cpp` (`refusalName()`),
  `src/gameplay.h` (Grund-Liste im Kopfkommentar).
- **Verhalten:** `Refusal::CakeNotPossible` entfällt; `Cake` prüft zuerst HP
  (`hp < kuchenAbHp` → neuer Grund `CakeWeak`, Text „nicht moeglich (zu
  schwach)“, Name `cake_weak`), dann Satt (→ `Full`, Text wie beim Füttern).
  Kuchen weckt ein schlafendes Tier weiter auch bei Ablehnung.
- **Fertig, wenn:** Konsolen-Tests decken beide Gründe und beide zugleich ab;
  `bz run //tools/sim:test` grün.

### T4 Screen-Maschine

- **Dateien:** `src/core/ui/machine.h`, `machine.cpp`, `refusal.h`;
  `tools/fw/test_ui.cpp`, `tools/fw/test_pet.cpp`.
- **Verhalten:** Tabelle, Bedingungen, Ringe, Ereignisse, `Result`-Felder und
  Knotennamen wie in der Lösungsskizze; `MenuItem::Daycare` zwischen Medicine
  und Back, `menuImage(Daycare)` = `MENU_BACK`; `daycare_` wird von
  `DaycareStarted`/`DaycareEnded` gesetzt und von `RestartPet`/`ResetPet`
  überall gelöscht; Code-Fortschritt 0..3, der erste falsche Druck meldet
  `codeWrong`, L/R/M in der richtigen Folge `pickupRequested`; Display aus
  setzt den Code auf 0. `refusal.h`: `CakeWeak` → Kopfschütteln mit `Weak`,
  `DaycareTooShort` → kein Kopfschütteln (die App zeigt die Restzeit-Box).
  Kopfkommentar von `machine.h` auf PoC 5.
- **Tests:** Matrix auf alle Screens × Ereignisse; Ring mit sieben Einträgen;
  Füttern öffnet das Futter-Menü auf `Meal`, Zurück → Aktionsmenü auf
  Füttern; Rückfrage öffnet auf `No`, Nein → Aktionsmenü auf Betreuung;
  Code richtig, falscher Druck an jeder Stelle (L, L / L, M / R …), Display
  aus mitten im Code; `DaycareStarted` aus jedem Screen, `DaycareEnded` aus
  `Daycare` und `Result`; `ResultDone` in der Betreuung → `Daycare`;
  `LifeStarted` löscht die Betreuung in jedem Screen; HoldLR in `Daycare`
  ohne Wirkung; Menü-Bilder (`kMenuItemCount == kMenuImageCount + 1` bis zur
  Lieferung, mit Kommentar).
- **Fertig, wenn:** `bz run //tools/fw:test` grün.

### T5 Gameplay

- **Dateien:** `src/gameplay.h`, `src/gameplay.cpp`, `src/core/pet/from_game.*`
  (nur Overlay `DaycareInfo` und `roomOf`).
- **Verhalten:**
  - `act(Cake)` → Overlay `Eating` (Kitchen, 5 s ab Ankunft); Ablehnung mit
    Symbol nach T3/T4.
  - `act(DaycareIn)`, `act(DaycareOut)` wie die anderen Aktionen, Log
    `game: act=…`.
  - Modus-Vergleich im Minuten-Schritt (`by=max`), nach `act` (`by=buttons`)
    und nach Konsolen-`act` (`by=console`); Log
    `game: daycare=in|out by=…`; `Hooks::changed(kDaycareChange)`; gemerkter
    Stand neu in `beginTracking()`/`stopLife()`; nach dem Lebensende keine
    Szene.
  - `refresh()` beendet ein laufendes Ergebnis bei der Abgabe; kein
    Evolutions-Overlay in der Betreuung.
  - Restzeit-Box: neue Funktion `showDaycareInfo(reason)` (`wrong_code`,
    `too_short`) startet das Overlay `DaycareInfo` (5 s, `kResultMs`, Zimmer
    `Home`, kein eigenes Tier-Bild) und loggt
    `game: daycare info=<reason> return_in=<hh:mm>`; `daycareReturnText()`
    liefert „hh:mm“.
  - `inDaycare()` für die App.
- **Fertig, wenn:** Build grün; Verhalten wird in T7 über `poc5.txt` geprüft.

### T6 App

- **Dateien:** `src/app.cpp` (ggf. `src/commands.cpp` nur für Log-Texte).
- **Verhalten:** `kDaycareChange` → `DaycareStarted`/`DaycareEnded` in die
  Maschine; `eventName()` um die neuen Ereignisse; `handleEvent` wertet
  `foodChosen` (Feed/Cake), `daycareChosen` (DaycareIn), `pickupRequested`
  (DaycareOut; bei `daycare_too_short` → `showDaycareInfo(too_short)`) und
  `codeWrong` (→ `showDaycareInfo(wrong_code)`) aus; `logChange()` loggt
  Futterwahl (`ui: M -> MENU_FOOD_CAKE -> ROOM`) und Code-Schritte
  (`ui: L -> DAYCARE code=1/3`); `applyState()` für `FoodMenu`, `Confirm`,
  `Daycare` (erst `visu::showMenu`/`setDoorNote`, bei `false` der Platzhalter:
  Menü-Bild plus Knotenname bzw. „DAYCARE n/3“ als Debug-Zeile; im Ergebnis
  `DaycareInfo` die Debug-Zeile „Restzeit: hh:mm“); `actionOf` um Kuchen und
  Betreuung; `alive`-Zeile mit `daycare=0|1` am Ende.
- **Fertig, wenn:** Build grün; `smoke.txt` grün.

### T7 Diagramm, PC-Skript, Gerätetest, bestehende Tests

- **Neu:** `tools/html-helper/poc5_state_machine.md` (Kopie von poc4 plus
  neue Knoten und Übergänge); `tools/pcsim/scripts/poc5.txt` (Szenen siehe
  unten); `tools/ps/test-poc5.ps1` nach dem Muster von `test-poc4.ps1`
  (debugMonitor 0.6.3, virtuelle Tasten, Spieluhr steht, Minuten per
  `time warp`, Replay-Vergleich mit dem Simulator, `-SimOnly`, Leben der Nacht
  über die Konsole, `-NightPauseS <n>` mit einer Wach-Zeile alle 10 s);
  Kommentar in `tools/pcsim/BUILD.bazel`.
- **Szenen in `poc5.txt` und `test-poc5.ps1`:**
  - Tag: Futter-Menü hin und zurück; Mahlzeit je Art (Katze, Hund, Eule);
    Kuchen ausgeführt (Kitchen) und abgelehnt (zu schwach, zu satt, beides);
    Kuchen weckt ein schlafendes Tier; Rückfrage Nein und Ja; Abgabe im Ei
    (Kreuz); Code zu früh → Restzeit-Box; falscher Druck → Restzeit-Box;
    Code nach der Mindestdauer → Tier im Zimmer; Display aus in der
    Betreuung (Wecken → Szene, Code auf 0); Abgabe und Abholen über die
    Konsole; Ende nach der Höchstdauer; Lebensende in der Betreuung (Engel erst
    nach der Rückkehr).
  - Nacht (ab 20:30): Lampe aus/an in `Home` mit Screenshots, Nachtschlaf,
    Fressen in der `Kitchen` nachts, Abgabe eines schlafenden Tieres, Szene
    nachts mit Screenshot, Abholen nachts (wach, schläft bei Lampe aus wieder
    ein), Höchstdauer über die Nacht bis zum Morgen.
- **Anpassen:** `tools/pcsim/scripts/poc4.txt` (Füttern an fünf Stellen über
  das Futter-Menü), `rooms.txt` (Füttern), `tools/ps/test-poc4.ps1`
  (`Select-MenuItem`, `$script:MenuItems` mit Betreuung und Zurück,
  Futterwahl).
- **Fertig, wenn:** `.\bz.ps1 build //...`, `bz run //tools/fw:test`,
  `bz run //tools/sim:test`, `tamasim --headless` für `smoke.txt`,
  `poc4.txt`, `rooms.txt`, `poc5.txt` und `test-poc4.ps1 -SimOnly`,
  `test-poc5.ps1 -SimOnly` grün. Der Lauf am Gerät startet der Nutzer.

### T8 Weg durch die Tür: Tasten gesperrt

- **Dateien:** `src/app.cpp`; `tools/pcsim/scripts/poc5.txt`,
  `tools/ps/test-poc5.ps1`.
- **Verhalten:** Der Weg läuft schon (`setDoorNote`, `visu::inTransit()`).
  Die App merkt sich einen Türweg, sobald `syncDoorNote()` den Zettel bei
  laufenden Frames wechselt, und löscht die Marke, sobald `visu::inTransit()`
  falsch ist (in `frameTick`), bei Display aus und ohne Frames. Während des
  Türwegs (hinaus und herein) gehen L, M, R und L+R nicht in die Maschine:
  der Druck zählt als Blick und startet die Ruhezeit neu, Log
  `ui: <Taste> ignored (door walk)` auf Debug. Wege zwischen den Zimmern
  bleiben, wie sie sind.
- **Tests:** im PC-Skript und im Gerätetest ein Druck während des Hinausgehens
  (Code bleibt 0/3, keine `ui: … code=`-Zeile) und während des Hereinkommens
  (kein Aktionsmenü).

### T9 Lieferung anschließen (Grafik 4bbbd28)

- **Restzeit-Box:** `showRoomPicture()` ruft `visu::showInfoBox(text)`,
  solange `gameplay::daycareInfoShown()`, sonst `showInfoBox(nullptr)`; die
  Debug-Zeile „Restzeit“ in `applyState()` entfällt.
- **Kuchen im Napf:** `gameplay` meldet, ob das laufende `Eating` ein Kuchen
  ist; `showRoomPicture()` setzt vor `showPetImage()` `visu::setFood(Cake)`
  bzw. `Meal`, nur bei einer Änderung (jeder Aufruf markiert in `visu` alles
  als geändert).
- **Bild fertig:** Schlupf und Entwicklung enden, wenn `visu::petImageDone()`
  nach dem Zeigen ihres Bildes wahr ist (Muster wie `petArrived()`:
  `waitingForImage()` / `imageDone()`); ohne Frames, bei Display aus und
  solange das Zimmer nicht zu sehen ist (Menü, Status) sofort. Ein Wächter
  (10 s, Warnung im Log) verhindert ein Hängen. `kHatchMs`/`kEvolutionMs`
  entfallen, `tools/fw/test_pet.cpp` angepasst.
- **Spielen:** `pet::State::Happy` (`PET_HAPPY`), `Overlay::Play` → `Happy`
  in `lookOf` (Stufe 5b, eigenes Bild), `imageStateOf` → `ImageState::Happy`;
  Tests und die Muster `act=play done … -> PET_NORMAL` in `poc4.txt`,
  `rooms.txt`, `test-poc4.ps1` angepasst.
- **Display aus:** `enterSleep()` ruft `visu::finishWalk()` (nur mit visu).
- **Aufräumen:** `showMenu()` liefert für jeden gültigen Cursor true; die
  Platzhalter-Zweige in `applyState()` und die Platzhalter-Kommentare
  (`app.cpp`, `poc5.txt`, `test-poc5.ps1`) entfallen.
- **Fertig, wenn:** `.\bz.ps1 build //...`, `bz run //tools/fw:test`,
  `bz run //tools/sim:test`, die PC-Skripte `smoke`, `rooms`, `poc4`, `poc5`
  und `test-poc4.ps1 -SimOnly`, `test-poc5.ps1 -SimOnly` grün. Der Lauf am
  Gerät startet der Nutzer.
