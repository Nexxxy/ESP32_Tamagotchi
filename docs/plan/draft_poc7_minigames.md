---
type: plan
topic: spiel
status: aktiv
---

# Entwurf: PoC 7 – Minispiel-System und Hindernislauf

> **Entwurf.** Einzige Stelle, an der während der Planung geschrieben wird.
> Zeigt den aktuellen Stand der Idee (überschreiben, nicht anhängen) und wird
> bei `/feature-finish` aufgelöst.
> Branch `feature/poc7_minigames` · Basis `325e043`

## Ziel / Problem

„Spielen“ wirkt heute sofort und zählt immer als voll gelungen. PoC 7 ersetzt das
durch ein echtes Minispiel:

- **Minispiel-System:** Minispiele sind einzelne Module mit derselben Schnittstelle.
  Das System startet eines, gibt ihm Tasten und Zeit, zeigt sein Bild und bekommt am
  Ende zurück, **wie erfolgreich der Spieler war** (0 bis 100 %).
- **Volle CPU für das Spiel:** Solange eine Runde läuft, wird das Tier nicht gerechnet,
  WLAN und die übrigen Hintergrund-Aufgaben stehen still. Danach wird die vergangene
  Zeit nachgerechnet (bei Faktor 1 höchstens etwa eine Spielminute).
- **Erstes Spiel: Hindernislauf** mit den Tasten:

| Taste | Wirkung |
|---|---|
| L | springen (über Hindernisse am Boden) |
| R | ducken, solange gedrückt (unter Hindernissen in Kopfhöhe durch) |
| M | bremsen, solange gedrückt: Die Figur wird langsamer und fällt nach links zurück; loslassen beschleunigt sie zurück in die Mitte |

Später in der Runde fällt etwas von oben in die Mitte: Dem weicht man mit M aus. Wer
links bleibt, kann dort ebenfalls von oben getroffen werden, Dauerbremsen hilft also
nicht.

Nicht Teil von PoC 7: Flatterflug, Wolken-Schießen, die Pflege-Minispiele (Sauber
machen, Baden, Medizin) und die endgültige Grafik.

## Lösungsskizze

### Befund (Ist-Stand)

- Der Spielkern kann das Ergebnis schon: `Pet::play(skill)` mit Geschick 0 bis 1.
  `gameplay::act()` übergibt fest 1.
- Es gibt keine eigenen Hintergrund-Tasks der Firmware, alles läuft über den Scheduler im
  Loop-Task. WLAN ist nur während eines Zeitabgleichs an (Start und nachts um 2:00); der
  Abgleich blockiert die Schleife, darf also nicht in eine Runde fallen. Weitere Timer:
  `gameminute`, `overlay`, `alive`, `rtcpoll`, `serial`, `idle`, `frame`.
- **Bildrate:** Im Zimmer schafft das Board nur 9 bis 10 Bilder pro Sekunde, das längste Bild
  braucht 56 bis 62 ms (Messung im Branch `feature/anti-flicker`). Für ein Reaktionsspiel ist
  das zu wenig. Neu gezeichnet wird das Rechteck um das Tier samt Zimmer-Hintergrund, der aus
  vielen Formen besteht. Das Minispiel-Bild ist viel billiger, s. Erkenntnisse.
- **Tasten:** Ein Druck zählt heute erst beim Loslassen, abgefragt wird nur zwischen zwei
  Bildern. Die Entprellung braucht drei Abfragen; bei 50 ms je Bild wären das bis zu 150 ms
  Verzögerung.
- LUXEL kennt keine Spielfigur, keine Haltung zum Springen oder Ducken und keine Hindernis-Bilder.
- Aufteilung mit dem Grafik-Team samt Pseudocode und Bestellliste: `proposals/minigames/minigames_concept_team_split.md`
  (abgestimmt). Der Entwurf wiederholt nur das Nötigste.

### Aufbau

```mermaid
flowchart LR
    App["app.cpp"] -->|Start, Ende| Session["minigame::Session"]
    Session -->|Tasten, Zeit| Game["Minispiel-Modul"]
    Game -->|"Stage: Ding, Aktion, Ort"| Visu["visu (Weitergabe)"]
    Visu -->|Namen| Luxel["LUXEL-Katalog"]
    Session -->|"Ergebnis 0–100"| Gameplay["gameplay::finishPlay"]
    Registry["Liste der Spiele"] --> Session
```

- **`src/core/minigame/`** (plattformneutral, am PC testbar): die Schnittstelle, die Liste der
  Spiele und die `Session`.
