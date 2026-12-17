---
type: plan
status: aktiv
hub: true
---

# Offene Fragen

Alle Fragen, die auf eine Antwort des Nutzers warten — an einem Ort, damit
jederzeit nachgesehen werden kann, was noch offen ist.

Zuletzt vergebene Runde: Y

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

## Runde Y — Game-Core-Loop PoC 4 (Aktionen über die Tasten)

Aus dem Abschluss von PoC 3; nötig erst für PoC 4 ([[todo#Vorhaben]]).

### Y5 Spielen ohne Minispiel

Was bewirkt „Spielen“ im Aktionsmenü, solange es das Minispiel nicht gibt?

- **A)** zählt als voll gelungen (`play(1)`), kurz „coming soon“ – wie der
  Platzhalter im Konzept.
- **B)** Geschick zufällig.
- **C)** Geschick fest 0,5.

**Empfehlung:** A, so steht es im Konzept ([[konzept_spiel_bedienung#Platzhalter „coming soon“]]).

### Y6 Ergebnis-Bild nach einer Aktion

Was zeigt das Gerät nach der Auswahl einer Aktion?

- **A)** etwa 2 s Ergebnis-Bild im Zimmer (`PET_EATING`, `PET_BATH`,
  `PET_MEDICINE`, `PET_REFUSE`; Spielen und Sauber machen „coming soon“ als
  Text), dann das Zimmer.
- **B)** sofort zurück ins Zimmer wie in PoC 2 (X2), nur eine Log-Zeile.

**Empfehlung:** A. Das Konzept verlangt das Ergebnis-Bild; die Bilder gibt es
in LUXEL schon. Das Symbol für den Grund einer Ablehnung fehlt noch
(Bestellung), bis dahin nur Kopfschütteln.

### Y8 Sauber machen

Wie viele Häufchen entfernt „Sauber machen“ bis zum Saubermach-Minispiel?

- **A)** alle liegenden Häufchen auf einmal.
- **B)** eines je Auswahl (das älteste).

**Empfehlung:** A. Bis zum Saubermach-Minispiel ist „einmal sauber machen“
die natürliche Erwartung; der Kern räumt je Häufchen (`clean(q)`) – die
Firmware ruft es für alle.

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
