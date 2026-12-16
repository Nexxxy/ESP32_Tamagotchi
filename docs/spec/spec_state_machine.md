---
type: spec
topic: spiel
status: aktuell
---

# Spec: State Machine des Spiels (Screen, Pet, Bild-ID)

Was verbindlich gilt für die Spielsteuerung am Gerät: die zwei Ebenen der State
Machine, die Zustände und die Zeitachse des Tieres, der Übersetzer in die flache
Bild-ID, das Ring-Menü, die Screen-Maschine und der Halte-Erkenner. Präsens,
datumsfrei. Die Firmware fährt heute die Vorführung „PoC 2“: Ei wählen, das Ei
schlüpft im Zimmer, das Tier durchläuft auf einer festen Zeitachse alle Stufen und
Zustände, dazu Aktionsmenü, Status-Ansicht, Display aus mit Light Sleep und Reset;
Werte, Spiellogik und Spielstand gibt es dort nicht. Die Verdrahtung steht in
[[arch_firmware#Spielablauf]], der Vertrag zur Anzeige in [[spec_visu]]; das
Spielkonzept, das die State Machine einmal ganz abbilden soll, in [[konzept_spiel]]
und [[konzept_spiel_bedienung]]. Das Diagramm des Ablaufs liegt im Format
[[spec_tasten_diagramm]] als
[`poc2_state_machine.md`](../../tools/html-helper/poc2_state_machine.md) vor
(Bedienung des Editors: [[howto_tasten_diagramm]]); die Screen-Tabelle in
`src/core/ui/machine.cpp` ist darauf abgestimmt.

## Zwei Ebenen

Die State Machine hat zwei getrennte Ebenen. Eine flache Maschine mit allen
Kombinationen aus Screen und Pet-Zustand gibt es nicht.

| Ebene | Frage | Übergänge durch | Code |
|---|---|---|---|
| **Screen** | Welcher Bildschirm ist zu sehen? (Ei-Auswahl, Zimmer, Status, Aktionsmenü, Display aus) | Tasten, Halten, Ruhezeit, Wecken | `src/core/ui` |
| **Pet** | Was ist das Tier gerade, was tut es? | Zeit (Spiel-Ereignisse kommen mit dem Spielkern) | `src/core/pet` |

Im Diagramm tragen Pet-Knoten die Zeile `- ebene: pet`
([[spec_tasten_diagramm#Knoten]]). Beide Ebenen sind plattformneutral (kein
Arduino, kein IDF, kein Heap, keine Ausnahmen) und haben Fachtests in
`//tools/fw:test` ([[arch_firmware#Fachtests]]). Die Ebenen kennen einander nicht
zur Laufzeit: Das Pet läuft allein mit der Zeit (`advance`), die Screen-Maschine
startet und entfernt es nur. `src/app.*` verdrahtet: Tasten und Timer werden zu
Ereignissen der Screen-Maschine, die Zeit rückt das Pet vor, das Ergebnis geht an
`visu` und ins Log.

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
([[konzept_spiel_grafik#Welcher Zustand zu sehen ist]]). Er ist im Code nicht
gebaut: Die feste Zeitachse setzt den Zustand, ein Zusammentreffen gibt es nicht.
Ei, Schlüpfen und die zwei Enden stehen außerhalb des Vorrangs. Die Betreuung ist
kein Pet-Zustand (das Tier ist dann nicht im Zimmer).

### Das Tier im Modell (`pet::Pet`)

| Aufruf | Wirkung |
|---|---|
| `hasPet()` | es gibt ein Tier (am Start nicht) |
| `start(Species)` | neues Tier als Ei (Stufe `Egg`, Zustand `PET_EGG`), Zeitachse von vorn |
| `reset()` | Tier entfernen |
| `advance(ms)` | rückt die Zeitachse um `ms` vor und geht dabei so viele Einträge weiter, wie in die Zeit passen (der Rest bleibt im aktuellen Eintrag); liefert die Zahl der Wechsel; ohne Tier, am Ende und für 0 nichts |
| `msToNextChange()` | Zeit bis zum nächsten Wechsel (Rest des aktuellen Eintrags); `Pet::kNever` ohne Tier und am Ende |
| `force(Stage, State)` | Stufe und Zustand direkt setzen (Tests, spätere Ausbaustufen); die Zeitachse steht danach am Ende, `advance` tut nichts mehr |
| `species()`, `stage()`, `state()` | aktuelle Werte |
| `ended()` | das Tier steht an einem Ende (Geist oder Engel) |

**Eine Zeit, ein Weg:** `advance(T)` ergibt genau dasselbe Tier wie mehrere Aufrufe,
deren Zeiten sich zu `T` summieren. Der normale Lauf (der Timer „pet“ ruft beim
nächsten Wechsel) und die Nachberechnung nach dem Light Sleep ([[#Nachberechnung nach dem Schlaf]])
nutzen denselben Aufruf.

## Zeitachse (Vorführung)

Die Zeitachse ist eine feste Liste von 19 Einträgen mit je einer Dauer, bis der
nächste Eintrag gilt; sie ist Vorführung, keine Spielregel. Der Spielkern ersetzt
sie; Aufzählungen, Übersetzer und Schnittstelle von `Pet` bleiben.

| Eintrag | Dauer |
|---|---|
| `EGG` (Stufe `Egg`, `PET_EGG`) | 5000 ms (`kEggMs`) |
| `EGG_HATCH` (`PET_EGG_HATCH`) | 2100 ms (`kHatchMs`: die LUXEL-Animation „Hatching“, drei Phasen zu je 700 ms) |
| 16 Einträge zu je 10000 ms (`kGrowMs`, ihre Zahl ist `kGrowEntries`) | `BABY_NORMAL`, `CHILD_NORMAL`, `TEEN_NORMAL`, `ADULT_NORMAL`, dann in der Stufe `ADULT` alle weiteren lebenden Zustände nacheinander: `TIRED`, `HUNGRY`, `SICK`, `BORED`, `DIRTY`, `SLEEPING`, `EATING`, `BATH`, `MEDICINE`, `REFUSE`, `EVOLUTION`; zuletzt `GRAND_NORMAL` |
| `GHOST` (Stufe `Grand`, `PET_DEAD_GHOST`) | keine: das Ende |

`kTimeToEndMs` ist die Zeit vom Start bis zum Geist (Summe der Dauern). Der Engel
kommt auf der Zeitachse nicht vor; nach dem Geist tut `advance` nichts mehr. Aus dem
Geist führt nur der Reset (L+R 5 s) zurück zur Ei-Auswahl.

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
| `Room` | `ROOM` | Zimmer mit dem Tier |
| `Status` | `STATUS` | Status-Ansicht ([[spec_visu#Overlays und Screens]], `showStatus`) |
| `ActionMenu` | `MENU_PLAY`, `MENU_FEED`, `MENU_CLEAN`, `MENU_BATH`, `MENU_MEDICINE`, `MENU_BACK` (je nach Cursor) | Aktionsmenü als Ring (`showActionMenu`) |
| `DisplayOff` | `DISPLAY_OFF` | nichts: Display aus, Gerät im Light Sleep |

**Ereignisse** (`ui::Event`): `L`, `M`, `R` (Druck), `HoldLR` (L und R zusammen
5 s gehalten, [[#Halte-Erkenner]]), `IdleTimeout` (die Ruhezeit ohne Tastendruck ist
abgelaufen) und `Wake` (Wecken ohne Druck, z. B. durch die serielle Eingabe).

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
| Zimmer | `HoldLR` | am Ende | Reset: Tier entfernen, Ei-Auswahl auf dem Kätzchen |
| Zimmer | `R`; `L`, `M` am Ende; `HoldLR` bei lebendem Tier | – | nichts |
| Status-Ansicht | `L`, `M`, `R` | – | zurück ins Zimmer |
| Aktionsmenü | `L` / `R` | – | Cursor zurück / weiter (mit Umlauf) |
| Aktionsmenü | `M` | – | zurück ins Zimmer; ein anderer Eintrag als `Back` wird im `Result` gemeldet (er bewirkt noch nichts) |
| Ei-Auswahl, Zimmer, Status-Ansicht, Aktionsmenü | `IdleTimeout` | – | Display aus (`DisplayOff`); der Screen wird nicht gemerkt |
| Display aus | `L`, `M`, `R`, `Wake` | hat Tier | Zimmer; der Druck tut sonst nichts |
| Display aus | `L`, `M`, `R`, `Wake` | kein Tier | Ei-Auswahl, der Ei-Cursor bleibt auf dem zuletzt gewählten Ei |

Das Aktionsmenü und die Status-Ansicht sind in jeder Zimmer-Variante erreichbar
(Ei, Schlüpfen, alle lebenden Zustände), nicht am Ende. Das Wecken führt immer ins
Zimmer bzw. in die Ei-Auswahl; ein offenes Menü ist danach geschlossen.

**`Result`** meldet, was sich beim `handle` geändert hat: `screenChanged` (anderer
Screen), `selectionChanged` (ein Ring-Cursor bewegt, oder beim Reset
zurückgesetzt), `petChanged` (Tier gestartet oder entfernt), `woke` (das Display ist
wieder an: `DisplayOff` verlassen), `menuItemChosen` mit `chosenItem` (M auf einem
Eintrag außer `Back`); `any()` ist wahr, wenn eines gilt. Die App zeigt und loggt
nur bei `any()`.

## Nachberechnung nach dem Schlaf

Im Light Sleep läuft das Pet nicht von selbst weiter (der Timer „pet“ weckt das
Gerät nicht, [[arch_firmware#Ruhezustand und Light Sleep]]). Beim Wecken bestimmt die
App die geschlafene Zeit aus `esp_time` (sie läuft im Light Sleep weiter) und ruft
`advance` mit der gesamten Zeit seit dem letzten Fortschritt, **bevor** sie das
Ereignis `Wake` bzw. den Druck an die Screen-Maschine gibt. Weil `advance` additiv
ist (s. „Eine Zeit, ein Weg“ oben), trifft das Tier danach
den Zustand, den es nach der Uhr haben muss, auch wenn die Zeit mehrere Einträge
oder das Ende überspannt.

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

Die Firmware nutzt ihn für L+R mit 5000 ms (`HoldLR`). **Grenze:** Beim Greifen
von L und R entstehen auch die einzelnen Drücke `L` und `R` (der Treiber meldet
den Druck sofort). Wo die Tasten belegt sind, müsste der einzelne Druck erst beim
Loslassen zählen. Der Reset gilt nur am Ende des Tieres; dort tun L, M und R im
Zimmer nichts, der Griff ist folgenlos. Solange das Tier lebt, öffnet L die
Status-Ansicht, `HoldLR` hat dort keine Wirkung.

## Virtuelle Tasten

Die serielle Konsole drückt und hält Tasten über denselben Weg wie die echten
(`buttons::injectPress`/`injectHold`, [[arch_firmware#Tasten]]); die Screen-Maschine
und der Halte-Erkenner sehen keinen Unterschied. Die Befehle haben die Schreibweise der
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
- **Fehler:** ungültige Eingabe gibt die Warnung `command: usage: >L | >M | >R | >L+R 5s`.
