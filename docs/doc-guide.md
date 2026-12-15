---
type: meta
status: aktuell
hub: true
---

# Dokumentationsleitfaden

Die verbindlichen Spielregeln für diesen Vault. Einstieg: [[index]].

## 1. Typen — was gehört wohin

| Typ | Frage | Zeitform | Ordner |
|---|---|---|---|
| `arch` | Wie ist es gebaut? (Module, Datenfluss) | Präsens, datumsfrei | `arch/` |
| `spec` | Was gilt verbindlich? (Verträge, Formate, Scope) | Präsens, datumsfrei | `spec/` |
| `decision` | Warum so und nicht anders? | Vergangenheit, chronologisch | `decisions/` |
| `research` | Was haben wir gemessen/gelernt? | Vergangenheit, mit Datum | `research/` |
| `plan` | Was kommt? | Futur, Ziel-Status je Task | `plan/` |
| `howto` | Wie führe ich X aus? | Imperativ | `howto/` |
| `konzept` | Wie soll das Spiel sein? (Spielidee, Mechaniken, Erlebnis) | Präsens, Zielbild; offene Punkte markiert | `konzept/` |
| `meta` | Doku über die Doku | — | Wurzel |

### Die Ist-Stand-Regel (arch und spec)

**`arch` und `spec` beschreiben ausschließlich, wie es JETZT ist.** Kein
Altstand, kein Zeitpunkt, an dem etwas beschlossen wurde. Konkret verboten:

