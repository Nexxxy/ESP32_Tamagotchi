# Minispiele: Konzept und Aufteilung zwischen Core- und Grafik-Team

Stand 23.12.2026 · Branch `feature/poc7_minigames` · **Vorschlag des Core-Teams, bitte reviewen**

## Kurz gesagt

„Spielen“ startet künftig ein echtes Minispiel. Das erste ist ein Hindernislauf. Wir schlagen diese Aufteilung vor:

- **Der Core sagt, was da ist, wo es ist und was es gerade tut:** „Stein, fällt, 40 %, an dieser Stelle.“
- **LUXEL weiß, wie das aussieht und sich bewegt:** wie sich der Stein dreht, wie er zerbricht, wie es dabei staubt.

Das ist dasselbe Prinzip wie beim Tier: Der Core meldet `CAT_BABY_HUNGRY`, LUXEL zeichnet eine hungrige Babykatze und kennt keine Hungerregel.

**Fehlt eine Grafik noch, zeichnet LUXEL einen Kasten mit dem Namen darin.** So können wir neue Ideen sofort einbauen und spielen, und eure Grafik kommt nach, wann es euch passt.

**Von euch brauchen wir** Antworten auf die sieben Fragen im Abschnitt [Was wir von euch wissen wollen](#was-wir-von-euch-wissen-wollen). Aller Code hier ist Pseudocode. Außer dem Platzhalter-Bild und seiner Messung ist noch nichts davon gebaut.

## Das erste Spiel: Hindernislauf

Eine Figur läuft von selbst, der Boden zieht nach links durch. Eine Runde dauert höchstens 40 s.

| Taste | Wirkung |
|---|---|
| L | springen, über Hindernisse am Boden |
| R halten | ducken, unter Hindernissen in Kopfhöhe durch |
| M halten | bremsen: Die Figur fällt nach links zurück und weicht so Fallendem aus. Loslassen bringt sie zurück in die Mitte |

- Die Hindernisse kommen in Stufen dazu: erst niedrige, nach etwa 10 s hohe, nach etwa 20 s fallende.
- Die Figur hat zwei Herzen. Nach dem ersten Treffer ist sie kurz unverwundbar, der zweite beendet die Runde.
- Der Erfolg ist die überstandene Zeit: 40 s sind 100 %.
- Alle spielen mit derselben Figur, unabhängig von Tierart und Alter.

Ablauf drumherum: Das Tier läuft ins Spielzimmer → 3 s Splash-Bild des Spiels → Runde → ein bis drei Sterne → das Tier freut sich und läuft heim. Splash und Sterne kommen **ohne Text** aus, weil nicht alle Kinder schon lesen können.

Weitere Minispiele sollen folgen. Die Aufteilung muss deshalb für alle passen, nicht nur für dieses.

## Wer entscheidet was

| Frage | Core | Grafik |
|---|:---:|:---:|
| Was erscheint, wann, wo und wie schnell? | ✔ | |
| Wie groß ist die Trefferbox, was zählt als Treffer? | ✔ | |
| Wann, wo und wie lange wird vor etwas gewarnt? | ✔ | |
| Ist es ein Stein oder ein Ast? | ✔ | |
| Wie sieht der Stein aus, wie dreht er sich, wie zerbricht er? | | ✔ |
| Wie läuft, springt, duckt und landet die Figur, staubt es dabei? | | ✔ |
| Wie sieht eine Warnung aus (Schatten, Wackeln, Glitzern)? | | ✔ |
| Wie sehen Kulisse, Splash, Herzen und Sterne aus? | | ✔ |

Ideen sind in beide Richtungen willkommen. Passt ein Ast besser als ein Stein, sagt es uns: Im Core ist das eine kleine Änderung.

## Aufbau

```mermaid
flowchart LR
    Keys["Tasten"] --> Game["Minispiel<br/>(Regeln)"]
    Game -->|"Stage: was ist wo und tut was"| Visu["src/visu<br/>(Weitergabe)"]
    Visu -->|"Name, Aktion, Fortschritt, Box"| Luxel["LUXEL-Katalog<br/>(Aussehen, Animation)"]
    Luxel --> Scene["luxel::Scene"] --> Display["Display"]
    Game -->|"Erfolg 0–100 %"| Core["Spielkern (Tier)"]
```

| Ort | Inhalt | Gehört |
|---|---|---|
| `src/minigames/<spiel>/` | Regeln eines Spiels, kennt weder LUXEL noch das Tier | Core |
| `src/core/minigame/` | gemeinsame Schnittstelle, `Stage`, Ablauf einer Runde | Core |
| `src/visu/` | reicht `Stage` an LUXEL weiter, einmal für alle Spiele | Core |
| `libs/LUXEL/` | Katalog der Figuren, Dinge und Kulissen, Kasten für Fehlendes | Grafik |

LUXEL erfährt nie, welches Spiel läuft. Es gibt auch keinen Rückweg: Die Grafik beeinflusst das Spiel nicht. So liefert derselbe Startwert mit denselben Tasten immer dasselbe Ergebnis, auch ohne Bild.

## Pseudocode

### 1. Core: Das Spiel beschreibt seine Bühne

```cpp
void ObstacleRun::describe(Stage& st) const {
    st.backdrop(Backdrop::Meadow, scroll);          // scroll: pixels moved to the left so far
    st.ground(192);                                 // y of the ground line
    for (const Obstacle& o : obstacles) {
        st.actor(o.id, o.thing, o.action, o.progress, o.box);
    }                                               // e.g. Thing::Stone, Action::Fall, 40 %, box
    st.actor(kRunnerId, Thing::Runner, runnerAction, runnerProgress, runnerBox, runnerFlags);
    st.hearts(hearts, 2);
    st.timeBar(timeLeftPercent);
}
```

Ein Eintrag der Bühne:

```cpp
struct Actor {
    uint8_t id;         // stays the same while the thing exists
    Thing   thing;      // Runner, Crate, Bird, Stone ...
    Action  action;     // Run, Jump, Duck ... / Announce, Fall, Shatter
    uint8_t progress;   // 0..255: how far the action is
    uint8_t flags;      // Invulnerable
    Rect    box;        // hit box in screen pixels, may lie outside the screen
};
```

### 2. visu: eine Weitergabe für alle Spiele

```cpp
void buildStage(luxel::Scene& scene, const Stage& st, uint32_t dtMs) {
    actors.begin(nameOf(st.backdrop), st.scroll, st.groundY);
    for (const Actor& a : st.actors) {              // by name: "Stone", "Fall"
        actors.set(a.id, nameOf(a.thing), nameOf(a.action), a.progress, a.flags, a.box);
    }
    actors.update(dtMs);
    actors.build(scene);
    drawHud(scene, st);                             // hearts and time bar, on top
}
```

Hier steht bewusst keine Liste, welche Grafiken es schon gibt. Das weiß nur LUXEL.

### 3. LUXEL: der Katalog

So könnte es aussehen. Den inneren Aufbau entscheidet ihr.

```cpp
struct Slot { uint8_t id; const ThingDef* def; const char* name; /* action, box, your state */ };

class ActorSet {                                    // one static instance, no heap
    Slot slots[12];
    ParticleSystem fx;
public:
    void begin(const char* backdrop, uint32_t scroll, int groundY);
    void set(uint8_t id, const char* thing, const char* action, uint8_t progress, uint8_t flags, Rect box);
    void update(uint32_t dtMs);                     // your animation clock; ids no longer set are gone
    void build(Scene& scene);                       // backdrop, shadows, things, particles
};

void ActorSet::set(...) {
    if (isNew(id)) slot.def = findThing(thing);     // looked up once per thing; nullptr = no graphic yet
    ...
}

void ActorSet::build(Scene& scene) {
    for (const Slot& s : slots) {
        if (s.def == nullptr) drawMissing(scene, s);
        else                  s.def->draw(scene, s);
    }
}

void drawMissing(Scene& scene, const Slot& s) {     // box with the centered name
    scene.rect(s.box, Color::White, Color::DarkGray);
    scene.text(centered(s.box, s.name), s.name, 1, Color::White, Color::Black);
}

void drawStone(Scene& scene, const Slot& s) {       // added later: from now on the box is gone
    switch (s.action) {
        case Action::Announce: growingShadow(s);  break;
        case Action::Fall:     spinningStone(s);  break;
        case Action::Shatter:  pieces(s);         break;
    }
}
```

### 4. Die Schleife

```cpp
while (running) {
    while (stepDue()) running = game.step(keys());  // fixed step of 20 ms
    game.describe(stage);
    buildStage(scene, stage, dtMs);
    scene.draw(output);                             // sends only what changed
}
```

## Regeln der Schnittstelle

1. **`box` ist die Trefferbox.** Das Bild darf etwas überstehen, zum Beispiel Haare oder Flügel. Es muss aber zur Box passen, sonst wirken Treffer unfair. Dinge am Boden stehen unten bündig in ihrer Box.
2. **Bewegung kommt vom Core.** LUXEL verschiebt nichts, was für Treffer zählt. Drehen, Wippen, Stauchen und Partikel sind frei.
3. **`progress` läuft bei einmaligen Aktionen** von 0 bis 255 (Sprung, Fall, Zerbrechen). Bei Schleifen wie `Run` zählt es nicht. Dort läuft eure eigene Uhr, oder ihr nehmt `scroll`, damit die Füße nicht rutschen.
4. **Es gibt keine getrennten Ereignisse.** „Gelandet“ und „getroffen“ sind Aktionen (`Land`, `Hit`). Wechselt die Aktion, könnt ihr Staub oder Sterne auslösen. Der Core hält jede Aktion mindestens 100 ms, damit keine zwischen zwei Bildern verloren geht.
5. **Der Core sagt, wann und wo gewarnt wird, ihr gestaltet die Warnung.** Bei `Announce` ist `box` die Landestelle, bei `Fall` die aktuelle Position. Ob Schatten, Wackeln oder Glitzern, ist frei, solange man die Landestelle erkennt.
6. **Reihenfolge = Zeichenreihenfolge,** wie bei `Scene`. Schatten dürft ihr unter alle Dinge legen.
7. **Was fehlt, wird ein Kasten mit Namen.** Details im nächsten Abschnitt.

## Wenn eine Grafik noch fehlt

Beispiel: Wir bauen den fallenden Stein ein, gezeichnet ist er noch nicht.

```text
  heute                      nach eurer Lieferung

 ┌───────┐
 │ Stone │  fällt      →       (gedrehter Stein, fällt)
 └───────┘
```

Das Spiel ist in beiden Fällen dasselbe, denn Ort, Größe und Tempo kommen vom Core. Sobald der Katalog einen Eintrag `Stone` hat, verschwindet der Kasten. Im Core ändert sich dafür keine Zeile.

| Es fehlt | LUXEL zeichnet |
|---|---|
| das Ding | Kasten in der Größe der `box`, Name zentriert |
| nur eine Aktion eines Dings | das Ding in seiner Grundhaltung, damit im Spiel nichts aufblitzt; in der Galerie einen Kasten mit Ding und Aktion |
| die Kulisse | einfarbigen Himmel, einfarbigen Boden ab der Bodenlinie, Name klein am oberen Rand |
| Splash | ganzes Bild einfarbig, Name groß in der Mitte |

- **Lange Namen:** Ein Buchstabe ist 6 Pixel breit, „Stone“ also 30, der Kasten aber nur 22. Der Name darf überstehen und bekommt einen dunklen Hintergrund, damit er lesbar bleibt.
- **Tippfehler** fallen sofort auf, weil dann ebenfalls ein Kasten erscheint.
- **Offene Lieferungen:** Ein Test listet alle Namen aus dem Core auf, zu denen es noch keine Grafik gibt. Das ist zugleich eure aktuelle Bestellliste. Er schlägt nicht fehl, er informiert nur.
- **Kosten:** zwei `Scene`-Elemente je Kasten.

## Bestellliste für den Hindernislauf

Größen und Zeiten sind erste Werte aus unserem Platzhalter und noch verhandelbar. Welche Dinge es konkret werden, ist unser Vorschlag.

| Thing | Box (Pixel) | Actions |
|---|---|---|
| `Runner` (Spielfigur) | 28 × 48, geduckt 40 × 24 | `Run`, `Jump` (ca. 600 ms), `Land`, `Duck`, `Brake`, `CatchUp` (zurück zur Mitte), `Hit`, `Win`, `Lose`; dazu das Flag `Invulnerable` |
| `Crate` (Kiste, am Boden) | 24 × 28 | `Idle` |
| `Bird` (in Kopfhöhe) | 36 × 24 | `Fly` |
| `Stone` (fällt) | 22 × 22 | `Announce`, `Fall` (beides zusammen gut 2 s), `Shatter` |

Dazu kommen:

- **Kulisse** `Meadow`: Himmel und Boden, Bodenlinie bei y = 192, zieht mit `scroll` nach links.
- **Splash** für den Hindernislauf: ganzes Bild, 280 × 240, ohne Text.
- **HUD:** Herz voll und leer (heute 14 × 12), Zeitbalken.
- **Ergebnis:** ein bis drei Sterne.

Die Ecken des Displays sind mit Radius 26 abgerundet, dort bitte nichts Wichtiges zeichnen.

## Kosten: was das Board hergibt

Gemessen am Board mit unserem Platzhalter, einer Figur und bis zu drei Hindernissen, schon mit dem neuen Teilzeichnen aus `feature/anti-flicker`:

| Hintergrund | Bildzeit im Mittel | längstes Bild |
|---|---|---|
| bewegte Bodenmarken, weiche Schatten | 3,6 ms | 5,6 ms |
| dazu ziehende Hügel und Wolken | 13,7 ms | 31,6 ms |

- **Zeit:** Unser Ziel sind höchstens 20 ms je Bild, denn so lang ist ein Rechenschritt. Figuren und Dinge sind billig, **große ziehende Flächen sind teuer**. Gleichmäßig kurze Bilder helfen außerdem gegen das Flackern.
- **RAM:** Bis zu unserer Sicherheitsgrenze sind nur noch rund 4,4 KB frei. Unser Vorschlag für den gesamten Zustand des Katalogs ist höchstens 1 KB, statisch und ohne Heap.
- **Elemente:** `Scene` fasst höchstens 64 Elemente. Ein Ding aus zehn einzelnen Rechtecken verbraucht zehn davon, ein `image()` nur eines.

## Getrennt entwickeln und testen

Zwischen Minispiel und Spielkern geht nur **eine Zahl** über, der Erfolg von 0 bis 100 %. Deshalb lässt sich jeder Teil für sich testen:

| Was | Wie | Wer |
|---|---|---|
| Aussehen eines Dings | Katalogseite in eurer Galerie: jedes `Thing` mit jeder `Action`, ohne Spiel | Grafik |
| Zusammenspiel im Spiel | `minigame demo obstacle_run`: Ein Automat spielt mit festem Startwert, auch im PC-Simulator | Grafik |
| Bild gegen Trefferbox | Schalter, der die Boxen über das Bild legt | beide |
| Regeln eines Spiels | Unittests ohne Bild; ein Automat prüft, dass jede Strecke zu schaffen ist | Core |
| Spielgefühl | `minigame run obstacle_run seed=7`, ohne Tier und ohne Wirkung | beide |
| Tier und Spielkern | `minigame result 100`: Spielen gelingt sofort, ohne Runde | Core |
| Naht zwischen beiden | ein einziger Test mit echten Runden | Core |

Die Konsolenbefehle sind geplant. Heute gibt es nur `minigame bench [s]`, die Messung des Platzhalters.

## Wer macht was in welcher Reihenfolge

1. **Beide:** dieses Konzept abstimmen, vor allem Namen und Boxen.
2. **Grafik:** leerer Katalog mit dem Kasten für Fehlendes. Das ist der einzige Schritt, auf den der Core wartet (siehe G7).
3. **Core:** `Stage`, Hindernislauf und Demo-Modus. Danach ist das Spiel mit Kästen spielbar.
4. **Grafik, unabhängig davon:** eine Grafik nach der anderen liefern, am besten die Figur zuerst. Jede ersetzt ihren Kasten von selbst.
5. **Beide:** Spielgefühl und Bildzeit am Board abnehmen.

Für jedes weitere Spiel wiederholen sich nur die Schritte 3 bis 5. Vorhandene Dinge lassen sich sofort wiederverwenden.

## Was wir von euch wissen wollen

**G1 – Passt die Aufteilung?** Der Core benennt Ding und Aktion, ihr gestaltet beides. Fehlt euch dabei eine Freiheit oder eine Information?

**G2 – Soll LUXEL den Animationszustand je `id` halten?** Wir empfehlen das, etwa als `ActorSet` wie oben. Dann bleibt alles zur Animation bei euch. Die Alternative wäre, nur aus `action` und `progress` zu zeichnen: einfacher, aber ohne Nachschwingen und Partikel.

**G3 – Wie baut ihr die Figur?** Mit Skelett wie `Creature` oder aus wenigen Formen mit Phasen wie die Bilder? Wir haben keine Vorliebe, solange Zeit und RAM reichen.

**G4 – Passen Boxen und Aktionen der Bestellliste?** Was ist zu klein, was fehlt, was könnt ihr zusammenlegen?

**G5 – Wie viel Hintergrund ist drin?** Wir empfehlen, mit stehendem Himmel und bewegtem Boden anzufangen. Seht ihr einen günstigen Weg für eine ziehende Kulisse?

**G6 – Sind 20 ms je Bild und 1 KB RAM realistisch?** Wenn nicht: Welche Grenze braucht ihr, und wofür?

**G7 – Wer baut den leeren Katalog mit dem Kasten?** Er gehört in LUXEL, also zu euch. Er ist klein, und wir können damit sofort anfangen. Auf Wunsch schreiben wir ihn als Patch zum Übernehmen, wie beim Flackern.

Schreibt eure Antworten gern direkt unter die Fragen oder als Kommentar zum Commit. Danach übernehmen wir das Ergebnis in unsere Planung und fangen mit dem Hindernislauf an.
