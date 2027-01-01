---
type: plan
topic: spiel
status: aktiv
---

# Entwurf: Weltraum-Shooter

> **Entwurf.** Einzige Stelle, an der während der Planung geschrieben wird.
> Zeigt den aktuellen Stand der Idee (überschreiben, nicht anhängen) und wird
> bei `/feature-finish` aufgelöst.
> Branch `feature/poc8_shooter` · Basis `168fd50`

## Ziel / Problem

Das zweite Minispiel neben dem Hindernislauf, im Geist der alten
Seitwärts-Shooter (Vorbild: Tubular Worlds). Ein Raumschiff fliegt von links
nach rechts durch den Weltraum und schießt dabei ständig. Der Spieler steuert
nur die Höhe und zündet Superbomben. Lustige Gegner zerplatzen, Felsen muss man
ausweichen, am Ende wartet ein Endgegner. Drei Sterne gibt es nur, wenn er
besiegt ist.

Mit zwei Spielen wird die Zufallsauswahl beim „Spielen“ zum ersten Mal echt.

## Lösungsskizze

### Steuerung

| Taste | Wirkung |
|---|---|
| L halten | nach oben |
| R halten | nach unten |
| M drücken | Superbombe: eine zum Start, höchstens zwei im Vorrat |
| (nichts) | Dauerfeuer läuft von selbst |

L und R zugleich: Das Schiff bleibt auf seiner Höhe. Die waagerechte Position
ist fest, nahe am linken Rand. Extras sammelt man ein, indem man hindurchfliegt;
sie kommen zu fester Zeit auf zufälliger Höhe. Das Schiff startet mit zwei
Herzen, jeder Treffer kostet eines; ohne Herz ist die Runde vorbei.

### Ablauf der Runde

| Zeit | Was passiert |
|---|---|
| 0 bis 10 s | kleine Gegner einzeln, gerade Flugbahn, ein Treffer genügt |
| etwa 10 s | Extra: Doppelschuss, bleibt bis zum Rundenende |
| 10 bis 20 s | Gegner in Wellenlinien, dazu Felsen, die normale Schüsse nicht zerstören: ausweichen |
| etwa 20 s | Extra: eine Superbombe |
| 20 bis 38 s | Gegner, die langsam zurückschießen, dichtere Wellen |
| etwa 37 s | Extra: ein Herz, nur wenn eines fehlt |
| etwa 40 s | der Endgegner kommt: fliegt auf und ab, schießt Salven mit einer Lücke |
| Endgegner besiegt | Schlusspose, Runde sofort zu Ende, drei Sterne |
| 60 s | Der Endgegner fliegt davon, höchstens zwei Sterne |

**Erfolg:** die überstandene Zeit im Verhältnis zu 60 s, höchstens 99 %. 100 %
gibt es nur mit besiegtem Endgegner, auch wenn er vor 60 s fällt. Unter 24 s ist
das ein Stern, wer den Endgegner erreicht, hat zwei sicher.

### Schüsse getrennt von den Akteuren

Die Bühne fasst 12 Akteure. Schüsse zählen dort nicht mit: `Stage` bekommt eine
eigene, einfache Liste (Vorschlag: 20 Einträge, eigene und gegnerische
zusammen) aus Ort und Art, ohne `id`, Aktion und Animationsuhr. `visu` zeichnet
jeden Schuss als kleines LUXEL-Rechteck. LUXEL bleibt dafür unverändert; eine
schönere Schuss-Grafik kann der Grafik-Entwickler später liefern.

Budget der Szene (64 Elemente je Bild), solange alles Kästen sind: 12 Akteure zu
je zwei Elementen, 20 Schüsse, Kulisse und Anzeige passen hinein, mit
eingeblendeten Trefferboxen gerade noch.

Verworfen:

- **Schüsse als Akteure:** 12 wären sofort voll, und jeder Schuss schleppte eine
  Animationsuhr mit, die er nicht braucht.
- **Gleich die Limits in LUXEL erhöhen:** technisch billig, braucht aber die
  Freigabe des Grafik-Entwicklers und ist mit der eigenen Liste nicht nötig.
  Bleibt die Reserve, falls 12 Akteure nicht reichen.

