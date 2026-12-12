---
type: plan
topic: system
status: aktiv
teil_von: plan_sim
---

# Plan: Spiellogik und Simulator in C++, Regeln und Balancing (S8 bis S12)

Teil von [[plan_sim]]. Die Regeln, die nach dem Review der ersten C++-Fassung
(Fragerunden G bis K) beschlossen wurden, und die Details der Tasks S8 bis S12,
die sie umsetzen. Die Begründungen stehen im
[[decisions|Entscheidungs-Log]], die Regeln als Ist-Stand in
[[spec_pflege_sim]] und [[arch_sim]], die Messungen in
[[research_spiel_balancing]], das Spielerlebnis in [[konzept_spiel_werte]].

## Entschiedene Regeln und Werte (Runden G bis K)

Die Werte stammen aus den Balancing-Runden: die Regler aus S9 und S11, die
Standardwerte aus S10 und S12.

- **Spiel-Sperre:** `spielen_ab_hp` = 50 (Krank-Grenze, passt zu „krank,
  mag nicht spielen“); Langeweile-Falle unter HP 80 entfällt.
- **Abgestufte Strafe:** Satt, Spaß und Hygiene kosten 0–20 viel HP, 20–50
  wenig, ab 50 nichts. So bleibt Zeit zum Reagieren, aber 0 ist schlimmer, als
  Medizin heilen kann.
- **Medizin:** hält die HP höchstens an, solange Mängel bestehen. Erst Baden,
  Spielen und Sauber machen, dann hilft sie. Umsetzung (`medizin_modus` 1):
  - Ist Satt, Spaß oder Hygiene unter 20 (starker Mangel, Langeweile
    eingeschlossen), gleicht der Heil-Buff nichts aus.
  - Müdigkeit und Häufchen gleicht er höchstens bis zum Stillstand aus.
  - Die leichte Strafe 20–50 sperrt weder Erholung noch Heilung
    (`mittel_erholung` 1).
  - Ohne Mangel heilt er voll.

  Das ist strenger als G2 (dort sperren nur Hunger und Schmutz); Medizin
  ersetzt die Pflege nicht. Der Heil-Buff wirkt genau `hp.medizin_dauer`
  Minuten.
- **Kein Allein-Schutz mehr:** Der HP-Boden 30 nach 120 min ohne Blick
  entfällt ersatzlos; Nicht-Hinschauen darf nicht helfen. Die Regler bleiben im
  Schema, stehen aber auf „aus“.
- **Nacht-Schutz:** Am Morgen liegt höchstens ein Häufchen, und dem Tier ist
  langweilig. In der Schonzeit ruhen Schmutz und Toleranz-Uhr (Häufchen
  dürfen entstehen, schaden aber nicht); außerhalb bleibt der Schmutz bei
  10 Pkt./h.
- **Licht:** Das Kind schaltet es jederzeit ein, auch nachts. Licht länger
  als 3 min weckt das Tier (`schlaf.aufwachen_licht` = 3), damit auch ein
  Kontroll-Blick mit Medizin (3 min Licht) nicht weckt. Davor schläft das Tier
  sichtbar weiter, damit das Kind beruhigt ist. „Licht an“ ist eine
  Kern-Aktion und im Kind-Modell ein Morgenritual; Taghell bleibt 8:00.
  Ausschalten geht von 18:00 bis 8:00 (Taghell), nicht nur bis 7:00. Ein
  nächtlicher Kontroll-Blick (Licht kurz an, schauen, wieder aus) weckt das
  Tier nicht und ändert keine Werte; das Kind-Modell bildet ihn nach. Die
  Lampen-Prüfung wird ein Übergang (vorher < 8:00, jetzt ≥ 8:00), nicht
  „Uhrzeit == 8:00“ (im Kern noch nicht umgesetzt; wird mit dem Nachrechnen der
  Aus-Zeit in der Firmware-Spiellogik nötig).
