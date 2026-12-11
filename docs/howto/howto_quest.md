---
type: howto
topic: betrieb
status: aktuell
---

# Offene Fragen mit /quest durchgehen

Anleitung. Imperativ, ausführbar, ohne Hintergrunderklärung — wer das WARUM
sucht, findet es in [[decisions]], die Fragen selbst in [[open-questions]].

## Voraussetzungen

- Offene Fragen stehen nummeriert in [[open-questions]] (Format: Abschnitt
  „Format einer Frage" dort).
- Der Projekt-Skill liegt unter `.claude/skills/quest/SKILL.md`.

## Ablauf

1. Skill im Chat aufrufen:
   - `/quest` — alle offenen Fragen
   - `/quest A` — eine ganze Runde
   - `/quest A9 A12` — einzelne Fragen
   - `/quest A18-23` — ein Bereich (gleichbedeutend mit `A18-A23`)
2. Je Frage erscheint eine kurze Einordnung im Chat und ein Auswahldialog:
   Empfehlung zuerst, dazu die Alternativen, „Genauer erklären" und
   „Überspringen" (Frage bleibt offen). Freitext ist ebenfalls möglich.
3. Nach jeder Antwort schreibt der Skill sofort zurück:
   - Die Frage wird aus [[open-questions]] gelöscht, die Zeile
     „Beantwortet und gelöscht" ergänzt.
   - Die Antwort wird in den betroffenen Plan eingearbeitet.
   - Eine Zeile im [[decisions|Entscheidungs-Log]] hält den Durchlauf fest.
4. „stopp" tippen beendet den Durchlauf; bereits Beantwortetes ist
   gespeichert.
5. Zum Schluss prüft der Skill die Links und fasst zusammen: beantwortet,
   noch offen, neu aufgeworfene Fragen. Die Doku-Änderungen werden
   committet bzw. der Commit angeboten (je nach Commit-Regel in
   `CLAUDE.md`).

## Wenn etwas schiefgeht

- Nummer nicht gefunden: Die Frage ist schon beantwortet und gelöscht —
  die Lücke in der Nummerierung heißt „erledigt".
- Antwort mehrdeutig: Der Skill fragt nach, statt still auszulegen.
- Neue Frage aus einer Antwort: Sie bekommt die nächste freie Rundennummer
  und kann direkt im Anschluss durchgegangen werden.
