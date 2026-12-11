---
type: plan
status: aktiv
hub: true
---

# Offene Fragen

Alle Fragen, die auf eine Antwort des Nutzers warten — an einem Ort, damit
jederzeit nachgesehen werden kann, was noch offen ist.

Regeln:

- **Nummerierung je Fragerunde mit Buchstabe:** Runde A → `A1`, `A2`, …;
  nächste Runde `B1`, …; nach `Z` folgen `AA`, `AB`, `AC` usw. Eine Nummer
  wird nie neu vergeben. Fragen im Chat tragen dieselbe Nummer.
- **Beantwortete Fragen werden hier gelöscht.** Die Antwort wandert ins
  [[decisions|Entscheidungs-Log]] bzw. in den betroffenen Plan. Lücken in
  der Nummerierung heißen also „erledigt".
- Jede Frage nennt Optionen und eine **Empfehlung**; Zusatzinfos stehen
  direkt darunter.
- **Interaktiv durchgehen:** `/quest` führt Frage für Frage durch und
  schreibt die Antworten zurück, s. [[howto_quest]].

## Runde G — Review von Werten, Spielregeln und Architektur ([[plan_sim]], [[plan_system]])

Entstanden aus drei Reviews nach S8 (Balancing-Werte mit eigenen
Simulator-Läufen, Game Loop und Design mit Konsolen-Szenarien,
SW-Architektur). Zahlen: Normal-Stufe, Profil „normal“, Standardwerte, sofern
nicht anders genannt. G1–G9 betreffen Spielregeln, G10–G14 die Architektur.

### G1 Regel: Spiel-Sperre unter HP 80

Spielen geht erst ab HP 80. Fällt HP darunter, sinkt Spaß unter 10
(Langeweile), Langeweile blockiert die Erholung, HP kommt nie zurück über 80.
Gemessen: Das aktive Kind liegt auf Schwer im Median 90 % des Lebens unter
HP 80; Langeweile ist die häufigste Todesursache (61–89 % der Tode bei
aktiv/normal). Eine Zufallskrankheit reicht, um auch ein perfekt gepflegtes
Tier hineinzuschicken.

- **A)** `spielen_ab_hp` auf 50 (= Krank-Grenze, passt zur Konzept-Tabelle
  „krank, mag nicht spielen“). Getestet mit 60: Schwer aktiv 1,8 → 0,3 %
  Tod, Langeweile-Anteil an den Toden 61 → 8 %, etwa 7 min Pflege mehr je
  Tag; 50 wirkt praktisch gleich.
- **B)** Langeweile blockiert die Erholung nicht mehr.
- **C)** Unter HP 80 ein ruhiges Spiel mit weniger Spaß.

**Empfehlung:** A, weil es die Falle schließt und zum Konzept passt.

### G2 Regel: Medizin trägt das Tier allein

Der Heil-Buff gibt 30 HP/h unabhängig von Mängeln; alle Mängel zusammen
kosten auf Normal 23 HP/h. Konsolen-Test: nur alle 30 min Medizin, sonst
nichts → Engel nach 17 Tagen mit Satt, Spaß, Hygiene dauerhaft 0.

- **A)** Der Buff heilt nur, solange kein Hunger- und kein Schmutz-Mangel
  besteht.
- **B)** `medizin_hp` auf höchstens 15 (dann: nur Medizin 100 % Tod, volle
  Pflege 9 % statt 6 % Tod).
- **C)** Höchstens 1–2 Medizin je Tag.

**Empfehlung:** A, weil Medizin dann hilft, aber Pflege nicht ersetzt.

### G3 Regel: Allein-Schutz endet durch bloßes Hinschauen

Der Schutz (HP fällt nicht unter 30) beginnt nach 120 min ohne Blick, jeder
Blick beendet ihn — auch ein Tastendruck in der Schultasche. Test: Start
HP 60, 6 h ohne Pflege: ohne Blick HP 30, ein Blick nach 2,5 h HP 13,5,
zwei Blicke tot. Das Kind lernt „nicht hinschauen“.

- **A)** Nur eine Pflege-Aktion beendet den Schutz, kein Blick.
- **B)** Nach dem Ende 30–60 min Schonfrist mit dem bisherigen Boden.
- **C)** So lassen.

**Empfehlung:** A, weil Hinschauen nie schaden darf.

