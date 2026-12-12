---
type: howto
topic: spiel
status: aktuell
---

# Pflege-Simulator bedienen

Anleitung. Imperativ, ausführbar, ohne Hintergrunderklärung — das Dateiformat
der Konfiguration steht in [[spec_pflege_sim]], Programm, Schema und Server in
[[spec_sim]], der Aufbau in [[arch_sim]], die Messergebnisse in
[[research_spiel]], das Spielkonzept in [[konzept_spiel]].

Das Werkzeug [`pflege_sim.html`](../../tools/html-helper/pflege_sim.html)
beantwortet für das Spielkonzept die Fragen: Wie oft und wann muss sich ein
Kind um das Tier kümmern, wie oft stirbt es bei verschiedenen Kinder-Profilen,
wie viel Zeit kostet es täglich? Es simuliert viele Leben im Minutentakt für
drei Profile (Aktiv, Normal, Faul) und drei Schwierigkeitsstufen (Normal,
Schwer, Ultra) und zeigt die Ergebnisse als Kennzahlen und Diagramme. Gerechnet
wird im PC-Programm `pflege_sim.exe`; die Seite zeigt nur an und braucht dafür
den lokalen Server aus `pflege_sim.ps1`.

## Voraussetzungen

- Ein Browser. Direktes Speichern in die geöffnete Datei geht in Chrome und
  Edge (File System Access API); andere Browser öffnen per Dateiauswahl und
  speichern als Download.
- Einmal `.\setup.ps1` gelaufen: Es richtet das Python der
  PlatformIO-Umgebung ein (der Server nutzt es, sonst `python` im PATH) und
  den PC-Compiler MSYS2-GCC, mit dem `pflege_sim.ps1` das Programm baut
  ([[howto_setup]]).
- Keine Netzverbindung: der Server lauscht nur auf `127.0.0.1`.
- Ohne Server (Doppelklick auf die HTML-Datei, `file://`, Server nicht
  erreichbar) hat die Seite kein Parameter-Schema: Sie zeigt nur einen Hinweis
  mit dem Grund, ohne Regler; Öffnen, Speichern und Simulieren sind gesperrt.
- Optional für die Node-Tests der Seite: Node.js. Die Analyse-Skripte brauchen
  Node nicht, sie laufen mit dem projektlokalen uv und Python (Schritt 11 von
  `setup.ps1`).

## Ablauf

### Starten und rechnen

1. `.\tools\html-helper\pflege_sim.ps1` ausführen. Das Skript baut zuerst
   `pflege_sim.exe` und die Regler-Datei `sim_schema.json` (`bz build
   //tools/sim:pflege_sim //tools/sim/schema:sim_schema_json`), startet dann den
   lokalen Server (nur `127.0.0.1`, Port ab 8765; ist er belegt, der nächste
   freie), öffnet die Seite im Standardbrowser und läuft, bis du Strg+C
   drückst; beim Beenden stoppt es auch den Python-Prozess. Parameter:
   `-Port <n>` (erster Port), `-Root <Ordner>` (auszuliefernder Ordner,
   Standard `tools\html-helper`; ein abschließender Backslash ist erlaubt),
   `-NoBrowser` (Browser nicht öffnen), `-NoBuild` (nicht bauen, die
   vorhandenen Ausgaben nehmen; schneller Neustart). Die Seite liest beim Start
   `sim_schema.json` (die Regler) und `sim-config.yml` (die Werte).
   Öffnest du `tools/html-helper/pflege_sim.html` stattdessen per Doppelklick,
   zeigt ein Hinweis-Balken, dass der Server fehlt; die Seite hat dann
   weder Regler noch kann sie rechnen oder Dateien öffnen und speichern.
2. Links die Regler einstellen (nächster Abschnitt), rechts stehen die
   Ergebnisse.
