---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Lebenszyklus

Teil von [[konzept_spiel]]. Das Tier durchläuft feste Altersstufen, vom Ei bis
zu einem von zwei Enden: dem Engel (gutes Ende) oder dem Tod (schlechtes
Ende). Jede Stufe verändert, wie hungrig, verspielt und anfällig das Tier ist;
die Werte selbst stehen in [[konzept_spiel_werte]].

## Zusammenfassung

Ein Leben dauert etwa 17 Tage, also knapp zweieinhalb Wochen. Gezählt wird nur
die Zeit, in der das Gerät an ist; bei ausgeschaltetem Gerät altert das Tier
nicht ([[konzept_spiel_tag#Wenn das Gerät aus ist]]). Wer das Tier durch alle
Stufen bringt, erlebt am Ende, wie es als Engel in den Himmel fliegt. Sinkt
HP vorher auf 0, stirbt es.

## Ei-Auswahl

Zur Wahl stehen drei Eier, die man an ihrem Muster erkennt: Pfoten und Streifen
für das Kätzchen, Knochen für den Hund, Federn für die Eule. Der Spieler sucht sich sein Tier also
bewusst aus.

## Stufen

| Stufe | Dauer | Hunger | Spieltrieb | Krankheitsrate | Portion | Häufchen | Hygiene |
|---|---|---|---|---|---|---|---|
| Ei | 15–30 min, zufällig | — | — | — | — | — | — |
| Baby | 20–25 h | erhöht (180 %), frisst viel | niedrig (50 %) | normal | 50 % | 50 % | 200 % |
| Kind | ca. 3 Tage | normal | erhöht | normal | 100 % | 100 % | 100 % |
| Jugendlicher | ca. 3 Tage | erhöht (130 %) | erhöht (150 %) | hoch | 100 % | 100 % | 100 % |
| Erwachsen | ca. 5 Tage | normal | normal | normal | 100 % | 100 % | 100 % |
| Alt | ca. 5 Tage | niedrig | niedrig | hoch | 100 % | 100 % | 100 % |
| Engel | endlos | — | — | — | — | — | — |

- **Ei:** Nach dem Start liegt das Ei 15 bis 30 Minuten da, dann schlüpft
  das Tier. Den genauen Zeitpunkt würfelt das Spiel.
- **Baby:** frisst oft kleine Portionen, macht schnell ein Häufchen, wird
  schnell schmutzig und will dafür wenig spielen. Die forderndste Stufe: Ein
  aufmerksamer Spieler muss beim Baby etwa alle halbe Stunde etwas tun, damit er
  gleich nach dem Start etwas zu tun hat; sofort reagieren muss er nicht
  ([[konzept_spiel#Anspruch und Schwierigkeit]]). Ein Baby-Tag kostet das
  aktive Kind in der Simulation etwa 70 Minuten Pflege
  ([[research_spiel_balancing#^9-39]]).
- **Kind:** normaler Hunger, will viel spielen.
- **Jugendlicher:** nach dem Baby die anstrengendste Stufe (in der Simulation
  ähnlich anstrengend): etwas mehr Hunger (130 %), viel Spieltrieb (150 %),
  wird oft krank. Der Hunger ist bewusst nicht höher: Sonst übersteht das Tier
  einen vergessenen Schultag nicht ([[decisions]]).
- **Erwachsen:** alles normal, die ruhige Phase.
- **Alt:** wenig Hunger, wenig Spieltrieb, wird oft krank.

So wirken die Stufen auf die Werte:

- **Hunger** ist ein Faktor auf die Hungerrate.
- **Spieltrieb** ist ein Faktor darauf, wie schnell der Spaß sinkt.
- **Krankheitsrate** ist ein Faktor auf die Chance der Zufallskrankheit
  ([[konzept_spiel_werte#Krankheit]]).
- **Portion** ist ein Faktor darauf, wie viel Satt eine Mahlzeit bringt
  (50 % heißt halbe Portion, das Tier muss öfter fressen).
- **Häufchen** ist ein Faktor auf die Zeit von der Mahlzeit bis zum Häufchen
  (50 % heißt: nach halb so langer Zeit, beim Baby etwa 30 Minuten nach dem
  Essen).
- **Hygiene** ist ein Faktor darauf, wie schnell die Hygiene sinkt (200 %
  heißt doppelt so schnell).

Portion, Häufchen und Hygiene sind außerhalb des Babys 100 %.

**[offen]** Die übrigen Faktoren (Vorschlag: erhöht ×1,5, hoch ×2, niedrig
×0,5); beim Baby stehen Hunger 180 % und Spieltrieb 50 % fest, bei der Jugend
Hunger 130 % und Spieltrieb 150 %.

## Enden

| Ende | Wann | Bild |
|---|---|---|
| **Engel** (gutes Ende) | Das Tier überlebt die Stufe „Alt“ | fliegt als Engel in den Himmel; der Engel bleibt endlos |
| **Tot** (schlechtes Ende) | HP fällt auf 0, in jeder Stufe | das Tier mit Kreuzchen-Augen und einem Symbol für die Ursache (Hunger, Schmutz, Langeweile, Krankheit) |

Nach beiden Enden geht es nur mit dem Reset weiter
([[konzept_spiel_bedienung#Reset]]). Er führt zu „Neu“ und damit zur
Ei-Auswahl. Von einem Leben bleibt nichts gespeichert, bis auf eine Ausnahme:

- **Engel-Zähler:** Jeder Engel zählt einen Stern im Nachtfenster, der auch
  den Reset überlebt (wenige Bytes). Der sichtbare Erfolg über mehrere Leben
  motiviert; es ist die einzige Ausnahme von „jedes Leben steht für sich“.
- **Geburtstag:** Jeder Stufenwechsel ist ein kleiner Geburtstag.
- **Ursachen-Symbol:** Das Tot-Bild zeigt, was schiefging.

## Offene Fragen

- Hängt die Dauer einer Stufe von der Pflege ab (z. B. kürzeres Leben bei
  schlechter Pflege), oder ist sie fest?
- Wie sieht der Geburtstag aus (Animation, Ton)?
- Gibt es im Engel-Ende noch etwas zu tun, oder ist es ein Schlussbild?
