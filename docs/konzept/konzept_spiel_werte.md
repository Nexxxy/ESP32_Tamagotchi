---
type: konzept
topic: spiel
status: aktiv
---

# Spielkonzept: Werte des Tieres

Teil von [[konzept_spiel]]. Die Werte bestimmen, wie es dem Tier geht, wie es
sich verhält und was der Spieler tun kann. Für Kätzchen, Hund und Eule
gelten dieselben Werte und Regeln.

Zahlen stehen hier nicht: Wo ein Wert ein Parameter ist, nennt der Text den
Pfad aus `tools/sim/schema/params.json` ([[konzept_spiel#Wo die Zahlen stehen]]).

## Überblick

| Wert | 100 heißt | 0 heißt | ohne Pflege |
|---|---|---|---|
| [[#HP]] | gesund | tot | sinkt bei jedem Mangel ([[#Was HP kostet]]) |
| [[#Satt]] | satt | am Verhungern | Grundrate `abbau.satt` |
| [[#Fitness]] | ausgeruht | erschöpft | Grundrate `abbau.fitness` |
| [[#Spaß]] | ausgelastet | sterbenslangweilig | Grundrate `abbau.spass` |
| [[#Hygiene]] | sauber | schmutzig | sinkt durch Häufchen (`hygiene.haeufchen_abbau`) und ohne Baden (`abbau.hygiene`) |

Alle Werte sind ganze Zahlen von 0 bis 100 und bleiben in diesem Bereich.
Dazu kommt ein Zustand, der sich aus HP ergibt: [[#Krankheit]]. Die
Grundraten gelten ohne Faktoren; der Abbau-Faktor der Schwierigkeitsstufe
(`schwierigkeit.<grad>.abbau`, [[konzept_spiel#Anspruch und Schwierigkeit]])
und die Faktoren der Altersstufe skalieren sie.

**Stufengrenzen:** Ein Grenzwert gehört zur besseren Stufe, z. B. zählt
HP 80 noch als „alles okay“, HP 79 als „noch okay“. Alle Tabellen hier sind
danach aufgeteilt. Grenzen, die ein Parameter festlegt, stehen als Pfad in
der Tabelle; reine Anzeige-Stufen ohne Parameter (HP 80, Fitness 70, Spaß 60)
sind Sache der Darstellung.

Im Nachtschlaf, in der unruhigen Nacht, in der Betreuung, wenn das Tier allein
gelassen ist, und bei ausgeschaltetem Gerät gelten Schutzregeln für die Werte
([[konzept_spiel_tag]]).

## HP

Die Lebenspunkte. Bei 0 endet das Leben als Geist ([[konzept_spiel_leben#Enden]]).

| HP | Zustand | Verhalten | Was hilft |
|---|---|---|---|
| 100–80 | alles okay | dem Tier geht es gut | — |
| 79 bis `hp.krank_unter` | noch okay | spielt wie gewohnt (volles Spiel geht ab `aktionen.spielen_ab_hp`) | Zeit ohne Mangel: HP erholt sich langsam |
| unter `hp.krank_unter` bis `hp.sterben_unter` | krank, schwach | liegt nur herum, bewegt sich kaum, mag nicht richtig spielen (nur ein ruhiges Spiel, [[#Spaß]]); Fitness sinkt schneller (`hp.fitness_schwach`); ist es müde, macht es ein Nickerchen ([[konzept_spiel_tag#Nickerchen am Tag]]) | Medizin, Schlaf |
| unter `hp.sterben_unter` bis 1 | krank, im Sterben | wie „schwach“, Fitness sinkt noch schneller (`hp.fitness_sterben`) | Medizin und Schlaf |
| 0 | tot | — | nichts mehr, nur Reset ([[konzept_spiel#Lebenszyklus]]) |

### Was HP kostet

HP sinkt, solange ein Mangel anhält:

- **Hunger:** zu wenig gegessen (Satt unter `hp.mittel_unter`), am stärksten
  beim Verhungern (Satt unter `hp.verhungern_unter`).
- **Müdigkeit:** Fitness unter `hp.muede_unter`.
- **Langeweile:** zu wenig Spaß (unter `hp.mittel_unter`), am stärksten bei
  sterbenslangweilig (Spaß unter `hp.langeweile_unter`). Ist das Tier müde
  (Fitness unter `schlaf.nickerchen_unter`) oder macht es ein Nickerchen, ruht
  dieser Mangel (`hp.langeweile_muede_pause`, s. u.).
- **Hygiene:** ein Häufchen bleibt zu lange liegen
  (`hygiene.haeufchen_toleranz`), oder das Tier ist zu schmutzig (Hygiene
  unter `hp.mittel_unter`, am stärksten unter `hygiene.dreckig_unter`).
- **Kuchen:** Jede Leckerei hat ihren Preis ([[#Futter]]).

**Abgestufte Strafe:** Satt, Spaß und Hygiene kosten HP in zwei Zonen:

| Wert | Zone | HP-Verlust |
|---|---|---|
| unter der Schwelle der starken Zone (Satt `hp.verhungern_unter`, Spaß `hp.langeweile_unter`, Hygiene `hygiene.dreckig_unter`) | stark | der volle Verlust |
| darüber bis `hp.mittel_unter` | mittel | der Anteil `hp.mittel_faktor` davon |
| ab `hp.mittel_unter` | — | nichts |

So bleibt dem Kind Zeit zum Reagieren, aber ein leerer Wert ist schlimmer, als
Medizin heilen kann. Müdigkeit und liegende Häufchen haben keine Zonen.

Die vollen Verluste je Stunde: Verhungern `hp.verlust_hunger`, Müdigkeit
`hp.verlust_muede`, Langeweile `hp.verlust_langeweile`, ein zu lange liegendes
Häufchen `hp.verlust_haeufchen` und Schmutz `hp.verlust_dreckig`. Der
HP-Verlust-Faktor der Schwierigkeitsstufe wirkt darauf
(`schwierigkeit.<grad>.hp_verlust`); dazu kommt der Abbau-Faktor der Stufe
(`schwierigkeit.<grad>.abbau`, [[konzept_spiel#Anspruch und Schwierigkeit]]).

**Langeweile bei Müdigkeit:** Solange das Tier müde ist (Fitness unter
`schlaf.nickerchen_unter`) oder ein Nickerchen macht, kostet Langeweile keine
HP, in keiner Zone. Sie sperrt dann auch die Erholung nicht und zählt weder für
die Medizin noch für die Ursache des Geist-Endes; der Balken zeigt sie weiter an. So gibt es
keine Sackgasse aus krank, müde und gelangweilt: Das Kind lässt das Tier
schlafen, danach kann es wieder spielen. Hunger, Schmutz, Müdigkeit und
Häufchen kosten weiter HP.

Eine Schutzregel dämpft die Verluste: In der unruhigen Nacht kosten Mängel nur
den Anteil `schlaf.unruhig.hp_verlust`, und HP fällt nicht unter
`schlaf.unruhig.hp_boden`, auch im Nickerchen
([[konzept_spiel_tag#Unruhige Nacht]]). Wer das Tier lange nicht ansieht,
bekommt keinen Schutz: Nicht-Hinschauen darf nie helfen.

Dazu kommt selten ein Zufall: Das Tier wird krank, obwohl es gut gepflegt ist
([[#Krankheit]]).

### Wie HP zurückkommt

- **Von selbst:** Besteht kein Mangel, erholt sich HP langsam
  (`hp.erholung`), in jedem Bereich. Ein Mangel nur der mittleren Zone (Satt,
  Spaß oder Hygiene zwischen der Schwelle der starken Zone und
  `hp.mittel_unter`) sperrt die Erholung nicht (`hp.mittel_erholung`); sie
  läuft weiter, abzüglich des Verlusts dieser Zone.
- **Medizin:** Ist das Tier krank, gibt Medizin einen **Heil-Buff**:
  `hp.medizin_dauer` Minuten lang regeneriert das Tier zusätzlich
  (`hp.medizin_hp`) deutlich schneller HP. Der Heil-Buff ist nicht stapelbar.
  Medizin ersetzt die Pflege aber nicht, solange ein Mangel besteht
  (`hp.medizin_ablehnen`, `hp.medizin_modus`):
  - Bei starkem Mangel (Satt, Spaß oder Hygiene unter der Schwelle der starken
    Zone) **lehnt das Tier die Pille ab** und zeigt, was ihm fehlt: Hunger,
    Langeweile oder Schmutz. Die Pille wird nicht verbraucht; erst die Pflege,
    dann Medizin. Ruhende Langeweile (müdes Tier) zählt nicht. Entsteht der
    starke Mangel erst während eines laufenden Heil-Buffs, gleicht der nichts
    aus; HP sinkt weiter.
  - Müdigkeit und liegende Häufchen gleicht der Heil-Buff höchstens bis zum
    Stillstand aus: HP steigt nicht, solange sie bestehen.
  - Ein Mangel nur der mittleren Zone sperrt den Heil-Buff nicht: Er wirkt
    voll, die kleinen Verluste dieser Zone gehen normal ab.
  - Ohne Mangel wirkt der Heil-Buff voll.

  Medizin allein rettet das Tier also nicht. Erst Füttern, Baden, Spielen und
  Sauber machen, dann hilft Medizin.

**[offen]** „Medizin und Schlaf“ bei HP unter `hp.sterben_unter`: Braucht es
beides, oder hilft jedes allein nur langsamer?

## Satt

Wie satt das Tier ist. Der Wert sinkt mit einer festen Hungerrate
(`abbau.satt`, mal Hunger-Faktor der Altersstufe `alter.<stufe>.hunger`;
[[#Balancing-Werte]]).

| Satt | Zustand | Verhalten |
|---|---|---|
| ab `aktionen.fuettern_unter` | satt | frisst nichts |
| darunter bis `hp.mittel_unter` | leichter Hunger | bester Zeitpunkt zum Füttern |
| darunter bis `aktionen.spielen_ab_satt` | guter Hunger | kostet wenig HP (mittlere Zone) |
| darunter bis `hp.verhungern_unter` | starker Hunger | will nicht spielen (Essen vor Spielen); kostet wenig HP |
| unter `hp.verhungern_unter` | am Verhungern | verliert viel HP (starke Zone, [[#Was HP kostet]]) |

Wie viel Satt die Futtersorten bringen, steht unter [[#Futter]].

### Futter

Gefüttert wird über ein Futter-Menü ([[konzept_spiel_bedienung#Futter-Menü]]);
das gewählte Futter wird dem Tier angeboten. Ein sattes Tier (Satt ab
`aktionen.fuettern_unter`) lehnt jedes Futter ab.

| Futter | Wirkung |
|---|---|
| Fisch (Kätzchen und Eule, die Eule mit eigenem Bild), Knochen (Hund) | die richtige Mahlzeit: viel Satt (`aktionen.fisch_satt`, mal Portions-Faktor der Altersstufe `alter.<stufe>.portion`), sonst nichts |
| Kuchen | Leckerei: wenig Satt (`aktionen.kuchen_satt`), dafür schnell Spaß (`aktionen.kuchen_spass`); kostet HP (`aktionen.kuchen_hp`) |

Kuchen ist eine taktische Wahl, z. B. für ein gelangweiltes Tier, aber nie
umsonst: „gesund oder lecker“. Unter der HP-Grenze `aktionen.kuchen_ab_hp`
nimmt das Tier keinen Kuchen an; so kann Kuchen es weder krank machen noch
töten.

## Fitness

Wie ausgeruht das Tier ist; niedrige Fitness heißt müde. „Müdigkeit steigt“
bedeutet: Fitness sinkt.

| Fitness | Zustand | Verhalten |
|---|---|---|
| 100–70 | nicht müde | — |
| 69 bis `schlaf.nickerchen_unter` | leicht müde | — |
| unter `schlaf.nickerchen_unter` | müde | will schlafen, will nicht spielen (`aktionen.spielen_ab_fitness`); macht tagsüber ein Nickerchen, wenn man es lässt |

Einmal spielen kostet Fitness (`aktionen.spielen_fitness`). Zurück kommt
Fitness im Nachtschlaf (`schlaf.fitness_nacht`) und im Nickerchen
(`schlaf.fitness_nickerchen`; [[konzept_spiel_tag#Schlafen und Aufwachen]],
[[konzept_spiel_tag#Nickerchen am Tag]]).

**[offen]** Hat „leicht müde“ eine sichtbare Wirkung?

## Spaß

Wie gut unterhalten das Tier ist: 100 heißt, es hatte viel Spaß und ist
ausgelastet, 0 heißt, es ist sterbenslangweilig.

| Spaß | Zustand | Verhalten |
|---|---|---|
| 100–60 | ausgelastet | — |
| 59 bis `hp.mittel_unter` | gelangweilt | will spielen |
| darunter bis `hp.langeweile_unter` | sehr gelangweilt | will spielen; kostet wenig HP (mittlere Zone) |
| unter `hp.langeweile_unter` | sterbenslangweilig | verliert viel HP (starke Zone, [[#Was HP kostet]]) |

Der Wert sinkt am Tag mit `abbau.spass`, mal Spieltrieb-Faktor der Altersstufe
(`alter.<stufe>.spieltrieb`). Einmal spielen (ein Minispiel) bringt einen
Grundwert (`aktionen.spielen_spass`), dazu einen Bonus bis
`aktionen.spielen_bonus` je nach Ergebnis
([[konzept_spiel_minispiele#Regeln für alle Minispiele]]). Kuchen bringt
schnell etwas Spaß ([[#Futter]]).

**Ruhiges Spiel:** Unter HP `aktionen.spielen_ab_hp` (krank) ist das Tier zum
Spielen zu schwach, darf aber ein ruhiges Spiel machen, solange Fitness und
Satt reichen: Das Minispiel ist dasselbe, die Runde bringt aber nur einen Teil des Spaßes
(`aktionen.spielen_krank_spass`) und kostet nur einen Teil der Fitness
(`aktionen.spielen_krank_fitness`). So kommt Spaß auch bei niedriger HP wieder
hoch, und die Langeweile wird keine Falle (Hintergrund:
[[research_spiel_erstwerte#^9-31]]).

Im Nachtschlaf sinkt Spaß langsamer als am Tag, sodass das Tier am Morgen
gelangweilt ist (`schlaf.schonzeit_spass_modus`, `schlaf.schonzeit_spass`;
[[konzept_spiel_tag#Schonzeit]]).

## Hygiene

Wie sauber das Tier und sein Zimmer sind. Zwei Dinge drücken die Hygiene: Das
Tier macht Häufchen, die der Spieler wegmachen muss (Aktion Sauber machen),
und es muss ab und zu gebadet werden (Aktion Baden, [[konzept_spiel#Aktionen]]).
Bleibt ein Häufchen zu lange liegen oder wird das Tier zu lange nicht gebadet,
kostet das HP ([[#Was HP kostet]]). Die Hygiene sinkt am Tag von selbst
(`abbau.hygiene`, mal Hygiene-Faktor der Altersstufe
`alter.<stufe>.hygiene`); unter `hp.mittel_unter` ist das ein leichter, unter
`hygiene.dreckig_unter` ein starker Mangel („dreckig“).

**Häufchen:** Das Tier macht in festen Abständen je Altersstufe ein Häufchen
(`alter.<stufe>.haeufchen_alle`), gerechnet ab dem Schlüpfen bzw. dem letzten
Häufchen; das Baby macht schnell, ältere Tiere seltener eins
([[konzept_spiel_leben#Stufen]]). Jeder Abstand wird zufällig verkürzt
(`hygiene.haeufchen_streuung`), damit sich das Kind keinen Wecker stellen
kann. Ein Häufchen setzt eine richtige Mahlzeit voraus (Fisch oder Knochen,
Kuchen zählt nicht): Hat das Tier seit dem letzten Häufchen nichts Richtiges
gefressen, wartet es bis nach der nächsten Mahlzeit
(`hygiene.haeufchen_nach_mahlzeit`); weitere Mahlzeiten in der Wartezeit
ändern daran nichts. In der Betreuung entsteht keins: Ein dort fälliges
Häufchen verfällt.

Höchstens `hygiene.haeufchen_max` Häufchen liegen gleichzeitig; ist ein
weiteres fällig, erscheint es nicht, die Uhr startet aber neu. Jedes liegende
Häufchen senkt die Hygiene laufend (`hygiene.haeufchen_abbau`), es kostet beim
Erscheinen nichts. Sauber machen beendet nur diesen Abfluss und gibt keine
Hygiene zurück (`hygiene.sauber`); sauber wird das Tier durch Baden
(`hygiene.baden`), und ein sauberes Tier lässt sich nicht baden (nur unter
`hygiene.baden_unter`). Das Display macht das Liegenlassen sichtbar: Wenn das
Häufchen zu schaden beginnt (`hygiene.haeufchen_toleranz`), zeigt es
Gestank-Wölkchen und Fliegen, die beim Wegmachen verschwinden. Nachts ruhen
Schmutz und Liegezeit der Häufchen, und nur wenige entstehen in der Nacht
(`schlaf.schonzeit_haeufchen`, `schlaf.haeufchen_nacht_max`;
[[konzept_spiel_tag#Schonzeit]]).

## Krankheit

Krankheit ist kein eigener Wert, sondern ein Zustand, der sich aus HP ergibt:
**Unter HP `hp.krank_unter` ist das Tier krank.** Krank wird es also vor allem
durch schlechte Pflege ([[#Was HP kostet]]).

**Zufallskrankheit:** Sehr selten wird das Tier auch krank, obwohl es gut
gepflegt ist. Dann verliert es auf einen Schlag einen Teil seiner aktuellen HP
(`hp.krankheit_verlust`). So ist es danach immer krank, aber der Zufall
führt nie zum Geist. Gewürfelt wird in festen Abständen (`hp.krankheit_intervall`), nicht in
der Betreuung und nicht im Nachtschlaf der Schonzeit. Die Chance ist sehr klein
(`hp.krankheit_chance`) und hängt von der Altersstufe ab
(`alter.<stufe>.krankheit`), Jugendliche und alte Tiere trifft es öfter
([[konzept_spiel_leben#Stufen]]); die Schwierigkeitsstufe skaliert sie
(`schwierigkeit.<grad>.krankheit`).

**Gesund werden:** Medizin gibt einen Heil-Buff, der `hp.medizin_dauer`
Minuten lang HP regeneriert ([[#Wie HP zurückkommt]]). Steigt HP wieder auf
`hp.gesund_ab`, ist das Tier gesund; die Schwelle liegt über der Krank-Grenze,
damit das Tier nicht an der Grenze ständig zwischen krank und gesund wechselt.

**[offen]** Zeigt das Tier Krankheit mit einem eigenen Symbol?

## Balancing-Werte

Alle Raten und Beträge sind einstellbar, damit sich das Spiel ohne neue Regeln
nachjustieren lässt. Die Tabelle ordnet jedem Wert und jeder Regel die
Parameter zu, in denen die Zahlen stehen; `<stufe>` ist baby, kind, jugend,
erwachsen oder alt, `<grad>` ist normal, schwer oder ultra. Leicht rechnet mit
den Faktoren von Normal.

| Wert / Regel | Parameter |
|---|---|
| Hungerrate (Grundrate) | `abbau.satt`; mal `alter.<stufe>.hunger`, mal `schwierigkeit.<grad>.abbau` |
| Fitness-Abbau (Grundrate) | `abbau.fitness`; mal `hp.fitness_schwach` (krank) bzw. `hp.fitness_sterben` (im Sterben), mal `schwierigkeit.<grad>.abbau` |
| Spaß-Abbau, Hygiene-Abbau (Grundraten) | `abbau.spass` (mal `alter.<stufe>.spieltrieb`), `abbau.hygiene` (mal `alter.<stufe>.hygiene`); beide mal `schwierigkeit.<grad>.abbau` |
| Häufchen-Rhythmus | `alter.<stufe>.haeufchen_alle`, `hygiene.haeufchen_streuung`, `hygiene.haeufchen_nach_mahlzeit`, `hygiene.haeufchen_max` |
| Schmutz je liegendem Häufchen, Sauber machen, Baden | `hygiene.haeufchen_abbau` (mit dem Abbau-Faktor der Stufe), `hygiene.haeufchen_toleranz`, `hygiene.sauber`, `hygiene.baden`, `hygiene.baden_unter` |
| HP-Verlust je Mangel (voll) | `hp.verlust_hunger`, `hp.verlust_muede`, `hp.verlust_langeweile`, `hp.verlust_haeufchen`, `hp.verlust_dreckig`; mal `schwierigkeit.<grad>.hp_verlust` |
| Abgestufte Strafe | Schwellen der starken Zone `hp.verhungern_unter`, `hp.langeweile_unter`, `hygiene.dreckig_unter`; mittlere Zone `hp.mittel_unter`, `hp.mittel_faktor`; Erholung dort `hp.mittel_erholung` |
| Müdigkeit kostet HP | `hp.muede_unter` |
| Medizin bei Mängeln | `hp.medizin_ablehnen`, `hp.medizin_modus` |
| Langeweile bei Müdigkeit | `hp.langeweile_muede_pause`, Grenze `schlaf.nickerchen_unter` |
| Balken-Marken (Display) | folgen den Zonen-Grenzen: leichter Mangel `hp.mittel_unter`, starker Mangel `hp.verhungern_unter`, `hp.langeweile_unter`, `hygiene.dreckig_unter` |
| Unruhige Nacht (Licht an) | `schlaf.unruhig.ab`, `schlaf.unruhig.satt`, `.spass`, `.hygiene`, `.fitness`, `.hp_verlust`, `.hp_boden`, `schlaf.unruhig_nickerchen`; s. [[konzept_spiel_tag#Unruhige Nacht]] |
| Allein gelassen | kein Schutz: `allein.max_pro_tag` aus; die übrigen `allein.*` bleiben wirkungslos |
| HP-Erholung ohne Mangel | `hp.erholung` |
| Spielen | Kosten `aktionen.spielen_fitness`, Spaß `aktionen.spielen_spass`, Bonus `aktionen.spielen_bonus`; möglich ab `aktionen.spielen_ab_hp`, `aktionen.spielen_ab_fitness`, `aktionen.spielen_ab_satt` |
| Ruhiges Spiel (HP unter der Spiel-Grenze) | `aktionen.spielen_krank_spass`, `aktionen.spielen_krank_fitness`; sonst dieselben Bedingungen |
| Fisch/Knochen: Satt | `aktionen.fisch_satt`, mal `alter.<stufe>.portion`; Füttern möglich unter `aktionen.fuettern_unter` |
| Kuchen: Satt / Spaß / HP | `aktionen.kuchen_satt`, `aktionen.kuchen_spass`, `aktionen.kuchen_hp`; nur ab `aktionen.kuchen_ab_hp` |
| Krank, gesund, im Sterben | `hp.krank_unter`, `hp.gesund_ab`, `hp.sterben_unter` |
| Zufallskrankheit | `hp.krankheit_intervall`, `hp.krankheit_chance` (mal `alter.<stufe>.krankheit`, mal `schwierigkeit.<grad>.krankheit`), `hp.krankheit_verlust` |
| Heil-Buff (Medizin) | `hp.medizin_dauer`, `hp.medizin_hp` |
| Schwierigkeitsstufen | `schwierigkeit.<grad>.abbau`, `schwierigkeit.<grad>.hp_verlust`, `schwierigkeit.<grad>.krankheit`; Kuchen-HP, Wecken, Aktionswirkungen und HP-Erholung bleiben gleich; s. [[konzept_spiel#Anspruch und Schwierigkeit]] |
| HP-Sicherung auf Leicht | Boden `schwierigkeit.leicht.hp_boden`; entfällt nach `schwierigkeit.leicht.tage_ohne_pflege` ohne Pflege, solange alle vier Werte höchstens `schwierigkeit.leicht.werte_unter` sind |
| Stufen-Faktoren | `alter.<stufe>.hunger`, `.spieltrieb`, `.krankheit`, `.portion`, `.haeufchen_alle`, `.hygiene`; s. [[konzept_spiel_leben#Stufen]] |
| Startwerte nach dem Schlüpfen | `start.hp`, `start.satt`, `start.fitness`, `start.spass`, `start.hygiene` |
| Ei bis zum Schlüpfen | `alter.ei_min`, `alter.ei_max` |
| Dauer der Altersstufen | `alter.<stufe>.dauer`; s. [[konzept_spiel_leben#Stufen]] |
| Minispiel: Höchstdauer | 40 s, Firmware, kein Parameter |
| Tag (Sonne) / Nacht (Mond) | `schlaf.schonzeit_bis` / `schlaf.schonzeit_ab` |
| Licht ein- und ausschalten | jederzeit, ohne Parameter (Zustand des Zimmers); nur der simulierte Spieler schaltet abends ab `schlaf.licht_aus_ab` bis Taghell `schlaf.taghell_ab` aus |
| Einschlafen nach Licht aus | `schlaf.einschlafen`, nur in der Schonzeit |
| Aufwachen | `schlaf.aufwachen_fitness`, `schlaf.aufwachen_licht` (Licht oder Tageslicht) |
| Geweckt (Füttern, Kuchen, Baden, Spielen, Medizin, auch abgelehnt; Sauber machen nur ausgeführt; Licht nie) | `schlaf.wecken_kosten`, `schlaf.wecken_spass`, `schlaf.wieder_einschlafen_aus`, `schlaf.wieder_einschlafen_an`; s. [[konzept_spiel_tag#Aktionen in der Nacht]] |
| Schonzeit im Nachtschlaf | `schlaf.schonzeit_ab`, `schlaf.schonzeit_bis`; Abbau `schlaf.schonzeit_abbau`, Spaß `schlaf.schonzeit_spass_modus` und `schlaf.schonzeit_spass`; Häufchen `schlaf.schonzeit_haeufchen`, `schlaf.haeufchen_nacht_max`; Fitness `schlaf.fitness_nacht`; HP sinkt nie |
| Nickerchen | `schlaf.nickerchen_unter`, `schlaf.nickerchen_ruhe`, `schlaf.nickerchen_bis`, `schlaf.fitness_nickerchen` |
| Betreuung | `betreuung.min_dauer`, `betreuung.max_dauer`, `betreuung.abbau`, Untergrenzen `betreuung.satt_min`, `betreuung.fitness_min`, `betreuung.spass_min`; Modus `betreuung.modus` (das Konzept beschreibt „sinkt langsam“) |
| Aus-Zeit (Gerät aus) | Firmware, kein Parameter: Satt und Spaß sinken höchstens bis 20; nach dem Einschalten 30 min Schonfrist ohne HP-Verlust |
| Reset | Bedienung, kein Parameter: L + R 6 s halten, Rückfrage, dann M 6 s halten; s. [[konzept_spiel_bedienung#Reset]] |