### Was am Minispiel-System wächst

| Stelle | Änderung |
|---|---|
| `Stage` | Schussliste; Bombenvorrat (`bombs`, `maxBombs`, 0: keine Anzeige); Energie des Endgegners |
| `visu` | Schüsse, Bombenvorrat (neben den Herzen) und Energie des Endgegners (Balken über ihm) zeichnen |
| `kArenaSize` | größer als 128 Byte; Schätzung 384 (Schüsse, Gegner, Zeitplan) |
| `Session::kMaxPlayMs` | von 60 auf 65 s, weil die Schlusspose zu den 60 s dazukommt |
| Konsole | `minigame pick <spiel>\|random`: legt fest, welches Spiel das Menü startet. Ohne das wäre der Usecase `minigame` mit zwei Spielen vom Zufall abhängig |

Rundenablauf, schnelle Tasten, Sterne und Verbuchung bleiben unverändert.

### Codenamen für die Grafik

Die Namen sagen, was ein Ding tut, nicht, was es darstellt: Das Motiv wählt der
Grafik-Entwickler. Fest ist nur: Weltraum mit Raumschiff, lustige Gegner, die
zerplatzen. Bis zur Lieferung stehen Kästen mit Namen da.

| Art | Namen |
|---|---|
| Dinge | `Ship`, `Flyer` (gerade), `Wobbler` (Wellenlinie), `Gunner` (schießt), `Rock`, `ExtraShot`, `ExtraBomb`, `ExtraHeart`, `Boss`, `Blast` (Druckwelle der Superbombe) |
| neue Aktionen | `Burst` (zerplatzen), `Shoot`; sonst die vorhandenen (`Fly`, `Hit`, `Win`, `Lose`, `Idle`) |
| Kulisse | `Space`: dunkel und ruhig, wenige Sterne (wichtig für die Bildrate) |
| Titelbild | `SpaceShooter` |

### Annahmen

Ohne Rückfrage festgelegt, jederzeit änderbar:

- Spiel-`id` `space_shooter`, Code in `src/minigames/space_shooter/`.
- Wer einen Gegner rammt, verliert ein Herz, und der Gegner zerplatzt. Danach
  ist das Schiff kurz unverwundbar, wie im Hindernislauf.
- Die Superbombe räumt alle Gegner und gegnerischen Schüsse ab, auch Felsen; Extras
  bleiben. Den Endgegner kostet sie etwa ein Drittel seiner Energie. Gezeigt wird
  sie als schmale Druckwelle, die in etwa 0,4 s vom Schiff zum rechten Rand läuft
  und abräumt, was sie erreicht; nie als Blitz über das ganze Bild (Flackern,
  Bildrate). Direkt am Schiff wirkt sie sofort.
- Die drei Extras haben eigene Namen, damit man sie am Bild unterscheiden kann.
- Der Endgegner zeigt seine Energie als kleinen Balken über sich und kündigt jede
  Salve sichtbar an. Die Salve ist ein Fächer mit einer Lücke. Ab etwa 37 s kommen
  keine anderen Gegner mehr.
- Die Energie des Endgegners ist so bemessen, dass ein ordentlicher Spieler ihn
  auch ohne Bombe in etwa 12 von 20 s schafft.
- Felsen zielen auf die Höhe, auf der das Schiff gerade fliegt. Wer nichts tut,
  verliert also früh und kommt nicht durch Dauerfeuer allein weit.
- Für alle gleich schwer, dieselbe Wirkung auf Spaß und Fitness wie der
  Hindernislauf, obwohl die Runde länger dauern kann.
- Eine Runde ist aus Seed und Tasten wiederholbar, gerechnet wird in ganzen
  Zahlen und in Schritten von 20 ms.

## Entscheidungen (vorläufig)

- **AM1 Thema:** Weltraum mit Raumschiff, lustige Gegner, die zerplatzen.
  Vorgabe des Nutzers.
- **AM2 Endgegner:** ja, und nur wer ihn besiegt, bekommt drei Sterne. Dafür darf
  dieses Spiel bis zu 60 s dauern. Die Konzeptregel „höchstens 40 s“ wird zu „je
  Spiel eine Höchstdauer, nie über 60 s“; der Hindernislauf bleibt bei 40 s.
  Vorgabe des Nutzers.
