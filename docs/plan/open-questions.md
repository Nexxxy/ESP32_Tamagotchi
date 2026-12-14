---
type: plan
status: aktiv
hub: true
---

# Offene Fragen

Alle Fragen, die auf eine Antwort des Nutzers warten — an einem Ort, damit
jederzeit nachgesehen werden kann, was noch offen ist.

Zuletzt vergebene Runde: Q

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

## Runde M — Anzeige und Bedienung des Spiels (Vorhaben „Spielkern auf dem Gerät“ in [[todo]], [[konzept_spiel_bedienung]])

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
## Runde A — <Anlass, z. B. Anzeige und Bedienung des Spiels>

### A1 <Kurztitel>

<Die Frage in ein, zwei Sätzen, mit dem nötigen Kontext.>

- **A)** <Option> — <Konsequenz / Trade-off>
- **B)** <Option> — <Konsequenz / Trade-off>

**Empfehlung:** A, weil <Grund>.

Zusatzinfo: <was zur Entscheidung nötig ist; Verweise wie [[research_<topic>]]>
```
