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

## Runde Q — Szenenwechsel im Basis-Renderer ([[plan_system_gfx]])

### Q1 Animationen bei neu aufgebauter Szene

Heute startet jedes `endScene()` alle Animationen wieder bei Phase 1. Baut
der Game Core die Szene nur neu auf, weil sich ein Wert geändert hat (z. B.
ein Balken), springt die schlafende Katze jedes Mal auf Bild 1 zurück. In der
Demo baut die Status-Ansicht deshalb nur jede Sekunde neu auf (bei 2 fps).

- **A)** Eine gemeinsame Animationsuhr seit dem Start der Engine statt seit
  Szenenbeginn: Die Phase hängt nur von der Uhrzeit ab. Ein Neuaufbau ändert
  am Bild nur, was sich wirklich geändert hat, die Animationen laufen
  nahtlos weiter. Die API bleibt gleich, und alle Animationen mit derselben fps
  laufen im Gleichschritt.
- **B)** Einzelne Elemente nachträglich ändern (z. B.
  `engine.setBar(handle, wert)`), die Engine zeichnet nur dieses Rechteck neu.
  Das ist sparsamer als ein Vollbild, aber eine zweite Art, das Bild zu ändern,
  neben „Szene setzen“.
- **C)** So lassen: Werte ändern sich im Spiel nur etwa einmal je
  Spielminute, der Rücksprung fällt kaum auf.

**Empfehlung:** A. Das passt zum Szenenmodell aus O1 (der Core setzt nur das
Bild) und kostet nur eine Zeile in der Phasenformel. Animationen, die beim
Erscheinen bei Bild 1 anfangen müssen (später z. B. „Fressen“ einmal
abspielen), bekämen dafür eine eigene Option am Element. B bleibt als
späterer Ausweg, falls die Vollbilder zu teuer werden.

## Runde M — Anzeige und Bedienung des Spiels ([[plan_core]], [[konzept_spiel_bedienung]])

### M3 Tasten in den Zimmer-Varianten

Vorschlag für die Varianten, die das Konzept offen lässt:

| Variante | L | M | R |
|---|---|---|---|
| Ei | Status (nur die verbleibende Brutzeit als Balken) | nichts | Licht |
| Nachtschlaf, Nickerchen | Status | Aktionsmenü (jede Aktion weckt) | Licht |
| Betreuung | Sperrcode | Sperrcode | Sperrcode |
| Engel, Tot | nur Reset | nur Reset | nur Reset |

- **A)** So wie in der Tabelle.
- **B)** Wie A, aber in der Ei-Phase führt M ins Aktionsmenü mit nur
  „Zurück“, damit die Taste nicht tot wirkt.

**Empfehlung:** A. Das Ei braucht keine Pflege, eine stumme M-Taste ist dort
ehrlicher als ein leeres Menü. Nachts darf das Kind alles tun (Runde J), also
gibt es dort das volle Menü.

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
