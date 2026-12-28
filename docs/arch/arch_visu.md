---
type: arch
topic: system
status: aktuell
---

# Architektur: Visualisierung (LUXEL und `visu`)

Wie alles, was das Display zeigt, entsteht: die Grafik-Bibliothek LUXEL, die
Schnittstelle `src/visu` zum Spiel, die Ausgabe über die Display-HAL, der Takt,
der Speicher, das Layout des Zimmers und der Umgang mit Fehlendem. Ist-Stand,
datumsfrei. Der Vertrag von `visu` (Aufrufe, Wertebereiche, Abbildung auf LUXEL,
Ausgabe, Panel-Geometrie) steht in [[spec_visu]], die Display-HAL in
[[arch_display]], die Verdrahtung in der Firmware in [[arch_firmware]], die
Bildliste des Spiels in [[konzept_spiel_grafik]]; das Warum in [[decisions]],
was noch kommt, in [[todo]].

## Überblick

Das Spiel sagt `visu`, **was** zu sehen ist (Tier, Zimmer, Lampe …); LUXEL
entscheidet, **wie** es aussieht, und gibt das Bild in Streifen aus. Es gibt
keinen Zeichencode außerhalb von LUXEL und kein Spritesheet: Tiere, Zimmer,
Symbole und Menüs entstehen prozedural.

```text
src/app.cpp        Timer "frame" (nach visu::nextTickMs()): visu::tick(dt); Zustand der Screen-Maschine: visu::set.../show...()
      |
src/visu           Schnittstelle des Spiels (visu.h); einziger Code außer der HAL, der LUXEL einbindet
      |
libs/LUXEL         Scene (Elemente, Vergleich mit dem letzten Bild) + Creature (Tier)
      |            -> Streifen 280 x 20, nur geänderte Rechtecke
      v
luxel::SceneOutput = display::Display (src/hal/display.*, DMA)   [[arch_display]]
```

## Zuständigkeit

LUXEL ist **eigener Code im Repo** (`libs/LUXEL`, Namespace `luxel`) und gehört
dem Grafik-Entwickler: Er arbeitet direkt im Repo; Änderungen am Kern von LUXEL
gibt nur er frei, die Core-Entwickler fassen ihn nicht an. Die API steht in
[`libs/LUXEL/API.md`](../../libs/LUXEL/API.md) (Szene, Elemente, Ausgabe,
Teil-Updates, Tiere, Zustände, Bilder); sie wird hier nicht wiederholt. Die
Firmware nutzt LUXEL ausschließlich über `src/visu`: Nur `visu.cpp` und die
Display-HAL (sie implementiert `luxel::SceneOutput`) binden Header aus
`libs/LUXEL/LUXEL/` ein, `visu.h` selbst enthält keinen LUXEL-Typ. Was LUXEL
ändert, trifft deshalb nur `visu.cpp`.

## Aufbau von LUXEL (soweit die Firmware ihn nutzt)

- **`luxel::Scene`** hält eine Liste von Elementen (Bilder, Tiere, Rechtecke,
  Text, Balken) fester Größe, ohne Heap. Der Aufrufer beschreibt bei jedem
  Bild die **ganze** Liste neu (`begin`, `image`, `petInBox` …); die Szene
  vergleicht sie selbst mit dem zuletzt gesendeten Bild und `draw` sendet nur
  die geänderten Rechtecke. Steht das Tier am selben Platz, sind das nur die
  Stellen seines Puffers, die sich geändert haben (die Szene hält dafür eine
  Kopie), bei Partikeln die Rechtecke der einzelnen Teilchen. Rechtecke, die
  sich überlappen oder nah beieinander liegen, werden zusammengefasst, bei zu
  vielen die günstigsten zwei. Das hält die Zeichenzeit klein, denn
  Lastspitzen lassen die Helligkeit des Displays schwanken. Ein Element weiter
  hinten in der Liste überdeckt die davor.
- **`luxel::Creature`** ist das Tier: Art und Seed erzeugen ein Individuum
  (`generate`, gleiche Eingabe und gleiche Bibliotheksversion ergeben dasselbe
  Tier), Animationen und Zustände laufen über `update(dtMs)`. Es rendert in
  einen kleinen Puffer (`PetCanvas`, je Tier einer); die Szene skaliert ihn mit
  dem größten ganzzahligen Faktor, der in einen Kasten passt (`petInBox`).
