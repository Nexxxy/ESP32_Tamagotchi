---
type: spec
topic: system
status: aktuell
---

# Spec: Schnittstelle `visu` und Ausgabe an die Anzeige

Der verbindliche Vertrag der Visualisierung: die Aufrufe von `src/visu`
(Namespace `visu`, `visu.h`), ihre Wertebereiche und Rückgaben, die Abbildung
auf LUXEL, die Ausgabe-Schnittstelle zur Display-HAL (`luxel::SceneOutput`) und
die Geometrie des Panels (`src/hal/panel.h`). Präsens, datumsfrei. Aufbau und
Datenfluss: [[arch_visu]]; die HAL, die die Ausgabe bedient: [[arch_display]];
die API der Bibliothek:
[`libs/LUXEL/API.md`](../../libs/LUXEL/API.md); die Bilder, die das Spiel
braucht: [[konzept_spiel_grafik]]; das Warum steht in [[decisions]], was noch
kommt, in [[todo]].

## Verwendung

```cpp
visu::init(display);                       // einmal; display ist ein luxel::SceneOutput
visu::setPet(visu::Species::Cat, 1234);    // sagen, was zu sehen ist
visu::setLamp(true);
visu::setPoo(2);
// danach, wenn nextTickMs() es verlangt:
visu::tick(50);                            // Zeit seit dem letzten Aufruf in ms
```

- **Nur sagen, was zu sehen ist.** Das Spiel kennt keinen LUXEL-Typ; `visu.h`
  deklariert die Ausgabe nur vor (`luxel::SceneOutput`) und nimmt für Minispiele
  die Bühne als reine Daten (`src/core/minigame/stage.h`). Wie etwas aussieht,
  entscheidet LUXEL.
- **Ein Bildschirm, ein globaler Zustand**, nicht threadsicher: alle Aufrufe
  kommen aus dem Loop-Task. Plattformneutral, kein Heap.
- Die `set…`-Aufrufe ändern nur den Zustand; `tick` zeichnet und sendet, was sich
  seit dem letzten Bild geändert hat.
- Bis `setPet` gerufen wurde, zeigt das Zimmer kein Tier.

## Rückgabewerte

Alle Aufrufe der Gruppen Tier, Zimmer, Overlays und Screens liefern `bool`:

- `true`: Die Anforderung wird gezeigt.
- `false`: Sie wird **nicht (vollständig)** gezeigt, weil LUXEL sie noch nicht
  kann oder weil sie die Grenzen des Zimmers übersteigt; der Zustand bleibt, wie
  er war, bzw. nimmt die Grenze an (s. die Tabellen). Das ist kein Fehler: Das
  Spiel darf die Aufrufe schon heute absetzen. Was `false` liefert, zeigt
  `visu` auch nicht als eigenen Platzhalter.

## Frame

| Aufruf | Wirkung |
|---|---|
| `init(output)` | bindet die Ausgabe (`luxel::SceneOutput&`, muss alle späteren Aufrufe überleben); der nächste `tick` zeichnet das ganze Bild |
| `invalidate()` | erzwingt das ganze Bild beim nächsten `tick` (etwas anderes hat in das Display geschrieben) |
| `tick(dtMs)` | lässt Uhr und Tier um `dtMs` Millisekunden weiterlaufen und sendet, was sich geändert hat; `true`, wenn Pixel gesendet wurden; `false`, wenn nichts zu senden war, `init` fehlt oder die Ausgabe keinen Puffer lieferte |
| `nextTickMs()` | gleich nach `tick`: Millisekunden bis zum nächsten sinnvollen `tick`; 0, sobald seit dem letzten `tick` etwas gesetzt oder gezeigt wurde (und vor dem ersten), sonst die Zeit bis zur nächsten Animationsänderung, höchstens 250 ms (das Tier verlangt Schritte unter 256 ms); auf den Minispiel-Bildschirmen: Bühne 20 ms, Sterne 40 ms in den ersten 1,5 s, danach bis zum nächsten Funkeln (höchstens 250 ms), Titelbild 250 ms |

