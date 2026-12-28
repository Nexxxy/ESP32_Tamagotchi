---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Grafiken und Animationen

Teil von [[konzept_spiel]]. Welche Bilder das Spiel braucht, als Baum: jedes
stehende Bild (Sprite) und jede Animation, die das Konzept verlangt, mit der
Stelle, an der es sie verlangt. Alle Bilder entstehen in der
Grafik-Bibliothek LUXEL, prozedural und ohne gespeicherte Bitmaps; die Liste
ist der Katalog für den Grafik-Entwickler ([[konzept_spiel#Präsentation]]); bestellt wird je Bild in [[todo#Bestellungen]].
Was LUXEL noch nicht kann, zeigt die Firmware als Platzhalter aus
LUXEL-Elementen, etwa einen Kasten mit dem Namen als Text ([[arch_visu]]); derzeit sind es die
grünen Plus-Zeichen der wirkenden Medizin (`EFFECT_HEALING`, [[#Symbole]]).
In den Minispielen zeichnet LUXEL diesen Kasten selbst ([[spec_minigame]]).

## Zusammenfassung

Stil: Pixel-Art, kleine Figuren, groß hochskaliert, mit begrenzter
Palette und wenigen Phasen je Bewegung, prozedural aus LUXEL
([[konzept_spiel#Präsentation]]). Der größte Block sind die Tiere: drei Arten
in fünf Altersstufen, jede mit einem Satz Animationen. Dazu kommen Eier,
Engel, Geist, das Zimmer mit seinen Varianten, Symbole für Gründe und Ursachen,
Menü-Icons und einfache Screens. Jedes Minispiel bringt eigene Grafiken mit; die
des Hindernislaufs sind vorhanden ([[#Minispiele]]).

**Legende:**

- **[S]** stehendes Bild (Sprite), **[A n]** Animation mit etwa n Phasen.
- **[P]** gehört zum ersten Platzhalter-Satz, mit dem das Spiel am Gerät
  läuft (Vorhaben „Firmware-Architektur“ und „Spielkern“ in [[todo]]); alles andere kommt
  mit den echten Grafiken.
- **[offen]** Gestaltung oder Bedarf noch nicht entschieden; **Vorschlag:**
  nicht im Konzept gefordert, aber naheliegend.
- Der Name in `Code-Schrift` ist der Code-Name dieser Liste, englisch. LUXEL
  benennt seine Bilder selbst (Bildkennung `ImageId`, Tierzustände); welches
  LUXEL-Bild zu welchem Code-Namen gehört, legt `visu` fest ([[spec_visu]]).
  Die Schrift `font` ist eine Ressource und kein Bild.

## Überblick

```text
Grafik
├── Tiere            3 Arten × 5 Stufen, je ein Satz Animationen
├── Eier             3 Arten: Auswahl, liegt da, Schlüpfen
├── Engel            3 Arten: Flug in den Himmel, schwebt
├── Geist            3 Arten: das schlechte Ende
├── Zimmer           Hintergrund, Fenster, Lampe, Tür, Häufchen, Dunkelheit
├── Symbole          Gründe einer Ablehnung, Ursache des Geist-Endes, Zustände
├── Menüs            Aktionsmenü, Futter, Status, Schwierigkeit, Rückfrage, Sperrcode
├── Screens          coming soon, Reset
├── Schrift          Pixel-Font
└── Minispiele       Hindernislauf: Figur, Hindernisse, Wiese, Titelbild, Herzen, Sterne; weitere später
```

## Tiere

Je **Art** (Kätzchen `CAT`, Hund `DOG`, Eule `OWL`) und je **Stufe** (Baby
`BABY`, Kind `CHILD`, Jugendlicher `TEEN`, Erwachsen `ADULT`, Alt `GRAND`)
ein eigener Satz; das sind 15 Sätze. Code-Name ist die Bild-ID des Spiels
`<ART>_<STUFE>_<ZUSTAND>`, z. B. `CAT_BABY_NORMAL` (die führende Liste ist
`src/visu/image_id.h`, [[spec_state_machine]]). Die Liste unten nennt nur den
Zustands-Teil; Einträge mit dem Vermerk „ohne Bild-ID“ haben noch keinen
eigenen Zustand im Spiel.

- **Grundhaltungen**
  - `NORMAL` [A 2–4] [P] — wach, gesund, Ruhe-Animation im Zimmer
    (Atmen, Blinzeln). Im Platzhalter-Satz nur ein Tier je Art mit zwei
    Phasen.
  - `LYING` [A 2] — liegt bei niedriger HP nur herum
    ([[konzept_spiel#Präsentation]]); ohne Bild-ID.
  - `SICK` [A 2] — krankes Tier ([[konzept_spiel_werte#Krankheit]]); das
    Symbol dazu ist das Thermometer `ICON_SICK` (s. [[#Symbole]]).
  - `TIRED` [A 2] — müde; Vorschlag: gähnt, wenn es ein Nickerchen bräuchte.
  - `BORED` [A 2] — gelangweilt, die Langeweile ist sichtbar.
  - `HUNGRY` [A 2] — hungrig.
  - `DIRTY` [A 2] — schmutzig (niedrige Hygiene): schmutziger Farbton,
    Dreckflecken, Gestank und Fliegen.
- **Schlaf**
  - `SLEEPING` [A 2] — Nachtschlaf und Nickerchen, mit Zzz
    ([[konzept_spiel_tag#Schlafen und Aufwachen]]). Im dunklen Zimmer
    dieselbe Animation in der Nacht-Palette (s. [[#Zimmer]]).
  - `FALLING_ASLEEP` [A 2–3], `WAKING_UP` [A 2–3] — Übergänge; Vorschlag,
    ohne Bild-ID.
- **Reaktionen auf Aktionen** (Ergebnis-Bild nach einer Aktion,
  [[konzept_spiel_bedienung#Aktionsmenü]])
  - `EATING` [A 2–4] — mit dem Futter im Napf davor: die Mahlzeit der Art
    oder der Kuchen (s. [[#Menüs]]).
  - `REFUSE` [A 2–3] [P] — schüttelt den Kopf, lehnt ab; dazu ein Symbol für den Grund
    (s. [[#Symbole]]).
  - `HAPPY` [A 2] — fröhlich, das Ergebnis von Spielen (`<ART>_<STUFE>_HAPPY`).
  - `MEDICINE` [A 2] (nimmt die Pille), `BATH` [A 2–4], Sauber machen — erst mit den
    Pflege-Minispielen; bis dahin „coming soon“ ohne Animation
    ([[konzept_spiel_minispiele]]).
- **Entwicklung des Tiers** (Stufenwechsel, [[konzept_spiel_leben#Enden]])
  - `EVOLUTION` [A ~3 s] — das Tier verwandelt sich sichtbar in die nächste
    Stufe: vier Übergänge je Art (Baby → Kind → Jugendlicher → Erwachsen →
    Alt). Vorschlag: ein gemeinsamer Verwandlungs-Effekt (Funkeln, Aufblitzen)
    über dem alten und dem neuen Sprite statt zwölf eigener Animationen.

### Welcher Zustand zu sehen ist

Das Tier zeigt immer genau einen Zustand. Treffen mehrere Gründe zu, gilt der
Vorrang (links schlägt rechts):

Entwicklung (`EVOLUTION`) > laufende Aktion (fressen, baden, Pille, fröhlich
nach dem Spielen, Kopfschütteln) > schläft > krank > hungrig > müde > schmutzig > gelangweilt >
normal (`NORMAL`).

Einen Mangel zeigt das Tier, sobald er HP kostet: Hunger, Schmutz und
Langeweile ab der mittleren Zone ([[konzept_spiel_werte]]), Müdigkeit, sobald
der Mangel besteht. So sieht das Kind den Mangel, bevor er ernst wird.

Ei und die beiden Enden stehen außerhalb des Vorrangs. Die Betreuung ist kein
Zustand des Tieres: Es ist dann nicht im Zimmer, an der Tür hängt ein Zettel.
Der Vorrang folgt „Essen vor Schlafen vor Spielen“
([[konzept_spiel#Bedürfnisse und Werte]]). Wie das Spiel daraus ein Bild
macht (Zustand, Art und Stufe zu einer Bild-ID): [[spec_state_machine]].

## Eier

Je Art ein Ei: Kätzchen-, Hunde- und Eulen-Ei
([[konzept_spiel_leben#Ei-Auswahl]]). Code-Name: `<ART>_EGG` bzw.
`<ART>_EGG_HATCH`, z. B. `CAT_EGG`.

- `<ART>_EGG` [S] [P] — das Ei in der Ei-Auswahl, groß in der Mitte, und
  im Zimmer bis zum Schlüpfen; Vorschlag: im Zimmer wackelt es ab und zu.
- `<ART>_EGG_HATCH` [A 3–4] [P] — Riss, Schale bricht, das Baby der Art
  erscheint; läuft einmal (Pet-Zustand `PET_EGG_HATCH`).

## Engel

Das gute Ende ([[konzept_spiel_leben#Enden]]). Je Art, ohne Stufe.
Code-Name: `<ART>_ANGEL`, z. B. `OWL_ANGEL`; die beiden Bilder unten sind
Phasen dieser einen Bild-ID.

- Flug [A 3–4] — das Tier fliegt als Engel in den Himmel.
- Schweben [A 2–4] — der Engel bleibt endlos; Schlussbild.
- Der Stern im Nachtfenster gehört zum Zimmer (s. [[#Zimmer]]).

## Geist

Das schlechte Ende ([[konzept_spiel_leben#Enden]]); das Tier stirbt nicht,
es wird zum Geist. Je Art, ohne Stufe. Code-Name: `<ART>_GHOST`, z. B.
`CAT_GHOST`.

- Schweben [A 2–4] — der Geist schwebt im Zimmer; Schlussbild. Das
  Ursachen-Symbol kommt aus [[#Symbole]]. Der Geist ist blass, schwebt und
  löst sich unten gerastert auf.

## Zimmer

Der Hauptbildschirm und seine Varianten
([[konzept_spiel_bedienung#Zimmer]], [[konzept_spiel_tag]]). Code-Name:
`ROOM_<TEIL>`.

Es gibt sechs Zimmer, in der Reihenfolge des Aktionsmenüs: `Playroom`,
`Kitchen`, `Home`, `Utility`, `Bathroom`, `Sickroom`. Das Tier lebt in `Home`
und geht für das Ergebnis einer Aktion in deren Zimmer und zurück
([[konzept_spiel_bedienung#Ergebnis und Ausgang]]): Es läuft aus dem Bild, das
Zimmer wechselt, es kommt herein (die Zimmer dazwischen werden nicht gezeigt).
Solange die Medizin wirkt, ruht es statt in `Home` im `Sickroom`
([[konzept_spiel_bedienung#Zimmer]]). Ei, Schlupf, Engel und Geist laufen nicht,
sie sind sofort in `Home`; die Entwicklung läuft dort, wo das Tier ruht. Die
Teile unten (Fenster, Lampe, Sterne) gehören nur zu `Home`, die Häufchen zu
`Home` und `Sickroom`; die anderen Zimmer haben ihre Einrichtung samt Lampe im
Bild. Die Nacht dunkelt jedes Zimmer ab, `Home` und `Sickroom` bei Licht aus
stärker.

- **Hintergrund**
  - `ROOM_BACKGROUND` [S] [P] — Wand, Boden, Platz für Tier und Häufchen.
  - **Dunkelheit** — das Zimmer bei Licht aus in der Nacht. Vorschlag: eine
    Nacht-Palette für alle Bilder im Zimmer statt eigener dunkler Sprites.
- **Fenster** [P]
  - `ROOM_WINDOW_SUN` [S] — tagsüber.
  - `ROOM_WINDOW_MOON` [S] — nachts.
  - `ROOM_STAR` [S] — je Engel ein Stern im Nachtfenster, der über alle Leben
    bleibt ([[konzept_spiel_leben#Enden]]); braucht Plätze für viele Sterne.
- **Lampe** [P]
  - `ROOM_LAMP_ON` [S], `ROOM_LAMP_OFF` [S] ([[konzept_spiel_tag#Das Licht]]).
- **Tür**
  - `ROOM_DOOR` [S] — normal.
  - `ROOM_DOOR_NOTE` [S] — in der Betreuung hängt ein Zettel an der Tür; das
    Zimmer ist leer ([[konzept_spiel_tag#Betreuung]]).
- **Häufchen** ([[konzept_spiel_werte#Hygiene]])
  - `ROOM_POO_FRESH` [A 2] [P] — bis zu drei gleichzeitig, an festen
    Plätzen; Vorschlag: dampft leicht.
  - `ROOM_STINK` [A 2–3] — Wölkchen über einem Häufchen, das schon schadet.
  - `ROOM_FLIES` [A 2–3] — kreisen dazu; beide verschwinden beim Wegmachen.

## Symbole

Kleine Bilder (etwa halbe Sprite-Größe), die über oder neben dem Tier
erscheinen. Code-Name: `ICON_<NAME>`.

- **Gründe einer Ablehnung** (Kopfschütteln mit Symbol,
  [[konzept_spiel_bedienung#Aktionsmenü]])
  - `ICON_HUNGER` — fehlendes Bedürfnis bei der Medizin; Spielen zu hungrig.
  - `ICON_BOREDOM` — fehlendes Bedürfnis bei der Medizin.
  - `ICON_DIRT` — fehlendes Bedürfnis bei der Medizin.
  - `ICON_FULL` (voller Bauch) — Futter abgelehnt.
  - `ICON_TIRED` (Zzz) — Spielen, weil zu müde.
  - `ICON_WEAK` — Kuchen, weil zu schwach; Spielen nur ruhig.
  - `ICON_CLEAN` — Baden, weil schon sauber.
  - `ICON_NO_POO` — Sauber machen ohne Häufchen (nicht bei einem schlafenden
    Tier: dort bleibt die Ablehnung stumm,
    [[konzept_spiel_bedienung#Ablehnungen]]).
  - `ICON_STILL_DAY` (Sonne) — Bild liegt vor, ist aber keinem Grund
    zugeordnet: Das Licht lehnt nie ab ([[konzept_spiel_tag#Das Licht]]).
  - Restzeit-Box — kein Symbol: eine Box mit Text in der Mitte des Zimmers
    („Restzeit: 09:12“) bei einem falschen Sperrcode und beim Code vor der
    Mindestdauer ([[konzept_spiel_bedienung#Betreuung und Sperrcode]]); der
    Text in der Schrift (s. [[#Schrift]]).
- **Ursache** im Geist-Bild: `ICON_HUNGER`, `ICON_DIRT`, `ICON_BOREDOM`,
  `ICON_DISEASE` (die ersten drei sind dieselben Bilder wie oben).
- **Zustände**
  - `ICON_SICK` [S] [P] — Fieberthermometer: am kranken Tier und in der
    Status-Ansicht ([[konzept_spiel_werte#Krankheit]]).
  - `ICON_ZZZ` [A 2] — zum Schlafen; kann `ICON_TIRED` sein.
  - `EFFECT_HEALING` [A] — grüne Plus-Zeichen, die um das Tier aufsteigen,
    solange die Medizin wirkt, in jedem Zimmer, außer während eines Wegs
    ([[konzept_spiel_bedienung#Zimmer]]); ohne Bild-ID, derzeit ein Platzhalter.
    Ein grünes Plus steht dazu in der Status-Ansicht (s. [[#Menüs]]).

## Menüs

Ring-Menüs ([[konzept_spiel_bedienung]]). Je Eintrag ein Icon; dazu ein
Auswahlrahmen. Code-Name: `MENU_<MENÜ>_<EINTRAG>`; die Einträge des
Aktionsmenüs, das Zurück-Icon und der Auswahlrahmen heißen ohne Menü-Teil.

- **Aktionsmenü** [P] — groß dargestellt: ein Icon füllt die Mitte des
  Bildschirms (etwa dreifache Größe der kleinen Icons).
  - `MENU_PLAY`, `MENU_FEED`, `MENU_CLEAN` (Sauber machen), `MENU_BATH`,
    `MENU_MEDICINE` (Pille), `MENU_DAYCARE`, `MENU_BACK` [S]
  - `MENU_CURSOR` [S] — Rahmen bzw. Markierung des gewählten Eintrags.
- **Futter-Menü** ([[konzept_spiel_bedienung#Futter-Menü]])
  - `MENU_FOOD_FISH` [S] — Kätzchen.
  - `MENU_FOOD_FISH_OWL` [S] — die Eule hat ein eigenes Fisch-Bild.
  - `MENU_FOOD_BONE` [S] — Hund.
  - `MENU_FOOD_CAKE` [S], `MENU_BACK` [S] (dasselbe wie im Aktionsmenü).
  - Die Futter-Sprites erscheinen auch beim Fressen vor dem Tier.
- **Status-Ansicht** ([[konzept_spiel_bedienung#Zimmer]]): je Wert ein Icon
  links vom Balken; Hygiene hat keinen Balken, der Schmutz ist am Tier zu
  sehen.
  - `ICON_STAT_HP` [S] [P] — rotes Herz.
  - `ICON_STAT_SATIETY` [S] [P] — Fleisch-Keule mit Knochen.
  - `ICON_STAT_FITNESS` [S] [P] — Batterie mit Füllstand oder Blitz.
  - `ICON_STAT_FUN` [S] [P] — Musiknote.
  - `ICON_SICK` (s. [[#Symbole]]) steht unter den Balken, solange das Tier
    krank ist; links daneben ein grünes Plus, solange die Medizin wirkt.
  - Die Balken und ihre Marken an den Grenzen für starken und leichten
    Mangel ([[konzept_spiel_werte]]) sind gezeichnete Formen, keine Bilder.
  - **[offen]** Was die Status-Ansicht in der Ei-Phase zeigt. Vorschlag: nur
    die verbleibende Brutzeit als Balken.
- **Schwierigkeit** (verstecktes Menü am Eulen-Ei,
  [[konzept_spiel_bedienung#Schwierigkeitsgrad]]): `DIFF_EASY`, `DIFF_NORMAL`,
  `DIFF_HARD`, `DIFF_ULTRA` [S] — Medaillons mit einem bis vier Punkten
  (Keimling, Pfote, Flamme, Krone); groß im Ring, klein rechts unten in der
  Ei-Auswahl und in der Status-Ansicht.
- **Rückfrage** „Wirklich abgeben?“ mit `MENU_CONFIRM_YES` und
  `MENU_CONFIRM_NO` [S]
  ([[konzept_spiel_bedienung#Betreuung und Sperrcode]]).
- **Sperrcode** — Anzeige, wie weit der Code L, R, M schon eingegeben ist;
  Vorschlag: drei Punkte, die sich füllen (`MENU_LOCK_DOT`).

## Screens

Code-Name: `SCREEN_<NAME>`.

- `SCREEN_COMING_SOON` [S] [P] — kurz eingeblendet bei Baden, Sauber
  machen und Medizin, solange es dort nur den Platzhalter gibt.
- `SCREEN_RESET` — Anzeige während des Haltens beim Reset: die drei Tasten, die
  zu haltenden leuchten, dazu Hinweis und Fortschrittsbalken
  ([[konzept_spiel_bedienung#Reset]]).
- **Weg durch die Tür** — bei der Abgabe geht das Tier durch die Tür von
  `Home` hinaus, beim Abholen und nach der Höchstdauer kommt es herein
  ([[konzept_spiel_bedienung#Betreuung und Sperrcode]]); keine eigene
  Animation daneben.
- Die Screens ohne Zimmer (Menüs, Status-Ansicht) sind nachts abgedunkelt.

## Schrift

- `font` [P] — Ressource, kein Bild; ein Pixel-Font für alle Texte (Menü-Texte, „Wirklich
  abgeben?“, „coming soon“, Restzeit, Punkte). Umfang:
  Buchstaben mit Umlauten, Ziffern, wenige Satzzeichen.

## Minispiele

Das Spiel benennt nur Ding, Aktion und Ort, das Aussehen und die Bewegung
gestaltet LUXEL ([[spec_minigame]]). Regeln der Spiele: [[konzept_spiel_minispiele]].

- **Wolken-Schießen:** Wolkendecke mit Lücken, Schuss, Ziel unter den Wolken
  (**[offen]**, was genau).
- **Hindernislauf** (vorhanden): eine gemeinsame Spielfigur für alle Arten und
  Stufen (`Runner`: läuft, springt, landet, duckt sich, bremst, holt auf, wird
  getroffen, jubelt, ist enttäuscht), die Hindernisse Kiste (`Crate`), Vogel
  (`Bird`) und Stein (`Stone`: kündigt sich an, fällt, zerbricht), die Kulisse
  Wiese (`Meadow`) und das Titelbild (`ObstacleRun`).
- **Flatterflug:** das Tier fliegt bzw. flattert; Hindernisse mit Lücken.
- **Pflege-Minispiele** Sauber machen und Baden: **[offen]**, wie sie
  aussehen.
- **Gemeinsam** (vorhanden): zwei Herzen und Zeitbalken in der Runde, ein bis drei
  Sterne als Ergebnis; beides ohne Text und Zahlen.

## Umfang

Grob, für die Planung der echten Grafiken (mit den Vorschlägen oben, die
Bilder sparen):

| Block | Anzahl |
|---|---|
| Tier-Sätze | 15 (3 Arten × 5 Stufen), je etwa 8 bis 10 Animationen |
| Eier | 3 × (1 Bild + 2 Animationen) |
| Engel | 3 × 2 Animationen |
| Geist | 3 × 1 Animation |
| Zimmer | etwa 10 Bilder, 2 Animationen, eine Nacht-Palette |
| Symbole | etwa 14 Bilder |
| Menüs | etwa 20 Icons |
| Screens | etwa 4 Bilder |

Der erste Platzhalter-Satz **[P]** ist klein: Font, drei Eier, je Art ein
Tier mit zwei Phasen, Zimmer mit Fenster und Lampe, ein Häufchen, die
Menü- und Status-Icons und „coming soon“.

## Offene Fragen

- Krankheits-Symbol, Abhol-Animation (s. oben).
- Ob die Vorschläge zum Sparen gelten: gemeinsamer Verwandlungs-Effekt,
  Nacht-Palette statt dunkler Bilder.
