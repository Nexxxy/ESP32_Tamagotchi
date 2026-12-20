---
type: arch
topic: system
status: aktuell
---

# Architektur: Display-HAL

Wie das Display am Gerät angesteuert wird: ST7789 über `esp_lcd` am SPI-Bus mit
DMA, zwei Streifenpuffer, Drehung ins Querformat, Panel-Geometrie. Ist-Stand,
datumsfrei. Schaltung, Pins und
bewährte Werte: [[arch_hardware#Display]]; die Ausgabe-Schnittstelle, die die HAL
bedient: [[spec_visu#Ausgabe über luxel::SceneOutput]]; was darauf gezeichnet wird:
[[arch_visu]]; Verdrahtung in der Firmware: [[arch_firmware]]; Prüfung am Gerät:
[[howto_build_flash#Spielablauf am Gerät prüfen]]; das Warum in [[decisions]], was noch
kommt, in [[todo]].

## Überblick

`display::Display` (`src/hal/display.h`, `display.cpp`) ist die
`luxel::SceneOutput` der Firmware, ohne Zwischenschicht. `display.h` ist
plattformneutral (kein FreeRTOS, kein `esp_lcd`): Der Zustand des ESP32 (SPI-Bus,
Panel-Handles, DMA-Puffer, Semaphor) liegt in einem privaten `Impl` in `display.cpp`,
die PC-Fassung in `src/hal/pc/display_pc.cpp` schreibt in einen Bildpuffer
([[arch_pcsim]]). Die Szene von LUXEL
([[arch_visu]]) holt einen Puffer, füllt ihn mit einem Streifen RGB565-Pixel
(Bytes vertauscht, wie das SPI sie braucht), setzt das Fenster und schiebt den
Puffer in die HAL. Die HAL schickt die Pixel unverändert an das Panel, ohne
zweiten Byte-Tausch. Zwei DMA-Puffer wechseln sich ab (Doppelpufferung): Während
der eine auf dem Bus ist, rendert die Szene den nächsten Streifen.

```text
luxel::Scene -> acquire() -> füllt Puffer -> window() -> send()
                                                          |
             esp_lcd_panel_draw_bitmap  --DMA-->  ST7789 (SPI3_HOST, 40 MHz)
                                                          |
        Fertig-Meldung (on_color_trans_done, ISR) -> Zählsemaphore -> Puffer wieder frei
```

Alles läuft im Arduino-Loop-Task; nur die Fertig-Meldung läuft im Interrupt. Die
HAL ist nur für den ESP32 gebaut (`//src/hal`, [[arch_firmware]]). Konstanten
(Pins, Takt, Größe, Drehung, Zeilen-Offset, Farbreihenfolge, Invertierung) stehen in
`h/app_config.h`; `static_assert`s binden Breite und Höhe an die Panel-Geometrie
(`panel::kWidth`, `panel::kHeight`, [[#Panel-Geometrie]]), verlangen, dass die
Höhe ein Vielfaches der Streifenhöhe von LUXEL (`luxel::kStripRows`) und die
Streifengröße gleich Bildbreite mal Streifenhöhe ist, und dass Breite und Höhe zur
Drehung passen.

## Drehung

Das Panel ist nativ ein Hochformat (240 × 280). Das Gerät nutzt es im **Querformat
280 × 240**: Die Szene sieht ein Bild mit `panel::kWidth` 280 und `panel::kHeight` 240
(`APP_DISPLAY_WIDTH`, `APP_DISPLAY_HEIGHT`), die HAL dreht es über die
MADCTL-Bits des ST7789. `APP_DISPLAY_ROTATION` gibt die Drehung des Bildes relativ
zum nativen Hochformat in Grad **gegen den Uhrzeigersinn** an (0, 90, 180 oder
270; Standard 90, das Bild liegt „nach links gedreht“: seine Oberkante auf dem
nativen linken Rand des Panels). Die Tabelle bildet die Drehung auf die
`esp_lcd`-Aufrufe ab (`esp_lcd_panel_swap_xy`, `esp_lcd_panel_mirror`):

| Drehung | Achsen tauschen | x spiegeln | y spiegeln | Bildoberkante liegt am nativen … Rand |
|---|---|---|---|---|
| 0 | nein | nein | nein | oberen |
| 90 | ja | nein | ja | linken |
| 180 | nein | ja | ja | unteren |
| 270 | ja | ja | nein | rechten |

- **Zeilen-Offset:** Das Glas nutzt die GRAM-Zeilen 20 bis 299 der 320
  (`APP_DISPLAY_NATIVE_ROW_OFFSET` = 20, unabhängig von der Drehung). `esp_lcd`
  addiert den Gap nach dem Achsentausch, deshalb folgt er dem Tausch: mit
  getauschten Achsen (90, 270) ist er (20, 0), ohne (0, 180) ist er (0, 20).
- **Breite und Höhe:** Bei 0 und 180 müssen `APP_DISPLAY_WIDTH` 240 und
  `APP_DISPLAY_HEIGHT` 280 sein, bei 90 und 270 umgekehrt; ein `static_assert`
  prüft das. LUXEL kennt nur das Querformat 280 × 240 (Streifen 280 × 20), das
  Zimmer ist darauf ausgelegt.
- Steht das Bild am Gerät auf dem Kopf, genügt `APP_DISPLAY_ROTATION` 270
  (dann Breite und Höhe unverändert lassen); Abnahme am Gerät:
  [[howto_build_flash#Spielablauf am Gerät prüfen]].

## Initialisierung

`Display::init()` bringt alles in dieser Reihenfolge hoch und räumt bei einem
Fehler alles Erreichte wieder ab (`release`); jeder fehlgeschlagene IDF-Aufruf
steht als `display: <Aufruf> failed: <Fehlername>` im Log, die Funktion liefert
`false`, `acquire()` liefert danach `nullptr`. Ein zweiter Aufruf nach
Erfolg tut nichts.

1. **Zählsemaphore** (Obergrenze 2, Start 2): Anzahl der Puffer, die nicht auf dem
   Bus sind.
2. **Zwei DMA-Puffer** je 5600 Pixel (11200 Byte) aus dem internen, DMA-fähigen
   RAM (`heap_caps_malloc` mit `MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL`).
3. **SPI-Bus** `SPI3_HOST` (VSPI) nur schreibend (kein MISO), MOSI 23, SCLK 18,
   DMA-Kanal automatisch, größte Übertragung ein Streifen.
4. **Panel-IO** auf dem Bus: CS 5, DC 2, SPI-Modus 0, 40 MHz, Übertragungsschlange
   der Tiefe 2, Rückruf `on_color_trans_done`, 8-Bit-Befehle und -Parameter. In
   IDF 4.4 ist der Bus-Handle die Host-Nummer als Zeiger.
5. **Panel ST7789** (`esp_lcd_new_panel_st7789`): Reset-Pin 4, 16 Bit je Pixel,
   Farbreihenfolge über `color_space` (RGB, `APP_DISPLAY_BGR` 0; das Panel ist am
   Gerät geprüft RGB, s. [[decisions]]), dann Reset, Init, Invertierung
   (`APP_DISPLAY_INVERT`), Achsen tauschen und spiegeln sowie der Gap nach
   [[#Drehung]], Display an. Der `esp_lcd`-Treiber (IDF 4.4.7) hält das
   Farbreihenfolge-Bit im gespeicherten MADCTL-Wert; Achsentausch und Spiegeln
   ändern nur ihre eigenen Bits. Die Init-Zeile im Log nennt die Farbreihenfolge:
   `display: init ok in … ms (280x240, rot 90, RGB, 40 MHz)`.
6. **Backlight** (GPIO15, an bei HIGH): Ausgang, zunächst aus; der Bildschirm wird
   mit Schwarz gelöscht (Streifen für Streifen durch die eigene Ausgabe), erst danach
   geht das Licht an, damit kein Inhalt des Panel-RAM aufblitzt.

`setBacklight(on)` schaltet nur ein und aus; Dimmen gibt es nicht.

## Schlaf

Für den Light Sleep des Geräts ([[arch_spielablauf#Ruhezustand und Light Sleep]]) schaltet die
HAL das Panel ab und wieder an:

- **`sleep()`:** Licht aus, Display aus (`DISPOFF`), dann das Panel in seinen Schlafmodus
  (`SLPIN`). Der Befehl wartet, bis die noch eingereihten Übertragungen fertig sind; der
  Aufrufer hält den Timer „frame“ vor dem Aufruf an. Es folgen die Wartezeit des ST7789 nach
  `SLPIN` (5 ms), das Lösen des Bits „CS keep active“ der SPI3-Peripherie (`esp_lcd` lässt es
  nach einem Befehl ohne Parameter gesetzt) und das Parken des Chip-Select-Pins (GPIO 5): Er
  wird zum gewöhnlichen GPIO-Ausgang auf HIGH, denn die gesperrte SPI-Peripherie ließe ihn
  im Light Sleep auf LOW und das gewählte Panel läse Rauschen auf SCK/MOSI als Befehle. Zu
  Beginn schreibt `sleep()` die Pin-Pegel und die Register ins Log (`display: sleep pins …`, `regs`, `spi3`).
  Ohne Initialisierung oder im Schlaf tut der Aufruf nichts.
- **`wake()`:** kein `SLPOUT` allein, sondern Hardware-Reset des Panels (solange CS noch auf
  HIGH geparkt ist), das Bit „CS keep active“ lösen, CS an die Peripherie zurückgeben und das
  Panel vollständig neu aufsetzen (Init-Folge, Invertierung, Drehung, Gap, Display an), dann
  den Bildschirm schwarz löschen. **Das Licht bleibt aus:** Das Panel-RAM ist nach dem Reset
  leer, der Nutzer soll das Bild nicht entstehen sehen. Der Aufrufer zeichnet das ganze Bild neu
  (`visu::invalidate()`) und schaltet das Licht nach dem ersten vollständigen Bild mit
  `backlightOnWhenSent()` ein (wartet, bis beide DMA-Puffer wieder frei sind, also das letzte
  Strip beim Panel angekommen ist). `display: wake slept_ms=… ka=… panel=ok|failed pins …
  took_ms=…` steht im Log. Im Wachzustand tut der Aufruf nichts.
- **`asleep()`** meldet den Zustand. Solange das Panel schläft, liefert `acquire()`
  `nullptr`: Es wird nichts gesendet, die Szene zeichnet beim nächsten Mal alles.

### Diagnose des dunklen Displays

Die HAL kann ihren Zustand lesen, um ein dunkles Display nach dem Light Sleep einzugrenzen
(`display::formatPins`, `formatRegs`, `formatSpi` in `src/hal/display.h`; der PC-Simulator liefert feste
Werte bzw. `n/a`):

- **Pins:** Pegel von Licht, Reset, DC und CS (`bl=… rst=… dc=… cs=…`, dazu `bl_out`, das Ausgangsregister
  des Lichts). Dafür schaltet die HAL den Eingangspuffer der Pins ein, sonst ließe sich der Pegel eines
  Ausgangs nicht lesen.
- **Pad-Register:** je Pin (Licht 15, SCK 18, MOSI 23, CS 5, DC 2, RST 4) das IO_MUX-Register,
  die Funktionswahl, die Ausgangswahl der GPIO-Matrix und das Ausgangs-Enable; `drift=` nennt die
  Pins, die vom Schnappschuss abweichen, den `init()` nach dem Hochfahren nimmt.
- **SPI3:** Takt-Freigabe, Reset-Bit und die Register `SPI_CLOCK`, `SPI_USER`, `SPI_PIN`, `SPI_CMD`.

Die Firmware loggt sie bei `init()`, `sleep()`, `wake()`, beim Wecken aus dem Light Sleep
(`power: pins/regs/spi after sleep`) und eine Sekunde nach dem Wecken (`display: check …`, Timer
`wakecheck`, [[arch_firmware#Log-Zeilen]]). Die serielle Debug-Konsole bietet dazu den Befehl `disp`
([[arch_firmware#Konsole]]); er braucht ein bereites Display und weckt nichts über das hinaus,
was jede serielle Zeile weckt.
Hinter dem Befehl stehen `Display::diagFill` (ganzer Bildschirm in einer Farbe über den rohen
Streifen-Pfad, ohne LUXEL), `diagReinit` (Hardware-Reset, Neuaufbau, schwarz, Licht an),
`diagBacklightDrive` (Licht-Pad wieder als gewöhnlicher Ausgang) und `diagRestoreSpiPads` (SCK und
MOSI zurück auf die Registerwerte nach `init()`).

## DMA-Puffer

Der Vertrag der Ausgabe ([[spec_visu#Ausgabe über luxel::SceneOutput]]) gilt hier
streng: Auf jedes `acquire()` folgt genau ein `send()`, bevor das nächste
`acquire()` kommt; `window()` steht dazwischen.

- **`acquire()`** nimmt ein Token der Zählsemaphore (bis zu 200 ms; ein
  Streifen braucht rund 2 ms) und liefert den nächsten Puffer. Die DMA-Übertragungen
  enden in der Reihenfolge, in der sie eingereiht wurden; deshalb ist der freie
  Puffer immer der am längsten zurückliegende, und die Puffer wechseln sich ab.
  Bleibt die Fertig-Meldung aus (Zeitüberschreitung), steht `display: timeout
  waiting for a free DMA buffer` als Fehler im Log und die HAL fährt mit dem
  nächsten Puffer fort: ein zerrissener Streifen ist besser als ein Absturz des
  Renderers. Ohne Initialisierung liefert der Aufruf `nullptr`; die Szene bricht
  dann ab und sendet beim nächsten Zeichnen alles.
- **`window(x, y, w, h)`** merkt das Zielfenster der folgenden Pixel.
- **`send(buffer, pixels)`** prüft, dass ein Fenster gesetzt ist, `pixels` genau
  `w * h` und höchstens ein Streifen (`luxel::kStripPixels`) ist und dass der
  Puffer der zuletzt geholte ist. Bei einem Verstoß steht
  `display: send rejected (count=… window=…)` im Log, der Puffer geht zurück (`giveBackLast`) und nichts wird gesendet. Sonst
  ruft die HAL `esp_lcd_panel_draw_bitmap` (Endkoordinaten exklusiv): Der Aufruf
  sendet erst das Adressfenster als kurze Befehle (und wartet dafür, bis die
  vorige Farbübertragung fertig ist), reiht dann die Pixel als DMA-Übertragung ein
  und kehrt zurück. Die Fertig-Meldung gibt das Token zurück; erst dann darf der
  Puffer wieder beschrieben werden.
- Die Fertig-Meldung kommt nur für Farbübertragungen, nicht für die kurzen
  Befehle; sie liegt im IRAM (`IRAM_ATTR`).

## Panel-Geometrie

Größe und runde Ecken des Bildes stehen an einer Stelle: `src/hal/panel.h`
(Namespace `panel`: `kWidth` 280, `kHeight` 240, `kCornerRadius` 26,
`isVisible(x, y)`), plattformneutral und im PC-Programm nutzbar (Ziel
`//src/hal:panel`). `display.cpp` und `visu.cpp` binden ihre Größen per
`static_assert` daran; der Vertrag steht in [[spec_visu#Panel-Geometrie]]. Die HAL
selbst zeichnet nichts außer dem schwarzen Löschen in der Initialisierung
([[#Initialisierung]], Schritt 6); alles Weitere kommt von `visu`.