3. **Simulieren** drücken (Strg+Enter). Die Seite schickt die Konfiguration an
   den Server, der `pflege_sim.exe` rechnen lässt, und zeigt einen
   Fortschrittsbalken; **Abbrechen** beendet das Programm.
4. Schalter **Live** einschalten, damit jede Regleränderung nach kurzer Pause
   automatisch neu rechnet.
5. Ändert sich ein Regler nach der Simulation und ist **Live** aus, erscheint
   über den Ergebnissen der Balken „Einstellungen geändert – Ergebnisse
   veraltet.“ mit dem Knopf **Simulieren**; die Ergebnisse sind gedimmt. Das
   gilt auch für das Umbenennen eines Profils. Die Kopfzeile der Ergebnisse
   beschreibt immer den Stand der angezeigten Ergebnisse, nicht der Regler.
6. Scheitert die Berechnung, zeigt der Dialog „Simulation fehlgeschlagen“ die
   Ursache; die Oberfläche bleibt bedienbar.

Gleicher Seed und gleiche Konfiguration ergeben exakt dieselben Ergebnisse.

### Regler einstellen

1. Die vier Reiter wählen: **Allgemein** (Simulation, Schwierigkeit,
   Tagesabschnitte, Zeitaufwand, Auswertung), **Tier** (Abbau, Häufchen und Hygiene, HP, Aktionen,
   Schlaf mit der Gruppe Unruhige Nacht, Betreuung, Allein gelassen,
   Startwerte), **Alter** (Ei und Altersstufen), **Kinder**
   (die drei Profile, je ein Unter-Reiter).
2. Jede Gruppe lässt sich ein- und ausklappen; **Zurücksetzen** in der
   Kopfzeile setzt nur diese Gruppe auf die Standardwerte.
3. Mit der Maus über einen Regler fahren: Der Tooltip nennt den Hilfetext,
   den Standardwert und den Bereich. Doppelklick auf den Regler setzt den
   Standardwert. Der Hilfetext kennzeichnet die Herkunft des Standardwerts:
   „[Konzeptwert]“ steht für einen im Spielkonzept festgelegten Wert (u. a.
   unruhige Nacht, allein gelassen, HP-Verluste, Schwierigkeitsstufen, die
   Stufenfaktoren Portion, Häufchen und Hygiene, Baby-Hunger und -Spieltrieb),
   „[Vorschlag, im Konzept offen]“ für einen Vorschlag, den das Konzept noch
   nicht festlegt, „[Balancing]“ für einen Wert, der aus der Balancing-Runde
   stammt (die Konzeptzahl steht dann im Hilfetext).
4. Im Reiter **Kinder** lässt sich der Anzeigename jedes Profils ändern.
5. **Standardwerte** (Toolbar) setzt alle Regler und Profilnamen zurück, nach
   Bestätigung.

Die Grenzen der Tagesabschnitte sind aufsteigend geordnet; ein Regler lässt
sich nicht an seinem Nachbarn vorbeischieben (ebenso bei der Ei-Dauer und den
HP-Stufen).

### Schwierigkeitsstufe wählen

1. Die Stufe steht als Vier-Wege-Schalter **Normal | Schwer | Ultra | Alle**
   in der Toolbar und in **Allgemein → Schwierigkeit → Stufe**. Beide sind
   dieselbe Einstellung und bleiben synchron.
2. Eine einzelne Stufe rechnet nur diese Stufe. **Alle** rechnet alle drei
   Stufen mit denselben Seeds und braucht die dreifache Rechenzeit. Ein
   Stufenwechsel rechnet immer sofort neu, auch bei ausgeschaltetem **Live**.
3. Je Stufe stehen in der Gruppe **Schwierigkeit** drei Faktoren: **Abbau**
   (Abbauraten und Schmutz je Häufchen), **HP-Verlust** (aus
   Mängeln) und **Krankheit** (Chance der Zufallskrankheit), jeweils in
   Prozent. Standard: Normal 80/70/100, Schwer 120/85/100, Ultra 165/85/100
   (die Stufen unterscheiden sich über Abbau und HP-Verlust). Kuchen-HP, Wecken,
   Aktionswirkungen und Erholung bleiben von den Stufen unberührt.
