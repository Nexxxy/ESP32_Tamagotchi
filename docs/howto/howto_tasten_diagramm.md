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
den drei Tasten L, M und R. Knoten sind Zustände auf zwei Ebenen (Screen:
Bildschirme und Menüs; Pet: Zustände des Tieres, [[spec_state_machine]]), Übergänge
sind Tastendrücke, Halten, Timer oder Spielereignisse, jeweils mit optionaler
Bedingung.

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
   (eindeutig), **Ebene** (Screen oder Pet), Beschreibung, **OK**, **Abbrechen**,
   **Node löschen** (mit Bestätigung). Die Beschreibung erscheint nur als Tooltip
   beim Hover.
3. Alternativ Rechtsklick auf den Knoten: **Bearbeiten …**, **Ebene: auf Pet
   setzen** bzw. **Ebene: auf Screen setzen** (schaltet die Ebene um) oder
   **Node löschen**.
4. Zum Verschieben Shift gedrückt halten, den Knoten mit der linken Maustaste
   ziehen und loslassen. Esc während des Ziehens setzt die Position zurück.

### Übergänge anlegen

1. Mit der linken Maustaste auf der Quell-Node drücken, halten und auf die
   Ziel-Node ziehen, dort loslassen. Selbstschleifen sind erlaubt.
2. Der Dialog „Welche Taste?“ erscheint. Oben steht das Feld **Bedingung**
   (optional, gilt für jede Art, z. B. `Stufe < GRAND`). Dann die Art wählen:
   - **Druck:** **L**, **M** oder **R** anklicken oder die Taste auf der Tastatur
     drücken. Tasten, die an der Quell-Node mit derselben Bedingung belegt sind,
     sind ausgegraut.
   - **Halten:** die Tasten umschalten (eine oder mehrere, z. B. L und R), die
     Sekunden eintragen, **Als Halten anlegen**.
   - **Timer:** die Sekunden eintragen (so lange im Zustand), **Als Timer anlegen**.
   - **Ereignis (ohne Taste):** einen Text eintragen, z. B. „Tier stirbt“,
     **Als Ereignis anlegen**. Je Quell-Node sind beliebig viele Ereignisse möglich.
3. Sekunden sind eine Zahl größer 0 bis höchstens 86400, mit höchstens drei
   Nachkommastellen; Punkt oder Komma sind möglich.
4. Je Quell-Node darf jeder Auslöser mit derselben Bedingung nur einmal
   vorkommen; derselbe Auslöser mit anderer Bedingung ist erlaubt. Ein Konflikt
   steht als Fehlertext im Dialog.
5. Loslassen auf leerer Fläche bricht ab.

Darstellung: Pet-Knoten sind Pillen mit lila Rand und einem kleinen „PET“-Zeichen,
Screen-Knoten abgerundete Rechtecke. Tasten-Übergänge tragen ein Badge in der
Tastenfarbe (L blau, M gelb, R orange). Halten ist eine gestrichelte Linie (eine
einzelne Taste in ihrer Farbe, eine Kombination in Hellviolett) mit dem Badge
`L+R 5s`; Timer sind grün gepunktet mit dem Badge `⏱ 5s`; Ereignis-Übergänge
sind gestrichelte graue Linien, das Badge zeigt den Text auf 28 Zeichen gekürzt.
Eine Bedingung steht im Badge in eckigen Klammern (gekürzt); der volle Text von
Beschreibung und Bedingung steht im Tooltip. Selbstschleifen liegen immer oberhalb
der Node.

### Übergänge bearbeiten

1. Linksklick auf einen Übergang markiert ihn; Quelle und Ziel werden
   hervorgehoben.
2. Rechtsklick auf einen Übergang: **Bearbeiten …** öffnet den Dialog „Übergang
   bearbeiten“ (Art, Taste bzw. gehaltene Tasten, Sekunden, Bedingung,
   Beschreibung; **OK**, **Abbrechen**, **Übergang löschen**). Mit Enter im Feld
   Sekunden oder Bedingung wird gespeichert.
3. Schnell geht es über das Menü: **set L**, **set M**, **set R** (machen aus dem
   Übergang einen Druck, Beschreibung und Bedingung bleiben), **set Ereignis…**
   (nur bei Nicht-Ereignissen), bei einem Ereignis **edit Text…**, und **remove**.
4. **set X** ist ausgegraut und wirkt nicht, wenn die Taste an der Quell-Node
   mit derselben Bedingung schon belegt ist.

### Navigieren

1. Rechtsklick auf leere Fläche und halten, dann mehr als 4 px ziehen: die
   Fläche scrollt (Pan); es erscheint kein Menü.
2. Das Mausrad schiebt ebenfalls, Shift plus Rad horizontal.
3. Rechtsklick auf leere Fläche, **Alles anzeigen** bringt alle Knoten ins Bild.

Es gibt keinen Zoom.

## Wenn etwas schiefgeht

- **Import meldet übersprungene Zeilen:** Die Meldung nennt Zeilennummer und
  Grund (unbekannter Knoten, ungültiger Auslöser, doppelt belegter Auslöser,
  Ereignis ohne Text, unvollständige Zeile). Die Datei korrigieren und neu
  importieren; die Regeln stehen in [[spec_tasten_diagramm#Import]].
- **Import bricht ab:** Die Datei enthält keinen Knoten.
- **Das Diagramm ist nach dem Wechsel von Browser oder Rechner weg:** Der
  Autosave liegt nur im `localStorage` des jeweiligen Browsers. Vorher
  exportieren und die `.md`-Datei importieren.
- **Beispiele zum Ausprobieren:** `beispiel_tasten_diagramm.md`,
  `spielablauf_tasten_diagramm.md`, `poc1_state_machine.md`, `poc3_state_machine.md`,
  `poc4_state_machine.md`, `poc5_state_machine.md`, `poc6_state_machine.md` und `poc7_state_machine.md`
  (Pet-Knoten, Halten, Timer, Bedingungen; `poc7` ist das aktuelle Diagramm der Maschine am Gerät,
  `poc4` bis `poc6` bleiben als frühere Stände) in
  `tools/html-helper/` ([[spec_tasten_diagramm#Beispieldateien]]).

## Konzept-Übersicht für Reviewer

`python tools/html-helper/build_full_concept.py` erzeugt aus `docs/konzept/` eine
eigenständige HTML-Datei (`full_concept.html`) mit dem Schaubild und einer Tabelle
der Übergänge des Spielablaufs. Die Tabelle zeigt je Quelle die Ziele von L, M und R
und alle anderen Übergänge (Ereignisse, Halten, Timer) mit ihrer Bedingung; die
Datei liest die fünfspaltige Tabelle (ältere mit drei oder vier Spalten auch).