- **Detailfaktor der Tiere (`pet_detail`):** Das Tier wird auf einem Raster von
  25 × 20 „logischen Pixeln“ gebaut (Körper, Animation, Gang-Anpassung, alle Maße
  in dieser Einheit) und erst beim Zeichnen in einen Puffer von (25·S) × (20·S)
  Pixeln gerastert. S ist 1, 2 oder 3 und wird beim Build eingestellt
  ([[spec_build]]); 1 ist der grobe Ursprungslook, größere Werte machen die Tiere
  feiner und kosten Zeichenzeit und RAM etwa mit S². Gleich bleiben dabei Form,
  Gang und Animation; Rumpf und Beine rasten weiter auf dem logischen Raster.
  Augen, Nase, Zunge und die Effekte (Zzz, Herz, Gedankenblase, Futter, Ei …) sind
  für S = 1 und S = 2 jeweils eigens gezeichnet, für S = 3 wird die Zeichnung von
  S = 1 vergrößert. Die Szene skaliert nur ganzzahlig: Bei S ≥ 2 sinkt der
  Bildschirmfaktor (Kasten 176 × 160: bei S = 1 Faktor 7, bei S = 2 Faktor 3), die
  Tiere werden also etwas kleiner als im groben Look.
- **Ausgabe in Streifen:** Es gibt keinen Bildpuffer. Die Szene rendert Streifen
  von 280 × 20 Pixeln in einen Puffer der Ausgabe (`luxel::SceneOutput`:
  `acquire`, `window`, `send`) und schickt jeden gleich ab; das Bild liegt nie
  vollständig im RAM. Die Pixel sind RGB565 mit vertauschten Bytes. Liefert
  `acquire` keinen Puffer, bricht `draw` ab und sendet beim nächsten Mal alles.
