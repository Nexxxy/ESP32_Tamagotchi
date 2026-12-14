---
type: plan
topic: system
status: aktiv
---

# Entwurf: Firmware-Architektur (Basis-Renderer und Rest)

> **Entwurf.** Einzige Stelle, an der während der Planung geschrieben wird.
> Zeigt den aktuellen Stand der Idee (überschreiben, nicht anhängen) und wird
> bei `/feature-finish` aufgelöst.
> Branch `feature/basic_renderer` · Basis `e071e77`

## Ziel / Problem

Die Firmware bekommt ihre Architektur: eine eigene Grafik-Engine, die ohne
vollen Bildpuffer auskommt (knapp ist das RAM, nicht der Flash), eine
Debug-Schnittstelle über den seriellen Monitor (Log live und persistent,
Variablen, Uhr und Spielzeit von außen ändern, Tasten einspeisen) und
Persistenz mit batteriegepufferter Uhr, damit das Gerät nach Stromausfall,
Absturz oder Ausschalten den letzten Zustand kennt und die Aus-Zeit nach den
Aus-Regeln nachrechnet ([[konzept_spiel_tag#Wenn das Gerät aus ist]]).

Der erste Ausschnitt, der **Basis-Renderer**, ist gebaut und am Gerät
abgenommen (Ist-Stand: [[arch_gfx]], [[spec_gfx]], [[arch_firmware]],
[[arch_display]], [[spec_sched]], [[howto_gfx_preview]]). Auf diesem Branch
laufen die weitere Entwicklung und die PoCs.

Der Spielkern auf dem Gerät (`GameSession`, Spielzeit und Wanduhr,
Nachrechnen, Spielstand-Format, Anzeige und Bedienung) ist ein eigenes
Vorhaben in [[todo]]; er kommt vor F5, F12 und F15.

## Lösungsskizze

Stand der Planung; Details des alten Plans in git:
`git show 173edde:docs/plan/plan_system.md`, Entwurf
`…/plan_system_entwurf.md`, Log und Konsole `…/plan_system_debug.md`,
Renderer `…/plan_system_gfx.md` und `…/plan_system_gfx_entwurf.md`.

- **Schichten:** `src/app` (Init, Verdrahtung), `src/core` (plattformneutral:
  Scheduler, später Spielkern und Spielstand), `src/gfx` (Engine), `src/hal`
  (Display, Power, später RTC, Tasten, Log-Partition), `src/ui` (Szenen,
  später Screens). Gebaut sind `app`, `core/sched`, `gfx`, `hal/display`,
  `hal/power`, `ui/demo`.
- **Scheduler „MicroTimerLib 2“:** kooperativ, fester Pool ohne Heap,
  Handles, 64-bit-Zeit, nur Echtzeit. Die Spielminute ist ein Echtzeit-Timer,
  Tageszeit-Regeln liest der Spielkern aus der Wanduhr; Testen über Zeitsprung
  `time warp <dauer>`, kein Zeitraffer.
- **Grafik:** Szenen mit DTOs, Streifen-Renderer mit Teilbildern, Palette mit
  8 bit, Platzhalter statt Sprites bis zu echten Grafiken; eigene schlanke
  Bibliothek statt TFT_eSPI.
- **Uhr:** RTC an I2C (SDA GPIO21, SCL GPIO19); ein Treiber für DS1307 (Test)
  und DS3231 (Ziel), gleiche Adresse und Register. Wanduhr aus RTC plus
  `esp_timer` mit stündlichem Abgleich, Zeitzone mit EU-Sommerzeit.
- **Persistenz:** Spielstand mit Heartbeat; persistentes Ereignis-Log als
  Ring mit 16-Byte-Einträgen in der Rohpartition `log` (256 KB). Kein
  Migrationspfad: Ändert sich das Format, beginnt ein neues Spiel.
- **Log und Konsole:** Log-Kern über NexLogMonitor mit Reset-Grund und
  `RTC_NOINIT`-Ring; Debug-Konsole mit Variablen-Registry und
  Host-Werkzeug; Protokoll wie im SIL festgelegt ([[spec_sim]],
  [[arch_sim_konsole]]).
- **Ruhezustand:** nach 2 min ohne Tastendruck Display aus und Light Sleep,
  Selbst-Wecken mit Heartbeat alle 5 min; jede Taste weckt ins Zimmer ohne
  Aktion; die Zwischenzeit rechnet dieselbe Funktion nach wie die Aus-Zeit,
  nur mit den normalen Regeln. Backlight dimmen über LEDC.
- **Start:** einstufig, `app::boot` initialisiert direkt; Updates nur per USB
  (kein OTA, kein WLAN).
- **Strom:** nur per Software sparen (Light Sleep, Display aus); keine
  Hardware-Maßnahmen, keine Akku-Anzeige.

## Entscheidungen (vorläufig)

Noch keine neuen in diesem Entwurf. Alles bisher Beschlossene (Szenen,
Querformat, RGB, Echtzeit-Scheduler, kein OTA, Animationen starten je Szene
neu, kein `SCREEN_START`) steht schon in [[decisions]].

## Offene Fragen

Keine. Neue Fragen bekommen die nächste freie Runde (`Zuletzt vergebene
Runde` in [[open-questions]]) und stehen nur hier.

Bekannt, aber noch nicht als Frage gestellt: das Grafikformat der echten
Grafiken (F9) — wird geklärt, sobald es echte Grafiken gibt.

## Erkenntnisse

- Demo am Gerät rund 17 Minuten stabil: keine Warnungen, Heap konstant; ein
  Vollbild braucht rund 27 ms, Teilbilder 4 bis 17 ms.
- Das Panel braucht die Farbreihenfolge RGB (mit BGR waren Rot und Blau
  vertauscht); Querformat mit Drehung um 90° nach links, Offset stimmt.

## Doku-Impact

Beim Abschluss betroffen (je nach gebautem Umfang):

- [[arch_firmware]] (neue Module), [[arch_display]] (Dimmen),
  [[spec_sched]] (Konsolenbefehl `timers`), [[arch_build_firmware]]
  (Partition `log` in Benutzung).
- Neue Notes für Log und Konsole der Firmware, RTC und Wanduhr,
  Spielstand und Ereignis-Log, Tasten, UI-Gerüst, Ruhezustand (arch/spec),
  dazu ein howto für die Konsole am Gerät.
- [[spec_sim]] / [[arch_sim_konsole]], falls sich das Konsolen-Protokoll
  durch die Firmware ändert.
- [[decisions]]: Entscheidungen aus diesem Entwurf.
- [[todo]]: Reste als Zeilen.

## Tasks

| ID | Task | Hängt ab von | Status |
|---|---|---|---|
| GFX0–GFX8 | Basis-Renderer (Gerüst, Scheduler, Grafik-Kern, Abspielen, PC-Vorschau, Display-HAL, Demo, Querformat) | — | erledigt, am Gerät abgenommen |
| F17 | Partitionstabelle ohne OTA (eine App, Rohpartition `log`) | — | erledigt, am Gerät geprüft |
| R1 | Renderer-Restprüfung am Gerät (Nutzer): Speicherbericht im Log, Takt des Demo-Timers, Farben der Szenen nach dem nächsten Flashen | — | offen |
| F0 | Modul-Gerüst und Speicher-Messung (Rest; was der Renderer brauchte, steht) | — | offen |
| F13 | Scheduler: Konsolenbefehl `timers` | F2 | offen (Rest) |
| F1 | Log-Kern (live, Reset-Grund, `RTC_NOINIT`-Ring) | F0 | offen |
| F2 | Debug-Konsole, Variablen-Registry, Host-Werkzeug | F1 | offen |
| F3 | RTC-Treiber DS1307/DS3231 | F0 | offen |
| F4 | Uhr und Spielzeit mit Debug-Eingriffen (`time`, `time set`, `time warp`) | F2, F3 | offen |
| F5 | Spielstand, Heartbeat, Aus-Zeit-Rahmen | F4, F13, Spielkern | offen |
| F6 | Persistentes Ereignis-Log in der Partition `log` | F2, F17 | offen |
| F7 | Display-HAL: Dimmen des Backlights über LEDC | F12 | offen (Rest) |
| F8 | Grafik-Engine: Screenshot über die Konsole | F2 | offen (Rest) |
| F9 | Asset-Pipeline für die echten Grafiken (Grafikformat klären) | F8, F17 | offen |
| F10 | Tasten (GPIO34/35/39 im Takt, keine Interrupts) | F2 | offen |
| F11 | UI-Gerüst als tabellengetriebener Zustandsautomat nach [[spec_tasten_diagramm]] | F8, F9, F10 | offen |
| F12 | Ruhezustand: Display aus, Light Sleep, Wecken, Nachrechnen | F5, F7, F10, F13 | offen |
| F15 | Test-Kind gegen das Gerät (Lockstep über die Konsole) | F2, F4, Spielkern | offen |

Entfallen: F14 (Start in zwei Stufen mit OTA-Fenster, kein OTA); F16 (Host-Build,
aufgegangen im Simulator-Build).
