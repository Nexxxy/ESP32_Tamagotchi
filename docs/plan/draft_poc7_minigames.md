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
- **LUXEL hat geliefert** (`LUXEL/Actors.h`): `ActorSet` mit Figur, Kiste, Vogel und Stein in allen bestellten Aktionen,
  Kulisse `Meadow`, Splash `ObstacleRun`, dazu `buildHud()` (Herzen, Zeitbalken), `buildResult()` (Sterne), eine Galerie und
  die Anzeige der Trefferboxen. Für den Hindernislauf fehlt keine Grafik.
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
  zwischen zwei Bildern verloren geht. Ausnahme: Ein Tastendruck, ein Treffer und das Ende der Runde schneiden die laufende
  Aktion sofort ab, sonst reagiert die Figur verzögert.

### Exklusiver Betrieb

`app::run()` ruft während einer Runde nicht den Scheduler auf, sondern die Runde selbst: Tasten,
Rechenschritte, Bild. Alle Timer stehen damit still, auch Zeitabgleich und RTC-Prüfung. Nach der
Runde laufen fällige Timer genau einmal nach, wie heute nach dem Light Sleep. Die Spieluhr zählt
die Echtzeit weiter; das Tier wird über den vorhandenen Weg `gameplay::catchUp()` nachgerechnet,
**nachdem** das Ergebnis verbucht ist.

Die Ruhezeit steht mit: In einer Runde geht das Display nicht aus. Eine Runde endet von selbst, wer nichts drückt, verliert
schnell beide Herzen. Aktiv bleibt nur die serielle Konsole mit wenigen Befehlen (virtuelle Tasten, Abbruch), sonst ließe sich
eine Runde nicht testen.

### Ablauf

1. M auf „Spielen“: Der Kern prüft wie heute, ob gespielt werden kann (Ablehnungen bleiben gleich), und weckt ein schlafendes
   Tier. Gewirkt hat noch nichts.
2. Das Tier läuft in den `Playroom` (Scheduler läuft normal). Der Bildschirm ist dabei schon `Result`: Tasten wirken nicht, ein
   eigener Screen in der Screen-Maschine ist nicht nötig.
3. Mit der Ankunft beginnt der exklusive Betrieb: 3 s Splash, dann der Lauf ohne 3-2-1, höchstens 40 s. Das erste Hindernis kommt
   erst nach kurzer Zeit.
4. Kurz `Win` oder `Lose` der Figur, dann 3 s die Sterne.
5. Verbuchen (`Console::bookPlay(skill)`), **danach** nachrechnen und speichern. Es gilt die Prüfung vom Start: Was beim Druck auf
   „Spielen“ erlaubt war, wird nicht noch einmal geprüft, auch wenn die Werte auf dem Weg gesunken sind.
6. Das Tier freut sich im `Playroom` (`PET_HAPPY`, wie heute) und läuft heim.
7. Eine abgebrochene Runde (Stromausfall, `minigame stop`, Display geht auf dem Weg aus) zählt nicht.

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
- **Machbar bei jedem Tempo:** Mit den Werten des Platzhalters (Sprung 0,6 s, 62 px hoch) ist die Kiste unter etwa 120 px/s gar nicht
  zu überspringen. Startwerte deshalb: Sprung 0,75 s und rund 74 px, Boden 130 px/s am Anfang bis 200 px/s am Ende. Der Automat
  muss jede Strecke auch schaffen, wenn er 100 ms zu spät drückt.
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

### Anzeige

`visu` bekommt drei neue Ansichten und reicht sie an LUXEL weiter: die Bühne (`ActorSet`, `buildHud`), den Splash
(`buildSplash`) und die Sterne (`buildResult`). Was LUXEL nicht kennt, erscheint als Kasten mit Namen.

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
- **Kein Abbruch durch den Spieler:** Nur ein Stromausfall beendet eine Runde ohne Wertung – Empfehlung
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
- **Ein bis drei Sterne:** einer unter 40 % Erfolg, zwei bis 99 %, drei für die vollen 40 s – Empfehlung übernommen: Auch kleine
  Kinder gehen nie leer aus, drei Sterne bleiben ein Ziel.
- **Das Display bleibt in der Runde an**, die Ruhezeit steht still – Empfehlung übernommen: Die Runde endet nach höchstens 40 s von
  selbst, ein eigener Abbruch lohnt nicht.
- **Der erste Prototyp ist gemütlich:** Boden 130 bis 200 px/s, der Automat schafft jede Strecke auch 100 ms zu spät – Empfehlung
  übernommen, weil auch kleinere Kinder spielen. Nachgestellt wird nach dem ersten Spielen.
- **Tempo, Sprung und Abstände bleiben für PoC 7, wie sie sind** – Entscheidung des Nutzers nach dem Probespiel am Board („guter
  erster Wurf“). Acht Runden mit echten Tasten lagen zwischen 13 und 60 %.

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