4. Bei **Alle** zeigt die erste Karte den **Vergleich der
   Schwierigkeitsstufen** (Profil mal Stufe: Tod, Engel, Lebensdauer, Zeit je
   Tag, Baby-Takt). Darunter wählt der Schalter **Diagramme zeigen**, welche
   Stufe die übrigen Karten darstellen; das Umschalten rechnet nicht neu.

### Ergebnisse lesen

Der Ergebnis-Kopf nennt Seed, Läufe, Stufe mit ihren Faktoren und den
Konfigurations-Hash. Die Ergebnisse stehen in Karten; bei der Stufe **Alle**
steht davor die Vergleichskarte (s. „Schwierigkeitsstufe wählen“):

1. **Kennzahlen je Profil:** Todesrate, Lebensdauer, Zeitaufwand und Blicke
   pro Tag, Bedarfe pro Tag und Art, Minuten allein gelassen pro Tag. Dazu
   der Block **Zustand beim ersten Blick nach unruhiger Nacht**: Eine Nacht
   zählt, wenn das Tier bei „Morgen ab“ noch unruhig wach ist. Erfasst wird
   der Zustand (HP, Satt, Fitness, Spaß, Hygiene) beim ersten Blick danach,
   vor den Aktionen; der Block nennt außerdem die Nächte ohne Blick und die
   mittlere Uhrzeit dieses Blicks. Nächte, in denen das Tier in der Schonzeit
   geschlafen hat, zählen nicht (relevant, wenn „Taghell ab“ in der Schonzeit
   liegt).
2. **Aufmerksamkeitsbedarf nach Tageszeit:** Bedarfe je Stunde, umschaltbar
   zwischen Schultagen und Wochenende; darunter die Tabelle Tagesabschnitt mal
   Profil.
3. **Überleben:** Überlebenskurve, dazu die Tode nach Altersstufe und nach
   Ursache.
4. **Zeitaufwand des Kindes:** Minuten pro Tag nach Aktion und nach
   Altersstufe; die Tabelle **Takt je Altersstufe** nennt, wie oft in der
   Wach-Zeit am Tag eine Aktion (alle X min) und ein Bedarf (alle X min)
   anfällt.
5. **Beispiel-Lauf:** ein einzelnes Leben im Minutentakt (Werte, Zustände,
   Aktionen); Profil, Lauf (erster Lauf oder erster Tod) und Tag lassen sich
   wählen.

Ein Bedarf ist ein Ereignis „das Tier braucht jetzt Aufmerksamkeit“,
unabhängig davon, ob das Kind hinschaut; die Schwellen stehen im Reiter
**Allgemein** unter Auswertung.

### Konfiguration laden und speichern

Es gibt keinen Autosave: Maßgeblich ist immer die Datei `sim-config.yml`; ein
alter Zwischenspeicher im `localStorage` des Browsers wird beim Start
gelöscht.

1. **Beim Start** holt die Seite die Werte in dieser Reihenfolge:
   a) über `http://` liest sie `tools/html-helper/sim-config.yml` neben der
   Seite per `fetch` (Start mit `pflege_sim.ps1`); b) sonst liest sie die
   zuletzt benutzte, im Browser gemerkte Datei, wenn der Browser ihr die
   Leseberechtigung noch gibt; c) sonst gelten die
   Standardwerte, und ein fester Hinweis-Balken bietet den Knopf
   **sim-config.yml öffnen** (Handle freigeben bzw. Datei wählen).
