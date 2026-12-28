---
type: spec
topic: spiel
status: aktuell
hub: true
---

# Spec: State Machine des Spiels (Screen, Pet, Bild-ID)

Was verbindlich gilt für die Spielsteuerung am Gerät: die zwei Ebenen der State
Machine, die Zustände des Tieres und ihre Herkunft aus dem Spielkern, der
Übersetzer in die flache Bild-ID, das Ring-Menü, die Screen-Maschine und der
Halte-Erkenner. Präsens, datumsfrei. Die Firmware spielt das Spiel am Gerät: Ei
wählen, das Ei schlüpft im Zimmer, das Tier lebt nach den echten Regeln des
Spielkerns (`src/core/game`: Werte sinken, Schlaf, Häufchen, Krankheit, Geist oder
Engel) und wird mit den drei Tasten gepflegt: Das Aktionsmenü wirkt auf den Kern
(Füttern über das Futter-Menü, Betreuung mit Rückfrage und Sperrcode), R
schaltet im Zimmer das Licht, ein Ergebnis-Bild zeigt, was geschah. Dazu Status-Ansicht,
Display aus mit Light Sleep, der versteckte Grad-Ring und der Reset. Der
Kern läuft hinter der seriellen Konsole; das laufende Leben wird im Spielstand gehalten
und nach einem Neustart fortgesetzt ([[arch_spielablauf_speicher]]). Die Verdrahtung steht in
[[arch_spielablauf#Spielablauf]], der Vertrag zur Anzeige in [[spec_visu]]; das
Spielkonzept, das die State Machine einmal ganz abbilden soll, in [[konzept_spiel]]
und [[konzept_spiel_bedienung]]. Das Diagramm des Ablaufs liegt im Format
[[spec_tasten_diagramm]] als
[`poc7_state_machine.md`](../../tools/html-helper/poc7_state_machine.md) vor
(Bedienung des Editors: [[howto_tasten_diagramm]]); die Screen-Tabelle in
`src/core/ui/machine.cpp` ist darauf abgestimmt.

## Zwei Ebenen

Die State Machine hat zwei getrennte Ebenen. Eine flache Maschine mit allen
Kombinationen aus Screen und Pet-Zustand gibt es nicht.

| Ebene | Frage | Übergänge durch | Code |
|---|---|---|---|
| **Screen** | Welcher Bildschirm ist zu sehen? (Ei-Auswahl, Grad-Ring, Zimmer, Reset-Frage, Status, Aktionsmenü, Futter-Menü, Rückfrage, Betreuungs-Szene, Ergebnis-Bild, Display aus) | Tasten, Halten, Ruhezeit, Wecken | `src/core/ui` |
| **Pet** | Was ist das Tier gerade, was tut es? | der Spielkern (Spielminuten, Konsolenbefehle), Abbildung in [[#Vom Spielkern zum Bild]] | `src/core/pet`, `src/core/game` |

Im Diagramm tragen Pet-Knoten die Zeile `- ebene: pet`
([[spec_tasten_diagramm#Knoten]]). Beide Ebenen sind plattformneutral (kein
Arduino, kein IDF, kein Heap, keine Ausnahmen) und haben Fachtests in
`//tools/fw:test` ([[arch_firmware#Fachtests]]). Die Ebenen kennen einander nicht
zur Laufzeit: Das `pet::Pet` ist nur das Bild des Tieres (Art, Stufe, Zustand), den
Zustand setzt die Firmware aus dem Spielkern; die Screen-Maschine startet und
entfernt es nur. `src/app.*` und `src/gameplay.*` verdrahten: Tasten und Timer
werden zu Ereignissen der Screen-Maschine, die Spielminuten rechnet der Kern, das
Ergebnis geht an `visu` und ins Log.

## Pet-Zustände

`pet::State` hat 17 Zustände; der Name im Log und im Diagramm ist
`pet::stateName` (`PET_…`):

| Zustand | Bedeutung |
|---|---|
| `PET_EGG` | Ei (vor dem Schlüpfen) |
| `PET_EGG_HATCH` | das Ei schlüpft (Animation, Stufe bleibt `Egg`) |
| `PET_NORMAL` | wach, nichts fehlt |
| `PET_SICK` | krank |
| `PET_BORED` | Langeweile |
| `PET_DIRTY` | schmutzig |
| `PET_SLEEPING` | schläft |
| `PET_EATING` | frisst (Aktion) |
| `PET_BATH` | wird gebadet (Aktion) |
| `PET_MEDICINE` | nimmt Medizin (Aktion) |
| `PET_EVOLUTION` | entwickelt sich in die nächste Altersstufe |
| `PET_DEAD_GHOST` | schlechtes Ende: Geist |
| `PET_DEAD_ANGEL` | gutes Ende: Engel |
| `PET_HUNGRY` | hungrig |
| `PET_TIRED` | müde |
| `PET_REFUSE` | lehnt ab (Kopfschütteln) |
| `PET_HAPPY` | spielt (Ergebnis der Aktion Spielen) |

Dazu kommen getrennt die **Art** (`pet::Species`: `Cat`, `Dog`, `Owl`) und die
**Altersstufe** (`pet::Stage`: `Egg`, `Baby`, `Child`, `Teen`, `Adult`, `Grand`).
Das Ei und das Schlüpfen sind die Stufe `Egg` mit den Zuständen `PET_EGG` und
`PET_EGG_HATCH`; die zwei Enden gehören zu keiner lebenden Stufe, das Tier behält
aber seine Stufe im Modell.

**Vorrang**, wenn mehreres zutrifft, ist im Konzept festgelegt
([[konzept_spiel_grafik#Welcher Zustand zu sehen ist]]) und in `pet::lookOf`
gebaut ([[#Vom Spielkern zum Bild]]). Die Zustände `PET_EATING` (Füttern und Kuchen), `PET_BATH`,
`PET_MEDICINE`, `PET_HAPPY` und `PET_REFUSE` (Aktions-Ergebnisse) setzt die Firmware als
Ergebnis-Bild nach einer Aktion mit den Tasten ([[arch_spielablauf#Aktionen mit den Tasten]]).
Sauber machen hat keinen eigenen Zustand: Sein Ergebnis ändert nur das Zimmer des
Tieres, das Bild folgt dem normalen Vorrang.
Die Betreuung ist kein Pet-Zustand (das Tier ist dann nicht im Zimmer; die Anzeige zeigt das leere Zimmer).

### Das Tier im Modell (`pet::Pet`)

`pet::Pet` hat weder Werte noch Regeln noch Zeit: Es hält nur, was der Bildschirm
zeigt.

| Aufruf | Wirkung |
|---|---|
| `hasPet()` | es gibt ein Tier (am Start nicht) |
| `start(Species)` | neues Tier als Ei (Stufe `Egg`, Zustand `PET_EGG`) |
| `reset()` | Tier entfernen |
| `set(Stage, State)` | Stufe und Zustand setzen (die Firmware nach jeder Spielminute, Tests); ohne Tier tut es nichts |
| `species()`, `stage()`, `state()` | aktuelle Werte |
| `ended()` | das Tier steht an einem Ende (Geist oder Engel) |

Dazu die Dauer der Ergebnisse einer Aktion: `kResultMs` (5000 ms, für Füttern, Kuchen, Baden,
Medizin, Spielen, Sauber machen und die Restzeit-Box der Betreuung) und `kRefuseMs` (2000 ms, die
Ablehnung). Beide laufen erst ab der Ankunft des Tieres im Zimmer der Aktion
([[#Zimmer des Tieres]]). Die LUXEL-Animationen „Hatching“ und „Evolving“, die die Firmware nach einem
Stufenwechsel zeigt, haben keine feste Dauer: Sie enden, wenn `visu` das Bild als fertig meldet
([[#Schlüpfen und Entwicklung]]). Auch das Overlay `PlayWalk` (Weg in den Playroom und Runde beim
Spielen) hat keine Dauer: Es endet mit der Runde bzw. ihrem Abbruch ([[spec_state_machine_screens#Spielen]]).

## Vom Spielkern zum Bild

Die Abbildung `pet::lookOf(const tama::game::Pet& core, Overlay overlay, int shownStage)`
(`src/core/pet/from_game.h`, plattformneutral, ohne Zustand) macht aus dem Zustand
des Spielkerns die Stufe und den Pet-Zustand des Bildes. `shownStage` (Vorgabe: die Stufe des
Kerns) ist die Stufe, die das Bild zeigt, solange ein Stufenwechsel vorgemerkt ist
([[#Schlüpfen und Entwicklung]]); 0 heißt Ei. Die Enden zeigen immer die Stufe des Kerns. Die Firmware ruft sie nach
jeder Spielminute und nach jeder Aktion (Konsole oder Tasten) und setzt das Ergebnis mit
`Pet::set`. Der **Overlay** (`None`, `Hatching`, `Evolution`, `Eating`, `Bath`,
`Medicine`, `Play`, `Clean`, `Refuse`, `DaycareInfo`, `PlayWalk`) ist ein kurzes Bild, das die Firmware in Echtzeit hält: nach einem
Stufenwechsel die Animation (bis „Bild fertig“, der Kern ist dann schon in
der nächsten Stufe), nach einer Aktion mit den Tasten das Ergebnis (Fressen, Baden,
Medizin, Spielen, Sauber machen, Ablehnung; Dauern oben) und in der Betreuung die Restzeit-Box. `Clean` und
`DaycareInfo` haben kein eigenes Bild, sie bestimmen nur das Zimmer (`DaycareInfo` zeigt `Home`).

**Vorrang** (höchster zuerst):

| Nr. | Bedingung | Stufe, Zustand |
|---|---|---|
| 1 | der Kern hat noch keine Spielminute gerechnet (`minute() < 0`) | `Egg`, `PET_EGG` |
| 2 | tot | Stufe des Kerns, `PET_DEAD_GHOST`; Lebensende als Engel (`!alive`) `PET_DEAD_ANGEL` |
| 3 | Overlay `Hatching` | `Egg`, `PET_EGG_HATCH` |
| 4 | Kern-Stufe 0 (Ei) | `Egg`, `PET_EGG` |
| 5 | Overlay `Evolution` | aktuelle Stufe, `PET_EVOLUTION` |
| 5b | Overlay `Eating`, `Bath`, `Medicine`, `Play` oder `Refuse` (Ergebnis einer Aktion; das Ei zeigt weiter das Ei, Nr. 4) | aktuelle Stufe, `PET_EATING`, `PET_BATH`, `PET_MEDICINE`, `PET_HAPPY`, `PET_REFUSE` |
| 5c | Overlay `Clean`, `DaycareInfo` oder `PlayWalk` | kein eigener Zustand: weiter mit Nr. 6 bis 9 |
| 6 | Nachtschlaf oder Nickerchen (`mode()`) | `PET_SLEEPING` |
| 7 | krank | `PET_SICK` |
| 8 | Mangel aus den aktuellen Werten (`deficitNow()`), in dieser Reihenfolge Hunger, Müdigkeit, Schmutz, Langeweile | `PET_HUNGRY`, `PET_TIRED`, `PET_DIRTY`, `PET_BORED` |
| 9 | sonst | `PET_NORMAL` |

Kern-Stufe 1 bis 5 ist `Baby`, `Child`, `Teen`, `Adult`, `Grand`. `deficitNow()` ist die
lesende Abfrage des Kerns mit denselben Schwellen wie der Minuten-Schritt, aber auf den
aktuellen Werten (nicht auf den Flags des letzten Schritts): Eine Aktion zwischen zwei
Spielminuten, z. B. Füttern, hebt den Mangel sofort auf. Er gilt für
Hunger, Schmutz und Langeweile ab der mittleren Zone, für Müdigkeit, sobald der Mangel
besteht; im Ei und vor der ersten Spielminute gibt es keinen. Häufchen sind kein Zustand: Sie liegen im Zimmer ([[spec_visu#Zimmer]]). Die Betreuung hat kein eigenes Bild; sie zählt als wach, ein
krankes oder vernachlässigtes Tier zeigt dort seine Krankheit bzw. seinen Mangel. Das
Schlüpfen und die Entwicklung verdecken einen Mangel bis zum Ende der Animation und
ersetzen ein laufendes Ergebnis-Bild; das Ergebnis-Bild steht über Schlaf, Krankheit und
Mangel (eine Aktion weckt das Tier, das Bild zeigt, was geschah).

**Eine Zeit, ein Weg:** Der Kern rechnet nur in ganzen Spielminuten. Der normale
Echtzeit-Takt, die Konsolenbefehle `time run`/`time warp` und die Nachberechnung nach
dem Light Sleep ([[#Nachberechnung nach dem Schlaf]]) rufen denselben Minutenschritt;
dieselben Befehle und Minuten ergeben dasselbe Tier, ob die Minuten einzeln oder auf
einmal gerechnet werden. Die Spielzeit (Echtzeit mal Faktor) steht in
[[arch_spielablauf#Spielzeit]].

### Zimmer des Tieres

Die Zimmer heißen wie `visu::Room` (nie übersetzt) und stehen im Kern als `pet::Room` in
derselben Reihenfolge: `Playroom`, `Kitchen`, `Home`, `Utility`, `Bathroom`, `Sickroom`
([[spec_visu#Zimmer]]). `current_room` ist das Zimmer, in dem das Tier gerade ist; der Screen
`Room` zeigt es. Wo „das Zimmer“ den Ort meint (Lampe, Fenster), ist `Home` gemeint; Häufchen liegen
in `Home` und `Sickroom`.

Der **Ruheort** ist das Zimmer zwischen den Ergebnissen: `Sickroom`, solange die Medizin wirkt, und,
wenn das Tier dort beim Ende der Wirkung schläft, bis zum Aufwachen; sonst `Home`. Ohne Spielminute, nach
dem Ende, im Ei und in der Betreuung ist es immer `Home`. Der Merker ist Teil des Spielstands
(`pet::restsInSickroom`).

`pet::roomOf(Overlay, Overlay refused, Ruheort)` legt `current_room` fest; bei `Refuse` ist `refused`
das Overlay der abgelehnten Aktion:

| Overlay (bei `Refuse`: die abgelehnte Aktion) | `current_room` |
|---|---|
| `PlayWalk`, `Play` (Spielen) | `Playroom` |
| `Eating` (Füttern, Kuchen) | `Kitchen` |
| `Clean` (Sauber machen) | `Utility` |
| `Bath` (Baden) | `Bathroom` |
| `Medicine` (Medizin) | `Sickroom` |
| alle anderen (kein Overlay, `Hatching`, `Evolution`, `DaycareInfo`, Ablehnung der Betreuung oder des Lichts) | Ruheort |

Solange das gezeigte Bild das Ei ist (auch bei vorgemerktem Schlupf), bleibt jedes Ergebnis in
`Home`, ausgeführt wie abgelehnt (`gameplay::currentRoom()`). Eine stumme Ablehnung (Sauber machen
ohne Häufchen bei schlafendem Tier) hat kein Ergebnis-Bild und startet keinen Weg.

Ein Ergebnis beginnt im Zustand „wartet auf Ankunft“: Das Tier geht aus dem Bild, das Zimmer
wechselt, das Tier kommt herein ([[spec_visu#Zimmer]]). Das gilt auch für die Ablehnung im Zimmer
der Aktion. Erst ab der Ankunft läuft die Zeit des Ergebnisses (`kResultMs` bzw. `kRefuseMs`) und
erscheint das Symbol einer Ablehnung (`gameplay::resultSymbol()`); wie lange der Weg dauert, ist
gleichgültig. Beim Spielen beginnt mit der Ankunft die Runde eines Minispiels; die Zeit des Ergebnisses läuft
erst danach. Ohne laufende Frames (kein Display, Display aus) gilt das Tier sofort als angekommen.
Schlüpfen und Entwicklung zeigen keinen Weg: Sie beginnen sofort, das Tier bleibt am Ruheort.
Das Ei, der Engel und der Geist laufen nie; das Zimmer wechselt dann sofort.

Endet das Ergebnis, wird `current_room` wieder der Ruheort, und das Tier läuft dorthin zurück. Der
Screen ist dann schon `Room`: Die Tasten sind während des Ergebnisses gesperrt, auch auf dem Hinweg,
auf dem Rückweg wirken sie. Eine neue Aktion auf dem Rückweg wirkt sofort im Spielkern; den Weg
in ihr Zimmer beginnt das Tier erst nach der Ankunft am Ruheort (`visu` übernimmt das neue Ziel
dann), und ihre Zeit läuft ab der Ankunft dort. Menü und Status-Ansicht schieben den Weg
unsichtbar weiter.

Beim Boot mit einem Leben und nach dem Wecken des Displays steht das Tier sofort in seinem Zimmer.
Der Ruheort kann sich auch ohne Aktion ändern (Ende der Medizin, Aufwachen); das Tier geht dann von
selbst dorthin. Ein Tier, das aus der Betreuung zurückkommt, geht erst durch die Tür und dann in den
Ruheort.

Der Weg durch die Tür (Abgabe und Heimkehr aus der Betreuung, `visu::setDoorNote`) ist ein eigener Weg:
Solange er läuft, haben `L`, `M`, `R` und `HoldLR` keine Wirkung auf die Screen-Maschine; die App hält die
Ereignisse zurück, bevor die Maschine sie sieht ([[#Screen-Maschine]], Reihenfolge in der App).

### Schlüpfen und Entwicklung

Ein Stufenwechsel des Kerns (Schlupf, Entwicklung) wird **vorgemerkt** und nicht sofort gezeigt: Die
Regeln des Kerns gelten ab dem Wechsel, das Bild bleibt auf der alten Stufe (beim Schlupf das Ei).
Die Animation startet, sobald das Display an ist, das Zimmer (Screen `Room`) zu sehen und hell
(Lampe an oder Tag nach der Uhr des Spiels); ohne Display sofort. Sie läuft **genau einmal**, auch
über einen Neustart hinweg (der Merker steht im Spielstand). Ein schlafendes Tier weckt sie nicht.
Ein zweiter Wechsel, während einer wartet, bleibt eine Animation von der noch gezeigten Stufe aus.
Auch ein Wechsel während der Betreuung wird vorgemerkt; die Animation wartet, bis das Tier durch
die Tür zurück im Zimmer ist. Solange der Reset-Screen das Zimmer verdeckt, startet sie nicht. Am Lebensende verfällt der Merker.

Die Overlays `Hatching` und `Evolution` haben keine feste Dauer. Sie enden mit **„Bild fertig“**: Sobald
`visu::petImageDone()` für das zuletzt gezeigte Bild des Tieres wahr ist, meldet die App es, und das Bild
folgt wieder dem Kern. Wo nichts das Bild zeigen kann (kein Display, Display aus, das Zimmer ist nicht zu sehen:
Menü, Status-Ansicht, Ei-Auswahl), endet das Overlay sofort. Ein Wächter von 10 s beendet es mit einer Warnung
im Log, falls `visu` das Bild nie als fertig meldet.

## Bild-ID und Übersetzer

Der **Übersetzer** `pet::imageId(const Pet&)` macht aus Art, Stufe und
Pet-Zustand eine **flache Bild-ID** (`visu::ImageId`, `src/visu/image_id.h`). Die
ID ist die Schnittstelle zwischen Spielkern und `visu`: Der Kern kennt keinen
LUXEL-Typ, `visu` zerlegt die ID in LUXEL-Aufrufe (`showPetImage`, [[spec_visu#Tier]],
Zuordnung in [[spec_visu#Abbildung auf LUXEL]]; fehlende Bilder zeigt `visu` als
Platzhalter). Das Ziel
`//src/visu:image_id` hat keine LUXEL-Abhängigkeit und ist für Firmware und
PC-Tests nutzbar.

`image_id.h` ist die **führende Namensliste** aller Bilder des Spiels: Tierbilder
und die Bilder, die an keiner Art hängen (Icons, Menü-Einträge). LUXEL behält seine
eigenen Namen; die Zuordnung Code-Name → LUXEL-Bild (und jeder Platzhalter) liegt
in `visu` ([[spec_visu#Abbildung auf LUXEL]]). Bestellungen beim Grafik-Entwickler
nennen diese Code-Namen ([[todo#Bestellungen]]).

**Tierbilder je Art** (`CAT`, `DOG`, `OWL`), 69 IDs je Art, 207 insgesamt, in dieser
Reihenfolge:

1. `<ART>_EGG`: das Ei (ohne Stufe),
2. `<ART>_EGG_HATCH`: das schlüpfende Ei (Animation, ohne Stufe),
3. je Stufe `BABY`, `CHILD`, `TEEN`, `ADULT`, `GRAND` (Stufe vorn, Zustand
   danach) die dreizehn lebenden Zustände `NORMAL`, `TIRED`, `HUNGRY`, `SICK`,
   `BORED`, `DIRTY`, `SLEEPING`, `EATING`, `BATH`, `MEDICINE`, `REFUSE`,
   `EVOLUTION`, `HAPPY`: `<ART>_<STAGE>_<STATE>`, z. B. `CAT_BABY_NORMAL`,
4. `<ART>_GHOST`, `<ART>_ANGEL`: die zwei Enden (ohne Stufe).

**Weitere Bilder** (nach den drei Art-Blöcken, an keiner Art hängend): die Icons
der Status-Ansicht `ICON_STAT_HP`, `ICON_STAT_SATIETY`, `ICON_STAT_FITNESS`,
`ICON_STAT_FUN`, das Thermometer `ICON_SICK`, die Einträge des Aktionsmenüs
`MENU_PLAY`, `MENU_FEED`, `MENU_CLEAN`, `MENU_BATH`, `MENU_MEDICINE`, `MENU_DAYCARE`, `MENU_BACK` und
die Bilder der weiteren Menüs: Futter-Menü `MENU_FOOD_FISH`, `MENU_FOOD_FISH_OWL`, `MENU_FOOD_BONE`,
`MENU_FOOD_CAKE` (die Mahlzeit je Art), Rückfrage `MENU_CONFIRM_NO`, `MENU_CONFIRM_YES`, der Punkt des
Sperrcodes `MENU_LOCK_DOT` und ganz am Ende die vier Grad-Symbole `DIFF_EASY`, `DIFF_NORMAL`, `DIFF_HARD`,
`DIFF_ULTRA`.
`isPetImage` unterscheidet sie von den Tierbildern; `showPetImage` nimmt nur
Tierbilder an.

Aufzählung und Namenstabelle entstehen aus einer X-Makro-Liste
(`VISU_IMAGE_LIST`), damit ID, Name und Aufbau nicht auseinanderlaufen; Änderungen
an der Reihenfolge prüfen `static_assert`s. Der Name (`visu::imageName`, z. B.
`CAT_BABY_NORMAL`, `MENU_PLAY`) steht im Log und als Debug-Text im Bild.

Zugriff (`visu`, Achsen `ImageSpecies`, `ImageStage`, `ImageState`, `ImageKind` mit
`Egg`, `EggHatch`, `Living`, `Ghost`, `Angel`, `Icon`, `Menu`):

| Aufruf | Zweck |
|---|---|
| `eggImage`, `eggHatchImage`, `livingImage`, `ghostImage`, `angelImage` | ID aus den Achsen bauen |
| `isPetImage` | die ID ist ein Tierbild (`Egg` bis `Angel`), kein Icon und kein Menü-Eintrag |
| `imageKind`, `imageSpecies`, `imageStage`, `imageState` | ID zerlegen; die Art nur für Tierbilder, Stufe und Zustand nur für `Living` bedeutsam |
| `imageName` | Name als Text (`"?"` für eine ungültige ID) |

Der Übersetzer bildet ab: Ei (Zustand `PET_EGG` oder Stufe `Egg`) → `<ART>_EGG`;
`PET_EGG_HATCH` → `<ART>_EGG_HATCH`; `PET_DEAD_GHOST` → `<ART>_GHOST`;
`PET_DEAD_ANGEL` → `<ART>_ANGEL`; sonst Stufe und Zustand →
`<ART>_<STAGE>_<STATE>`. Ohne Tier liefert er `CAT_EGG`. Die Bilder der
Menü-Einträge liefert `ui::menuImage(MenuItem)`.

## Ring-Menü

`ui::RingMenu` (`src/core/ui/ring_menu.h`, nur Header) ist die eine Komponente
für alle Menüs: Einträge im Ring, **R** geht weiter (`next`), **L** zurück
(`prev`), am Ende geht es auf der anderen Seite weiter; **M** wählt (das
entscheidet der Nutzer der Klasse). Das Menü hält nur die Position
(`cursor`, `count`, `setCursor`); was die Einträge bedeuten, bestimmt der Aufrufer.
Die Ei-Auswahl nutzt es mit drei Einträgen, der Grad-Ring mit fünf (`Easy`, `Normal`, `Hard`,
`Ultra`, `Back`; `ui::Difficulty` sind die ersten vier), das Aktionsmenü mit sieben
(`ui::MenuItem`: `Play`, `Feed`, `Clean`, `Bath`, `Medicine`, `Daycare`, `Back`; die Werte
sind die Cursor-Positionen; auf dem Grad Leicht sechs Einträge ohne `Daycare`), das Futter-Menü mit drei (`ui::FoodItem`: `Meal`, `Cake`, `Back`; welche
Mahlzeit zu sehen ist, entscheidet die Anzeige nach der Art) und die Rückfrage zur Betreuung mit zwei
(`ui::ConfirmItem`: `No`, `Yes`).

## Teil-Notes

- [[spec_state_machine_screens]] — Screen-Maschine, Grad-Ring, Reset, Nachberechnung und Eingabe
