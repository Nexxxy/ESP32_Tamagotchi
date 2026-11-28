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
[[konzept_spiel]].

## Aufbau der Datei

````markdown
---
type: tasten-diagramm
---
# Tasten-Diagramm

## Knoten

### <Name>
- pos: <x>, <y>

<Beschreibung, mehrere Zeilen; entfällt samt Leerzeile, wenn leer>

## Übergänge

| Quelle | Taste | Ziel | Beschreibung |
|---|---|---|---|
| Hauptmenü | L | Status | |
| Krank | - | Tot | Tier stirbt |
````

- **Knoten:** ein Abschnitt `### <Name>` je Knoten, darunter die Zeile
  `- pos: <x>, <y>` (Position auf der Zeichenfläche) und optional die
  Beschreibung als Freitext.
- **Übergänge:** eine Tabelle mit den vier Spalten Quelle, Taste, Ziel,
  Beschreibung. Quelle und Ziel verweisen per Name auf einen Knoten.
- Knotennamen sind eindeutig.

## Übergangsarten

| Taste | Art | Beschreibung |
|---|---|---|
| `L`, `M`, `R` | Tasten-Übergang | optional leer |
| `-` | Ereignis-Übergang (Spielübergang ohne Taste) | Pflicht, z. B. „Tier stirbt“ |

Je Quell-Knoten ist jede der Tasten `L`, `M`, `R` höchstens einmal belegt.
Ereignis-Übergänge sind je Quell-Knoten beliebig oft erlaubt. Selbstschleifen
(Quelle gleich Ziel) sind erlaubt.

## Export

- Zeilenende LF, `pos` mit ganzen Zahlen.
- Reihenfolge der Übergänge: nach Quell-Knoten (in der Knotenreihenfolge der
  Datei), dann Tasten-Übergänge in der Folge `L`, `M`, `R`, dann die
  Ereignis-Übergänge.
- Eine Beschreibungszeile eines Knotens, die mit `#` beginnt, bekommt einen
  vorangestellten Backslash; der Import entfernt ihn.
- In Tabellenzellen wird `\` zu `\\` und `|` zu `\|`. Ein Zeilenumbruch im
  Ereignistext wird zu `<br>`; ein wörtliches `<br>` im Text wird zu `\<br>`.

## Import

Der Import ist tolerant:

- Das Frontmatter ist optional; BOM und CRLF werden akzeptiert.
- Die Übergangstabelle darf nur drei Spalten haben (ohne Beschreibung).
- Fehlt `pos`, setzt der Import den Knoten auf ein Raster mit vier Spalten.
- Ein doppelter Knotenname wird zu „Name (2)“ und so weiter.
- Ungültige Übergänge werden übersprungen und mit Zeilennummer gemeldet:
  unbekannter Knoten, ungültige Taste, an der Quelle doppelt belegte Taste,
  Ereignis ohne Text, unvollständige Zeile.
- Eine Datei ohne Knoten bricht den Import ab.

## Beispieldateien

In [`tools/html-helper/`](../../tools/html-helper/) liegen zwei Dateien im
Format: `beispiel_tasten_diagramm.md` (kleines Demo) und
`spielablauf_tasten_diagramm.md` (der Spielablauf S1 bis S21 aus
[[konzept_spiel]] als Ereignis-Übergänge; die Tastenbelegung ist dort bewusst
noch offen).