### G4 Regel: „Licht an“ und die Morgenlücke 7–8 Uhr

Im Kern gibt es keine Aktion „Licht an“, die Lampe geht nur um 8:00 an. Von
7:00 (Ende der Schonzeit) bis 8:00 schläft das Tier ungeschützt, das Kind
kann es nicht per Licht wecken. Ersatztest `taghell_ab` 07:00: Ultra aktiv
7,8 → 1,5 % Tod.

- **A)** „Licht an“ in den Kern (weckt nach mehr als 1 min Licht, wie im
  Konzept) und ins Kind-Modell als Morgenritual; Taghell bleibt 8:00.
- **B)** Wie A, aber Licht weckt in der Schonzeit nicht (kein versehentliches
  Wecken nachts).
- **C)** Nur `taghell_ab` auf 07:00.

**Empfehlung:** B, weil das Konzept-Ritual dann geht und ein Blick nachts
das Tier nicht aus Versehen weckt.

Zusatzinfo: Die Lampe prüft heute „Uhrzeit == 8:00“; das wird mit G10 ein
Übergang (vorher < 8:00, jetzt ≥ 8:00), sonst bleibt sie bei einer
übersprungenen Minute aus.

### G5 Regel: Betreuung — einmal am Tag, Werte beim Abgeben und Abholen

Die Abgabe hebt Satt/Fitness/Spaß sofort auf 40/40/10 und räumt alle
Häufchen weg; „einmal am Tag“ prüft nur das Sim-Kind, nicht der Kern
(Abgeben und sofort Abholen = Notfall-Reset). In der Betreuung sinkt Fitness
bis 40 = Nickerchen-Grenze: nach dem Abholen geht genau eine Spielrunde,
dann Mittagsschlaf (Nickerchen um 14 Uhr 68 %), Spaß 10 = Langeweile-Grenze.

- **A)** „Einmal am Tag“ im Kern; Untergrenzen begrenzen nur den Abbau statt
  sofort anzuheben; in der Betreuung sinkt Fitness nicht (Ruhe), Spaß-Boden
  20.
- **B)** Nur „einmal am Tag“ im Kern, Werte wie heute.
- **C)** Wie A, aber Fitness-Boden 70 statt „sinkt nicht“.

**Empfehlung:** A, weil das Kind nach der Schule mit einem wachen Tier
spielen soll und die Betreuung kein Reset-Knopf ist.

### G6 Regel: Häufchen und Schmutz während das Kind schläft

Rund drei Viertel des Schmutzes je Häufchen fallen an, während das Tier
schläft (Nachtschlaf, Nickerchen, 7–8 Uhr). Die Toleranz-Uhr (HP-Verlust
nach 60 min) läuft auch in der Schonzeit; das Baby hat morgens bis zu 3
Häufchen und verliert ab 7:00 sofort HP. Getestet: Schmutz 5 statt 10
Pkt./h trifft fast die Schwierigkeits-Ziele (Normal 3,2 / Schwer 25,1 /
Ultra 49,5 % Tod für „normal“).

- **A)** In der Schonzeit ruhen Schmutz und Toleranz-Uhr (Häufchen dürfen
  entstehen); Schmutz bleibt 10 Pkt./h.
- **B)** In der Schonzeit entsteht kein Häufchen (wie in der Betreuung).
- **C)** Nur den Schmutz auf 5 Pkt./h senken.

**Empfehlung:** A, weil das Kind nachts nichts tun kann und der Morgen
trotzdem zeigt, was in der Nacht passiert ist.

### G7 Design: Rückmeldung beim Sauber machen

Sauber machen gibt +0 Hygiene (deine Wahl). Die Wirkung (Schmutz hört auf,
HP-Verlust nach 60 min bleibt aus) ist unsichtbar; für ein Kind fühlt es
sich nutzlos an.

- **A)** +0 bleibt; das Display zeigt Gestank-Wölkchen am Häufchen und
  Fliegen, sobald der HP-Verlust beginnt — beides verschwindet beim
  Wegmachen.
- **B)** Sauber machen gibt +5 Hygiene (ohne messbaren Einfluss auf das
  Balancing).
- **C)** A und B.

**Empfehlung:** A, weil die Wirkung dann sichtbar wird, ohne die Regel zu
ändern.

