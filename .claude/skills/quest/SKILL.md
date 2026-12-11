---
name: quest
description: "Offene Fragen aus docs/plan/open-questions.md interaktiv im Chat durchgehen — Frage für Frage mit Kontext, Optionen und Empfehlung als Auswahldialog; Antworten werden direkt zurückgeschrieben (Frage löschen, Entscheidungs-Log, betroffener Plan). Nutzen bei „Fragen durchgehen“, „offene Fragen beantworten“, „/quest“, „/quest A“, „/quest A9 A12“, „/quest A18-23“."
argument-hint: "[Runde | Nummern | Bereich]  z. B. „A“, „A9 A12“, „A18-23“ — leer = alle"
---

# Offene Fragen interaktiv durchgehen

Auswahl des Nutzers: `$ARGUMENTS` (leer = alle offenen Fragen).

Quelle ist **`docs/plan/open-questions.md`** — Format und Nummernschema
stehen dort und in `CLAUDE.md`. Du führst den Nutzer im Chat durch die
Fragen, nimmst die Antworten auf und schreibst sie nach jeder Frage zurück.
Die Hauptsession macht das selbst (Planung/Analyse); keine Subagenten für
das Durchgehen.

## 1. Vorbereiten

1. `docs/plan/open-questions.md` lesen. Jede Frage ist ein
   `### <Nummer> <Titel>`-Abschnitt unter einer `## Runde <X> — …`-Überschrift.
   Das Muster im Abschnitt „Format einer Frage“ ist keine echte Frage.
2. Auswahl auflösen:
   - leer → alle Fragen in Dateireihenfolge,
   - Buchstabe(n) (`A`, `AB`) → ganze Runde,
   - Nummern (`A9 A12`) oder Bereich (`A18-23` bzw. `A18-A23`, Buchstabe
     beim Ende optional) → nur diese, soweit noch vorhanden. Nicht (mehr)
     vorhandene Nummern kurz nennen („A5 ist schon beantwortet“) und
     überspringen.
   - Gibt es keine offenen Fragen (oder keine aus der Auswahl), das sagen
     und enden.
3. Pro Frage den Kontext holen, auf den sie verweist (Wikilinks wie
   `[[plan_<topic>]]`, `[[research_<topic>#^9-1]]` → Note unter `docs/`
   lesen, nur den relevanten Abschnitt). So kannst du Rückfragen
   beantworten, ohne zu raten.
4. Kurze Übersicht in den Chat: wie viele Fragen, welche Nummern, Hinweis
   „Jederzeit ‚stopp‘ tippen zum Beenden — bereits Beantwortetes ist dann
   schon gespeichert.“ Keine Bestätigung abwarten, direkt mit der ersten
   Frage loslegen.

## 2. Eine Frage stellen

Für **jede** Frage, eine nach der anderen:

1. **Im Chat** eine kompakte Einordnung schreiben (3–8 Zeilen): worum es
   geht, die Optionen mit ihren Vor-/Nachteilen, die Empfehlung und das
   Warum. Erklärungsabschnitte („Erklärung (Nachfrage des Nutzers)“) in
   eigenen Worten knapp zusammenfassen, nicht abschreiben.
2. **Dann `AskUserQuestion`** aufrufen. Der Dialog kann den Chat verdecken —
   jede Frage muss für sich verständlich sein:
   - `question`: Nummer + Kern der Frage in einem Satz, z. B.
     „A3: In welchem Format sollen Exporte gespeichert werden?“
   - `header`: Nummer + Stichwort, max. 12 Zeichen („A3 Export“).
   - `options` (2–4): die **Empfehlung zuerst**, Label mit „(Empfohlen)“
     am Ende; danach die Alternativen aus der Datei; als letzte Option
     **„Überspringen“** („bleibt offen“), wenn noch Platz ist. Jede
     `description` nennt die Konsequenz bzw. den Trade-off in einem Satz.
   - Fragen ohne explizite Alternativen („Empfehlung: … Bitte bestätigen“):
     Optionen „Wie empfohlen (Empfohlen)“, die in der Datei genannte
     Alternative (falls vorhanden), „Genauer erklären“, „Überspringen“.
   - **Mehrteilige Fragen** (mehrere offene Unterpunkte in einer Frage oder
     eine angehängte Zusatzfrage): jeden Unterpunkt als eigenen Eintrag im
     `questions`-Array desselben Aufrufs (max. 4; mehr → auf zwei Aufrufe
     verteilen), `header` je Unterpunkt mit Nummer + Stichwort
     („A7 Teil 1“, besser ein sprechendes Wort).
   - Bei Optionen, die man sich besser **ansehen** als lesen kann
     (Layouts, Darstellungsvarianten, Datei-/Ordnerstrukturen,
     Config-Schnipsel, API-Formen): das `preview`-Feld mit einer kleinen
     ASCII-Skizze bzw. einem Code-Beispiel nutzen.
   - Die automatische Option „Other“ (Freitext) nicht selbst anlegen.

## 3. Antwort verarbeiten