- **AM3 Wolken-Schießen:** bleibt als eigene Idee im Konzept, der Shooter ersetzt
  es nicht. Vorgabe des Nutzers.
- **Steuerung:** L hoch, R runter, M Superbombe, Dauerfeuer. Vorgabe des Nutzers:
  So muss kein Knopf ständig gedrückt sein.
- **Schüsse als eigene Liste der Bühne**, getrennt von den Akteuren. Wunsch des
  Nutzers; Begründung und Verworfenes oben.
- **Extras (AM4):** Doppelschuss, eine Superbombe und kurz vor dem Endgegner ein
  Herz, falls eines fehlt. Empfehlung übernommen: Das Herz gibt auch kleineren
  Kindern eine Chance gegen den Endgegner. Verworfen: ohne Herz; keine Extras.
- **Superbomben (AM5):** eine zum Start, höchstens zwei im Vorrat; die zweite
  bringt das Extra. Empfehlung übernommen: Die Bombe bleibt etwas Besonderes, und
  Aufsparen für den Endgegner lohnt sich. Verworfen: drei zum Start, sie würden
  den Endgegner fast allein besiegen.
- **Herzen (AM6):** zwei, wie im Hindernislauf. Empfehlung übernommen: Das
  Extra-Herz vor dem Endgegner gleicht die längere Runde aus. Verworfen: drei
  Herzen.
- **Motive (AM7):** Der Grafik-Entwickler entscheidet frei, wie Gegner und
  Endgegner aussehen; bestellt werden Größen, Bewegungen und der Rahmen aus AM1.
  Entscheidung des Nutzers statt der Empfehlung (Glibber-Aliens). Verworfen:
  Glibber-Aliens oder Ballon-Monster fest vorgeben.
- **Erfolg (AM8):** nur die überstandene Zeit, 100 % nur mit besiegtem Endgegner.
  Empfehlung übernommen: leicht zu verstehen und wie im Hindernislauf. Verworfen:
  Abschüsse mitzählen, ohne Text ist dann kaum zu erkennen, warum ein Stern fehlt.
- **Doppelschuss (AM9):** bleibt auch nach einem Treffer bis zum Rundenende.
  Empfehlung übernommen: gemütlicher, ein Treffer kostet schon ein Herz.
  Verworfen: Verlust beim Treffer.
- **Branch und Entwurf:** eigener Branch `feature/poc8_shooter` von `main`.
- **Nebenbei auf diesem Branch, Gestank und Fliegen:** Über jedem Häufchen, das
  schon schadet, stehen Gestank-Wölkchen und Fliegen. Auftrag des Nutzers, die
  Bilder lagen in LUXEL bereit.
- **Nebenbei auf diesem Branch, Ursache beim Geist:** Neben dem Geist steht bis zum
  Reset das Symbol des Mangels, der am meisten HP gekostet hat (Hunger, Müdigkeit,
  Langeweile, Schmutz; Häufchen zählen als Schmutz), auf einem dunklen Schild, weil
  braune Symbole vor der Tür verschwinden. Das Krankheits-Symbol (Totenkopf) kommt
  nur ohne bekannte Ursache, im Spiel also nicht: Krankheit senkt HP nie auf 0.
- **Nebenbei auf diesem Branch, gelieferte Grafik eingebaut:** Die grünen Plus der
  Medizin kommen aus dem zweiten Partikel-Erzeuger von LUXEL und laufen neben
  Seifenblasen und Staub; beim Zimmerwechsel verschwinden alle Teilchen. Die Lampe im
  Krankenzimmer ist an und aus ein eigenes Bild, an mit Lichtschein, auch am Tag, weil
  man sie auf der weißen Wand sonst kaum erkennt.

## Offene Fragen

(keine)

## Erkenntnisse

- **Bildrate heute:** Der Hindernislauf läuft am Board mit 42 bis 47 Bildern/s,
  im Mittel rund 20 ms je Bild, die längsten Bilder brauchen rund 52 ms (Log des
  debugMonitors). Dauerhaft so lange Bilder ergäben nur etwa 19 Bilder/s.
