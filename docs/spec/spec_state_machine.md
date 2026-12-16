---
type: spec
topic: spiel
status: aktuell
---

# Spec: State Machine des Spiels (Screen, Pet, Bild-ID)

Was verbindlich gilt für die Spielsteuerung am Gerät: die zwei Ebenen der State
Machine, die Zustände des Tieres, der Übersetzer in die flache Bild-ID, das
Ring-Menü, die Screen-Maschine und der Halte-Erkenner. Präsens, datumsfrei. Die
Firmware fährt heute die kleine Vorführung „PoC 1“ (Ei wählen, Zimmer, das Tier
durchläuft im Zeitraffer alle Stufen und Zustände, Reset); Werte, Spiellogik und
Spielstand gibt es dort nicht. Die Verdrahtung steht in [[arch_firmware#Spielablauf]],
der Vertrag zur Anzeige in [[spec_visu]]; das Spielkonzept, das die State Machine
einmal ganz abbilden soll, in [[konzept_spiel]] und [[konzept_spiel_bedienung]].
Das Diagramm des Ablaufs liegt im Format [[spec_tasten_diagramm]] als
[`poc1_state_machine.md`](../../tools/html-helper/poc1_state_machine.md) vor
(Bedienung des Editors: [[howto_tasten_diagramm]]).

## Zwei Ebenen

Die State Machine hat zwei getrennte Ebenen. Eine flache Maschine mit allen
Kombinationen aus Screen und Pet-Zustand gibt es nicht.

| Ebene | Frage | Übergänge durch | Code |
|---|---|---|---|
| **Screen** | Welcher Bildschirm ist zu sehen? (Ei-Auswahl, Zimmer, später Menüs) | Tasten, Halten | `src/core/ui` |
| **Pet** | Was ist das Tier gerade, was tut es? | Spiel-Ereignisse (Zeit, Aktionen, Werte) | `src/core/pet` |

Im Diagramm tragen Pet-Knoten die Zeile `- ebene: pet`
([[spec_tasten_diagramm#Knoten]]). Beide Ebenen sind plattformneutral (kein
Arduino, kein IDF, kein Heap, keine Ausnahmen) und haben Fachtests in
`//tools/fw:test` ([[arch_firmware#Fachtests]]). `src/app.*` verdrahtet nur:
Tasten und Timer werden zu Ereignissen der Screen-Maschine, deren Ergebnis geht an
`visu` und ins Log.

## Pet-Zustände

`pet::State` hat 15 Zustände; der Name im Log und im Diagramm ist
`pet::stateName` (`PET_…`):

| Zustand | Bedeutung |
|---|---|
| `PET_EGG` | Ei (vor dem Schlüpfen) |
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
Das Ei ist die Stufe `Egg` mit dem Zustand `PET_EGG`; die zwei Enden gehören zu
keiner lebenden Stufe, das Tier behält aber seine Stufe im Modell.

**Vorrang**, wenn mehreres zutrifft, ist im Konzept festgelegt
([[konzept_spiel_grafik#Welcher Zustand zu sehen ist]]). Er ist im Code nicht
gebaut: In PoC 1 setzt eine feste Tabelle den Zustand, ein Zusammentreffen gibt es
nicht. Die Betreuung ist kein Pet-Zustand (das Tier ist dann nicht im Zimmer).

### Das Tier im Modell (`pet::Pet`)

| Aufruf | Wirkung |
|---|---|
| `hasPet()` | es gibt ein Tier (am Start nicht) |
| `start(Species)` | neues Tier als Ei (Stufe `Egg`, Zustand `PET_EGG`), Ablauf von vorn |
| `reset()` | Tier entfernen |
| `step()` | ein Schritt des PoC-1-Ablaufs (s. u.); `true`, wenn sich Stufe oder Zustand ändern; ohne Tier und am Ende des Ablaufs nichts |
| `force(Stage, State)` | Stufe und Zustand direkt setzen (Tests, spätere Ausbaustufen); danach tut `step()` nichts mehr |
| `species()`, `stage()`, `state()` | aktuelle Werte |
| `ended()` | das Tier steht an einem Ende (Geist oder Engel) |

## Bild-ID und Übersetzer

Der **Übersetzer** `pet::imageId(const Pet&)` macht aus Art, Stufe und
Pet-Zustand eine **flache Bild-ID** (`visu::ImageId`, `src/visu/image_id.h`). Die
ID ist die Schnittstelle zwischen Spielkern und `visu`: Der Kern kennt keinen
LUXEL-Typ, `visu` zerlegt die ID in LUXEL-Aufrufe (`showPetImage`, [[spec_visu#Tier]],
Zuordnung in [[spec_visu#Abbildung auf LUXEL]]; fehlende Bilder zeigt `visu` als
Platzhalter). Das Ziel
`//src/visu:image_id` hat keine LUXEL-Abhängigkeit und ist für Firmware und
PC-Tests nutzbar.

**Aufbau je Art** (`CAT`, `DOG`, `OWL`), 63 IDs je Art, 189 insgesamt, in dieser
Reihenfolge:

1. `<ART>_EGG`: das Ei (ohne Stufe),
2. je Stufe `BABY`, `CHILD`, `TEEN`, `ADULT`, `GRAND` (Stufe vorn, Zustand
   danach) die zwölf lebenden Zustände `NORMAL`, `TIRED`, `HUNGRY`, `SICK`,
   `BORED`, `DIRTY`, `SLEEPING`, `EATING`, `BATH`, `MEDICINE`, `REFUSE`,
   `EVOLUTION`: `<ART>_<STAGE>_<STATE>`, z. B. `CAT_BABY_NORMAL`,
3. `<ART>_GHOST`, `<ART>_ANGEL`: die zwei Enden (ohne Stufe).

Aufzählung und Namenstabelle entstehen aus einer X-Makro-Liste
(`VISU_IMAGE_LIST`), damit ID, Name und Aufbau nicht auseinanderlaufen; Änderungen
an der Reihenfolge prüfen `static_assert`s. Der Name (`visu::imageName`, z. B.
`CAT_BABY_NORMAL`) steht im Log und als Debug-Text im Bild.

Zugriff (`visu`, Achsen `ImageSpecies`, `ImageStage`, `ImageState`, `ImageKind` mit
`Egg`, `Living`, `Ghost`, `Angel`):

| Aufruf | Zweck |
|---|---|
| `eggImage`, `livingImage`, `ghostImage`, `angelImage` | ID aus den Achsen bauen |
| `imageKind`, `imageSpecies`, `imageStage`, `imageState` | ID zerlegen; Stufe und Zustand nur für `Living` bedeutsam |
| `imageName` | Name als Text (`"?"` für eine ungültige ID) |

Der Übersetzer bildet ab: Ei (Zustand `PET_EGG` oder Stufe `Egg`) → `<ART>_EGG`;
`PET_DEAD_GHOST` → `<ART>_GHOST`; `PET_DEAD_ANGEL` → `<ART>_ANGEL`; sonst Stufe
und Zustand → `<ART>_<STAGE>_<STATE>`. Ohne Tier liefert er `CAT_EGG`.

## Ring-Menü

`ui::RingMenu` (`src/core/ui/ring_menu.h`, nur Header) ist die eine Komponente
für alle Menüs: Einträge im Ring, **R** geht weiter (`next`), **L** zurück
(`prev`), am Ende geht es auf der anderen Seite weiter; **M** wählt (das
entscheidet der Nutzer der Klasse). Das Menü hält nur die Position
(`cursor`, `count`, `setCursor`); was die Einträge bedeuten, bestimmt der Aufrufer.
Die Ei-Auswahl nutzt es mit drei Einträgen.

## Screen-Maschine

`ui::Machine(pet::Pet&)` hält den Screen und verändert das Tier. Sie startet auf
der Ei-Auswahl (Kätzchen) und entfernt das Tier. Ein Aufruf `handle(Event)`
liefert ein `Result`.

**Screens** (`ui::Screen`) und ihre Namen im Diagramm und Log (`screenName()`):

| Screen | Name | Was zu sehen ist |
|---|---|---|
| `EggSelect` | `EGG_CAT`, `EGG_DOG`, `EGG_OWL` (je nach Cursor) | Ei-Auswahl als Ring ([[spec_visu#Tier]], `showEgg`) |
| `Room` | `ROOM` | Zimmer mit dem Tier |

**Ereignisse** (`ui::Event`): `L`, `M`, `R` (Druck), `HoldLR` (L und R zusammen
5 s gehalten, [[#Halte-Erkenner]]) und `Tick` (Spieltakt).

**Verhalten:**

| Screen | Ereignis | Wirkung |
|---|---|---|
| Ei-Auswahl | `L` | Cursor zurück (mit Umlauf) |
| Ei-Auswahl | `R` | Cursor weiter (mit Umlauf) |
| Ei-Auswahl | `M` | Tier als Ei der gewählten Art starten, weiter zum Zimmer |
| Ei-Auswahl | `HoldLR`, `Tick` | nichts |
| Zimmer | `Tick` | ein Schritt des Tieres (`step`) |
| Zimmer | `HoldLR` | nur wenn das Tier an einem Ende steht (`ended`): Reset, Tier entfernen, zurück zur Ei-Auswahl auf dem Kätzchen; sonst nichts |
| Zimmer | `L`, `M`, `R` | nichts (kein Aktionsmenü) |

**`Result`** meldet, was sich beim `handle` geändert hat: `screenChanged` (anderer
Screen), `selectionChanged` (Ei-Cursor bewegt, oder beim Reset zurückgesetzt),
`petChanged` (Tier gestartet, geschritten oder entfernt); `any()` ist wahr, wenn
eines gilt. Die App zeigt und loggt nur bei `any()`.

Die Maschine ist ein einzelner `switch` (Screen × Ereignis), keine Tabelle.

## Ablauf der Vorführung (PoC 1)

`pet::Pet::step` geht eine feste Tabelle durch, ein Schritt je Spieltakt (5 s,
[[arch_firmware#Spielablauf]]); die ersten 5 s nach der Ei-Wahl bleibt das Ei:

```text
EGG -> BABY_NORMAL -> CHILD_NORMAL -> TEEN_NORMAL -> ADULT_NORMAL
    -> ADULT_TIRED -> ADULT_HUNGRY -> ADULT_SICK -> ADULT_BORED -> ADULT_DIRTY
    -> ADULT_SLEEPING -> ADULT_EATING -> ADULT_BATH -> ADULT_MEDICINE
    -> ADULT_REFUSE -> ADULT_EVOLUTION -> GRAND_NORMAL -> GHOST
```

In der Stufe `ADULT` zeigt die Tabelle alle lebenden Zustände nacheinander. Der
Engel kommt nicht vor; nach dem Geist tut `step` nichts mehr (der Spieltakt läuft
weiter, ohne Wirkung). Aus dem Geist führt nur der Reset (L+R 5 s) zurück zur
Ei-Auswahl. Diese Tabelle ist Vorführung, keine Spielregel: Der Spielkern
ersetzt sie; Aufzählungen, Übersetzer und Schnittstelle von `Pet` bleiben.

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
Loslassen zählen; im Zimmer tun L, M und R nichts, dort ist das folgenlos.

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
