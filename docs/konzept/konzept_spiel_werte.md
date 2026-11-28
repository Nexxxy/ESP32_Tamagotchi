---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Werte des Tieres

Teil von [[konzept_spiel]]. Die Werte bestimmen, wie es dem Tier geht, wie es
sich verhält und was der Spieler tun kann. Für Kätzchen und Hund gelten
dieselben Werte und Regeln.

## Überblick

| Wert | 100 heißt | 0 heißt | ohne Pflege |
|---|---|---|---|
| [[#HP]] | gesund | tot | sinkt beim Verhungern, sonst **[offen]** |
| [[#Satt]] | satt | am Verhungern | −1 je 5 min |
| [[#Fitness]] | ausgeruht | erschöpft | −1 je 5 min |
| [[#Langeweile]] | nicht gelangweilt | sehr gelangweilt | **[offen]** |
| [[#Hygiene]] | **[offen]** | **[offen]** | **[offen]** |
| [[#Krankheit]] | **[offen]** | **[offen]** | Wurf alle 15 min |

Alle Werte sind ganze Zahlen von 0 bis 100 und bleiben in diesem Bereich.

**Stufengrenzen:** Ein Grenzwert gehört zur besseren Stufe, z. B. zählt
HP 80 noch als „alles okay“, HP 79 als „noch okay“. **[offen]** Vorschlag,
bitte bestätigen; alle Tabellen hier sind danach aufgeteilt.

## HP

Die Lebenspunkte. Bei 0 stirbt das Tier.

| HP | Zustand | Verhalten | Was hilft |
|---|---|---|---|
| 100–80 | alles okay | dem Tier geht es gut | — |
| 79–50 | noch okay | mag nicht spielen | — |
| 49–20 | schwach | liegt nur herum, bewegt sich kaum, mag nicht spielen; schläft ein, wenn man es in Ruhe lässt; Fitness sinkt schneller | Medizin, Schlaf |
| 19–1 | im Sterben | wie „schwach“, Fitness sinkt noch schneller | Medizin und Schlaf |
| 0 | tot | — | nichts mehr, nur Reset ([[konzept_spiel#Lebenszyklus]]) |

**[offen]**

- Wodurch sinkt HP außer durch Verhungern? Kandidaten: Krankheit, schlechte
  Hygiene, Erschöpfung, Langeweile.
- Wie steigt HP wieder, und wie schnell? Erholt sich das Tier oberhalb von 50
  von allein?
- „Medizin und Schlaf“ bei 19–1: Braucht es beides, oder hilft jedes allein
  nur langsamer?
- Um wie viel schneller sinkt die Fitness bei „schwach“ und bei „im Sterben“?

## Satt

Wie satt das Tier ist. Der Wert sinkt mit einer festen Hungerrate
([[#Balancing-Werte]]).

| Satt | Zustand | Verhalten |
|---|---|---|
| 100–80 | satt | frisst nichts |
| 79–50 | leichter Hunger | bester Zeitpunkt zum Füttern |
| 49–30 | guter Hunger | alles noch okay |
| 29–10 | starker Hunger | — |
| 9–0 | am Verhungern | verliert HP |

**[offen]**

- Die Ausgangsangabe überlappt (80–50 / 60–10 / 30–10). Die Tabelle liest
  „guter Hunger“ als 50–30. Stimmt das?
- Wie viel Satt bringt eine Fütterung? Gibt es verschiedene Futtersorten?
- Wie schnell verliert das Tier beim Verhungern HP?
- Hat starker Hunger schon Folgen fürs Verhalten (Laune, Spielen)?

## Fitness

Wie ausgeruht das Tier ist; niedrige Fitness heißt müde. „Müdigkeit steigt“
bedeutet: Fitness sinkt.

| Fitness | Zustand | Verhalten |
|---|---|---|
| 100–70 | nicht müde | — |
| 69–40 | leicht müde | — |
| 39–0 | müde | will schlafen, will nicht spielen |

Einmal spielen kostet 20 Fitness.

**[offen]**

- Fitness kommt durch Schlaf zurück: Wie schnell? Wann das Tier einschläft
  und aufwacht (Licht aus, Aufwachen erst über Fitness 90), steht in
  [[konzept_spiel_tag#Schlafen und Aufwachen]].
- Tagsüber macht das Tier Nickerchen, Wecken kostet Fitness
  ([[konzept_spiel_tag#Nickerchen am Tag]]). Löst „müde“ (unter 40) das
  Nickerchen aus?
- Hat „leicht müde“ eine sichtbare Wirkung?
- Was passiert bei Fitness 0 (HP-Verlust, Krankheit)?

## Langeweile

Wie gut unterhalten das Tier ist. Achtung: Die Skala läuft gegen den Namen,
**100 heißt nicht gelangweilt**.

| Langeweile | Zustand | Verhalten |
|---|---|---|
| 100–60 | nicht gelangweilt | — |
| 59–10 | gelangweilt | kein Problem |
| 9–0 | sehr gelangweilt | **[offen]** |

Einmal spielen bringt +50.

**[offen]**

- Umbenennen, damit 100 „gut“ heißt (z. B. „Laune“ oder „Unterhaltung“),
  oder die Skala umdrehen?
- Wie schnell sinkt der Wert?
- Was passiert bei „sehr gelangweilt“?

## Hygiene

Das Tier macht Häufchen, die der Spieler wegmachen muss (Aktion Säubern,
[[konzept_spiel#Aktionen]]).

**[offen]** Noch nicht ausgearbeitet: Skala, wann ein Häufchen kommt (mit der
Zeit, nach dem Fressen?), wie es auf Hygiene wirkt, Folgen (Krankheit?).

## Krankheit

Alle 15 Minuten würfelt das Spiel, ob das Tier krank wird. Wie hoch die
Chance ist, hängt von der Altersstufe ab: Jugendliche und alte Tiere werden
öfter krank ([[konzept_spiel_leben#Stufen]]).

**[offen]** Noch nicht ausgearbeitet: ein Wert von 0 bis 100 oder ein Zustand
krank/gesund? Was erhöht die Chance außer dem Alter (schlechte Hygiene,
Verhungern, Erschöpfung?), Wirkung (HP-Verlust?), Heilung durch Medizin.

## Balancing-Werte

Alle Raten und Beträge sind einstellbar, damit sich das Spiel ohne neue Regeln
nachjustieren lässt.

| Größe | Startwert |
|---|---|
| Hungerrate | −1 Satt je 5 min |
| Fitness-Abbau | −1 Fitness je 5 min |
| Spielen: Fitness | −20 |
| Spielen: Langeweile | +50 |
| Krankheitswurf | alle 15 min, Chance je Altersstufe **[offen]** |
| Schwierigkeits-Multiplikator auf Strafen | Normal ×1,00 (Standard), Schwer ×1,10, Ultra ×1,25; s. [[konzept_spiel#Anspruch und Schwierigkeit]] |
| Stufen-Faktoren (Hunger, Spieltrieb, Krankheit) | **[offen]**, s. [[konzept_spiel_leben#Stufen]] |
| Ei bis zum Schlüpfen | 15–30 min, zufällig |
| Dauer der Altersstufen | s. [[konzept_spiel_leben#Stufen]] |
| Minispiel: Höchstdauer | 40 s |
| Tag (Sonne) / Nacht (Mond) | 7:00–17:59 / 18:00–6:59 |
| Licht ausschalten möglich | ab 18:00 |
| Einschlafen nach Licht aus | 3–5 min |
| Aufwachen | Fitness über 90 und Licht länger als 1 min an |
| Reset-Kombination | Taste 1 + Taste 3, 10 s halten |
