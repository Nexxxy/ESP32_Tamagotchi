---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Tag, Nacht und Schlaf

Teil von [[konzept_spiel]]. Das Tier hat einen eigenen Schlafrhythmus, der mit
der echten Uhrzeit verknüpft ist. Der Nachtschlaf braucht Dunkelheit: Der
Spieler schaltet das Licht im Zimmer abends selbst aus. Zahlen nennt das
Konzept nicht, sondern den Parameter-Pfad aus `tools/sim/schema/params.json`
([[konzept_spiel#Wo die Zahlen stehen]]).

## Zusammenfassung

Durch ein Fenster im Hintergrund sieht der Spieler tagsüber die Sonne, nachts
den Mond. Das Licht im Zimmer kann der Spieler jederzeit ein- und ausschalten;
schaltet er es nachts aus, schläft das Tier nach wenigen Minuten ein. Der Nachtschlaf ist bis
`schlaf.schonzeit_bis` Schonzeit. Morgens weckt das Licht, spätestens das
Tageslicht ab `schlaf.taghell_ab`, ein ausgeschlafenes Tier. Tagsüber macht ein
müdes Tier ein Nickerchen, wenn man es lässt. Bleibt das Licht nachts an, wird
die Nacht unruhig: Das Tier ist am Morgen hungrig und müde, aber am Leben. Für
die Schule gibt der Spieler es in die Betreuung; wer das Tier lange nicht
ansieht, riskiert es, ohne Schutz. Ist das Gerät aus, verliert das Tier keine HP
und altert nicht.

## Tag und Nacht

| Zeit | Fenster | Licht |
|---|---|---|
| von `schlaf.schonzeit_bis` bis `schlaf.schonzeit_ab` | Sonne | ab `schlaf.taghell_ab` taghell, die Lampe geht von selbst an; das Tier schläft bei Licht aus nicht ein |
| von `schlaf.schonzeit_ab` bis `schlaf.schonzeit_bis` | Mond | bei Licht aus schläft das Tier ein |

Das Spiel kennt die echte Uhrzeit; das Gerät behält sie auch im
ausgeschalteten Zustand ([[konzept_spiel#Rahmenbedingungen]]).

## Das Licht

In `Home` steht eine Lampe. Das Licht ist ein **Zustand von `Home`**: Der
Spieler kann es **jederzeit ein- und ausschalten**, am Tag, in der Nacht, im Ei
und auch, wenn das Tier schläft; das Tier entscheidet das nicht und lehnt es nie
ab, und das Ausschalten weckt es nicht. Eine Wirkung hat das Licht nur **auf das
Tier**: Es schläft nur nachts bei ausgeschaltetem Licht ein, und eingeschaltetes
Licht weckt es ([[#Schlafen und Aufwachen]]).

Wann das Kind abends das Licht ausmacht, ist eine Eigenschaft des Spielers, nicht
des Tieres: In der Simulation schaltet das simulierte Kind es ab
`schlaf.licht_aus_ab` bis zum Taghell (`schlaf.taghell_ab`) aus, nicht nur bis
zum Ende der Schonzeit (`schlaf.schonzeit_bis`); das Fenster gilt nicht für das
Spiel am Gerät.

Ab dem Taghell ist es hell genug: Die Lampe geht von selbst an, und das
Tageslicht zählt wie eingeschaltetes Licht. Abends brennt sie wieder, bis der
Spieler sie ausschaltet.

Ruht das Tier im `Sickroom`, weil die Medizin wirkt
([[konzept_spiel_bedienung#Zimmer]]), dunkelt das ausgeschaltete Licht nachts
auch dieses Zimmer so stark ab wie `Home`; dort schläft es auch ein.

## Schlafen und Aufwachen

Auf Leicht gilt statt der Lampe die Uhr ([[#Schlaf auf Leicht]]).

- **Einschlafen:** Ist das Licht aus und es ist Nacht, schläft das Tier nach
  wenigen Minuten ein (`schlaf.einschlafen`). Das geht nur in der Schonzeit; wer
  das Licht erst nach deren Ende ausmacht, lässt das Tier nicht mehr
  einschlafen.
- **Kein Nachtschlaf bei Licht:** Bei eingeschaltetem Licht schläft das Tier
  nachts nicht ein, es bleibt wach.
- **Kurz nachschauen weckt nicht:** Schaltet der Spieler das Licht an, während
  das Tier schläft, wacht es nicht sofort auf; es schläft sichtbar weiter, und
  das Kind ist beruhigt. So kann man nachsehen, ob es noch schläft, solange das
  Licht nicht länger als `schlaf.aufwachen_licht` Minuten brennt. Eine Pille
  weckt es dagegen wie jede Pflege ([[#Aktionen in der Nacht]]).
- **Aufwachen:** Das Tier wacht auf, wenn es fit ist (Fitness über
  `schlaf.aufwachen_fitness`) und das Licht länger als `schlaf.aufwachen_licht`
  Minuten an ist, ab dem Taghell also auch durch das Tageslicht.

### Morgens und der Kontroll-Blick

Am Morgen schaltet das Kind das Licht an und lässt das Tier aufwachen. Nachts
kann es einen **Kontroll-Blick** machen: Licht an, schauen, Licht wieder aus.
Das weckt das Tier nicht und ändert keine Werte, solange das Licht nicht länger
als `schlaf.aufwachen_licht` Minuten brennt; das Kind ist beruhigt, das Tier
schläft weiter.

### Schlaf auf Leicht

Auf dem Grad Leicht ist das Licht Deko: Das Kind darf es schalten, es hat aber
keine Wirkung auf das Tier. Es schläft in der Schonzeit
`schlaf.einschlafen` Minuten nach ihrem Beginn ein und wacht mit dem Taghell auf,
wenn es ausgeschlafen ist. Weil die unruhige Nacht nur durch ein vergessenes
Licht entsteht, gibt es sie auf Leicht nicht.

### Aktionen in der Nacht

Nachts kann das Kind alles tun. Füttern, Kuchen, Baden, Spielen und Medizin
wecken das schlafende Tier, auch wenn das Tier die Aktion ablehnt; es schüttelt
dann wach den Kopf, mit dem Symbol des Grundes ([[konzept_spiel_bedienung#Ablehnungen]]).
Das Wecken kostet etwas Fitness (`schlaf.wecken_kosten`) und etwas Spaß
(`schlaf.wecken_spass`). **Sauber machen** weckt das Tier, wenn es ausgeführt
wird (dieselben Kosten; das Tier geht dafür nach `Utility`); eine abgelehnte
Reinigung (kein Häufchen) weckt es nicht und zeigt nichts. Auch **Licht an** und **Licht aus** wecken es nicht,
weil es der Kontroll-Blick ist. Das Tier wacht nachts nicht von selbst auf,
weil es etwas braucht: Es ruft nie. Ein nachts geweckte Tier schläft in der Schonzeit von
selbst wieder ein, die Nacht stellt sich also von allein wieder her:

- **Bei Licht aus** `schlaf.wieder_einschlafen_aus` Minuten nach dem
  Ausschalten bzw. nach der letzten Aktion (das Spätere zählt).
- **Bei Licht an** `schlaf.wieder_einschlafen_an` Minuten nach der letzten
  Aktion. Dann weckt das Licht es nicht, bis das Licht aus- und wieder
  angeschaltet wird oder das Taghell erreicht ist (`schlaf.taghell_ab`).

Solange es wach ist, gilt ab `schlaf.unruhig.ab` der Schutz der unruhigen Nacht
([[#Unruhige Nacht]]).

## Schonzeit

Der Nachtschlaf ist die Schonzeit, aber nur von `schlaf.schonzeit_ab` bis
`schlaf.schonzeit_bis`:

- **Satt und Hygiene** sinken stark gebremst (`schlaf.schonzeit_abbau`),
  **Spaß** mit einem eigenen Anteil der Tagesrate
  (`schlaf.schonzeit_spass_modus`, `schlaf.schonzeit_spass`): Das Tier ist am
  Morgen etwas gelangweilt.
- **Häufchen:** Sie entstehen, schaden aber nicht: Schmutz und Toleranz-Uhr
  ruhen in der Schonzeit (`schlaf.schonzeit_haeufchen`). Über Nacht liegen nur
  wenige Häufchen (`schlaf.haeufchen_nacht_max`), damit das Kind am Morgen nicht
  vor einem Berg steht. Ein fälliges weiteres Häufchen erscheint nicht.
- **HP** sinkt nie; es wird nicht auf Zufallskrankheit gewürfelt.
- **Fitness** steigt (`schlaf.fitness_nacht`).

Nach dem Ende der Schonzeit laufen die Werte normal, auch wenn das Tier noch
schläft. Ausschlafen hat also seinen Preis.

## Unruhige Nacht

Bleibt das Tier nachts wach, weil das Licht nicht ausgeschaltet wurde, gibt es
keine Schonzeit. Statt der vollen Tagesregeln gilt von `schlaf.unruhig.ab` bis
`schlaf.schonzeit_bis` eine eigene, gedämpfte Regel; davor gelten die normalen
Regeln. Schläft das Tier ein, weil das Licht doch noch ausgeht, gilt wieder die
Schonzeit.

| Wert | in der unruhigen Nacht |
|---|---|
| Satt | sinkt mit dem Anteil `schlaf.unruhig.satt` der Tagesrate |
| Spaß | sinkt mit dem Anteil `schlaf.unruhig.spass` der Tagesrate |
| Hygiene | sinkt mit dem Anteil `schlaf.unruhig.hygiene` der Tagesrate |
| Fitness | sinkt leicht (Anteil `schlaf.unruhig.fitness` der Tagesrate), statt sich zu erholen |
| HP-Verlust | Mängel kosten nur den Anteil `schlaf.unruhig.hp_verlust` der sonst fälligen HP |
| HP-Boden | HP fällt in dieser Nacht nicht unter `schlaf.unruhig.hp_boden`; lag sie bei Beginn schon darunter, nicht unter den Stand bei Beginn |

Der Schutz gilt auch, wenn das Tier bei Licht an ein Nickerchen macht
(`schlaf.unruhig_nickerchen`), nicht nur, solange es wach ist; die Fitness
steigt dabei wie im Nickerchen. Die unruhige Nacht beginnt erst bei
`schlaf.unruhig.ab`, später als die Schonzeit: Zwischen `schlaf.schonzeit_ab`
und `schlaf.unruhig.ab` ist das Kind noch da. Auf Normal soll in dieser Zeit
ohne jede Aktion kein Tier sterben; auf Schwer und Ultra darf abendliches
Vergessen Folgen haben.

Am Morgen findet das Kind ein hungriges, schmutziges, gelangweiltes,
übermüdetes Tier: Es lebt, braucht aber viel Pflege. In der Simulation hat ein
normales Kind auf Normal am Morgen noch recht viel HP, aber niedrige Werte bei
Satt, Spaß, Fitness und Hygiene; dass der Spaß morgens niedrig ist, ist
gewollt, denn nach dem Aufwachen ist erst Spielen dran. Die gemessenen Werte
und dass in dieser Nacht kein Tier zum Geist wird:
[[research_spiel_balancing#^9-39]]. Ein vergessenes Licht ist damit teuer,
aber kein Todesurteil ([[decisions]]).

Nach dem Ende der Schonzeit gelten die normalen Tagesregeln, auch wenn das Tier
noch wach ist.

## Nickerchen am Tag

Das Tier hat einen eigenen Rhythmus: Ist es tagsüber müde (Fitness unter
`schlaf.nickerchen_unter`) und lässt man es `schlaf.nickerchen_ruhe` Minuten
lang in Ruhe, macht es von selbst ein Nickerchen, bei Sonnenschein und ohne
dass das Licht ausgeht. Im Nickerchen holt es Fitness auf
(`schlaf.fitness_nickerchen`) und wacht von selbst wieder auf, wenn es
ausgeschlafen ist (Fitness ab `schlaf.nickerchen_bis`).

Dieselben Regeln wie in der Nacht ([[#Aktionen in der Nacht]]): Füttern,
Kuchen, Baden, Spielen und Medizin wecken es, auch wenn sie abgelehnt werden;
Sauber machen weckt es nur, wenn es ausgeführt wird. Weil es geweckt wurde, verliert es etwas Fitness
(`schlaf.wecken_kosten`) und Spaß (`schlaf.wecken_spass`); ein müdes Tier
schläft dann bald wieder ein.

Das Nickerchen ist keine Schonzeit; die übrigen Werte sinken normal weiter.
Es hängt nur von der Fitness ab: Auch ein krankes, müdes Tier macht ein
Nickerchen, wenn man es lässt. Im Nickerchen kostet Langeweile keine HP
([[konzept_spiel_werte#Was HP kostet]]); so kann sich ein krankes, gelangweiltes
und müdes Tier ausschlafen, ohne weiter zu verlieren.

**[offen]** Ob auch der Blick auf den Status das Nickerchen weckt.

## Betreuung

Für Schule und andere lange Abwesenheiten gibt der Spieler das Tier in die
Betreuung, z. B. zu einer Tagesmutter oder zur Oma. Das Zimmer ist dann leer,
an der Tür hängt ein Zettel. Später holt der Spieler das Tier wieder ab; dafür
braucht es einen Sperrcode, damit es nicht aus Versehen geschieht
([[konzept_spiel_bedienung#Betreuung und Sperrcode]]). Auf Leicht gibt es keine
Betreuung, das Tier ist immer da.

- **Grenzen:** Die Abgabe geht jederzeit, das Tier weigert sich nie; das Kind
  muss morgens zur Schule oder auf einen Geburtstag können. Nur ein Ei gibt man
  nicht ab: Es braucht keine Betreuung. Ein schlafendes Tier wird für die
  Abgabe nicht geweckt, sie kostet nichts. Eine Rückfrage
  („Wirklich abgeben?“) verhindert die versehentliche Abgabe. Die Betreuung
  dauert mindestens `betreuung.min_dauer` Minuten und höchstens
  `betreuung.max_dauer` Stunden; abgeben kann der Spieler es auch früh am
  Morgen, noch in der Schonzeit. Vor Ablauf der Mindestdauer lässt es sich nicht
  abholen, damit Abgeben und sofortiges Abholen nicht als Reset taugt; die
  Betreuung ist für Schule und Geburtstag da. Holt der Spieler das Tier nicht
  ab, steht es nach der Höchstdauer wieder im Zimmer, und die normalen Regeln
  gelten; ein Ganztag (Schule von etwa 7:30 bis 16:00) soll hineinpassen.
- **Keine Anhebung, kein Aufräumen:** Die Abgabe hebt keinen Wert an und
  räumt nichts weg. Liegende Häufchen bleiben liegen, kosten in der Betreuung
  aber keine Hygiene, und ihre Liegezeit ruht bis zum Abholen. Es entstehen
  keine neuen Häufchen: Ein dort fälliges Häufchen verfällt, und die
  Häufchen-Uhr beginnt neu. HP sinkt nicht, und es wird nicht auf
  Zufallskrankheit gewürfelt.
- **Sinkt langsam:** Satt und Fitness sinken mit einem Anteil der Tagesrate
  (`betreuung.abbau`), aber nie unter min(Wert bei der Abgabe, Untergrenze):
  `betreuung.satt_min`, `betreuung.fitness_min`. Diese Untergrenzen liegen
  über den Nickerchen- und Hunger-Grenzen; das Tier kommt wach zurück. Die
  Hygiene bleibt unverändert.
- **Spaß kostet:** Spaß sinkt mit demselben Anteil der Tagesrate, hat aber keine
  schützende Untergrenze (`betreuung.spass_min`) und kann bis 0 sinken. Das
  Tier vermisst den Spieler: Die Betreuung kostet spürbar, und nach dem
  Abholen ist erst Spielen dran.
- **Altern:** Das Tier altert in der Betreuung normal weiter und kann sich
  dort auch entwickeln; nach der Rückkehr steht es in der neuen Stufe da (die
  Verwandlung läuft in der Betreuung nicht). Nur das Lebensende wartet: Endet
  die Lebenszeit, während das Tier in der Betreuung ist, kommt der Engel erst
  nach der Rückkehr (Abholen oder Höchstdauer), im Zimmer. Das Kind soll das
  Ende seines Tieres nicht versäumen ([[konzept_spiel_leben#Enden]]). Einen
  Geist gibt es in der Betreuung nicht, weil HP dort nicht sinkt.

## Allein gelassen

Dafür gibt es keinen Schutz. Wer das Tier lange nicht ansieht, zahlt die
vollen Strafen, auch an einem Schultag ohne Betreuung: Nicht-Hinschauen darf
nie helfen, auch kein HP-Boden (die Regler `allein.*` bleiben mit
`allein.max_pro_tag` ausgeschaltet). Faule Pflege bleibt tödlich, das ist
gewollt ([[decisions]]). Wer die Schule überbrücken will, gibt das Tier in die
Betreuung ([[#Betreuung]]).

Vergisst das Kind die Abgabe einmal, soll das auf Normal nicht das Geist-Ende
bedeuten: Ein Schultag von 7:30 bis 16:00 ohne jede Aktion übersteht das Tier
in jeder Altersstufe in der Regel, auch wenn der Morgen schlecht war. Der
Preis ist viel Pflege danach. Ein am Morgen krankes Tier ist ausgenommen: Es
braucht vor der Schule Medizin ([[research_spiel_balancing#^9-39]]).

## Wenn das Gerät aus ist

Das laufende Leben ist gespeichert und geht beim Einschalten weiter. Gespeichert
wird beim Start des Lebens, nach jeder Aktion, bevor das Display ausgeht, bei
Entwicklung und am Lebensende. Jeder Neustart zählt wie ein Einschalten: Das
Spiel rechnet die Zeit seit dem letzten Speichern nach, in echten Minuten und
mit festen Schutzregeln (Firmware, ohne Parameter in `params.json`). Kennt das
Gerät die Uhrzeit nicht, zählt die Aus-Zeit als null: Das Tier wird für eine
fehlende Uhr nie bestraft.

- **Kein Ende, keine HP-Änderung:** Solange das Gerät aus ist, bleibt HP
  unverändert; eine Zufallskrankheit wird nicht gewürfelt.
- **Kein Altern:** Die Zeit zählt nicht fürs Alter. Der Engel braucht echte
  Laufzeit.
- **Keine Müdigkeit:** Die Fitness sinkt nicht. Sonst wollte das Tier nach
  dem Einschalten nur schlafen, und der Spieler könnte sich nicht um es
  kümmern. Hat es beim Ausschalten geschlafen, erholt sich die Fitness in den
  Nachtstunden wie im Nachtschlaf (`schlaf.fitness_nacht`).
- **Wach am Tag:** Die Lampe geht auch in der Aus-Zeit um `schlaf.taghell_ab`
  an. Wer außerhalb der Schonzeit einschaltet, findet ein waches Tier; in der
  Schonzeit schläft es weiter.
- **Bedürfnisse wachsen:** Satt, Hygiene und Spaß sinken weiter. Das Tier
  kann beim Einschalten hungrig sein oder sich langweilen. Die Häufchen-Uhr
  läuft mit ihren normalen Regeln weiter, bis zur Grenze
  `hygiene.haeufchen_max`. Satt und Spaß sinken in der Aus-Zeit aber höchstens bis 20:
  Ein leerer Akku soll das Tier nicht töten.
- **Schonfrist:** Nach dem Einschalten kostet kein Mangel 30 Minuten lang HP;
  danach kostet jeder Mangel wieder HP.
- **Nachts gebremst:** Fällt die Aus-Zeit in die Nacht (Schonzeit,
  `schlaf.schonzeit_ab` bis `schlaf.schonzeit_bis`), sinken diese Werte für die
  Nachtstunden nur so stark wie in der Schonzeit des Nachtschlafs, für die
  Tagstunden mit der Tagesrate. Ein über Nacht ausgeschaltetes Gerät bestraft
  also nicht ([[decisions]]).
- **Uhren des Tieres pausieren:** Die Brutzeit des Eis, der Heil-Buff, das
  Einschlafen und das Nickerchen laufen wie das Alter nur bei
  eingeschaltetem Gerät. Nach der echten Uhr geht dagegen das Ende der
  Betreuung nach der Höchstdauer (`betreuung.max_dauer`): Wer länger
  ausschaltet, findet das Tier danach im Zimmer.

Davon zu unterscheiden ist das **dunkle Display**
([[konzept_spiel_bedienung#Display aus]]): Dann ist das Gerät an, und das
Tier lebt nach den normalen Regeln weiter.

## Offene Fragen

Derzeit keine zu Tag, Nacht und Schlaf außer dem Status-Blick beim Nickerchen
([[#Nickerchen am Tag]]); die Aktionen in der Nacht stehen in
[[#Aktionen in der Nacht]].
