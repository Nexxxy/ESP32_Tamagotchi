---
name: feature-finish
description: "Ein Feature abschließen: Entwurf docs/plan/draft_*.md und Code-Änderungen seit der Basis lesen, offene Fragen klären, Review-Vorschau im Chat, nach OK Konzept und Entscheidungen schreiben, einen gebündelten doc-sync-Lauf, Entwurf löschen, Link-Checker. Nutzen bei „Feature abschließen“, „Entwurf auflösen“, „/feature-finish“."
argument-hint: ""
---

# Feature abschließen — einmal festschreiben, Planung auflösen

**Prinzip:** Nach dem Abschluss bleibt von der Planung nichts übrig — kein
Entwurf, keine Plan-Note, kein Archiv. Es überleben nur das Ergebnis in der
Ist-Stand-Doku (`arch/`, `spec/`, `konzept/`, `howto/`, README) und die
Zeilen im Entscheidungs-Log (`docs/decisions/decisions.md`). Die Historie
steht in git.

Die Hauptsession macht das selbst (Rollenteilung aus `CLAUDE.md`); Git läuft
über `git-cmdr`, arch/spec/howto/README über **einen** `doc-sync`-Lauf.

## 1. Entwurf finden

`docs/plan/draft_*.md` suchen. Gibt es keinen: das sagen und enden. Sonst
den Entwurf vollständig lesen (Kopfzeile: Branch, `Basis <Commit>`).

## 2. Code-Änderungen holen

Den Subagenten `git-cmdr` die Änderungen seit der Basis holen lassen
(Git läuft laut `CLAUDE.md` über ihn): `git diff --stat <Basis>...HEAD`
plus die relevanten Hunks, außerdem **uncommittete Änderungen**
(`git status`, `git diff`). Mit Branch oder ohne — maßgeblich ist der
Basis-Commit aus dem Entwurfskopf. Daraus und aus dem Entwurf den
tatsächlichen Umfang ableiten; weicht er vom Abschnitt „Doku-Impact“ ab,
gilt der Diff.

## 3. Offene Fragen sortieren

Unbeantwortete Fragen unter `## Offene Fragen` im Entwurf:

- **Betrifft die Frage das Ergebnis dieses Features** → sie blockiert den
  Abschluss. Anbieten: `/quest draft`, danach hier weitermachen.
- **Folgefragen für spätere Features** → nach `docs/plan/open-questions.md`
  verschieben: Nummer behalten, neuer Abschnitt `## Runde <X> — <Anlass>`
  (bzw. vorhandene Runde ergänzen), Optionen + Empfehlung + Zusatzinfos
  mitnehmen. Die Zeile `Zuletzt vergebene Runde` dort nicht zurücksetzen.
  Die Zuordnung (Ergebnis-Frage oder Folgefrage) als Teil der Vorschau
  (Schritt 4) zeigen; im Zweifel den Nutzer fragen.

## 4. Review-Vorschau im Chat — VOR dem Schreiben

Noch nichts in `docs/` ändern. Im Chat auflisten:

- je betroffene Note **eine Zeile**: was sich ändert (konzept, arch, spec,
  howto, README),
- die **Entscheidungseinträge** für `decisions/decisions.md` (Entscheidung,
  Warum, Details-Links; auch verworfene Optionen),
- Fragen, die nach `open-questions.md` wandern (Nummern),
- Zeilen für `docs/plan/todo.md` (eine je Folge-Idee),
- zu löschende Dateien (mindestens der Entwurf).

Dann per `AskUserQuestion` um das **OK** bitten (OK / Änderungen /
Abbrechen). Ohne OK nichts schreiben.

## 5. Nach dem OK schreiben

1. **Konzept** (`docs/konzept/`) schreibt die Hauptsession selbst.
2. **Entscheidungen** schreibt die Hauptsession selbst nach
   `docs/decisions/decisions.md`: je Entscheidung eine Zeile **oben** in der
   Log-Tabelle, Format wie die vorhandenen Zeilen und `docs/doc-guide.md`
   §6 (Datum heute, Entscheidung, Warum, Details; Status akzeptiert bzw.
   verworfen; bestehende Zeilen nie ändern, bei Revision auf die ältere
   verlinken). **Entwurfs-lokale Nummern wie `E1` dürfen nicht
   vorkommen** — den Entwurf gibt es danach nicht mehr; Links auf den
   Entwurf ebenso nicht.
3. **Folgefragen** nach `open-questions.md` (Schritt 3), Folge-Ideen als
   Zeilen nach `docs/plan/todo.md`.
4. **arch/spec/howto/README** über **genau einen** `doc-sync`-Lauf. Der
   Auftrag beginnt mit `Abschluss von draft_<slug>` und enthält die
   Impact-Liste (Note → was ändern) plus die Diff-Zusammenfassung aus
   Schritt 2. Kein zweiter Lauf; fehlt etwas, die Lücke im selben Lauf
   nachliefern bzw. nach dessen Ende selbst klären.

## 6. Entwurf löschen, prüfen

1. Den Entwurf `docs/plan/draft_<slug>.md` löschen (kein Archiv, keine
   Umbenennung).
2. `python docs/_hooks/check_links.py` ausführen, Fehler beheben (auch
   Verweise auf den gelöschten Entwurf).

## 7. Commit

Fragen, ob `git-cmdr` committen (und ggf. den Feature-Branch mergen) soll.
Nie pushen, außer der Nutzer verlangt es ausdrücklich.

## Grenzen

- Keine Doku-Änderung vor dem OK in Schritt 4.
- Kein Code ändern — das Feature ist umgesetzt, hier wird nur die Doku
  festgeschrieben. Fehlt noch Code, zurück in die Entwurfsphase.
- Keine Changelog-Formulierungen („neu:“, „geändert am …“) in arch/spec;
  keine Testzahlen.