- **Option gewählt** → Antwort steht fest, weiter mit Abschnitt 4.
- **„Überspringen“** → Frage bleibt unverändert offen, nächste Frage.
- **„Genauer erklären“ oder Rückfrage als Freitext** → im Chat ausführlich
  erklären (mit Kontext aus den verlinkten Notes, Beispielen, ggf. kleiner
  Skizze). Die Erklärung **in `open-questions.md` unter die Frage**
  schreiben (Muster: „Erklärung (Nachfrage des Nutzers):“ + Stichpunkte,
  bestehende Erklärung ergänzen statt doppeln), dann dieselbe Frage erneut
  stellen.
- **Freitext-Antwort** → in die Optionen übersetzen. Ist sie eindeutig:
  in einem Satz zurückspiegeln („Verstanden: B, aber mit …“) und
  übernehmen. Ist sie mehrdeutig oder widerspricht sie einer früheren
  Entscheidung aus `docs/decisions/decisions.md`: kurz nachfragen statt
  still auszulegen.
- **Antwort wirft neue Fragen auf** → nicht nebenbei klären, sondern als
  neue Frage mit der **nächsten freien Rundennummer** anlegen (nächster
  Buchstabe nach dem höchsten in `open-questions.md` vorhandenen bzw. im
  Entscheidungs-Log erwähnten; pro Skill-Durchlauf eine neue Runde; Nummern
  nie neu vergeben), mit Optionen + Empfehlung. Am Ende anbieten, sie
  gleich mit durchzugehen.
- **„stopp“ / „später“ / „genug“** → sofort zu Abschnitt 5.

## 4. Antwort zurückschreiben (nach jeder beantworteten Frage)

Sofort, nicht erst am Ende — bricht die Session ab, ist nichts verloren.

1. **`docs/plan/open-questions.md`**: den `###`-Abschnitt der Frage
   löschen. In der Runden-Einleitung die Zeile „Beantwortet und gelöscht:
   …“ um die Nummer ergänzen (anlegen, falls noch nicht vorhanden;
   Bereiche zusammenfassen: „A1–A3, A5–A9“). Ist die Runde danach leer,
   den ganzen `## Runde`-Abschnitt entfernen; sind gar keine Fragen mehr
   offen, steht dort „Derzeit sind keine Fragen offen.“
2. **Betroffener Plan** (meist der im Runden-Kontext verlinkte
   `docs/plan/plan_<topic>.md`, sonst `docs/plan/plan.md`): die Antwort
   dort einarbeiten, wo das Thema behandelt wird — als Festlegung
   formuliert, nicht als „Frage X wurde mit Y beantwortet“. Verweise auf
   die nun gelöschte Frage (`[[open-questions]] A9`, „Offene Punkte:
   A19–A21“) anpassen bzw. entfernen. Betrifft die Antwort schon gebauten
   Ist-Stand (arch/spec), das nur als Folge-Hinweis notieren — arch/spec
   zieht `doc-sync` nach der Umsetzung nach.
3. **`docs/decisions/decisions.md`**: **eine** Zeile pro Durchlauf, oben in
   der Log-Tabelle. Bei der ersten Antwort anlegen, mit jeder weiteren
   ergänzen. Muster:
   `| <heute> | **Fragerunde A: <Festlegung> (A1); <Festlegung> (A3)** (akzeptiert) | A1 Empfehlung übernommen: <Grund>. A3 Entscheidung des Nutzers statt der Empfehlung: <Grund> | [[plan_<topic>]], [[open-questions]] A1, A3 |`
   Spalte *Warum* = je Nummer die Begründung (Empfehlung übernommen + deren
   Grund bzw. der Grund des Nutzers), Spalte *Details* = betroffene
   Plan-Notes + Nummern. Bestehende Zeilen nie ändern; revidiert eine
   Antwort eine ältere Entscheidung, das im neuen Eintrag sagen
   (Regeln: `docs/doc-guide.md` §6).

Datumsfreiheit und Altstand-Verbot gelten für arch/spec, nicht für Pläne —
trotzdem keine Changelog-Formulierungen („neu:“, „geändert am …“).

## 5. Abschluss

1. `python docs/_hooks/check_links.py` ausführen, Fehler beheben.
2. Zusammenfassung im Chat:
   - beantwortet: Nummer → Antwort (je eine Zeile),
   - übersprungen / noch offen: Nummern,
   - neu angelegte Fragen (Nummern) mit Angebot, sie direkt durchzugehen,
   - Folgen für die Planung (z. B. „Damit ist T3 umsetzbar“, „A7 → vor
     T5 klären“) — nur Hinweise, **nichts umsetzen**.
3. Wurde mindestens eine Frage beantwortet: Commit der Doku-Änderungen über
   den Subagenten `git-cmdr` — ohne Rückfrage nur, wenn `CLAUDE.md` der
   Hauptsession eigenständige Commits erlaubt, sonst den Commit anbieten.
   Nie pushen. Nachricht z. B. „Offene Fragen A9, A10, A12 beantwortet“.

## Grenzen

- Nur Fragen durchgehen und Doku pflegen — kein Code, kein `implementer`,
  keine Umsetzung „schon mal vorbereitend“.
- Keine eigene Entscheidung an Stelle des Nutzers: was unbeantwortet
  bleibt, bleibt offen.
- Empfehlungen nicht neu erfinden; hältst du eine bestehende Empfehlung
  inzwischen für falsch (neue Erkenntnis aus dem Kontext), das in der
  Einordnung offen sagen und die Option entsprechend begründen.
