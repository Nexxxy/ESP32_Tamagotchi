---
type: spec
topic: spiel
status: aktuell
---

# Spec: State Machine des Spiels (Screen, Pet, Bild-ID)

Was verbindlich gilt für die Spielsteuerung am Gerät: die zwei Ebenen der State
Machine, die Zustände des Tieres und ihre Herkunft aus dem Spielkern, der
Übersetzer in die flache Bild-ID, das Ring-Menü, die Screen-Maschine und der
Halte-Erkenner. Präsens, datumsfrei. Die Firmware fährt heute den „PoC 4“: Ei
wählen, das Ei schlüpft im Zimmer, das Tier lebt nach den echten Regeln des
Spielkerns (`src/core/game`: Werte sinken, Schlaf, Häufchen, Krankheit, Geist oder
Engel) und wird mit den drei Tasten gepflegt: Das Aktionsmenü wirkt auf den Kern, R
schaltet im Zimmer das Licht, ein Ergebnis-Bild zeigt, was geschah. Dazu Status-Ansicht,
Display aus mit Light Sleep und Reset. Der
Kern läuft hinter der seriellen Konsole; einen Spielstand gibt es nicht. Die Verdrahtung steht in
[[arch_spielablauf#Spielablauf]], der Vertrag zur Anzeige in [[spec_visu]]; das
Spielkonzept, das die State Machine einmal ganz abbilden soll, in [[konzept_spiel]]
und [[konzept_spiel_bedienung]]. Das Diagramm des Ablaufs liegt im Format
[[spec_tasten_diagramm]] als
[`poc4_state_machine.md`](../../tools/html-helper/poc4_state_machine.md) vor
(Bedienung des Editors: [[howto_tasten_diagramm]]); die Screen-Tabelle in
`src/core/ui/machine.cpp` ist darauf abgestimmt.

## Zwei Ebenen

Die State Machine hat zwei getrennte Ebenen. Eine flache Maschine mit allen
Kombinationen aus Screen und Pet-Zustand gibt es nicht.

| Ebene | Frage | Übergänge durch | Code |
|---|---|---|---|
| **Screen** | Welcher Bildschirm ist zu sehen? (Ei-Auswahl, Zimmer, Status, Aktionsmenü, Ergebnis-Bild, Display aus) | Tasten, Halten, Ruhezeit, Wecken | `src/core/ui` |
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

`pet::State` hat 16 Zustände; der Name im Log und im Diagramm ist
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

Dazu kommen getrennt die **Art** (`pet::Species`: `Cat`, `Dog`, `Owl`) und die
**Altersstufe** (`pet::Stage`: `Egg`, `Baby`, `Child`, `Teen`, `Adult`, `Grand`).
Das Ei und das Schlüpfen sind die Stufe `Egg` mit den Zuständen `PET_EGG` und
`PET_EGG_HATCH`; die zwei Enden gehören zu keiner lebenden Stufe, das Tier behält
aber seine Stufe im Modell.

**Vorrang**, wenn mehreres zutrifft, ist im Konzept festgelegt
([[konzept_spiel_grafik#Welcher Zustand zu sehen ist]]) und in `pet::lookOf`
gebaut ([[#Vom Spielkern zum Bild]]). Die Zustände `PET_EATING`, `PET_BATH`,
`PET_MEDICINE` und `PET_REFUSE` (Aktions-Ergebnisse) setzt die Firmware als
Ergebnis-Bild nach einer Aktion mit den Tasten ([[arch_spielablauf#Aktionen mit den Tasten]]).
Spielen und Sauber machen haben keinen eigenen Zustand: Ihr Ergebnis ändert nur das Zimmer des
Tieres, das Bild folgt dem normalen Vorrang.
Die Betreuung ist kein Pet-Zustand (das Tier ist dann nicht im Zimmer).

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

Dazu die Konstanten `kHatchMs` und `kEvolutionMs` (je 2100 ms): die Länge der
LUXEL-Animationen „Hatching“ und „Evolving“ (je drei Phasen zu 700 ms), die die
Firmware nach einem Stufenwechsel in Echtzeit zeigt, und die Dauer der Ergebnisse
einer Aktion: `kResultMs` (5000 ms, für Füttern, Baden, Medizin, Spielen und Sauber
machen) und `kRefuseMs` (2000 ms, die Ablehnung). Beide laufen erst ab der Ankunft des
Tieres im Zimmer der Aktion ([[#Zimmer des Tieres]]).

## Vom Spielkern zum Bild

Die Abbildung `pet::lookOf(const tama::game::Pet& core, Overlay overlay)`
(`src/core/pet/from_game.h`, plattformneutral, ohne Zustand) macht aus dem Zustand
des Spielkerns die Stufe und den Pet-Zustand des Bildes. Die Firmware ruft sie nach
jeder Spielminute und nach jeder Aktion (Konsole oder Tasten) und setzt das Ergebnis mit
`Pet::set`. Der **Overlay** (`None`, `Hatching`, `Evolution`, `Eating`, `Bath`,
`Medicine`, `Play`, `Clean`, `Refuse`) ist ein kurzes Bild, das die Firmware in Echtzeit hält: nach einem
Stufenwechsel die Animation (`kHatchMs` bzw. `kEvolutionMs`, der Kern ist dann schon in
der nächsten Stufe), nach einer Aktion mit den Tasten das Ergebnis (Fressen, Baden,
Medizin, Spielen, Sauber machen, Ablehnung; Dauern oben). `Play` und `Clean` haben kein
eigenes Bild, sie bestimmen nur das Zimmer.

**Vorrang** (höchster zuerst):

| Nr. | Bedingung | Stufe, Zustand |
|---|---|---|
| 1 | der Kern hat noch keine Spielminute gerechnet (`minute() < 0`) | `Egg`, `PET_EGG` |
| 2 | tot | Stufe des Kerns, `PET_DEAD_GHOST`; Lebensende als Engel (`!alive`) `PET_DEAD_ANGEL` |
| 3 | Overlay `Hatching` | `Egg`, `PET_EGG_HATCH` |
| 4 | Kern-Stufe 0 (Ei) | `Egg`, `PET_EGG` |
| 5 | Overlay `Evolution` | aktuelle Stufe, `PET_EVOLUTION` |
| 5b | Overlay `Eating`, `Bath`, `Medicine` oder `Refuse` (Ergebnis einer Aktion; das Ei zeigt weiter das Ei, Nr. 4) | aktuelle Stufe, `PET_EATING`, `PET_BATH`, `PET_MEDICINE`, `PET_REFUSE` |
| 5c | Overlay `Play` oder `Clean` | kein eigener Zustand: weiter mit Nr. 6 bis 9 |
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
`Room` zeigt es. Wo „das Zimmer“ den Ort meint (Lampe, Häufchen, Fenster), ist `Home` gemeint.
`pet::roomOf(Overlay)` legt es fest:

| Overlay | `current_room` |
|---|---|
| `Play` | `Playroom` |
| `Eating` | `Kitchen` |
| `Clean` | `Utility` |
| `Bath` | `Bathroom` |
| `Medicine` | `Sickroom` |
| alle anderen (kein Overlay, `Hatching`, `Evolution`, `Refuse`) | `Home` |

Ein Ergebnis beginnt im Zustand „wartet auf Ankunft“: Das Tier geht aus dem Bild, das Zimmer
wechselt, das Tier kommt herein ([[spec_visu#Zimmer]]). Erst ab der Ankunft läuft die Zeit
des Ergebnisses (`kResultMs` bzw. `kRefuseMs`); wie lange der Weg dauert, ist gleichgültig.
Ohne laufende Frames (kein Display, Display aus) gilt das Tier sofort als angekommen. Die
Ablehnung bleibt in `Home`, wartet aber die Ankunft ab, falls das Tier gerade heimläuft.
Schlüpfen und Entwicklung zeigen keinen Weg: Ihre Zeit läuft sofort, das Tier ist in `Home`.
Das Ei, der Engel und der Geist laufen nie; das Zimmer wechselt dann sofort.

Endet das Ergebnis, wird `current_room` wieder `Home`, und das Tier läuft heim. Der Screen
ist dann schon `Room`: Die Tasten sind während des Ergebnisses gesperrt, auch auf dem Hinweg,
auf dem Heimweg wirken sie. Eine neue Aktion auf dem Heimweg wirkt sofort im Spielkern; den Weg
in ihr Zimmer beginnt das Tier erst nach der Ankunft in `Home` (`visu` übernimmt das neue Ziel
dann), und ihre Zeit läuft ab der Ankunft dort. Eine Ablehnung auf dem Heimweg wartet ebenso, bis
das Tier in `Home` ist. Menü und Status-Ansicht schieben den Weg unsichtbar weiter.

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

**Tierbilder je Art** (`CAT`, `DOG`, `OWL`), 64 IDs je Art, 192 insgesamt, in dieser
Reihenfolge:

1. `<ART>_EGG`: das Ei (ohne Stufe),
2. `<ART>_EGG_HATCH`: das schlüpfende Ei (Animation, ohne Stufe),
3. je Stufe `BABY`, `CHILD`, `TEEN`, `ADULT`, `GRAND` (Stufe vorn, Zustand
   danach) die zwölf lebenden Zustände `NORMAL`, `TIRED`, `HUNGRY`, `SICK`,
   `BORED`, `DIRTY`, `SLEEPING`, `EATING`, `BATH`, `MEDICINE`, `REFUSE`,
   `EVOLUTION`: `<ART>_<STAGE>_<STATE>`, z. B. `CAT_BABY_NORMAL`,
4. `<ART>_GHOST`, `<ART>_ANGEL`: die zwei Enden (ohne Stufe).

**Weitere Bilder** (nach den drei Art-Blöcken, an keiner Art hängend): die Icons
der Status-Ansicht `ICON_STAT_HP`, `ICON_STAT_SATIETY`, `ICON_STAT_FITNESS`,
`ICON_STAT_FUN`, das Thermometer `ICON_SICK` und die Einträge des Aktionsmenüs
`MENU_PLAY`, `MENU_FEED`, `MENU_CLEAN`, `MENU_BATH`, `MENU_MEDICINE`, `MENU_BACK`.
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
Die Ei-Auswahl nutzt es mit drei Einträgen, das Aktionsmenü mit sechs
(`ui::MenuItem`: `Play`, `Feed`, `Clean`, `Bath`, `Medicine`, `Back`; die Werte
sind die Cursor-Positionen).

## Screen-Maschine

`ui::Machine(pet::Pet&)` hält den Screen und verändert das Tier. Sie startet auf
der Ei-Auswahl (Kätzchen) und entfernt das Tier. Ein Aufruf `handle(Event)`
liefert ein `Result`. Das Verhalten ist eine **Tabelle** `kRows[]` (Screen ×
Ereignis × Bedingung → Aktion, Ziel-Screen) in `machine.cpp`; die erste passende
Zeile gilt, ein Ereignis ohne Zeile tut nichts.

**Screens** (`ui::Screen`) und ihre Namen im Diagramm und Log (`screenName()`):

| Screen | Name | Was zu sehen ist |
|---|---|---|
| `EggSelect` | `EGG_CAT`, `EGG_DOG`, `EGG_OWL` (je nach Cursor) | Ei-Auswahl als Ring ([[spec_visu#Tier]], `showEgg`) |
| `Room` | `ROOM` | das Zimmer `current_room` mit dem Tier (meist `Home`, auch auf dem Weg dorthin) |
| `Status` | `STATUS` | Status-Ansicht ([[spec_visu#Overlays und Screens]], `showStatus`) |
| `ActionMenu` | `MENU_PLAY`, `MENU_FEED`, `MENU_CLEAN`, `MENU_BATH`, `MENU_MEDICINE`, `MENU_BACK` (je nach Cursor) | Aktionsmenü als Ring (`showActionMenu`) |
| `Result` | `RESULT` | das Ergebnis einer Aktion: das Zimmer der Aktion mit dem Tier im Ergebnis-Zustand (Fressen, Baden, Medizin, Ablehnung; bei Spielen und Sauber machen der normale Zustand) und dem Symbol des Grundes; auch während des Hinwegs |
| `DisplayOff` | `DISPLAY_OFF` | nichts: Display aus, Gerät im Light Sleep |

**Ereignisse** (`ui::Event`): `L`, `M`, `R` (Druck), `HoldLR` (L und R zusammen
5 s gehalten, [[#Halte-Erkenner]]), `IdleTimeout` (die Ruhezeit ohne Tastendruck ist
abgelaufen), `Wake` (Wecken ohne Druck, z. B. durch die serielle Eingabe),
`LifeStarted` (ein Befehl der Konsole, `start` oder `reset`, hat ein Leben begonnen; die App
speist es ein, wenn sich `Console::lifeCount()` ändert) und die zwei Enden des
Ergebnis-Bildes: `ResultShown` (eine Aktion hat ein Ergebnis-Bild gestartet, Zimmer → Result) und
`ResultDone` (das Bild ist vorbei, Result → Zimmer; die App speist es ein, wenn `gameplay`
das Ende meldet).

Ein **Druck** (`L`, `M`, `R`) zählt beim Loslassen der Taste, nicht beim Drücken
([[#Halte-Erkenner]]); virtuelle Tasten sind ein sofortiger Druck.

**Bedingungen** der Zeilen, gegen das Tier zum Zeitpunkt des Ereignisses:
*lebt* (es gibt ein Tier, nicht am Ende), *am Ende* (Geist oder Engel), *hat Tier*
(lebend oder am Ende), *kein Tier*.

**Verhalten:**

| Screen | Ereignis | Bedingung | Wirkung |
|---|---|---|---|
| Ei-Auswahl | `L` / `R` | – | Cursor zurück / weiter (mit Umlauf) |
| Ei-Auswahl | `M` | – | Tier als Ei der gewählten Art starten, weiter zum Zimmer |
| Zimmer | `L` | lebt | Status-Ansicht |
| Zimmer | `M` | lebt | Aktionsmenü, Cursor auf Spielen |
| Zimmer | `R` | lebt | bleibt im Zimmer; `Result::lightToggle` meldet „Licht schalten“ (die App führt es aus, auch im Ei) |
| Zimmer | `HoldLR` | am Ende | Reset: Tier entfernen, Ei-Auswahl auf dem Kätzchen |
| Zimmer | `R`, `L`, `M` am Ende; `HoldLR` bei lebendem Tier | – | nichts |
| Zimmer | `ResultShown` | – | Ergebnis-Bild (Screen `Result`) |
| Ergebnis-Bild | `ResultDone` | – | zurück ins Zimmer |
| Ergebnis-Bild | `L`, `M`, `R`, `HoldLR` | – | nichts (das Ergebnis läuft vollständig, auch auf dem Hinweg) |
| Status-Ansicht | `L`, `M`, `R` | – | zurück ins Zimmer |
| Aktionsmenü | `L` / `R` | – | Cursor zurück / weiter (mit Umlauf) |
| Aktionsmenü | `M` | – | zurück ins Zimmer; ein anderer Eintrag als `Back` wird im `Result` gemeldet (die App führt die Aktion aus, [[arch_spielablauf#Aktionen mit den Tasten]]) |
| Ei-Auswahl, Zimmer, Status-Ansicht, Aktionsmenü, Ergebnis-Bild | `IdleTimeout` | – | Display aus (`DisplayOff`); der Screen wird nicht gemerkt |
| Display aus | `L`, `M`, `R`, `Wake` | hat Tier | Zimmer; der Druck tut sonst nichts |
| Display aus | `L`, `M`, `R`, `Wake` | kein Tier | Ei-Auswahl, der Ei-Cursor bleibt auf dem zuletzt gewählten Ei |
| Ei-Auswahl | `LifeStarted` | – | Tier als Ei der gewählten Art starten, Zimmer |
| Zimmer, Status-Ansicht, Aktionsmenü, Ergebnis-Bild | `LifeStarted` | – | Tier neu starten (gleiche Art), Zimmer |
| Display aus | `LifeStarted` | – | Tier starten (gleiche Art, ohne Tier das gewählte Ei), der Screen bleibt `DisplayOff` |

Das Aktionsmenü und die Status-Ansicht sind in jeder Zimmer-Variante erreichbar
(Ei, Schlüpfen, alle lebenden Zustände), nicht am Ende. Das Wecken führt immer ins
Zimmer bzw. in die Ei-Auswahl; ein offenes Menü ist danach geschlossen.

**`Result`** (die Struktur, nicht der Screen) meldet, was sich beim `handle` geändert hat:
`screenChanged` (anderer
Screen), `selectionChanged` (ein Ring-Cursor bewegt, oder beim Reset
zurückgesetzt), `petChanged` (Tier gestartet oder entfernt), `woke` (das Display ist
wieder an: `DisplayOff` verlassen), `menuItemChosen` mit `chosenItem` (M auf einem
Eintrag außer `Back`), `lightToggle` (R im Zimmer); `any()` ist wahr, wenn eines gilt. Die
App zeigt und loggt nur bei `any()`.

**Reihenfolge in der App** bei jedem Druck: Nachrechnen (falls das Display aus war), Blick
([[arch_spielablauf#Aktionen mit den Tasten]]), dann die Maschine. Ein Druck, den die Maschine
ignoriert (z. B. in `Result`), zählt trotzdem als Blick und setzt die Ruhezeit zurück; er
hat nur keine Wirkung auf den Screen.

Die App loggt (Details [[arch_firmware#Log-Zeilen]]): `ui: R -> ROOM` (R im Zimmer),
`ui: result -> RESULT` (Ergebnis-Bild beginnt), `ui: result end -> ROOM` (es ist vorbei) und
auf Debug-Ebene `ui: L ignored in RESULT` für einen Druck ohne Wirkung.

## Nachberechnung nach dem Schlaf

Im Light Sleep rechnet der Kern nicht von selbst weiter (der Timer „gameminute“ weckt
das Gerät nicht, [[arch_spielablauf#Ruhezustand und Light Sleep]]). Beim Wecken fragt die
Firmware die Spieluhr, wie viele ganze Spielminuten seit der letzten Rechnung fällig
sind (`esp_time` läuft im Light Sleep weiter), und lässt den Kern sie in einem Zug
rechnen, **bevor** sie das Ereignis `Wake` bzw. den Druck an die Screen-Maschine gibt.
Es ist derselbe Minutenschritt wie im Wachbetrieb und bei `time warp` (s. „Eine Zeit,
ein Weg“ oben); das Tier trifft danach den Zustand, den es nach der Uhr haben muss,
auch wenn die Zeit mehrere Stufen oder das Ende überspannt. Eine Stufen-Animation
(Schlüpfen, Entwicklung), die dabei auftritt, wird danach 2,1 s gezeigt.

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

Die Firmware nutzt ihn für L+R mit 5000 ms (`HoldLR`). **Einzeldruck beim Loslassen:**
Der Tasten-Treiber meldet einen einzelnen Druck erst, wenn die Taste losgelassen wird,
gleich wie lang sie gehalten war (`input::SinglePress`, `src/core/input/single_press.h`,
[[arch_firmware#Tasten]]). Ein Griff, bei dem zu irgendeinem Zeitpunkt eine zweite
Taste unten war (L+R für den Reset oder das versteckte Menü), ergibt keinen Einzeldruck:
Beim Greifen von L und R entstehen kein `L` und kein `R`. Der Reset gilt nur am Ende des
Tieres; dort tun L, M und R im Zimmer nichts. Solange das Tier lebt, hat `HoldLR` im
Zimmer keine Wirkung, im Ergebnis-Bild ebenfalls nicht.

## Virtuelle Tasten

Die serielle Konsole drückt und hält Tasten über denselben Weg wie die echten
(`buttons::injectPress`/`injectHold`, [[arch_firmware#Tasten]]); die Screen-Maschine
und der Halte-Erkenner sehen keinen Unterschied; ein virtueller Druck zählt sofort (es gibt
kein Loslassen). Die Befehle haben die Schreibweise der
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
- **Halten:** dauert genau `ceil(ms / Abfrageperiode)` Abfragen und erzeugt **keine** Drücke
  (anders als das Greifen echter Tasten, [[#Halte-Erkenner]]). Ein neues Halten ersetzt ein
  laufendes.
- **Fehler:** ungültige Eingabe antwortet `> err button: Aufruf >L | >M | >R | >L+R 5s`.
- **Konsolenbefehle `B_L`, `B_M`, `B_R`, `B_LR [ms]` und `btn <L|M|R|LR> [ms]`:** gleicher
  Weg; bis 500 ms ein Druck, länger ein Halten ([[arch_firmware#Konsole]]).
