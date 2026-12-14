---
name: feature-start
description: "Ein Feature oder eine Idee beginnen: Größe einschätzen (klein/mittel/groß), Branch und Entwurf anbieten, Entwurfsnote docs/plan/draft_<slug>.md anlegen und in den Planungsmodus gehen — nur planen, nichts umsetzen, bis der Nutzer Go gibt. Nutzen bei „Feature starten“, „neue Idee planen“, „/feature-start <Idee>“, „plane das mal“."
argument-hint: "<Feature- oder Problembeschreibung>"
---

# Feature starten — Größe einschätzen, Entwurf anlegen, Planungsmodus

Idee des Nutzers: `$ARGUMENTS`

Während ein Feature offen ist, gibt es genau **eine** bewegliche Note: den
Entwurf `docs/plan/draft_<slug>.md`. Die gültige Doku (`arch/`, `spec/`,
`konzept/`, `decisions/`) wird erst bei `/feature-finish` angefasst. Die
Analyse macht die **Hauptsession selbst** (Rollenteilung aus `CLAUDE.md`),
nicht ein Subagent.

## Verbindliche Regeln für diesen Turn

- **Kein Umsetzen in diesem Turn.** Code nur lesen und analysieren
  (Read/Grep/Glob; der read-only-Subagent `Explore` ist für breite Suchen
  erlaubt). Kein Aufruf von `implementer`, `doc-sync`, `git-cmdr` oder
  `release-agent` (Ausnahme: `git-cmdr` für den Branch, erst nach dem Ja des
  Nutzers, s. Schritt 4), kein Commit, keine Läufe, die etwas verändern.
  Die Umsetzung beginnt erst, wenn der Nutzer ausdrücklich Go gibt (z. B.
  „setz um“, „go“).
- **Geschrieben wird nur der Entwurf** (und, falls vorhanden, die Zeile
  `Zuletzt vergebene Runde` in `docs/plan/open-questions.md`, s. Schritt 6).
- **Auslegungsspielräume nie still selbst entscheiden.** Wo die Idee mehrere
  Lesarten zulässt oder eine Design-Entscheidung das Verhalten spürbar
  ändert: als offene Frage aufführen (bei wenigen klaren Optionen gern per
  `AskUserQuestion`, mit Empfehlung). Nur triviale, folgenlose Details
  darfst du selbst festlegen — dann im Entwurf als „Annahme“ kennzeichnen.

## Ablauf

### 1. Offener Entwurf?

Gibt es eine `docs/plan/draft_*.md`: dem Nutzer sagen, welche, und **keinen
zweiten anlegen** (es gibt höchstens einen offenen Entwurf). Anbieten:
den vorhandenen Entwurf weiterführen oder ihn mit `/feature-finish`
abschließen. Dann enden.

### 2. Idee verstehen

Betroffenen Code und Doku lesen (read-only), bis klar ist, wie groß die
Idee ist und wo die Auslegungsspielräume liegen. Nichts schreiben.

### 3. Größe einschätzen

Als **Vorschlag mit Begründung** an den Nutzer, keine eigenmächtige
Entscheidung:

| Stufe | Merkmal | Ablauf |
|---|---|---|
| klein | Einzeiler, Bugfix, eine Datei | kein Entwurf, kein Branch; normaler Workflow (`implementer`, danach `doc-sync` direkt wie bisher) |
| mittel | mehrere Dateien, klare Richtung | Entwurf, Branch optional |
| groß | Konzeptfragen, PoC nötig, mehrere Sitzungen | Entwurf, Branch empfehlen |

Bei „klein“ ist `/feature-start` hier fertig: Einschätzung nennen und
fragen, ob es im normalen Workflow weitergehen soll.

### 4. Nutzer fragen (`AskUserQuestion`, nie allein entscheiden)

- **Neuer Branch?** ja/nein; bei ja Namensvorschlag `feature/<slug>`.
  Angelegt wird er vom Subagenten `git-cmdr` — erst nach dem Ja.
- **Entwurf anlegen?** ja/nein (nur bei mittel/groß; bei „nein“ läuft der
  normale Workflow).

### 5. Entwurf anlegen (bei Ja)

Datei `docs/plan/draft_<slug>.md` (Slug: Kleinbuchstaben, Unterstriche),
nach der Vorlage `docs/_templates/plan.md`. Die nötige Struktur steht hier
trotzdem, damit der Skill für sich funktioniert:

```markdown
---
type: plan
topic: <aus dem Vokabular docs/topics.md>
status: aktiv
---

# Entwurf: <Titel>

> **Entwurf.** Einzige Stelle, an der während der Planung geschrieben wird.
> Zeigt den aktuellen Stand der Idee (überschreiben, nicht anhängen) und wird
> bei `/feature-finish` aufgelöst.
> Branch `feature/<slug>` · Basis `<kurzer Commit>`

## Ziel / Problem
## Lösungsskizze
## Entscheidungen (vorläufig)
## Offene Fragen
## Erkenntnisse
## Doku-Impact
## Tasks
```

- Kopfzeile: Branch (nur wenn einer angelegt wurde) und `Basis <Commit>`
  aus `git rev-parse --short HEAD` (nur lesend).
- **Ziel / Problem:** die Idee in eigenen Worten (Missverständnisse sollen
  sofort auffallen). **Lösungsskizze:** aktueller Stand, verworfene
  Alternativen mit einem Satz Begründung.
- **Entscheidungen (vorläufig):** je Eintrag Entscheidung + Warum; sie
  werden bei `/feature-finish` zu Zeilen in `decisions/decisions.md`.
- **Erkenntnisse:** Befunde aus PoCs, kurz.
- **Doku-Impact:** Notes, die beim Abschluss betroffen sind.
- **Tasks:** konkrete, in sich abgeschlossene Tasks für den `implementer`
  (betroffene Dateien + gewünschtes Verhalten), aber **nicht starten**.
- Grenze **~300 Zeilen**; darüber ist das Feature zu groß geschnitten.
- Wikilinks statt Pfade, keine Testzahlen, kein Changelog (`docs/doc-guide.md`).

### 6. Offene Fragen im Entwurf

Jede Frage als `### <Nr> <Titel>` unter `## Offene Fragen`, mit
**Optionen**, **Empfehlung** und nötigen **Zusatzinfos**. Lieber eine Frage
zu viel als eine stille Festlegung.

Nummerierung nach dem globalen Rundenschema (Buchstaben, Nummern werden nie
neu vergeben): nächsten freien Rundenbuchstaben aus der Zeile
`Zuletzt vergebene Runde: <X>` in `docs/plan/open-questions.md` nehmen und
diese Zeile aktualisieren. Fehlt die Zeile (sie wird anderswo ergänzt), den
nächsten Buchstaben bestimmen wie der Skill `/quest` bisher: nächster
Buchstabe nach dem höchsten in `open-questions.md` vorhandenen bzw. im
Entscheidungs-Log erwähnten. **Fragen eines offenen Entwurfs stehen nur im
Entwurf**, nicht in `open-questions.md`. Durchgehen mit `/quest draft`.

## Planungsmodus (gilt, solange der Entwurf existiert)

- Geschrieben wird nur der Entwurf; `arch/`, `spec/`, `konzept/`,
  `decisions/` und `open-questions.md` bleiben unberührt (einzige
  Ausnahme: die Zeile `Zuletzt vergebene Runde`).
- **Kein `doc-sync`.** `doc-sync` ändert in dieser Zeit nichts außerhalb des
  Entwurfs.
- **Keine Doku-Werkzeuge** (`check_links.py`, `befunde.py`); geprüft wird
  einmal bei `/feature-finish`.
- Den Entwurf nur aktualisieren, wenn es ein **Ergebnis** gibt
  (Entscheidung, PoC-Befund) — nicht bei Zwischenständen. Den aktuellen
  Stand **überschreiben**, keine Historie anhängen.
- Code und PoC dürfen entstehen und umgebaut werden — über den
  `implementer`, **erst nach dem Go des Nutzers**. Erkenntnisse kommen als
  kurzer Punkt in den Entwurf, nicht nach `research/`/`arch/`. Code ist
  optional: auch reine Planung und Konzeptarbeit läuft über einen Entwurf.

## Abschluss des Turns

Kompakte Zusammenfassung im Chat: Größeneinschätzung, was angelegt wurde
(Entwurf, Branch), und die **offenen Fragen** mit Nummern. Explizit
**keine Implementierung**, auch nicht „schon mal vorbereitend“ — der Ablauf
`implementer` → Tests startet erst nach ausdrücklichem Go. Hinweis auf
`/quest draft` zum Durchgehen der Fragen und `/feature-finish` zum
Abschluss.
