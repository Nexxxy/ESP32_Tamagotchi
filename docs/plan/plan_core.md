---
type: plan
topic: system
status: aktiv
---

# Plan: Spielkern auf dem Gerät und Anzeige des Spiels

Die Spiellogik läuft heute nur im Simulator: `src/core/game` rechnet die Regeln
im Minutentakt, `pflege_sim` treibt sie an ([[arch_sim]]). Dieser Plan macht
daraus den Spielkern des Geräts und sammelt alles, was das Spiel auf dem
Display zeigen und über die Tasten bedienen muss. Die Plattform darunter
(Grafik-Engine, Uhr, Spielstand-Speicher, Tasten, Ruhezustand, Konsole) steht
in [[plan_system]]; die Regeln und Werte stehen im [[konzept_spiel]] und in
[[plan_sim_balancing]].

**Status:** geplant. Teil 1 (Spielkern) läuft ganz auf dem PC und ist ohne
Hardware umsetzbar; Teil 2 und 3 brauchen die Tasks aus [[plan_system]]. Am
erledigten Task steht ein Abschluss-Beleg (Datum, Commit oder Verweis).

## Ziel

1. **Ein Kern für Gerät und Simulator.** Eine `GameSession` hält Tier,
   Regeln, Zufall, Tierart, Schwierigkeit und Engel-Zähler. Gerät und
   Simulator rufen dieselben Funktionen; der Simulator bleibt der Prüfstand
   für jede Regel.
2. **Spielzeit und Wanduhr getrennt.** Alter und die Uhren des Tieres zählen
   nur Minuten mit eingeschaltetem Gerät; Tag und Nacht folgen der echten
   Uhr (Ortszeit mit Sommerzeit). Heute leitet der Kern die Uhrzeit aus dem
   Spielminuten-Zähler ab (`startMin_ + minute_`); das trägt nur im
   Simulator, wo nie ausgeschaltet wird.
