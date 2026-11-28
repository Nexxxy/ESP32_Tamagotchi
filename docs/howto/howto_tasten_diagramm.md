---
type: howto
topic: spiel
status: aktuell
---

# Tasten-Diagramm zeichnen

Anleitung. Imperativ, ausführbar, ohne Hintergrunderklärung — das Dateiformat
steht in [[spec_tasten_diagramm]], das Spielkonzept in [[konzept_spiel]].

Das Werkzeug [`tasten_diagramm.html`](../../tools/html-helper/tasten_diagramm.html)
ist ein Canvas-Editor für ein Zustands- und Tastendiagramm des Tamagotchi mit
den drei Tasten L, M und R. Knoten sind Zustände (Bildschirme, Menüs), Übergänge
sind Tastendrücke oder Spielereignisse.

## Voraussetzungen

- Ein Browser. Getestet ist Chrome (headless); Firefox und Edge sind nicht
  getestet.
- Keine Installation, keine Netzverbindung: die Datei ist eigenständig.

## Ablauf

### Starten und speichern

1. `tools/html-helper/tasten_diagramm.html` per Doppelklick im Browser öffnen.
2. Der Editor sichert automatisch im `localStorage` des Browsers (Schlüssel
   `esp32-tamagotchi.tasten-diagramm.v1`). Der Stand bleibt beim Neuladen
   erhalten, gilt aber nur für diesen Browser.
3. Zum Weitergeben oder Versionieren in der Toolbar **Exportieren** wählen. Das
   erzeugt den Download `tasten_diagramm.md`.
4. **Importieren** lädt eine `.md`-Datei; sie lässt sich auch per Drag & Drop
   auf die Seite ziehen. Der Import meldet übersprungene Zeilen mit Zeilennummer.
5. **Neu** leert das Diagramm.

### Knoten anlegen und bearbeiten

1. Rechtsklick auf leere Fläche, **Create Node** wählen.
2. Linksklick auf einen Knoten (ohne Ziehen) öffnet den Edit-Dialog: Name
   (eindeutig), Beschreibung, **OK**, **Abbrechen**, **Node löschen** (mit
   Bestätigung). Die Beschreibung erscheint nur als Tooltip beim Hover.
3. Alternativ Rechtsklick auf den Knoten: **Bearbeiten …** oder **Node löschen**.
4. Zum Verschieben Shift gedrückt halten, den Knoten mit der linken Maustaste
   ziehen und loslassen. Esc während des Ziehens setzt die Position zurück.

### Übergänge anlegen

1. Mit der linken Maustaste auf der Quell-Node drücken, halten und auf die
   Ziel-Node ziehen, dort loslassen. Selbstschleifen sind erlaubt.
2. Der Dialog „Welche Taste?“ erscheint. **L**, **M** oder **R** anklicken oder
   die Taste auf der Tastatur drücken. An der Quell-Node bereits belegte Tasten
   sind ausgegraut.
3. Für einen Spielübergang ohne Taste im Bereich **Ereignis (ohne Taste)** einen
   Text eintragen, z. B. „Tier stirbt“. Je Quell-Node sind beliebig viele
   Ereignisse möglich.
4. Loslassen auf leerer Fläche bricht ab.

Darstellung: Tasten-Übergänge tragen ein Badge in der Tastenfarbe (L blau,
M gelb, R orange). Ereignis-Übergänge sind gestrichelte graue Linien; das Badge
zeigt den Text auf 28 Zeichen gekürzt, der volle Text steht im Tooltip.
Selbstschleifen liegen immer oberhalb der Node.

### Übergänge bearbeiten

1. Linksklick auf einen Übergang markiert ihn; Quelle und Ziel werden
   hervorgehoben.
2. Rechtsklick auf einen Tasten-Übergang: **set L**, **set M**, **set R**,
   **set Ereignis…**, **remove**.
3. Rechtsklick auf einen Ereignis-Übergang: **edit Text…**, **set L**,
   **set M**, **set R**, **remove**.
4. **set X** ist ausgegraut und wirkt nicht, wenn die Taste an der Quell-Node
   schon belegt ist.

### Navigieren

1. Rechtsklick auf leere Fläche und halten, dann mehr als 4 px ziehen: die
   Fläche scrollt (Pan); es erscheint kein Menü.
2. Das Mausrad schiebt ebenfalls, Shift plus Rad horizontal.
3. Rechtsklick auf leere Fläche, **Alles anzeigen** bringt alle Knoten ins Bild.

Es gibt keinen Zoom.

## Wenn etwas schiefgeht

- **Import meldet übersprungene Zeilen:** Die Meldung nennt Zeilennummer und
  Grund (unbekannter Knoten, ungültige Taste, doppelt belegte Taste, Ereignis
  ohne Text, unvollständige Zeile). Die Datei korrigieren und neu importieren;
  die Regeln stehen in [[spec_tasten_diagramm#Import]].
- **Import bricht ab:** Die Datei enthält keinen Knoten.
- **Das Diagramm ist nach dem Wechsel von Browser oder Rechner weg:** Der
  Autosave liegt nur im `localStorage` des jeweiligen Browsers. Vorher
  exportieren und die `.md`-Datei importieren.
- **Beispiele zum Ausprobieren:** `beispiel_tasten_diagramm.md` und
  `spielablauf_tasten_diagramm.md` in `tools/html-helper/` ([[spec_tasten_diagramm#Beispieldateien]]).