- Datumsangaben jeder Art („seit 2026-07-16", „Stand 2026-07-29")
- Entstehungsgeschichte („ursprünglich fünf Werte, inzwischen vier",
  „vorher hartkodiert", „bisher synchron", „seither entkoppelt")
- Phasen- und Runden-Nummern als Zeitmarker („Phase 4b", „NEU")

**Erlaubt ist genau eine Ausnahme: die Referenz.** Wo man nachlesen kann,
warum etwas so ist, darf verlinkt werden — `[[decisions]]`, ein Befund
`[[research_<topic>#^9-12]]`. Die Referenz trägt das Datum, der Fließtext
nicht.

Falsch: „Der Cache läuft seit 2026-07-17 über einen Index, vorher über
einen Voll-Scan."
Richtig: „Der Cache läuft über einen Index (s. [[decisions]])."

Wird etwas geändert, werden die betroffenen Notes nachgezogen: kleine
Änderungen ohne Entwurf **im selben Arbeitsschritt**, Features mit Entwurf
**einmal bei `/feature-finish`** (s. [[#Entwürfe und Planungsmodus]]).
Grundsatz: Die Doku stimmt an Merge-Punkten, auf `main` immer. Veraltete
Doku ist schlimmer als keine.

`_hooks/check_links.py` prüft das: Datumsangaben in arch/spec sind ein
Fehler, Altstand-Formulierungen eine Warnung mit Fundstelle.

Der Altstand-Check ist wortbasiert und trifft auch korrekte Prosa — ein
„**bisher** angeforderte Anzahl" ist ein Laufzeitzähler, „alte Datei
**vorher** gelöscht" eine Reihenfolge, „**ursprünglicher** Wert" eine
Feldsemantik. Ob ein Wort die Doku-Historie meint oder den Ist-Zustand des
laufenden Systems, entscheidet der Mensch. Eine so geprüfte Zeile bekommt
den Marker `<!-- altstand-ok -->` und wird übersprungen; in Obsidian ist der
Kommentar unsichtbar. Den Marker sparsam setzen — er ist die Ausnahme, nicht
der bequeme Weg an der Regel vorbei.

**Historie steht in git.** Es gibt keinen Changelog. Was sich wann geändert
hat, beantwortet `git log` — die Doku beschreibt den Ist-Stand, nicht den
Weg dorthin. Das *Warum* einer Änderung ist davon unberührt und gehört nach
[[decisions]].

**Keine Testzahlen** („Suite: N passed", „+N Tests") — nirgends, auch nicht
in `plan/`. Ob die Suite grün ist, sagt der Testlauf, nicht die Doku; eine
notierte Zahl ist beim nächsten Task ohnehin falsch. Dasselbe gilt für
veränderliche Bestandszahlen (Datensätze, Dateimengen, Suite-Größen) in
`arch`/`spec` — die liefert das System selbst bzw. der Testlauf, nicht die
Doku.

**Keine gemessenen Größen** in `arch`/`spec`/`howto`/`konzept`: keine
Image-, Flash-, RAM- oder Heap-Belegung, keine Ersparnis („rund 100 KB
kleiner“), keine Objekt- oder Downloadgrößen. Jede kleine Code-Änderung
macht solche Zahlen falsch; messen lässt sich jederzeit neu (Build-Ausgabe,
Log `mem`). Erlaubt sind **festgelegte** Werte, die selbst Vorgabe sind:
Partitionstabelle, Flash-Größe des Chips, konfigurierte Puffer, Grenzen und
Defines. Messwerte als Beleg einer Entscheidung stehen datiert in
[[decisions]] bzw. `research/`.

### Die Zahlen-Regel (konzept)

**Konzept-Notes nennen für Parameterwerte den Pfad aus
`tools/sim/schema/params.json`, nie die Zahl** (z. B. `abbau.satt`,
`alter.baby.haeufchen_alle`): Zahlen stehen nur in der Konfiguration, damit im
Text kein Wert ihr widersprechen kann. Der Satz sagt qualitativ, was passiert,
der Pfad verweist auf den Wert. Als Text bleiben Bedien-Details der Firmware
ohne Parameter, Ziel-Größen des Balancings und Stückzahlen. **Messwerte**
(Todesraten, Pflegeminuten, Quoten) gehören nach `research/` — das Konzept
verlinkt den Befund. Einstieg: [[konzept_spiel#Wo die Zahlen stehen]].

## 2. Frontmatter — verbindlich für jede Note

```yaml
---
type: arch          # arch|spec|decision|research|plan|howto|konzept|meta
topic: system       # Subsystem, s. u. — entfällt bei Hubs
status: aktuell     # aktuell|aktiv|abgeschlossen
---
```

- **`type`** bestimmt den Ordner. Beide müssen zusammenpassen.
- **`topic`** ist die Querverbindung zwischen den Typ-Ordnern. Das
  Vokabular steht in [[topics]]. Ein neues Topic wird in [[index]] und
  [[topics]] eingetragen, bevor es vergeben wird, sonst entsteht ein
  Synonym-Wildwuchs.
- **`status`**: `aktuell` für Ist-Stand-Notes, `aktiv` für laufende Pläne
  und Konzepte in Arbeit, `abgeschlossen` für erledigte.
- **`hub: true`** markiert Hub-Notes. Nur die tragen kein `topic`.
- Kein `updated:`-Feld — Obsidian kennt `file.mtime`, das pflegt niemand
  von Hand.

## 3. Bases statt Handarbeit

Jede Hub-Note bindet eine `.base` ein, die ihren Ordner aus dem Frontmatter
auflistet. Daraus folgt:

- **Index-Tabellen werden nicht gepflegt.** Eine neue Note taucht auf,
  sobald ihr Frontmatter stimmt.
- **Es gibt keine Orphans.** Eine Note kann nicht aus dem Index fallen,
  weil es keinen handgepflegten Index gibt.
- **Hub-Notes bleiben kurz**: Einordnung in Prosa, ein paar
  Einstiegs-Links, dann die Base. Keine Detail-Tabellen.

Die Base ersetzt nicht das Verlinken im Fließtext. Wo eine Note inhaltlich
auf eine andere Bezug nimmt, wird verlinkt — dafür sind Backlinks da.

## 4. Namen und Links

- **Dateinamen**: `<typ>_<topic>.md`, flach im Typ-Ordner, keine weitere
  Ordnertiefe. Geschnittene Teile heißen `<typ>_<topic>_<teil>.md`.
  Einzige Ausnahme: der Entwurf `draft_<slug>.md` (nur in `plan/`).
- **Links sind Wikilinks**: `[[arch_<topic>]]`. Kein Pfad, keine `.md`.
- **Alias nur, wenn er etwas hinzufügt**: `[[arch_<topic>|das Subsystem]]`
  ja — ein Alias, der bloß den Dateinamen wiederholt, nein.
- **Abschnitte**: `[[arch_<topic>#Überschrift]]`.
- **Befunde**: über Block-ID, z. B. `[[research_<topic>#^9-12]]`. Die
  9.x-Nummerierung ist über alle research-Notes hinweg stabil und wird
  fortlaufend vergeben; Zitierform im Text bleibt „research_<topic> 9.12".
- Links auf **Code oder Dateien außerhalb des Vaults** bleiben normale
  Markdown-Links — sie sind Verweise, keine Vault-Navigation.
- Wikilinks in Inline-Code oder Codeblöcken (wie die Beispiele hier) sind
  Beispiele, keine Links — der Link-Checker überspringt sie.

## 5. Größe — wann geschnitten wird

Eine Note bleibt unter **rund 400 Zeilen**. Konzept-Notes werden früher
geschnitten, sobald ein Abschnitt ein eigenes Thema trägt, nicht erst an der
Grenze (`konzept_spiel` → `konzept_spiel_<teil>`, s. [[konzept_spiel]]). Wächst sie darüber, wird sie
entlang ihrer Abschnitte geschnitten; die ursprüngliche Note bleibt unter
ihrem Namen als **Subsystem-Hub** bestehen und verlinkt die Teile.

Das hat einen praktischen Grund: Eine Detailänderung soll eine Note von
200 Zeilen anfassen, nicht eine von 2.000. Das gilt für Menschen wie für
Agenten.

## 6. Entscheidungen (ADR-Stil)

Jede Entscheidung bekommt eine Zeile **oben** in der Log-Tabelle von
[[decisions]] — mit Datum, Warum und Link. Status: **vorgeschlagen**,
**akzeptiert** oder **abgelöst**.

Entscheidungen werden **nie gelöscht**. Bei einer Nachfolge-Entscheidung
wird der Status auf „abgelöst" gesetzt, mit Link auf die ablösende. Auch
verworfene Optionen und „bewusst nicht gebaut" sind Entscheidungen und
stehen hier gleichberechtigt.

## Entwürfe und Planungsmodus

Ein Feature läuft über **einen Entwurf**, nicht über mehrere Plan-Notes. Die
Entscheidungen dahinter stehen in [[decisions]].

**Start mit `/feature-start <Idee>`.** Die Hauptsession schätzt die Größe ein
(ein Vorschlag an den Nutzer, keine eigene Entscheidung):

| Stufe | Merkmal | Ablauf |
|---|---|---|
| klein | Einzeiler, Bugfix, eine Datei | kein Entwurf, kein Branch; doc-sync direkt |
| mittel | mehrere Dateien, klare Richtung | Entwurf, Branch optional (fragen) |
| groß | Konzeptfragen, PoC nötig, mehrere Sitzungen | Entwurf, Branch empfehlen (fragen) |

Branch und Entwurf werden nie automatisch angelegt, sondern auf Nachfrage.

**Der Entwurf** liegt als `plan/draft_<slug>.md`; es gibt **höchstens einen**
(ein zweiter Start verweist auf den offenen). Er ist kurz (Grenze rund
**500 Zeilen**, darüber ist das Feature zu groß geschnitten) und zeigt den
Stand der Idee: überschreiben statt anhängen, nur bei Ergebnissen
aktualisieren, nicht bei Zwischenständen. Kopf: Branch (falls vorhanden) und
`Basis <Commit>`. Abschnitte: Ziel bzw. Problem, Lösungsskizze,
Entscheidungen (vorläufig), Offene Fragen, Erkenntnisse aus dem PoC,
Doku-Impact, Tasks. Vorlage: `_templates/plan.md`.

**Planungsmodus** gilt, solange ein Entwurf existiert:

- Geschrieben wird nur der Entwurf; `arch/`, `spec/`, `konzept/`,
  `decisions/` und [[open-questions]] bleiben unberührt. Kein doc-sync.
- Keine Doku-Werkzeuge (Link-Checker, `befunde.py`); geprüft wird einmal bei
  `/feature-finish`.
- Fragen eines offenen Entwurfs stehen nur im Entwurf; `/quest draft` geht sie
  durch ([[howto_quest]]).
- Code und PoC dürfen entstehen, Erkenntnisse kommen als kurzer Punkt in den
  Entwurf, nicht nach `research/` oder `arch/`. Code ist kein Muss: auch reine
  Planung und Konzeptarbeit läuft so.

**Abschluss mit `/feature-finish`:** Entwurf und Diff seit der Basis lesen,
offene Ergebnis-Fragen klären, Vorschau im Chat, nach dem OK des Nutzers
schreibt die Hauptsession Konzept und Entscheidungen, ein **gebündelter**
doc-sync-Lauf zieht arch/spec/howto/README nach, der Entwurf wird gelöscht,
der Link-Checker läuft.

**Nach dem Abschluss bleibt von der Planung nichts übrig** — kein Entwurf,
keine Plan-Note, kein Archiv. Was bleibt, ist das Ergebnis in der
Ist-Stand-Doku und das Warum im Log. Die Historie steht in git.

## 7. Pläne auflösen

Es gibt kein Archiv. Ein abgeschlossenes Vorhaben wird in die
Ist-Stand-Doku eingearbeitet (`arch/`, `spec/`, `konzept/`, `howto/`), das
Warum kommt ins Log [[decisions]], offene Reste werden Zeilen in [[todo]].
Danach werden Pläne und Reviews **gelöscht**; ihren letzten Stand holt man bei
Bedarf aus git.

## 8. Werkzeuge

Alle laufen aus dem Vault-Wurzelverzeichnis (`docs/`), nur mit der
Python-Standardbibliothek:

- **`_hooks/check_links.py`** — prüft jeden Wikilink gegen existierende
  Notes, Überschriften und Block-IDs; prüft Frontmatter gegen das Vokabular
  aus Abschnitt 2 und meldet zu große Notes. Für Entwürfe gilt: höchstens
  ein `plan/draft_*.md` (sonst Fehler), ein `draft_*.md` außerhalb von
  `plan/` ist ein Fehler, ein Entwurf über rund 500 Zeilen ein Hinweis.
  **Testzahlen** („N Tests", „Tests: N", „+N Tests", „N passed") sind in
  jeder Note ein Fehler — diese Prüfung kennt keinen Ausnahme-Marker. **Satzreste** in arch/spec —
  eine Zeile, die mit einem Komma oder mit `und**` beginnt — meldet er als
  Hinweis, dort ist beim Entfernen einer Datumsangabe etwas stehengeblieben.
  Exit 2 bei Fehlern. Läuft als SubagentStop-Hook nach jedem doc-sync-Lauf.
  **Er soll schweigen, wenn alles in Ordnung ist** — ein Werkzeug, das immer
  etwas meldet, wird zu Hintergrundrauschen und verdeckt den Tag, an dem es
  zu Recht anschlägt.
- **`_hooks/befunde.py`** — vergibt Block-IDs an die 9.x-Befunde und
  erzeugt den Index in [[research]]. Nach jedem neuen Befund laufen lassen;
  `--check` prüft nur.
- **`_hooks/split.py`** — schneidet zu große Notes entlang ihrer
  Überschriften (s. Abschnitt 5). Die Gruppierung wird im Skript
  deklariert, damit ein Schnitt nachvollziehbar und wiederholbar ist.
- **`_templates/`** — Vorlagen je Typ für den Templates-Core-Plugin.

In der Entwurfsphase laufen die Werkzeuge nicht; geprüft wird einmal bei
`/feature-finish`.

## 9. Pflege durch den doc-sync-Agenten

Der `doc-sync`-Agent zieht die Doku nach Code-Änderungen nach. Er hält sich
an diesen Leitfaden, ändert nur die von der Änderung betroffenen Stellen und
formuliert korrekte Abschnitte nicht um. Er legt keine Ordner an.

In der Entwurfsphase (es existiert eine `plan/draft_*.md`) ändert er nichts
außerhalb des Entwurfs. Einzige Ausnahme ist der Abschluss-Lauf: Beginnt der
Auftrag mit `Abschluss von draft_<slug>`, arbeitet er die mitgelieferte
Impact-Liste ab.
