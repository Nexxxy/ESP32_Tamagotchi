---
type: spec
topic: spiel
status: aktuell
---

# Spec: Austauschformat des Tasten-Diagramms

Das Markdown-Format, in dem der Editor [`tasten_diagramm.html`](../../tools/html-helper/tasten_diagramm.html)
Diagramme exportiert und importiert (`type: tasten-diagramm`). Präsens,
datumsfrei. Die Bedienung des Editors steht in [[howto_tasten_diagramm]]; das
Spielkonzept, das damit zu einem Zustands- und Tastendiagramm wird, in
[[konzept_spiel]]; die State Machine, die das Format für das Spiel beschreibt
(Screen- und Pet-Ebene), in [[spec_state_machine]].

## Aufbau der Datei

````markdown
---
type: tasten-diagramm
---
# Tasten-Diagramm

## Knoten

### <Name>
- pos: <x>, <y>
- ebene: pet

<Beschreibung, mehrere Zeilen; entfällt samt Leerzeile, wenn leer>

## Übergänge

| Quelle | Auslöser | Ziel | Beschreibung | Bedingung |
|---|---|---|---|---|
| Hauptmenü | L | Status | | |
| Hauptmenü | L+R 5s | Reset | | Tier steht am Ende |
| Schlüpfen | T 5s | Baby | Ei schlüpft | |
| Krank | - | Tot | Tier stirbt | |
````

- **Knoten:** ein Abschnitt `### <Name>` je Knoten, darunter die Zeile
  `- pos: <x>, <y>` (Position auf der Zeichenfläche), optional die Zeile
  `- ebene: pet` und optional die Beschreibung als Freitext.
- **Übergänge:** eine Tabelle mit den fünf Spalten Quelle, Auslöser, Ziel,
  Beschreibung, Bedingung. Quelle und Ziel verweisen per Name auf einen Knoten.
- Knotennamen sind eindeutig.

## Knoten

Jeder Knoten liegt auf einer **Ebene**: `screen` (Bildschirm, Menü; Vorgabe) oder
`pet` (Zustand des Tieres). Die Ebene steht in der Zeile `- ebene: pet`, die direkt
nach `- pos:` folgt (die Reihenfolge der beiden Zeilen ist beim Import beliebig).
Ohne die Zeile gilt `screen`; der Export schreibt sie **nur bei `pet`**, damit
Dateien ohne Pet-Knoten unverändert bleiben. Eine unbekannte Ebene liest der Import
als `screen` und meldet eine Warnung.

## Übergangsarten

Die zweite Spalte der Tabelle (Auslöser) kennt vier Arten:

| Auslöser | Art | Beispiel | Beschreibung |
|---|---|---|---|
| `L`, `M`, `R` | Druck | `M` | optional |
| `<Tasten> <n>s` | Halten (eine Taste oder eine Kombination, mit `+` verbunden) | `L+R 5s`, `M 6s` | optional |
| `T <n>s` | Timer: so lange im Zustand | `T 3s` | optional |
| `-` | Ereignis (Spielübergang ohne Taste) | `-` | Pflicht, z. B. „Tier stirbt“ |

- **Halten:** Die Tasten werden normalisiert auf die Reihenfolge L, M, R (`R+L`
  wird zu `L+R`), ohne Doppelte.
- **Sekunden `<n>`:** eine Zahl größer 0 und höchstens 86400, mit höchstens drei
  Nachkommastellen (mehr wird gerundet). In Dateien gilt nur der Dezimalpunkt
  (die Eingabefelder des Editors nehmen auch ein Komma).
- **Bedingung** (fünfte Spalte): Freitext (ein Guard, z. B. `Stufe < GRAND`), für
  jede Art; leer heißt „immer“.
- **Eindeutigkeit:** Je Quell-Knoten darf jede Kombination aus Auslöser und
  Bedingung höchstens einmal vorkommen. Derselbe Auslöser mit verschiedenen
  Bedingungen ist erlaubt (z. B. `T 5s [Stufe < ADULT]` und `T 5s [Stufe = ADULT]`).
  Ereignisse sind je Quelle beliebig oft erlaubt.
- Selbstschleifen (Quelle gleich Ziel) sind erlaubt.

## Export

- Zeilenende LF, `pos` mit ganzen Zahlen.
- Die Tabelle hat immer fünf Spalten.
- Reihenfolge der Übergänge: nach Quell-Knoten (in der Knotenreihenfolge der
  Datei), dann je Quelle Druck in der Folge `L`, `M`, `R`, dann Halten, dann
  Timer, dann Ereignisse; innerhalb einer Art in der Reihenfolge des Modells.
- Eine Beschreibungszeile eines Knotens, die mit `#` beginnt, bekommt einen
  vorangestellten Backslash; der Import entfernt ihn.
- In Tabellenzellen wird `\` zu `\\` und `|` zu `\|`. Ein Zeilenumbruch im
  Text der Beschreibung wird zu `<br>`; ein wörtliches `<br>` im Text wird zu `\<br>`.

## Import

Der Import ist tolerant:

- Das Frontmatter ist optional; BOM und CRLF werden akzeptiert.
- Die Übergangstabelle darf drei, vier oder fünf Spalten haben (ohne Beschreibung
  und Bedingung bzw. ohne Bedingung). Die Kopfzeile heißt „Auslöser“ oder, in
  älteren Dateien, „Taste“.
- Fehlt `pos`, setzt der Import den Knoten auf ein Raster mit vier Spalten.
- Ein doppelter Knotenname wird zu „Name (2)“ und so weiter.
- Ungültige Übergänge werden übersprungen und mit Zeilennummer gemeldet:
  unbekannter Knoten, ungültiger Auslöser, an der Quelle doppelt belegter Auslöser
  (mit derselben Bedingung), Ereignis ohne Beschreibung, unvollständige Zeile.
- Eine Datei ohne Knoten bricht den Import ab.

## Beispieldateien

In [`tools/html-helper/`](../../tools/html-helper/) liegen acht Dateien im
Format: `beispiel_tasten_diagramm.md` (kleines Demo), `spielablauf_tasten_diagramm.md`
(der Spielablauf S1 bis S21 aus [[konzept_spiel]] als Ereignis-Übergänge; die
Tastenbelegung ist dort bewusst noch offen), `poc1_state_machine.md` (die State
Machine der ersten Vorführung am Gerät), `poc3_state_machine.md` (die State Machine
die Vorführung mit Aktionsmenü ohne Wirkung),
`poc4_state_machine.md` (die State Machine mit Menü-Auswahl mit Wirkung, Licht mit R und dem
Ergebnis-Bild, als Zwischenstand) und
`poc5_state_machine.md` (mit Screen- und Pet-Knoten, Halten und Timern, Pet-Ebene aus dem Spielkern,
Futter-Menü, Rückfrage, Betreuungs-Szene mit Sperrcode und Restzeit-Box, als Zwischenstand),
`poc6_state_machine.md` (dazu Spielstand beim Start, Grad-Ring und Reset-Rückfrage, als Zwischenstand) und
`poc7_state_machine.md` (die State Machine, die am Gerät läuft, mit dem Spielen über die Runde eines
Minispiels, [[spec_state_machine]]).
