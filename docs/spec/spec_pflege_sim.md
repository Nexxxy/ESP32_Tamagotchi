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
| `schwierigkeit` | gewählte Stufe (`stufe`), je Stufe `leicht`, `normal`, `schwer`, `ultra` die Faktoren `abbau`, `hp_verlust`, `krankheit` in Prozent, bei `leicht` dazu die Schlüssel der HP-Sicherung (s. u.) |
| `tagesabschnitte` | Grenzen des Kinder-Tages: `morgen_ab`, `schule_ab`, `mittag_ab`, `nachmittag_ab`, `abend_ab`, `nacht_ab` |
| `zeitaufwand` | Minuten je Aktion: Füttern, Sauber machen, Baden, Medizin, Spielen (je Runde), Licht, Betreuung (je Weg), Draufschauen |
| `abbau` | Abbau am Tag in Minuten je Punkt: `satt`, `fitness`, `spass`, `hygiene` |
| `hygiene` | Häufchen (Abstand und Streuung, Verzögerung nach der Mahlzeit, Obergrenze `haeufchen_max`, Schmutz je Häufchen `haeufchen_abbau`, Toleranz), Wirkung von Sauber machen und Baden, Schwellen (s. u.) |
| `hp` | Schwellen für Mängel und Krankheit, HP-Verlust je Mangel und Stunde, mittlere Zone, Erholung, Langeweile bei Müdigkeit, Heil-Buff mit Modus und Ablehnung, Zufallskrankheit (s. u.) |
| `aktionen` | Voraussetzungen und Wirkung von Füttern (Fisch/Knochen, Kuchen) und Spielen, ruhiges Spiel unter der HP-Grenze (s. u.) |
| `schlaf` | Schonzeit mit Spaß-Abbau und Häufchen, Licht, Einschlafen und Aufwachen, Wecken und Wieder-Einschlafen in der Nacht, Nickerchen; verschachtelt die Gruppe `unruhig` (unruhige Nacht, s. u.) |
| `betreuung` | Mindest- und Höchstdauer, Modus, Abbau, Untergrenzen für Satt, Fitness und Spaß (s. u.) |
| `allein` | Allein-Schutz: `ab`, `hp_verlust`, `hp_boden`, `max_pro_tag` (s. u.) |
| `start` | Startwerte nach dem Schlüpfen: HP, Satt, Fitness, Spaß, Hygiene |
| `alter` | `ei_min`, `ei_max` (Brutdauer des Eis in Minuten, im Schema ab 1 in 1er-Schritten), dazu je Stufe `baby`, `kind`, `jugend`, `erwachsen`, `alt` die Schlüssel `dauer`, `hunger`, `spieltrieb`, `krankheit`, `portion`, `haeufchen`, `hygiene` |
| `auswertung` | Schwellen, ab denen ein Bedarf zählt: `bedarf_satt`, `bedarf_spass`, `bedarf_hygiene` |
| `profile` | die Kinder-Profile `aktiv`, `normal`, `faul` mit identischem Schlüsselsatz |

Ein Profil enthält:

| Schlüssel | Inhalt |
|---|---|
| `name` | Anzeigename, Text bis 24 Zeichen |
| `blick` | mittlerer Abstand zwischen zwei Blicken in Minuten je Tagesabschnitt (`nacht`, `morgen`, `schule`, `vormittag_we`, `mittag`, `nachmittag`, `abend`; 0 = nie) |
| `reaktion` | Schwellen, bei denen das Kind handelt (Füttern, Spielen, Baden), Spielziel, höchste Rundenzahl je Blick, Geschick und Streuung |
| `verhalten` | Wahrscheinlichkeiten in Prozent: Vergessen (allgemein, Medizin, Licht aus), Betreuung nutzen, Kuchen statt Spielen, Nickerchen respektieren, Licht am Morgen (`licht_morgen`), nächtlicher Kontroll-Blick (`nacht_licht`) |

