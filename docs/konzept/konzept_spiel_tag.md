---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Tag, Nacht und Schlaf

Teil von [[konzept_spiel]]. Das Tier hat einen eigenen Schlafrhythmus, der mit
der echten Uhrzeit verknüpft ist. Der Nachtschlaf braucht Dunkelheit: Der
Spieler schaltet das Licht im Zimmer abends selbst aus.

## Zusammenfassung

Durch ein Fenster im Hintergrund sieht der Spieler tagsüber die Sonne, nachts
den Mond. Ab 18 Uhr kann er das Licht ausschalten; dann schläft das Tier nach
wenigen Minuten ein. Der Nachtschlaf ist bis 7 Uhr Schonzeit. Morgens weckt
das Licht, spätestens das Tageslicht um 8 Uhr, ein ausgeschlafenes Tier.
Tagsüber macht ein müdes Tier ein Nickerchen, wenn man es lässt. Bleibt das
Licht nachts an, wird die Nacht unruhig: Das Tier ist am Morgen hungrig und
müde, aber am Leben. Für die Schule gibt der Spieler es in die Betreuung; wer
das Tier lange nicht ansieht, riskiert es, ohne Schutz. Ist das Gerät
aus, stirbt und altert das Tier nicht.

## Tag und Nacht

| Zeit | Fenster | Licht |
|---|---|---|
| 7:00–17:59 | Sonne | ausschalten nur bis 8:00 möglich; ab spätestens 8:00 taghell |
| 18:00–6:59 | Mond | ausschalten möglich |