- **Zeit:** `begin` bekommt die Zeit in Millisekunden und bestimmt damit die
  Phase animierter Bilder. `nextChangeMs()` nennt die Zeit bis zur nächsten
  Änderung durch Animationen; `visu::nextTickMs()` gibt es an die Firmware weiter, s. [[#Takt]].

## `visu`

`src/visu/visu.h` und `visu.cpp`: die einzige Schnittstelle des Spiels zur
Anzeige ([[spec_visu]]).

- **Zustand:** ein globales Objekt (`State`) mit Szene, Tier, Zeichenfläche des
  Tiers, Ausgabe-Zeiger, eigener Uhr und dem, was gezeigt werden soll (Tierart,
  Seed, Gehen, Lampe, Häufchen, Himmel). Die `set…`-Aufrufe ändern nur diesen
  Zustand; gezeichnet wird in `tick`. Alles läuft im Loop-Task, nichts ist
  threadsicher.
- **`tick(dtMs)`:** addiert `dtMs` zur eigenen Uhr, lässt das Tier um `dtMs`
  weiterlaufen, beschreibt das Zimmer komplett neu ([[#Das Zimmer]]) und ruft
  `Scene::draw` auf die gebundene Ausgabe. Gesendet wird nur, was sich seit dem
  letzten Bild geändert hat (ein ruhiges Tier ändert das Bild selten).
  `init(output)` bindet die Ausgabe und erzwingt ein Vollbild; `invalidate()`
  erzwingt es ebenfalls, wenn etwas anderes ins Display geschrieben hat.
- **Tier wechseln:** `setPet` erzeugt das Tier neu, wenn Art oder Seed vom
  letzten Aufruf abweichen (das dauert spürbar und blockiert den Loop; bei
  gleichen Werten tut es nichts) und startet die Animation neu, damit das neue
  Tier mit seiner eigenen Gehgeschwindigkeit läuft.
- **Nicht unterstützt:** Was `visu` noch nicht an LUXEL anbindet (`setStage`,
  `showAngel`, der Screen `ComingSoon`, die Tierzustände außer `Idle` und `Walking` über `setPetState`), ist ein Stub: Der
  Aufruf liefert `false` und ändert nichts. Sobald es dazukommt, ändert sich nur
  `visu.cpp`. Die Regel, dass es außerhalb von LUXEL keinen Zeichencode gibt, steht
  in [[decisions]].
- **Bild des Tieres (`showPetImage`):** Das Spiel übergibt eine flache Bild-ID
  ([[spec_state_machine#Bild-ID und Übersetzer]]); `visu.cpp` zerlegt sie in die
  LUXEL-Stufe und den LUXEL-Zustand (Zuordnung: [[spec_visu#Abbildung auf LUXEL]]) und
  schaltet zurück ins Zimmer. Die Art der ID muss zu der mit `setPet` gesetzten
  passen (die ID trägt keinen Seed), sonst zeichnet `visu` nichts und liefert
  `false`. Eine unveränderte Stufe oder ein unveränderter Zustand wird nicht neu
  gestartet, die Animation läuft weiter.
- **Schmutzig und Geist:** Beide sind Zustände des LUXEL-Tiers (`PetState::Dirty`, `PetState::Ghost`); `visu.cpp` ordnet
  die Bild-IDs `<ART>_<STUFE>_DIRTY` und `<ART>_GHOST` (Stufe `Senior`) ihnen zu, ohne eigenen Zeichencode.
- **Ei-Auswahl:** `showEgg(Art, Select)` ersetzt das Zimmer durch einen
  Bildschirm auf Dunkelblau (kein Zimmer): das Ei der Art in der Mitte, sein Name
  darunter („Kätzchen-Ei“, „Hunde-Ei“, „Eulen-Ei“), links „<“ und rechts „>“ als
  Hinweis auf die Tasten L und R. Das Tier muss mit `setPet` für diese Art
  gesetzt sein (das Ei übernimmt seine Merkmale aus dem Seed). `showPetImage` führt
  wieder ins Zimmer.
- **Schlüpfen:** `showPetImage(<ART>_EGG_HATCH)` zeigt im Zimmer die LUXEL-Animation
  `PetState::Hatching` der Stufe Ei (drei Phasen); sie läuft einmal von vorn, wenn das Bild
  dorthin wechselt.
- **Ansichten und Namensliste:** Es gibt acht Ansichten (`View`): Ei-Auswahl, Ring (Menüs),
  Status-Ansicht, Reset-Screen, Zimmer und drei für Minispiele (Bühne, Titelbild, Sterne;
  [[#Minispiel-Ansichten]]); `tick` baut die der gewählten Ansicht neu auf. Die flache Bild-ID
  (`src/visu/image_id.h`) ist die führende Liste aller Code-Namen des Spiels; für alles, was
  kein Tierbild ist (Icons, Menü-Einträge), hält `visu.cpp` eine Tabelle
  `kOtherImages`: Code-Name → LUXEL-Bild (und der deutsche Name eines Menü-Eintrags), eine Zeile
  je ID in der Reihenfolge des Enums (`static_assert`). LUXEL behält seine eigenen Namen;
  was LUXEL nicht hat, bleibt ein Stub in `visu`.
- **Aktionsmenü (`showActionMenu`):** gleicher Aufbau wie die Ei-Auswahl (Dunkelblau, „<“ und
  „>“ an den Seiten, Name darunter). Die Menü-Icons von LUXEL sind 144 px groß (`Scene::image` zeichnet Bilder in ihrer eigenen Größe):
  `visu` legt sie auf eine blaue Platte gleicher Größe und darüber die Eckklammern `MenuSelect`; die Pfeile stehen mittig am Icon.
  Futter-Menü und Rückfrage (`showMenu`) haben denselben Aufbau, die Rückfrage mit der Frage als Überschrift. Nachts dunkelt `beginScreen`
  alle Bildschirme ohne Zimmer ab und setzt ein paar Sterne.
- **Status-Ansicht (`showStatus`):** vier Zeilen (HP, Satt, Fitness, Spaß) mit je Icon links und
  `Scene::bar` (zwei Marken, Prozent), Zonenfarbe Rot unter der ersten, Orange unter der zweiten
  Marke, sonst Grün; das Thermometer (`ICON_SICK`) steht unter den Zeilen und nur bei
  `StatusView::sick`, links vom kleinen Grad-Symbol; bei `StatusView::healing` steht links davon
  ein grünes Plus aus Rechtecken (`drawPlus`). Keine Hygiene-Zeile. Die Icons zeichnet LUXEL: Herz, Keule mit Knochen,
  Blitz, Notenpaar und das Fieberthermometer. Die Werte, Häufchen (die Firmware reicht höchstens 2
  weiter) und die Lampe liefert die Firmware aus dem Spielkern ([[arch_spielablauf#Anzeige]]); `visu`
  kennt den Kern nicht.
- **Symbol (`showSymbol`):** ein Symbol von 32 × 32 Pixeln oben rechts im Tier-Kasten des
  Zimmers (der Grund einer Ablehnung); `buildRoom` zeichnet es nach dem Tier (das Tier füllt den
  Kasten von unten und erreicht die Ecke nicht). Die Symbole zeichnet LUXEL (`Sym…`). Der Typ
  `visu::Symbol` liegt in `src/visu/symbol.h`, damit plattformneutraler Code
  (`src/core/ui/refusal.h`) die Symbole benennen kann, ohne LUXEL einzubinden. Das Symbol
  gehört zum Zimmer: Die anderen Ansichten zeigen es nicht, und es bleibt, bis
  `Symbol::None` es entfernt.
- **Grad und Reset:** `setDifficulty` merkt sich den Grad; Ei-Auswahl und Status-Ansicht hängen
  sein kleines Medaillon (24 px) unten rechts an (`buildSmallDifficulty`). Der Grad-Ring nutzt den
  Ring-Aufbau der Menüs mit den großen Medaillons. Der Reset-Screen (`buildReset`, dunkelrot) zeigt
  „Reset?“, die Tasten L, M, R, den Hinweis der Phase, `Scene::bar` und die Abbruch-Zeile; die Layout-Lage
  prüfen `static_assert`s. `visu` misst die Haltezeit nicht, die App reicht den Fortschritt durch
  (`setResetProgress`, [[arch_spielablauf_speicher#Reset und Grad]]).
- **Debug-Text:** `showText` zeigt eine kleine Zeile (Maßstab 1, höchstens 24 Zeichen,
  weiß auf Schwarz) unten rechts der Häufchen und unter dem Tierkasten, im Zimmer wie
  auf dem Ei-Bildschirm. Sie dient dazu, jeden Schritt am Gerät zu prüfen.

## Das Zimmer

`buildRoom` beschreibt die Szene in Zeichenreihenfolge (Hintergrund zuerst, das
Tier zuletzt). Die Lage ist als `constexpr` im Code festgelegt und über
`static_assert`s gegen die runden Ecken des Panels
([[spec_visu#Panel-Geometrie]]) und gegen Überlappung geprüft:

Häufchen zeigen das Wohnzimmer und das Krankenzimmer (`showsPoo`). Die grünen Plus-Zeichen
(`setHealing`) sind ein Platzhalter aus Scene-Rechtecken: fünf versetzte Spuren im Tierkasten, die
über dem Tier aufsteigen, in jedem Zimmer, nicht während eines Wegs und nicht, solange das Tier zur
Tür hinaus ist; solange sie laufen, fordert `nextTickMs` ihre Schritte an.

| Element | Bild (LUXEL) | Lage und Größe |
|---|---|---|
| Hintergrund | `RoomBackground` | (0, 0), ganzes Bild |
| Lampe | `LampOn` / `LampOff` | oben mittig, (124, 0), 32 × 64 |
| Fenster (animiert: Wolke, Sonnenglanz, Sterne) | `WindowSun` am Tag, `WindowMoon` in der Nacht | links in der oberen Hälfte, (24, 56), 64 × 64 |
| Sterne | `Star`, bis zu 4, nur in der Nacht | im Fenster, je Scheibe ein fester Versatz |
| Häufchen | `Poop`, 0 bis 2 | unten links, (8, 192) und (56, 192), je 40 × 40 |
| Tür | `Door`, `DoorOpen` oder `DoorNote` | rechts hinter dem Tier, (188, 24), 80 × 136 |
| Punkte des Sperrcodes | `CodeDot` / `CodeDotEmpty` auf einer abgedunkelten Platte | zwischen Fenster und Tür, Platte (88, 100), 100 × 36; nur mit `showMenu(Menu::Lock, …)` |
| Box | Rechteck und Text | waagerecht mittig; nur mit `showInfoBox` |
| Tier | `petInBox` | Kasten (96, 40), 176 × 160 (zwei Drittel der Bildhöhe), rechts von Fenster und Häufchen |
| Symbol | `Sym…` | oben rechts im Tier-Kasten, (236, 44), 32 × 32; nur, solange ein Symbol gesetzt ist |

Der Kasten überlappt weder Fenster (x 24 bis 87) noch Häufchen (x 8 bis 95);
die Lampe (y 0 bis 63) reicht in seine Oberkante, die Tür steht hinter dem Tier. Das Tier füllt den Kasten
von unten und überdeckt nur, was es braucht. Das Element-Limit von LUXEL
(`Scene::kMaxItems`, `dropped()` zählt Überläufe) wird vom Zimmer bei Weitem
nicht erreicht.

## Zimmer und Wege

Das Spiel kann das Tier für eine Aktion in ein eigenes Zimmer schicken (`setRoom`, [[spec_visu]]): Spielzimmer, Küche, Wohnzimmer, Abstellraum (Putzen), Bad, Krankenzimmer. Jedes Zimmer ist ein eigenes LUXEL-Bild (`RoomBackground` ist das Wohnzimmer), dessen Möbel in der Formliste stehen; es kostet kein RAM und im Flash nur die Formliste. Lampe, Fenster, Sonnenfleck, Sterne, Staub und Tür zeichnet `buildRoom` nur im Wohnzimmer, die Häufchen dort und im Krankenzimmer; die anderen Zimmer haben die Lampe im Bild. Die Nacht legt über jedes Zimmer eine Abdunklung; Wohnzimmer und Krankenzimmer sind bei ausgeschalteter Lampe dunkler.

Der Weg von Zimmer zu Zimmer ist eine kleine Ablaufsteuerung in `visu.cpp` (`Trip`: `Leave`, `Enter`, für die Tür `DoorOut`, `DoorIn`), die `tick` weiterschiebt, ohne dass das Spiel sie sieht: Das Tier geht mit seinem Gang aus dem Zimmer hinaus (nach rechts, wenn das neue Zimmer in der Reihenfolge des Enums `Room` weiter hinten liegt, sonst nach links), das Bild wechselt, wenn es ganz hinaus ist, und es kommt vom anderen Rand herein, bremst und bleibt an seinem Platz stehen. Sein Ort folgt der Strecke, die die Beine zurückgelegt haben (`Creature::groundOffset`), die Pfoten rutschen also nicht. Während des Wegs ist das Tier im Zustand „geht“; das mit `showPetImage` gesetzte Bild merkt sich `visu` und übernimmt es bei der Ankunft. Der Takt ist auf `kTripTickMs` begrenzt; der Raumwechsel ist ein einzelnes Vollbild, solange das Tier außerhalb des Bildschirms ist. Dauert ein Weg länger als `kRoomWalkMaxMs`, steht das Tier sofort am Ziel; `finishWalk` tut dasselbe auf Wunsch.

**Weg durch die Tür (Tagesbetreuung):** `setDoorNote` merkt sich, ob das Tier weg ist; `tick` startet im Wohnzimmer den Weg, sobald das Bild davon abweicht (aus einem anderen Zimmer geht das Tier zuerst ins Wohnzimmer; kommt es durch die Tür zurück, geht es danach in das Zimmer von `setRoom`). Hinaus läuft das Tier nach rechts, steigt dabei vom Boden auf die Höhe der Türschwelle, wird ab der halben Tiefe kleiner, falls es höher als die Öffnung ist, und wird am Türrahmen abgeschnitten (`Scene::pet`, `clipRight`); herein läuft es umgekehrt und bremst. Während des Wegs steht die Tür offen, danach hängt der Zettel bzw. ist sie zu.

## Minispiel-Ansichten

`showStage`, `showSplash` und `showStars` ([[spec_visu#Minispiel-Bildschirme]]) schalten in eigene
Ansichten, in denen nur die Uhr und die Akteure weiterlaufen, weder Tier noch Zimmer. Die Bühne
(`minigame::Stage`) wird ohne Zwischenkopie an ein statisches `luxel::ActorSet` gereicht: je Akteur
`set(id, Ding, Aktion, …)` mit den Namen aus `minigame::nameOf`, dazu Kulisse, Scroll und Bodenlinie;
`ActorSet` hält die Animationsuhr je `id`. Beim Wechsel in die Bühnen-Ansicht wird das `ActorSet`
geleert (neue Runde) und die Trefferbox-Anzeige wieder gesetzt. `buildStage` legt darüber die Anzeige
aus Herzen und Zeitbalken; ohne Kulisse zeichnet es Himmel und Boden selbst. Zwei `static_assert`s
binden die Grenze der Akteure (`Stage::kMaxActors` höchstens `ActorSet::kMax`) und die Bits für
„unverwundbar“ an LUXEL. Titelbild und Sterne kommen von `luxel::buildSplash` und `buildResult`.

## Takt

LUXEL kann sagen, wann es wieder etwas zu zeichnen gibt (`nextChangeMs`); `visu::nextTickMs()` gibt das
weiter (0 nach jedem `set…`/`show…`, sonst die Zeit bis zur nächsten Änderung, höchstens 250 ms). Der
**App-Timer** „frame“ (`src/app.cpp`, Scheduler [[spec_sched]]) folgt dem: Er ist
einmalig und stellt sich nach jedem Schritt mit `restart(g_frameTimer, visu::nextTickMs())`
neu (ein einmaliger Timer darf sich im eigenen Rückruf neu stellen, 0 ms läuft im nächsten
`run()`). Jede Stelle, die `visu::set…`/`show…`/`invalidate` ruft, ruft danach `kickFrame()`
(Frame-Timer auf 0 ms), damit der nächste Schritt sofort kommt statt erst nach der
gerade laufenden Wartezeit. Der Schritt misst die echte vergangene Zeit
seit dem letzten Lauf, behält den Rest unter einer Millisekunde und ruft
`visu::tick(dtMs)`. Die Bibliothek verlangt für `update` höchstens 256 ms je
Schritt; die Grenze von 250 ms in `nextTickMs()` hält sie ein.
Hat sich seit dem letzten Bild nichts geändert, sendet `tick` nichts und liefert
`false`. Der Timer zählt die gesendeten Bilder und die längste Dauer eines Takts
für die Sekundenzeile ([[arch_firmware_log]]). Solange das Display aus ist, hält
der Timer an; beim Wecken erzwingt `invalidate()` das ganze Bild
([[arch_spielablauf#Ruhezustand und Light Sleep]]). Während einer Runde eines Minispiels läuft
der App-Timer nicht: Die Runde ruft `tick` selbst, für die Bühne nur, wenn sich im Spiel etwas
bewegt hat ([[arch_minigame#Eine Runde]]).

## Speicher

Alles ist statisch, die Bibliothek benutzt keinen Heap. Die großen Objekte
(Szene, Tier, Zeichenfläche des Tiers) liegen im globalen
`State` von `visu.cpp`, nie auf dem Stack. Einziger Heap-Verbraucher der
Anzeige sind die beiden DMA-Streifenpuffer der Display-HAL
([[arch_display#DMA-Puffer]]). Die Heap-Werte der Sekundenzeile machen sichtbar,
ob der freie Heap über den Betrieb konstant bleibt.

## Plattform-Neutralität und Bauziele

`src/visu` und `libs/LUXEL` enthalten weder Arduino- noch IDF-Header, keinen Heap
und keine Ausnahmen. Die Bauziele:

| Ziel | Inhalt |
|---|---|
| `//libs/LUXEL` | `cc_library` mit allen `*.cpp` und Headern der Bibliothek, `-std=gnu++17`; baut für den ESP32 und als Abhängigkeit eines `host_cc_binary` für den PC ([[arch_build_libs#LUXEL]]) |
| `//src/visu` | `cc_library` mit `CORE_COPTS`, hängt an `//src/visu:image_id`, `//src/core/minigame:stage`, `//libs/LUXEL` und `//src/hal:panel` |
| `//src/visu:image_id` | `cc_library` für die flache Bild-ID (`image_id.h`, `.cpp`), **ohne** LUXEL-Abhängigkeit: der Spielkern (`//src/core/pet`) und die PC-Tests nutzen sie ([[spec_state_machine#Bild-ID und Übersetzer]]) |
| `//src/hal:panel` | nur Header (`panel.h`), plattformneutral |

Weil die Display-HAL die Ausgabe von LUXEL direkt implementiert, kennt `visu` die
HAL nicht: `app` übergibt `g_display` an `visu::init`.

## LUXEL aktualisieren

LUXEL wird direkt im Repo gepflegt: Der Grafik-Entwickler ändert die Dateien
selbst, auch die von Hand gepflegte `libs/LUXEL/BUILD.bazel`; einen Lieferweg
über Zip-Dateien gibt es nicht ([[decisions]]).

Nach einer Änderung an LUXEL muss `.\bz.ps1 build //...` grün bleiben;
Anpassungen der Anbindung gehören nach `src/visu/visu.cpp`.