- **`src/minigames/<name>/`**: je Spiel ein Ordner mit `BUILD.bazel`. Ein neues Spiel heißt: neuer
  Ordner, eine Zeile in der Liste, Bestellliste ans Grafik-Team. Fehlende Grafik ersetzt LUXEL durch einen Kasten mit Namen.
- **Abhängigkeitsregel:** Minispiele kennen weder `visu`/LUXEL noch den Spielkern, der Spielkern kennt keine Minispiele.
  Nur `app.cpp` verbindet sie. Zwischen beiden geht eine Zahl über: der Erfolg von 0 bis 100 %.
- **Schnittstelle** (Skizze):

```cpp
struct Input  { uint8_t held; uint8_t pressed; };            // masks L, M, R; pressed = just went down
struct Setup  { uint32_t seed; };
struct Outcome{ uint8_t scorePercent; uint16_t survivedMs; uint8_t hits; };

class Minigame {
public:
    virtual void start(const Setup&) = 0;
    virtual bool step(const Input&) = 0;           // fixed step of 20 ms; false = round is over
    virtual void describe(Stage&) const = 0;       // actors (id, thing, action, progress, flags, box), backdrop, hearts, time
    virtual Outcome outcome() const = 0;
};
struct Entry { const char* id; const char* splash; Minigame* (*create)(void* arena, size_t size); };  // splash = image code name
```

- **Fester Rechenschritt von 20 ms**, unabhängig von der Bildrate: gleicher Seed und gleiche
  Tasten ergeben überall dasselbe Ergebnis. Dauert ein Bild länger, holt die Session die
  Schritte nach, der Lauf wird nicht langsamer.
- **Laden und Entladen:** Das gewählte Spiel wird in einem festen gemeinsamen Speicherbereich
  angelegt und danach abgeräumt. Es ist immer nur eines im Speicher, ein `static_assert` je
  Spiel prüft die Größe, kein Heap.
- **Bild:** Das Spiel beschreibt eine `Stage` (in `src/core/minigame/`): was da ist (`Thing::Stone`), was es tut
  (`Action::Fall`, Fortschritt) und wo (Trefferbox). `visu` reicht das mit Namen an LUXEL weiter, ohne Liste der
  vorhandenen Grafiken. LUXEL gestaltet, animiert und hält den Animationszustand je `id`.
- **Fehlende Grafik:** LUXEL zeichnet einen Kasten in der Größe der Trefferbox mit zentriertem Namen. Liefert das
  Grafik-Team das Ding, verschwindet der Kasten ohne Änderung im Core.
- **Keine Ereignisliste:** Landen und Treffer sind Aktionen der Figur. Jede Aktion dauert mindestens 100 ms, damit keine
  zwischen zwei Bildern verloren geht.

### Exklusiver Betrieb

`app::run()` ruft während einer Runde nicht den Scheduler auf, sondern die Runde selbst: Tasten,
Rechenschritte, Bild. Alle Timer stehen damit still, auch Zeitabgleich und RTC-Prüfung. Nach der
Runde laufen fällige Timer genau einmal nach, wie heute nach dem Light Sleep. Die Spieluhr zählt
die Echtzeit weiter; das Tier wird über den vorhandenen Weg `gameplay::catchUp()` nachgerechnet,
**nachdem** das Ergebnis verbucht ist.

Aktiv bleibt nur die serielle Konsole mit wenigen Befehlen (virtuelle Tasten, Abbruch), sonst ließe
sich eine Runde nicht testen.

### Ablauf

1. M auf „Spielen“: Der Kern prüft wie heute, ob gespielt werden kann (Ablehnungen bleiben gleich)
   und weckt ein schlafendes Tier. Gewirkt hat noch nichts.
2. Das Tier läuft in den `Playroom`; dann erscheint 3 s lang das Splash-Bild des gewählten Spiels (ohne Text).
   Danach startet der Lauf ohne 3-2-1, das erste Hindernis kommt erst nach kurzer Zeit.
3. Runde, höchstens 40 s.
4. Ergebnis verbuchen: `act(Play, skill)`, Spaß und Fitness wie im Konzept, dann nachrechnen und
   speichern.
5. Kurz ein bis drei Sterne, dann freut sich das Tier im `Playroom` und läuft heim.
6. Geht das Display in der Runde aus oder fällt der Strom aus, zählt die Runde nicht.

Der Konsolenbefehl `act spielen <skill>` bleibt unverändert (ohne Runde).

