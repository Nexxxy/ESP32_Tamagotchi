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