`licht_morgen` ist die Wahrscheinlichkeit, beim ersten Blick des Tages (nicht
nachts) das Licht anzuschalten, wenn es aus ist; sie wird einmal je Tag
gewürfelt, 0 heißt nie. `nacht_licht` ist die Wahrscheinlichkeit je Blick, bei
ausgeschaltetem Licht und Nachtschlaf in der Schonzeit kurz Licht zu machen,
nachzusehen (nachts nur Medizin) und das Licht am Ende des Blicks wieder
auszuschalten; 0 heißt nie. Beide Würfel fallen nur bei einer Wahrscheinlichkeit
über 0. Der Ablauf im Kind-Modell: [[arch_sim_konsole#Kind-Modell als Vorlage (kid.h)]].

Die Schlüsselnamen sind die YAML-Pfade des Schemas (`gruppe.schluessel`, bei
Altersstufen und Profilen tiefer verschachtelt).

### Schwierigkeit (`schwierigkeit`)

`stufe` wählt, was simuliert wird: 0 = Normal, 1 = Schwer, 2 = Ultra,
3 = Alle, 4 = Leicht. Beim Laden ist auch das Wort erlaubt (`leicht`, `normal`,
`schwer`, `ultra`, `alle`); gespeichert wird die Zahl. Bei 0, 1, 2 oder 4 rechnet
der Simulator nur diese Stufe, bei 3 alle vier Stufen mit denselben Seeds
(vierfache Rechenzeit, Reihenfolge Leicht, Normal, Schwer, Ultra) und liefert
zusätzlich den Vergleich der Stufen. „Alle“ hat keine eigenen Faktoren.

Leicht hat neben den Faktoren die Schlüssel `hp_boden`, `tage_ohne_pflege` und
`werte_unter` (HP-Sicherung). Auf Leicht wirkt das Licht nicht auf den Schlaf,
und es gibt keine Betreuung: Das Kind-Modell gibt dort nie ab.

Je Stufe (Unter-Gruppen `schwierigkeit.leicht`, `schwierigkeit.normal`,
`schwierigkeit.schwer`, `schwierigkeit.ultra`) gelten drei Faktoren in Prozent,
die getrennt wirken:

| Schlüssel | Wirkt auf | Bereich |
|---|---|---|
| `abbau` | die Abbauraten von Satt, Fitness, Spaß und Hygiene und der Schmutz je Häufchen (`hygiene.haeufchen_abbau`) | 50 bis 200 in 5er-Schritten |
| `hp_verlust` | die HP-Verluste aus Mängeln (Verhungern, Müdigkeit, Langeweile, Häufchen, Schmutz) | 50 bis 300 in 5er-Schritten |
| `krankheit` | die Chance der Zufallskrankheit | 50 bis 300 in 5er-Schritten |

Unberührt bleiben der HP-Preis des Kuchens, das Wecken, die Wirkung der
Aktionen und die HP-Erholung. Die Standardwerte stehen in
[`sim-config.yml`](../../tools/html-helper/sim-config.yml); ihre Wirkung
beschreibt [[research_spiel_balancing#^9-39]].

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

### Mittlere Zone, Erholung und Heil-Buff

Satt, Spaß und Hygiene kosten HP in zwei Zonen. Die Schwelle der starken Zone
sind `hp.verhungern_unter` (Satt), `hp.langeweile_unter` (Spaß) und
`hygiene.dreckig_unter` (Hygiene); darunter gilt der volle Verlust. Müdigkeit
(`hp.muede_unter`) und liegende Häufchen haben keine Zonen.

| Schlüssel | Bedeutung |
|---|---|
| `mittel_unter` | Grenze der mittleren Zone: Liegt ein Wert unter dieser Grenze, aber nicht unter der Schwelle seiner starken Zone, ist das ein Mangel der mittleren Zone. Er blockiert die HP-Erholung wie jeder Mangel (außer mit `mittel_erholung` = 1) und zählt zur selben Todesursache; unruhige Nacht, Allein-Schutz und Schonzeit wirken wie auf die starke Zone. Liegt die Grenze nicht über der Schwelle eines Werts, hat dieser keine mittlere Zone; 0 schaltet die Zone ab |
| `mittel_faktor` | Verlust eines Mangels der mittleren Zone in Prozent des vollen Verlusts, mal HP-Verlust-Faktor der Stufe |
| `mittel_erholung` | 0 = blockiert; 1 = läuft weiter: Mängel nur der mittleren Zone gelten für die Erholung nicht als Mangel, die Erholung wirkt neben ihren Verlusten (netto). Die Todesursache zählt weiter, solange irgendein Mangel besteht |
| `medizin_modus` | 0 = immer: Der Heil-Buff gibt seine HP zusätzlich, auch bei Mängeln. 1 = nur Stillstand: Besteht in einer Minute ein Mangel, gleicht er höchstens die Verluste der nicht starken Mängel dieser Minute aus (mittlere Zone, Müdigkeit, Häufchen), HP steigt dabei nie; Verluste der starken Zone gleicht er nie aus. Ohne Mangel wirkt er voll. Mit `mittel_erholung` = 1 zählen Mängel nur der mittleren Zone auch hier nicht als Mangel |

### Langeweile bei Müdigkeit und Medizin-Ablehnung

| Schlüssel | Bedeutung |
|---|---|
| `langeweile_muede_pause` | 0 = zählt: Langeweile kostet immer HP. 1 = ruht: Solange das Tier ein Nickerchen macht oder müde ist (Fitness unter `schlaf.nickerchen_unter`), kostet Langeweile keine HP, in keiner Zone. Sie blockiert dann die Erholung nicht und zählt weder für den Heil-Buff-Modus noch für die Medizin-Ablehnung noch für die Todesursache; als Mangel bleibt sie sichtbar (`Pet::deficit`, `Pet::deficitStrong`). Hunger, Schmutz, Müdigkeit und Häufchen kosten weiter HP |
| `medizin_ablehnen` | 0 = nimmt sie: Ein krankes Tier nimmt die Medizin immer. 1 = lehnt ab: Ein krankes Tier ohne laufenden Heil-Buff lehnt die Medizin ab, solange ein starker Mangel besteht (Satt, Spaß oder Hygiene unter ihrer Schwelle der starken Zone; ruhende Langeweile zählt nicht). Die Pille wird nicht verbraucht |
| `medizin_dauer` | Der Heil-Buff wirkt in genau so vielen Spielminuten nach der Gabe; er ist nicht stapelbar |

`Pet::medicineBlockedBy()` nennt den Grund der Ablehnung als Ursache
(Schmutz, Hunger, Langeweile, in dieser Reihenfolge geprüft, also in der
Reihenfolge der Pflege Baden, Füttern, Spielen) und `-1`, wenn die Medizin
geht; `canMedicine()` ist dann falsch. Der Grund wird aus den aktuellen Werten
gerechnet, nicht aus dem Stand der letzten Minute: Eine Aktion zwischen zwei
Minuten (z. B. Füttern) hebt die Ablehnung sofort auf. Ebenso liest `Pet::deficitNow(c)`
den Mangel `c` aus den aktuellen Werten mit denselben Schwellen wie der Minuten-Schritt
(im Ei und vor der ersten Minute `false`); das Bild des Tieres am Gerät nutzt es
([[spec_state_machine#Vom Spielkern zum Bild]]). Die Konsole meldet den
Grund als Statusfeld `medizin_grund` und als Zustandsbit 26; `act medizin`
antwortet mit `> err act: medizin: abgelehnt (<grund>)`
([[spec_sim#Konsolen-Protokoll]]).

### Spielen unter der HP-Grenze

`spielen_ab_hp` ist die HP-Grenze für volles Spielen. Darunter ist Spielen
nur als ruhiges Spiel möglich, wenn `spielen_krank_spass` über 0 liegt (0 = aus,
dann gibt es unter der Grenze kein Spielen); Fitness und Satt müssen wie sonst
reichen (`spielen_ab_fitness`, `spielen_ab_satt`). Eine Runde ruhiges Spiel gibt
`spielen_krank_spass` Prozent des normalen Spaßes (`spielen_spass` plus
Geschick mal `spielen_bonus`) und kostet `spielen_krank_fitness` Prozent der
normalen Fitness-Kosten.

### Schonzeit-Schlaf und Häufchen

| Schlüssel | Bedeutung |
|---|---|
| `schonzeit_abbau` | Anteil der Tagesrate, mit dem Satt und Hygiene im Schlaf der Schonzeit sinken |
| `schonzeit_spass_modus`, `schonzeit_spass` | Spaß im Schlaf der Schonzeit: 0 = wie `schonzeit_abbau`; 1 = der eigene Wert `schonzeit_spass` (Prozent der Tagesrate, mal Spieltrieb der Stufe) |
| `haeufchen_nacht_max` | Im Schlaf der Schonzeit erscheint ein fälliges Häufchen nur, wenn weniger als so viele liegen; sonst bleibt es weg, und die Häufchen-Uhr startet neu wie an der Grenze `hygiene.haeufchen_max`. 0 = aus |
| `schonzeit_haeufchen` | 0 = wie am Tag: liegende Häufchen kosten gedämpft Hygiene, und ihre Liegezeit bis zum HP-Verlust (`hygiene.haeufchen_toleranz`) läuft weiter. 1 = ruhen: sie kosten im Schlaf der Schonzeit keine Hygiene, und diese Minuten zählen nicht zur Liegezeit |

### Wecken und Wieder-Einschlafen in der Nacht

Füttern, Kuchen, Baden, Spielen und Medizin wecken ein schlafendes Tier
(Nickerchen und Nachtschlaf), auch wenn die Aktion abgelehnt wird (die
Konsole weckt vor der Ablehnung, `ActResult::woke`). Sauber machen weckt es
nur, wenn es ausgeführt wird (`Pet::clean` ruft `wake()` wie Baden); bei „alles
sauber machen“ (`CleanAll`) weckt und kostet nur die erste Reinigung, weil das
Tier danach wach ist. Eine abgelehnte Reinigung (kein Häufchen) weckt nicht und
kostet nichts. Licht an und aus wecken nicht sofort. Das Wecken kostet Fitness
und Spaß. Ein aus dem Nachtschlaf geweckte Tier schläft in der Schonzeit von
selbst wieder ein.

| Schlüssel | Bedeutung |
|---|---|
| `wecken_kosten` | Fitness, die das Wecken eines schlafenden Tieres kostet (nicht unter 0) |
| `wecken_spass` | Spaß, den das Wecken zusätzlich kostet (nicht unter 0); gilt für jedes Wecken, auch für abgelehnte Aktionen |
| `wieder_einschlafen_aus` | Minuten bei ausgeschaltetem Licht, nach denen ein nachts geweckte Tier von selbst wieder einschläft, gerechnet ab dem Ausschalten bzw. der letzten Aktion (das Spätere zählt). 0 = keine Sonderregel: wie `einschlafen`, gerechnet ab dem Ausschalten |
| `wieder_einschlafen_an` | dasselbe bei brennendem Licht, gerechnet ab der letzten Aktion; 0 = das Tier bleibt wach. Danach weckt das Licht das Tier nicht (auch nicht nach `aufwachen_licht`), bis das Licht aus- und wieder angeschaltet wird oder `taghell_ab` erreicht ist; ab dann zählt das Licht neu |
| `unruhig_nickerchen` | 0 = nur wach: Die unruhige Nacht gilt nur für ein waches Tier. 1 = auch im Nickerchen: Sie gilt auch, solange das Tier im Fenster der unruhigen Nacht ein Nickerchen macht; die Fitness steigt dabei wie im Nickerchen |

### Licht

- **Licht an** ist jederzeit möglich, solange die Lampe aus ist; es ist eine
  Aktion der Spiellogik (`Pet::lightOn`) und zählt wie Licht aus nicht als
  Pflege. Es weckt nicht sofort: Ein schlafendes Tier wacht erst auf, wenn
  seine Fitness über `aufwachen_fitness` liegt und das Licht länger als
  `aufwachen_licht` Minuten brennt, auch in der Schonzeit.
- **Licht aus** geht jederzeit, solange die Lampe an ist (`Pet::canLightOff()`):
  Das Licht ist ein Zustand des Zimmers, das Tier lehnt es nie ab, und es weckt
  ein schlafendes Tier nicht. Einschlafen kann das Tier nur in der Schonzeit bei
  Licht aus; Licht aus nach deren Ende lässt es nicht einschlafen.
- **`licht_aus_ab`** (Anzeigename „Spieler schaltet Licht aus ab“) und
  `taghell_ab` bilden ein Fenster (darf über Mitternacht gehen), in dem das
  **simulierte Kind** abends das Licht ausschaltet (`KidRules::lightWin`); für
  das Tier und die Tasten gilt es nicht.
- **Im Ei** ist die Lampe schaltbar wie sonst (die Konsole nimmt `act licht`,
  `licht_aus` und `licht_an` im Ei an, alle anderen Aktionen lehnt sie ab); das Ei
  merkt nichts, nach dem Schlupf wirkt der Lampenzustand auf das Tier. Um
  `taghell_ab` geht die Lampe auch im Ei von selbst an.

### Betreuung

| Schlüssel | Bedeutung |
|---|---|
| `min_dauer` | Minuten, vor denen sich das Tier nicht abholen lässt; 0 = jederzeit |
| `max_dauer` | Stunden bis zum Ende von selbst; danach steht das Tier wieder im Zimmer und zählt normal |
| `modus` | 0 = Untergrenzen: Die Abgabe räumt alle liegenden Häufchen weg und hebt Satt, Fitness und Spaß auf die Untergrenzen an; in der Betreuung sinken sie mit der vollen Tagesrate bis dorthin. 1 = sinkt langsam: Die Abgabe hebt nichts an und räumt nichts weg; Satt, Spaß und Fitness sinken mit `abbau` Prozent der Tagesrate (mal Stufen-, Schwierigkeits- und Fitness-Faktor), aber nie unter min(Wert bei der Abgabe, Untergrenze); liegende Häufchen kosten keine Hygiene, und ihre Liegezeit ruht bis zum Abholen |
| `abbau` | Prozent der Tagesrate im Modus 1 |
| `satt_min`, `fitness_min`, `spass_min` | Untergrenzen; `spass_min` 0 heißt keine Untergrenze: Spaß sinkt bis 0 |

In beiden Modi bleibt die Hygiene unverändert, HP sinkt nicht, es entstehen
keine neuen Häufchen (eine fällige Häufchen-Uhr verfällt), und es gibt keinen
Krankheitswurf. Das Tier altert weiter.

Die Abgabe (`Pet::daycareStart`) geht immer und hat keine Bedingung; auch
Aktionen bleiben in der Betreuung möglich. „Einmal am Tag“ gilt nur im
Kind-Modell ([[arch_sim_konsole#Kind-Modell als Vorlage (kid.h)]]), nicht im
Kern. Die Rückfrage vor der Abgabe gehört zur Bedienung des Geräts, nicht zur
Spiellogik.

#### Lebensende in der Betreuung

Das Lebensende wartet in der Betreuung: Endet die Lebenszeit (`gesamt`), während
das Tier in der Betreuung ist, lebt es dort weiter (`Pet::alive()` ist wahr, die
Stufe bleibt die letzte, die Minuten laufen, HP sinkt nicht, ein Geist ist dort
nicht möglich). Der Engel kommt im ersten Minuten-Schritt, in dem das Tier nicht
mehr in der Betreuung ist: nach dem Abholen oder im Schritt der Höchstdauer. Ohne
Betreuung bleibt das Ende die letzte Minute der Lebenszeit. `Pet::endMinute()` ist
das tatsächliche Ende, `Pet::total()` das geplante; `Pet::daycareMinutesToReturn()`
liefert lesend die Minuten bis zur Höchstdauer. Der Simulator rechnet die Regel mit
(Kind-Modell und Prototyp-Pet); sie trifft nur Leben, deren Ende in eine Betreuung
fällt, also das Kind-Profil, das tagsüber abgibt. Warum und wie sich das auswirkt:
[[decisions]].

### Unruhige Nacht (`schlaf.unruhig`)

Regeln für ein nachts wach gebliebenes Tier (Licht nicht ausgeschaltet) von
`ab` bis zum Ende der Schonzeit; im Nachtschlaf und in der Betreuung gelten sie
nicht, im Nickerchen nur mit `schlaf.unruhig_nickerchen` = 1.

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
| `max_pro_tag` | höchste Schutzminuten je Kalendertag; 0 schaltet den Schutz ab |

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
  Wert am nächsten liegt (100 = Normal, 110 = Schwer, 125 = Ultra; Leicht hat
  keinen Bezugswert); die Stufe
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
