# LUXEL – API

Prozedurale Pixel-Art-Haustiere für ESP32: Hund, Katze, Hase, Fuchs und Eule, mit
Altersstufen, Zuständen, Animation und Kleidung, ohne Sprite-Sheets. Die Kreatur entsteht
auf einem **25×20-Raster** (bei Detail 2 bis 6 in einen feineren Puffer gerastert, s. [Detail der Tiere](#detail-der-tiere)); die **Szene** setzt daraus und aus Rechtecken, Text, Balken und
Bildern das ganze Bild zusammen und gibt es streifenweise aus.

- Reines C++17, keine Arduino-, TFT- oder SDK-Abhängigkeit, kein Heap, kein Gleitkomma.
- Speicher: `sizeof(Creature)` rund 3 KB, `PetCanvas` ca. 600 Byte mal Detail², `Scene` rund 4 KB (Detail 6: je 18 KB). Alles
  statisch anlegen.
- Ein `Creature`-Objekt ist nicht threadsicher; mehrere Objekte sind unabhängig.
- Alles liegt im Namespace `luxel`.

## Einbinden

Die Lib liegt in `LUXEL/` (Header) und den `.cpp` daneben; `examples/` enthält `usage.cpp`, `preview_scene.cpp` und `pet_blit.h`
(Beispiele, nicht Teil des Builds). Bazel: Abhängigkeit `//libs/LUXEL`, reines C++17 (`-std=gnu++17`).

Include: `#include <LUXEL/Scene.h>` (bringt Creature, DNA, Outfit, Zustände, Farben und
Bildkennungen mit).

## Szene: das ganze Bild

```cpp
static luxel::Scene scene;                        // 280x240
static luxel::Creature pet;
static luxel::PetCanvas petCanvas;                // je Kreatur eine

scene.begin(luxel::Color::Black, millis());       // Liste je Bild komplett beschreiben
scene.image(luxel::ImageId::RoomBackground, 0, 0);
scene.petInBox(pet, petCanvas, 150, 110, 112, 96);
scene.draw(output);                               // sendet nur Geändertes
```

### Ausgabe-Schnittstelle

Von `luxel::SceneOutput` ableiten:

| Methode | Aufgabe |
|---|---|
| `uint16_t* acquire()` | Freien Puffer für `kStripPixels` (280×20) Pixel liefern, z. B. DMA-fähig. Läuft die letzte Übertragung noch auf diesem Puffer: warten oder den zweiten liefern. `nullptr` bricht ab, das nächste `draw()` sendet alles. |
| `void window(x, y, w, h)` | Fenster setzen (`h` ≤ 20). |
| `void send(buffer, pixels)` | `w*h` Pixel senden. |

Die Pixel sind **RGB565 byte-getauscht** (High-Byte zuerst im Speicher).

```cpp
class Tft final : public luxel::SceneOutput {
  uint16_t* acquire() override { tft.dmaWait(); return buf; }
  void window(int x, int y, int w, int h) override { tft.setAddrWindow(x, y, w, h); }
  void send(uint16_t* b, int n) override { tft.pushPixelsDMA(b, n); }
  ...
};
```

### Elemente

Reihenfolge = Zeichenreihenfolge; spätere überdecken frühere.

| Aufruf | Element |
|---|---|
| `begin(farbe, nowMs)` | Hintergrundfarbe und neue Liste. |
| `rect(x, y, w, h, rand, füllung)` | Rand 1 px und Füllung; `Color::None` schaltet ab. |
| `text(x, y, utf8, faktor, fg, bg)` | 5×7-Schrift (Zelle 6×8), ASCII und `ÄÖÜäöüß`; `textWidth()`. |
| `bar(x, y, w, h, prozent, voll, leer, rand, marke1, marke2, zahl)` | Balken; Marken in Prozent (−1 = keine), `zahl` = „NN%“ zentriert. |
| `image(id, x, y)` / `imagePhase(id, x, y, phase)` | Bild in Tabellengröße; Phase aus `nowMs` bzw. fest. |
| `pet(kreatur, canvas, x, y, faktor, schatten, clipRechts)` | Kreatur, Puffergröße (25·Detail × 20·Detail) mal `faktor`, Ursprung oben links. Ruft `render()` selbst. Mit `clipRechts` (Standard `Scene::kNoClip`) endet die Kreatur an dieser x-Koordinate, z. B. an einem Türrahmen. |
| `petInBox(kreatur, canvas, x, y, w, h, schatten)` | Größter ganzzahliger Faktor, der in den Kasten passt, unten bündig (z. B. 96×96). |
| `shade(x, y, w, h, farbe, alpha, alphaUnten = -1)` | Durchscheinende Fläche (alpha 0..255); mit `alphaUnten` blendet sie senkrecht von `alpha` (oben) nach `alphaUnten` aus: Dämmerung, Nebel, Vignette. |
| `glow(mx, my, rx, ry, farbe, alpha)` | Weicher Fleck (Ellipse, zum Rand hin ausblendend, gerastert): helle Farbe = Lichtkegel, dunkle = weicher Schatten. |
| `particles(system)` | Teilchen (`ParticleSystem`, siehe unten) in ihrem aktuellen Stand; das System muss bis `draw()` gültig bleiben. |

16 Farben `Color`: `Black, White, DarkGray, LightGray, Red, DarkRed, Orange, Yellow, Green,
DarkGreen, Blue, DarkBlue, LightBlue, Purple, Brown, Pink`; `color565()`, `colorName()`.
Höchstens `kMaxItems` = 64 Elemente und 768 Byte Text; `dropped()` zählt, was nicht passte.

### Weiche Effekte

- **Bodenschatten der Kreatur:** `pet()`/`petInBox()` blenden den Bodenschatten (Standard `Black`) mit festem Alpha über den Boden,
  am Rand halb so stark. `Color::None` schaltet ihn ab.
- **Teilchen** (`LUXEL/Particles.h`): feste Menge von 32, ganzzahlige Bewegung, eigener PCG32 (gleiche Aufrufe und Zeitschritte
  ergeben auf ESP32 und PC dasselbe Bild), kein Heap. Arten `Sparkle, Heart, Bubble, Dust, Snow, Rain, Plus` (grünes Plus 16 bzw. 19 px: Medizin wirkt).
  `burst(art, x, y, anzahl)` einmalig, `emit(art, x, y, w, h, proSekunde)` ein dauernder Erzeuger (0 stoppt ihn). `emitSlow(art, x, y, w, h, alleMs)` ist ein zweiter, davon unabhängiger Erzeuger für seltene Teilchen (das erste sofort,
  0 ms stoppt ihn), etwa `emitSlow(ParticleKind::Plus, 100, 60, 160, 110, 1500)` neben den Seifenblasen; bei 1,5 s schweben 4 bis 6 Kreuze. Solange er läuft, bleiben ihm `kSlowReserve` = 6 Plätze frei. `update(dtMs)`
  einmal je Bild, `clear()`. Solange Teilchen leben oder der Erzeuger läuft, meldet `nextChangeMs()` `Creature::kAnimFrameMs`;
  neu gezeichnet wird nur das Rechteck um die Teilchen.
- **Anzeigeprofil:** `setDisplayProfile({mittelton, sättigung})` (`LUXEL/Blend.h`) gleicht Gamma und Sättigung des Panels an;
  `mittelton` > 0 dunkelt die Mitteltöne ab (−64..64), `sättigung` 128 = unverändert (Standard, ändert keine Farbe). Wirkt auf alles,
  auch auf die Paletten der Kreatur. Die ST7789-Gamma-Register gehören zur Display-HAL.
- **Alpha-Mischung** (`blend565`, `blendWire`): SWAR-Mischung zweier RGB565-Werte, Fehler höchstens 1 Stufe je Kanal.

### Teil-Updates und Takt

`draw()` vergleicht mit dem letzten Bild, vom Tier und von den Partikeln nur das, was sich
geändert hat. Rechtecke werden zusammengefasst, wenn sie sich überlappen oder nah beieinander
liegen, bei mehr als 32 die zwei günstigsten. `invalidate()` erzwingt das Vollbild.

`figure(x, y, w, h, fn, p0, p1, scale)` zeichnet Formen (`Art.h`), die `fn` erst beim Zeichnen
erzeugt (höchstens `kFigureShapes` = 48): bewegliche Figuren ohne Bitmap und ohne Puffer. `fn`
muss rein sein, denn die Szene vergleicht nur die Parameter.

`nextChangeMs()` nennt die Zeit bis zur nächsten Änderung durch Animationen
(`Creature::kNeverMs`: keine). Zustände und Bilder wechseln in Phasen (einige je Sekunde);
im Zustand `Normal` atmet und blinzelt die Kreatur fließend und meldet 66 ms. Wer länger
wartet, sieht nur seltenere Bilder; `update(dt)` höchstens 256 ms groß halten, sonst
läuft die Animation langsamer. Spielereignisse (Werte, Menüs) weckt die Firmware selbst.

`stats()`: Anzahl Bilder, Rechtecke, Pixel und mit `setClock(micros)` letzter und längster
Bildaufbau.

### Bilder

Alle Kennungen stehen mit Name, Größe, Phasen und Bildrate in `LUXEL/Assets.h`
(`ImageId`, `imageInfo()`): Zimmer (das Wohnzimmer `RoomBackground` und je Aktion ein eigenes: `RoomKitchen`, `RoomBathroom`, `RoomSickroom`, `RoomPlayroom`, `RoomUtility`, alle 280×240 mit Möbeln und eigener Lampe im Bild; ihre Formlisten stehen in `ArtRooms.inc`), Symbole 32×32, Menü-Icons 144×144 (`MenuPlay` … `MenuBack`, die Untermenüs `FoodFish`, `FoodOwlFish`, `FoodBone`, `FoodCake`, `AnswerYes`, `AnswerNo`; `MenuSelect` = Eckklammern des Auswahlrahmens), Tür 80×136 (`Door`, `DoorNote` mit Zettel, `DoorOpen`), Punkte des Sperrcodes 24×24 (`CodeDot`, `CodeDotEmpty`), Schwierigkeitsgrade als Medaillon 144×144 mit 1 bis 4 Punkten (`DiffEasy` Keimling, `DiffNormal` Pfote, `DiffHard` Flamme, `DiffUltra` Krone) und klein 24×24 (`Diff…Small`), Tasten des Reset-Screens 48×48 (`KeyIdle`, `KeyHold`, der Buchstabe ist Text darüber), übrige Icons 48×48, Vollbilder. Die Fenster (`WindowSun`, `WindowMoon`) sind mit 3 Phasen bei 2 Bildern/s animiert (Wolke, Sonnenglanz, funkelnde Sterne); die Lampe steht still. `HealPlus` (24×24) ist das stehende grüne Plus der Statusanzeige. Im Krankenzimmer ist die Lampe im Bild aus; die
brennende Lampe ist `SickLampOn` (80×32) an der Stelle (100, 0) darüber. Alle
werden **prozedural** gezeichnet (kurze Formlisten, keine Bitmaps im Flash); Flächen ohne
Form bleiben durchsichtig. Die Vollbilder enthalten keinen Text, den legt das Spiel mit
`text()` darüber.

**Formlisten** (`Art.h`): `ArtShape` hat neben Form, Farbe und Geometrie ein Effektbyte `fx` und eine zweite Farbe `color2`.
`fx` = Modus (obere 4 Bit: `afx::Solid`, `GradV`/`GradH` = Verlauf von `color` nach `color2`, gerastert, `FadeDown/Up/Right/Left` =
Alpha-Rampe) plus Alpha (untere 4 Bit, `afx::Alpha(n)`, 15 = deckend). Die Bildpalette hat 64 Farben: 0..15 = `Color`, 16..63 =
Zusatztöne (`ac::`: Holz, Himmel, Metall, Lichter, Schatten, Fliesen …). Die Zimmer-Bilder nutzen ein Raster von 140×120 (Wand bis y 75, Sockel 75..80, Boden 80..120; das Tier steht auf Höhe y 99, seine Pfoten liegen auf dem Teppich in der Mitte, rechts der Möbel).

### Prüfbilder und PC-Vorschau

`buildTestScreen(scene, now)` und `buildGallery(scene, seite, now)`
(`galleryPageCount()`), danach nur `draw()`. `examples/preview_scene.cpp` rendert Szenen am
PC in Bilddateien: `g++ -std=gnu++17 -ILUXEL examples/preview_scene.cpp LUXEL/*.cpp`.

## Spielfiguren und Dinge: ActorSet

Für Minispiele (`LUXEL/Actors.h`): Das Spiel sagt mit **Namen**, was da ist, wo es ist und was es tut (`"Stone"`, `"Fall"`);
LUXEL sucht die Grafik. Gibt es keine, erscheint ein Kasten mit dem Namen. So ist ein Spiel spielbar, bevor etwas gezeichnet ist.

```cpp
static luxel::ActorSet actors;                       // unter 512 Byte, kein Heap

scene.begin(luxel::Color::Black, millis());          // bleibt Sache des Aufrufers
actors.begin("Meadow", scroll, 192);                 // Kulisse, gescrollte Pixel, Bodenlinie
actors.set(1, "Stone", "Fall", fortschritt, 0, box); // jedes Ding des Bildes, in Zeichenreihenfolge
actors.update(dtMs);
actors.build(scene);                                 // Kulisse, Schatten, dann die Dinge
luxel::buildHud(scene, 2, 2, 80);                    // Herzen und Zeitbalken obenauf
scene.draw(output);
```

| Aufruf | Wirkung |
|---|---|
| `begin(kulisse, scroll, bodenY)` | Neues Bild; `nullptr` = keine Kulisse. |
| `set(id, ding, aktion, fortschritt, flags, box)` | Ein Ding des Bildes; `box` ist die Trefferbox und darf außerhalb liegen. Die `id` bleibt gleich, solange es das Ding gibt. |
| `update(dtMs)` | Uhren weiterstellen; nicht gemeldete `id` werden frei. Neues Ding oder neue Aktion: `actionMs` = 0. |
| `build(scene)` | Elemente an die Szene anhängen. |
| `dropped()` / `clear()` | Dinge über `kMax` = 12 / alles vergessen. |
| `setShowBoxes(an)` | Trefferboxen als rote Rahmen darüberlegen (passt das Bild zur Box?). |
| `buildSplash(scene, name)` | Splash-Bild eines Spiels, ganzes Bild. |
| `buildHud(scene, herzen, maxHerzen, zeitProzent)` | Bis zu 5 Herzen oben links, Zeitbalken oben rechts (< 0: keiner). |
| `buildResult(scene, sterne, ms)` | Ergebnis ohne Text, ganzes Bild: 0..3 Sterne; `ms` seit dem Erscheinen (vollständig nach etwa 1,4 s). |
| `actorGalleryPageCount()`, `buildActorGallery(scene, seite, ms)` | Katalogseiten: jedes Ding mit jeder Aktion, ohne Spiel. |
| `hasThing(name)`, `hasBackdrop(name)`, `hasSplash(name)` | Ob es dafür schon eine Grafik gibt (offene Lieferungen auflisten). |

Die Namen sind Zeiger auf feste Texte: Sie werden nicht kopiert und mit denen des nächsten Bildes verglichen.

**Vorhandene Grafiken** (`ActorArt.cpp`): `Runner` (`Run`, `Jump`, `Land`, `Duck`, `Brake`, `CatchUp`, `Hit`, `Win`,
`Lose`, Flag `Invulnerable`), `Crate` (`Idle`), `Bird` (`Fly`), `Stone` (`Announce`, `Fall`, `Shatter`), Kulisse `Meadow`,
Splash `ObstacleRun`. Die Beine laufen mit `scroll`, `Jump` und `Land` mit `progress`.

Weltraum-Shooter (`SpaceArt.cpp`): `Ship` (`Fly`, `Hit`, `Win`, `Lose`, Flag `Invulnerable`), `Flyer`, `Wobbler`, `Rock` (`Fly`, `Burst`),
`Gunner` (`Fly`, `Shoot`, `Burst`), `ExtraShot`, `ExtraBomb`, `ExtraHeart` (`Fly`), `Boss` (`Fly`, `Announce`, `Shoot`, `Hit`, `Burst`; über der
Box ist nichts, dort sitzt der Energiebalken), `Blast` (`Fly`), Kulisse `Space` (ohne Boden und Schatten; 8 Elemente, 5 Sterne ziehen mit
`scroll`/3), Splash `SpaceShooter`.

**Rückfall:** Ding = Kasten in der Größe der `box` mit zentriertem Namen (zwei Elemente; mit `kActorInvulnerable` blinkt er;
ganz außerhalb des Bildes: nichts). Kulisse = Himmel und Boden einfarbig, Name oben. Splash = einfarbiges Bild, Name groß.

**Grafik ergänzen:** in `ActorArt.cpp` die Zeichen- und die Schattenfunktion schreiben und in `Actors.cpp` eine Zeile in
die Tabelle setzen (`kThings` mit den Aktionen und Boxgrößen für die Galerie, `kBackdrops`, `kSplashes`), vor den Endeintrag:

```cpp
{"Stone", art::drawStone, art::shadowStone, kStoneActions, 3},
```

Die Funktion bekommt `Actor` (`id`, `thing`, `action`, `progress` 0..255, `flags`, `box`, `actionMs`) und `ActorStage`
(`scroll`, `ms`, `groundY`; in der Galerie `groundY` < 0). Kennt sie eine Aktion nicht, zeichnet sie die Grundhaltung, nie
nichts. Staub und Splitter sind Formen aus Aktion und Zeit, ohne Zustand. Eigene Animationen wecken `nextChangeMs()` nicht:
Wer Actors nutzt, zeichnet jedes Bild.

## Altersstufen und Zustände

`setStage(LifeStage)`: `Egg, Baby, Child, Teen, Adult` (Standard), `Senior`. Die DNA bleibt
gleich; Stufe, Zustand und Outfit sind Spielstand und selbst zu speichern.

`setState(PetState)` beginnt bei Phase 0. `setAnimation()` und `setMovementSpeed()` führen
zurück zu `Normal` und damit zum Laufen.

| Zustand | Verlauf |
|---|---|
| `Normal` | Animation (Idle, Walk, …) |
| `Lying`, `Sick`, `Tired` (gähnt), `Bored`, `Hungry`, `Sleeping` (Zzz), `Happy`, `Bathing`, `Eating` | Schleife |
| `FallingAsleep`, `WakingUp`, `TakingPill`, `Evolving` | 3 Phasen, einmal |
| `HeadShake` | 4 Phasen, einmal |
| `Hatching` | 3 Phasen, einmal (Stufe `Egg`) |
| `Dead` | stehendes Bild |
| `Dirty` | Schleife: schmutziger Farbton, Dreckflecken, Gestank und Fliegen |
| `Ghost` | Schleife: Geist (Stufe `Senior`), blass, schwebt, der untere Körper löst sich gerastert auf |
| `Ascending` / `Angel` | Flug 3 Phasen / schwebt |

- `stateFinished()`: einmaliger Zustand ist durch (letzte Phase bleibt stehen).
- `setFood(Food::Fish | Bone | Cake | OwlFish)`: Futter für `Eating` und `Hungry`. Vögel haben den Napf neben sich, nicht vor dem Schnabel.
- Ei (Stufe `Egg`): `Normal` = steht (Auswahl), `Lying` = wackelt, `Hatching` = schlüpft.
  Andere Zustände zeigen beim Ei das stehende Ei bzw. ihre Palette.
- Verwandlung: `setState(Evolving)`, bei `stateFinished()` `setStage()` und `setState(Normal)`.
- `getBounds()` beschreibt die Haltung `Normal`; Beiwerk kann darüber hinausragen.

## Schnellstart ohne Szene (nur die Kreatur)

`examples/pet_blit.h` mit ins Projekt nehmen.

```cpp
#include <LUXEL/Creature.h>
#include <TFT_eSPI.h>
#include "pet_blit.h"

static TFT_eSPI tft;
static luxel::Creature pet;
static luxel::PetCanvas canvas;
static uint16_t line[luxel::PetCanvas::kWidth * luxel::kPetDefaultScale];  // x8 -> 200x160
static uint32_t last;

void setup() {
  tft.init();
  tft.fillScreen(TFT_BLACK);
  pet.generate(luxel::SpeciesId::Cat, 1234);
  pet.equip(luxel::generateOutfit(7));
  last = millis();
}

void loop() {
  const uint32_t now = millis();
  pet.update(now - last);
  last = now;
  pet.render(canvas);

  const luxel::PetRect full{0, 0, luxel::PetCanvas::kWidth, luxel::PetCanvas::kHeight};
  const int s = luxel::kPetDefaultScale;
  tft.startWrite();
  tft.setAddrWindow(20, 40, full.w * s, full.h * s);
  petblit::blit(canvas, full, s, line,
                [](int, int y) -> uint16_t { return y < 18 ? 0xCEFD : 0x8DAB; },  // Himmel, Gras
                [](uint16_t* l, int n) { tft.pushColors(l, n, true); });
  tft.endWrite();
  delay(50);
}
```

## Creature

| Aufruf | Wirkung |
|---|---|
| `generate(SpeciesId, seed)` | Neues Tier aus einem Seed (deterministisch). |
| `setDNA(dna)` / `getDNA()` | Gespeichertes Genom setzen (wird validiert) bzw. lesen. |
| `update(dtMs)` | Animationsuhr weiterstellen (feste 16-ms-Schritte, höchstens 256 ms je Aufruf; Rückstand verfällt). |
| `render(canvas)` | Aktuelle Pose zeichnen; überschreibt Pixel und Palette. |
| `setAnimation(id, fadeMs = 300)` | `None` (Rest-Pose), `Idle`, `Walk`, `Run`, `Hop`. Fehlt einer Art die Gangart, nimmt sie ihre schnelle. |
| `animation()` | Laufender Zustand. |
| `setMovementSpeed(v)` | Zieltempo in Q8.8 px/s des 25×20-Rasters (logische Pixel), 0 = anhalten. Die Gangart folgt dem Tempo mit weichen Übergängen. |
| `animator().gaitCruise(id)` / `gaitMaxSpeed(id)` | Passende Reise- und Höchsttempi dieses Tiers. |
| `groundOffset()` | Zurückgelegte Strecke (Q8.8). Das Tier läuft auf der Stelle: den Hintergrund bei Weltkoordinate `x + (groundOffset() >> 8)` zeichnen. |
| `setFacing(Facing::Right / Left)` | Blickrichtung (spiegelt sofort). |
| `setPosition(x, y)` | Ankerpunkt = Boden unter dem Tier, Q8.8. Standard 12,5 / 18 px; bei anderer Position kann der Rand abgeschnitten werden. |
| `equip(outfit)` / `outfit()` | Kleidung, siehe unten. Die Animation läuft weiter. |
| `getBounds()` | Rechteck, das das Tier in allen Posen belegt (für Teil-Updates). |
| `setEmotion(..)`, `setEmotionIntensity(0..255)` | Platzhalter, wirkt nur leicht auf Schwanz und Atmen. |

Nur `generate` und `setDNA` sind teuer (Anatomie und Hüllen-Prüfung): beim Wechsel des
Tiers aufrufen, nicht je Frame.

## Detail der Tiere

Die Kreatur wird auf einem Raster von 25×20 „logischen Pixeln“ gebaut (Körper, Animation,
Gang-Anpassung; Längen, Tempo und `setPosition` sind in dieser Einheit) und erst beim
Zeichnen in den Puffer gerastert, der `PetCanvas::kDetail` mal feiner ist. Das Detail ist
eine Einstellung beim Build, `LUXEL_PET_DETAIL` = 1 bis 6:

| Detail | Puffer | Look |
|---|---|---|
| 1 | 25×20 | grob, schnellster Weg; ohne die Einstellung gilt 1 |
| 2 | 50×40 | Standard im Projekt; Augen, Nase, Zunge und Effekte eigens gezeichnet |
| 3 | 75×60 | wie 2; Augen, Nase und Zunge eigens gezeichnet (rund, mit Rand), die Effekte (Zzz, Herzen …) sind die vergrößerten von Detail 1 |
| 4 | 100×80 | sehr fein: Augen, Nase und Zunge aus der Zeichnung von Detail 3 umgerechnet, Effekte die von Detail 2 mal 2; Kantenglättung |
| 5 | 125×100 | wie 4 (Effekte wie Detail 1 mal 5) |
| 6 | 150×120 | wie 4, Effekte von Detail 2 mal 3; füllt den Kasten bei Faktor 1 |

- Bazel: `--//libs/LUXEL:pet_detail=1` bis `=6` (`pet_detail.bzl`, Standard 2); sonst
  `-DLUXEL_PET_DETAIL=<n>` für **alle** Dateien, die `LUXEL/PetCanvas.h` einbinden.
- Zeichenzeit, `PetCanvas` und `Creature` wachsen etwa mit Detail²; Form, Gang und
  Animation bleiben gleich. Rumpf und Beine bewegen sich weiter in Schritten des
  logischen Rasters.
- `getBounds()` und alle Pixelangaben von `PetCanvas` zählen in Puffer-Pixeln;
  `kPetDefaultScale` = 8 / Detail. `petInBox` wählt den größten ganzzahligen Faktor, ein
  höheres Detail zeigt das Tier daher bei gleichem Kasten etwas kleiner.

## Sekundärbewegung und Licht

- **Nachschwingen** (Kanal `Follow` des Animators): Schwanz, Flügel (Eule) und der Körper federn. Der Schwanz schwingt dem Kopf und der
  Rumpfbeschleunigung nach, dazu gelegentliches Zucken; beim Anlaufen und Bremsen staucht und streckt sich der Körper um höchstens
  0,7 logische Pixel. Alles ist gedämpft (Federn mit eigener Konstante, deterministisch) und fügt sich in die Gelenkgrenzen ein.
- **Licht und Kontur** (`Creature::lightingPass`, nach der Außenkontur): Die Kontur zum Zweitfell hin wird weicher
  (`kPalOutlineSecondary`), ab Detail 2 bekommen die oberen und linken Kanten ein Randlicht und innere Linien werfen einen leichten Schatten auf
  die Fläche darunter. Es ändern sich nur die Fell-Töne 2..7. Mit `-DLUXEL_NO_LIGHTING_PASS` aus (zum Vergleichen und für Tests).

**Sehr feine Details (4 bis 6)** zeichnen das Tier bei Faktor 1 (`kPetDefaultScale` = max(1, 8 / Detail)): Detail 6 liefert
dasselbe Bild wie Detail 2 mal 3, nur dreimal feiner; Detail 4 und 5 sind kleiner (100 bzw. 125 Pixel breit statt 150), weil
der Kasten der Anzeige nur ganzzahlige Faktoren zulässt. Dazu kommt die **Kantenglättung** `Scene::setPetAntialiasing(bool)` (an
im Standard, wirkt nur bei höchstens 2 Bildschirmpixeln je Pufferpixel, also ab Detail 3): Eckpixel der Silhouette werden
durchscheinend über den Hintergrund gelegt, leere Pixel an einer Ecke nehmen etwas von der Kontur an; gerade Kanten bleiben scharf.
Das ist eine Bildschirm-Glättung aus den Nachbarpixeln, keine echte Teilpixel-Deckung des Rasterers (der Puffer hat keine Alpha-Ebene).

- Speicher: `PetCanvas` und der Arbeitspuffer von `Creature` je Detail² mal ca. 500 Byte (Detail 6: je 18 KB), dazu ein gemeinsamer
  Messpuffer beim Erzeugen eines Tiers (Detail 6: 18 KB, statisch): rund 48 KB mehr statisches RAM als bei Detail 2.
- Zeit: die Rasterung wächst mit der Pixelzahl (PC: Detail 6 etwa das Siebenfache von Detail 2). Die Nachbarpass-Schleifen
  (Kontur, Licht, Innenlinien) laufen nur über das Rechteck, in dem etwas gezeichnet ist. Auf dem Gerät `max_frame_us` prüfen.

## Puffer und Ausgabe

`PetCanvas::pixels[y * PetCanvas::kWidth + x]` ist ein Index in `palette[48]` (RGB565, nicht getauscht):

- `0` = transparent: hier zeichnet der Aufrufer seinen Hintergrund.
- `kPalGroundShadow` (13) = Bodenschatten; der Eintrag darf nach `render()` an den eigenen
  Boden angepasst werden.
- 1–15 Tier, 16–31 Kleidung, 32–47 Beiwerk der Zustände und Ei.

Teil-Update: Steht das Tier (`groundOffset()` unverändert), genügt es, `getBounds()` zu
übertragen. Nach `generate`, `setDNA`, `equip`, `setFacing` und `setPosition` einmal das
ganze Bild senden.

## DNA und Speichern

| Aufruf | Wirkung |
|---|---|
| `generateDNA(species, seed)` | Gültiges Genom. |
| `mutateDNA(dna, seed)` | Leicht abgewandelte Kopie (1–3 Gene), z. B. für Nachwuchs. |
| `validateDNA(dna)` | Repariert ungültige Felder; Rückgabe = Anzahl. |
| `serializeDNA` / `deserializeDNA` | `kDnaSerializedSize` = 26 Byte mit CRC-8. |

Zum Speichern (z. B. `Preferences`) immer die **DNA-Bytes** ablegen, nicht nur den Seed:
Nach einem Lib-Update kann derselbe Seed ein anderes Tier ergeben. `deserializeDNA`
lehnt Daten einer anderen `kDnaVersion` und falsche Prüfsummen ab.

## Kleidung (Outfit)

`Outfit` hat je Slot ein Teil. `set(slot, typ, farbeA, farbeB, muster, groesse)`,
`clear(slot)`, `empty()`; `equip(luxel::Outfit{})` legt alles ab.

| `OutfitSlot` | Typen (`static_cast<uint8_t>(...)`) |
|---|---|
| `Top` | `TopItem::Shirt`, `Sweater` |
| `Neck` | `NeckItem::Collar`, `Scarf`, `Bow` |
| `Head` | `HeadItem::Cap`, `Beanie`, `PartyHat` |
| `Face` | `FaceItem::Glasses` |
| `Back` | `BackItem::Backpack` |

- Farben `ClothColor`: `Red, Blue, Green, Yellow, Purple, Pink, Black, White`.
- Muster `ClothPattern`: `Solid, Stripes, Checker, Dots` (Muster in Farbe B).
- Größe 0–255, 128 = normal.
- `generateOutfit(seed)` würfelt ein Outfit (kann auch leer sein).
- `serializeOutfit` / `deserializeOutfit`: `kOutfitSerializedSize` = 17 Byte, getrennt von
  der DNA.

Auf 25×20 Pixeln wirken ein bis zwei Teile am besten.

## Arten

`SpeciesId`: `Dog, Cat, Rabbit, Fox, Owl`; `SpeciesId::Count` für Schleifen.
`speciesDef(id).name` (Header `LUXEL/Species.h`) liefert den englischen Kurznamen.
Hase und Eule bewegen sich schnell hüpfend (`Hop`), die anderen rennend (`Run`).

## Grenzen

- Kein Verhalten (Hunger, Stimmung): nur Darstellung und Animation.
- Die Laufzeit auf dem ESP32 ist noch nicht gemessen (`stats()` liefert sie im Gerät).
- Zustände und Stufen sind bewusst schlicht: 25×20 Pixel, wenige Phasen.
- Keine Wende-Animation: `setFacing` spiegelt sofort.