Das Spiel kennt die echte Uhrzeit; das Gerät behält sie auch im
ausgeschalteten Zustand ([[konzept_spiel#Rahmenbedingungen]]).

## Das Licht

Im Zimmer steht eine Lampe. **Einschalten kann der Spieler sie jederzeit**,
auch nachts. **Ausschalten ist immer eine Handlung des Spielers**, und zwar
von 18 Uhr bis zum Taghell um 8 Uhr, nicht erst ab 18 Uhr und nicht nur bis
7 Uhr: Wer beim Nachschauen nicht auf die Uhr achtet, kann das Licht auch kurz
nach dem Ende der Schonzeit noch ausmachen.

Spätestens um 8 Uhr ist es taghell: Die Lampe wird nicht mehr gebraucht und
geht von selbst aus, und das Tageslicht zählt wie eingeschaltetes Licht.
Abends brennt sie wieder, bis der Spieler sie ausschaltet.

## Schlafen und Aufwachen

- **Einschlafen:** Ist das Licht aus und es ist Nacht, schläft das Tier nach
  etwa 3 bis 5 Minuten ein. Das geht nur in der Schonzeit; wer das Licht erst
  zwischen 7 und 8 Uhr ausmacht, lässt das Tier nicht mehr einschlafen.
- **Kein Nachtschlaf bei Licht:** Bei eingeschaltetem Licht schläft das Tier
  nachts nicht ein, es bleibt wach.
- **Kurz nachschauen weckt nicht:** Schaltet der Spieler das Licht an, während
  das Tier schläft, wacht es nicht sofort auf; es schläft sichtbar weiter, und
  das Kind ist beruhigt. So kann man nachsehen, ob es noch schläft, und auch
  eine Pille anbieten (rund 3 Minuten Licht), ohne es zu wecken.
- **Aufwachen:** Das Tier wacht auf, wenn es fit ist (Fitness über 90) und das
  Licht länger als 3 Minuten an ist, ab 8 Uhr also auch durch das
  Tageslicht.

### Morgens und der Kontroll-Blick

Am Morgen schaltet das Kind das Licht an und lässt das Tier aufwachen. Nachts
kann es einen **Kontroll-Blick** machen: Licht an, schauen, Licht wieder aus.
Das weckt das Tier nicht und ändert keine Werte, solange das Licht nicht länger
als 3 Minuten brennt; das Kind ist beruhigt, das Tier schläft weiter.

## Schonzeit

Der Nachtschlaf ist die Schonzeit, aber nur von 18 bis 7 Uhr:

- **Satt und Hygiene** sinken stark gebremst (Vorschlag: 25 % der
  Tagesrate), **Spaß** mit der Hälfte der Tagesrate: Das Tier ist am Morgen
  etwas gelangweilt.
- **Häufchen:** Sie entstehen, schaden aber nicht: Schmutz und Toleranz-Uhr
  ruhen in der Schonzeit. Über Nacht liegt höchstens ein Häufchen, damit das
  Kind am Morgen nicht vor einem Berg steht. Ein fälliges weiteres Häufchen
  erscheint nicht.
- **HP** sinkt nie.
- **Fitness** steigt.

Ab 7 Uhr laufen die Werte normal, auch wenn das Tier noch schläft.
Ausschlafen hat also seinen Preis.

**[offen]** Wie schnell die Fitness steigt.

## Unruhige Nacht

Bleibt das Tier nachts wach, weil das Licht nicht ausgeschaltet wurde, gibt es
keine Schonzeit. Statt der vollen Tagesregeln gilt von 21 Uhr bis 7 Uhr eine
eigene, gedämpfte Regel; vor 21 Uhr gelten die normalen Regeln. Schläft das
Tier ein, weil das Licht doch noch ausgeht, gilt wieder die Schonzeit.

| Wert | in der unruhigen Nacht |
|---|---|
| Satt | sinkt mit 60 % der Tagesrate |
| Spaß | sinkt mit 75 % der Tagesrate |
| Hygiene | sinkt mit 75 % der Tagesrate |
| Fitness | sinkt leicht (25 % der Tagesrate), statt sich zu erholen |
| HP-Verlust | Mängel kosten nur 25 % der sonst fälligen HP |
| HP-Boden | HP fällt in dieser Nacht nicht unter 40; lag sie bei Beginn schon darunter, nicht unter den Stand bei Beginn |

Am Morgen findet das Kind ein hungriges, schmutziges, gelangweiltes,
übermüdetes Tier: Es lebt, braucht aber viel Pflege. In der Simulation sind
das bei einem normalen Kind etwa HP 56, Satt 8, Hygiene 16, Spaß 7 und Fitness 7
([[research_spiel_balancing#^9-37]]). Ein vergessenes Licht ist damit teuer, aber kein
Todesurteil ([[decisions]]).

Ab 7 Uhr gelten die normalen Tagesregeln, auch wenn das Tier noch wach ist.

## Nickerchen am Tag

Das Tier hat einen eigenen Rhythmus: Ist es tagsüber müde (Fitness unter 40)
und lässt man es in Ruhe, macht es von selbst ein Nickerchen, bei
Sonnenschein und ohne dass das Licht ausgeht. Im Nickerchen holt es Fitness
auf und wacht von selbst wieder auf, wenn es ausgeschlafen ist.

Aktionen wie Füttern, Baden oder Spielen wecken es; weil es geweckt wurde,
verliert es etwas Fitness.

Das Nickerchen ist keine Schonzeit; die übrigen Werte sinken normal weiter.

**[offen]** Wie lange ein Nickerchen dauert, wie viel Fitness es bringt und
wie viel das Wecken kostet; ob auch der Blick auf den Status weckt.

## Betreuung

Für Schule und andere lange Abwesenheiten gibt der Spieler das Tier in die
Betreuung, z. B. zu einer Tagesmutter oder zur Oma. Das Zimmer ist dann leer,
an der Tür hängt ein Zettel. Später holt der Spieler das Tier wieder ab; dafür
braucht es einen Sperrcode, damit es nicht aus Versehen geschieht
([[konzept_spiel_bedienung#Betreuung und Sperrcode]]).

- **Grenzen:** einmal am Tag, mindestens 1 Stunde und höchstens 8 Stunden;
  abgeben kann der Spieler es auch früh am Morgen vor 7 Uhr. Vor Ablauf der
  Stunde lässt es sich nicht abholen, damit Abgeben und sofortiges Abholen
  nicht als Reset taugt; die Betreuung ist für Schule und Geburtstag da. Holt
  der Spieler das Tier nicht ab, steht es nach den 8 Stunden wieder im Zimmer,
  und die normalen Regeln gelten.
- **Keine Anhebung, kein Aufräumen:** Die Abgabe hebt keinen Wert an und
  räumt nichts weg. Liegende Häufchen bleiben liegen, kosten in der Betreuung
  aber keine Hygiene, und ihre Liegezeit ruht bis zum Abholen. Es entstehen
  keine neuen Häufchen. HP sinkt nicht.
- **Sinkt langsam:** Satt, Fitness und Spaß sinken mit der Hälfte der
  Tagesrate, aber nie unter min(Wert bei der Abgabe, Untergrenze): Satt 40,
  Fitness 50, Spaß 20. Die Untergrenzen liegen über den Nickerchen- und
  Langeweile-Grenzen; das Tier kommt wach zurück, vermisst den Spieler und
  will spielen. Die Hygiene bleibt unverändert.
- **Altern:** Das Tier altert in der Betreuung normal weiter.

## Allein gelassen

Dafür gibt es keinen Schutz. Wer das Tier lange nicht ansieht, zahlt die
vollen Strafen, auch an einem Schultag ohne Betreuung: Nicht-Hinschauen darf
nie helfen, auch kein HP-Boden. Faule Pflege bleibt tödlich, das ist gewollt
([[decisions]]). Wer die Schule überbrücken will, gibt das Tier in die
Betreuung ([[#Betreuung]]).

## Wenn das Gerät aus ist

Beim Einschalten rechnet das Spiel die vergangene Zeit nach, mit festen
Schutzregeln:

- **Kein Tod, keine HP-Änderung:** Solange das Gerät aus ist, bleibt HP
  unverändert; eine Zufallskrankheit wird nicht gewürfelt.
- **Kein Altern:** Die Zeit zählt nicht fürs Alter. Der Engel braucht echte
  Laufzeit.
- **Keine Müdigkeit:** Die Fitness sinkt nicht. Sonst wollte das Tier nach
  dem Einschalten nur schlafen, und der Spieler könnte sich nicht um es
  kümmern.
- **Bedürfnisse wachsen:** Satt, Hygiene und Spaß sinken weiter. Das Tier
  kann beim Einschalten am Verhungern sein, ein Häufchen gemacht haben oder
  sich langweilen, und von da an kostet jeder Mangel wieder HP.
- **Nachts gebremst:** Fällt die Aus-Zeit in die Nacht (18 bis 7 Uhr), sinken
  diese Werte für die Nachtstunden nur so stark wie in der Schonzeit des
  Nachtschlafs, für die Tagstunden mit der Tagesrate. Ein über Nacht
  ausgeschaltetes Gerät bestraft also nicht ([[decisions]]).
- **Uhren des Tieres pausieren:** Die Brutzeit des Eis, der Heil-Buff, das
  Einschlafen und das Nickerchen laufen wie das Alter nur bei
  eingeschaltetem Gerät. Nach der echten Uhr gehen dagegen die Regeln für
  einen Kalendertag („einmal am Tag“) und das Ende der Betreuung nach
  8 Stunden: Wer länger ausschaltet, findet das Tier danach im Zimmer.

Davon zu unterscheiden ist das **dunkle Display**
([[konzept_spiel_bedienung#Display aus]]): Dann ist das Gerät an, und das
Tier lebt nach den normalen Regeln weiter.

## Offene Fragen

- Welche Aktionen gehen nachts, während das Tier schläft, und welche wecken
  es? Wacht es nachts auf, wenn es dringend etwas braucht?
