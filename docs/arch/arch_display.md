---
type: arch
topic: system
status: aktuell
---

# Architektur: Display-HAL

Wie das Display am Gerät angesteuert wird: ST7789 über `esp_lcd` am SPI-Bus mit
DMA, zwei Streifenpuffer, Drehung ins Querformat, das Testbild. Ist-Stand,
datumsfrei. Schaltung, Pins und
bewährte Werte: [[arch_hardware#Display]]; die Ausgabe-Schnittstelle, die die HAL
bedient: [[spec_gfx#Ausgabe über PixelSink]]; Verdrahtung in der Firmware:
[[arch_firmware]]; Prüfung am Gerät: [[howto_gfx_preview#Demo am Gerät prüfen]];
das Warum in [[decisions]], die weitere Planung in [[plan_system_gfx]].

## Überblick

`display::Display` (`src/hal/display.h`, `display.cpp`) ist die `gfx::PixelSink`
der Firmware: Die Grafik-Engine holt einen Puffer, füllt ihn mit einem Streifen
RGB565-Pixel (Bytes vertauscht, wie das SPI sie braucht), setzt das Fenster und
schiebt den Puffer in die HAL. Die HAL schickt die Pixel unverändert an das
Panel, ohne zweiten Byte-Tausch. Zwei DMA-Puffer wechseln sich ab: Während
der eine auf dem Bus ist, rendert die Engine den nächsten Streifen.

```text
gfx::Engine -> acquireBuffer() -> füllt Puffer -> setWindow() -> push()
                                                                   |
                           esp_lcd_panel_draw_bitmap  --DMA-->  ST7789 (SPI3_HOST, 40 MHz)
                                                                   |
        Fertig-Meldung (on_color_trans_done, ISR) -> Zählsemaphore -> Puffer wieder frei
```

Alles läuft im Arduino-Loop-Task; nur die Fertig-Meldung läuft im Interrupt. Die
HAL ist nur für den ESP32 gebaut (`//src/hal`, [[arch_firmware]]). Konstanten
(Pins, Takt, Größe, Drehung, Zeilen-Offset, Farbreihenfolge, Invertierung) stehen in
`h/app_config.h`; `static_assert`s binden Breite und Höhe an die Engine
(`gfx::kScreenW`, `kScreenH`), verlangen, dass die Höhe ein Vielfaches der
Streifenhöhe ist, und dass Breite und Höhe zur Drehung passen.

## Drehung

Das Panel ist nativ ein Hochformat (240 × 280). Das Gerät nutzt es im **Querformat
280 × 240**: Die Engine sieht ein Bild mit `kScreenW` 280 und `kScreenH` 240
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
  prüft das. Die Engine selbst kennt nur das Querformat (`screen.h`), die Szenen
  und Sprites sind darauf ausgelegt.
- Steht das Bild am Gerät auf dem Kopf, genügt `APP_DISPLAY_ROTATION` 270
  (dann Breite und Höhe unverändert lassen); Abnahme am Gerät:
  [[howto_gfx_preview#Demo am Gerät prüfen]].

## Initialisierung

`Display::init()` bringt alles in dieser Reihenfolge hoch und räumt bei einem
Fehler alles Erreichte wieder ab (`release`); jeder fehlgeschlagene IDF-Aufruf
steht als `display: <Aufruf> failed: <Fehlername>` im Log, die Funktion liefert
`false`, `acquireBuffer()` liefert danach `nullptr`. Ein zweiter Aufruf nach
Erfolg tut nichts.

1. **Zählsemaphore** (Obergrenze 2, Start 2): Anzahl der Puffer, die nicht auf dem
   Bus sind.
2. **Zwei DMA-Puffer** je 5600 Pixel (11200 Byte) aus dem internen, DMA-fähigen
   RAM (`heap_caps_malloc` mit `MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL`).
3. **SPI-Bus** `SPI3_HOST` (VSPI) nur schreibend (kein MISO), MOSI 23, SCLK 18,
   DMA-Kanal automatisch, größte Übertragung ein Streifen.
4. **Panel-IO** auf dem Bus: CS 15, DC 2, SPI-Modus 0, 40 MHz, Übertragungsschlange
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
6. **Backlight** (GPIO22, an bei HIGH): Ausgang, zunächst aus; der Bildschirm wird
   mit Schwarz gelöscht (Streifen für Streifen durch die eigene Ausgabe), erst danach
   geht das Licht an, damit kein Inhalt des Panel-RAM aufblitzt.

`setBacklight(on)` schaltet nur ein und aus; Dimmen gibt es nicht.

## DMA-Puffer

Der Vertrag der Ausgabe ([[spec_gfx#Ausgabe über PixelSink]]) gilt hier streng:
Auf jedes `acquireBuffer()` folgt genau ein `push()`, bevor das nächste
`acquireBuffer()` kommt; `setWindow()` steht dazwischen.

- **`acquireBuffer()`** nimmt ein Token der Zählsemaphore (bis zu 200 ms; ein
  Streifen braucht rund 2 ms) und liefert den nächsten Puffer. Die DMA-Übertragungen
  enden in der Reihenfolge, in der sie eingereiht wurden; deshalb ist der freie
  Puffer immer der am längsten zurückliegende, und die Puffer wechseln sich ab.
  Bleibt die Fertig-Meldung aus (Zeitüberschreitung), steht `display: timeout
  waiting for a free DMA buffer` als Fehler im Log und die HAL fährt mit dem
  nächsten Puffer fort: ein zerrissener Streifen ist besser als ein Absturz des
  Renderers. Ohne Initialisierung liefert der Aufruf `nullptr`.
- **`setWindow(x, y, w, h)`** merkt das Zielfenster der folgenden Pixel.
- **`push(buffer, count)`** prüft, dass ein Fenster gesetzt ist, `count` genau
  `w * h` und höchstens ein Streifen ist und dass der Puffer der zuletzt
  geholte ist. Bei einem Verstoß steht `display: push rejected (count=… window=…)`
  im Log, der Puffer geht zurück (`giveBackLast`) und nichts wird gesendet. Sonst
  ruft die HAL `esp_lcd_panel_draw_bitmap` (Endkoordinaten exklusiv): Der Aufruf
  sendet erst das Adressfenster als kurze Befehle (und wartet dafür, bis die
  vorige Farbübertragung fertig ist), reiht dann die Pixel als DMA-Übertragung ein
  und kehrt zurück. Die Fertig-Meldung gibt das Token zurück; erst dann darf der
  Puffer wieder beschrieben werden.
- Die Fertig-Meldung kommt nur für Farbübertragungen, nicht für die kurzen
  Befehle; sie liegt im IRAM (`IRAM_ATTR`).

## Testbild

`display::drawTestPattern(sink)` sendet ein Bild aus 280 × 240 Pixeln (Querformat)
Streifen für Streifen durch die Ausgabe, ohne die Engine; es dient dazu, Farben,
Orientierung, Drehung und Offset zu prüfen. Liefert die Ausgabe keinen Puffer
(Display nicht bereit), ist das Ergebnis `false`. Aufbau, Ursprung links oben des
gedrehten Bildes:

- **Rahmen:** 1 Pixel Weiß auf den äußersten Zeilen und Spalten. Alle vier Kanten
  müssen sichtbar sein; ein Zeilen-Offset-Fehler schneidet die obere oder untere
  Linie ab oder verdoppelt sie.
- **Eckbögen:** gelbe Viertelkreise mit dem Radius der runden Ecken
  (`gfx::kCornerRadius`, 26 Pixel) in allen vier Ecken; dort endet der sichere
  Bereich.
- **Orientierungsblock:** weißer Block 30 × 10 Pixel oben links bei x 30 bis 59,
  y 8 bis 17; er muss bei aufrecht gelesenem Bild oben links stehen.
- **Farbbalken:** 16 senkrechte Balken zu je 17 Pixeln (x = 4 + 17·i bis 4 + 17·i + 16,
  also x 4 bis 275, mittig im Bild) in den Zeilen 40 bis 199, Balken i in der Farbe i
  der Grundpalette
  ([[spec_gfx#Palette]]), von links: 1 Schwarz, 2 Weiß, 3 Dunkelgrau, 4 Hellgrau,
  **5 Rot** (x 72 bis 88), 6 Dunkelrot, 7 Orange, 8 Gelb, 9 Grün, 10 Dunkelgrün,
  **11 Blau** (x 174 bis 190), 12 Dunkelblau, 13 Hellblau, 14 Lila, 15 Braun, 16 Rosa.
- Alles andere ist schwarz.

Vertauschte Farbkanäle zeigen sich an Rot und Blau (5. und 11. Balken); eine
falsche Byte-Reihenfolge ergibt Farben, die zu keiner Palettenfarbe passen.
Die Firmware zeigt das Testbild beim Start einige Sekunden, bevor die Engine
übernimmt ([[arch_firmware#Demo]]).