`tick` wird gerufen, wenn `nextTickMs()` es verlangt (nach jedem `set…`/`show…` sofort);
`dtMs` ist die echte vergangene Zeit seit dem letzten Aufruf. LUXEL verlangt für die
Animation höchstens 256 ms je Schritt, größere Werte laufen langsamer ([[arch_visu#Takt]]).

## Tier

| Aufruf | Bedeutung | Rückgabe |
|---|---|---|
| `setPet(Species, seed)` | Tierart (`Cat`, `Dog`, `Owl`) und Seed; derselbe Seed ergibt mit derselben Bibliotheksversion dasselbe Individuum. Bei geänderter Art oder geändertem Seed teuer (erzeugt das Tier neu), sonst ohne Wirkung | `true` |
| `setPetState(PetState)` | Zustand des Tieres; unterstützt sind `Idle` und `Walking` | `true` für `Idle`, `Walking`; sonst `false` |
| `setFacing(Facing)` | Blickrichtung `Right` oder `Left` | `true` |
| `setFood(Food)` | Futter im Napf beim Fressen und in der Gedankenblase beim Hunger: `Meal` (nach Art: Katze Fisch, Hund Knochen, Eule eigener Fisch) oder `Cake`; bleibt, bis es geändert wird, am Anfang `Meal` | `true` |
| `petImageDone()` | `false`, solange eine einmalige Animation des zuletzt mit `showPetImage` gezeigten Bildes noch läuft (Schlüpfen, Entwicklung, Kopfschütteln, Medizin) oder wegen eines Wegs noch nicht begonnen hat; `true`, wenn sie durch ist, und bei allen Schleifen. Schreitet nur mit `tick` fort | ohne Tier oder vor dem ersten `showPetImage`: `false` |
| `setStage(Stage)` | Altersstufe (`Baby` … `Senior`) | `false` |
| `showEgg(Species, EggPhase)` | Ei-Auswahl (`EggPhase::Select`): der ganze Bildschirm, nicht das Zimmer; das Ei der Art in der Mitte, darunter sein Name („Kätzchen-Ei“, „Hunde-Ei“, „Eulen-Ei“), links „<“ und rechts „>“ als Hinweis auf L und R. Das Tier muss mit `setPet` für diese Art gesetzt sein. `Lying` und `Hatching` gibt es nicht (das liegende Ei im Zimmer zeigt `showPetImage` mit `<ART>_EGG`, das schlüpfende mit `<ART>_EGG_HATCH`) | `true` für `Select` mit passender Art; sonst `false` |
| `showPetImage(ImageId)` | das Zimmer mit dem Tier im Bild der flachen Bild-ID ([[spec_state_machine#Bild-ID und Übersetzer]]): schaltet vom Ei-Bildschirm zurück ins Zimmer (Hintergrund, Lampe, Fenster, Häufchen bleiben wie gesetzt) und setzt Stufe und Zustand. Die Art der ID muss die mit `setPet` gesetzte sein, sonst wird nichts gezeichnet. Eine unveränderte Stufe oder ein unveränderter Zustand startet nicht neu; das Schlüpfen (`<ART>_EGG_HATCH`) ist eine Animation, die einmal von vorn läuft, wenn das Bild dorthin wechselt | `true`; `false` bei ungültiger ID, bei einem Icon oder Menü-Eintrag (kein Tierbild), ohne `setPet` oder bei anderer Art |
| `showAngel(Species, AngelPhase)` | Engel (`Flying`, `Floating`) | `false` |
| `setDifficulty(Difficulty)` | Symbol des Grads (`Easy`, `Normal`, `Hard`, `Ultra`), klein (24 px) unten rechts in Ei-Auswahl und Status-Ansicht; auch für Normal; andere Bildschirme zeigen es nicht; bleibt bis zur Änderung, am Anfang `Normal` | `true` |

`PetState` kennt auch `Walking`, `Lying`, `Sick`, `Tired`, `Bored`, `Hungry`,
`Sleeping`, `FallingAsleep`, `WakingUp`, `Eating`, `HeadShake`, `Happy`,
`TakingPill`, `Bathing`, `Evolving`, `Dead`; über `setPetState` liefern außer
`Idle` und `Walking` alle `false`. Das Spiel setzt Stufe und Zustand des Tieres
über `showPetImage`, nicht über `setStage` und `setPetState`.

## Zimmer

| Aufruf | Bedeutung | Rückgabe |
|---|---|---|
| `setLamp(on)` | Lampe an (`LampOn`) oder aus (`LampOff`) | `true` |
| `setPoo(count)` | Zahl der Häufchen, 0 bis `kMaxPoo` (3); das Zimmer hat Platz für 2: bei mehr zeigt es 2 | `true` für 0 bis 2, `false` darüber |
| `setSky(Sky, stars)` | Fenster: `Day` zeigt die Sonne, `Night` den Mond und bis zu 4 Sterne (einen je Engel); mehr als 4 Sterne zeigt das Zimmer nicht | `true` (auch bei mehr als 4 Sternen) |
| `setDoorNote(shown)` | Tagesbetreuung: `true` = das Tier ist weg, das Wohnzimmer hat kein Tier und an der Tür hängt ein Zettel, die Häufchen bleiben; `false` = es ist zurück. Der Wechsel ist ein Weg durch die Tür (hinaus bzw. herein, `inTransit()` ist wahr); steht das Tier in einem anderen Zimmer, geht es zuerst ins Wohnzimmer; ein zurückkehrendes Tier kommt erst herein und geht dann in das Zimmer von `setRoom`. Ohne Tier, das läuft (Ei, Geist …), wechselt das Bild sofort | `true` |
| `setRoom(Room)` | schickt das Tier in ein Zimmer (`Playroom`, `Kitchen`, `Home`, `Utility`, `Bathroom`, `Sickroom`; Reihenfolge wie das Aktionsmenü, `Home` zwischen Füttern und Putzen). Das Tier läuft aus dem alten Zimmer über den Bildrand, das Bild wechselt, es läuft vom anderen Rand an seinen Platz; bis es da ist, zeigt es kein `showPetImage`-Bild und läuft (danach nimmt es das zuletzt gesetzte Bild an, die Reihenfolge von `setRoom` und `showPetImage` ist egal). Ohne Tier oder bei einem Tier, das nicht läuft (Ei, Schlüpfen, Entwicklung, Engel, Geist), wechselt das Zimmer sofort. Tür, Lampe, Fenster, Sonnenfleck und Sterne gehören zum Wohnzimmer (`Home`), die Häufchen zu `Home` und `Sickroom`; die Nacht dunkelt jedes Zimmer ab, `Home` und `Sickroom` bei ausgeschalteter Lampe stärker | `true` (`false` bei ungültigem Wert) |
| `showsPoo(Room)` | ob die Häufchen (`setPoo`) in diesem Zimmer sichtbar liegen: `Home` und `Sickroom` | `true` für diese beiden |
| `setHealing(on)` | die Medizin wirkt: grüne Plus-Zeichen steigen um das Tier auf, in jedem Zimmer, nicht während eines Wegs, nicht, solange es zur Tür hinaus ist, und nicht auf anderen Bildschirmen; solange sie laufen, verlangt `nextTickMs()` ihre Schritte | `true` |
| `room()`, `inTransit()` | gezeichnetes Zimmer; ob das Tier gerade zwischen zwei Zimmern oder durch die Tür läuft | – |
| `finishWalk()` | beendet jeden ausstehenden Weg (Zimmer und Tür) sofort: Das Tier steht dort, wohin es geschickt wurde; für ein Display, das ausgeht und keine Bilder mehr zeichnet | – |

`kRoomWalkMaxMs` (`visu.h`) ist die Obergrenze für einen Weg (von Zimmer zu Zimmer mit Hinausgehen und Hereinkommen zusammen, oder durch die Tür) für jede Art und Stufe, gemessen in der Zeit von `tick`; ein längerer Weg wird abgeschnitten, das Tier steht sofort am Ziel. `setPet` mit anderer Art oder anderem Seed und `showEgg` holen das Tier sofort ins Wohnzimmer. Das Spiel muss `setRoom` nicht rufen: ohne den Aufruf bleibt das Tier im Wohnzimmer.

Die Lage der Elemente steht in [[arch_visu#Das Zimmer]].

## Overlays und Screens

Ganze Bildschirme ohne Zimmer: Aktionsmenü, Futter-Menü, Grad-Ring, Rückfrage, Status-Ansicht und Reset-Screen; nachts sind sie abgedunkelt
(die Menüs und die Status-Ansicht mit ein paar Sternen).
Der Sperrcode, das Symbol und die Box gehören zum Zimmer:

| Aufruf | Bedeutung | Rückgabe |
|---|---|---|
| `showActionMenu(ImageId)` | Aktionsmenü: der Eintrag (`MENU_PLAY` bis `MENU_BACK` aus [[spec_state_machine#Bild-ID und Übersetzer]]) groß in der Mitte, sein Name darunter („Spielen“, „Füttern“, „Sauber machen“, „Baden“, „Medizin“, „Betreuung“, „Zurück“), links „<“ und rechts „>“ als Hinweis auf L und R; Layout wie die Ei-Auswahl. Zurück ins Zimmer mit `showPetImage` oder `showScreen(Room)` | `true`; `false` bei einer ID, die kein Menü-Eintrag ist (nichts ändert sich) |
| `showStatus(StatusView)` | Status-Ansicht: je Zeile das Icon des Wertes (`ICON_STAT_HP`, `_SATIETY`, `_FITNESS`, `_FUN`), ein Balken mit bis zu zwei Marken (`StatusBar`: Prozent 0 bis 100, `mark1`, `mark2`; -1 = keine Marke) und die Prozentzahl; darunter das Thermometer (`ICON_SICK`), wenn `StatusView::sick`, und links daneben ein grünes Plus, wenn `StatusView::healing` (auch bei gesundem Tier). Kein Hygiene-Balken (der Schmutz ist am Tier zu sehen). Ändert sich ein Wert, während die Ansicht offen ist, wird sie neu gesetzt | `true` |
| `showSymbol(Symbol)` | Symbol (32 × 32) für den Grund einer Ablehnung oder eine Ursache (`Hunger`, `Boredom`, `Dirt`, `Full`, `Tired`, `Weak`, `Clean`, `NoPoo`, `StillDay`, `Clock`, `Disease`, `Sick`, `Zzz`, `Cross`) oben rechts im Tier-Kasten des Zimmers, nach dem Tier gezeichnet; es gehört zum Zimmer (andere Bildschirme zeigen es nicht) und bleibt, bis `Symbol::None` es entfernt. `Cross` steht für „geht nicht“ (jede Aktion im Ei). `Symbol` steht in `src/visu/symbol.h` (ohne LUXEL-Abhängigkeit, auch von plattformneutralem Code nutzbar) | `true` |
| `showMenu(Menu, cursor)` | `Food`: ganzer Bildschirm wie das Aktionsmenü, Cursor 0 Mahlzeit der Tierart (`MENU_FOOD_FISH`, `_FISH_OWL`, `_BONE`), 1 Kuchen, 2 Zurück. `Difficulty`: ganzer Bildschirm wie das Aktionsmenü, Cursor 0 bis 3 Leicht, Normal, Schwer, Ultra (`DIFF_…`, großes Symbol, Name darunter), 4 Zurück (`MENU_BACK`). `Confirm`: ganzer Bildschirm mit der Frage „Wirklich abgeben?“, Cursor 0 Nein, 1 Ja. `Lock`: drei Punkte über dem Zimmer, Cursor = gefüllte (0 bis 3); verborgen, solange das Tier noch zur Tür hinausgeht; nach `showPetImage` rufen, jedes andere `show…` entfernt die Punkte. Das Aktionsmenü hat `showActionMenu` | `true`; `false` bei einem Cursor außerhalb des Bereichs, bei `Menu::None` (nichts ändert sich) |
| `setResetProgress(ResetPhase, percent)` | Inhalt des Reset-Screens: Phase `HoldLR` (L und R werden gehalten), `WaitM` (die Frage wartet auf M) oder `HoldM` (M wird gehalten), dazu der Balken 0 bis 100 (größere Werte zählen als 100; in `WaitM` ohne Prozentzahl). Darf vor `showScreen(Reset)` gerufen werden; jeder Aufruf markiert das Bild als geändert | `true` |
| `showInfoBox(utf8)` | Box mit einem kurzen Text (höchstens 22 Zeichen, z. B. „Restzeit: 09:12“) in der Mitte des Zimmers; `nullptr` oder `""` entfernt sie; auf den anderen Bildschirmen unsichtbar | `true` |
| `showScreen(Screen)` | Bildschirm (`Room`, `ComingSoon`, `Reset`); `Screen::Room` kehrt ins Zimmer zurück (wie `showPetImage`); `Screen::Reset`: ganzer Bildschirm „Reset?“ mit den Tasten L, M, R (die zu haltenden leuchten), Hinweis, Fortschrittsbalken und Abbruch-Zeile; ohne `setResetProgress` Phase `HoldLR` mit 0 % | `true` für `Room` und `Reset`, `false` für `ComingSoon` |
| `showText(utf8)` | **Debug-Text**, `true`: eine kleine Zeile (Maßstab 1, weiß auf Schwarz, höchstens 24 Zeichen, längere werden abgeschnitten) an fester Stelle unten, rechts der Häufchen und unter dem Tierkasten, im Zimmer und auf den anderen Bildschirmen; bleibt, bis er geändert wird; `nullptr` oder `""` entfernt ihn | `true` |

Die Zonenfarbe eines Balkens folgt den Marken: unter `mark1` rot, unter `mark2`
orange, sonst grün; die Marken sind die Zonengrenzen des Balancings (starker und
leichter Mangel).

Die Aufzählungen (`Species`, `Stage`, `PetState`, `Facing`, `EggPhase`,
`AngelPhase`, `Sky`, `Menu`, `Screen`, `Difficulty`, `ResetPhase`), die Strukturen `StatusBar` und
`StatusView` und die Konstante `kMaxPoo` stehen
in `src/visu/visu.h` (`Symbol` in `src/visu/symbol.h`); sie sind vollständig für das, was das Konzept verlangt
([[konzept_spiel_grafik]]), auch wenn LUXEL noch nicht alles zeigt.

## Minispiel-Bildschirme

`showStage`, `showSplash` und `showStars` nehmen den ganzen Bildschirm (kein Zimmer, kein Debug-Text);
solange einer davon gezeigt wird, laufen weder Tier noch Wege noch Zimmer-Effekte. Zurück geht es wie
von den anderen Bildschirmen mit `showPetImage` oder `showScreen(Room)`. Alle drei liefern immer
`true`. Was eine Bühne ist: [[spec_minigame#Bühne]].

| Aufruf | Bedeutung |
|---|---|
| `showStage(stage)` | die Bühne eines laufenden Spiels: Kulisse, Akteure in Zeichenreihenfolge, Herzen und Zeitbalken (ohne Herzen und Zeit ausgeblendet). Die Daten werden sofort übernommen; für jede Änderung neu rufen. Ohne Kulisse (`Backdrop::None`) Himmel und Boden ab `groundY` einfarbig. Jeder `tick` schreitet die Animationen der Akteure fort; das erste Zeigen nach einem anderen Bildschirm beginnt sie neu |
| `showSplash(name)` | das Titelbild eines Spiels; `name` ist ein fester Text (wird nicht kopiert) |
| `showStars(stars)` | das Ergebnis einer Runde, 0 bis 3 Sterne, nacheinander aufspringend; dieselbe Zahl erneut startet nicht von vorn |
| `setStageBoxes(on)` | Trefferboxen der Akteure über der Bühne; am Anfang aus, bleibt bis zur Änderung |

## Abbildung auf LUXEL

Welches LUXEL-Element zu welchem Aufruf gehört, legt `visu.cpp` fest; die Namen der
Kennungen stehen in `libs/LUXEL/LUXEL/Assets.h` (`ImageId`), `Types.h`
(`SpeciesId`, `Facing`) und `Animation.h` (`AnimationId`).

| `visu` | LUXEL |
|---|---|
| `Species::Cat`, `Dog`, `Owl` | `SpeciesId::Cat`, `Dog`, `Owl`; `Creature::generate(species, seed)` |
| `PetState::Idle`, `Walking` | `AnimationId::Idle`, `Walk` |
| Bild-ID, Art `CAT`, `DOG`, `OWL` | `SpeciesId::Cat`, `Dog`, `Owl` (muss zu `setPet` passen) |
| Bild-ID, Stufe `BABY`, `CHILD`, `TEEN`, `ADULT`, `GRAND` | LUXEL-Stufe `Baby`, `Child`, `Teen`, `Adult`, `Senior` (`Creature::setStage`) |
| Bild-ID, Zustand `NORMAL`, `SICK`, `BORED`, `SLEEPING`, `EATING`, `BATH`, `MEDICINE`, `EVOLUTION`, `HUNGRY`, `TIRED`, `REFUSE`, `HAPPY` | LUXEL-Zustand `Normal`, `Sick`, `Bored`, `Sleeping`, `Eating`, `Bathing`, `TakingPill`, `Evolving`, `Hungry`, `Tired`, `HeadShake`, `Happy` |
| Bild-ID `<ART>_EGG` | das liegende Ei: LUXEL-Stufe `Egg`, Zustand `Lying` |
| Bild-ID `<ART>_EGG_HATCH` | das schlüpfende Ei: LUXEL-Stufe `Egg`, Zustand `Hatching` |
| Bild-ID `ICON_STAT_HP`, `ICON_STAT_SATIETY`, `ICON_STAT_FITNESS`, `ICON_STAT_FUN` | LUXEL-Bilder `StatHp` (Herz), `StatSatiety` (Keule mit Knochen), `StatFitness` (Blitz), `StatFun` (Notenpaar) |
| Bild-ID `ICON_SICK` | LUXEL-Bild `SymSick` (Fieberthermometer) |
| Bild-ID `MENU_PLAY`, `MENU_FEED`, `MENU_CLEAN`, `MENU_BATH`, `MENU_MEDICINE`, `MENU_DAYCARE`, `MENU_BACK` | LUXEL-Bilder `MenuPlay`, `MenuFeed`, `MenuClean`, `MenuBathe`, `MenuMedicine`, `MenuCare`, `MenuBack`; der deutsche Name darunter steht in `visu` |
| Bild-ID `MENU_FOOD_FISH`, `MENU_FOOD_FISH_OWL`, `MENU_FOOD_BONE`, `MENU_FOOD_CAKE` | LUXEL-Bilder `FoodFish`, `FoodOwlFish`, `FoodBone`, `FoodCake` |
| Bild-ID `MENU_CONFIRM_NO`, `MENU_CONFIRM_YES` | LUXEL-Bilder `AnswerNo`, `AnswerYes` |
| Bild-ID `MENU_LOCK_DOT` | LUXEL-Bild `CodeDot` (gefüllt), leer `CodeDotEmpty` |
| Bild-ID `DIFF_EASY`, `DIFF_NORMAL`, `DIFF_HARD`, `DIFF_ULTRA` | LUXEL-Bilder `DiffEasy`, `DiffNormal`, `DiffHard`, `DiffUltra` (Medaillon 144 px mit 1 bis 4 Punkten; Name „Leicht“, „Normal“, „Schwer“, „Ultra“) |
| `setDifficulty` | LUXEL-Bilder `DiffEasySmall`, `DiffNormalSmall`, `DiffHardSmall`, `DiffUltraSmall` (24 px) bei (248, 206) |
| Reset-Screen | LUXEL-Bilder `KeyHold` (zu haltende Taste) und `KeyIdle` (48 px), Buchstabe als Text, `Scene::bar` |
| `Food::Meal`, `Cake` | `luxel::Food::Fish`, `Bone`, `OwlFish` (nach Art), `Cake`; `Creature::setFood` |
| Aktionsmenü | auf Dunkelblau eine blaue Platte 144 × 144 px mit dem LUXEL-Icon (144 px) und den Eckklammern `MenuSelect` darüber, die Pfeile mittig am Icon |
| Status-Ansicht | je Zeile das Icon (48 px) und `Scene::bar` (Balken mit zwei Marken und Prozent) auf Dunkelblau, Farbe nach Zone: Rot, Orange, Grün; das Thermometer nur bei `sick`, links davon bei `healing` ein grünes Plus aus Rechtecken |
| `setHealing` | Platzhalter: grüne Plus-Zeichen mit dunklem Rand aus `Scene::rect`, 16 und 20 px, die im Tierkasten aufsteigen |
| Bild-ID `<ART>_ANGEL` | LUXEL-Stufe `Senior`, Zustand `Angel` |
| Bild-ID Zustand `DIRTY` | LUXEL-Zustand `Dirty` |
| Bild-ID `<ART>_GHOST` | LUXEL-Stufe `Senior`, Zustand `Ghost` |
| Ei-Auswahl | stehendes Ei der Art (LUXEL-Stufe `Egg`, Zustand `Normal`, `Scene::petInBox`), Text auf Dunkelblau |
| `showText` | `Scene::text` auf einem schwarzen Rechteck |
| `Facing` | `Creature::setFacing` (`Facing::Right`, `Left`) |
| Zimmer | `ImageId::RoomBackground` (Wohnzimmer), `RoomKitchen`, `RoomBathroom`, `RoomSickroom`, `RoomPlayroom`, `RoomUtility` (je nach `setRoom`) |
| Lampe | `ImageId::LampOn`, `LampOff` (nur Wohnzimmer; die anderen Zimmer haben ihre Lampe im Bild) |
| Fenster | `ImageId::WindowSun` (Tag), `WindowMoon` (Nacht), beide animiert; `Star` |
| Häufchen | `ImageId::Poop` |
| Tür im Wohnzimmer | `ImageId::Door`, `DoorOpen` (während des Wegs hindurch), `DoorNote` (Tier weg) |
| Box | `Scene::rect` und `text` |
| Tier | `Scene::petInBox` mit Schatten in der Standardfarbe |
| `showSymbol` | LUXEL-Bilder `SymHunger`, `SymBored`, `SymDirty`, `SymFull`, `SymTired`, `SymWeak`, `SymAlreadyClean`, `SymNoPoop`, `SymStillDay`, `SymClock`, `SymIllnessDeath`, `SymSick`, `SymZzz`, `SymCross` bei (236, 44) |
| `showStage` | `luxel::ActorSet` mit den Namen der Bühne (Ding, Aktion, Kulisse; fehlt eine Grafik, der Kasten mit dem Namen), dazu `luxel::buildHud` (Herzen, Zeitbalken) |
| `showSplash`, `showStars` | `luxel::buildSplash`, `luxel::buildResult` |
| `setStageBoxes` | `luxel::ActorSet::setShowBoxes` |

Die Zuordnung der Bild-IDs, die keine Tierbilder sind, steht als Tabelle in
`visu.cpp` (Code-Name → LUXEL-Bild, dazu der deutsche Name eines Menü-Eintrags); die
Liste der Code-Namen in `src/visu/image_id.h` ist führend, LUXEL behält seine eigenen
Namen.

## Ausgabe über `luxel::SceneOutput`

`luxel::SceneOutput` (`libs/LUXEL/LUXEL/Scene.h`) nimmt die fertigen Streifen
entgegen; am Gerät implementiert sie `display::Display`
([[arch_display]]). Je Streifen ruft die Szene in dieser Reihenfolge:

1. `acquire()`: ein freier Ausgabepuffer mit Platz für mindestens
   `luxel::kStripPixels` Pixel (280 × `luxel::kStripRows` = 280 × 20 = 5600). Der Aufruf
   darf blockieren, bis ein Puffer frei ist. `nullptr` bricht das Zeichnen ab;
   das nächste `draw` sendet dann das ganze Bild.
2. Die Szene füllt den Puffer.
3. `window(x, y, w, h)`: Zielfenster der folgenden Pixel (zeilenweise, `w * h`
   Stück, `h` höchstens `kStripRows`).
4. `send(buffer, pixels)`: sendet `pixels` Pixel an das Fenster. Danach fasst die
   Szene den Puffer nicht mehr an.

Die Pixel sind **RGB565 mit vertauschten Bytes** (das höhere Byte liegt zuerst
im Speicher; auf einer Little-Endian-CPU hält das `uint16_t` den vertauschten
Wert); die HAL schickt sie ohne zweiten Tausch an das Panel. Die Puffer gehören
der Ausgabe; am Gerät sind sie DMA-fähig, und ein Puffer ist wieder frei, sobald
die Ausgabe ihn gesendet hat. Auf jedes `acquire()` folgt genau ein `send()`,
bevor das nächste `acquire()` kommt; `window()` steht dazwischen. Die
Schnittstelle wird nicht über einen Basiszeiger gelöscht (der Destruktor ist
geschützt). Die Display-HAL prüft den Vertrag in `send` und verwirft einen
Verstoß mit einer Fehlerzeile ([[arch_display#DMA-Puffer]]).

`display::Display::acquire()` liefert `nullptr`, solange die Initialisierung nicht
gelungen ist; `visu::tick` meldet dann `false`.

Streifenhöhe und Bildbreite sind an zwei Stellen als `static_assert` gebunden
(`visu.cpp`, `display.cpp`): `luxel::kStripPixels` ist gleich
`panel::kWidth * luxel::kStripRows`, und `panel::kHeight` ist ein Vielfaches von
`luxel::kStripRows`.

## Panel-Geometrie

`src/hal/panel.h` (Namespace `panel`, Ziel `//src/hal:panel`) ist die eine
Stelle für die Größe des Bildes, wie das Spiel es sieht. Es ist plattformneutral
(`constexpr`, keine Arduino- oder IDF-Header) und im PC-Programm nutzbar.

| Konstante | Wert | Bedeutung |
|---|---|---|
| `kWidth` | 280 | Breite des Bildes im Querformat |
| `kHeight` | 240 | Höhe des Bildes |
| `kCornerRadius` | 26 | Radius der runden Display-Ecken in Pixeln |

- Pixel, Ursprung links oben, x nach rechts, y nach unten. Die Display-HAL dreht
  das Bild auf das native Hochformat des Panels ([[arch_display#Drehung]]);
  `APP_DISPLAY_WIDTH` und `APP_DISPLAY_HEIGHT` in `h/app_config.h` müssen mit
  `panel::kWidth` und `kHeight` übereinstimmen (`static_assert`).
- `panel::isVisible(x, y)` ist wahr für ein Pixel innerhalb des Bildes und
  innerhalb der Eckkreise mit Radius `kCornerRadius`, falsch außerhalb des Bildes
  und in den abgeschnittenen Ecken. Die Kreismittelpunkte liegen bei
  (r, r), (W − r, r), (r, H − r) und (W − r, H − r). Beurteilt wird der
  Pixelmittelpunkt gegen den Eckkreis, in ganzzahliger Form `u² + v² ≤ 4r²` mit
  `u = 2·dx + 1`, `v = 2·dy + 1` (`dx`, `dy`: Abstand in ganzen Pixeln vom
  Kreismittelpunkt).
- LUXEL zeichnet auch in die Ecken; was sichtbar sein soll, gehört in den
  sicheren Bereich. `visu.cpp` prüft die Lage jedes Zimmerelements zur
  Übersetzungszeit mit `isVisible` auf die vier Eckpunkte seines Rechtecks.
- Die Geometrie ist Teil der Fachtests (`//tools/fw:test`, `test_panel.cpp`).
