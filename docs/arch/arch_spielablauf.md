---
type: arch
topic: system
status: aktuell
---

# Architektur: Spielablauf am Gerät

Wie das Spiel am Gerät abläuft: die Screens (Ei wählen, Zimmer, Menü, Status), die
Spielzeit (Spieluhr und Minuten des Spielkerns), die Anzeige und der Ruhezustand mit
Light Sleep samt der Nachberechnung beim Wecken. Ist-Stand, datumsfrei. Das
Modulgerüst der Firmware (Schichten, Start, Hauptschleife, Timer, Tasten, Konsole, Log-Zeilen)
steht in [[arch_firmware]]; die Zustandsmaschine in [[spec_state_machine]], das
Display in [[arch_display]], die Visualisierung in [[arch_visu]]. Die Prüfung am Gerät
steht in [[howto_build_flash#Spielablauf am Gerät prüfen]], das Warum in [[decisions]].

## Spielablauf

Die Firmware fährt den „PoC 4“: Ei wählen, das Ei schlüpft im Zimmer, das Tier lebt
nach den echten Regeln des Spielkerns (Werte sinken, Schlaf, Häufchen, Krankheit, Geist
oder Engel), dazu Aktionsmenü, Status-Ansicht, Display aus mit Light Sleep und Reset.
Gepflegt wird das Tier mit den drei Tasten ([[#Aktionen mit den Tasten]]) oder über die
Konsole (`act …`, [[arch_firmware#Konsole]]); beide gehen über denselben Weg. Es gibt
keinen Spielstand: Nach einem Neustart
beginnt das Spiel bei der Ei-Auswahl. Zustände, Ereignisse und Verhalten stehen in
[[spec_state_machine]]. Zwei Dateien verdrahten:

- `src/app.cpp` hält die Screens: ein `pet::Pet` (das Bild des Tieres) und darauf eine
  `ui::Machine`, macht aus Tasten und Timern `ui::Event` und ruft `handle()`. Nur bei einem
  `Result` mit Wirkung (`any()`) schreibt es genau eine `ui:`-Zeile und zeigt den Zustand über
  `visu`; ein Ereignis ohne Wirkung ist eine Debug-Zeile. Es enthält keine Spiellogik.
- `src/gameplay.cpp` (Namespace `gameplay`) besitzt das Spiel: die Spiel-Konsole mit dem
  Spielkern (Balancing: die Standardwerte, Schwierigkeit Normal bis zum nächsten
  `start stufe=…`), die Spieluhr und die Overlays. Es setzt nach jeder Spielminute und jeder
  Aktions-Wirkung das Bild des Tieres aus dem Kern (`pet::lookOf`,
  [[spec_state_machine#Vom Spielkern zum Bild]]) und meldet der App über `gameplay::Hooks`, was
  sich geändert hat (Bild, Lampe, Häufchen, Status-Werte, Symbol, Ende eines Ergebnis-Bildes). Ein Leben beginnt mit M auf der
  Ei-Auswahl (`startLife`) oder mit einem Konsolenbefehl `start`/`reset` (die App speist dann
  `ui::Event::LifeStarted` ein; ein offener Screen wechselt ins Zimmer, bei ausgeschaltetem
  Display bleibt er aus).

| Quelle | Ereignis |
|---|---|
| Timer „buttons“ (10 ms): Einzeldruck, gezählt beim Loslassen | `L`, `M`, `R` (bei mehreren gleichzeitig in dieser Reihenfolge) |
| Timer „buttons“: `HoldDetector(L \| R, 5000 ms)` über `buttons::held()` | `HoldLR` |
| `gameplay::Hooks::resultEnded` (das Ergebnis-Bild ist vorbei) | `ResultDone` |
| Timer „idle“ (`APP_IDLE_TIMEOUT_S` nach dem letzten Druck oder der letzten seriellen Zeile) | `IdleTimeout` |
| Wecken aus dem Light Sleep durch die serielle Eingabe oder eine Taste | `Wake` (bei einer Taste mit dem Druck selbst: `swallowPress`, [[#Ruhezustand und Light Sleep]]) |
| Konsolenbefehl `start` oder `reset` (`Console::lifeCount()` hat sich geändert) | `LifeStarted` |

Druck und Halten kommen aus echten oder virtuellen Tasten ([[arch_firmware#Tasten]]); die App unterscheidet
sie nicht. `ResultShown` speist die App selbst ein, wenn eine Aktion ein Ergebnis-Bild gestartet hat.

### Aktionen mit den Tasten

M auf einem Eintrag des Aktionsmenüs und R im Zimmer führen eine Pflege-Aktion aus: Die
Screen-Maschine meldet sie im `Result` (`menuItemChosen` bzw. `lightToggle`), die App ruft
`gameplay::act(Aktion)`. Das ist `Console::act` mit Geschick 1 (Spielen zählt als voll gelungen) –
dieselbe Funktion, die der Konsolenbefehl `act` benutzt (`Console::act`, `src/core/console`; sie
schreibt keine Antwortzeile, das macht `cmdAct` mit den Texten des Protokolls). So ist eine
Aktion mit den Tasten bitgleich zur Aktion über die Konsole. Danach folgt das Bild
(`refresh`) und die Timer werden neu geplant (`replan`).

| Menü-Eintrag bzw. Taste | Aktion | Overlay | Zimmer | Bild bei Erfolg |
|---|---|---|---|---|
| Spielen | `Play` | `Play` | `Playroom` | normaler Vorrang |
| Füttern | `Feed` | `Eating` | `Kitchen` | `PET_EATING` |
| Sauber machen | `CleanAll` (jedes liegende Häufchen, je das jüngste) | `Clean` | `Utility` | normaler Vorrang |
| Baden | `Bath` | `Bath` | `Bathroom` | `PET_BATH` |
| Medizin | `Medicine` | `Medicine` | `Sickroom` | `PET_MEDICINE` |
| R im Zimmer (nur solange das Tier lebt) | `LightToggle`: Licht an bzw. aus, jederzeit | keines | – | keines |

Das einzelne `act sauber` der Konsole (ein Häufchen) zeigt kein Ergebnis; nur `CleanAll` hat ein
Overlay.

`Console::act` prüft wie `act` die Ablehnung (`Refusal`): kein Leben, noch keine Spielminute, tot,
Ei (jede Aktion außer dem Licht), danach die Regeln der Aktion. Eine Ablehnung, die die Tasten
erreichen können, zeigt `PET_REFUSE` (Kopfschütteln) mit dem Symbol des Grundes
(`ui::refusalView`, `src/core/ui/refusal.h`); jede andere (kein Leben, tot, Kuchen, Häufchen-Index,
Licht schon an/aus, Betreuung) ist mit den drei Tasten nicht erreichbar und wird nur geloggt.
Das Licht ist ein Zustand des Zimmers: `Pet::canLightOff()` gilt, solange die Lampe an ist, zu jeder
Uhrzeit, im Ei und bei schlafendem Tier; es gibt keinen Ablehnungsgrund „noch Tag“.

| Grund | Symbol |
|---|---|
| Füttern: satt | `Full` |
| Spielen: HP zu niedrig / Fitness zu niedrig / Satt zu niedrig (in dieser Reihenfolge) | `Weak` / `Tired` / `Hunger` |
| Baden: sauber genug | `Clean` |
| Sauber machen: kein Häufchen | `NoPoo` |
| Medizin: starker Mangel | je nach Bedürfnis `Hunger`, `Boredom`, `Dirt` |
| Medizin: wirkt noch | `Clock` |
| Medizin: nicht krank | keines, nur Kopfschütteln |
| Ei (jede Aktion außer dem Licht), noch keine Spielminute | `Cross` |

**Schlafendes Tier.** `Console::act` merkt sich, ob das Tier schlief (`ActResult::asleep`).
Füttern, Kuchen, Baden, Spielen und Medizin wecken ein schlafendes Tier (Nickerchen und
Nachtschlaf) auch dann, wenn die Aktion abgelehnt wird: `act` weckt vor dem Rückgabewert
(`ActResult::woke`), das wache Tier zeigt `PET_REFUSE` samt Symbol wie oben. Das Wecken kostet
Fitness und Spaß (`schlaf.wecken_kosten`, `schlaf.wecken_spass`). Eine ausgeführte Reinigung
weckt es ebenfalls (`Pet::clean` ruft `wake()` wie Baden, `src/core/game/game.cpp`) und zeigt ihr
Ergebnis, denn das Tier ist danach wach; bei `CleanAll` weckt und kostet nur die erste Reinigung.
Eine abgelehnte Reinigung (kein Häufchen) weckt nicht (`wakesWhenRefused` in `Console::act`
umfasst Sauber machen nicht): Eine Ablehnung, die das Tier schlafen lässt (`asleep && !woke`),
zeigt weder Ergebnis noch Symbol, es bleibt bei der Log-Zeile ([[arch_firmware#Log-Zeilen]]).
`ui::refusalView` bekommt das als dritten Parameter (`stillAsleep`); er gilt nur noch für die
abgelehnte Reinigung.

**Ergebnis.** Es ist ein weiteres Overlay wie Schlüpfen und Entwicklung (`pet::Overlay`
`Eating`, `Bath`, `Medicine`, `Play`, `Clean`, `Refuse`) und nutzt denselben Timer „overlay“:
`kResultMs` (5 s) für die fünf Aktionen, `kRefuseMs` (2 s) für eine Ablehnung (beide in
`src/core/pet/pet.h`). Die Zeit beginnt erst mit der Ankunft des Tieres im Zimmer der Aktion
([[#Zimmer des Tieres]]). Beim Start speist die App `ResultShown` ein (Screen `Result`, Tasten
ohne Wirkung, auch auf dem Hinweg); läuft der Timer ab, meldet `gameplay` es über
`Hooks::resultEnded()`, die App speist `ResultDone` ein (Screen `Room`, `current_room` ist
wieder `Home`, die Tasten wirken, das Tier läuft heim), das Bild folgt dem Kern. Schlüpft das Tier oder
entwickelt es sich während des Ergebnisses, ersetzt die Animation es (`refresh` meldet dessen Ende);
eine Aktion während Schlupf oder Entwicklung wirkt im Kern, zeigt aber kein Ergebnis und kein
Symbol. Auch der Tod beendet das Ergebnis. Das Symbol (`gameplay::resultSymbol()`) geht mit dem
Ergebnis: `visu::showSymbol` setzt es beim Start und entfernt es beim Ende.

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

### Zimmer des Tieres

`current_room` (`gameplay::currentRoom()`, Typ `pet::Room`) ist das Zimmer, in dem das Tier gerade
ist: `pet::roomOf(Overlay)` bildet das Overlay auf das Zimmer ab (Tabelle oben, sonst `Home`).
`pet::Room` hat dieselben Namen und dieselbe Reihenfolge wie `visu::Room`; `src/app.cpp` prüft das
mit einem `static_assert` und übersetzt in `toVisu()`. Ändert sich `current_room`, meldet
`gameplay` die Änderung `kRoom`.

- **Start:** Ein Ergebnis beginnt im Zustand „wartet auf Ankunft“ (`gameplay::waitingForArrival()`), der
  Timer läuft noch nicht. Schlüpfen und Entwicklung starten ihren Timer sofort. Die Ablehnung bleibt
  in `Home`, wartet aber ebenfalls auf die Ankunft, falls das Tier gerade heimläuft.
- **Weg:** `applyState()` ruft `visu::setRoom(current_room)` nach `setPet()` für die Screens `Room`
  und `Result`; `visu` lässt das Tier hinaus- und hereingehen ([[spec_visu#Zimmer]]). Im Menü und in
  der Status-Ansicht fasst die App das Zimmer nicht an, `visu` schiebt den Weg dort unsichtbar weiter.
- **Ankunft:** Im Timer „frame“ meldet die App nach `visu::tick()` die Ankunft (`gameplay::petArrived()`),
  sobald `!visu::inTransit()` gilt und `visu::room()` das Zimmer `current_room` ist. `petArrived()`
  startet den Timer (`kResultMs` bzw. `kRefuseMs`) und loggt `game: arrived current_room=<name>`;
  wiederholte Aufrufe tun nichts. Ohne laufende Frames (kein Display, Display aus, `enterSleep()`,
  Overlay-Start bei Display aus) gilt das Tier sofort als angekommen, so hängt kein Ergebnis fest;
  ein gesetztes Debug-Zimmer (`room …`, [[arch_firmware#Konsole]]) ebenso. Ein Weg bleibt bei
  Display aus stehen und läuft nach dem Wecken weiter.
- **Häufchen:** Sie liegen nur in `Home`. Beim Sauber machen hält die App die Häufchen-Änderung
  zurück, solange `current_room` nicht `Home` und `visu` noch `Home` zeichnet; sie geht an `visu`,
  sobald `Home` nicht mehr gezeichnet wird (Debug-Zeile `game: poo to visu=<n> shown_room=<name>`).
  So sieht man die Häufchen beim Hinausgehen noch, und bei der Rückkehr sind sie weg.
- **Heimweg:** Er beginnt mit dem Ende des Ergebnisses. Wählt das Kind währenddessen eine neue
  Aktion, übernimmt `visu` das neue Ziel nach der Ankunft in `Home`; die Ankunftsmeldung sorgt
  dafür, dass die neue Aktion trotzdem ihre volle Zeit zu sehen ist.

### Spielzeit

Die **Spielzeit** ist Echtzeit mal Faktor (`gametime::GameClock`, plattformneutral): Die
Uhr rechnet die vergangene `esp_time` zu ganzen Spielminuten und führt den Rest unter einer
Minute weiter; Aufrufe oft oder einmal ergeben dieselben Minuten. Der **Faktor** liegt bei 0 bis
1440 (0 hält die Zeit an, 1 ist Echtzeit, Werte darüber werden auf 1440 begrenzt); nach dem
Start gilt 1, `time speed <n>` stellt ihn um. Eine Änderung des Faktors lässt die bis dahin
angesammelte Zeit mit dem alten Faktor gelten. Die **Uhrzeit des Spiels** ist die Startuhrzeit
plus die Spielminuten (so rechnet der Kern); im Zeitraffer laufen Schonzeit
und Schlaf mit, bei Faktor 1 entspricht sie der Wanduhr. Startuhrzeit und Seed
legen `APP_GAME_START_CLOCK` und `APP_GAME_SEED` fest (`h/app_config.h`); bei -1 gilt die
`local_time` des Augenblicks (ohne gültige Weltzeit 15:00, der Standard von
`simulation.start_uhrzeit`) bzw. `esp_random()`. Der Konsolenbefehl `start seed=… uhr=…`
beginnt ein Leben mit anderen Angaben; die Spieluhr beginnt dann von vorn.

Die Minuten rechnet **ein** Weg: dieselbe Kernfunktion (`Console::advance`) wie `time run` und
`time warp`. Der Timer „gameminute“ (einmalig, `wakes = false`) steht auf der nächsten vollen
Spielminute (`usToNextMinute`, aufgerundet), rechnet die fälligen Minuten, setzt das Bild und
plant sich neu; bei Faktor 0, ohne Leben und nach dem Ende des Lebens ist er nicht gesetzt.
Im Light Sleep läuft er nicht; beim Wecken rechnet `gameplay::catchUp` alle versäumten
Minuten in einem Zug nach ([[#Ruhezustand und Light Sleep]]). `time warp` rückt nur den
Kern vor; die Spieluhr, `esp_time` und `world_time` bleiben unberührt.

**Das Bild folgt dem Kern.** Nach jeder Spielminute und nach jedem Konsolenbefehl vergleicht
`gameplay` Stufe und Zustand des Bildes (`pet::lookOf`), Lampe, Häufchen, Status-Werte und
Symbol mit dem zuletzt gezeigten Stand und meldet Änderungen der App. Die Mängel-Bilder
(hungrig, müde, schmutzig, gelangweilt) kommen aus den aktuellen Werten (`deficitNow`), nicht
aus dem letzten Minuten-Schritt: Nach dem Füttern zeigt das Zimmer sofort den neuen Stand.
Ein Stufenwechsel des Kerns startet
den Timer „overlay“: Schlüpfen (Stufe 0 → 1) bzw. Entwicklung zeigt das Bild 2,1 s
(`pet::kHatchMs`, `kEvolutionMs`), danach folgt es wieder dem Kern. Das gilt auch nach der
Nachberechnung. Die Animation verdeckt einen Mangel bis zu ihrem Ende. Es gibt keine
Zeile je Spielminute: geloggt wird, was sich ändert ([[arch_firmware#Log-Zeilen]]).

### Anzeige

`showState` zeigt den Zustand der Screen-Maschine (nur mit Display, nicht bei
ausgeschaltetem Display):

- Ei-Auswahl: `visu::setPet` mit der Art unter dem Cursor und `showEgg(Art, Select)`.
- Aktionsmenü: `visu::showActionMenu(ui::menuImage(Eintrag))`.
- Status-Ansicht: `visu::showStatus(StatusView)`. Die Werte (HP, Satt, Fitness, Spaß) liefert
  der Spielkern (`gameplay::status()`, auf ganze Zahlen 0 bis 100 gerundet), die Marken an den
  Zonengrenzen kommen aus den Standardwerten des Balancings (`tama::defaultBalance()`,
  `static_assert`s prüfen sie); das Thermometer erscheint, solange der Kern das Tier krank
  meldet. Die Ansicht wird bei jeder Änderung eines Wertes neu gesetzt.
- Zimmer und Ergebnis (Screen `Room` und `Result`): `visu::setPet` (Art und Seed),
  `setRoom(current_room)` ([[#Zimmer des Tieres]]), `setFacing(Right)`, `showPetImage(imageId(pet))`; das Schlüpfen ist die Bild-ID
  `<ART>_EGG_HATCH`. Passt die Bild-ID nicht zur gesetzten Art, loggt die App eine Warnung
  (`game: picture … does not fit the pet`). Dazu `visu::showSymbol(gameplay::resultSymbol())`:
  das Symbol der Ablehnung, `None` entfernt es.
- Debug-Text (`showText`): der Name des Screens in Ei-Auswahl, Aktionsmenü und
  Status-Ansicht, im Zimmer der Name der Bild-ID (`CAT_BABY_NORMAL`); so ist jeder Schritt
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
serielle Zeile setzt den Timer „idle“ neu.

**Einschlafen:** Der Timer „idle“ gibt der Screen-Maschine `IdleTimeout`; sie geht nach
`DisplayOff`. Die App hält die Timer „idle“ und „frame“ an, loggt `power: sleep (idle <n> s)`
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
- `uart`: `commands::noteUartWake()` ([[arch_firmware#Konsole]]).
- `button`: `buttons::swallowPress()` ([[arch_firmware#Tasten]]).
- `uart` und `button`: dann **zuerst die Nachberechnung**, dann das Ereignis `Wake`. Die
  Nachberechnung ist `gameplay::catchUp`: Der Kern rechnet alle seit der letzten Rechnung
  fälligen Spielminuten in einem Zug, mit demselben Schritt wie im Wachbetrieb
  ([[#Spielzeit]], [[spec_state_machine#Nachberechnung nach dem Schlaf]]); die App loggt
  `game: catch-up <s> s, <n> min -> <ID> (<PET_…>)`. Ohne Leben tut sie nichts. Danach
  geht die Screen-Maschine ins Zimmer (ohne Tier in die Ei-Auswahl), die App schaltet das
  Panel an (`wake()`, das Licht bleibt aus), zeichnet das ganze Bild neu (`visu::invalidate`),
  startet „frame“ und „idle“ und zeigt den Zustand; das erste fertige Bild schaltet das Licht ein
  ([[arch_display#Schlaf]]). Ohne `visu` gibt es kein Bild, dann geht das Licht sofort an.
  Ein Weg des Tieres bleibt im Schlaf stehen und läuft danach weiter ([[#Zimmer des Tieres]]).

Der Druck, der geweckt hat, tut sonst nichts (`swallowPress` schluckt auch sein Loslassen),
zählt aber als Blick ([[#Aktionen mit den Tasten]]); ein offenes Menü ist nach dem Wecken
geschlossen.
