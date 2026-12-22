---
type: plan
topic: spiel
status: aktiv
---

# Entwurf: PoC 6 – Spielstand, Aus-Zeit, Start, Schwierigkeit und Reset

> **Entwurf.** Einzige Stelle, an der während der Planung geschrieben wird.
> Zeigt den aktuellen Stand der Idee (überschreiben, nicht anhängen) und wird
> bei `/feature-finish` aufgelöst.
> Branch `feature/poc6_savegame_start` · Basis `1458534`

## Ziel / Problem

Nach PoC 5 ist das Tier mit den drei Tasten vollständig pflegbar, aber nur,
solange das Gerät läuft: Jeder Neustart, jedes Ausschalten und jeder Flash
startet bei der Ei-Auswahl neu. Auch der Rahmen eines Lebens fehlt noch: Es gibt
kein verstecktes Menü für den Schwierigkeitsgrad,
und der Reset ist ein Platzhalter (L+R 5 s, nur am Lebensende).

PoC 6 macht das Gerät alltagstauglich; umgesetzt in einem Zug (AF15), der
Plan gliedert sich in zwei Teile:

- **6a Spielstand und Aus-Zeit:** Das laufende Leben wird im Flash gesichert,
  beim Einschalten geladen, und die Zeit, in der das Gerät aus war, wird nach
  den Schutzregeln aus [[konzept_spiel_tag#Wenn das Gerät aus ist]]
  nachgerechnet (Bedürfnisse sinken gebremst, kein Altern, keine Müdigkeit,
  keine HP-Änderung, Schonfrist danach, Betreuung endet nach echter Uhr).
- **6b Schwierigkeit, Reset:** das versteckte Grad-Menü am Eulen-Ei ([[konzept_spiel_bedienung#Schwierigkeitsgrad]]),
  der echte Reset ([[konzept_spiel_bedienung#Reset]]) im Zimmer, in der Engel-
  und der Geist-Szene.

Nicht Teil von PoC 6: Minispiele, Ereignis-Bilder, die Asset-Pipeline, das
persistente Ereignis-Log (F6).

## Lösungsskizze

### Befund (Ist-Stand)

- **Kern:** `tama::game::Pet` hält den ganzen Zustand des Tieres in Feldern
  (Werte, Modus, Stufe, Minute, Häufchen, Uhren, Betreuung, Mängel); die Regeln
  (`Rules`) entstehen aus Balancing und Grad neu (`compile`), der Zufall ist ein
  `Mulberry32` mit einem 32-bit-Zustand. Die Konsole (`tama::console::Console`)
  besitzt Leben, Regeln, Zufall, Seed, Startuhrzeit und Grad (`level_`). Eine
  Speicher- oder Lade-Schnittstelle gibt es nicht; die Felder sind privat.
- **Uhrzeit des Spiels** = Startuhrzeit + Spielminuten (Y3). Die Startuhrzeit
  kommt aus `APP_GAME_START_CLOCK` (PoC: 10:00; mit `-1` aus world_time), der
  Seed aus `APP_GAME_SEED` (PoC: 1; mit `-1` zufällig).
- **Aus-Zeit-Regeln:** weder im Kern noch im Simulator gebaut. „Kein Altern“
  heißt: Die Spielminute des Tieres (`minute_`, an der Stufen-Enden, Häufchen,
  Uhren und Betreuung hängen) darf in der Aus-Zeit nicht weiterlaufen, die
  Uhrzeit aber schon. Spielminute und Uhrzeit müssen dafür getrennt werden
  (Teil des Vorhabens „Spielkern auf dem Gerät“ in [[todo]]).
- **Speicher:** NVS-Partition (20 KB) ist da und initialisiert (`sys::init`,
  Namensräume `system`, `wlan`); die Partition `log` ist frei (F6).
- **Zeitquelle für die Aus-Dauer:** world_time aus RTC (DS3231) bzw. NTP
  ([[arch_worldtime]]); ohne beides ist die Zeit nach dem Einschalten unbekannt.
- **Screen-Maschine:** EggSelect ist der Start-Screen; Hold L+R (5 s,
  `kResetHoldMs`) setzt nur am Lebensende zurück. Ein Halten von M allein gibt
  es nicht; ein Einzeldruck zählt beim Loslassen, auch nach langem Halten.
- **Hardware:** kein Summer/Piezo – der Piepton des Resets fehlt.

### Skizze 6a

1. **Spielstand-Format im Kern** (`src/core/save` oder in `game`/`console`):
   `Pet::save(SaveData&)`/`Pet::load(...)` bzw. ein Schnappschuss aller Felder
   in eine feste Struktur mit Formatversion und Prüfsumme; dazu aus der Konsole
   Seed, Startuhrzeit, Grad, Zufallszustand, Lebenszähler. Regeln werden beim
   Laden aus Balancing und Grad neu kompiliert. PC-Test: speichern → laden →
   weiterrechnen ist bitgleich zum Durchlaufen.
2. **Uhrzeit-Versatz:** Der Kern rechnet die Uhrzeit als Startuhrzeit +
   Spielminute + Versatz; die Aus-Zeit erhöht nur den Versatz.
3. **Eine Nachrechen-Funktion im Kern** für alles, was die Firmware an Zeit
   nachreicht (Minuten-Takt, Light Sleep, Aus-Zeit; Arbeitsname
   `Console::catchUp(minutes, powered)`, heute `advance(minutes)`). Gerät an:
   intern Minute für Minute (Zufall, bitgleich zum Simulator). Gerät aus:
   intern in Blöcken bis 60 min, ein Block endet an jeder Phasengrenze
   (Beginn/Ende der Schonzeit, Ende der Betreuung nach der Höchstdauer, Satt
   bzw. Spaß erreichen 20), mit den Schutzregeln. Die Firmware kennt keine
   Phasen. Die Konsole bekommt `time off <dauer>`, damit Simulator und Tests
   die Aus-Zeit nachrechnen.
4. **Entwicklung vormerken** (AF14): Merker im Spielstand, die Verwandlung
   läuft beim nächsten Blick auf das helle Zimmer (`src/gameplay.cpp`,
   `src/app.cpp` `settleImage()`).
5. **Firmware:** Spielstand in einem eigenen NVS-Namensraum (`game`), mit
   world_time-Zeitstempel; schreiben vor dem Light Sleep, nach jeder
   Aktion, bei Lebensstart, Stufenwechsel und Lebensende; beim Boot laden, Aus-Dauer aus world_time bestimmen, nachrechnen,
   ins Zimmer (bzw. Betreuungs-, Engel-, Geist-Szene).

### Skizze 6b

1. **Ohne Spielstand** (nach dem Boot und nach dem Reset) startet das Spiel
   wie heute mit EggSelect; kein Screen „Neu“ (AF9).
2. **Grad-Ring:** an EggSelect auf dem Eulen-Ei L+R 5 s → Ring Leicht, Normal,
   Schwer, Ultra, Zurück (ohne Griff Normal); M auf einem Grad übernimmt ihn,
   M auf Zurück lässt ihn; beides führt zum Eulen-Ei. Das Symbol des Grads
   steht klein rechts unten in der Ei-Auswahl und in der Status-Ansicht.
   Leicht hat Sonderregeln im Kern (Licht ohne Wirkung, keine Betreuung,
   HP-Sicherung bei 10, s. Entscheidungen AG2–AG6).
3. **Reset:** L+R 6 s, Bestätigungs-Bild, M 6 s (mit Fortschrittsbalken, AF11) → Leben und Spielstand gelöscht, EggSelect; im
   Zimmer (auch mit lebendem Tier), in der Engel- und Geist-Szene. Ersetzt den
   heutigen Hold L+R am Lebensende.
4. **Grad:** Das Leben trägt seinen Grad im Spielstand; der zuletzt gewählte
   Grad steht zusätzlich in einem eigenen NVS-Eintrag und gilt nach dem Reset
   weiter (AH3). Kein Engel-Zähler in PoC 6 (AF13).
5. **Platzhalter und Grafik-Bestellungen:** vier Grad-Symbole (groß im Ring,
   klein in Ei-Auswahl und Status-Ansicht), Reset-Bestätigung samt
   Fortschrittsbalken; Platzhalter aus LUXEL-Elementen in `src/visu`, bis der
   Grafik-Entwickler liefert.

### Verworfen

- **Replay statt Schnappschuss** (Seed + Liste aller Aktionen nachrechnen):
  Die Liste wächst über ein Leben unbegrenzt, das Nachrechnen eines ganzen
  Lebens beim Boot dauert.

## Entscheidungen (vorläufig)

- **PoC 6 = Spielstand mit Aus-Zeit plus Start, Schwierigkeit und Reset** –
  Wahl des Nutzers („Beides zusammen“) aus vier Kandidaten (Spielstand, Start/
  Grad/Reset, beides, erstes Minispiel).
- **Ein Branch `feature/poc6_savegame_start`, ein Entwurf** – Vorgabe des
  Nutzers.
- **Der Spielstand ist ein Schnappschuss** aller Felder von `Pet` und Konsole
  (Seed, Grad, Zufallszustand, Startuhrzeit, Lebenszähler) in einer festen
  Struktur mit Formatversion (AF1) – Empfehlung übernommen: feste Größe von
  wenigen hundert Byte, sofort geladen, kein Wachstum über das Leben; ein
  PC-Test sichert, dass speichern/laden/weiterrechnen bitgleich zum
  Durchrechnen ist.
- **Gespeichert wird vor dem Light Sleep (Display aus) und nach jeder Aktion**
  (AF2) – Entscheidung des Nutzers statt der Empfehlung (jede Spielminute):
  so wenig Schreibvorgänge wie möglich. Folge: Wird das Gerät bei Display an
  ausgeschaltet, gilt die Zeit seit dem letzten Speichern als Aus-Zeit (mit
  den Schutzregeln gerechnet, nicht verloren); die Minuten-Schritte dieser
  Spanne werden nicht wiederholt.
- **Uhrzeit des Spiels = Startuhrzeit + Spielminuten + Versatz; die Aus-Zeit
  erhöht nur den Versatz, die Spielminute (Alter, Uhren des Tieres) steht**
  (AF3) – Empfehlung übernommen: Bei Faktor 1 läuft die Uhrzeit im Takt der
  Ortszeit weiter (mit fester Startuhrzeit nicht auf ihr, AF12), der Zeitraffer (`time speed`, `time warp`) bleibt für Tests; Y3
  gilt weiter.
- **Aus-Dauer = world_time beim Einschalten minus Zeitstempel im Spielstand;
  unbekannte oder zurücklaufende Zeit zählt als 0 (Warnung im Log)** (AF4) –
  Empfehlung übernommen: Das Tier wird nie bestraft, wenn die Uhr fehlt; mit
  RTC ist der Fall selten. Kein Warten auf NTP, keine Beschränkung auf die RTC.
- **Die Aus-Zeit zählt in echten Minuten; der Zeitraffer-Faktor steht nicht im
  Spielstand und ist nach dem Boot 1** (AF5) – Empfehlung übernommen: Der
  Zeitraffer ist ein Test-Werkzeug für das laufende Gerät; eine Aus-Zeit lässt
  sich mit `time off <dauer>` gezielt nachstellen.
- **Eine Nachrechen-Funktion im Kern für Minuten-Takt, Light Sleep und
  Aus-Zeit; die Aus-Zeit rechnet sie in Blöcken bis 60 min, die an
  Phasengrenzen enden, das eingeschaltete Gerät weiter Minute für Minute**
  (AF6) – Vorschlag des Nutzers statt der Empfehlung (Aus-Zeit Minute für
  Minute): Die Nachrechnung kennt die Phasen (Tag, Schonzeit, Betreuung), der
  Rest des Systems muss sich nicht damit befassen. Phasengrenzen: Beginn und
  Ende der Schonzeit, Ende der Betreuung nach der Höchstdauer, Satt bzw. Spaß
  erreichen 20. Bei eingeschaltetem Gerät bleibt es intern bei
  Minuten-Schritten (Zufall je Minute, Bitgleichheit mit Simulator und
  Balancing). Die Aus-Regeln haben keine Parameter in `params.json` (feste
  Werte: 20, 30 min Schonfrist).
- **Neue Stufe Easy (Anzeige „Leicht“, Annahme), unter Normal** – Vorgabe des
  Nutzers: Das Licht spielt keine Rolle (das Tier schläft trotzdem und
  ignoriert die Lampe ganz); Betreuung gibt es nicht, das Tier ist immer
  verfügbar; HP fällt nicht unter 10, das Tier kann also nicht zum Geist
  werden. Einzige Ausnahme: Wurde über 2 Tage keine Aktion gemacht und sind
  alle Werte ≤ 10 %, entfällt diese HP-Sicherung, und das Tier kann doch zum
  Geist werden. Einzelheiten: AG1–AG6 (unten).
- **Häufchen in der Aus-Zeit: so viele, wie die Häufchen-Uhr in der Aus-Zeit
  rechnerisch abgelaufen wäre, bis zur Grenze `hygiene.haeufchen_max`** (AF7)
  – Entscheidung des Nutzers statt der Empfehlung (höchstens eins): Die
  Häufchen sind die Folge der vergangenen Zeit wie Satt und Hygiene. Die
  Häufchen-Uhr läuft dafür in der Aus-Zeit mit, nach denselben Regeln wie im
  Minuten-Schritt (gewürfelte Abstände, Mahlzeit-Bedingung); die übrigen Uhren
  des Tieres stehen. Ein Häufchen-Zeitpunkt ist zugleich eine Blockgrenze
  (AF6).
- **Jeder Boot mit gültigem Spielstand zählt als Einschalten (Ausschalten,
  Reset-Taste, Absturz, Flash); passt die Formatversion nicht, wird der
  Spielstand mit Warnung verworfen, das Spiel beginnt mit der Ei-Auswahl**
  (AF8) – Empfehlung
  übernommen: Ein Absturz dauert Sekunden, ein Sonderweg bringt nichts.
- **Kein Start-Screen „Neu“: ohne Spielstand (nach dem Boot und nach dem
  Reset) beginnt das Spiel direkt mit der Ei-Auswahl** (AF9) – Entscheidung des
  Nutzers statt der Empfehlung (eigener Screen wie im Konzept): ein Screen und
  eine Grafik-Bestellung weniger. Das Konzept ([[konzept_spiel_bedienung#Start und Ei-Auswahl]])
  wird beim Abschluss angepasst.
- **Der am Eulen-Ei gewählte Grad gilt für jedes Ei, das danach gewählt wird;
  die Ei-Auswahl zeigt ihn als kleines Symbol** (AF10) – Grad: Empfehlung
  übernommen (das Eulen-Ei ist nur das Versteck, das Konzept nennt den Grad
  unabhängig von der Art). Anzeige: Entscheidung des Nutzers statt der
  Empfehlung (nur Log): Das Kind sieht, was eingestellt ist; das Symbol je Grad
  ist eine Grafik-Bestellung (bis dahin Platzhalter aus LUXEL-Elementen).
- **Reset ohne Summer: L+R 6 s halten → Bestätigungs-Bild „Reset?“ statt
  Piepton; dann innerhalb von 10 s M 6 s halten → Leben und Spielstand
  gelöscht, Ei-Auswahl; M zu früh losgelassen oder 10 s nichts → zurück, nichts
  passiert; ein Fortschrittsbalken zeigt beide Halte-Phasen** (AF11) –
  Entscheidung des Nutzers statt der Empfehlung (ohne Anzeige während des
  Haltens): Das Kind bzw. die Eltern sehen, dass das Halten wirkt. Der Balken
  erscheint erst nach einer kurzen Zeit des Haltens (Annahme: 1 s), damit ein
  normaler Griff nichts zeigt. Nach langem Halten zählt M beim Loslassen nicht
  als Einzeldruck; L+R 6 s ersetzt das heutige L+R 5 s am Lebensende, am
  Eulen-Ei bleibt L+R 5 s für das Grad-Menü. Bestätigungs-Bild und Balken sind
  Grafik-Bestellungen (bis dahin Platzhalter).
- **Seed und Startuhrzeit eines neuen Lebens bleiben in PoC 6 fest (Seed 1,
  10:00; `APP_GAME_SEED`, `APP_GAME_START_CLOCK`) und stehen im Spielstand**
  (AF12) – Entscheidung des Nutzers statt der Empfehlung (zufällig, Ortszeit):
  reproduzierbar ohne Konsole, die Gerätetests von PoC 4/5 bleiben
  unverändert. Folge: Die Uhrzeit des Spiels läuft zwar mit der Aus-Zeit weiter
  (AF3), passt aber nicht zur echten Tageszeit; die Umstellung über die beiden
  Defines (`-1`) bleibt möglich.
- **Kein Engel-Zähler in PoC 6; Zähler und Sterne im Nachtfenster kommen
  zusammen mit der Grafik** (AF13) – Entscheidung des Nutzers statt der
  Empfehlung (jetzt zählen): PoC 6 bleibt kleiner. Folge: Engel aus der Zeit
  davor zählen nicht. Beim Abschluss eine Zeile nach [[todo]].
- **Die Entwicklung bleibt vorgemerkt, bis das Kind hinschaut** (AF14) –
  Entscheidung des Nutzers statt der Empfehlung (später): Ein Merker
  „Entwicklung offen“ steht im Spielstand (über Ausschalten und Neustart
  hinweg); die Verwandlung läuft genau einmal, sobald das Display an und das
  Zimmer zu sehen und hell ist (Lampe an oder Tageslicht,
  [[konzept_spiel_leben#Enden]]); bis dahin zeigt das Zimmer schon die neue
  Stufe nicht, sondern die alte (Annahme), die Regeln gelten ab dem
  Stufenwechsel; dasselbe gilt für den Schlupf (Annahme). Ein schlafendes
  Tier weckt sie nicht. Löst die todo-Frage
  „Entwicklung vormerken“ (beim Abschluss streichen).
- **PoC 6 wird in einem Zug umgesetzt, mit einem Gerätetest am Ende; 6a und
  6b gliedern nur den Plan** (AF15) – Entscheidung des Nutzers statt der
  Empfehlung (zwei Teilschritte mit je einem Gerätetest).
- **Leicht steht im versteckten Ring Leicht, Normal, Schwer, Ultra; ohne Griff
  gilt weiter Normal** (AG1) – Empfehlung übernommen: ändert das Konzept am
  wenigsten, die Balancing-Ziele gelten weiter für Normal; Leicht ist das
  Angebot für kleine Kinder, das Eltern einstellen.
- **Leicht rechnet mit den Faktoren von Normal (Abbau, HP-Verlust,
  Krankheit); es unterscheidet sich nur durch die Sonderregeln** (AG2) –
  Empfehlung übernommen: Die Sonderregeln machen Leicht schon deutlich
  leichter; eigene Faktoren lassen sich später mit dem Balancing-Simulator
  nachziehen.
- **Licht auf Leicht ist Deko: Einschlafen und Aufwachen nur nach der Uhrzeit
  (Schonzeit bzw. Taghell); R schaltet die Lampe weiter, sie wirkt nicht auf
  Schlaf, Aufwachen und unruhige Nacht** (AG3) – Empfehlung übernommen: Das
  Kind darf weiter Licht machen, ohne Folgen. Folge: Weil die unruhige Nacht
  nur durch ein vergessenes Licht entsteht ([[konzept_spiel_tag#Unruhige Nacht]]),
  gibt es sie auf Leicht nicht; das Tier schläft in der Schonzeit immer.
- **Keine Betreuung auf Leicht: Der Eintrag „Betreuung“ fehlt im Aktionsmenü
  (sechs Einträge), die Konsole lehnt `act abgabe` auf Leicht ab** (AG4) –
  Empfehlung übernommen: Was es nicht gibt, soll das Kind nicht sehen; die
  Konsole folgt denselben Regeln (neuer Ablehnungsgrund im Kern).
- **HP-Sicherung auf Leicht: HP fällt nicht unter 10; sie entfällt, solange
  seit 2880 Spielminuten bei eingeschaltetem Gerät keine Pflege war (Füttern,
  Kuchen, Spielen, Sauber machen, Baden, Medizin; Blick und Licht zählen nicht)
  und Satt, Fitness, Spaß und Hygiene alle ≤ 10 sind; die nächste Pflege setzt
  sie wieder ein** (AG5) – Empfehlung übernommen: In der Aus-Zeit ändert sich
  HP ohnehin nicht, sie zählt daher nicht zu den 2 Tagen; ein Blick ohne Pflege
  rettet das Tier nicht. HP gehört nicht zu „alle Werte“.
- **Leicht steht im Spielkern samt Simulator (bitgleich); 10 HP, 2 Tage und
  10 % sind Parameter in `params.json` (`schwierigkeit.leicht.*`)** (AG6) –
  Empfehlung übernommen: Der Kern ist für Firmware und Simulator derselbe; als
  Parameter lassen sich die Werte mit dem Balancing-Simulator prüfen. Leicht
  braucht in `compile` eine eigene Stufennummer (heute 0–2, „3 = Alle“ im
  Simulator).
- **Grad-Ring mit fünf Einträgen Leicht, Normal, Schwer, Ultra, Zurück; je
  Grad ein Symbol, das im Ring groß, in der Ei-Auswahl und in der
  Status-Ansicht klein rechts unten steht, immer (auch für Normal)** (AH2) –
  Vorgabe des Nutzers: Für das Kind unwichtig, für Eltern und Entwickler
  sichtbar, was gilt; beantwortet AH2 statt der Empfehlung (nur, wenn nicht
  Normal). „Zurück“ führt ohne Änderung zum Eulen-Ei. Bis zur Lieferung des
  Grafik-Entwicklers zeigen Platzhalter aus LUXEL-Elementen die Symbole
  (gebaut in `src/visu` wie die Platzhalter aus PoC 1, 2 und 4; LUXEL
  unverändert). Annahmen: Der Ring öffnet auf dem gerade gültigen Grad; „Zurück“
  nutzt das vorhandene Icon `MENU_BACK`.
- **Zusätzliche Speicherpunkte: Lebensstart, Reset (löscht), Stufenwechsel
  und Lebensende (Geist, Engel)** (AH1) – Empfehlung übernommen: wenige
  Schreibvorgänge je Leben; Lebensende und Stufenwechsel lassen sich durch
  Strom ziehen nicht mehr umkehren, der Lebensstart übersteht einen Neustart.
  Restrisiko: HP-Verlust zwischen zwei Aktionen bei Display an.
- **Der zuletzt gewählte Grad bleibt über den Reset hinweg; er steht in einem
  eigenen NVS-Eintrag (nicht im Spielstand des Lebens)** (AH3) – Entscheidung
  des Nutzers statt der Empfehlung (wieder Normal): Eltern stellen Leicht nur
  einmal ein. Das Konzept bekommt damit eine zweite Ausnahme von „jedes Leben
  steht für sich“ (neben dem Engel-Zähler). Ohne Eintrag (erstes Leben) gilt
  Normal; das Leben übernimmt den Grad beim Lebensstart in seinen Spielstand.
- **Schlaf und Fitness nach der Aus-Zeit: Die Lampe geht in der Aus-Zeit um
  Taghell von selbst an; liegt das Einschalten außerhalb der Schonzeit, ist das
  Tier wach (Nachtschlaf und Nickerchen enden), in der Schonzeit schläft es
  weiter; hat es beim Ausschalten geschlafen, erholt sich die Fitness in den
  Schonzeit-Blöcken wie im Nachtschlaf (`schlaf.fitness_nacht`), Tagstunden
  kosten keine Fitness** (AH4) – Empfehlung übernommen nach durchgerechnetem
  Szenario (abends schlafend aus, mittags an: wach, Fitness 100 statt 62 bei
  eingeschaltetem Gerät): Ausschalten bestraft nicht, das Konzept („Keine
  Müdigkeit“) bleibt; mit Satt und Spaß bei 20 hat das Kind sofort zu tun.

## Offene Fragen

(keine)

## Erkenntnisse

- **Zeitquelle am Testgerät:** world_time kommt aus der RTC (`tq=rtc` in den
  `alive`-Zeilen); `timekeeping::init()` läuft im Boot vor
  `gameplay::init()`. Die Aus-Dauer ist beim Laden also bekannt.

- **Umsetzung und Gerätetest:** Alle Tasks gebaut; Build, `tools/fw:test`,
  `tools/sim:test` und die Simulator-Skripte grün. Am Gerät bestehen
  `test-poc6.ps1` (inkl. echter Aus-Zeit: 160 s gewartet → `off=2`),
  `test-poc5.ps1`, `test-poc4.ps1` und `test-poc3.ps1`; keine Warnungen im Log.
  `test-poc3` erwartete das Hunger-Bild noch erst eine Minute nach `set satt`,
  das Bild folgt aber seit PoC 4 sofort den Werten: Erwartung angepasst. Am Gerät halten
  die Skripte L+R bzw. M etwas länger als die Schwelle (5,2 s, 6,2 s).
- **Festlegungen der Umsetzung:** Display aus während der Reset-Bestätigung
  bricht den Reset ab; die 10-s-Frist zählt nicht, solange M schon gehalten
  wird; nach dem Halten von M wird der Druck beim Loslassen geschluckt
  (`buttons::swallowPress()`); `reboot` speichert vorher, Gerätetests starten
  mit `save erase` und Hardware-Reset; Stufe Leicht hat die Kern-Nummer 4 und
  ist im Batch-Simulator (`pflege_sim.html`) noch nicht wählbar.
- **Offen:** der Node-Test von `pflege_sim` prüft den
  handgeschriebenen `leicht:`-Block in `sim-config.yml` nicht (kein Node im
  Projekt).

### Review gegen Architektur und Konzept

- **R1 Schlupfloch Strom ziehen** (AF2): Ereignisse bei Display an ohne
  Aktion sind nicht gesichert; ein Neustart rechnet die Spanne mit den
  Aus-Regeln neu (kein HP-Verlust, kein Tod). Entschieden (AH1):
  Speichern auch bei Lebensstart, Stufenwechsel und Lebensende.
- **R2 Uhrzeit im Kern:** `Pet::tick()` rechnet `abs = startMin_ + i`; davon
  hängen Tageswechsel (`alUsed_`), Schonzeit, Taghell, Krankheits-Takt
  (`abs % krankInt`) ab. Der Versatz (AF3) geht in `abs` ein; dadurch
  verschiebt sich der Krankheits-Takt nach einer Aus-Zeit (gewollt: er hängt an
  der Uhrzeit).
- **R3 Schnappschuss:** `Pet` hält Zeiger auf `Rules` und den Zufall; der
  Schnappschuss nimmt sie nicht auf, sondern hängt sie beim Laden neu an.
  Die Felder werden einzeln in eine Struktur geschrieben (kein `memcpy` der
  Klasse); ein Test bricht, wenn `Pet` ein Feld bekommt, das der Schnappschuss
  nicht kennt (Größen-Prüfung), damit die Formatversion mitgezogen wird.
  Balancing-Werte, die per Konsole (`set`) geändert wurden, stehen nicht im
  Spielstand; nach dem Laden gelten die eingebauten Werte (Annahme).
- **R4 Betreuung in der Aus-Zeit:** In der Betreuung gelten ihre eigenen Regeln
  (Untergrenzen bzw. „sinkt langsam“), nicht die Aus-Regeln; die Spanne bis zur
  Höchstdauer zählt in echter Zeit (Abgabe-Zeitpunkt wird um die Aus-Minuten
  vorverlegt), danach Aus-Regeln. Ei in der Aus-Zeit: nur Uhrzeit und Lampe.
- **R5 Speicherort:** NVS-Zugriffe nur in `src/hal` (Regel: IDF nur in der
  HAL); der PC-Simulator `tamasim` braucht dafür eine Ersatz-Implementierung
  (Datei, damit ein Neustart des Simulators den Spielstand findet).
- **R6 Grad-Symbol vs. verstecktes Menü** (Konzept: kein sichtbarer Eintrag):
  entschieden (AH2), das Konzept bekommt beim Abschluss das Symbol. **Grad nach dem Reset** im Konzept nicht geregelt: entschieden (AH3), er bleibt erhalten; das Konzept bekommt die zweite Ausnahme.
- **R7 Reset-Erkennung:** `input::HoldDetector` meldet nur das Ende des
  Haltens; für den Fortschrittsbalken braucht er die bisherige Haltezeit.
  `input::SinglePress` zählt M auch nach 6 s Halten beim Loslassen als
  Einzeldruck; das muss für den Reset unterdrückt werden (Grenze für einen
  Einzeldruck oder Schlucken nach dem Halten). Grad-Ring (L+R 5 s, nur
  EggSelect) und Reset (L+R 6 s, nur Zimmer) liegen in verschiedenen Screens,
  zwei Halte-Erkenner mit eigener Zeit.
- **R8 Leicht im Minuten-Schritt:** Einschlafen ohne Lampe heißt: in der
  Schonzeit nach `schlaf.einschlafen` Minuten seit ihrem Beginn; Aufwachen nach
  Fitness und Taghell statt `lightOnMin_`. Für „2 Tage ohne Pflege“ reicht
  `lastAct_` nicht (wird auch beim Schlupf und bei der Rückkehr aus der
  Betreuung gesetzt); ein eigenes Feld „letzte Pflege“.
- **R9 Schlaf nach der Aus-Zeit** im Konzept nicht geregelt (Fitness steht,
  Lampe ist Zimmer-Zustand): entschieden (AH4).
- **R10 Konzept-Abgleich, ohne Befund:** Reset nur im Zimmer, in Engel- und
  Geist-Szene; Grad gilt für das ganze Leben; Aus-Regeln (kein Ende, kein HP,
  kein Altern, keine Müdigkeit, Uhren pausieren, Betreuung nach echter Uhr,
  Schonfrist 30 min) sind in Task 2 vollständig abgebildet. Abweichungen vom
  Konzept, die beim Abschluss ins Konzept gehen: kein „Neu“ (AF9),
  Bestätigungs-Bild statt Piepton (AF11), Häufchen bis zur Grenze (AF7),
  Stufe Leicht (Vorgabe, AG1–AG6), Engel-Zähler später (AF13).
- Grafik-Lieferung ist da und ersetzt alle Platzhalter, ohne Änderung am Core:
  Grad-Medaillons mit 1–4 Punkten (Keimling, Pfote, Flamme, Krone; groß im Ring,
  24 px rechts unten) und der Reset-Screen mit den Tasten L, M, R (die zu
  haltenden leuchten), Hinweis, Balken (beim Warten auf M ohne Prozentzahl) und
  Abbruch-Zeile. `visu::Screen::New` ist entfallen. Für [[spec_visu]] und
  [[arch_visu]] beim Abschluss.

## Doku-Impact

- [[konzept_spiel_tag]] (Wenn das Gerät aus ist: Häufchen bis zur Grenze,
  unbekannte Zeit, echte Minuten; Leicht: Licht ohne Wirkung, keine
  Betreuung, keine unruhige Nacht), [[konzept_spiel_bedienung]] (kein
  „Neu“, Grad-Ring mit fünf Einträgen und Grad-Symbol in Ei-Auswahl und
  Status-Ansicht, Reset mit Bestätigungs-Bild und
  Fortschrittsbalken statt Piepton, Aktionsmenü auf Leicht), [[konzept_spiel]]
  (Anspruch und Schwierigkeit: Stufe Leicht), [[konzept_spiel_leben]]
  (Entwicklung vormerken, HP-Sicherung auf Leicht, Grad überlebt den Reset), [[konzept_spiel_werte]]
  (Parameter `schwierigkeit.leicht.*`), [[konzept_spiel_grafik]] (neue
  Bilder).
- [[spec_state_machine]], [[spec_state_machine_screens]] (Grad-Ring,
  Reset-Ablauf, Halte-Ereignisse, Aktionsmenü auf Leicht).
- [[spec_visu]], [[arch_visu]] (Grad-Symbole groß und klein, Grad-Ring,
  Reset-Bestätigung mit Fortschrittsbalken, Platzhalter).
- [[arch_firmware]], [[arch_spielablauf]] (Spielstand, Boot-Ablauf,
  Aus-Zeit, Nachrechen-Funktion), [[arch_worldtime]] (Nutzung für die
  Aus-Dauer).
- Simulator: [[spec_sim]], [[arch_sim_konsole]], `PROTOCOL.md` (`time off`,
  Stufe Leicht, ggf. `save`/`load`), [[spec_pflege_sim]] (Leicht).
- [[howto_build_flash_spielablauf]], [[howto_pcsim]] (neue Abläufe und Tests).
- [[todo]]: Vorhaben „Spielkern“ und „Firmware-Architektur, Rest“ (F5)
  kürzen; Frage „Entwicklung vormerken“ streichen; Zeile Engel-Zähler;
  Bestellungen an den Grafik-Entwickler.
- [[decisions]]: Zeilen zu PoC 6 und den Fragerunden AF und AG.

## Tasks

Ein Umsetzungslauf (AF15). Tasks 1–5 sind Teil 6a, 6–8 Teil 6b, 9–11 gemeinsam.
`libs/LUXEL` bleibt unberührt. Die neuen Bilder (Grad-Symbole, Grad-Ring,
Reset-Bestätigung mit Fortschrittsbalken) entstehen zuerst als Platzhalter aus
LUXEL-Elementen in `src/visu` (Task 6) und sind Bestellungen an den
Grafik-Entwickler (Task 11).

1. **Kern, Schnappschuss** (`src/core/game`, `src/core/console`): Struktur
   `SaveData` mit Formatversion und Prüfsumme; `Pet::snapshot()/restore()`
   feldweise (ohne Zeiger, R3; inkl. Uhrzeit-Versatz, Merker „Entwicklung
   offen“, „letzte Pflege“), `Console::save()/restore()` (Seed, Startuhrzeit,
   Grad, Zufallszustand, Lebenszähler; Regeln beim Laden neu kompiliert).
   Größen-Prüfung im Test. PC-Test: speichern, laden, weiterrechnen ist
   bitgleich zum Durchrechnen (`tools/sim:test`).
2. **Kern, Nachrechnen** (`src/core/game`, `src/core/console`): eine Funktion
   `Console::catchUp(minutes, powered)` (ersetzt `advance`); an: Minuten-Schritte
   wie heute; aus: Blöcke bis 60 min mit Grenzen an Schonzeit, Taghell,
   Betreuungs-Ende, Boden 20 und Häufchen-Zeitpunkt; Satt, Hygiene (mit Schmutz
   je Häufchen), Spaß sinken mit Tages- bzw. Schonzeit-Rate, Satt und Spaß nicht
   unter 20; HP, Fitness, Alter und Uhren des Tieres stehen; keine
   Zufallskrankheit; Häufchen bis zur Grenze; Betreuung nach R4; Versatz der
   Uhrzeit (R2); Lampe an um Taghell, beim Einschalten außerhalb der
   Schonzeit wach, Fitness-Erholung in Schonzeit-Blöcken bei schlafendem Tier
   (AH4); danach 30 min Schonfrist ohne
   HP-Verlust (Feld im Spielstand). Konsole `time off <dauer>` und Ereignis
   `#evt … aus …` mit Zusammenfassung; `PROTOCOL.md`; Tests in `tools/sim:test`
   (Tag, Nacht, über Mitternacht, Betreuung über die Höchstdauer, Ei, Boden 20,
   Häufchen-Grenze), Hashes der bisherigen Tests unverändert.
3. **Kern, Leicht** (`src/core/game`, `src/core/console`, `tools/sim`,
   `params.json`, `sim-config.yml`): eigene Stufennummer (R8, „Alle“ im
   Simulator beachten); Faktoren wie Normal; Schlaf ohne Lampe (R8); Abgabe
   abgelehnt (neuer Grund `Refusal::NoDaycare`); HP-Boden mit Ausnahme (Felder
   „letzte Pflege“, Parameter `schwierigkeit.leicht.*`, Namen vorläufig).
   Tests in `tools/sim:test`; Hashes von Normal, Schwer, Ultra unverändert.
4. **HAL und Firmware, Spielstand** (`src/hal` neues Modul Speicher bzw.
   Erweiterung von `src/hal/system`, PC-Fassung in `src/hal/pc` mit Datei;
   `src/gameplay.cpp`, `src/app.cpp`): NVS-Namensraum `game`, Blob mit
   world_time-Zeitstempel (UTC-Sekunden, 0 = unbekannt); speichern vor dem Light
   Sleep, nach jeder Aktion (Tasten und Konsole), bei Lebensstart,
  Stufenwechsel und Lebensende; der Reset löscht ihn;
   beim Boot laden (fremde Version: verwerfen, Warnung), Aus-Dauer (AF4,
   Warnung bei 0), `catchUp(…, powered=false)`, Faktor 1, Screen-Maschine auf
   Zimmer bzw. Betreuung (neuer Einstieg `ui::Machine::restore(species,
   inDaycare)`), Bild ohne Schlupf- oder Entwicklungs-Overlay außer nach Task 5.
   Log: `game: save …`, `game: load … off=… min`.
5. **Firmware, Entwicklung vormerken** (`src/app.cpp` `settleImage()`,
   `src/gameplay.cpp`): Schlupf und Entwicklung warten (Merker im Spielstand),
   bis Display an, Zimmer zu sehen und hell; dann genau einmal; bis dahin das
   Bild der alten Stufe.
6. **visu, Platzhalter** (`src/visu`, ohne `libs/LUXEL`): Bild-IDs der vier
   Grad-Symbole (`src/visu/image_id.h`, z. B. `DIFF_EASY` … `DIFF_ULTRA`, Namen
   vorläufig) in zwei Größen (Ring-Icon wie die Menü-Icons, klein für die Ecke);
   Platzhalter aus LUXEL-Elementen (Annahme: ein bis vier Balken bzw. Punkte
   je Grad); `visu::showMenu` für den Grad-Ring (Einträge + `MENU_BACK`);
   kleines Grad-Symbol rechts unten in Ei-Auswahl und Status-Ansicht
   (Schnittstelle z. B. `visu::setDifficulty(...)`); Reset-Bestätigung mit
   Fortschrittsbalken als Platzhalter. Schnittstelle in [[spec_visu]]-Form
   dokumentiert, damit der Grafik-Entwickler die Platzhalter ersetzen kann.
7. **Grad-Ring** (`src/core/ui`, `src/app.cpp`, `src/gameplay.cpp`): neuer
   Screen `DifficultyMenu` (Ring wie `ui::RingMenu`, fünf Einträge Leicht,
   Normal, Schwer, Ultra, Zurück); Einstieg aus EggSelect nur auf dem Eulen-Ei
   mit Hold L+R 5 s, öffnet auf dem gültigen Grad; L/R wandern, M auf einem Grad
   übernimmt ihn, M auf Zurück lässt ihn, beides → EggSelect auf dem Eulen-Ei;
   IdleTimeout → DisplayOff wie überall. Der Grad gilt für jedes danach
   gewählte Ei (`Console::begin` bekommt ihn), steht im Spielstand und wird
   in Ei-Auswahl und Status-Ansicht als Symbol gezeigt. Aktionsmenü auf Leicht
   ohne „Betreuung“ (sechs Einträge). Log `ui: difficulty <name>`. Tests in
   `tools/fw:test`.
8. **Reset** (`src/core/ui`, `src/core/input`, `src/app.cpp`,
   `src/gameplay.cpp`): im Zimmer (auch lebend, auch Engel/Geist) Hold L+R 6 s
   → Screen `ResetConfirm` → binnen 10 s Hold M 6 s → Leben und Spielstand
   gelöscht, der Grad bleibt (AH3), EggSelect; zu früh losgelassen bzw. 10 s → zurück
   ins Zimmer; Fortschritt ab 1 s Halten (R7: Halte-Erkenner mit Haltezeit,
   Einzeldruck nach langem Halten geschluckt); ersetzt L+R 5 s am Lebensende.
   Log-Zeilen der Phasen. Tests in `tools/fw:test`.
9. **Konsole und Simulator** (`tools/pcsim`, `tamasim`): `start stufe=leicht`,
   `time off`, Neustart mit Spielstand im Simulator (Datei).
10. **Tests und Skripte:** Simulator-Skript `poc6.txt` und Gerätetest
   `tools/ps/test-poc6.ps1` (Neustart über `reboot` mit Spielstand, Aus-Zeit
   per `time off` und per Reset mit gewarteter Echtzeit, Entwicklung vormerken,
   Grad-Ring mit allen fünf Einträgen, Grad-Symbol, Reset-Ablauf, Leicht-Regeln); `test-poc4/5` setzen den
   Spielstand vorher zurück und bleiben grün; `.\bz.ps1 build //...`,
   `//tools/fw:test`, `//tools/sim:test`.
11. **Bestellungen** (Zeilen in [[todo]], Grafik-Entwickler): vier
   Grad-Symbole (Ring-Icon und klein für die Ecke), Platz des kleinen Symbols in
   Ei-Auswahl und Status-Ansicht, Reset-Bestätigung mit Fortschrittsbalken.