- **Messung des Shooters am Board** (Demo, Seed 7, ganze Runde): 50 Bilder/s,
  längstes Bild 29 ms, sowohl mit Lastphase (im Mittel 4,3 ms je Bild) als auch mit
  Superbombe, Extras und Endgegner (im Mittel 2,8 ms). Das Ziel ist erreicht, die
  Schussliste ist also kein Problem. Der Demo-Spieler besiegt den Endgegner schnell;
  ein langer Kampf mit vielen Salven ist am Board noch nicht gemessen. Gemessen ist
  nur der Stand mit Kästen auf ruhendem Grund; eine scrollende Kulisse und echte
  Figuren kosten mehr (der Hindernislauf braucht mit seiner Kulisse rund 21 ms). Mit
  der bestellten Grafik wird deshalb noch einmal gemessen.
- **Wovon sie abhängt:** LUXEL sendet nur geänderte Rechtecke, höchstens 32 je
  Bild. Bei mehr fasst es Bereiche zusammen und zeichnet mehr als nötig. Viele
  bewegte Dinge und eine unruhige Kulisse kosten deshalb am meisten.
- **Spieltempo:** Es hängt nicht an der Bildrate, fehlende Schritte werden
  nachgeholt.
- **Grafik geliefert** (LUXEL `ade9c15`, `baed7bd`): Der Katalog meldet keine fehlenden
  Namen. Im Simulator fehlt in je 200 Runden nie ein Element, höchstens 37 von 64
  sind belegt (mit Trefferboxen).
- **Messung am Board mit Grafik** (Demo, Seed 7, ganze Runde): 49,8 Bilder/s, im
  Mittel 6,8 ms je Bild, längstes Bild 30 ms; das Ziel ist erreicht. Die schnelleren
  Formen in LUXEL helfen überall: Hindernislauf 50 statt rund 44 Bilder/s, längstes
  Bild 34 statt 52 ms; Entwicklung Baby → Kind 30 statt rund 140 ms.
- **Kosten höherer Limits in LUXEL** (Schätzung aus dem Code): 16 statt 12
  Akteure rund 150 Byte RAM, je weiteres Szenen-Element rund 50 Byte.
- **Demo-Spieler und Reaktionszeit:** Mit 100 ms Verzug kommt er nur sicher durch,
  weil er den Verzug kennt und vorausplant. Rein reaktiv verlor er einzelne
  Runden. Ob das Spiel für Kinder fair ist, zeigt erst das Probespiel.
- **Szenen-Budget:** Der ungünstigste Fall des Shooters mit Grafik, Trefferboxen und
  dem Energiebalken des Endgegners belegt 58 von 64 Elementen.
- **Dauer des Endgegners** (54 Energie, Bombe 18, gerechnet mit halber
  Trefferquote): Doppelschuss ohne Bombe rund 12 s, mit zwei aufgesparten Bomben
  rund 4 s; Einzelschuss mit einer Bombe rund 16 s und damit knapp, ohne Bombe in
  der Zeit nicht zu schaffen. Ob er mit zwei Bomben zu schnell fällt, zeigt das
  Probespiel.
- **Bombe gegen Salve:** Trifft die Druckwelle den Endgegner, verliert er auch die
  Salve, die er gerade ankündigt.
- **Trefferboxen (B × H):** `Ship` 32 × 20, `Flyer` 26 × 20, `Wobbler` 28 × 22,
  `Gunner` 32 × 24, `Rock` 28 × 28, Extras 24 × 24, `Boss` 64 × 56, `Blast`
  16 × 204; Schüsse 10 × 5 (eigene) und 7 × 7.

## Doku-Impact

- [[konzept_spiel_minispiele]]: Regel zur Höchstdauer, Ablauf der Runde, neuer
  Abschnitt zum Shooter; Wolken-Schießen bleibt
- [[konzept_spiel]], [[konzept_spiel_werte]]: Höchstdauer 40 s
- [[spec_minigame]]: Schussliste, Bombenvorrat, Speicher, Zeitgrenze, neue Namen,
  Abschnitt zum Shooter