3. **Alle Lücken mit einer Funktion nachrechnen:** Display aus (normale
   Regeln) und Gerät aus (Aus-Regeln), wie in
   [[plan_system_entwurf#Ruhezustand und Nachrechnen]] beschrieben.
4. **Die Anzeige liest einen Zustand, sie rechnet nichts.** Der Kern liefert,
   was zu zeigen ist (Zimmer-Variante, Balken, Häufchen mit Gestank, Grund
   einer Ablehnung, Todesursache), und meldet Ereignisse (Schlüpfen,
   Entwicklung des Tiers, Tod, Engel). Die UI zeichnet nur.
5. **Jede Display- und Bedien-Aufgabe aus dem Konzept hat hier einen Task**,
   damit nichts nur im Konzept steht.

## Abgrenzung

- **[[plan_system]]** liefert die Plattform: Uhr und Spielzeit-Basis (F4),
  Speicher und Heartbeat (F5), Display und Grafik (F7, F8), Assets (F9),
  Tasten (F10), das UI-Gerüst als Zustandsautomat (F11), Ruhezustand (F12),
  Scheduler (F13) und das Test-Kind am Gerät (F15). Der Plan dort verweist für
  die Spiellogik hierher; dieser Plan steht vor F5, F12 und F15.
- **[[plan_sim]]** hat die Regeln in den Kern gebracht und eingemessen.
  Neue Regeln entstehen weiter dort bzw. über Fragerunden; dieser Plan baut
  keine Regeln um, außer wo das Gerät es verlangt (Wanduhr, Aus-Zeit).
- **Minispiele** sind im Konzept noch weitgehend offen
  ([[konzept_spiel_minispiele]]); hier gibt es nur Platzhalter (CO15), die
  echten Spiele bekommen einen eigenen Plan.
- **Töne:** Das Lautsprecher-Modul kommt später (`hal/sound`,
  [[plan_system_entwurf]]). Wo das Konzept einen Ton nennt (Reset-Piepton,
  Fressen, Schlüpfen), meldet der Kern das Ereignis; bis zum Sound-Treiber
  zeigt das Display eine sichtbare Rückmeldung.

## Ist-Zustand

- **Kern:** `src/core/game` (`Rules`, `Pet`, Minuten-Schritte 1–6),
  `src/core/rng` (Mulberry32, JS-Mathematik), `src/core/balance`
  (Standardwerte aus `tools/sim/schema/params.json`), `src/core/console`
  (Konsolen-Protokoll, [[arch_sim_konsole]]). Plattformneutral, auf dem PC mit
  MSYS2-GCC getestet (`bz run //tools/sim:test`).
- **Was fehlt:** eine `GameSession` (Tierart, Schwierigkeit, Lebenslauf von
  „Neu“ bis Engel/Tot, Engel-Zähler), die Trennung von Spielzeit und Wanduhr,
  die Aus-Zeit-Regeln, ein Spielstand-Format, Ablehnungs-Gründe außer bei der
  Medizin (`medicineBlockedBy()`), ein Anzeige-Zustand und Ereignisse für die
  UI.
- **Zufall:** Tier und Sim-Kind teilen sich einen Zufallsstrom; das Konsolen-
  Protokoll braucht dafür den „spekulativen Lockstep“ (`draw`, `stop=rng`,
  `set rng`).
- **Firmware:** `src/main.cpp` ist ein Hello-World; nichts aus
  [[plan_system]] ist gebaut.

## Bereits entschieden

- **Regeln und Werte:** [[plan_sim_balancing#Entschiedene Regeln und Werte (Runden G bis K)]],
  darunter Engel-Zähler, Entwicklung des Tiers beim Stufenwechsel, Ursachen-Symbol, Aus-Zeit-Boden (Satt und
  Spaß höchstens bis 20), 30 min Schonfrist nach dem Einschalten und
  getrennte Zufallsströme.
- **Aus-Zeit:** kein Altern, kein Tod, HP und Fitness fest, keine
  Zufallskrankheit; Satt, Hygiene und Spaß sinken, nachts mit den
  Schonzeit-Raten; die Uhren des Tieres pausieren, das Ende der Betreuung nach
  10 h läuft nach der Wanduhr ([[konzept_spiel_tag#Wenn das Gerät aus ist]]).
- **Spielstand:** Binärblock unter 128 Byte mit Magic, Version und CRC32;
  ungültig heißt „Neu“, keine Migration; gespeichert nach jeder Aktion, jedem
  Zustandswechsel und alle 5 Spielminuten ([[plan_system_entwurf#Persistenz]]).
- **Bedienung:** drei Tasten, Menüs als Ringe, Zimmer-Varianten statt eigener
  Screens, Status mit Marken bei 20 und 50, Rückfrage bei der Abgabe,
  Sperrcode L–R–M, Reset nur im Zimmer ([[konzept_spiel_bedienung]]).
- **Ruhiges Gerät:** Das Tier ruft nie, weder mit Ton noch mit Blinken
  ([[konzept_spiel#Präsentation]]).
- **Zeitumstellung:** Die Wanduhr rechnet die Ortszeit mit der
  EU-Sommerzeit-Regel ([[plan_system_entwurf#Zeit]], F4); der Kern bekommt
  die Minute des Tages von außen.

## Tasks

Teil 1 — Spielkern (`src/core`, auf dem PC testbar, jetzt umsetzbar):

| ID | Task | Abhängig von | Status | Beleg |
|---|---|---|---|---|
| CO1 | Getrennte Zufallsströme für Tier und Sim-Kind | — | offen | |
| CO2 | `GameSession`: Lebenslauf, Tierart, Schwierigkeit, Engel-Zähler | CO1 | offen | |
| CO3 | Spielzeit und Wanduhr trennen, Zeitumstellung | CO2 | offen | |
| CO4 | Nachrechnen mit Modus „Gerät an“ / „Gerät aus“ | CO3 | offen | |
| CO5 | Ablehnungs-Gründe, Anzeige-Zustand und Ereignisse | CO2 | offen | |
| CO6 | Spielstand-Format (`core/savestate`) | CO2, CO3 | offen | |

Teil 2 — Kern auf dem Gerät (braucht [[plan_system]]):

| ID | Task | Abhängig von | Status | Beleg |
|---|---|---|---|---|
| CO7 | Spielkern im Gerät verdrahten | CO4, CO6, F4, F5, F13 | offen | |

Teil 3 — Anzeige und Bedienung (braucht [[plan_system]] F8 bis F11):

| ID | Task | Abhängig von | Status | Beleg |
|---|---|---|---|---|
| CO8 | Zimmer und Zimmer-Varianten | CO5, CO7, F8, F9, F11 | offen | |
| CO9 | Status-Ansicht mit Marken | CO5, F8, F11 | offen | |
| CO10 | Aktionsmenü, Futter-Menü, Licht-Taste | CO5, CO7, F10, F11 | offen | |
| CO11 | Betreuung: Rückfrage und Sperrcode | CO10 | offen | |
| CO12 | Ablehnungen und Ergebnisse anzeigen | CO10 | offen | |
| CO13 | Ereignis-Bilder: Schlüpfen, Entwicklung, Tod, Engel | CO8 | offen | |
| CO14 | Start, Ei-Auswahl, Schwierigkeit, Reset, „Uhr stellen“ | CO6, CO10 | offen | |
| CO15 | Platzhalter für Spielen, Sauber machen, Baden und Medizin | CO10 | offen | |

Die Tasten in den Zimmer-Varianten (M3) gehen in CO8, CO10 und CO11 ein. Die
Platzhalter-Grafiken hängen am Format aus A7 ([[plan_system]] F9). Welche
Bilder und Animationen Teil 3 braucht, listet [[konzept_spiel_grafik]] als
Baum; der erste Platzhalter-Satz ist dort mit [P] markiert.

## Tasks im Detail

### CO1 Getrennte Zufallsströme

- **Ziel:** Das Tier zieht aus einem eigenen Strom (später in der
  `GameSession`), das Sim-Kind aus einem zweiten, beide aus dem Seed
  abgeleitet. Der spekulative Lockstep entfällt: `draw`, `stop=rng` und
  `set rng` verschwinden aus Konsole, Protokoll und Test-Kind.
- **Dateien:** `src/core/game`, `src/core/console` (+ `PROTOCOL.md`),
  `tools/sim` (Kind-Modell, Treiber, `testkind`, Tests).
- **Abnahme:** `testkind --compare --level alle` gleich zum direkten Lauf;
  die Hashes sind einmal neu eingefroren; `dr-analyst` bestätigt, dass
  Todesraten und Pflegezeit der drei Stufen nur im Rahmen des
  Stichprobenfehlers wandern (Profil „normal“, Seeds 31–35).

### CO2 GameSession

- **Ziel:** Klasse `GameSession` in `src/core/game` (oder `src/core/session`)
  über `Pet`: Lebenslauf Neu → Ei-Auswahl → Ei → Stufen → Engel bzw. Tot →
  Reset → Neu; Tierart (Kätzchen, Hund, Eule; bestimmt die richtige Mahlzeit:
  Fisch oder Knochen), Schwierigkeit (Regeln aus `compile()` je Stufe),
  Engel-Zähler, der den Reset überlebt. Aktionen laufen über die Session;
  `pflege_sim` und die Konsole nutzen sie ebenfalls, damit Gerät und
  Simulator dieselbe Schicht treffen.
- **Abnahme:** Hashes unverändert (außer durch CO1 bereits neu); Fachtests für
  den Lebenslauf (Reset nach Tot und nach Engel, Engel-Zähler steigt nur beim
  Engel und bleibt über den Reset).

### CO3 Spielzeit und Wanduhr

- **Ziel:** Die Session bekommt je Minute die Ortszeit (Minute des Tages,
  Datum) von außen; Alter, Ei, Heil-Buff, Einschlafen, Nickerchen und
  Toleranz-Uhren zählen Spielminuten, alle Tageszeit-Regeln (Schonzeit,
  unruhige Nacht ab 21 Uhr, Taghell 8 Uhr, Licht-Fenster 18–8 Uhr) lesen die
  Wanduhr. Die Zeitumstellung verträgt der Kern: Im Frühjahr fehlt eine
  Ortsstunde, im Herbst kommt eine doppelt; keine doppelten Ereignisse, keine
  verlorenen Tageswechsel. Das Ende der Betreuung nach 10 h läuft nach der
  Wanduhr.
- **Abnahme:** Simulator ohne Aus-Zeit liefert dieselben Hashes wie vorher;
  Fachtests mit einer Minutenfolge über beide Umstellungen (Nacht von
  Samstag auf Sonntag Ende März und Ende Oktober).

### CO4 Nachrechnen

- **Ziel:** `catchUp(von, bis, modus)` Minute für Minute mit der echten
  Ortszeit jeder Minute, in Paketen (Watchdog). Modus „Gerät an“: normale
  Regeln. Modus „Gerät aus“: die Aus-Regeln aus „Bereits entschieden“, danach
  30 min Schonfrist ohne HP-Verlust. Im Simulator ein Aus-Modus: Kind-Profil
  oder Szenario, das das Gerät zufällig bzw. nachts ausschaltet.
- **Abnahme:** Fachtests — eine Nacht aus ohne Strafe; drei Tage aus: HP,
  Alter und Fitness gleich, Satt und Spaß nicht unter 20; Schonfrist genau
  30 min; Betreuung endet nach der Wanduhr, auch wenn das Gerät dazwischen
  aus war. `dr-analyst`: Ein Profil mit nächtlichem Ausschalten stirbt nicht
  häufiger und nicht deutlich seltener als ohne („Stecker ziehen bringt
  keinen Vorteil“).

### CO5 Ablehnungen, Anzeige-Zustand, Ereignisse

- **Ziel:**
  - **Ablehnungs-Grund für jede Aktion**, nicht nur für die Medizin: satt
    (Futter ab 80), zu schwach für Kuchen (unter HP 60), Spielen gesperrt
    (Satt unter 30, Fitness zu niedrig; unter HP 50 nur ruhiges Spiel), schon
    sauber (Baden), kein Häufchen, Abholen vor der Mindestdauer, Licht aus
    außerhalb 18–8 Uhr.
  - **Anzeige-Zustand** (eine Struktur, die die UI je Bild liest):
    Zimmer-Variante (Ei, wach, Nachtschlaf, Nickerchen, Betreuung, Engel,
    Tot), die fünf Werte, Häufchen (bis 3) je mit „stinkt“ (Liegezeit ab der
    Toleranz, im Nachtschlaf ruhend), krank, Heil-Buff, Lampe, Fenster (Sonne
    oder Mond), Verhalten bei niedriger HP („liegt herum“), Engel-Sterne,
    Todesursache.
  - **Ereignis-Warteschlange:** geschlüpft, Entwicklung (Stufenwechsel),
    Häufchen, krank, gesund, eingeschlafen, aufgewacht, Betreuung von selbst
    beendet, Tod (Ursache), Engel, Ablehnung (Grund). Ereignisse aus dem
    Nachrechnen bleiben stehen, bis die UI sie abholt (die Entwicklung im
    Ruhezustand wird beim nächsten Blick gezeigt).
  - Konsole: Anzeige-Zustand und Ereignisse abfragbar.
- **Abnahme:** Fachtests: jeder Ablehnungs-Grund; „stinkt“ genau ab der
  Toleranz-Minute; eine Entwicklung je Stufenwechsel; Todesursache gleich der
  Statistik des Simulators.

### CO6 Spielstand-Format

- **Ziel:** `src/core/savestate`: `GameSession` ↔ Binärblock (Magic, Version,
  Sequenznummer, CRC32, Werte in Festkomma, Zustände, Timer, Zufallsstände,
  Zeitstempel, noch nicht gezeigte Entwicklungen), dazu ein eigener kleiner Eintrag für den Engel-Zähler.
  Größe messen; Ziel unter 128 Byte, sonst begründen.
- **Abnahme:** Rundreise-Test: ein Leben, mitten drin gespeichert und
  geladen, läuft bitgleich weiter wie ohne Unterbrechung (Hash); ein
  beschädigter Block (CRC, Version) führt zu „Neu“ und lässt den
  Engel-Zähler stehen.

### CO7 Spielkern im Gerät

- **Ziel:** `src/app.*` verdrahtet die Session: Minuten-Timer der Spielzeit
  (F13), Ortszeit aus der Wanduhr (F4), Speichern nach Aktion, Zustandswechsel
  und alle 5 Spielminuten (F5), beim Start Nachrechnen „Gerät aus“, beim
  Aufwachen aus dem Ruhezustand „Gerät an“ (F12); die Konsolenbefehle des
  Simulators laufen auch am Gerät (F2). Balancing-Standardwerte aus
  `balance_gen.h`.
- **Abnahme:** Ein Tier lebt auf dem Gerät mit Konsole und Log;
  `poweroff <dauer>` rechnet nach den Aus-Regeln nach; Speichern, Strom
  trennen, Einschalten: Stand und Engel-Zähler sind da. Voraussetzung für F15.

### CO8 Zimmer und Zimmer-Varianten

- **Ziel:** Das Zimmer aus dem Anzeige-Zustand: Fenster mit Sonne (7–18 Uhr)
  oder Mond und den Engel-Sternen nachts, Lampe an/aus, das Tier je Zustand
  (wach, schläft, Nickerchen, krank, liegt bei niedriger HP herum), bis zu
  drei Häufchen mit Gestank-Wölkchen und Fliegen ab der Toleranz;
  Varianten: Ei, leeres Zimmer mit Zettel an der Tür (Betreuung), Engel, Tot
  mit Kreuzchen-Augen und Ursachen-Symbol (Hunger, Schmutz, Langeweile,
  Krankheit). Nur geänderte Bereiche neu zeichnen (F8).
- **Abnahme:** Screenshot jeder Variante (`screen`); Konsole stellt die
  Zustände her (`set`, `time`), das Bild folgt ohne Neustart.

### CO9 Status-Ansicht

- **Ziel:** L im Zimmer: Balken für HP, Satt, Fitness, Spaß, Hygiene mit
  Marken bei 20 (starker Mangel) und 50 (leichter Mangel); jede Taste führt
  zurück ins Zimmer.
- **Abnahme:** Screenshot mit Werten an den Grenzen (19, 20, 49, 50).

### CO10 Aktionsmenü, Futter-Menü, Licht-Taste

- **Ziel:** Ring mit Spielen, Füttern, Sauber machen, Baden, Medizin,
  Betreuung, Zurück (Start auf „Spielen“); Futter-Ring mit der Mahlzeit des
  Tieres (Fisch bzw. Knochen, die Eule mit eigenem Fisch-Bild), Kuchen,
  Zurück (Start auf der Mahlzeit; Zurück → Aktionsmenü auf „Füttern“); R im
  Zimmer schaltet das Licht. Jede Wahl ruft die Session; deren Antwort (ok
  oder Grund) geht an CO12. Ein Tastendruck, der das Display weckt, löst
  nichts aus und schließt offene Menüs (F12).
- **Abnahme:** Alle Wege des Tasten-Diagramms mit `btn` abgehen; jede Aktion
  ändert den Zustand wie im Simulator (Konsole `get`).

### CO11 Betreuung: Rückfrage und Sperrcode

- **Ziel:** „Betreuung“ fragt „Wirklich abgeben?“ (Ja/Nein); „Ja“ gibt immer
  ab. In der Betreuung holt nur der Sperrcode L, R, M das Tier zurück; jede
  falsche Taste setzt ihn auf Anfang; vor der Mindestdauer nimmt das Gerät
  den Code nicht an und zeigt das. Endet die Betreuung nach 10 h von selbst,
  steht das Tier beim nächsten Blick wieder im Zimmer.
- **Abnahme:** Code richtig, falsch, zu früh; automatisches Ende über
  `time warp`.

### CO12 Ablehnungen und Ergebnisse anzeigen

- **Ziel:** Die Antwort der Session wird sichtbar: Medizin abgelehnt → das
  Tier zeigt das fehlende Bedürfnis (Hunger, Langeweile, Schmutz), die Pille
  bleibt. Alle übrigen Ablehnungen nach demselben Muster: Das Tier
  schüttelt den Kopf und zeigt ein kleines Symbol für den Grund (z. B. voller
  Bauch für satt, Zzz für zu müde, Sonne für „noch Tag“ beim Licht, Uhr mit
  Restzeit beim Abholen vor der Mindestdauer). Nach jeder Aktion zeigt ein
  Ergebnis-Bild etwa 2 s lang, was geschah (frisst, lehnt ab, Punkte);
  danach geht es ins Zimmer, nicht zurück ins Menü. Solange es für Spielen,
  Sauber machen, Baden und Medizin nur Platzhalter gibt, ist ihr Ergebnis
  das kurze „coming soon“ aus CO15.
- **Abnahme:** Jeder Grund aus CO5 hat ein Bild; Screenshot je Grund.

### CO13 Ereignis-Bilder

- **Ziel:** Bilder bzw. kurze Animationen für Schlüpfen, Entwicklung des
  Tiers, Engel-Flug in den Himmel, Tod; Ereignisse aus dem Ruhezustand
  werden beim nächsten Blick nachgeholt. Töne nur als Ereignis-Meldung an
  `hal/sound`, sobald es den gibt.
- **Entwicklung des Tiers** (Stufenwechsel; nicht „Geburtstag“ genannt):
  eine kurze Animation (etwa 3 s), in der sich das Tier sichtbar in die
  neue Stufe verwandelt. Das Kind darf sie nicht verpassen: Die Entwicklung
  bleibt vorgemerkt, bis das Kind das nächste Mal hinschaut, also das
  Display an ist und das Zimmer hell (Lampe an oder Tageslicht); erst dann
  läuft die Animation, genau einmal. Die Vormerkung steht im Spielstand und
  übersteht Ausschalten und Neustart (CO6). Die Animation weckt ein
  schlafendes Tier nicht. Die Regeln warten nicht auf die Animation: Ab dem
  Stufenwechsel gelten die Faktoren der neuen Stufe, und alles zählt weiter,
  als wäre die Entwicklung schon abgeschlossen. Fallen zwei Wechsel in eine
  Zeit ohne Blick, werden beide nacheinander gezeigt.
- **Abnahme:** Über die Konsole ausgelöste Ereignisse zeigen ihr Bild genau
  einmal; ein Stufenwechsel bei dunklem Display bzw. nachts bei Licht aus
  zeigt die Entwicklung erst beim nächsten hellen Blick, auch nach
  Speichern, Strom weg und Neustart.

### CO14 Start, Ei-Auswahl, Schwierigkeit, Reset, „Uhr stellen“

- **Ziel:** Ohne Spielstand „Neu“; M startet die Ei-Auswahl (Ring Kätzchen,
  Hund, Eule; kein Zurück). Die Schwierigkeit wählt ein verstecktes Menü
  nach dem Tasten-Diagramm (`tools/html-helper/spielablauf_tasten_diagramm.md`):
  nur beim Eulen-Ei L und R zusammen 5 s halten, dann ein Ring Normal,
  Schwer, Ultra (L und R wandern, M übernimmt und führt zurück zum Eulen-Ei);
  ohne diesen Griff gilt Normal. Der Grad gilt für das ganze Leben. Reset im
  Zimmer (auch Engel und Tot): L+R 6 s halten, Bestätigung (Piepton bzw.
  bis zum Sound sichtbar), dann M 6 s halten → „Neu“, Engel-Zähler bleibt.
  Ist die RTC ungültig, zeigt das Gerät „Uhr stellen“ (gestellt wird über
  die Konsole).
- **Abnahme:** Neues Leben vom Ei bis ins Zimmer nur mit Tasten; Reset
  gelingt nur mit der vollen Folge; ungültige RTC zeigt „Uhr stellen“.

### CO15 Platzhalter für Spielen, Sauber machen, Baden und Medizin

- **Ziel:** Bis die Minispiele und Animationen geplant sind, gibt es für
  Spielen, Baden, Sauber machen und Medizin weder Minispiel noch Animation:
  Die Aktion geschieht sofort und mit Erfolg (Spielen zählt als voll
  gelungen, Geschick 1), kurz wird „coming soon“ eingeblendet, dann geht es
  zurück ins Zimmer. Die Regeln gelten unverändert: Lehnt das Tier ab,
  zeigt es das wie in CO12 (Kopfschütteln und Symbol), und es gibt kein
  „coming soon“. Die echten Minispiele ([[konzept_spiel_minispiele]])
  bekommen einen eigenen Plan.
- **Abnahme:** Jede der vier Aktionen ändert die Werte wie im Simulator
  (Spielen mit Geschick 1), zeigt „coming soon“ und endet im Zimmer.

## Tests und Risiken

- **PC zuerst:** Teil 1 ist komplett mit `bz run //tools/sim:test` und dem
  Simulator prüfbar; die Firmware übernimmt den Kern unverändert.
- **Hashes:** CO1 friert sie einmal neu ein; CO2 bis CO6 dürfen sie ohne
  Aus-Zeit nicht ändern. Jede Abweichung ist ein Fehler, keine neue Basis.
- **Risiko Zeitumstellung:** Regeln, die an Uhrzeiten hängen, sehen im Herbst
  eine Stunde doppelt. CO3 testet das ausdrücklich.
- **Risiko Speicher:** `Rules` mit den Minuten-Masken (je 180 Byte) liegt im
  RAM; F0 misst. Der Spielstand speichert keine Regeln, nur Schwierigkeit und
  Zustand.
- **Risiko Nachrechnen:** Mehrere Tage Aus-Zeit kosten Rechenzeit beim Start;
  in Paketen rechnen und die Dauer im Log messen (CO7).

## Doku-Impact

- **arch:** eine Note für die Firmware-Spiellogik (`arch_core`), sobald
  Teil 1 steht; [[arch_sim]] und [[arch_sim_konsole]] ziehen CO1 und CO2
  nach.
- **spec:** [[spec_sim]] (Zufallsströme, Aus-Modus), später eine spec für die
  Bedienung am Gerät.
- **plan:** [[plan_sim]] ist archivierbar, sobald S13 erledigt ist; die dort
  genannten Punkte (Engel-Zähler, Aus-Zeit-Boden, getrennte Zufallsströme)
  stehen hier.

## Offene Entscheidungen

Fragen an den Nutzer stehen in [[open-questions]] (Runde M): M3 Tasten in den
Zimmer-Varianten. A7 (Format der Platzhalter-Grafiken) betrifft F9 und damit
CO8 bis CO15. Weiter offen im Konzept, aber für diesen Plan nicht
blockierend: Details des Reset-Ablaufs, Dauer und Fitness-Gewinn des
Nickerchens, Krankheits-Symbol ([[konzept_spiel_werte#Krankheit]]).
