---
type: research
topic: spiel
status: aktuell
---

# Research: Pflege-Simulation des Spielkonzepts

Befunde aus dem Pflege-Simulator [`pflege_sim.html`](../../tools/html-helper/pflege_sim.html)
(Bedienung: [[howto_pflege_sim]], Konfigurationsformat: [[spec_pflege_sim]]).
Er rechnet das Spielkonzept ([[konzept_spiel]]) im Minutentakt durch und
fragt: Wie oft und wann muss sich ein Kind um das Tier kümmern, wie oft stirbt
es, wie viel Zeit kostet es? Vergangenheit, mit Datum.

**Alle Zahlen gelten für die Standardwerte** der Datei
[`sim-config.yml`](../../tools/html-helper/sim-config.yml), 100 Läufe je
Profil, Start Montag 15:00, Schwierigkeitsstufe Normal (Faktoren 100 / 100 /
100 %), sofern ein Befund nichts anderes sagt. Gesetzt sind die vom Nutzer
beschlossenen Werte ([[decisions]]): unruhige Nacht, Allein gelassen,
Baby-Faktoren, HP-Verluste 7/4 und die Schwierigkeitsstufen. Die Standardwerte
für alles, was im Konzept noch **[offen]** ist (übrige Abbauraten und
Stufen-Faktoren, Kuchen, Nickerchen u. a.), sind **Annahmen**: Im Simulator
tragen sie den Zusatz „Vorschlag, im Konzept offen“. Ebenso sind die drei
Kinder-Profile Annahmen über Verhalten, keine Messung an echten Kindern. Die
Befunde zeigen, was diese Annahmen im Konzept bewirken, nicht, wie das fertige
Spiel läuft.

**Drei Messreihen, nach Teil-Notes getrennt:** Die Befunde 9.27 bis 9.31
([[research_spiel_erstwerte]]) stammen von der ersten Fassung der
Standardwerte (Seed 1). Die Konzept-Entscheidungen vom 2026-12-06
([[decisions]]: unruhige Nacht, Allein gelassen, Baby-Takt, HP-Verluste) haben
die Standardwerte geändert; die Befunde ab 9.32 ([[research_spiel_balancing]])
gelten für die neuen Standardwerte und wurden mit den Seeds 1 bis 3 gemessen
(je 100 Läufe je Profil). Die Schwierigkeitsstufen (Entscheidung vom
2026-12-07) und die Kennzahlen der aktuellen Standardwerte stehen in 9.37 und
9.38. Befunde, die durch die Entscheidungen überholt sind, tragen einen
Hinweis „Überholt“ und verweisen auf den Nachfolger.

## Simulationsmodell

Das Gerät läuft immer; jede simulierte Minute durchläuft acht Schritte in
fester Reihenfolge:

1. Kontext: Uhrzeit, Wochentag, Tagesabschnitt, Zustand des Tieres (Ei, wach,
   Nachtschlaf, Nickerchen, Betreuung).
2. Abbau von Satt, Fitness, Spaß und Hygiene (Rate mal Stufen-Faktor mal
   Abbau-Faktor der Schwierigkeitsstufe; in Schonzeit, unruhiger Nacht,
   Nickerchen und Betreuung wie im Konzept).
3. Häufchen nach einer Mahlzeit (Abstand mal Stufen-Faktor).
4. Mängel kosten HP (mal HP-Verlust-Faktor der Schwierigkeitsstufe; in der
   unruhigen Nacht und beim Allein-Schutz gedämpft, mit HP-Boden), ohne Mangel
   erholt sich HP; Heil-Buff; Tod bei HP 0.
5. Zufallskrankheit (Chance mal Krankheits-Faktor der Schwierigkeitsstufe).
6. Schlafübergänge (Licht aus, Einschlafen, Aufwachen, Nickerchen).
7. Bedarfs-Ereignisse für die Auswertung, unabhängig vom Kind: Hunger,
   Langeweile, Hygiene, Häufchen, Krank.
8. Das Kind: feste Routinen (Betreuung bei Schulbeginn, Licht aus zur
   Schlafenszeit) und Blicke.

Die Blicke kommen zufällig (Poisson-Prozess, mittlerer Abstand je
Tagesabschnitt und Profil). Bei einem Blick handelt das Kind in der Rangfolge
Medizin, Häufchen wegmachen, Baden, Füttern, Spielen (Kuchen, wenn Spielen
nicht geht); die Schwellen, die Zahl der Spielrunden, das Geschick und die
Wahrscheinlichkeiten für Vergessen, Betreuung, Kuchen und Nickerchen
respektieren hängen vom Profil ab. Jede Aktion kostet Zeit, in der das Kind
keinen neuen Blick wirft. Der Zeitaufwand je Tag zählt nur diese Aktions- und
Blickzeiten.

Die drei Profile:

| Profil | Verhalten |
|---|---|
| Aktiv | hat immer Zeit, sogar nachts; handelt früh und gründlich, vergisst nichts, nutzt die Betreuung nicht |
| Normal | tagsüber Zeit, außer in der Schule; 14 bis 16 Uhr sporadischer; vergisst etwa jede zehnte Handlung |
| Faul | schaut selten (vormittags am Wochenende, mittags, nachmittags, abends), handelt erst spät, vergisst oft |

### Vereinfachungen

- **Gerät aus ist nicht simuliert.** Das Gerät läuft das ganze Leben; die
  Schutzregeln des Konzepts für ein ausgeschaltetes Gerät
  ([[konzept_spiel_tag#Wenn das Gerät aus ist]]) kommen nicht vor.
- **Aktionen wirken sofort.** Es gibt keine Minispiel-Dauer außer dem
  pauschalen Zeitaufwand je Aktion.
- **Nachts weckt das Tier nicht wegen eines Bedürfnisses.** Im Nachtschlaf
  gibt es keine Weck-Ereignisse; nur ein Blick des Kindes ändert etwas.
- **Die Zufallskrankheit ist in der Schonzeit ausgesetzt**, ebenso in der
  Betreuung.
- Das Tier ist immer dasselbe Modell; Kätzchen und Hund unterscheiden sich
  nicht.

## Teil-Notes

- [[research_spiel_erstwerte]] — Befunde 9.27 bis 9.31: erste Fassung der Standardwerte (Seed 1)
- [[research_spiel_balancing]] — Befunde 9.32 bis 9.38: neue Standardwerte, Schwierigkeitsstufen (Seeds 1 bis 3)