### Hindernislauf

- Es läuft eine gemeinsame Spielfigur, unabhängig von Art und Altersstufe des Tieres.
- Der Boden läuft mit steigendem Tempo nach links durch, die Figur steht in der Mitte.
- Grundtempo und Abstände der Hindernisse sind für alle gleich, unabhängig vom Schwierigkeitsgrad
  und auch bei einem schwachen Tier (dort ist nur die Wirkung halb).
- Die Hindernisse kommen in Stufen dazu:

| Zeit (Annahme) | Hindernisse |
|---|---|
| 0–10 s | niedrige am Boden: springen |
| 10–20 s | dazu welche in Kopfhöhe: ducken |
| 20–40 s | dazu Fallendes, in der Mitte und links: bremsen bzw. rechtzeitig loslassen |

- **Fair:** Fallendes kündigt sich rechtzeitig an (`Announce`): Wann, wo und wie lange bestimmt der Core, das Aussehen LUXEL. Der Generator setzt nur
  Folgen, die zu schaffen sind; ein Test spielt viele Seeds mit einem automatischen Spieler durch.
- **Treffer:** Die Figur hat zwei Herzen, jeder Treffer kostet eines, beim zweiten ist die Runde vorbei. Nach
  dem ersten ist sie kurz unverwundbar und blinkt.
- **Erfolg:** überstandene Zeit geteilt durch 40 s (20 s = 50 %). Jede Runde bringt den Grundwert Spaß
  (`aktionen.spielen_spass`), der Erfolg bestimmt nur den Bonus (`aktionen.spielen_bonus`); die Fitness-Kosten
  sind immer gleich.

### Tasten während der Runde

Ein Druck zählt sofort beim Drücken. Abgefragt wird in festem Takt, auch während ein Bild gezeichnet
wird (eigener kurzer Timer in `src/hal`, kein Umweg über den Scheduler). Mehrere Tasten gleichzeitig
sind erlaubt. Nach der Runde wird eine noch gehaltene Taste verschluckt.

### Getrennt testen

- **Spielkern:** `minigame result <0-100>` legt das Ergebnis fest, „Spielen“ gelingt dann sofort ohne Splash und Runde;
  `minigame result real` ist der Normalbetrieb. Der Schalter liegt nur im RAM, nach jedem Neustart gilt `real`.
- **Minispiel:** Unittests ohne Bild und ohne Kern. `minigame run <spiel> seed=<n>` startet eine Runde ohne Tier und
  ohne Wirkung, `minigame demo <spiel>` lässt einen Automaten spielen.
- **Naht:** genau ein Usecase (`minigame`) mit echten Runden.

### Platzhalter-Grafik

Bis zur Lieferung zeichnet LUXEL Kästen mit Namen, auch für Splash und Kulisse. Herzen und Zeitbalken zeichnet `visu`.

### Verworfen

- **Skripte (Lua) oder Binärmodule aus dem Flash nachladen:** „Laden“ meint den exklusiven Betrieb,
  nicht das Nachladen von Code; Interpreter oder Lader kosten RAM und Aufwand.
- **Minispiele zeichnen direkt mit LUXEL:** verletzt die Regel, dass die Firmware LUXEL nur über
  `src/visu` nutzt.
- **Ein Painter je Spiel in `visu`:** Er müsste wissen, was die Dinge im Spiel bedeuten, das Spielwissen läge in der Grafik.
- **Runde als weiterer Timer im Scheduler:** Die anderen Timer liefen weiter dazwischen.

## Entscheidungen (vorläufig)

- **PoC 7 ist das erste Minispiel, auf einem Minispiel-System aufgebaut** – Vorgabe des Nutzers.
- **Ein Branch, ein Entwurf** – Wahl des Nutzers.
- **„Laden“ heißt exklusiver Betrieb:** Das Tier wird in der Runde nicht gerechnet, sondern danach
  nachgerechnet; WLAN und andere Module sind pausiert – Vorgabe des Nutzers. Die Spiele sind fest in
  die Firmware eingebaut (Folgerung daraus).
- **Tasten des Hindernislaufs:** L springen, R ducken, M halten zum Bremsen – Vorgabe des Nutzers.
- **Zwei Herzen:** Jeder Treffer kostet eines, beim zweiten ist die Runde vorbei. Ein Fehler ist erlaubt, es
  bleibt spannend – Entscheidung des Nutzers (vorgeschlagen waren drei).