### G8 Design: Schwierigkeit und Krankheit

Schwer und Ultra wirken heute fast nur über den HP-Verlust-Faktor und
verstärken die Spiel-Sperre (G1). Der Abbau-Faktor wirkt kaum; der
Krankheits-Faktor gar nicht (Krankheit wird sofort mit Medizin geheilt;
`krankheit_chance=0` ändert Schwer von 29,4 auf 28,5 % Tod).

- **A)** Erst G1–G6 umsetzen, dann Schwer/Ultra in einer Balancing-Runde
  über HP-Verlust und Abbau auf die Ziele (5/25/46 % für „normal“) stellen;
  den Krankheits-Faktor streichen.
- **B)** Wie A, aber den Krankheits-Faktor wirksam machen (z. B. Medizin auf
  Ultra schwächer).

**Empfehlung:** A, weil ein Regler ohne Wirkung nur verwirrt.

### G9 Design: Fortschritt, Todesursache, Aus-Zeit

Für 6- bis 12-Jährige fehlen Zwischenziele über 17 Tage (Säule 5: nichts
bleibt zwischen Leben). Beim Tod zeigt das Gerät nur Kreuzchen-Augen. Nach
langer Aus-Zeit (Ferien, leerer Akku) stehen Satt/Spaß/Hygiene auf 0, beim
Einschalten kostet das sofort 15–23 HP/h.

- **A)** Engel-Zähler als Sterne im Nachtfenster (wenige Bytes, Ausnahme zu
  Säule 5) und Stufenwechsel als kleiner „Geburtstag“; Tot-Bild mit
  Ursachen-Symbol; in der Aus-Zeit Boden 20 für Satt und Spaß und 30 min
  Schonfrist nach dem Einschalten.
- **B)** Nur Tot-Bild mit Ursache und Aus-Zeit-Regeln; Säule 5 bleibt
  streng.
- **C)** So lassen.

**Empfehlung:** A, weil ein sichtbarer Erfolg über mehrere Leben motiviert
und ein leerer Akku nicht das Tier töten soll.

### G10 Architektur: Kern-Plan vor der Firmware-Spiellogik

Kein Plan bringt die Spiellogik in die Firmware. Der Kern rechnet die
Uhrzeit aus dem Alterszähler (falsch nach jeder Aus-Zeit, Sommerzeit,
Drift); Aus-Modus, Speichern/Laden des Tiers, Betreuung „einmal am Tag“ und
„Licht an“ fehlen; späte Begrenzung und Tagesregeln stecken in Konsole und
Sim-Kind statt im Kern.

- **A)** Neuer Plan `plan_core` (vor F5, F12, F15): `GameSession` (Regeln,
  Zufall, Tier; `advanceTo(wanduhr, modus)`, `act(...)` mit
  Ablehnungsgrund), Wanduhr von außen samt EU-Sommerzeit im Kern, Aus-Modus,
  `save()`/`restore()` bitgenau mit Balancing-Hash, Firmware-Anbindung,
  SIL-Tests (Speichern/Laden in jeder Minute = gleicher Hash).
- **B)** Die Punkte als Tasks in [[plan_system]] einhängen.

**Empfehlung:** A, weil das ein eigener, im SIL testbarer Block ist und
[[plan_system]] schon an der Längengrenze liegt.

### G11 Architektur: Zufall von Tier und Kind trennen

Tier und Sim-Kind ziehen aus einem Zufallsstrom (Erbe der JS-Bitgleichheit).
Daraus folgt der „spekulative Lockstep“ mit `draw`, `stop=rng`, `set rng`
— am Gerät rund 1000–2500 Rundläufe je Leben.

- **A)** Eigener Zufallsstrom für das Tier (in der `GameSession`), eigener
  für das Kind; Protokoll und Test-Kind werden einfacher, die Hashes einmal
  neu eingefroren.
- **B)** So lassen (funktioniert, bitgleich).

**Empfehlung:** A zusammen mit G10, weil der HIL-Test am Gerät deutlich
weniger Rundläufe braucht und das Protokoll schlanker wird.

### G12 Architektur: Spielzeit-Basis im Scheduler

Der geplante Scheduler (MicroTimerLib 2) hat drei Zeitbasen. Mit G10 würde
jede Schleife `session.advanceTo(wanduhr)` aufrufen; Live-Takt, Nachrechnen
nach dem Schlaf und Zeitsprung wären ein Weg.

