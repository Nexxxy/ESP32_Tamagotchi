---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Lebenszyklus

Teil von [[konzept_spiel]]. Das Tier durchläuft feste Altersstufen, vom Ei bis
zu einem von zwei Enden: dem Engel (gutes Ende) oder dem Geist (schlechtes
Ende). Das Tier stirbt nicht: Auch das schlechte Ende ist ein Bild, kein Tod.
Jede Stufe verändert, wie hungrig, verspielt und anfällig das Tier ist; die
Werte selbst stehen in [[konzept_spiel_werte]]. Zahlen nennt das Konzept
nicht, sondern den Parameter-Pfad ([[konzept_spiel#Wo die Zahlen stehen]]).

## Zusammenfassung

Ein Leben dauert die Summe der Stufendauern (`alter.<stufe>.dauer`, dazu die
Zeit im Ei). Gezählt wird nur die Zeit, in der das Gerät an ist; bei ausgeschaltetem Gerät altert das Tier nicht
([[konzept_spiel_tag#Wenn das Gerät aus ist]]). Wer das Tier durch alle Stufen
bringt, erlebt am Ende, wie es als Engel in den Himmel fliegt. Sinkt HP vorher
auf 0, wird es zum Geist.

## Ei-Auswahl

Zur Wahl stehen drei Eier, die man an ihrem Muster erkennt: Pfoten und Streifen
für das Kätzchen, Knochen für den Hund, Federn für die Eule. Der Spieler sucht sich sein Tier also
bewusst aus. Den Schwierigkeitsgrad stellt nur ein verstecktes Menü am Eulen-Ei
ein ([[konzept_spiel_bedienung#Schwierigkeitsgrad]]).

## Stufen

`<stufe>` im Parameter-Pfad ist baby, kind, jugend, erwachsen oder alt. Die
Spalten der Tabelle nennen den Parameter `alter.<stufe>.<feld>`; die
qualitative Einordnung (erhöht, niedrig, hoch) legt das Konzept fest, die Zahl
steht im Parameter.

| Stufe | Dauer | Hunger | Spieltrieb | Krankheitsrate | Portion | Häufchen | Hygiene |
|---|---|---|---|---|---|---|---|
| Ei | zufällig zwischen `alter.ei_min` und `alter.ei_max` | — | — | — | — | — | — |
| Baby | `alter.baby.dauer` | erhöht, frisst viel (`alter.baby.hunger`) | niedrig (`alter.baby.spieltrieb`) | normal (`alter.baby.krankheit`) | klein (`alter.baby.portion`) | häufig (`alter.baby.haeufchen_alle`) | hoch (`alter.baby.hygiene`) |
| Kind | `alter.kind.dauer` | normal (`alter.kind.hunger`) | erhöht (`alter.kind.spieltrieb`) | normal (`alter.kind.krankheit`) | normal (`alter.kind.portion`) | `alter.kind.haeufchen_alle` | normal (`alter.kind.hygiene`) |
| Jugendlicher | `alter.jugend.dauer` | erhöht (`alter.jugend.hunger`) | erhöht (`alter.jugend.spieltrieb`) | hoch (`alter.jugend.krankheit`) | normal (`alter.jugend.portion`) | `alter.jugend.haeufchen_alle` | normal (`alter.jugend.hygiene`) |
| Erwachsen | `alter.erwachsen.dauer` | normal (`alter.erwachsen.hunger`) | normal (`alter.erwachsen.spieltrieb`) | normal (`alter.erwachsen.krankheit`) | normal (`alter.erwachsen.portion`) | `alter.erwachsen.haeufchen_alle` | normal (`alter.erwachsen.hygiene`) |
| Alt | `alter.alt.dauer` | niedrig (`alter.alt.hunger`) | niedrig (`alter.alt.spieltrieb`) | hoch (`alter.alt.krankheit`) | normal (`alter.alt.portion`) | `alter.alt.haeufchen_alle` | normal (`alter.alt.hygiene`) |
| Engel | endlos | — | — | — | — | — | — |

Die Häufchen-Abstände werden mit dem Alter länger: Das Baby macht am
häufigsten, das alte Tier am seltensten eins.

- **Ei:** Nach dem Start liegt das Ei eine zufällige Zeit zwischen
  `alter.ei_min` und `alter.ei_max` da, dann schlüpft das Tier. Den genauen
  Zeitpunkt würfelt das Spiel.
- **Baby:** frisst oft kleine Portionen, macht schnell ein Häufchen, wird
  schnell schmutzig und will dafür wenig spielen. Die forderndste Stufe: Ein
  aufmerksamer Spieler hat beim Baby oft etwas zu tun, damit er gleich nach dem
  Start etwas zu tun hat; sofort reagieren muss er nicht
  ([[konzept_spiel#Anspruch und Schwierigkeit]]). Wie viel Pflege ein
  Baby-Tag das aktive Kind in der Simulation kostet:
  [[research_spiel_balancing#^9-39]].
- **Kind:** normaler Hunger, will viel spielen.
- **Jugendlicher:** nach dem Baby die anstrengendste Stufe (in der Simulation
  ähnlich anstrengend): etwas mehr Hunger, viel Spieltrieb, wird oft krank.
  Der Hunger ist bewusst nicht höher, als `alter.jugend.hunger` ihn setzt:
  Sonst übersteht das Tier einen vergessenen Schultag nicht ([[decisions]]).
- **Erwachsen:** alles normal, die ruhige Phase.
- **Alt:** wenig Hunger, wenig Spieltrieb, wird oft krank.

So wirken die Stufen auf die Werte (jeweils als Faktor, „normal“ heißt Faktor
1):

- **Hunger** ist ein Faktor auf die Hungerrate (`abbau.satt`).
- **Spieltrieb** ist ein Faktor darauf, wie schnell der Spaß sinkt
  (`abbau.spass`).
- **Krankheitsrate** ist ein Faktor auf die Chance der Zufallskrankheit
  (`hp.krankheit_chance`, [[konzept_spiel_werte#Krankheit]]).
- **Portion** ist ein Faktor darauf, wie viel Satt eine Mahlzeit bringt
  (`aktionen.fisch_satt`); eine kleine Portion heißt, das Tier muss öfter
  fressen.
- **Häufchen** ist kein Faktor, sondern der Abstand zwischen zwei Häufchen in
  Minuten (`alter.<stufe>.haeufchen_alle`). Jeder Abstand wird zufällig
  verkürzt (`hygiene.haeufchen_streuung`); hat das Tier seit dem letzten
  Häufchen nichts Richtiges gefressen, kommt das Häufchen erst nach der
  nächsten Mahlzeit (`hygiene.haeufchen_nach_mahlzeit`,
  [[konzept_spiel_werte#Hygiene]]).
- **Hygiene** ist ein Faktor darauf, wie schnell die Hygiene sinkt
  (`abbau.hygiene`); beim Baby sinkt sie am schnellsten.

Portion und Hygiene sind außerhalb des Babys normal. Das Konzept legt nur die
Richtung fest (erhöht, hoch, niedrig); die Zahlen stehen in den Parametern.

## Enden

| Ende | Wann | Bild |
|---|---|---|
| **Engel** (gutes Ende) | Das Tier überlebt die Stufe „Alt“; endet die Lebenszeit in der Betreuung, erst nach der Rückkehr ins Zimmer ([[konzept_spiel_tag#Betreuung]]) | fliegt als Engel in den Himmel; der Engel bleibt endlos |
| **Geist** (schlechtes Ende) | HP fällt auf 0, in jeder Stufe; auf Leicht nur bei langer Vernachlässigung ([[konzept_spiel#Anspruch und Schwierigkeit]]) | das Tier als Geist (je Art, ohne Stufe) mit einem Symbol für die Ursache (Hunger, Schmutz, Langeweile, Krankheit) |

Nach beiden Enden geht es nur mit dem Reset weiter
([[konzept_spiel_bedienung#Reset]]). Er führt zur Ei-Auswahl. Von einem Leben
bleibt nichts gespeichert; nur der eingestellte Grad
([[konzept_spiel_bedienung#Schwierigkeitsgrad]]) und der Engel-Zähler
überleben den Reset:

- **Engel-Zähler:** Jeder Engel zählt einen Stern im Nachtfenster, der auch
  den Reset überlebt (wenige Bytes). Der sichtbare Erfolg über mehrere Leben
  motiviert. Er kommt zusammen mit der Grafik der Sterne; Engel aus der Zeit
  davor zählen nicht.
- **Entwicklung des Tiers:** Jeder Stufenwechsel zeigt eine kurze
  Verwandlungs-Animation, in der sich das Tier sichtbar in die neue Stufe
  entwickelt. Das Kind soll sie nicht verpassen: Sie bleibt vorgemerkt (auch im
  Spielstand, über Ausschalten und Neustart hinweg), bis das Kind das nächste
  Mal hinschaut, also das Display an ist und das Zimmer hell (Lampe an oder
  Tageslicht); erst dann läuft sie, genau einmal. Entwickelt sich das Tier in der
  Betreuung, läuft sie nach dem Abholen. Die Regeln warten nicht auf
  die Animation: Ab dem Stufenwechsel gelten die Werte der neuen Stufe, und
  alles zählt weiter, als wäre die Entwicklung schon abgeschlossen; bis dahin
  zeigt das Zimmer noch die alte Stufe. Für das Schlüpfen gilt dasselbe. Ein
  schlafendes Tier weckt die Animation nicht.
- **Ursachen-Symbol:** Das Geist-Bild zeigt, was schiefging.

## Offene Fragen

- Hängt die Dauer einer Stufe von der Pflege ab (z. B. kürzeres Leben bei
  schlechter Pflege), oder ist sie fest?
- Gibt es im Engel-Ende noch etwas zu tun, oder ist es ein Schlussbild?
