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
das Tier lange nicht ansieht, riskiert es, aber nicht sofort. Ist das Gerät
aus, stirbt und altert das Tier nicht.

## Tag und Nacht

| Zeit | Fenster | Licht |
|---|---|---|
| 7:00–17:59 | Sonne | ausschalten nicht möglich; ab spätestens 8:00 taghell |
| 18:00–6:59 | Mond | ausschalten möglich |

Das Spiel kennt die echte Uhrzeit; das Gerät behält sie auch im
ausgeschalteten Zustand ([[konzept_spiel#Rahmenbedingungen]]).

## Das Licht

Im Zimmer steht eine Lampe. **Ausschalten ist immer eine Handlung des
Spielers**, und zwar erst ab 18 Uhr. Einschalten kann er sie jederzeit.

Spätestens um 8 Uhr ist es taghell: Die Lampe wird nicht mehr gebraucht und
geht von selbst aus, und das Tageslicht zählt wie eingeschaltetes Licht.
Abends brennt sie wieder, bis der Spieler sie ausschaltet.

## Schlafen und Aufwachen

- **Einschlafen:** Ist das Licht aus und es ist Nacht, schläft das Tier nach
  etwa 3 bis 5 Minuten ein.
- **Kein Nachtschlaf bei Licht:** Bei eingeschaltetem Licht schläft das Tier
  nachts nicht ein, es bleibt wach.
- **Kurz nachschauen weckt nicht:** Schaltet der Spieler das Licht an, während
  das Tier schläft, wacht es nicht sofort auf. So kann man nachsehen, ob es
  noch schläft.
- **Aufwachen:** Das Tier wacht auf, wenn es fit ist (Fitness über 90) und das
  Licht länger als eine Minute an ist, ab 8 Uhr also auch durch das
  Tageslicht.

## Schonzeit

Der Nachtschlaf ist die Schonzeit, aber nur von 18 bis 7 Uhr:

- **Satt und Hygiene** sinken stark gebremst, die übrigen Werte ebenso.
- **HP** sinkt nie.
- **Fitness** steigt.

Ab 7 Uhr laufen die Werte normal, auch wenn das Tier noch schläft.
Ausschlafen hat also seinen Preis.

**[offen]** Wie stark gebremst die Werte sinken und wie schnell die Fitness
steigt.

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

- **Grenzen:** einmal am Tag, höchstens 8 Stunden; abgeben kann der Spieler
  es auch früh am Morgen vor 7 Uhr. Holt er es nicht ab, steht es nach den
  8 Stunden wieder im Zimmer, und die normalen Regeln gelten.
- **Versorgt:** Das Tier wird gefüttert, Satt fällt nicht unter 40. Häufchen
  werden weggeräumt, die Hygiene bleibt unverändert. HP sinkt nicht.
- **Müde, aber nicht erschöpft:** Die Fitness sinkt, aber nicht unter 40. So
  kann das Tier nach dem Abholen spielen.
- **Vermisst den Spieler:** Der Spaß sinkt, aber nur bis zu einer
  Untergrenze, die noch keine HP kostet. Das Tier kommt gelangweilt zurück
  und will spielen.
- **Altern:** Das Tier altert in der Betreuung normal weiter.

**[offen]** Die Untergrenze für Spaß (Vorschlag: 10).

## Allein gelassen

Hat der Spieler zwei Stunden lang nicht nach dem Tier gesehen (keine
Interaktion), gilt es als allein gelassen, z. B. an einem Schultag ohne
Betreuung. Das gilt nicht in der Betreuung, im Nachtschlaf und in der
unruhigen Nacht, dort greifen deren eigene Regeln.

- **Weniger HP-Verlust:** Mängel kosten nur 50 % der sonst fälligen HP.
- **HP-Boden:** HP fällt nicht unter 30; lag sie bei Beginn schon darunter,
  nicht unter den Stand bei Beginn.
- **Begrenzt:** höchstens 6 Stunden je Tag. Der Schutz endet mit der nächsten
  Interaktion; danach gelten wieder die vollen Strafen.

Das ist ein Risiko, kein Todesurteil: Ein normales Kind verliert das Tier
trotzdem manchmal, und danach ist viel Pflege nötig. Faule Pflege bleibt
tödlich, das ist gewollt ([[research_spiel_balancing#^9-34]], [[decisions]]).

Als Interaktion zählt jeder Tastendruck, auch ein Blick auf den Status und
das Aufwecken des dunklen Displays ([[konzept_spiel_bedienung#Display aus]]);
der Simulator zählt jeden Blick genauso.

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
  einen Kalendertag („einmal am Tag“, „höchstens 6 h je Tag“) und das Ende
  der Betreuung nach 8 Stunden: Wer länger ausschaltet, findet das Tier
  danach im Zimmer. Das Einschalten zählt als Interaktion.

Davon zu unterscheiden ist das **dunkle Display**
([[konzept_spiel_bedienung#Display aus]]): Dann ist das Gerät an, und das
Tier lebt nach den normalen Regeln weiter.

## Offene Fragen

- Welche Aktionen gehen nachts, während das Tier schläft, und welche wecken
  es? Wacht es nachts auf, wenn es dringend etwas braucht?