2. **Öffnen…** (Strg+O) lädt eine `sim-config.yml`; sie lässt sich auch per
   Drag & Drop auf die Seite ziehen. Fehlende Schlüssel nimmt der Simulator
   aus den Standardwerten (eine Warnung nennt die Anzahl; so laden auch alte
   Dateien ohne die Schlüssel `schwierigkeit.*`, `schlaf.unruhig.*`, `allein.*`
   und `alter.<stufe>.portion/haeufchen/hygiene`), Werte klemmt er auf den
   Bereich und rundet sie auf die Schrittweite; unbekannte Schlüssel meldet er
   als Warnung; Uhrzeiten als Zahl liest er als H.MM (`6.30` = 06:30, `7` =
   07:00) mit Hinweis, ein leerer Wert (`seed:`), `""` oder `~` gilt als „kein
   Wert“ und ergibt den Standardwert. Der alte Schlüssel `simulation.schwierigkeit` (ein Faktor für
   alle Strafen) gilt nicht mehr: Der Simulator setzt die nächstliegende Stufe
   (100 % Normal, 110 % Schwer, 125 % Ultra) mit deren Faktoren und meldet das
   als Hinweis; beim Speichern entfällt der alte Schlüssel. Ebenso gilt der
   Schlüssel `hygiene.haeufchen_kosten` nicht mehr: Er wird mit einem Hinweis
   ignoriert und beim Speichern weggelassen; stattdessen gelten
   `haeufchen_max` und `haeufchen_abbau` ([[spec_pflege_sim#Häufchen und Hygiene]]).
3. **Speichern** (Strg+S) schreibt nur dann ohne Rückfrage, wenn die Werte
   tatsächlich aus einer Datei mit Datei-Handle gelesen wurden (Öffnen,
   Drag & Drop, gemerkte Datei) oder zuletzt dorthin gespeichert wurden. Bei
   Standardwerten, bei per Server (`http://`) gelesener Datei und bei Datei
   ohne Handle fragt **Speichern** nach dem Ort, wie **Speichern unter…**
   (Vorschlag `sim-config.yml`, Startordner ist der der gemerkten Datei). Eine
   nur gemerkte Datei wird nie ungefragt überschrieben. Nach dem Start per
   Server wählst du im Dialog `tools/html-helper/sim-config.yml`, um sie zu
   überschreiben; Toolbar und Hinweis darauf erinnern daran. Ohne File System
   Access API (oder wenn der Browser sie sperrt) lädt **Speichern** die Datei
   herunter.
4. Die Toolbar zeigt die Herkunft der Werte („Werte aus Datei: …“, „per Server
   gelesen“ oder „Standardwerte“), ob **Speichern** nach dem Ort fragt, und
   „ungespeicherte Änderungen“, solange die Werte von der Datei abweichen.
   Verlässt du die Seite oder lädst sie neu, warnt der Browser vor den
   ungespeicherten Änderungen.
5. Die Standard-Konfiguration liegt unter `tools/html-helper/sim-config.yml`.

### Programm ohne Seite benutzen

`.\bz.ps1 run //tools/sim:pflege_sim '--' --runs 100 --level normal` rechnet auf
der Kommandozeile und druckt eine Zusammenfassung; mit `--json <datei>` entsteht
das vollständige Ergebnis; mit `--agg` kommt das Aggregat je Altersstufe dazu
(Grundlage der Analyse-Skripte, s. u.). Alle Optionen: `'--' --help`, Format:
[[spec_sim#Kommandozeile]].

### Analyse-Skripte benutzen

Die Skripte unter `helper/analysis/` rufen `pflege_sim.exe` auf und werten
dessen JSON aus (Pflegefrequenz je Profil und Lebensstufe, Rekonstruktion der
Pflege-Ereignisse aus dem Beispiel-Lauf, Vergleich zweier Ergebnisse). Vorher
`.\bz.ps1 build //tools/sim:pflege_sim`. Die Skripte sind Python (nur
Standardbibliothek) und laufen über das projektlokale uv aus der aktivierten
Umgebung (`. .\start_env.ps1`, uv richtet `setup.ps1` ein):
`uv run --project helper/analysis helper/analysis/<skript>.py <Optionen>`.
Aufruf, Optionen und Ausgabeformate:
[helper/analysis/helper.md](../../helper/analysis/helper.md). Für eine
Balancing-Runde (Varianten, Raster über Abbau und HP-Verlust, Bestätigung mit
mehr Leben, Nur-Medizin-Szenario) gibt es dort die Skripte `balancing_*.py`.
Das Schultag-Ziel (Tier übersteht 7:30 bis 16:00 ohne jede Aktion, gemessen an
echten, nicht kranken Morgenständen aus Sim-Leben je Lebensstufe) prüft
`schultag_echt.py` mit `echt.py`; Ergebnisse stehen in
[[research_spiel_balancing#^9-39]].

### Test-Kind benutzen

Das Test-Kind spielt Leben über das Konsolen-Protokoll gegen
`pflege_sim.exe --console` und kann sie mit dem direkten Lauf vergleichen
([[arch_sim_konsole]], Optionen: [[spec_sim#testkind]]).

1. `.\bz.ps1 run //tools/sim:testkind '--' --profile normal --runs 100 --compare`
   baut `testkind.exe` samt `pflege_sim.exe`, spielt 100 Leben des Profils
   Normal über das Protokoll und rechnet sie zusätzlich direkt; die letzte
   Zeile sagt „Ergebnis gleich dem direkten Lauf“ (Exit-Code 0) bzw.
   „ABWEICHUNG vom direkten Lauf“ (Exit-Code 4). Ohne `--profile` spielen alle
   drei Profile; mit `--level` und `--set` stellst du Stufe und Parameter ein;
   ein anderes Ziel gibst du mit `--target <exe>` an.
2. Mit `--log <datei>` schreibt das Test-Kind alle gesendeten Befehle mit.
   Das Replay gibt dieselben Antworten zurück: `pflege_sim.exe --console < datei`
   (unter PowerShell `Get-Content <datei> | <pfad>\pflege_sim.exe --console`;
   den Pfad der exe nennt `.\bz.ps1 cquery --output=files //tools/sim:pflege_sim`).
3. Einzelne Befehle von Hand: `pflege_sim.exe --console` starten und `help`
   tippen.

### Tests ausführen

1. `.\bz.ps1 run //tools/sim:test` führt die Tests des C++-Simulators aus
   (Zufall, JS-Mathematik, Zahlformat, Schema, Konfiguration, Regeln, Läufe,
   eingefrorene Kennzahlen-Hashes, Konsolen-Protokoll, Test-Kind, Replay);
   Exit-Code 0 heißt alles in Ordnung. Ändern sich Regeln oder Standardwerte
   absichtlich, werden die eingefrorenen Hashes in `test.cpp` neu eingefroren.
   Ein Test, der eine einzelne Regel oder eingefrorene Kennzahlen prüft, setzt
   seinen Ausgangswert ausdrücklich mit `setPreBalancing` (`test_util.h`) statt
   sich auf die Standardwerte zu verlassen; Fachtests der Regler stehen in
   `test_regler.cpp`, die der Konsole (u. a. Medizin-Ablehnung) in
   `test_console.cpp`.
2. `.\bz.ps1 build //tools/sim/schema:sim_schema_json`, danach
   `node tools/html-helper/pflege_sim.test.js` führt die Node-Tests der Seite
   aus (nur das, was in JS geblieben ist: YAML, `normalize`, `useSchema`,
   `sectionOf`, `SimClient`). Das Schema kommt wie im Browser aus
   `sim_schema.json`; mit `--schema <datei>` lässt sich eine andere Datei
   angeben. Fehlt das Schema, endet der Test mit Exit-Code 2 und nennt den Befehl.
3. `node tools/html-helper/pflege_sim.test.js --yaml` gibt die Standard-YAML auf
   die Standardausgabe; so entsteht `sim-config.yml` neu, wenn sich das Schema
   ändert (auch dafür muss das Schema gebaut sein).

## Wenn etwas schiefgeht

- **Laden meldet Hinweise:** Die Meldung nennt Zeilennummer und Grund
  (Listen oder Tabulatoren sind Fehler; unbekannter Schlüssel; Wert geklemmt
  oder gerundet). Die Datei korrigieren und neu öffnen; die Regeln stehen in
  [[spec_pflege_sim#Laden]].
- **Laden bricht ab:** Die Datei enthält keine Konfiguration; die aktuellen
  Werte bleiben unverändert.
- **Ein Hinweis-Balken sagt „Server nicht erreichbar“, „als Datei geöffnet“ oder
  „Das Parameter-Schema vom Server (sim_schema.json) ist unbrauchbar“, die
  Seite zeigt keine Regler, oder
  „Simulieren“ meldet „Server ohne Rechen-Funktion“:** Die Seite hat kein
  eigenes Schema und rechnet nicht selbst. `.\tools\html-helper\pflege_sim.ps1`
  (neu) starten und die Seite über die ausgegebene `http://127.0.0.1`-Adresse
  öffnen; ein einfacher Datei-Server kennt `/sim_schema.json` und `/run` nicht.
- **„Simulieren“ meldet „Konfiguration fehlerhaft“:** `pflege_sim.exe` hat die
  Konfiguration abgelehnt; der Dialog nennt die Meldungen
  ([[spec_sim#Exit-Codes]]).
- **Der Node-Test endet mit Exit-Code 2 („sim_schema.json fehlt“):** Zuerst
  `.\bz.ps1 build //tools/sim/schema:sim_schema_json` ausführen oder mit
  `--schema <datei>` ein vorhandenes Schema angeben.
- **`testkind` meldet „pflege_sim.exe nicht gefunden“:** `--target <exe>`
  angeben oder mit `bz run` starten, das `pflege_sim.exe` mitbaut.
- **`pflege_sim.ps1` bricht beim Bauen ab:** `.\bz.ps1 build //...` zeigt den
  Fehler; meist fehlt der PC-Compiler (`.\setup.ps1`, [[howto_setup]]). Mit
  `-NoBuild` startet der Server nur, wenn die Ausgaben schon gebaut sind.
- **Der Hinweis-Balken „sim-config.yml öffnen“ steht oben, es gelten die
  Standardwerte:** Die Seite hat die Datei nicht lesen können (z. B. per
  Doppelklick unter `file://`). Mit `pflege_sim.ps1` starten oder den Knopf im
  Balken drücken und die Datei wählen.
- **Die Werte sind nach dem Wechsel von Browser oder Rechner weg:** Es gibt
  keinen Zwischenspeicher; nur gespeicherte Werte in `sim-config.yml` bleiben.
  Vorher speichern und die `.yml`-Datei öffnen.
- **`pflege_sim.ps1` meldet „Kein Python gefunden“:** Einmal `.\setup.ps1`
  ausführen (stellt die PlatformIO-Umgebung her). Die Meldung kommt auch unter
  Windows PowerShell 5.1 als klarer Text.
- **Eine Uhrzeit wird anders gelesen als geschrieben:** Zahlen ohne
  Anführungszeichen gelten als H.MM (`6.30` = 06:30), ganze Zahlen ab 24 als
  Minuten seit Mitternacht; das meldet ein Hinweis. Ungültig sind Stunde ab 24,
  Minute ab 60, mehr als zwei Nachkommastellen und negative Zahlen (es gilt der
  Standardwert, mit Warnung). Am sichersten ist `"HH:MM"`.
- **Der Browser öffnet sich nicht oder der Port ist belegt:** Die Adresse steht
  in der Ausgabe des Skripts; mit `-NoBrowser` startest du nur den Server,
  mit `-Port` einen anderen Startport.
- **Test „sim-config.yml im Repo“ schlägt fehl:** Das Schema und die Datei
  weichen voneinander ab; die Datei mit `--yaml` neu erzeugen.