- **Betreuung:** dauert mindestens 1 h, für Schule und Geburtstag ohne
  Missbrauch als Reset. Die Abgabe hebt keine Werte an und räumt nichts ab; in
  der Betreuung sinken die Werte langsam bis zu einem unteren Minimum (die
  Fitness darf mitsinken). Abgeben und sofort Abholen bringt so nichts. Die
  Minima für Satt und Fitness liegen über den Nickerchen- und Hunger-Grenzen
  (Satt 40, Fitness 50; als Regler nachstellbar), das Tier kommt wach zurück.
  Spaß hat keine Untergrenze (`betreuung.spass_min` 0) und sinkt in der
  Betreuung bis 0: Die Betreuung kostet spürbar, und nach dem Abholen ist erst
  Spielen dran. Die Abgabe geht immer (das Tier weigert sich nie, damit das
  Kind jederzeit zur Schule kann); „einmal am Tag“ gilt nur im Kind-Modell,
  nicht im Kern, und Aktionen bleiben in der Betreuung möglich. Die Abgabe
  fragt nach („Wirklich abgeben?“, Bedien-Aufgabe der Firmware,
  [[konzept_spiel_bedienung#Betreuung und Sperrcode]]). Nach
  höchstens 10 h (`betreuung.max_dauer`) ist das Tier von selbst zurück und
  zählt wieder normal; ein Ganztag von 7:30 bis 16:00 passt hinein.
- **Müde und gelangweilt:** Solange das Tier müde ist (Fitness unter der
  Nickerchen-Grenze) oder ein Nickerchen macht, kostet Langeweile keine HP, in
  keiner Zone (`hp.langeweile_muede_pause` 1). So gibt es keine Sackgasse aus
  krank, müde und gelangweilt: Das Kind lässt das Tier schlafen, danach kann es
  wieder spielen. Die Langeweile blockiert keine Erholung, zählt weder für den
  Heil-Buff-Modus noch für die Todesursache und bleibt als Mangel sichtbar.
  Hunger und Schmutz kosten weiter HP.
- **Spaß und Hunger in der Jugend:** Spieltrieb der Jugend 150 % statt 200 %
  (`alter.jugend.spieltrieb`), Hunger der Jugend 130 % statt 200 %
  (`alter.jugend.hunger`, für das Schultag-Ziel eingemessen). Die Todesrate
  bleibt gleich, die Jugend ist seltener gelangweilt und braucht etwas weniger
  Pflege. Die Fitness-Kosten des Spielens bleiben.
- **Pflege-Takt beim Baby:** Mit den Werten aus S12 braucht ein Baby auf
  Normal im Mittel etwa alle 30 min eine Aktion (statt der früher geplanten
  20 min); das bleibt so. Die Baby-Faktoren werden nicht angehoben: Das Baby
  bleibt pro Stunde die anstrengendste Phase, lässt einem Kind nach der
  Schule aber Zeit für anderes, und die eingemessenen Todesraten bleiben
  gültig.
- **Rückmeldung bei Medizin:** Bei starkem Mangel (Satt, Spaß oder Hygiene
  unter 20; ruhende Langeweile ausgenommen) lehnt das Tier die Pille ab
  (`hp.medizin_ablehnen` 1) und zeigt das fehlende Bedürfnis; die Pille wird
  nicht verbraucht. Der Kern sperrt die Medizin dann und nennt den Grund
  (`medicineBlockedBy()`, Konsole `medizin_grund`). Die Balken bekommen Marken
  bei 20 und 50 (Display-Aufgabe der Firmware,
  [[konzept_spiel_bedienung#Zimmer]]). Das Kind-Modell pflegt
  das gezeigte Bedürfnis und versucht die Medizin einmal erneut.
- **Nickerchen am Abend:** Der Schutz der unruhigen Nacht (Böden, gebremster
  Abbau) gilt auch, wenn das Tier bei Licht an ein Nickerchen macht, nicht nur,
  solange es wach ist (`schlaf.unruhig_nickerchen` 1). Die unruhige Nacht
  beginnt weiter um 21:00: Zwischen 18 und 21 Uhr ist das Kind da, auf Normal
  stirbt in dieser Zeit ohne jede Aktion kein Tier, und auf Schwer und Ultra
  darf abendliches Vergessen Folgen haben.
- **Aktionen im Nachtschlaf:** Jede Aktion weckt das Tier, auch Medizin
  (`schlaf.nacht_medizin_weckt` 1); nur das Licht anmachen weckt es nicht
  (Kontroll-Blick, weckt erst nach mehr als 3 min Licht). Ein nachts geweckte
  Tier schläft von selbst wieder ein: 15 min nach Licht aus
  (`schlaf.wieder_einschlafen_aus`), mit Licht an nach 1 h
  (`schlaf.wieder_einschlafen_an`); bei Licht an ruht das Licht-Wecken bis
  Licht aus und an oder Taghell. Solange es wach ist, gilt der Schutz der
  unruhigen Nacht.
- **Häufchen-Rhythmus:** Es gilt das Modell des Simulators, das Konzept wird
  daran angepasst: feste Abstände je Stufe (`alter.<stufe>.haeufchen_alle`),
  jeder Abstand zufällig verkürzt (`hygiene.haeufchen_streuung`); hat das
  Tier seit dem letzten Häufchen nichts Richtiges gefressen, kommt es erst
  nach der nächsten Mahlzeit (`hygiene.haeufchen_nach_mahlzeit`). Das
  Balancing der Runden I bis K bleibt damit gültig.
- **Konzept ohne eigene Zahlen:** Das Konzept nennt für alles, was ein
  Parameter ist, den Parameter-Pfad aus `tools/sim/schema/params.json`
  statt des Werts; die Zahl steht nur dort (Regel in [[doc-guide]]).
- **Sauber machen:** bleibt „Häufchen weg, +0 Hygiene“. Ein liegendes
  Häufchen zeigt Gestank-Wölkchen und Fliegen, sobald der HP-Verlust nach
  60 min beginnt; beides verschwindet beim Wegmachen (Display-Aufgabe der
  Firmware, [[konzept_spiel_werte#Hygiene]], keine Regeländerung).
- **Schwierigkeit (S12):** Eine Balancing-Runde hat Schwer und Ultra über
  HP-Verlust-Faktor und Abbau-Faktor auf die Ziele 5/25/46 % Tod (Profil
  „normal“; „faul“ hat kein eigenes Ziel und darf immer sterben) gestellt.
  Zusätzliches Ziel auf Normal (Schultag-Ziel): Vergisst das Kind einmal die
  Abgabe, überlebt das Tier den Schultag (7:30 bis 16:00 ohne Betreuung und
  ohne jede Aktion) in jeder Lebensstufe, gemessen an den echten, nicht
  kranken Morgenständen aus Sim-Leben: mindestens 75 % je Lebensstufe. Ein am
  Morgen krankes Tier gehört nicht dazu: Es braucht vor der Schule Medizin.
  Der Hunger der Jugend wurde dafür auf 130 % gesenkt. Der Sim prüft das mit
  einem eigenen Szenario (`helper/analysis/schultag_echt.py`). Der
  Krankheits-Faktor wirkt nicht (Krankheit ist sofort mit Medizin heilbar) und
  steht auf allen Stufen auf 100 %; der Regler bleibt im Schema.
- **Balancing-Paket:**
  - **Werte aus Paket A:**
    - Leichte Strafe von 20 bis 50 (`hp.mittel_unter` 50), ein Viertel der
      vollen (`mittel_faktor` 25).
    - Erholung trotz leichter Strafe (`mittel_erholung` 1).
    - Ruhiges Spiel unter HP 50 mit 50 % Spaß und 50 % Fitness-Kosten.
    - Nacht-Spaß 50 % der Tagesrate.
    - Betreuung „sinkt langsam“ mit 50 % Abbau, Minima 40/50 für Satt und
      Fitness, Spaß ohne Untergrenze.
  - **Schwierigkeit mit den Regeln aus Runde J (Standard):** HP-Verlust-Faktor /
    Abbau-Faktor je Stufe: Normal 70 / 80 %, Schwer 85 / 120 %, Ultra
    85 / 165 %. Der HP-Verlust ist nicht auf allen Stufen gleich: Normal
    behält 70 %, damit ein Schultag ohne Abgabe zu überleben bleibt. Der
    Abbau von Normal bleibt bei 80 %, obwohl die Todesrate dort mit 3,4 % am
    unteren Rand liegt: Mehr Abbau senkt das Schultag-Überleben aller
    Lebensstufen ([[decisions]], [[research_spiel_balancing#^9-39]]).
  - **Vorher (Paket A ohne Runde J):** HP-Verlust-Faktor auf allen Stufen
    70 %, Abbau-Faktor 60 / 90 / 115 %; bestätigt mit mehr Leben und anderen
    Seeds 5 / 27 / 44 % Tod für „normal“, Pflege 32 / 42 / 50 min am Tag.
  - **Folge:** Auf Normal sinken die Werte 20 % langsamer als die
    Konzeptwerte, z. B. Satt −1 je 6,25 statt 5 min.
  - **Festgeschrieben:** als Standard eingetragen, die Hashes neu
    eingefroren (S10, S12).
- **Fortschritt und Todesursache:** Ein Engel-Zähler (Sterne im
  Nachtfenster, wenige Bytes) überlebt das Leben des Tiers; das ist eine
  bewusste Ausnahme zu Säule 5 ([[konzept_spiel_leben#Enden]]). Jeder
  Stufenwechsel wird eine „Entwicklung des Tiers“ (kurze Verwandlungs-Animation). Das Tot-Bild zeigt ein
  Ursachen-Symbol (Hunger, Schmutz, Langeweile, Krankheit); der Kern
  liefert dazu die Todesursache.
- **Aus-Zeit:** Satt und Spaß sinken bei ausgeschaltetem Gerät höchstens
  bis 20; nach dem Einschalten gibt es 30 min Schonfrist ohne HP-Verlust.
- **Getrennter Zufall:** Das Tier (in der `GameSession`) und das Sim-Kind
  haben je einen eigenen Zufallsstrom. Der „spekulative Lockstep“ mit
  `draw`, `stop=rng` und `set rng` entfällt, Protokoll und Test-Kind werden
  einfacher; die Hashes werden dabei einmal neu eingefroren ([[plan_core]]
  CO1, vor dem HIL-Test F15).
- **Fachtests getrennt vom Build:** Sie laufen weiter nur mit
  `bz run //tools/sim:test`; das Test-Kommando `bz build //...` führt sie
  nicht aus (keine Stempel-Regel in Bazel).

## Tasks im Detail

### S8 Häufchen-Grenze und Hygiene-Abbau

- **Ziel:** Obergrenze und Abbau je Häufchen in `src/core/game`:
  Obergrenze als Schema-Parameter (Standard 3), die Listengröße
  (`game::kMaxPoops`, ersetzt `TAMA_MAX_POOPS`) auf Gerät und PC fest und
  gleich, Exit-Code 3 (Überlauf) entfällt;
  `haeufchen_kosten` wird durch den Abbau je Häufchen und Stunde ersetzt,
  `sauber` Standard 0; `sim-config.yml` und Schema nachziehen.
- **Abnahme:** Test mit vernachlässigtem Tier: nie mehr als 3 liegen, die
  Hygiene sinkt mit jedem liegenden Häufchen schneller; Sauber machen ändert
  die Hygiene nicht; neue Hashes eingefroren.

### S9 Regeln aus Runde G als Regler

- **Ziel:** Die Regeln aus „Entschiedene Regeln und Werte“ werden als
  Schema-Parameter in `src/core/game` und im Kind-Modell umgesetzt;
  `dr-analyst` rechnet die Varianten:
  - Zonen-Strafe für Satt, Spaß und Hygiene, Erholung bei mittlerer Zone
  - Medizin-Modus
  - Nacht-Häufchen-Grenze
  - Toleranz-Uhr und Schmutz in der Schonzeit
  - Spaß-Abbau in der Schonzeit
  - Aktion „Licht an“ im Kern, Morgen-Licht und Kontroll-Blick im Kind-Modell
  - Mindestdauer der Betreuung, Modus „sinkt langsam“
  - ruhiges Spiel unter der HP-Grenze
- **Abnahme:** Mit den Werten vor dem Balancing sind die Hashes unverändert.
  Jede neue Regel hat einen Fachtest. Das Konsolen-Protokoll kennt „Licht an“.

### S10 Paket A als Standard

Die Werte von Paket A werden Standard in Schema und `sim-config.yml`, „Licht
aus“ gilt bis Taghell; alte Kennzahlen halten Tests mit `setPreBalancing`.
Abnahme: Hashes der Standardwerte neu eingefroren.

### S11 Regeln aus Runde J im Kern

- **Ziel:** Betreuung kostet Spaß (`betreuung.spass_min` 0, Höchstdauer 10 h),
  Langeweile ruht bei Müdigkeit (`hp.langeweile_muede_pause`), Medizin-Ablehnung
  mit Grund (`hp.medizin_ablehnen`, Konsole `medizin_grund`, Zustandsbit 26),
  Nacht-Wecken durch Medizin und Wieder-Einschlafen
  (`schlaf.nacht_medizin_weckt`, `wieder_einschlafen_aus`/`_an`), Schutz der
  unruhigen Nacht im Nickerchen (`schlaf.unruhig_nickerchen`); der Heil-Buff
  wirkt genau `hp.medizin_dauer` Minuten (Fehler, der 59 statt 60 Minuten
  wirken ließ, behoben); das Kind-Modell pflegt das gezeigte Bedürfnis, wenn
  das Tier die Medizin ablehnt.
- **Abnahme:** Fachtest je Regel in `test_regler.cpp` und `test_console.cpp`,
  die Hashes der Standardwerte neu eingefroren.

### S12 Werte aus Runde K als Standard

- **Ziel:** HP-Verlust/Abbau Normal 70/80, Schwer 85/120, Ultra 85/165,
  Krankheit 100; Jugend Hunger 130 %, Spieltrieb 150 %; als Standard in Schema
  und `sim-config.yml`. Das Schultag-Ziel auf Normal ist als Zahl gefasst (s.
  oben).
- **Abnahme:** Bestätigung mit neuen Leben je Stufe und mit dem Schultag-Szenario
  aus echten Morgenständen ([[research_spiel_balancing#^9-39]]).