- **Erfolg = überstandene Zeit:** 40 s geschafft sind 100 %, ein einzelner Treffer kostet nichts – Empfehlung
  übernommen, weil leicht zu verstehen und wie im Konzept („Distanz ist das Ergebnis“).
- **Gleiche Schwierigkeit für alle**, sie steigt nur im Lauf der Runde – Entscheidung des Nutzers: Tempo und
  Abstände je Schwierigkeitsgrad sind zu viel für den ersten Test.
- **Eine gemeinsame Spielfigur für alle** statt des eigenen Tieres – Entscheidung des Nutzers (vorgeschlagen
  war das eigene Tier). Folge: Springen und Ducken braucht es nur für eine Figur, das Spiel hängt nicht von
  Art und Altersstufe ab.
- **Rahmen im `Playroom`:** Das Tier läuft hin, nach dem Lauf Sterne und Freude – Empfehlung übernommen, weil
  es zu den übrigen Aktionen passt.
- **Splash statt Tastenhilfe:** 3 s lang ein Bild des gewählten Spiels, ohne Text, vorerst als Platzhalter –
  Entscheidung des Nutzers: Die Tasten sind intuitiv, und nicht alle Kinder können schon lesen.
- **Kein Abbruch durch den Spieler:** Nur Display aus bricht ab, die Runde zählt dann nicht – Empfehlung
  übernommen, weil L und R im Spiel gleichzeitig vorkommen können und eine Runde kurz ist.
- **Schwaches Tier (unter `aktionen.spielen_ab_hp`): derselbe Lauf**, nur die Wirkung ist halb – Empfehlung
  übernommen, weil ein ruhigerer Lauf eine zweite Schwierigkeit wäre. Das „ruhige Spiel“ aus dem Konzept
  entfällt damit vorerst und lässt sich später ergänzen.
- **Kein Highscore in PoC 7** – Empfehlung übernommen, er lässt sich später ergänzen, ohne die Schnittstelle zu
  ändern.
- **Das Aussehen der Spielfigur ist Sache von LUXEL**, bis dahin steht ein LUXEL-Platzhalter – Entscheidung des
  Nutzers.
- **Der Core benennt Ding, Aktion und Ort, LUXEL gestaltet und animiert** – mit dem Grafik-Team abgestimmt. So
  wandert kein Spielwissen in die Grafik. Warnungen: wann und wo der Core, Aussehen LUXEL.
- **LUXEL hält den Animationszustand je `id`**, die Figur entsteht bevorzugt mit Skelett – Antwort des Grafik-Teams.
- **Hintergrund, Bildzeit und Speicher der Grafik entscheidet das Grafik-Team selbst** – Antwort des Grafik-Teams.
- **Fehlende Grafik wird in LUXEL ein Kasten mit Namen** – Vorgabe des Nutzers: Core und Grafik sollen unabhängig
  arbeiten können. Den leeren Katalog schreibt der Core als Patch, das Grafik-Team übernimmt ihn.
- **Minispiele und Spielkern werden getrennt getestet**, in den Game-Tests gelingt Spielen mit festem Ergebnis –
  Vorgabe des Nutzers.
- **Kein 3-2-1 nach dem Splash** – Empfehlung übernommen, weil der Splash schon 3 s dauert.

**Annahmen** (bitte widersprechen, wenn etwas nicht passt):

- Beim Bremsen läuft die Welt gleich schnell weiter, nur die Figur fällt zurück. Hält man M, bleibt sie
  am linken Rand stehen, sie fällt nicht aus dem Bild.
- Die Sprunghöhe ist fest, egal wie lange L gedrückt wird. Springen und Ducken gehen auch beim Bremsen.
- „Zufällig ein Minispiel“ gibt es schon, wählt aber vorerst immer den Hindernislauf.
- Zeiten und Tempo des Spiels stehen als Konstanten im Spiel, nicht in `params.json`: Der
  Balancing-Simulator braucht sie nicht.

## Offene Fragen

(keine)

## Erkenntnisse

**Die Bildrate reicht** (Messung am Board mit `minigame bench`, Platzhalter-Grafik, Figur und bis zu drei Hindernisse mit
Schatten in Bewegung). 50 Bilder/s sind die Obergrenze, weil nur nach einem 20-ms-Rechenschritt gezeichnet wird:

| Hintergrund | Bilder/s | Bildzeit Mittel | längstes Bild |
|---|---|---|---|
| 0: einfarbig | 50 | 2,2 ms | 27 ms |
| 1: bewegte Bodenmarken, weiche Schatten | 50 | 3,6 ms | 6 ms |
| 2: dazu ziehende Hügel und Wolken | 49,6 | 13,5 ms | 33 ms |

