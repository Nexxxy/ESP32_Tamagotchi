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
- **Hier stehen nur offene Fragen.** Beantwortete Fragen werden restlos
  gelöscht (auch keine Liste „beantwortet"); die Antwort wandert ins
  [[decisions|Entscheidungs-Log]] bzw. in den betroffenen Plan. Lücken in
  der Nummerierung heißen also „erledigt".
- Jede Frage nennt Optionen und eine **Empfehlung**; Zusatzinfos stehen
  direkt darunter.
- **Interaktiv durchgehen:** `/quest` führt Frage für Frage durch und
  schreibt die Antworten zurück, s. [[howto_quest]].

## Runde H — Betreuung ([[plan_sim]])

Offen sind die Zahlen und der Ort der Regel für die Betreuung
(Abgabe, langsamer Abbau, Abholen).

### H1 Regel: Mindestwerte der Betreuung und „einmal am Tag“

Heute (Abgabe-Werte) enden Fitness bei 40 = Nickerchen-Grenze und Spaß bei 10
= Langeweile-Grenze; das Tier ist nach dem Abholen sofort müde bzw. gelangweilt.
„Einmal am Tag“ prüft bisher nur das Sim-Kind.

- **A)** Minima über der Nickerchen- und Langeweile-Grenze (Satt 40, Fitness
  50, Spaß 20, im Balancing nachstellbar); „einmal am Tag“ gilt im Kern.
- **B)** Wie A, aber „einmal am Tag“ nur im Kind-Modell wie bisher.
- **C)** Minima genau auf den Grenzen (Fitness 40, Spaß 10) — das Tier kommt
  müde und gelangweilt zurück.

**Empfehlung:** A, weil das Kind nach der Schule mit einem wachen Tier spielen
soll und die Regel mit der Mindestdauer von 1 h dann auch im Kern greift.

## Runde G — Review von Werten, Spielregeln und Architektur ([[plan_sim]], [[plan_system]])

Entstanden aus drei Reviews nach S8 (Balancing-Werte mit eigenen
Simulator-Läufen, Game Loop und Design mit Konsolen-Szenarien,
SW-Architektur). Zahlen: Normal-Stufe, Profil „normal“, Standardwerte, sofern
nicht anders genannt.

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

## Runde A — Planung der Firmware-Architektur ([[plan_system]])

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

### A1 <Kurztitel>

<Die Frage in ein, zwei Sätzen, mit dem nötigen Kontext.>

- **A)** <Option> — <Konsequenz / Trade-off>
- **B)** <Option> — <Konsequenz / Trade-off>

**Empfehlung:** A, weil <Grund>.

Zusatzinfo: <was zur Entscheidung nötig ist; Verweise wie [[research_<topic>]]>
```
