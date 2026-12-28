---
type: arch
topic: spiel
status: aktuell
---

# Minispiele am Gerät

Wie eine Runde eines Minispiels in der Firmware (und im PC-Simulator) läuft. Der
Vertrag zwischen Spielkern, Spiel und Grafik samt Hindernislauf:
[[spec_minigame]]. Regeln aus Spielersicht:
[[konzept_spiel_minispiele#Ablauf einer Runde]].

## Bausteine

| Ort | Inhalt |
|---|---|
| `src/core/minigame/` | plattformneutral: `stage` (Bühne als Daten), `minigame` (Schnittstelle eines Spiels), `session` (eine Runde: fester Speicher, Phasen, fester Schritt), `registry` (Liste der Spiele) |
| `src/minigames/<name>/` | je Spiel ein Ordner, derzeit `obstacle_run` |
| `src/minigame_run.{h,cpp}` | eine Runde am Gerät: verbindet schnelle Tasten, `Session` und `visu` und misst die Bilder |
| `src/core/input/fast_buttons.h`, `src/hal/buttons` | schnelle Tasten ([[arch_firmware#Schnelle Tasten in der Runde]]) |
| `src/visu` | Bühne, Titelbild und Sterne auf dem Display ([[arch_visu]]) |
| `src/app.cpp` | wann eine Runde beginnt, der exklusive Betrieb, das Verbuchen |

`session` kennt die Spiele nicht (es bekommt ein `Entry`), die Spiele kennen
nur die Schnittstelle, `registry` hängt von beiden ab.

## Zwei Wege in eine Runde

| Weg | Auslöser | Verbuchung |
|---|---|---|
| Menü Spielen (`mode=play`) | M auf `MENU_PLAY`; Spiel und Seed zufällig | ja, am Ende der Runde |
| Konsole (`mode=run` / `demo`) | `minigame run|demo [spiel] [seed=n]` | nein; geht auch ohne Tier |

`app::startMinigame()` lehnt den Konsolen-Start ab ohne Display, bei
ausgeschaltetem Display, während einer laufenden Runde und während Spielen
läuft ([[arch_firmware_konsole]]).

## Spielen über das Menü

1. `gameplay::beginPlay()` prüft mit `Console::check()`, ob Spielen erlaubt ist.
   Eine Ablehnung läuft wie jede andere (`act()`: Kopfschütteln mit Grund). Ist
   Spielen erlaubt, wird ein schlafendes Tier geweckt und das Overlay `PlayWalk`
   beginnt. Der Screen ist `RESULT`.
2. Das Tier geht in den Playroom. Sobald es angekommen ist
   (`gameplay::playRoundDue()`), startet `run()` die Runde. Die Runde beginnt
   also nicht aus einem Frame-Schritt oder Hook heraus.
3. Am Ende der Runde verbucht `roundOver()` **vor** dem Wiederaufbau des
   Bildschirms: `gameplay::finishPlay(score / 100)` bei einer durchgespielten
   Runde, `gameplay::cancelPlay()` bei einer abgebrochenen.
4. `finishPlay()` bucht über `Console::bookPlay()`. Das prüft nur noch, ob es ein
   lebendes, geschlüpftes Tier gibt: Was beim Druck erlaubt war, wird nicht
   noch einmal geprüft, auch wenn das Tier währenddessen in einen Mangel gerutscht ist. Dann folgt das
   Nachrechnen der Spielminuten der Runde, danach das Speichern. Das Ergebnis
   ist das Overlay `Play` (`PET_HAPPY`), danach geht das Tier zurück an seinen Ruheort ([[arch_spielablauf#Zimmer des Tieres]]).

`cancelPlay()` greift bei `minigame stop` (Grund `stop`) und wenn das Display auf
dem Hinweg ausgeht (`display off`, `enterSleep()`): Nichts wird verbucht. Ein
Stromausfall während Weg oder Runde zählt ebenfalls nicht.

Sonderfälle:

- **Festes Ergebnis** (`minigame result <n>`): M auf Spielen verbucht sofort mit
  diesem Ergebnis; das Tier geht wie bei den anderen Aktionen in den Playroom und
  freut sich, eine Runde gibt es nicht. `real` stellt die Runde wieder ein.
  Der Wert liegt nur im RAM.
- **Ohne Display** gibt es keine Runde: Bei der Ankunft zählt Spielen als voll
  gelungen.
- Der Konsolenbefehl `act spielen` verbucht direkt, ohne Runde
  ([[arch_sim_konsole]]).

## Exklusiver Betrieb

Solange `minigame_run::active()`, ruft `app::run()` statt des Schedulers nur
`roundPass()`:

| Punkt | Verhalten |
|---|---|
| Timer | **kein Timer läuft**: keine Frames, keine Spielminuten, keine Ruhezeit (das Display bleibt an) |
| Health | das Zeitfenster ist pausiert; Bildzeiten der Runde und die Lücke zählen nicht |
| Serial | die Runde liest selbst (`commands::pollSerial()`), nur wenige Befehle sind erlaubt ([[arch_firmware_konsole]]) |
| Tasten | schneller Betrieb der Tasten-HAL |
| Schlaf | keiner; `power::idle(1)` je Durchlauf |

**Beim Eintritt** (`enterRound()`) gelten ein laufender Weg als beendet
(`visu::finishWalk()`), ein Tür-Durchgang als vorbei und ein Schlüpfen oder eine
Entwicklung als gezeigt, damit ihre Timer nicht verspätet feuern.

**Danach** (`leaveExclusive()`) kommt der zuvor gezeigte Bildschirm zurück, die
Ruhezeit beginnt neu, die Halte-Erkenner zählen von null, die Animationen
springen nicht um die Dauer der Runde, und die fälligen Timer laufen einmal (der
Timer `gameminute` holt alle Spielminuten der Runde nach, ein abgelaufenes
Ergebnis-Bild endet). Eine Taste, die beim Ende noch gehalten ist, zählt erst
wieder nach dem Loslassen.

## Eine Runde

`minigame_run` führt eine Runde: `request()` merkt sie vor, der erste `step()` beginnt sie:

- Start: `Session::start()`, schnelle Tasten an, `visu::showSplash()`.
- `Splash` und `Stars`: `visu::tick()` nach `visu::nextTickMs()`.
- `Play`: je Durchlauf Tasten lesen, `Session::advance()`, und **nur wenn sich
  etwas bewegt hat** die Bühne zeichnen (höchstens ein Bild je Schritt von
  20 ms). Die Tasten werden vor jedem Bild neu gelesen.
- Übergang zu `Stars`: Ergebnis-Zeile im Log, `visu::showStars()`.
- `Done` oder `stop()`: Session beenden, schnelle Tasten aus. `lastResult()`
  liefert Betriebsart, ob die Runde zu Ende lief, und den Score.

Die Log-Zeilen mit Start, Phase, Ergebnis und Bildzahlen stehen in
[[arch_firmware_log]].