- Auch ein ziehender Hintergrund ist möglich.
- Mit dem gemergten Teilzeichnen aus `feature/anti-flicker` bleiben diese Werte am Board gleich. Viele Hindernisse lösen kein
  Vollbild mehr aus. Am Board nicht gemessen: mehr als drei bewegte Hindernisse.
- **Der Speicher wird knapp:** Das Teilzeichnen kostet knapp 3 KB. Bis zur Grenze `min_heap` 220000 bleiben rund 4,4 KB für
  Spiel, `Stage` und LUXEL-Katalog zusammen.
- Der exklusive Betrieb in `app::run()` funktioniert: Danach laufen Zimmer, Timer und Spieluhr weiter.

## Doku-Impact

- Konzept: [[konzept_spiel_minispiele]] (Hindernislauf, Regeln, offene Fragen),
  [[konzept_spiel_bedienung]] (Spielen, Platzhalter, offene Frage zur Belegung), [[konzept_spiel_grafik]]
  (Spielfigur, Objekte).
- Spec: [[spec_state_machine]] und [[spec_state_machine_screens]] (neuer Screen), [[spec_visu]]
  (`showMinigame`), [[spec_test]] (Katalog); neue Note für die Minispiel-Schnittstelle.
- Architektur: [[arch_spielablauf]], [[arch_firmware]] (exklusiver Betrieb, Tasten), [[arch_firmware_konsole]],
  [[arch_firmware_log]], [[arch_visu]].
- [[todo]]: offene Lieferungen des Grafik-Teams (Bestellliste im Konzept unter `proposals/minigames/`);
  Entscheidungen nach [[decisions]].
- Neues Diagramm `tools/html-helper/poc7_state_machine.md`.

## Tasks

Task 1 ist erledigt. Die weiteren nicht starten vor dem Go des Nutzers.

1. **Bild und Messung: erledigt.** `visu::MinigameView`, `visu::showMinigame()` mit Platzhalter-Grafik
   (`src/visu/minigame_view.*`) und der Konsolenbefehl `minigame bench [s]` (`src/minigame_bench.*`, entfällt mit dem
   echten Hindernislauf). Ziel von 20 Bildern pro Sekunde erreicht, s. Erkenntnisse.
   Wird mit Task 2 durch `Stage` und den LUXEL-Katalog ersetzt.
2. **Minispiel-System:** Voraussetzung: Das Grafik-Team hat den Patch für den leeren Katalog übernommen
   (`proposals/minigames/`). `src/core/minigame/` mit Schnittstelle, `Stage`, Liste, Speicherbereich und `Session` (fester
   Schritt, 40-s-Grenze, Abbruch, Ergebnis); Weitergabe der `Stage` in `src/visu`; Konsolenbefehle `minigame run`,
   `demo` und `result`; Test, der Namen ohne Grafik auflistet; Unittests in `tools/fw` mit einem Test-Spiel.
3. **Hindernislauf:** `src/minigames/obstacle_run/`, reine Logik mit Generator, Treffern und Ergebnis; Unittests:
   gleiche Eingabe gibt gleiches Ergebnis, jede Taste wirkt, automatischer Spieler schafft viele Seeds,
   Nichtstun und Dauerbremsen scheitern.
4. **Schnelle Tasten:** in `src/hal/buttons` (Board und PC) Abfrage in festem Takt während der Runde, mit
   sofortigem Druck, virtuellen Tasten und Verschlucken am Ende.
5. **Kern und `gameplay`:** „Spielen“ in Prüfen/Wecken und Verbuchen mit Geschick teilen (`beginPlay`,
   `finishPlay`, `cancelPlay`); Werte und Hashes des Simulators bleiben unverändert.
6. **Verdrahtung:** neuer Screen `Minigame` in `src/core/ui/machine.*`, exklusiver Betrieb in `src/app.cpp`,
   Ruhezeit und Abbruch, Nachrechnen danach; Rahmen im `Playroom` (Splash, Sterne).
7. **Usecases:** neuer Usecase `minigame` für beide Stufen (Ergebnis wirkt, Abbruch zählt nicht, nachgerechnet);
   `a_day` und `care` setzen `minigame result 100`.
8. **Abnahme am Board:** Spielgefühl und Bildrate durch den Nutzer; `health`-Grenzen für
   Bildzeit und Speicher prüfen.
