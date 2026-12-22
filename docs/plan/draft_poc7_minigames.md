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

### Aufbau

```mermaid
flowchart LR
    App["app.cpp"] -->|Start, Ende| Session["minigame::Session"]
    Session -->|Tasten, Zeit| Game["Minispiel-Modul"]
    Game -->|Bildbeschreibung| Visu["visu::showMinigame"]
    Session -->|"Ergebnis 0–100"| Gameplay["gameplay::finishPlay"]
    Registry["Liste der Spiele"] --> Session
```

- **`src/core/minigame/`** (plattformneutral, am PC testbar): die Schnittstelle, die Liste der
  Spiele und die `Session`.
- **`src/minigames/<name>/`**: je Spiel ein Ordner mit `BUILD.bazel`. Ein neues Spiel heißt: neuer
  Ordner, eine Zeile in der Liste, fehlende Bilder in `visu` ergänzen.
- **Schnittstelle** (Skizze):

```cpp
struct Input  { uint8_t held; uint8_t pressed; };            // masks L, M, R; pressed = just went down
struct Setup  { uint32_t seed; };
struct Outcome{ uint8_t scorePercent; uint16_t survivedMs; uint8_t hits; };

class Minigame {
public:
    virtual void start(const Setup&) = 0;
    virtual bool step(const Input&) = 0;           // fixed step of 20 ms; false = round is over
    virtual void describe(visu::MinigameView&) const = 0;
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
- **Bild:** Das Spiel beschreibt nur, was zu sehen ist (Figur mit Haltung, Liste von Objekten
  mit Code-Namen und Ort, Herzen, Restzeit). `visu` zeichnet es mit LUXEL. Das Spiel kennt LUXEL
  nicht.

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

- **Fair:** Fallendes kündigt sich mit einem Schatten am Boden an. Der Generator setzt nur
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

### Platzhalter-Grafik

Bis zur Lieferung aus vorhandenen LUXEL-Elementen in `visu`: schlichter Himmel und Boden, Hindernisse
aus Rechtecken, Herzen aus vorhandenen Bildern oder Text. Auch Splash-Bild und Spielfigur sind Platzhalter
aus LUXEL-Elementen. Das endgültige Aussehen kommt aus LUXEL (Grafik-Entwickler).

### Verworfen

- **Skripte (Lua) oder Binärmodule aus dem Flash nachladen:** „Laden“ meint den exklusiven Betrieb,
  nicht das Nachladen von Code; Interpreter oder Lader kosten RAM und Aufwand.
- **Minispiele zeichnen direkt mit LUXEL:** verletzt die Regel, dass die Firmware LUXEL nur über
  `src/visu` nutzt.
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
- **Kein 3-2-1 nach dem Splash** – Empfehlung übernommen, weil der Splash schon 3 s dauert.

**Annahmen** (bitte widersprechen, wenn etwas nicht passt):

- Beim Bremsen läuft die Welt gleich schnell weiter, nur die Figur fällt zurück. Hält man M, bleibt sie
  am linken Rand stehen, sie fällt nicht aus dem Bild.
- Die Sprunghöhe ist fest, egal wie lange L gedrückt wird. Springen und Ducken gehen auch beim Bremsen.
- Der Platzhalter der Spielfigur besteht aus wenigen LUXEL-Formen (Kopf, Körper, zwei Beine), damit sie sich
  richtig ducken kann und schnell gezeichnet ist.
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

- Auch ein ziehender Hintergrund ist möglich. Vereinfachen oder das Teilzeichnen aus `feature/anti-flicker` ist für das
  Minispiel nicht nötig.
- Nicht gemessen: mehr als drei bewegte Hindernisse. Ab mehr als 8 geänderten Rechtecken sendet LUXEL das ganze Bild.
- Der exklusive Betrieb in `app::run()` funktioniert: Danach laufen Zimmer, Timer und Spieluhr weiter.

## Doku-Impact

- Konzept: [[konzept_spiel_minispiele]] (Hindernislauf, Regeln, offene Fragen),
  [[konzept_spiel_bedienung]] (Spielen, Platzhalter, offene Frage zur Belegung), [[konzept_spiel_grafik]]
  (Spielfigur, Objekte).
- Spec: [[spec_state_machine]] und [[spec_state_machine_screens]] (neuer Screen), [[spec_visu]]
  (`showMinigame`), [[spec_test]] (Katalog); neue Note für die Minispiel-Schnittstelle.
- Architektur: [[arch_spielablauf]], [[arch_firmware]] (exklusiver Betrieb, Tasten), [[arch_firmware_konsole]],
  [[arch_firmware_log]], [[arch_visu]].
- [[todo]]: Bestellung ans Grafikteam (Spielfigur mit Laufen, Springen und Ducken, Splash-Bild je Spiel,
  Hindernisse, Fallendes mit Schatten, Herz, Hintergrund); Entscheidungen nach [[decisions]].
- Neues Diagramm `tools/html-helper/poc7_state_machine.md`.

## Tasks

Task 1 ist erledigt. Die weiteren nicht starten vor dem Go des Nutzers.

1. **Bild und Messung: erledigt.** `visu::MinigameView`, `visu::showMinigame()` mit Platzhalter-Grafik
   (`src/visu/minigame_view.*`) und der Konsolenbefehl `minigame bench [s]` (`src/minigame_bench.*`, entfällt mit dem
   echten Hindernislauf). Ziel von 20 Bildern pro Sekunde erreicht, s. Erkenntnisse.
2. **Minispiel-System:** `src/core/minigame/` mit Schnittstelle, Liste, Speicherbereich und `Session` (fester
   Schritt, 40-s-Grenze, Abbruch, Ergebnis); Unittests in `tools/fw` mit einem Test-Spiel.
3. **Hindernislauf:** `src/minigames/obstacle_run/`, reine Logik mit Generator, Treffern und Ergebnis; Unittests:
   gleiche Eingabe gibt gleiches Ergebnis, jede Taste wirkt, automatischer Spieler schafft viele Seeds,
   Nichtstun und Dauerbremsen scheitern.
4. **Schnelle Tasten:** in `src/hal/buttons` (Board und PC) Abfrage in festem Takt während der Runde, mit
   sofortigem Druck, virtuellen Tasten und Verschlucken am Ende.
5. **Kern und `gameplay`:** „Spielen“ in Prüfen/Wecken und Verbuchen mit Geschick teilen (`beginPlay`,
   `finishPlay`, `cancelPlay`); Werte und Hashes des Simulators bleiben unverändert.
6. **Verdrahtung:** neuer Screen `Minigame` in `src/core/ui/machine.*`, exklusiver Betrieb in `src/app.cpp`,
   Ruhezeit und Abbruch, Nachrechnen danach; Rahmen im `Playroom` (Splash, Sterne).
7. **Konsole und Usecases:** Befehl zum Starten mit Seed und zum Beenden mit festem Ergebnis; neuer Usecase
   `minigame` für beide Stufen (Ergebnis wirkt, Abbruch zählt nicht, nachgerechnet); `a_day`, `care` und
   `rooms` anpassen, weil „Spielen“ dort sofort wirkt.
8. **Abnahme am Board:** Spielgefühl und Bildrate durch den Nutzer; `health`-Grenzen für
   Bildzeit und Speicher prüfen.
