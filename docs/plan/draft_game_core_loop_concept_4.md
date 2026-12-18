---
type: plan
topic: spiel
status: aktiv
---

# Entwurf: Game-Core-Loop PoC 4 – Aktionen über die Tasten

> **Entwurf.** Einzige Stelle, an der während der Planung geschrieben wird.
> Zeigt den aktuellen Stand der Idee (überschreiben, nicht anhängen) und wird
> bei `/feature-finish` aufgelöst.
> Branch `feature/game_core_loop_concept_4` · Basis `93292c6`

## Ziel / Problem

Seit PoC 3 lebt das Tier am Gerät nach den echten Regeln, pflegen lässt es
sich aber nur über die Konsole (`act …`). Das Aktionsmenü öffnet und
navigiert, bewirkt aber nichts; R im Zimmer tut nichts.

PoC 4 macht das Tier **mit den drei Tasten pflegbar**:

- Das Aktionsmenü wirkt auf den Kern: Spielen, Füttern, Sauber machen,
  Baden, Medizin (Betreuung und Futter-Menü mit Kuchen kommen mit PoC 5).
- R im Zimmer schaltet das Licht.
- Geht etwas nicht, lehnt das Tier ab: Kopfschütteln und ein Symbol für den
  Grund ([[konzept_spiel_bedienung#Ablehnungen]]).
- Nach einer Aktion kurz ein Ergebnis-Bild, dann zurück ins Zimmer
  ([[konzept_spiel_bedienung#Ergebnis und Ausgang]]).
- Jeder Tastendruck zählt als Blick des Spielers (`noteLook`, B3).
- Ein einzelner Druck zählt erst beim Loslassen (F10).
- Gerätetest `test-poc4.ps1`, wieder mit Vergleich gegen den Simulator.

## Lösungsskizze

### Was es schon gibt

- **Kern** `tama::game::Pet`: `can…`-Abfragen und Aktionen (`feed`, `play`,
  `clean`, `bath`, `giveMedicine`, `lightOff`/`lightOn`, `noteLook`, `wake`);
  jede Pflege-Aktion weckt ein schlafendes Tier (Rückgabe `geweckt`).
- **Konsole** `cmdAct`: prüft die Ablehnung (`can…`, Medizin mit Grund aus
  `medicineBlockedBy`) und führt die Aktion aus – genau die Logik, die die
  Tasten brauchen. Vorher lehnt `needMinute` **jede** `act`-Aktion ab, auch
  `blick` und `licht`: vor der ersten Spielminute, im Ei
  (`> err act: noch ein Ei`) und nach dem Tod.
- **Screen-Maschine** (Tabelle): Ring-Menü mit sechs Einträgen (Spielen …
  Zurück), M wählt aus und geht sofort ins Zimmer; R im Zimmer hat keine Zeile.
- **Bild des Tiers** (`pet::lookOf`): Die Mängel-Bilder (hungrig, müde,
  schmutzig, gelangweilt) kommen aus den Mängel-Flags des letzten
  Minuten-Schritts (`deficit`), nicht aus den aktuellen Werten. Schlaf und
  Krankheit folgen sofort.
- **Anzeige** (Stand nach dem Merge von `feature/luxel_todos`, 60edd42):
  Bilder `PET_EATING`, `PET_BATH`, `PET_MEDICINE`, `PET_REFUSE` gibt es je Art
  und Stufe, `visu` bildet sie auf die LUXEL-Zustände `Eating`, `Bathing`,
  `TakingPill`, `HeadShake` ab; Schmutzig und Geist sind echte LUXEL-Zustände,
  die Menü-Icons 144 px groß. `visu::showSymbol` ist weiter eine leere Hülle,
  `visu::Symbol` kennt Hunger … Zzz, aber kein Kreuz. Die Symbole liegen in
  LUXEL (`SymFull`, `SymTired`, `SymWeak`, `SymHunger`, `SymBored`,
  `SymDirty`, `SymAlreadyClean`, `SymNoPoop`, `SymStillDay`, `SymClock` …,
  32×32). Die Debug-Textzeile (`showText`) zeigt im Zimmer den Bildnamen.
- **Takt:** `visu::nextTickMs()` sagt, wann das nächste Bild nötig ist (0 nach
  jedem `set…`/`show…`, sonst bis 250 ms); der Frame-Timer in `src/app.cpp`
  läuft noch fest alle 50 ms (Auftrag des Grafik-Entwicklers, [[todo]]
  „Frame-Timer nach `visu::nextTickMs()`“; Umstellung in PoC 4 als T0).
- **PC-Simulator** `tamasim` (`tools/pcsim`, [[howto_pcsim]]): die ganze
  Firmware im Fenster oder ohne Fenster mit Skript (`press`, `hold`, `cmd`,
  `expect log`, `shot`); Tasten laufen über eine PC-Fassung von
  `src/hal/buttons`. Kein Light Sleep des Chips, keine echten Zeiten.
- **Tasten:** Entprellung meldet den Druck beim Drücken; Halte-Erkenner (L+R)
  und virtuelle Tasten gibt es; `swallowPress` schluckt den Druck, der das
  Gerät geweckt hat, bis alle Tasten oben sind.

### Aktionen: ein Weg für Konsole und Tasten

Die Logik aus `cmdAct` wird eine öffentliche Funktion der Konsole
(`Console::act(Aktion, Argument)` → Ergebnis: ausgeführt / abgelehnt mit
Grund-Code, geweckt). Sie schreibt keine Antwortzeile; das macht `cmdAct`
mit unveränderten Texten, das Protokoll bleibt gleich. Die Firmware ruft
`Console::act` über eine neue Funktion in `gameplay` auf (danach `refresh`,
`replan`). So bleibt eine Tasten-Aktion bitgleich zur Konsolen-Aktion, und
der Gerätetest kann sie gegen `act …` im Simulator vergleichen.

| Menü-Eintrag | Kern | Ergebnis |
|---|---|---|
| Spielen | `canPlay` → `play(1)` (voll gelungen) | kein Bild, sofort Zimmer |
| Füttern | `canFeed` → `feed()` (Fisch/Knochen der Art) | `PET_EATING` etwa 5 s |
| Sauber machen | `clean(q)` für jedes Häufchen (alle auf einmal) | kein Bild, sofort Zimmer |
| Baden | `canBath` → `bath()` | `PET_BATH` etwa 5 s |
| Medizin | `medicineBlockedBy`/`canMedicine` → `giveMedicine()` | `PET_MEDICINE` etwa 5 s |
| Zurück | – | Zimmer |
| abgelehnt | `can…` false | `PET_REFUSE` + Symbol etwa 2 s |

R im Zimmer (nur solange das Tier lebt): Licht an (`lightOn`, geht immer)
bzw. aus (`lightOff`, nur im Licht-Fenster; sonst Ablehnung mit Sonne „noch
Tag“).

**Blick:** Jeder Tastendruck ruft `Console::act(blick)`, auch der Druck, der
das Display weckt (B3), und zwar nach dem Nachrechnen. Wo die Konsole `blick`
ablehnt (vor der ersten Spielminute, im Ei, nach dem Tod), zählt der Druck
nicht als Blick; das hält Gerät und Simulator gleich. Der Gerätetest spielt
jeden Druck als `act blick` in derselben Spielminute nach.

### Symbol der Ablehnung

`visu::showSymbol` zeigt die LUXEL-Symbole (Anschluss in `src/visu` wie die
Status-Icons, LUXEL bleibt unverändert):

| Ablehnung | Symbol |
|---|---|
| Füttern: satt | voller Bauch (`SymFull`) |
| Spielen: HP zu niedrig | schwach (`SymWeak`) |
| Spielen: Fitness zu niedrig | müde (`SymTired`) |
| Spielen: Satt zu niedrig | Hunger (`SymHunger`) |
| Baden: sauber genug | schon sauber (`SymAlreadyClean`) |
| Sauber machen: kein Häufchen | kein Häufchen (`SymNoPoop`) |
| Medizin: starker Mangel | das Bedürfnis (`SymHunger`, `SymBored`, `SymDirty`) |
| Medizin: wirkt noch | Uhr (`SymClock`) |
| Medizin: nicht krank | kein Symbol, nur Kopfschütteln |
| Licht aus: noch Tag | Sonne (`SymStillDay`) |
| jede Aktion im Ei | Kreuz (Bestellung; bis dahin Platzhalter) |

Das Kreuz wird ein neuer Wert `visu::Symbol::Cross` in `src/visu`, bis zur
Lieferung als Platzhalter aus LUXEL-Elementen gezeichnet (nicht über
`showText`, die Debug-Zeile zeigt dort den Bildnamen).

### Ei

Im Ei wird jede Pflege-Aktion abgelehnt (Grund „Ei“): Spielen, Füttern,
Sauber machen, Baden, Medizin. Das Ei bleibt stehen (`lookOf` zeigt das Ei vor
jedem Ergebnis-Bild), etwa 2 s erscheint das Kreuz. Nichts beschleunigt das
Schlüpfen: Die Brutdauer wird beim Start gewürfelt. Die Regel liegt in der
Konsole (`needMinute`, schon vorhanden). Ausnahme ist das Licht: R schaltet
die Lampe auch im Ei, die Konsole erlaubt dafür `licht`/`licht_an` im Ei; das
Ei merkt nichts, nach dem Schlupf wirkt der Lampenzustand auf das Tier. Um
8:00 (Taghell) geht die Lampe auch im Ei von selbst an.

### Ergebnis-Bild

Eine Aktion wirkt sofort beim Auswählen. Das Ergebnis-Bild ist ein weiteres
Overlay wie Schlupf und Entwicklung (`pet::Overlay` um Eating, Bath,
Medicine, Refuse erweitert; derselbe Timer „overlay“; in `lookOf` nach der
Entwicklung und vor dem Schlaf, wie dort schon vorgemerkt): Fressen, Baden
und Pille etwa 5 s, Ablehnung etwa 2 s; Spielen und Sauber machen ohne Bild.
Schlüpft das Tier oder entwickelt es sich, während ein Ergebnis-Bild steht,
ersetzt Schlupf bzw. Entwicklung das Ergebnis-Bild. Solange es steht, tun
die Tasten nichts (L+R-Halten eingeschlossen); sie zählen erst wieder im
Zimmer. Danach zeigt das Zimmer die Mängel aus den aktuellen Werten (nicht
aus dem letzten Minuten-Schritt).

### Einzeldruck beim Loslassen (F10)

Der Tasten-Treiber meldet einen Einzeldruck erst beim Loslassen, und nur,
wenn während des Griffs keine zweite Taste gedrückt war. So löst ein
L+R-Halten (Reset, verstecktes Menü am Eulen-Ei) kein L und kein R mehr aus.
Die Länge des Drucks spielt keine Rolle. `swallowPress` muss mit
F10 auch das Loslassen der weckenden Taste schlucken. Virtuelle Tasten
(`>M`, `B_M`) bleiben ein sofortiger Druck.

### Test

`tools/ps/test-poc4.ps1` (Muster `test-poc3.ps1`, das daneben lauffähig
bleibt): Tier schlüpfen lassen, Werte über `set` in einen bekannten Zustand
bringen, jede Aktion über die virtuellen Tasten (`>M`, `>R` …) auslösen,
Ergebnis-Bild, Ablehnung mit Symbol und Rückkehr ins Zimmer im Log prüfen;
danach `get` am Gerät gegen den Simulator mit derselben Folge als `act …`
vergleichen (`fmt exakt`), samt `act blick` je Tastendruck und `act sauber`
je Häufchen. Fachtests für die Ablehnungs-Gründe, die Screen-Maschine und
F10.

Vor dem Gerät läuft derselbe Ablauf ohne Board im PC-Simulator: ein Skript
`tools/pcsim/scripts/poc4.txt` (`--headless`, Exit 0 = alle `expect` hielten)
prüft Tasten mit F10 (`press`, `hold L+R`), Aktionen, Ergebnis-Bilder,
Ablehnungen und Licht über die Log-Zeilen; Screenshots der Ablehnung mit
Symbol und der Ergebnis-Bilder zum Ansehen. Das Gerät bleibt die Abnahme.

**Zeitplan des Standard-Starts** (Seed 1, normal, 10:00, Schema-Standards,
keine Taste; Simulator-Konsole, bitgleich zum Gerät). Spielminute i läuft
bei Faktor 1 (i+1) min nach der Ei-Wahl, bei `time speed f` nach
(i+1)·60/f s. Skript: `helper/analysis/lebenslauf.py`.

| Spielminute | Echtzeit (Faktor 1) | Uhr | Ereignis | Bild |
|---|---|---|---|---|
| 0–2 | ab 0:01 | 10:00 | Ei | EGG |
| 3 | 0:04 | 10:03 | Schlupf (Stufe 1) | EGG_HATCH 2,1 s → NORMAL |
| 63 | 1:04 | 11:03 | Häufchen-Uhr abgelaufen, wartet auf eine Mahlzeit | NORMAL |
| 176 | 2:57 | 12:56 | Hunger (Satt unter 50) | HUNGRY |
| 280 | 4:41 | 14:40 | Hunger stark (Satt unter 20) | HUNGRY |
| 378–468 | 6:19–7:49 | 16:18 | Nickerchen | SLEEPING |
| 469 | 7:50 | 17:49 | wach | HUNGRY |
| 954 | 15:55 | 01:54 | krank (HP unter 50, keine Zufallskrankheit) | SICK |
| 1260–1441 | 21:01–24:02 | 07:00 | Nickerchen | SLEEPING |
| 1443 | 24:04 | 10:03 | Stufe 2 (Kind) | EVOLUTION 2,1 s → SICK |
| 1537 | 25:38 | 11:37 | Tod durch Verhungern | DEAD_GHOST |

Ohne Pflege erscheint nie ein Häufchen (es wartet auf eine Mahlzeit), es
gibt keine Zufallskrankheit und keinen Nachtschlaf (die Lampe bleibt an).

### Verworfen

- Aktionen in der Firmware neben `cmdAct` nachbauen: zwei Wege für dieselbe
  Regel, Tasten und Konsole liefen auseinander.

## Entscheidungen (vorläufig)

- **Branch und Entwurf:** `feature/game_core_loop_concept_4` vom PoC-3-Branch,
  Größe „groß“ (Vorgabe des Nutzers).
- **Brutdauer 2–4 min** statt 15–30 min: `alter.ei_min` 2, `alter.ei_max` 4
  (Schema: ab 1 in 1er-Schritten), in Schema und `sim-config.yml`; Gerät und
  Simulator lesen beide die Schema-Standards (`defaultBalance()`).
  **Umgesetzt** (uncommittet): Hashes der Standardwerte neu eingefroren
  (Normal `f2e48005`, „Alle“ `110aadf2`/`e809b221`/`6b36f116`); die
  neutralen Fingerabdrücke setzen die Brutdauer ausdrücklich auf 15–30 (wie
  die Werte vor dem Balancing) und bleiben bitgleich. Seed 1, 10:00: Schlupf
  bei Spielminute 3. Warum: Entscheidung des Nutzers – Kinder haben nicht die
  Geduld, eine halbe Stunde auf den Schlupf zu warten. Am Gerät läuft die
  erste Spielminute 60 s nach der Ei-Wahl; der Schlupf kommt darum bei
  Echtzeit 3–5 min nach der Wahl (Seed 1: 4 min). Beim Abschluss
  [[konzept_spiel_leben]] und [[spec_pflege_sim]] prüfen.
- **Bestellung Kreuz-Symbol** steht schon in [[todo#Bestellungen]] (vorgezogen,
  damit der Grafik-Entwickler Vorlauf hat).
- **Umfang PoC 4** wie im Schnitt PoC 3/4/5 beschlossen
  ([[decisions]], Game-Core-Loop in drei Schritten); Betreuung und Futter-Menü
  bleiben bei PoC 5, der Menü-Ring bleibt bei sechs Einträgen.
- **Spielen ohne Minispiel zählt als voll gelungen:** `play(1)`. Verworfen:
  Geschick zufällig, Geschick fest 0,5. Warum: Empfehlung übernommen – so
  steht es im Konzept ([[konzept_spiel_bedienung#Platzhalter „coming soon“]]),
  und der Gerätetest bildet es mit `act spielen 1` im Simulator nach.
- **Ergebnis-Bild nach einer Aktion:** Fressen, Baden und Pille zeigen das
  Ergebnis-Bild (`PET_EATING`, `PET_BATH`, `PET_MEDICINE`) etwa 5 s, eine
  Ablehnung (Kopfschütteln mit Symbol) etwa 2 s, danach das Zimmer. Spielen und
  Sauber machen wirken im Kern, zeigen aber kein Bild und kein „coming soon“,
  sondern gehen sofort ins Zimmer. Verworfen: 2 s für alle mit „coming soon“
  bei Spielen und Sauber machen (Empfehlung), sofort zurück ins Zimmer wie in
  PoC 2. Warum: Entscheidung des Nutzers – die Pflege-Bilder sollen am Gerät
  gut zu sehen sein, die Ablehnung kurz bleiben. Weicht vom Konzept ab (etwa
  2 s, „coming soon“ als Platzhalter): beim Abschluss
  [[konzept_spiel_bedienung]] anpassen.
- **Sauber machen entfernt alle Häufchen auf einmal:** Die Firmware ruft
  `clean(q)` für jedes liegende Häufchen; ohne Häufchen Ablehnung mit dem
  Symbol „kein Häufchen“.
  Verworfen: eines je Auswahl. Warum: Empfehlung übernommen – bis zum
  Saubermach-Minispiel ist „einmal sauber machen“ die natürliche Erwartung,
  und das Zimmer zeigt ohnehin höchstens zwei Häufchen.
- **Grund einer Ablehnung als LUXEL-Symbol:** `visu::showSymbol` wird an die
  Symbole aus LUXEL angeschlossen (Zuordnung in der Lösungsskizze); bei
  Medizin für ein gesundes Tier nur Kopfschütteln. Verworfen: Grund als Text,
  nur Kopfschütteln. Warum: Empfehlung übernommen – das Konzept verlangt das
  Symbol, die Bilder sind geliefert, der Anschluss liegt in unserem Modul
  `visu`. Passen die Symbole in der Größe nicht, wird daraus eine Bestellung.
- **Im Ei wird jede Pflege-Aktion abgelehnt**, für Gerät, Konsole (`act`) und
  Simulator gleich. Das Ei bleibt, etwa 2 s ein Ablehnungs-Symbol (Kreuz);
  nichts beschleunigt das Schlüpfen. Verworfen: Ablehnung nur in der Firmware
  (Gerät und Simulator liefen auseinander, Empfehlung), der Kern entscheidet
  wie bisher (Spielen wirkte schon im Ei), das Menü öffnet im Ei nicht. Warum:
  Entscheidung des Nutzers – ein Ei pflegt man nicht, und der Simulator muss
  sich wie das Gerät verhalten.
- **Licht im Ei:** Die Lampe ist ein Zustand des Zimmers. R schaltet sie auch
  im Ei (an jederzeit, aus nur im Licht-Fenster, sonst Ablehnung „noch Tag“);
  das Ei merkt davon nichts, nach dem Schlupf wirkt der Lampenzustand ganz
  normal auf das Tier (z. B. Einschlafen bei Müdigkeit). Die Konsole erlaubt
  dafür `act licht`/`licht_aus`/`licht_an` im Ei (Ausnahme in `needMinute`,
  Protokoll-Änderung), sodass Gerät und Simulator gleich bleiben. Verworfen:
  R lehnt im Ei ab (Empfehlung), R schaltet im Ei nur die Anzeige. Warum:
  Entscheidung des Nutzers – das Licht ist ein Zustand der Lampe, kein Pflege
  des Eis; es wirkt erst auf das Tier.
- **Taghell schaltet die Lampe auch im Ei an:** Im Minuten-Schritt
  (`src/core/game`, `tick`) rückt die Taghell-Prüfung (`schlaf.taghell_ab`,
  8:00) vor das Ende des Schritts im Ei; sonst bliebe die Lampe nach einem
  nächtlichen Ausschalten im Ei bis zum Schlupf aus, und das Baby säße am
  Vormittag im Dunkeln. Die Balancing-Hashes sollten gleich bleiben (das Ei
  liegt im Simulator 2–4 min ab der Startuhrzeit, nie über 8:00) – mit
  `bz run //tools/sim:test` zu belegen. Verworfen: im Ei bleibt die Lampe,
  wie sie geschaltet wurde. Warum: Empfehlung übernommen – die Lampe ist ein
  Zustand und verhält sich im Ei wie sonst; selten, dann aber überraschend.
- **Frame-Timer nach `visu::nextTickMs()` als erster Task (T0) in PoC 4**
  (Auftrag des Grafik-Entwicklers): `frameTick` stellt sich nach jedem
  `tick` mit `restart(g_frameTimer, visu::nextTickMs())` neu (ein einmaliger
  Timer darf sich im eigenen Callback neu stellen, 0 ms läuft im nächsten
  `run()`); eine Funktion `kickFrame()` (Frame-Timer auf 0) läuft überall, wo
  `visu::set…`/`show…` aufgerufen wird: am Ende von `handleEvent`, in
  `GameHooks::changed` (Spielminute, Ende eines Overlays) und beim
  Fensterwechsel in `aliveTick` – der Hinweis „`handleEvent` ist die Stelle“
  allein reicht nicht. `dtMs` bleibt die echte Zeit mit dem Rest unter 1 ms,
  Start/Stopp in `enterSleep`/`leaveSleep` bleiben. Verworfen: eigener Fix vor
  PoC 4, nach PoC 4. Warum: Empfehlung übernommen – der Task berührt
  `src/app.cpp` ohnehin, und PoC 4 bringt neue Overlays, die den Takt nutzen.
- **Ein Einzeldruck zählt beim Loslassen, gleich wie lang (F10):**
  unterdrückt wird nur ein Griff, bei dem eine zweite Taste unten war (L+R).
  Hintergrund: Heute zählt eine Taste im Moment des Drückens; beim L+R-Griff
  löst darum die zuerst gedrückte Taste nebenbei ihren Einzeldruck aus (im
  Zimmer Status-Ansicht, in der Ei-Auswahl springt der Cursor). Verworfen:
  nur bis 500 ms (wie `B_*`), nur bis etwa 2 s. Warum: Empfehlung übernommen –
  kein Druck geht verloren, L+R bleibt sicher; eine Grenze braucht erst eine
  spätere Halte-Funktion einer Einzeltaste.
- **Das Bild zeigt die Mängel aus den aktuellen Werten:** Der Kern bekommt
  eine lesende Abfrage „Mangel jetzt“ (gleiche Schwellen wie im
  Minuten-Schritt, wie `medicineBlockedBy` aus den aktuellen Werten),
  `pet::lookOf` nutzt sie statt der Flags des letzten Minuten-Schritts. Nach
  dem Fress-Bild zeigt das Zimmer sofort den neuen Stand; „hungrig“ bleibt
  nur, wenn eine Portion nicht gereicht hat (Baby: 20 Punkte je Mahlzeit,
  Hunger-Bild unter 50), dann füttert das Kind nochmal (bis Satt 80). Werte
  und Hashes bleiben. Verworfen: hinnehmen bis zur nächsten Spielminute,
  Mängel-Bilder erst unter 20, Mängel-Bild nach einer Aktion bis zur nächsten
  Minute unterdrücken. Warum: Empfehlung übernommen – das Tier zeigt immer
  den echten Stand, und das Kind lernt, bei kleinen Portionen öfter zu
  füttern (wie beim Original); erfüllt die Vorgabe des Nutzers, dass nach
  einer ausreichenden Mahlzeit kein veraltetes „hungrig“ stehen bleibt.
- *Annahme:* Vor der ersten Spielminute (die ersten 60 s nach der Ei-Wahl,
  noch keine Uhrzeit im Kern) lehnt auch R ab (Kreuz), wie die Konsole
  („noch keine Spielminute“).
- **Die Ei-Regel liegt in der Konsole:** `needMinute` lehnt im Ei schon
  heute jede `act`-Aktion ab, `Console::act` liefert dafür den Grund-Code
  „Ei“; der Spielkern bekommt dafür keine Regel. (Am Kern ändern sich in
  PoC 4 nur die lesende Abfrage „Mangel jetzt“ und Taghell im Ei; beide
  lassen die Balancing-Hashes gleich.)
  Verworfen: zusätzlich im Kern (`can…` im Ei false). Warum: Empfehlung
  übernommen – Tasten, Konsole und Simulator gehen alle über die Konsole und
  verhalten sich schon gleich; die Änderung am Kern brächte nichts. Löst den
  ursprünglichen Beschluss „neue Regel in `src/core/game`“ ab.
- **Tasten während des Ergebnis-Bilds werden ignoriert:** Das Bild läuft
  immer vollständig (etwa 5 s bzw. 2 s), danach zählen die Tasten wieder.
  Verworfen: Druck beendet nur das Bild (Empfehlung), Druck beendet das Bild
  und wirkt wie im Zimmer. Warum: Entscheidung des Nutzers – das Kind soll
  das Ergebnis sehen, statt es wegzudrücken.
- *Annahme:* Ein ignorierter Druck zählt trotzdem als Blick (B3) und setzt
  die Ruhezeit zurück; er hat nur keine Wirkung auf den Screen.
- *Annahme:* Bis LUXEL ein Kreuz liefert, steht ein Platzhalter aus
  LUXEL-Elementen (`visu::Symbol::Cross`); das Kreuz wird beim
  Grafik-Entwickler bestellt.
- *Annahme:* Eine Aktion wirkt sofort beim Auswählen; das Ergebnis-Bild zeigt
  nur, was geschah.
- *Annahme:* Licht an/aus mit R zeigt kein Ergebnis-Bild, die Lampe schaltet
  sofort; nur die Ablehnung („noch Tag“) zeigt Kopfschütteln und Symbol wie
  bei den Aktionen. R tut am Ende des Tieres nichts.
- *Annahme:* Eine Aktion an einem schlafenden Tier weckt es, wie der Kern es
  vorgibt (keine Rückfrage).
- *Annahme:* Jede Aktion schreibt eine Log-Zeile (Aktion, ausgeführt bzw.
  abgelehnt mit Grund, geweckt); die Konsolen-Antwort (`> ok act=…`) erscheint
  bei Tasten-Aktionen nicht.
- *Annahme:* Scheitert Spielen an mehreren Gründen, zählt der erste in der
  Reihenfolge HP, Fitness, Satt (Reihenfolge der Tabelle).
- *Annahme:* Die Antworttexte der Konsole bleiben unverändert (auch
  `> err act: noch ein Ei`); neu ist nur, dass `licht`/`licht_aus`/`licht_an`
  im Ei angenommen werden (`PROTOCOL.md`).
- *Annahme:* `test-poc4.ps1` kommt neben `test-poc3.ps1`; beide bleiben
  lauffähig.
- *Annahme:* Eine Aktion während Schlupf oder Entwicklung (2,1 s) wirkt, zeigt
  aber kein Ergebnis-Bild und kein Symbol; Schlupf, Entwicklung und Tod
  beenden ein laufendes Ergebnis-Bild.
- *Annahme:* Das Symbol steht 32 × 32 oben rechts im Tier-Kasten des Zimmers
  und wird nach dem Tier gezeichnet.

## Offene Fragen

(keine)

## Erkenntnisse

- Im Ei hält der Kern alle Werte fest (der Minuten-Schritt endet im Ei
  vorher); Füttern, Baden, Medizin und Sauber machen scheitern dort schon an
  den Werten, nur Spielen und das Licht wirkten über `Pet` direkt. Die Konsole
  lehnt im Ei ohnehin alles ab. Die Brutdauer wird beim Start gewürfelt.
- LUXEL hat kein Kreuz-Symbol (vorhanden: Hunger, Langeweile, Schmutz, satt,
  müde, schwach, schon sauber, kein Häufchen, noch Tag, Uhr, Krankheit, krank,
  Zzz).
- Die Symbole für Ablehnungen liegen schon in LUXEL; es fehlt nur der
  Anschluss in `visu::showSymbol`.
- `cmdAct` der Konsole enthält die vollständige Ablehnungslogik; die Tasten
  können sie mitnutzen, wenn sie als Funktion herausgelöst wird.
- Die Mängel-Flags (`deficit`) entstehen nur im Minuten-Schritt; die
  Schwellen sind einfache Vergleiche ohne Hysterese, aus den aktuellen Werten
  also gleich nachzurechnen.
- Lampe aus im Ei bleibt nach dem Schlupf aus; Taghell setzt sie im Ei nicht
  zurück.

## Doku-Impact

Beim Abschluss voraussichtlich betroffen:

- [[spec_state_machine]] (Menü-Auswahl wirkt, R im Zimmer, Ergebnis-Overlay,
  Ablehnung, Tasten während des Ergebnisses, F10 löst die „Grenze“ beim
  L+R-Griff)
- [[arch_spielablauf]] (Aktionen, Ergebnis-Bild, Licht, Blick je Druck),
  [[arch_firmware]] (Tasten F10 statt „kein Loslassen“, Log-Zeilen,
  `test-poc4.ps1`)
- [[spec_visu]], [[arch_visu]] (`showSymbol`, Kreuz-Platzhalter)
- `src/core/console/PROTOCOL.md` (gemeinsamer Weg `Console::act`; `licht` im
  Ei erlaubt)
- [[howto_build_flash]] (Test PoC 4), [[spec_tasten_diagramm]],
  [[howto_tasten_diagramm]] (`poc4_state_machine.md`)
- [[konzept_spiel_bedienung]] (Ergebnis-Bild 5 s bzw. 2 s, kein „coming soon“
  bei Spielen und Sauber machen; im Ei jede Aktion abgelehnt; Tasten während des Ergebnis-Bilds ohne Wirkung),
  [[konzept_spiel_werte]] bzw. [[konzept_spiel_leben]] (Ei-Regel, falls dort
  beschrieben)
- [[spec_sim]], [[arch_sim_konsole]], [[spec_pflege_sim]] (`act licht` im
  Ei; Taghell auch im Ei; Abfrage „Mangel jetzt“)
- [[decisions]] (auch Y5, Y6, Y8, Z3, AA1–AA5, AB1, Brutdauer), [[todo]] (PoC 4
  gestrichen, F10 aus der Firmware-Zeile; die Bestellung Kreuz-Symbol steht
  schon drin)
- [[konzept_spiel_leben]], [[spec_pflege_sim]] (Brutdauer 2–4 min, Schema ab
  1 in 1er-Schritten, neu eingefrorene Hashes)
- [[arch_visu#Takt]], [[arch_firmware]] (Frame-Timer nach `nextTickMs`),
  [[todo]] (Vorhaben „Frame-Timer“ streichen), [[howto_pcsim]]
  (Skript `poc4.txt`)

## Tasks

Umgesetzt (uncommittet): Brutdauer 2–4 min, Warnung in
`libs/NexLogMonitor/LogOut_ESP32.cpp`, T0–T6; Merge von
`feature/luxel_todos` (60edd42). Offen: `test-poc4.ps1` am Gerät (startet der
Nutzer), danach `/feature-finish`.

Erkenntnisse aus T6: Ein Druck direkt nach dem Loslassen eines
L+R-Griffs gehört wegen der Entprellung noch zum Griff. `get allein` bleibt
mit der Standard-Balance 0 (`max_pro_tag=0`); `test-poc4.ps1` zählt den Blick
daher über die Debug-Zeile `game: look`.

- **T0 Frame-Timer** – `src/app.cpp`: `frameTick` stellt
  sich mit `restart(g_frameTimer, visu::nextTickMs())` neu, `kickFrame()` an
  allen Stellen mit `visu::set…`/`show…`; `max_frame_us` und Bildzähler im
  Log prüfen (Gerät und PC-Simulator).
- **T1 Diagramm** – `tools/html-helper/poc4_state_machine.md` (aus poc3):
  Menü-Auswahl mit Wirkung, R im Zimmer, Ergebnis-Overlay, Ablehnung.
- **T2 Aktion als Funktion** – `src/core/console`: `Console::act(…)` ohne
  Ausgabe, mit Ergebnis (ausgeführt, abgelehnt mit Grund-Code inkl. „Ei“ und
  Spielen-Grund, geweckt); `cmdAct` nutzt sie, Antworttexte unverändert;
  Sauber machen „alle“ als eigener Aufruf. Ei-Regel bleibt in
  `needMinute` (Grund-Code „Ei“), Ausnahme `licht`/`licht_aus`/`licht_an` im Ei
  (ab der ersten Spielminute); `src/core/game`: Taghell auch im Ei, lesende
  Abfrage „Mangel jetzt“, `pet::lookOf` nutzt sie. Fachtests in `tools/sim`
  (Gründe, Ei, Licht im Ei, Taghell im Ei, „Mangel jetzt“ = Flags nach dem
  Minuten-Schritt), Hashes unverändert.
- **T3 F10** – `src/core/input` und `src/hal/buttons`: Einzeldruck beim
  Loslassen, nicht bei Griffen mit zweiter Taste, jede Länge;
  `swallowPress` schluckt auch das Loslassen der weckenden Taste; Fachtests
  in `tools/fw`.
- **T4 Screen-Maschine** – `src/core/ui/machine.*`: M im Menü meldet die
  Aktion, R im Zimmer (nur lebend) das Licht, Ergebnis-Overlay nach Y6 (Tasten währenddessen ohne Wirkung);
  Fachtests.
- **T5 Firmware** – `src/gameplay.*`, `src/app.cpp`, `src/core/pet`: Aktionen
  über `Console::act`, `act blick` je Tastendruck (nach dem Nachrechnen),
  Overlays Eating/Bath/Medicine/Refuse, Ablehnung mit Symbol, Kreuz-Platzhalter,
  Log-Zeilen; `src/visu`: `showSymbol` mit den LUXEL-Symbolen und
  `Symbol::Cross`.
- **T6 Tests** – `tools/pcsim/scripts/poc4.txt` (headless, ohne Board) und
  `tools/ps/test-poc4.ps1` neben `test-poc3.ps1` am Gerät, mit Vergleich
  gegen `pflege_sim --console` (inkl. `act blick` je Druck).