- [[arch_minigame]], [[arch_firmware]], [[arch_build_host]]: neuer Ordner, Tests
- [[spec_visu]], [[arch_visu]]: Schüsse und Bombenvorrat
- [[arch_firmware_konsole]]: `minigame pick`
- [[spec_test]], [[howto_test]]: neuer Usecase
- [[decisions]]: Entscheidungen von oben
- Lampe im Krankenzimmer, Plus-Partikel, Status-Symbol: [[spec_visu]], [[arch_visu]],
  [[konzept_spiel_grafik]] (`EFFECT_HEALING` ist kein Platzhalter mehr)
- [[todo]]: Liste der weiteren Minispiele; die Bestellung des grünen Plus streichen
  (geliefert), ebenso den Punkt zum 140-ms-Bild der Entwicklung; die Ideen „Geist-Ende“ und „Gestank-Wölkchen und Fliegen“ streichen
- Gestank, Fliegen und Ursache beim Geist: [[spec_visu]] (`setPoo` mit Zahl der
  schädlichen Häufchen, Symbol beim Geist), [[arch_visu]], [[konzept_spiel_leben]]
  und [[konzept_spiel_grafik]] (Müdigkeit als Ursache, Krankheit entfällt),
  [[arch_spielablauf]] (Logzeilen `game: poo_harmful=`, `game: death cause=`),
  [[spec_test]] (`care`, `neglect`)

## Tasks

Stand: 1 bis 5 sind umgesetzt, im Simulator geprüft und am Board gemessen. Die
Bestellung aus 6 (`proposals/grafik-bestellung/`) ist geliefert, eingebaut und
am Board gemessen. Offen ist 7.

1. **Rahmen erweitern.** `src/core/minigame/stage.h/.cpp` (Schussliste mit `addShot`,
   `bombs`, `maxBombs`), `minigame.h` (`kArenaSize`), `session.h` (`kMaxPlayMs` 65 s),
   `src/visu/visu.cpp/.h` (Schüsse über den Akteuren, Bombenvorrat neben den
   Herzen). `libs/LUXEL` bleibt unberührt. Der Hindernislauf verhält sich
   unverändert, `tools/fw/test_minigame.cpp` ist ergänzt.
2. **Spiel ohne Endgegner.** `src/minigames/space_shooter/` mit Schiff, Dauerfeuer,
   Gegnerarten, Felsen, Treffern, Herzen und Demo-Spieler, dazu die Namen in
   `stage.h/.cpp`, `registry.cpp`, `tools/fw/catalog.cpp`. `minigame pick
   <spiel>|random` in `src/commands.cpp` und `src/app.cpp`; die Usecases `minigame`
   und `minigame_run` legen ihr Spiel ausdrücklich fest, `test_minigame.cpp` rechnet
   mit zwei Spielen.
3. **Messung am Board** (startet der Nutzer): `minigame demo space_shooter` mit
   Kästen und voller Schussliste. Ziel: im Mittel mindestens 30 Bilder/s, längstes
   Bild höchstens 60 ms. Sonst weniger Schüsse oder Gegner, danach erst Limits oder
   Zeichnen in LUXEL mit dem Grafik-Entwickler besprechen. Nach dem Einbau der
   Grafik wiederholen.
4. **Superbombe, Extras, Endgegner** wie in der Lösungsskizze, samt Wertung und
   Schlusspose.
5. **Tests.** `tools/fw/test_space_shooter.cpp`: wiederholbar aus dem Seed, der
   Demo-Spieler besiegt den Endgegner bei vielen Seeds auch mit 100 ms Verzug, ohne
   Tastendruck endet die Runde mit einem Stern, die Grenzen für Akteure und Schüsse
   werden nie überschritten. Usecase `tests/usecases/uc_space_shooter.txt` für beide
   Stufen.
6. **Grafik bestellen.** Liste aus `bz run //tools/fw:catalog` samt Größen der
   Trefferboxen, den Bewegungen und der Bitte um eine ruhige Kulisse an den
   Grafik-Entwickler; das Motiv der Gegner wählt er selbst.
7. **Probespiel am Board** (Nutzer) und Stellwerte nach Gefühl anpassen.
