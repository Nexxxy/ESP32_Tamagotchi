---
type: arch
topic: system
status: aktuell
---

# Architektur: Spielablauf am Gerät

Wie das Spiel am Gerät abläuft: die Screens (Ei wählen, Zimmer, Menü, Status), die
Spielzeit (Spieluhr und Minuten des Spielkerns), die Anzeige und der Ruhezustand mit
Light Sleep samt der Nachberechnung beim Wecken; Spielstand, Aus-Zeit, Grad und Reset stehen in
[[arch_spielablauf_speicher]], die Runde eines Minispiels beim Spielen in [[arch_minigame]]. Ist-Stand, datumsfrei. Das
Modulgerüst der Firmware (Schichten, Start, Hauptschleife, Timer, Tasten, Konsole, Log-Zeilen)
steht in [[arch_firmware]]; die Zustandsmaschine in [[spec_state_machine]], das
Display in [[arch_display]], die Visualisierung in [[arch_visu]]. Die Prüfung am Gerät
steht in [[howto_build_flash_spielablauf]], das Warum in [[decisions]].

## Spielablauf

Die Firmware spielt das Spiel am Gerät: Ei wählen, das Ei schlüpft im Zimmer, das Tier lebt
nach den echten Regeln des Spielkerns (Werte sinken, Schlaf, Häufchen, Krankheit, Geist
oder Engel), dazu Aktionsmenü mit Futter-Menü und Betreuung, Status-Ansicht, Display aus mit
Light Sleep, Grad-Ring und Reset.
Gepflegt wird das Tier mit den drei Tasten ([[#Aktionen mit den Tasten]]) oder über die
Konsole (`act …`, [[arch_firmware_konsole]]); beide gehen über denselben Weg. Nach einem Neustart
geht das gespeicherte Leben weiter ([[arch_spielablauf_speicher]]), ohne Spielstand beginnt das Spiel
bei der Ei-Auswahl. Zustände, Ereignisse und Verhalten stehen in
[[spec_state_machine]]. Zwei Dateien verdrahten:

- `src/app.cpp` hält die Screens: ein `pet::Pet` (das Bild des Tieres) und darauf eine
  `ui::Machine`, macht aus Tasten und Timern `ui::Event` und ruft `handle()`. Nur bei einem
  `Result` mit Wirkung (`any()`) schreibt es genau eine `ui:`-Zeile und zeigt den Zustand über
  `visu`; ein Ereignis ohne Wirkung ist eine Debug-Zeile. Es enthält keine Spiellogik.
- `src/gameplay.cpp` (Namespace `gameplay`) besitzt das Spiel: die Spiel-Konsole mit dem
  Spielkern (Balancing: die Standardwerte, Grad wie gewählt bzw. geladen), die Spieluhr, die
  Overlays und den Spielstand. Es setzt nach jeder Spielminute und jeder
  Aktions-Wirkung das Bild des Tieres aus dem Kern (`pet::lookOf`,
  [[spec_state_machine#Vom Spielkern zum Bild]]) und meldet der App über `gameplay::Hooks`, was
  sich geändert hat (Bild, Lampe, Häufchen, Status-Werte, Symbol, Wechsel der Betreuung, Ende eines Ergebnis-Bildes). Ein Leben beginnt mit M auf der
  Ei-Auswahl (`startLife`) oder mit einem Konsolenbefehl `start`/`reset` (die App speist dann
  `ui::Event::LifeStarted` ein; ein offener Screen wechselt ins Zimmer, bei ausgeschaltetem
  Display bleibt er aus).

| Quelle | Ereignis |
|---|---|
| Timer „buttons“ (10 ms): Einzeldruck, gezählt beim Loslassen | `L`, `M`, `R` (bei mehreren gleichzeitig in dieser Reihenfolge) |
| Timer „buttons“: `HoldDetector` über `buttons::held()`: L+R 5000 ms, L+R 6000 ms, M 6000 ms (nur in der Reset-Frage) | `HoldLR`, `HoldLRLong`, `HoldM` |
| Timer „resetask“ (10 s nach der Reset-Frage, außer M wird gehalten) | `ResetTimeout` |
| `gameplay::Hooks::resultEnded` (das Ergebnis-Bild ist vorbei) | `ResultDone` |
| `gameplay::Hooks::changed` mit `kDaycareChange` (das Tier ist in die Betreuung gegangen bzw. zurück, `gameplay::inDaycare()`) | `DaycareStarted` bzw. `DaycareEnded` |
| Timer „idle“ (`APP_IDLE_TIMEOUT_S` nach dem letzten Druck oder der letzten seriellen Zeile) | `IdleTimeout` |
| Wecken aus dem Light Sleep durch die serielle Eingabe oder eine Taste | `Wake` (bei einer Taste mit dem Druck selbst: `swallowPress`, [[#Ruhezustand und Light Sleep]]) |
| Konsolenbefehl `start` oder `reset` (`Console::lifeCount()` hat sich geändert) | `LifeStarted` |

Druck und Halten kommen aus echten oder virtuellen Tasten ([[arch_firmware#Tasten]]); die App unterscheidet
sie nicht. `ResultShown` speist die App selbst ein, wenn eine Aktion ein Ergebnis-Bild gestartet hat
(auch die Restzeit-Box der Betreuung, [[#Futter-Menü und Betreuung]]).

### Aktionen mit den Tasten

M auf einem Eintrag des Aktionsmenüs, M auf Mahlzeit oder Kuchen im Futter-Menü, M auf „Ja“ der
Rückfrage zur Betreuung, der vollständige Sperrcode und R im Zimmer führen eine Pflege-Aktion aus: Die
Screen-Maschine meldet sie im `Result` (`menuItemChosen`, `foodChosen`, `daycareChosen`,
`pickupRequested` bzw. `lightToggle`), die App ruft `gameplay::act(Aktion)` (Geschick 1). Das ist
dieselbe Funktion, die der Konsolenbefehl `act` benutzt (`Console::act`, `src/core/console`; sie
schreibt keine Antwortzeile, das macht `cmdAct` mit den Texten des Protokolls). So ist eine
Aktion mit den Tasten bitgleich zur Aktion über die Konsole. Danach folgt das Bild
(`refresh`) und die Timer werden neu geplant (`replan`).

**Spielen** geht einen eigenen Weg: `gameplay::beginPlay()` prüft die Aktion, das Tier geht in den
Playroom, dort läuft eine Runde eines Minispiels, und erst `gameplay::finishPlay(Geschick)` verbucht
sie ([[arch_minigame#Spielen über das Menü]]). Ablehnungen laufen wie bei den anderen Aktionen.

| Menü-Eintrag bzw. Taste | Aktion | Overlay | Zimmer | Bild bei Erfolg |
|---|---|---|---|---|
| Spielen | `Play` | `PlayWalk` (Weg und Runde), danach `Play` | `Playroom` | `PET_HAPPY` |
| Füttern, Mahlzeit | `Feed` | `Eating` | `Kitchen` | `PET_EATING` |
| Füttern, Kuchen | `Cake` | `Eating` | `Kitchen` | `PET_EATING` (Kuchen im Napf) |
| Betreuung, „Ja“ der Rückfrage | `DaycareIn` | keines (kein Ergebnis-Bild, die Szene folgt) | – | – |
| Sperrcode vollständig | `DaycareOut` | keines | – | – |
| Sauber machen | `CleanAll` (jedes liegende Häufchen, je das jüngste) | `Clean` | `Utility` | normaler Vorrang |
| Baden | `Bath` | `Bath` | `Bathroom` | `PET_BATH` |
| Medizin | `Medicine` | `Medicine` | `Sickroom` | `PET_MEDICINE` |
| R im Zimmer (nur solange das Tier lebt) | `LightToggle`: Licht an bzw. aus, jederzeit | keines | – | keines |

Das einzelne `act sauber` der Konsole (ein Häufchen) zeigt kein Ergebnis; nur `CleanAll` hat ein
Overlay.

`Console::act` prüft wie `act` die Ablehnung (`Refusal`): kein Leben, noch keine Spielminute, tot,
Ei (jede Aktion außer dem Licht), danach die Regeln der Aktion. Eine Ablehnung, die die Tasten
erreichen können, zeigt `PET_REFUSE` (Kopfschütteln) mit dem Symbol des Grundes
(`ui::refusalView`, `src/core/ui/refusal.h`) im Zimmer der abgelehnten Aktion (`gameplay` merkt sich
dafür deren Overlay; [[#Zimmer des Tieres]]); jede andere (kein Leben, tot, Häufchen-Index,
Licht schon an/aus, Betreuung außer den zwei Fällen in [[#Futter-Menü und Betreuung]]) ist mit den
drei Tasten nicht erreichbar und wird nur geloggt.
Das Licht ist ein Zustand des Zimmers: `Pet::canLightOff()` gilt, solange die Lampe an ist, zu jeder
Uhrzeit, im Ei und bei schlafendem Tier; es gibt keinen Ablehnungsgrund „noch Tag“.

| Grund | Symbol |
|---|---|
| Füttern: satt | `Full` |
| Kuchen: HP zu niedrig (`cake_weak`, geht vor „satt“) / satt (`full`) | `Weak` / `Full` |
| Spielen: HP zu niedrig / Fitness zu niedrig / Satt zu niedrig (in dieser Reihenfolge) | `Weak` / `Tired` / `Hunger` |
| Baden: sauber genug | `Clean` |
| Sauber machen: kein Häufchen | `NoPoo` |
| Medizin: starker Mangel (nur mit `hp.medizin_ablehnen` 1, Standard 0) | je nach Bedürfnis `Hunger`, `Boredom`, `Dirt` |
| Medizin: wirkt noch | `Clock` |
| Medizin: nicht krank | keines, nur Kopfschütteln |
| Ei (jede Aktion außer dem Licht, auch die Abgabe), noch keine Spielminute | `Cross` |

**Schlafendes Tier.** `Console::act` merkt sich, ob das Tier schlief (`ActResult::asleep`).
Füttern, Kuchen, Baden, Spielen und Medizin wecken ein schlafendes Tier (Nickerchen und
Nachtschlaf) auch dann, wenn die Aktion abgelehnt wird: `act` weckt vor dem Rückgabewert
(`ActResult::woke`), das wache Tier zeigt `PET_REFUSE` samt Symbol wie oben. Das Wecken kostet
Fitness und Spaß (`schlaf.wecken_kosten`, `schlaf.wecken_spass`). Eine ausgeführte Reinigung
weckt es ebenfalls (`Pet::clean` ruft `wake()` wie Baden, `src/core/game/game.cpp`) und zeigt ihr
Ergebnis, denn das Tier ist danach wach; bei `CleanAll` weckt und kostet nur die erste Reinigung.
Eine abgelehnte Reinigung (kein Häufchen) weckt nicht (`wakesWhenRefused` in `Console::act`
umfasst Sauber machen nicht): Eine Ablehnung, die das Tier schlafen lässt (`asleep && !woke`),
zeigt weder Ergebnis noch Symbol, es bleibt bei der Log-Zeile ([[arch_firmware_log]]).
`ui::refusalView` bekommt das als dritten Parameter (`stillAsleep`); er gilt nur noch für die
abgelehnte Reinigung.

**Ergebnis.** Es ist ein weiteres Overlay wie Schlüpfen und Entwicklung (`pet::Overlay`
`Eating`, `Bath`, `Medicine`, `Play`, `Clean`, `Refuse`, `DaycareInfo`; vor `Play` das Overlay
`PlayWalk`, das keine eigene Dauer hat) und nutzt denselben Timer „overlay“:
`kResultMs` (5 s) für die fünf Aktionen und die Restzeit-Box, `kRefuseMs` (2 s) für eine Ablehnung (beide in
`src/core/pet/pet.h`). Die Zeit beginnt erst mit der Ankunft des Tieres im Zimmer der Aktion
([[#Zimmer des Tieres]]). Beim Start speist die App `ResultShown` ein (Screen `Result`, Tasten
ohne Wirkung, auch auf dem Hinweg); läuft der Timer ab, meldet `gameplay` es über
`Hooks::resultEnded()`, die App speist `ResultDone` ein (Screen `Room`, in der Betreuung `Daycare`,
`current_room` ist wieder der Ruheort, die Tasten wirken, das Tier läuft zurück), das Bild folgt dem Kern. Schlüpft das Tier oder
entwickelt es sich während des Ergebnisses, ersetzt die Animation es (`refresh` meldet dessen Ende);
eine Aktion während Schlupf oder Entwicklung wirkt im Kern, zeigt aber kein Ergebnis und kein
Symbol. Auch der Tod und jeder Wechsel der Betreuung beenden das Ergebnis. Das Symbol (`gameplay::resultSymbol()`) geht mit dem
Ergebnis: `visu::showSymbol` setzt es mit der Ankunft im Zimmer (vorher liefert `resultSymbol()` `None`) und
entfernt es beim Ende.

**Licht.** R schaltet die Lampe jederzeit um, auch im Ei und bei schlafendem Tier (ohne Wecken, ohne
Ergebnis-Bild); die Konsole erlaubt dafür `act licht`/`licht_aus`/`licht_an` im Ei. Vor der ersten
Spielminute lehnt auch R ab (`Cross`). Um 8:00 (`schlaf.taghell_ab`) geht die Lampe im Ei von selbst
an; nach dem Schlupf wirkt der Lampenzustand auf das Tier.

**Blick.** Jeder Druck einer Taste ist ein Blick des Spielers: `handleEvent` ruft vor der Maschine
`gameplay::look()` (`Console::act(Look)`, Debug-Zeile `game: look`), auch bei einem Druck, den die
Maschine ignoriert, und bei dem Druck, der das Display aus dem Light Sleep geweckt hat. Die
Reihenfolge bei einem Wecken durch eine Taste ist Nachrechnen ([[#Ruhezustand und Light Sleep]]),
dann Blick, dann Maschine; ein Wecken durch die serielle Eingabe zählt nicht als Blick. Wo die
Konsole `blick` ablehnt (vor der ersten Spielminute, im Ei, nach dem Tod), zählt der Druck nicht.

### Futter-Menü und Betreuung

**Futter-Menü.** M auf „Füttern“ führt nicht sofort die Aktion aus, sondern öffnet den Screen `FoodMenu`
(Cursor auf der Mahlzeit): Die Mahlzeit ruft `act(Feed)`, der Kuchen `act(Cake)`, „Zurück“ geht ins
Aktionsmenü auf „Füttern“. Welche Mahlzeit zu sehen ist (Fisch, Knochen), entscheidet `visu` nach der
Art; der Ring ist für alle gleich. Das Futter im Napf setzt `showRoomPicture()` mit `visu::setFood`
(`Cake`, solange `gameplay::eatingCake()`, sonst `Meal`), nur bei einer Änderung, weil jeder Aufruf in
`visu` alles als geändert markiert.

**Abgabe.** M auf „Betreuung“ öffnet die Rückfrage (`Confirm`, Cursor auf „Nein“); „Nein“ geht ins
Aktionsmenü auf „Betreuung“, „Ja“ ruft `act(DaycareIn)`. Eine ausgeführte Abgabe zeigt kein Ergebnis-Bild,
die Szene folgt aus dem Modus-Wechsel; im Ei lehnt der Kern ab (Kreuz wie jede Aktion im Ei).

**Modus-Wechsel.** `gameplay` merkt sich, ob das Tier in der Betreuung ist (`inDaycare()`: der Kern ist im Modus
Betreuung und sein Leben läuft), und vergleicht das mit dem Kern an drei Stellen: nach dem Minuten-Schritt
(`advance`, deckt auch die Nachberechnung, `time warp` und `time run` ab: `by=max`, die Höchstdauer endet so von
selbst), nach einer Aktion mit den Tasten (`by=buttons`) und nach einem Konsolenbefehl `act` (`by=console`).
Ein Wechsel wird geloggt (`game: daycare=in|out by=…`), beendet ein laufendes Ergebnis (das Tier ist nicht dort,
wo es gezeigt wird) und kommt als `Hooks::changed(kDaycareChange)` in die App; die speist `DaycareStarted` bzw.
`DaycareEnded` in die Maschine, gleich welcher Weg es war. Der gemerkte Stand wird mit dem Beginn und dem Ende
eines Lebens neu gesetzt, ein neues Leben ist nie in der Betreuung. Nach dem Lebensende gibt es keine Szene
(eine Abgabe über die Konsole danach zeigt die Firmware nicht); enden Höchstdauer und Lebensende im selben
Minuten-Schritt, kommt `daycare=out` zuerst. Das Lebensende selbst wartet im Kern, bis das Tier zurück ist
([[spec_pflege_sim#Lebensende in der Betreuung]]); die App prüft es über `alive()`.

**Szene.** Im Screen `Daycare` zeigt `showRoomPicture()` das Zimmer ohne Tier mit dem Zettel an der Tür
(`visu::setDoorNote`, folgt `ui::Machine::inDaycare()`; Häufchen bleiben liegen) und darüber die Punkte des
Sperrcodes (`visu::showMenu(Menu::Lock, Fortschritt)`, nach `showPetImage`, weil jedes andere `show…` sie
entfernt). Das Bild des Tieres folgt weiter `lookOf` (die Betreuung ist kein Pet-Zustand); es ist nur nicht
zu sehen. Die Lampe schaltet in der Szene nur die Konsole, das automatische Licht um 8:00 wirkt weiter.
Jeder Druck zählt wie sonst als Blick.

**Abholen.** Der vollständige Code (`pickupRequested`) ruft `act(DaycareOut)`. Ausgeführt: Modus-Wechsel, das
Tier kommt durch die Tür ins Zimmer `Home` und geht bei wirkender Medizin weiter in den `Sickroom`. Abgelehnt mit `daycare_too_short` (richtiger Code vor der
Mindestdauer) und bei einem falschen Druck (`codeWrong`) zeigt die App die **Restzeit-Box**: `showDaycareInfo`
startet ein Ergebnis mit dem Overlay `DaycareInfo` (5 s ab dem Start, Zimmer `Home`, kein eigenes Tier-Bild,
kein Symbol) und loggt `game: daycare info=… return_in=<hh:mm>`; `showRoomPicture()` zeigt dazu
`visu::showInfoBox("Restzeit: hh:mm")` (Spielzeit bis zur Heimkehr, `daycareReturnText()`), sonst
`showInfoBox(nullptr)`. Wie jedes Ergebnis: `ResultShown`, Tasten ohne Wirkung, `ResultDone` → zurück in die
Szene.

**Display aus in der Betreuung.** Der Screen geht wie sonst nach `DisplayOff`; der nächste Druck oder `Wake`
führt in die Szene mit Code 0, der weckende Druck zählt nicht für den Code. Endet die Betreuung bei
ausgeschaltetem Display, bleibt es aus, der nächste Druck zeigt das Zimmer mit dem Tier. Während der Betreuung
entwickelt sich das Tier nicht sichtbar (keine Animation); nach dem Abholen steht es in der neuen Stufe da.

**Weg durch die Tür.** Die Abgabe und das Zurückkommen sind ein Weg des Tieres durch die Tür
(`visu::setDoorNote`, [[spec_visu#Zimmer]]). `syncDoorNote()` merkt sich einen Türweg, sobald der Zettel bei
laufenden Frames wechselt; die Marke endet im Timer „frame“, sobald `visu::inTransit()` falsch ist, und bei
Display aus oder ohne Frames. Solange sie gilt, erreichen `L`, `M`, `R` und `HoldLR` die Maschine nicht: Der
Druck zählt als Blick und startet die Ruhezeit neu, mehr nicht (Debug-Zeile `ui: <Taste> ignored (door walk)`).
So zählt kein Schritt des Sperrcodes, bevor seine Punkte zu sehen sind. Die Wege zwischen den Zimmern sperren
die Tasten nicht. `enterSleep()` ruft `visu::finishWalk()`: Das Tier steht im Schlaf dort, wohin es geschickt wurde.

### Schlüpfen und Entwicklung

Ein Stufenwechsel wird vorgemerkt und erst gezeigt, wenn das Zimmer zu sehen und hell ist
([[arch_spielablauf_speicher#Vorgemerkter Stufenwechsel]]). Das Overlay `Hatching` bzw. `Evolution` hat dann keine feste Dauer: Es endet, wenn `visu` sein Bild als fertig
meldet. Im Timer „frame“ prüft die App nach `visu::tick()`, ob das zuletzt mit `showPetImage` gezeigte Bild das
des Tieres ist und `visu::petImageDone()` gilt (Muster wie bei der Ankunft); dann ruft sie
`gameplay::imageDone()`, das Overlay endet und das Bild folgt dem Kern. `gameplay::waitingForImage()` sagt,
dass eine Animation läuft. Wo nichts sie zeigen kann (keine Frames, Display aus, das Zimmer ist nicht zu sehen:
Menü, Status-Ansicht, Ei-Auswahl), endet sie sofort (`settleImage()`). Der Timer „overlay“ ist hier nur ein Wächter (`kImageGuardMs`, 10 s): Meldet
`visu` das Bild nie als fertig, endet das Overlay mit der Warnung `game: picture … not reported done within
10000 ms, overlay ended`.

### Zimmer des Tieres

`current_room` (`gameplay::currentRoom()`, Typ `pet::Room`) ist das Zimmer, in dem das Tier gerade
ist: `pet::roomOf(Overlay, Overlay refused, Ruheort)` bildet das Overlay auf das Zimmer ab (Tabelle oben,
bei `Refuse` das Zimmer der abgelehnten Aktion, sonst der Ruheort; Schlüpfen und Entwicklung behalten den
Ruheort ihres Beginns; solange das Bild das Ei zeigt, immer `Home`). Der **Ruheort** ist `Home` bzw.
`Sickroom`, solange `pet::restsInSickroom(Kern, zuvor)` gilt: Die Medizin wirkt
(`Pet::medicineActive()`) oder das Tier schläft seit dem Ende der Wirkung dort weiter; nie ohne Spielminute,
nach dem Ende, im Ei oder in der Betreuung. `gameplay` führt den Merker minutengenau
(`Console::setMinuteHook`) und nach jeder Änderung des Kerns; er steht im Spielstand.
`pet::Room` hat dieselben Namen und dieselbe Reihenfolge wie `visu::Room`; `src/app.cpp` prüft das
mit einem `static_assert` und übersetzt in `toVisu()`. Ändert sich `current_room`, meldet
`gameplay` die Änderung `kRoom`.

- **Start:** Ein Ergebnis beginnt im Zustand „wartet auf Ankunft“ (`gameplay::waitingForArrival()`), der
  Timer läuft noch nicht. Beim Overlay `PlayWalk` startet mit der Ankunft kein Timer, sondern die Runde
  (`gameplay::playRoundDue()`). Schlüpfen und Entwicklung zeigen keinen Weg und starten sofort. Eine Ablehnung geht
  in das Zimmer der Aktion wie ein Erfolg; Symbol und Zeit beginnen mit der Ankunft. Eine stumme Ablehnung
  startet nichts.
- **Weg:** `applyState()` ruft `visu::setRoom(current_room)` nach `setPet()` für die Screens `Room`,
  `Result` und `Daycare`; `visu` lässt das Tier hinaus- und hereingehen ([[spec_visu#Zimmer]]). Im Menü und in
  der Status-Ansicht fasst die App das Zimmer nicht an, `visu` schiebt den Weg dort unsichtbar weiter.
- **Ankunft:** Im Timer „frame“ meldet die App nach `visu::tick()` die Ankunft (`gameplay::petArrived()`),
  sobald `!visu::inTransit()` gilt und `visu::room()` das Zimmer `current_room` ist. `petArrived()`
  startet den Timer (`kResultMs` bzw. `kRefuseMs`) und loggt `game: arrived current_room=<name>`;
  wiederholte Aufrufe tun nichts. Ohne laufende Frames (kein Display, Display aus, `enterSleep()`,
  Overlay-Start bei Display aus) gilt das Tier sofort als angekommen, so hängt kein Ergebnis fest;
  ein gesetztes Debug-Zimmer (`room …`, [[arch_firmware_konsole]]) ebenso. Beim Ausschalten
  des Displays beendet `enterSleep()` jeden Weg sofort (`visu::finishWalk()`), das Tier steht am Ziel.
- **Häufchen:** Sie liegen in `Home` und `Sickroom` (`visu::showsPoo()`). Beim Sauber machen hält die
  App die Häufchen-Änderung zurück, solange `current_room` keines davon ist und `visu` noch eines
  zeichnet; sie geht an `visu`, sobald das nicht mehr so ist (Debug-Zeile
  `game: poo to visu=<n> shown_room=<name>`). So sieht man die Häufchen beim Hinausgehen noch, und bei
  der Rückkehr sind sie weg.
- **Rückweg:** Er beginnt mit dem Ende des Ergebnisses und führt zum Ruheort. Wählt das Kind
  währenddessen eine neue Aktion, übernimmt `visu` das neue Ziel nach der Ankunft; die Ankunftsmeldung
  sorgt dafür, dass die neue Aktion trotzdem ihre volle Zeit zu sehen ist.
- **Ohne Weg:** Beim Boot mit einem Leben im `Sickroom` und nach dem Wecken des Displays steht das Tier
  sofort an seinem Ort (`visu::finishWalk()`; ein Türweg bleibt).

### Spielzeit

Die **Spielzeit** ist Echtzeit mal Faktor (`gametime::GameClock`, plattformneutral): Die
Uhr rechnet die vergangene `esp_time` zu ganzen Spielminuten und führt den Rest unter einer
Minute weiter; Aufrufe oft oder einmal ergeben dieselben Minuten. Der **Faktor** liegt bei 0 bis
1440 (0 hält die Zeit an, 1 ist Echtzeit, Werte darüber werden auf 1440 begrenzt); nach dem
Boot gilt `APP_GAME_SPEED` (`h/app_config.h`), `time speed <n>` stellt ihn bis zum Neustart um. Eine Änderung des Faktors lässt die bis dahin
angesammelte Zeit mit dem alten Faktor gelten. Die **Uhrzeit des Spiels** ist die Startuhrzeit
plus die Spielminuten (so rechnet der Kern); im Zeitraffer laufen Schonzeit
und Schlaf mit, bei Faktor 1 entspricht sie der Wanduhr. Startuhrzeit und Seed
legen `APP_GAME_START_CLOCK` und `APP_GAME_SEED` fest (`h/app_config.h`); bei -1 gilt die
`local_time` des Augenblicks (ohne gültige Weltzeit 15:00, der Standard von
`simulation.start_uhrzeit`) bzw. `esp_random()`. Nach einer Aus-Zeit kommt ein Uhr-Versatz dazu
([[arch_spielablauf_speicher#Boot mit Spielstand]]). Der Konsolenbefehl `start seed=… uhr=…`
beginnt ein Leben mit anderen Angaben; die Spieluhr beginnt dann von vorn.

Die Minuten rechnet **ein** Weg: derselbe Minutenschritt (`Console::catchUp(…, powered=true)`) wie
`time run` und `time warp`. Der Timer „gameminute“ (einmalig, `wakes = false`) steht auf der nächsten vollen
Spielminute (`usToNextMinute`, aufgerundet), rechnet die fälligen Minuten, setzt das Bild und
plant sich neu; bei Faktor 0, ohne Leben und nach dem Ende des Lebens ist er nicht gesetzt.
Im Light Sleep läuft er nicht; beim Wecken rechnet `gameplay::catchUp` alle versäumten
Minuten in einem Zug nach ([[#Ruhezustand und Light Sleep]]). Auch während einer Runde eines
Minispiels läuft er nicht; die Minuten folgen nach der Runde ([[arch_minigame#Exklusiver Betrieb]]). `time warp` rückt nur den
Kern vor; die Spieluhr, `esp_time` und `world_time` bleiben unberührt.

**Das Bild folgt dem Kern.** Nach jeder Spielminute und nach jedem Konsolenbefehl vergleicht
`gameplay` Stufe und Zustand des Bildes (`pet::lookOf`), Lampe, Häufchen, Status-Werte und
Symbol mit dem zuletzt gezeigten Stand und meldet Änderungen der App. Die Mängel-Bilder
(hungrig, müde, schmutzig, gelangweilt) kommen aus den aktuellen Werten (`deficitNow`), nicht
aus dem letzten Minuten-Schritt: Nach dem Füttern zeigt das Zimmer sofort den neuen Stand.
Ein Stufenwechsel des Kerns wird vorgemerkt
und startet das Overlay Schlüpfen (Stufe 0 → 1) bzw. Entwicklung, sobald es zu sehen ist
([[#Schlüpfen und Entwicklung]]); danach folgt das Bild wieder dem Kern. Die Animation verdeckt einen Mangel bis zu ihrem Ende. Es gibt keine
Zeile je Spielminute: geloggt wird, was sich ändert ([[arch_firmware_log]]).

### Anzeige

`showState` zeigt den Zustand der Screen-Maschine (nur mit Display, nicht bei
ausgeschaltetem Display):

- Ei-Auswahl: `visu::setPet` mit der Art unter dem Cursor, `setDifficulty` (gewählter Grad) und `showEgg(Art, Select)`.
- Grad-Ring: `visu::showMenu(Menu::Difficulty, Cursor)`; Reset-Frage: `showScreen(Reset)` und
  `setResetProgress`.
- Aktionsmenü: `visu::showActionMenu(ui::menuImage(Eintrag))` (sieben Einträge, mit „Betreuung“ vor „Zurück“; auf Leicht ohne „Betreuung“).
- Futter-Menü und Rückfrage: `visu::showMenu(Menu::Food, Cursor)` (0 Mahlzeit, 1 Kuchen, 2 Zurück) bzw.
  `showMenu(Menu::Confirm, Cursor)` (0 Nein, 1 Ja); liefert `visu` für einen gültigen Cursor `false`, loggt die
  App eine Warnung (`game: showMenu … refused`).
- Betreuungs-Szene (Screen `Daycare`): das Zimmer mit dem Zettel und den Punkten des Sperrcodes
  ([[#Futter-Menü und Betreuung]]); `setDoorNote` folgt dem Zustand der Maschine (`inDaycare()`) und wird nur bei einer Änderung gesetzt.
- Status-Ansicht: `setDifficulty` (Grad des laufenden Lebens) und `visu::showStatus(StatusView)`. Die Werte (HP, Satt, Fitness, Spaß) liefert
  der Spielkern (`gameplay::status()`, auf ganze Zahlen 0 bis 100 gerundet), die Marken an den
  Zonengrenzen kommen aus den Standardwerten des Balancings (`tama::defaultBalance()`,
  `static_assert`s prüfen sie); das Thermometer erscheint, solange der Kern das Tier krank
  meldet, das grüne Plus, solange die Medizin wirkt (`StatusView::healing`). Die Ansicht wird bei
  jeder Änderung eines Wertes neu gesetzt.
- Zimmer und Ergebnis (Screen `Room`, `Result` und `Daycare`): `visu::setPet` (Art und Seed),
  `setRoom(current_room)` ([[#Zimmer des Tieres]]), `setHealing(gameplay::medicineActive())`, `setFacing(Right)`, `showPetImage(imageId(pet))`; das Schlüpfen ist die Bild-ID
  `<ART>_EGG_HATCH`. Passt die Bild-ID nicht zur gesetzten Art, loggt die App eine Warnung
  (`game: picture … does not fit the pet`). Dazu `visu::showSymbol(gameplay::resultSymbol())`:
  das Symbol der Ablehnung, `None` entfernt es, und `visu::showInfoBox` für die Restzeit-Box.
- Debug-Text (`showText`): der Name des Screens in Ei-Auswahl, Aktionsmenü, Futter-Menü, Rückfrage,
  Betreuung und Status-Ansicht, im Zimmer der Name der Bild-ID (`CAT_BABY_NORMAL`); so ist jeder Schritt
  am Gerät prüfbar.
- Seeds der drei Tiere: Katze 1234, Hund 4321, Eule 2468.
- Zimmer: Die Lampe (`visu::setLamp`) folgt dem Licht des Kerns, die Häufchen
  (`visu::setPoo`) den liegenden Häufchen des Kerns, höchstens 2 (so viele passen ins
  Zimmer). Ohne Leben: Lampe an, keine Häufchen. Das Fenster zeigt die Sonne von
  `schlaf.schonzeit_bis` bis vor `schlaf.schonzeit_ab` (die Standardwerte des Balancings aus
  `//src/core/balance`, ein `static_assert` prüft sie), sonst den Mond; solange ein Leben läuft
  und seine erste Spielminute gerechnet ist, nach der Uhr des Spiels, sonst nach `local_time`
  (ohne gültige Weltzeit ist es Tag). Der Timer „alive“ prüft das Fenster einmal je Sekunde
  und meldet einen Wechsel (`game: window -> day|night`); es kann also bis zu 1 s nachlaufen.

Der Timer „frame“ ruft `visu::tick` mit der echten vergangenen Zeit seit dem letzten Lauf
und stellt sich danach auf `visu::nextTickMs()` neu; jede Änderung dessen, was `visu` zeigt,
stößt ihn mit `kickFrame()` sofort an ([[arch_visu#Takt]]); dabei misst er die Dauer jedes Takts (`max_frame_us`) und zählt
die Takte, in denen Pixel gesendet wurden (`frames`). Die Tasten, die Spielzeit und
die Ruhezeit arbeiten ab dem Boot auch ohne Display; dann fehlt nur die Anzeige.

## Ruhezustand und Light Sleep

Nach `APP_IDLE_TIMEOUT_S` Sekunden ohne Tastendruck und ohne serielle Zeile (`h/app_config.h`;
Testwert 20, im Spiel 120; ein anderer Wert heißt neu bauen und flashen, die Startzeile nennt
ihn) geht das Gerät schlafen. Jeder echte oder virtuelle Druck, jedes Halten und jede
serielle Zeile setzt den Timer „idle“ neu. Während einer Runde eines Minispiels läuft der
Timer nicht, das Display bleibt an; geht das Display auf dem Weg zum Spielen aus, ist die
Aktion abgebrochen (`gameplay::cancelPlay()`).

**Einschlafen:** Der Timer „idle“ gibt der Screen-Maschine `IdleTimeout`; sie geht nach
`DisplayOff`. Die App hält die Timer „idle“ und „frame“ an, speichert den Spielstand, loggt `power: sleep (idle <n> s)`
und schaltet das Panel ab (`display::Display::sleep()`, [[arch_display#Schlaf]]).
Solange der Screen `DisplayOff` ist, ruft `app::run()` nach den fälligen Timern
`sleepStep()` statt `power::idle`: `power::lightSleep(g_sched.nextWakeMs(true))`. Die
Obergrenze ist die Zeit bis zum nächsten **weckenden** Timer (`wakes`, [[spec_sched]]); ohne
einen (`kNoTimer`) gibt es keine Timer-Weckquelle.

**Weckquellen** (`power::lightSleep`, danach wieder abgeschaltet, damit die Tastenabfrage
nicht gestört wird):

- die drei Tasten-Pins als GPIO-Wakeup bei LOW (gedrückt); eine schon gedrückte Taste weckt
  sofort,
- die serielle Schnittstelle UART0 (Schwelle: drei RX-Flanken, das IDF-Minimum); die
  Zeichen, die wecken, gehen verloren, die folgenden kommen normal an,
- der Timer bis zum nächsten weckenden Timer; das ist nur „timesync“ (der nächtliche
  Zeitabgleich). „gameminute“, „overlay“, „idle“, „frame“, „alive“, „buttons“ und „serial“ wecken das
  Gerät nicht; ihre Läufe sammeln sich und laufen nach dem Wecken einmal.

Vor dem Schlaf leert `lightSleep` die serielle Ausgabe (`Serial.flush`). Scheitert ein
Aufruf an das IDF, steht eine Warnung `power: … failed: <Fehler>` im Log; startet der
Schlaf nicht, ist die Ursache `other`. `esp_time` läuft im Light Sleep weiter (das IDF
rechnet die Schlafzeit dazu); an ihr misst die App die geschlafene Zeit.

**Wecken:** `sleepStep()` loggt `power: wake after <s> s (<Ursache>)` mit `button`,
`uart`, `timer` oder `other` und unterscheidet:

- `timer`: Es kehrt zurück; `app::run()` führt die fälligen Timer aus und der nächste
  Durchlauf schläft wieder (das Display bleibt aus).
- `uart`: `commands::noteUartWake()` ([[arch_firmware_konsole]]).
- `button`: `buttons::swallowPress()` ([[arch_firmware#Tasten]]).
- `uart` und `button`: dann **zuerst die Nachberechnung**, dann das Ereignis `Wake`. Die
  Nachberechnung ist `gameplay::catchUp`: Der Kern rechnet alle seit der letzten Rechnung
  fälligen Spielminuten in einem Zug, mit demselben Schritt wie im Wachbetrieb
  ([[#Spielzeit]], [[spec_state_machine_screens#Nachberechnung nach dem Schlaf]]); die App loggt
  `game: catch-up <s> s, <n> min -> <ID> (<PET_…>)`. Ohne Leben tut sie nichts. Danach
  geht die Screen-Maschine ins Zimmer (ohne Tier in die Ei-Auswahl), die App schaltet das
  Panel an (`wake()`, das Licht bleibt aus), zeichnet das ganze Bild neu (`visu::invalidate`),
  startet „frame“ und „idle“ und zeigt den Zustand; das erste fertige Bild schaltet das Licht ein
  ([[arch_display#Schlaf]]). Ohne `visu` gibt es kein Bild, dann geht das Licht sofort an.
  Ein Weg des Tieres ist beim Einschlafen beendet ([[#Zimmer des Tieres]]); ein Stufenwechsel der
  Nachberechnung wird vorgemerkt ([[#Schlüpfen und Entwicklung]]).

Der Druck, der geweckt hat, tut sonst nichts (`swallowPress` schluckt auch sein Loslassen),
zählt aber als Blick ([[#Aktionen mit den Tasten]]); ein offenes Menü ist nach dem Wecken
geschlossen.
