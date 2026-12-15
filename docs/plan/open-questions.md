---
type: plan
status: aktiv
hub: true
---

# Offene Fragen

Alle Fragen, die auf eine Antwort des Nutzers warten — an einem Ort, damit
jederzeit nachgesehen werden kann, was noch offen ist.

Zuletzt vergebene Runde: W

Regeln:

- **Nummerierung je Fragerunde mit Buchstabe:** Runde A → `A1`, `A2`, …;
  nächste Runde `B1`, …; nach `Z` folgen `AA`, `AB`, `AC` usw. Eine Nummer
  wird nie neu vergeben. Fragen im Chat tragen dieselbe Nummer.
- **Hier stehen nur offene Fragen.** Beantwortete Fragen werden restlos
  gelöscht (auch keine Liste „beantwortet"); die Antwort wandert ins
  [[decisions|Entscheidungs-Log]] bzw. in den offenen Entwurf. Lücken in
  der Nummerierung heißen also „erledigt".
- **Fragen eines offenen Entwurfs stehen nur im Entwurf**, nicht hier;
  durchgehen mit `/quest draft`.
- Jede Frage nennt Optionen und eine **Empfehlung**; Zusatzinfos stehen
  direkt darunter.
- **Interaktiv durchgehen:** `/quest` führt Frage für Frage durch und
  schreibt die Antworten zurück, s. [[howto_quest]].

## Runde W — Game-Core-Loop (Folgefragen)

### W7 Zeit ab PoC 3

Mit dem echten Spielkern auf dem Gerät (PoC 3) ist eine Spielminute eine echte
Minute; im Test passiert dann stundenlang wenig.

- **A)** Echtzeit, dazu ein Konsolenbefehl für Zeitraffer (`time warp <faktor>`).
- **B)** Fester Zeitraffer im PoC-Build.
- **C)** Nur Echtzeit.

**Empfehlung:** A: Die Regeln laufen wie im Spiel, und Prüfen geht trotzdem schnell.

Zusatzinfo: Tag/Nacht, Licht-Fenster und Schonzeit hängen an `local_time`;
der Zeitraffer muss klären, ob er auch die Uhrzeit des Spiels verschiebt.
Bisher gilt: `time warp <dauer>` springt nur die Spielzeit vorwärts (Fragerunde
U, U2 in [[decisions]]).

## Format einer Frage

Muster zum Kopieren — kein echter Eintrag. Neue Runden stehen über diesem
Abschnitt, die neueste zuoberst.

```markdown
## Runde A — <Anlass, z. B. Anzeige und Bedienung des Spiels>

### A1 <Kurztitel>

<Die Frage in ein, zwei Sätzen, mit dem nötigen Kontext.>

- **A)** <Option> — <Konsequenz / Trade-off>
- **B)** <Option> — <Konsequenz / Trade-off>

**Empfehlung:** A, weil <Grund>.

Zusatzinfo: <was zur Entscheidung nötig ist; Verweise wie [[research_<topic>]]>
```
