---
type: spec
topic: spiel
status: aktuell
---

# Spec: Konfigurationsformat des Pflege-Simulators

Die YAML-Datei, in der der Simulator [`pflege_sim.html`](../../tools/html-helper/pflege_sim.html)
seine Konfiguration lädt und speichert (`sim-config.yml`). Präsens,
datumsfrei. Die Bedienung steht in [[howto_pflege_sim]], die Ergebnisse mit
den Standardwerten in [[research_spiel]], das Spielkonzept, das der Simulator
durchrechnet, in [[konzept_spiel]].

**Quelle der Wahrheit ist das Parameter-Schema**
[`tools/sim/schema/params.json`](../../tools/sim/schema/params.json)
([[spec_sim#Parameter-Schema]]): Es legt je Regler Schlüsselpfad, Standardwert,
Bereich, Schrittweite, Einheit, Bezeichnung und Hilfetext fest. Die Seite
bekommt es als `sim_schema.json` vom lokalen Server; die Seite hat kein
eingebautes Schema. Ohne das Schema (`file://`, Server nicht erreichbar, Schema
unbrauchbar) zeigt sie nur einen Hinweis mit dem Grund: keine Regler, und
Öffnen, Speichern und Simulieren sind gesperrt. Diese Spec beschreibt Form und
Regeln der Datei; einzelne Werte und Bereiche stehen nur im Schema und in der
erzeugten Standarddatei. Gelesen wird die Datei sowohl von der Seite als auch
von `pflege_sim.exe`, geschrieben nur von der Seite.

## Standarddatei

[`tools/html-helper/sim-config.yml`](../../tools/html-helper/sim-config.yml) ist
exakt die Serialisierung der Standardwerte (`PflegeSim.defaults()`). Der Test
`pflege_sim.test.js` prüft das; `node tools/html-helper/pflege_sim.test.js --yaml`
erzeugt den Inhalt neu. Die Datei trägt je Regler einen Kommentar mit
Bezeichnung, Einheit und Bereich, je Gruppe einen Kopfkommentar.

## YAML-Teilmenge

Der Simulator liest und schreibt eine Teilmenge von YAML:

- verschachtelte Mappings, Einrückung nur mit Leerzeichen (geschrieben mit 2)
- Skalare: Zahl, `true`/`false`, `null`/`~`, doppelt oder einfach gequotete
  und nackte Strings; in einfach gequoteten Strings ist `''` ein Apostroph
- Schlüssel `__proto__`, `constructor` und `prototype` sind nicht erlaubt: Sie
  werden samt Unterschlüsseln mit Warnung ignoriert
- Kommentare mit `#` als ganze Zeile oder nach einem Leerzeichen; in Quotes
  zählt `#` nicht als Kommentar

**Fehler** (Zeile wird übersprungen und mit Zeilennummer gemeldet): Listen,
Tabulatoren in der Einrückung, Flow-Syntax (`[…]`, `{…}`), Block-Text (`|`, `>`),
Anker, Aliase und Tags, eine Einrückung, die zu keiner Ebene passt, Zeilen
ohne `schlüssel: wert`. Ein doppelter Schlüssel ist eine Warnung; der letzte
Wert gilt.

Beim Schreiben sind Strings immer doppelt gequotet, Zeilenende LF.

## Aufbau

Die Datei beginnt mit `version: 1`, danach folgen die Gruppen in dieser
Reihenfolge:

| Schlüssel | Inhalt |
|---|---|
| `simulation` | Läufe je Profil, Seed, Start-Wochentag, Startuhrzeit |
| `schwierigkeit` | gewählte Stufe (`stufe`) und je Stufe `normal`, `schwer`, `ultra` die Faktoren `abbau`, `hp_verlust`, `krankheit` in Prozent (s. u.) |
| `tagesabschnitte` | Grenzen des Kinder-Tages: `morgen_ab`, `schule_ab`, `mittag_ab`, `nachmittag_ab`, `abend_ab`, `nacht_ab` |
| `zeitaufwand` | Minuten je Aktion: Füttern, Sauber machen, Baden, Medizin, Spielen (je Runde), Licht, Betreuung (je Weg), Draufschauen |
| `abbau` | Abbau am Tag in Minuten je Punkt: `satt`, `fitness`, `spass`, `hygiene` |
| `hygiene` | Häufchen (Abstand und Streuung, Verzögerung nach der Mahlzeit, Obergrenze `haeufchen_max`, Schmutz je Häufchen `haeufchen_abbau`, Toleranz), Wirkung von Sauber machen und Baden, Schwellen (s. u.) |
| `hp` | Schwellen für Mängel und Krankheit, HP-Verlust je Mangel und Stunde, Erholung, Heil-Buff, Zufallskrankheit |
| `aktionen` | Voraussetzungen und Wirkung von Füttern (Fisch/Knochen, Kuchen) und Spielen |
| `schlaf` | Schonzeit, Licht, Einschlafen und Aufwachen, Nickerchen; verschachtelt die Gruppe `unruhig` (unruhige Nacht, s. u.) |
| `betreuung` | Höchstdauer und Untergrenzen für Satt, Fitness und Spaß |
| `allein` | Allein-Schutz: `ab`, `hp_verlust`, `hp_boden`, `max_pro_tag` (s. u.) |
| `start` | Startwerte nach dem Schlüpfen: HP, Satt, Fitness, Spaß, Hygiene |
| `alter` | `ei_min`, `ei_max`, dazu je Stufe `baby`, `kind`, `jugend`, `erwachsen`, `alt` die Schlüssel `dauer`, `hunger`, `spieltrieb`, `krankheit`, `portion`, `haeufchen`, `hygiene` |
| `auswertung` | Schwellen, ab denen ein Bedarf zählt: `bedarf_satt`, `bedarf_spass`, `bedarf_hygiene` |
| `profile` | die Kinder-Profile `aktiv`, `normal`, `faul` mit identischem Schlüsselsatz |

Ein Profil enthält:

| Schlüssel | Inhalt |
|---|---|
| `name` | Anzeigename, Text bis 24 Zeichen |
| `blick` | mittlerer Abstand zwischen zwei Blicken in Minuten je Tagesabschnitt (`nacht`, `morgen`, `schule`, `vormittag_we`, `mittag`, `nachmittag`, `abend`; 0 = nie) |
| `reaktion` | Schwellen, bei denen das Kind handelt (Füttern, Spielen, Baden), Spielziel, höchste Rundenzahl je Blick, Geschick und Streuung |
| `verhalten` | Wahrscheinlichkeiten in Prozent: Vergessen (allgemein, Medizin, Licht aus), Betreuung nutzen, Kuchen statt Spielen, Nickerchen respektieren |

Die Schlüsselnamen sind die YAML-Pfade des Schemas (`gruppe.schluessel`, bei
Altersstufen und Profilen tiefer verschachtelt).

### Schwierigkeit (`schwierigkeit`)

`stufe` wählt, was simuliert wird: 0 = Normal, 1 = Schwer, 2 = Ultra,
3 = Alle. Beim Laden ist auch das Wort erlaubt (`normal`, `schwer`, `ultra`,
`alle`); gespeichert wird die Zahl. Bei 0 bis 2 rechnet der Simulator nur diese
Stufe, bei 3 alle drei Stufen mit denselben Seeds (dreifache Rechenzeit) und
liefert zusätzlich den Vergleich der Stufen. „Alle“ hat keine eigenen Faktoren.

Je Stufe (Unter-Gruppen `schwierigkeit.normal`, `schwierigkeit.schwer`,
`schwierigkeit.ultra`) gelten drei Faktoren in Prozent, die getrennt wirken:

| Schlüssel | Wirkt auf | Bereich |
|---|---|---|
| `abbau` | die Abbauraten von Satt, Fitness, Spaß und Hygiene und der Schmutz je Häufchen (`hygiene.haeufchen_abbau`) | 50 bis 200 in 5er-Schritten |
| `hp_verlust` | die HP-Verluste aus Mängeln (Verhungern, Müdigkeit, Langeweile, Häufchen, Schmutz) | 50 bis 300 in 5er-Schritten |
| `krankheit` | die Chance der Zufallskrankheit | 50 bis 300 in 5er-Schritten |

Unberührt bleiben der HP-Preis des Kuchens, das Wecken, die Wirkung der
Aktionen und die HP-Erholung. Die Standardwerte stehen in
[`sim-config.yml`](../../tools/html-helper/sim-config.yml); ihre Wirkung
beschreibt [[research_spiel_balancing#^9-38]].

### Häufchen und Hygiene

Diese Parameter der Gruppe `hygiene` bestimmen, was Liegenlassen und Wegmachen
von Häufchen kostet bzw. bringt (Werte und Bereiche im Schema):

| Schlüssel | Bedeutung |
|---|---|
| `haeufchen_max` | wie viele Häufchen höchstens gleichzeitig liegen; ist ein weiteres fällig, erscheint es nicht, und die Häufchen-Uhr startet neu wie nach einem Häufchen. Die Obergrenze des Reglers ist die Größe der Häufchen-Liste im Kern (`game::kMaxPoops`) |
| `haeufchen_abbau` | Hygiene-Verlust je liegendem Häufchen und Stunde, zusätzlich zum Hygiene-Abbau; wirkt mit dem Abbau-Faktor der Stufe und ist im Schlaf der Schonzeit und in der unruhigen Nacht gedämpft wie der Hygiene-Abbau; Wegmachen beendet den Verlust |
| `sauber` | Hygiene-Gewinn je weggemachtem Häufchen (nur dieser Gewinn; einen Einmal-Verlust beim Erscheinen gibt es nicht) |
| `baden` | Hygiene-Gewinn durch Baden |

Der Schlüssel `hygiene.haeufchen_kosten` (Hygiene-Verlust einmalig beim
Erscheinen eines Häufchens) gilt nicht mehr und ist kein unbekannter Schlüssel:
Beim Laden wird er ignoriert, mit einer Warnung, die auf `haeufchen_abbau`
verweist; sein Wert wird nicht umgerechnet. Beim Speichern entfällt er.

### Unruhige Nacht (`schlaf.unruhig`)

Regeln für ein nachts wach gebliebenes Tier (Licht nicht ausgeschaltet) von
`ab` bis zum Ende der Schonzeit; im Schlaf und in der Betreuung gelten sie
nicht.

| Schlüssel | Inhalt |
|---|---|
| `ab` | Beginn der unruhigen Nacht, Uhrzeit |
| `satt`, `spass`, `hygiene`, `fitness` | Abbau in Prozent der Tagesrate |
| `hp_verlust` | HP-Verlust aus Mängeln in Prozent des normalen Verlusts |
| `hp_boden` | HP fällt in dieser Nacht nicht unter diesen Wert, bzw. nicht unter den Stand bei Beginn, wenn er schon darunter lag |

### Allein-Schutz (`allein`)

Gilt, wenn das Kind seit `ab` Minuten nicht mehr nach dem Tier gesehen hat
(jeder Blick und jede Aktion setzt die Uhr zurück) und das Tier weder in der
Betreuung noch im Schlaf der Schonzeit noch in der unruhigen Nacht ist. Der
Schutz endet mit dem nächsten Blick.

| Schlüssel | Inhalt |
|---|---|
| `ab` | Minuten ohne Blick, bis das Tier als allein gelassen gilt |
| `hp_verlust` | HP-Verlust aus Mängeln in Prozent des normalen Verlusts |
| `hp_boden` | HP fällt im Schutz nicht unter diesen Wert, bzw. nicht unter den Stand bei Beginn, wenn er schon darunter lag |
| `max_pro_tag` | höchste Schutzminuten je Kalendertag |

### Stufen-Faktoren

Die Schlüssel `hunger`, `spieltrieb`, `krankheit`, `portion`, `haeufchen` und
`hygiene` je Altersstufe sind Faktoren in Prozent: `portion` wirkt auf das Satt
je Mahlzeit, `haeufchen` auf den Abstand von der Mahlzeit bis zum Häufchen,
`hygiene` auf den Hygiene-Abbau.

## Werte

- **Zahlen** mit Dezimalpunkt; ein String mit Dezimalkomma (`"2,5"`) wird
  gelesen.
- **Uhrzeiten** als String `"HH:MM"` (auch `H:MM` oder `HH.MM`), intern als
  Minuten seit Mitternacht. Eine Zahl wird als H.MM gelesen (`6.30` = 06:30,
  `7` = 07:00, auch als String `"6,3"`), eine ganze Zahl ab 24 als Minuten seit
  Mitternacht; beides ist ein Hinweis. Ungültig sind Stunde ab 24, Minute ab 60,
  mehr als zwei Nachkommastellen und negative Zahlen; eine ungültige Uhrzeit
  fällt auf den Standardwert (Warnung).
- **Wochentag** als Zahl 0 (Montag) bis 6 (Sonntag); gelesen werden auch die
  Kürzel `Mo` bis `So`.
- **Texte** (nur Profilname) werden auf Leerraum normalisiert und auf 24
  Zeichen gekürzt.

## Laden

Das Laden normalisiert jede Datei zu einer vollständigen Konfiguration:

- Fehlende Schlüssel bekommen den Standardwert; die Warnung nennt die Anzahl
  und die ersten Schlüssel.
- Jeder Wert wird auf seinen Bereich (min–max) geklemmt und auf die
  Schrittweite gerundet; beides ist eine Warnung mit Schlüsselpfad.
- Ein nicht lesbarer Wert (Typ, Liste, Boolean) fällt auf den Standardwert.
  Ein leerer Wert (`seed:`), `""` und `~` gelten als „kein Wert“ und ergeben
  ebenfalls den Standardwert.
- Drei Ordnungsketten werden erzwungen: die Grenzen der Tagesabschnitte in der
  Reihenfolge `morgen_ab` bis `nacht_ab`, `alter.ei_min` ≤ `alter.ei_max` und
  `hp.sterben_unter` ≤ `hp.krank_unter` ≤ `hp.gesund_ab`. Ein zu kleiner Wert wird
  auf den Vorgänger angehoben.
- `schlaf.unruhig.ab` wird in das Schonzeit-Fenster geklemmt
  (`schlaf.schonzeit_ab` bis `schlaf.schonzeit_bis`).
- Der Schlüssel `simulation.schwierigkeit` (ein Faktor in Prozent für alle
  Strafen) gilt nicht mehr und ist kein unbekannter Schlüssel: Fehlt
  `schwierigkeit.stufe`, wird die Stufe gewählt, deren Bezugswert dem alten
  Wert am nächsten liegt (100 = Normal, 110 = Schwer, 125 = Ultra); die Stufe
  behält ihre eigenen Faktoren (aus der Datei oder die Standardwerte), der alte
  Faktor selbst wird nicht übernommen. Eine Warnung nennt Stufe und Faktoren.
  Ist `schwierigkeit.stufe` gesetzt, wird der alte Schlüssel ignoriert
  (Warnung); ein ungültiger Wert wird ebenfalls ignoriert. Beim Speichern
  entfällt der alte Schlüssel.
- Der Schlüssel `hygiene.haeufchen_kosten` wird ebenso ignoriert, mit Warnung
  (s. [[#Häufchen und Hygiene]]); fehlen die
  Schlüssel `haeufchen_max` und `haeufchen_abbau`, gelten ihre Standardwerte.
- Unbekannte Schlüssel werden als Warnung gemeldet und ignoriert.
- Eine andere `version` als 1 ist eine Warnung; die Datei wird als Version 1
  gelesen. `version: "1"` gilt wie `version: 1`.
- Eine Datei ohne jeden Schlüssel bricht das Laden ab; die aktuellen Werte
  bleiben.

Parserfehler und Warnungen erscheinen gemeinsam in einem Hinweisdialog, das
Laden gelingt trotzdem.

### Herkunft der Werte beim Start

Es gibt keinen Autosave und keinen Zwischenspeicher im Browser; maßgeblich ist
die Datei `sim-config.yml`. Voraussetzung ist das Schema vom Server
([[spec_sim#Parameter-Schema|sim_schema.json]]); ohne es lädt die Seite nichts.
Beim Start gilt diese Reihenfolge:

1. Über `http://` wird `sim-config.yml` neben der Seite per `fetch` gelesen.
2. Sonst wird ein gemerktes Datei-Handle gelesen, wenn der Browser die
   Leseberechtigung noch gewährt; erst dann gilt es als Speicherziel.
3. Sonst gelten die Standardwerte, und ein fester Hinweis-Balken bietet den
   Knopf „sim-config.yml öffnen“.

Die Toolbar zeigt die Herkunft der Werte und „ungespeicherte Änderungen“,
solange sie von der Datei abweichen; vor dem Verlassen der Seite warnt der
Browser. Ein vorhandener Eintrag `esp32-tamagotchi.pflege-sim.v1` im `localStorage`
wird beim Start gelöscht.

## Speichern

Das Speichern schreibt immer die vollständige Konfiguration in
Schema-Reihenfolge, `version` zuerst, mit allen Kommentaren der Standarddatei.
Eine geladene Datei wird dadurch normalisiert: eigene Kommentare und
unbekannte Schlüssel gehen verloren.

**Speicherziel:** „Speichern“ schreibt ohne Rückfrage nur in die Datei, aus der
die aktuellen Werte tatsächlich gelesen wurden (bzw. in die zuletzt gespeichert
wurde) und für die ein Datei-Handle vorliegt. Ein in IndexedDB gemerktes Handle
allein ist kein Ziel; es dient nur als Startordner des Speichern-Dialogs. Bei
Standardwerten, bei per Server (`http://`) gelesener Datei und bei Datei ohne
Handle fragt „Speichern“ nach dem Ort, wie „Speichern unter…“ (Vorschlag
`sim-config.yml`). Im http-Fall wird `tools/html-helper/sim-config.yml`
gelesen; Toolbar und Meldung weisen darauf hin, dass zum Überschreiben genau
diese Datei zu wählen ist. Ohne File System Access API lädt „Speichern“ die
Datei herunter.

Zwei Läufe mit gleicher Konfiguration und gleichem Seed liefern dieselben
Ergebnisse; die Ergebnisse selbst stehen nicht in der Datei.