- **A)** Scheduler nur mit Echtzeit- und Wanduhr-Timern; die Spielzeit führt
  die `GameSession`.
- **B)** Drei Zeitbasen wie geplant.

**Empfehlung:** A, weil die Spielregeln dann an genau einer Stelle laufen.

### G13 Hardware: Strom und Akku

Kein Task misst Strom oder Akku. Das MP3-Modul hängt dauerhaft an 5 V, die
LED des RTC-Moduls brennt; Ruhestrom von Board, Wandler und MP3 (typisch
um 10 mA) bestimmt die Laufzeit mehr als der Light Sleep. Bei leerem Akku
droht eine Neustart-Schleife, weil jeder Start 5 s WLAN zieht.

- **A)** Task „Strom und Akku“: Ruhestrom messen, MP3-Modul per GPIO und
  MOSFET abschaltbar, Spannungsteiler an GPIO32/33 (ADC1), Akku-Anzeige,
  kein OTA-Fenster unter einer Schwelle.
- **B)** Erst messen, dann entscheiden.

**Empfehlung:** A, weil „läuft mehrere Tage“ sonst unbelegt ist.

### G14 Werkzeug: Fachtests im Test-Kommando

Das Test-Kommando ist `.\bz.ps1 build //...`; die Regel-Tests laufen nur
mit `bz run //tools/sim:test`. Ein Regelfehler, der die eingefrorenen Hashes
bricht, besteht das offizielle Kommando.

- **A)** Eine Bazel-Regel führt `test.exe` beim Build aus und schreibt eine
  Stempel-Datei; damit prüft `bz build //...` auch die Regeln (kein Bash,
  kein `bazel test`).
- **B)** So lassen.

**Empfehlung:** A, weil Agenten sich an das Test-Kommando halten.

## Runde C — Die Eule als dritte Tierart ([[konzept_spiel#Das Tier]])

Entstanden aus der Antwort auf A8: Die Eule ist die dritte Tierart neben
Kätzchen und Hund, mit denselben Werten und Regeln. Offen sind die zwei
Stellen, an denen sich die Tiere unterscheiden.

Beantwortet und gelöscht: C2

### C1 Konzept: Futter der Eule

Kätzchen bekommen Fisch, Hunde einen Knochen; das ist die „richtige
Mahlzeit“ im Futter-Menü ([[konzept_spiel_werte#Futter]]). Was frisst die
Eule?

- **A)** Maus — das typische Eulenfutter, sofort erkennbar, als Pixel-Sprite
  einfach. Manche Kinder finden eine gefressene Maus vielleicht traurig.
- **B)** Wurm — harmloser, ebenfalls einfach zu zeichnen, aber weniger
  typisch für Eulen.
- **C)** Körner bzw. Beeren — ganz harmlos, aber für Eulen untypisch.

**Empfehlung:** A, weil das Futter das Tier erkennbar machen soll wie Fisch
und Knochen.

## Runde A — Planung der Firmware-Architektur ([[plan_system]])

Beantwortet und gelöscht: A1–A6, A8–A13

### A7 Format der Platzhalter-Grafiken

- **A)** Text-Raster: ein Zeichen je Pixel, Palette im Dateikopf, beim Build
  in C-Arrays umgesetzt (Python-Standardbibliothek).
- **B)** PNG-Import gleich mitbauen.

**Empfehlung:** A jetzt (diff-bar, im Editor zeichenbar); PNG-Import, sobald
echte Grafiken kommen.

## Format einer Frage

Muster zum Kopieren — kein echter Eintrag. Neue Runden stehen über diesem
Abschnitt, die neueste zuoberst.

```markdown
## Runde A — <Anlass, z. B. Planung von [[plan_<topic>]]>

Beantwortet und gelöscht: A2, A4–A5

### A1 <Kurztitel>

<Die Frage in ein, zwei Sätzen, mit dem nötigen Kontext.>

- **A)** <Option> — <Konsequenz / Trade-off>
- **B)** <Option> — <Konsequenz / Trade-off>

**Empfehlung:** A, weil <Grund>.

Zusatzinfo: <was zur Entscheidung nötig ist; Verweise wie [[research_<topic>]]>
```