**Die Bildrate reicht auch mit der gelieferten Grafik** (Messung am Board mit einem inzwischen entfernten Messbefehl, Figur und Hindernisse beim
Höchsttempo 200 px/s, je 10 s). 50 Bilder/s sind die Obergrenze, weil nur nach einem 20-ms-Rechenschritt gezeichnet wird:

| Kulisse | Hindernisse | Bilder/s | Bildzeit Mittel | längstes Bild |
|---|---|---|---|---|
| `Meadow` | 3 | 35 | 27 ms | 56 ms |
| `Meadow` | 6 | 24 | 40 ms | 50 ms |
| keine | 3 | 50 | 12 ms | 30 ms |
| keine | 6 | 50 | 17 ms | 22 ms |

- Die Kulisse kostet etwa 15 bis 23 ms je Bild. Im Lauf sind selten mehr als drei Hindernisse zu sehen, `Meadow` bleibt deshalb an.
- **Ganze Runde am Board** (`minigame demo`, 40 s): 43 Bilder/s, Bildzeit im Mittel 21 ms, längstes Bild 52 ms. Ergebnis wie im
  Simulator (gleicher Seed: 100 %, kein Treffer). Ohne Tasten sind beide Herzen nach 5,5 s weg.
- `min_heap` ist mit einer Runde 223856, bis zur Grenze 220000 bleiben rund 3,7 KB (Menü-Runde: 223712).
- **Tastenverzögerung** gerechnet, nicht gemessen: im Mittel rund 45 ms, höchstens rund 65 ms bei drei Hindernissen.
- **Knappstes Zeitfenster zum Springen:** rund 280 bis 300 ms (am Anfang der Runde), Ducken gut 500 ms, Ausweichen über 1,7 s.
- **Vor einem Stein in der Mitte liegen mindestens 2,3 s Abstand:** Wer bei der Warnung sofort bremst, wird sonst noch von der Kiste
  davor getroffen.
- Inkrementell gezeichnete Bilder stimmen am PC mit ganz neu gezeichneten überein.
- **Im Lauf flackert am Board nichts, im Zimmer schon** (Eindruck des Nutzers), obwohl ein Bild fast gleich lang braucht (21 gegen
  28 ms). Vermutung: Im Zimmer kommt ein großes Rechteck ums Tier in langsam gerechneten Streifen an, bei nur 4 bis 9 Bildern/s; im
  Lauf sind es rund zwölf kleine Stellen bei 43 Bildern/s. Idee fürs Grafik-Team: das Rechteck erst im Speicher fertig zeichnen,
  dann in einem Stück senden (geschätzt 35 KB).
- **Spielen über das Menü läuft am Board:** Weg, Runde, Sterne, Freude und Heimweg, Ablehnung bei müdem Tier, Abbruch und festes
  Ergebnis, alles ohne Warnung. Längstes Bild im Zimmer dabei rund 113 ms (Grenze 150 ms).
- Der exklusive Betrieb in `app::run()` funktioniert: Danach laufen Zimmer, Timer und Spieluhr weiter.

## Doku-Impact

- Konzept: [[konzept_spiel_minispiele]] (Hindernislauf, Regeln, offene Fragen),
  [[konzept_spiel_bedienung]] (Spielen, Platzhalter, offene Frage zur Belegung), [[konzept_spiel_grafik]]
  (Spielfigur, Objekte).
- Spec: [[spec_state_machine]] und [[spec_state_machine_screens]] (neuer Screen), [[spec_visu]]
  (`showMinigame`), [[spec_test]] (Katalog); neue Note für die Minispiel-Schnittstelle.
- Architektur: [[arch_spielablauf]], [[arch_firmware]] (exklusiver Betrieb, Tasten), [[arch_firmware_konsole]],
  [[arch_firmware_log]], [[arch_visu]].
- [[todo]]: „Schwieriger Lauf je Grad“, Highscore und weitere Spiele als Ideen; Entscheidungen nach [[decisions]].
- `proposals/minigames/`: Der Patch ist übernommen und kann entfallen.
- Neues Diagramm `tools/html-helper/poc7_state_machine.md`.

## Tasks

Tasks 1 bis 9 (Etappen A bis C) sind umgesetzt und am PC und am Board geprüft: „Spielen“ im Menü startet den Hindernislauf, das
Ergebnis wirkt aufs Tier. Von der Abnahme ist der technische Teil erledigt.

### Etappe D: Abnahme

10. Offen: `/feature-finish`. Erledigt: Tempo, Schwierigkeit und Ablauf vom Nutzer abgenommen, Messbefehl entfernt, voller Lauf
    `-Hil -All` ohne Fehler, `health`-Grenzen eingehalten.
