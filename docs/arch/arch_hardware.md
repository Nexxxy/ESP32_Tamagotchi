---
type: arch
topic: hardware
status: aktuell
---

# Hardware: Verdrahtung und Stromversorgung

Ist-Stand der Schaltung: welche Bauteile an welchen Pins des ESP32 hängen und
wie das Gerät mit Strom versorgt wird. Präsens, datumsfrei. Was nicht gesichert
ist, steht gekennzeichnet in [[#Offene Punkte]] — nicht als Tatsache. Die
Display-Pins MOSI, SCK, DC und RES sowie die Panel-Einstellungen sind am Aufbau
des Schwesterprojekts „ESP32 PV-Monitor“ (gleiches Board, gleiches Display)
bestätigt; CS und Backlight liegen auf anderen Pins als dort. Die gesamte
Belegung (Display, Uhr, Tasten) ist am Board geprüft. Die Tasten L, M und R aus Spielersicht beschreibt
[[konzept_spiel_bedienung]]; die Firmware-Seite der Tasten steht in
[[arch_firmware#Tasten]], das Build-Target in [[arch_build_firmware]].

Die interaktive Darstellung (SVG-Schaltplan mit Umschalter für beide
Board-Layouts, Bewertung, Pinbelegung) liegt als eigenständige Seite neben
dieser Note: [schaltplan.html](schaltplan.html) — Doppelklick im Browser, keine
Installation, keine Netzverbindung. Diese Seite ist das Original des Schaltplans;
diese Note gibt ihren Inhalt als Text wieder. Der Schaltplan wurde aus einem KiCad-Bild gelesen; Stellen, die dort nicht
eindeutig zu erkennen waren, sind unten als offen markiert. Das Uhr-Modul steht
nicht im KiCad-Bild; die Schaltplan-Seite führt es zusätzlich.

## Bauteile

| Bauteil | Aufgabe |
|---|---|
| ESP32-Board (NodeMCU-32S, Modul ESP32-WROOM-32) | Liest die Taster, steuert das Display, schickt dem MP3-Modul Befehle |
| 3 Taster (L, M, R) | Verbinden beim Drücken den Pin mit GND; je ein 10-kΩ-Widerstand nach 3,3 V hält den Pin sonst auf HIGH |
| TFT-Display ST7789 | Farbbildschirm; Bilddaten über SPI (Daten und Takt) plus vier Steuerleitungen |
| MP3-Modul | Spielt Tondateien von einer SD-Karte ab, eingebauter Verstärker für den Lautsprecher |
| Lautsprecher | Nur an SPK+ und SPK− des MP3-Moduls; 4 bis 8 Ω, höchstens 3 W |
| Uhr-Modul (RTC) DS3231, Bauform ZS-042, mit Knopfzelle | Echtzeituhr, läuft bei ausgeschaltetem Gerät weiter (nötig für Tag und Nacht und für die Dauer der Aus-Zeit, s. [[konzept_spiel_tag#Wenn das Gerät aus ist]]); temperaturkompensiert, rund ±2 ppm; I²C-Adressen 0x68 (Uhr) und 0x57 (EEPROM AT24C32 auf dem Modul); SQW und 32K unbeschaltet |
| Akku (3,7 V) und Lademodul (USB-C) | Lädt und schützt den Akku; Ausgang ist die Akkuspannung (3,0 bis 4,2 V), kein 5-V-Ausgang |
| Kondensator 3,3 µF am Pin EN | Automatischer Reset beim Flashen; bei einem Elko liegt der Plus-Pol an EN |

Das maßgebliche Board ist das **NodeMCU-32S mit 2 × 19 = 38 Pins** (klassischer
ESP32, kein S3). Das **30-Pin-Layout (2 × 15, ESP32 DevKit)** dient nur dem
Vergleich, siehe [[#Board-Layouts]].

## Pinbelegung

Gilt für beide Board-Layouts, denn die GPIO-Nummern sind gleich.

| ESP32-Pin | Geht an | Aufgabe |
|---|---|---|
| GPIO39 | Taste R (rechts) | Eingang, 10 kΩ nach 3,3 V |
| GPIO34 | Taste M (Mitte) | Eingang, 10 kΩ nach 3,3 V |
| GPIO35 | Taste L (links) | Eingang, 10 kΩ nach 3,3 V |
| GPIO23 | Display SDA | Bilddaten (SPI MOSI) |
| GPIO18 | Display SCL | Takt (SPI SCK) |
| GPIO15 | Display BLK | Hintergrundbeleuchtung (an bei HIGH) |
| GPIO4 | Display RES | Display zurücksetzen |
| GPIO2 | Display DC | Umschalten Befehl / Bilddaten |
| GPIO5 | Display CS | Display auswählen |
| GPIO17 (TX2) | MP3-Modul RX | Befehle an das MP3-Modul |
| GPIO16 (RX2) | MP3-Modul TX | Antworten vom MP3-Modul |
| GPIO21 | Uhr-Modul SDA | I²C-Daten der Uhr |
| GPIO22 | Uhr-Modul SCL | I²C-Takt der Uhr |
| EN | 3,3 µF nach GND | Automatischer Reset beim Flashen |
| 3V3 | Display VCC, Taster-Widerstände, Uhr-Modul VCC | 3,3-V-Versorgung |
| 5V (beim DevKit „VIN") | 5-V-Netz, MP3-Modul VCC | Versorgung des MP3-Moduls |
| GND | alle Bauteile | gemeinsame Masse |

Die Verdrahtung im Einzelnen:

- **Taster:** GPIO34, 35 und 39 sind reine Eingangspins ohne internen Pull-up.
  Die drei externen 10-kΩ-Widerstände nach 3,3 V sind deshalb nötig. Ungedrückt
  liest der ESP32 HIGH, gedrückt LOW (Taster schaltet nach GND). Diese Pins
  können den ESP32 aus dem Tiefschlaf wecken. Die Zuordnung L = GPIO35,
  M = GPIO34 und R = GPIO39 ist am Gerät ermittelt (jede Taste gedrückt, die
  Log-Zeile gelesen); sie steht in `h/app_config.h` (`APP_BUTTON_PIN_L/M/R`).
- **Display:** SDA an GPIO23 (MOSI) und SCL an GPIO18 (SCK) sind die schnellen
  SPI-Pins des ESP32 (Port VSPI). VCC liegt an 3V3, GND an Masse. Die vier
  Steuerleitungen: CS an GPIO5, DC an GPIO2, RES an GPIO4, BLK an GPIO15 (die
  Beleuchtung ist bei HIGH an). MISO ist nicht verdrahtet, das Display wird nur
  beschrieben, nie gelesen. Die Belegung ist am Board geprüft, Details in
  [[#Display]].
- **MP3-Modul:** hängt an der zweiten seriellen Schnittstelle (UART2). Die
  Leitungen laufen über Kreuz: TX2 (GPIO17) an RX des Moduls, RX2 (GPIO16) an
  TX. VCC liegt am 5-V-Netz. Der USB-Anschluss zum Flashen bleibt frei.
- **Uhr-Modul (RTC):** hängt am I²C-Bus, SDA an GPIO21, SCL an GPIO22 (beides
  die Arduino-Standard-Pins für I²C); VCC liegt an 3V3, GND an Masse. Am Board
  geprüft: Der I²C-Scan findet die Uhr (0x68) und das EEPROM des Moduls (0x57),
  der Oszillator läuft, das Oszillator-Stopp-Bit (OSF) ist 0 (die Batterie hat
  gehalten), die Temperatur ist plausibel. VCC gehört an 3V3, nicht an 5V: Das
  Modul hat eigene Pull-ups an SDA und SCL, an 3,3 V ziehen sie die Leitungen
  nur auf 3,3 V, das verträgt der ESP32. Die Wahl der Pins und des Bausteins
  steht in [[decisions]]. Die Firmware spricht den Baustein an: `libs/WorldTime`
  (Adapter `Ds3231`) über den I²C-Treiber der IDF, nicht über Wire, mit den Werten
  `APP_RTC_SDA` 21, `APP_RTC_SCL` 22, `APP_RTC_ADDR` 0x68, `APP_RTC_I2C_PORT` 0
  (I2C_NUM_0), `APP_RTC_I2C_HZ` 100 kHz und `APP_RTC_TIMEOUT_MS` 30 ms je Übertragung
  in `h/app_config.h` (dazu die interne Pull-up-Option des Treibers, ergänzend zu den
  Pull-ups des Moduls). Ein fehlendes Modul hängt den Start nicht auf: Die Zeit-Lib
  meldet „RTC fehlt“ und probiert es einmal pro Minute wieder. Ist das Oszillator-Stopp-Bit
  gesetzt (Batterie leer oder Modul neu), gilt die RTC als ungültig und wird beim
  nächsten NTP-Abgleich gestellt ([[arch_worldtime]]); WLAN braucht die Firmware nur
  dafür ([[arch_wlan]]).
- **Lautsprecher:** beide Drähte ausschließlich an SPK+ und SPK− des
  MP3-Moduls, keiner an GND (eine Verbindung zu GND kann den Verstärker des
  Moduls beschädigen).
- **Start-Pins:** GPIO2 (DC), GPIO5 (CS) und GPIO15 (BLK) liest der ESP32 beim
  Einschalten aus (Strapping-Pins). GPIO5 bestimmt das SDIO-Timing, hat einen
  internen Pull-up, und CS ruht auf HIGH, das passt. GPIO15 (MTDO) mit LOW
  beim Start würde nur die ROM-Bootmeldungen unterdrücken, auch dort liegt ein
  interner Pull-up. Mit dem Display an diesen Pins startet und flasht das Board
  (am Board geprüft). Im Deep Sleep hält GPIO15 den Pegel (Backlight aus),
  ebenso CS und RES. An GPIO2 hängt zusätzlich die blaue LED des Boards, sie
  flackert mit. Startet das Flashen einmal nicht, ist GPIO2 der erste
  Verdächtige.

## Display

Panel und Ansteuerung sind am funktionierenden Aufbau des Schwesterprojekts
„ESP32 PV-Monitor“ bestätigt (gleiches Board, gleiches Display, dort
`h/tft_setup.h`). Die Tamagotchi-Firmware steuert das Display über die
Display-HAL mit `esp_lcd` (ohne TFT_eSPI): Aufbau, Initialisierung und Drehung
stehen in [[arch_display]], die Werte in `h/app_config.h`. Die Software-Einstellungen
unten sind die **im PV-Monitor-Projekt bewährten Einstellungen** (Bibliothek
TFT_eSPI); die HAL setzt sie über `esp_lcd` um (Invertierung, Zeilen-Offset 20 als
Gap, 40 MHz, MOSI, SCK, DC und RES an denselben Pins) und dreht das Bild ins Querformat
([[arch_display#Drehung]]). Die Farbreihenfolge stellt die HAL über `color_space`
selbst ein: **RGB**, am Panel geprüft (Rot und Blau stimmen,
[[arch_display#Initialisierung]], [[decisions]]).

**Panel (bestätigt):**

- ST7789 mit **240 × 280 Pixel** nativ (Hochformat). Es nutzt die GRAM-Zeilen 20
  bis 299 der üblichen 240 × 320 des Controllers. Die Firmware betreibt es im
  **Querformat 280 × 240**, 90° nach links gedreht, über die Drehung der
  Display-HAL ([[arch_display#Drehung]]); die Pixelzahl des Panels bleibt 240 × 280.
- Die Glasfläche hat gerundete Ecken, Radius auf rund 26 px geschätzt; Pixel in den
  Ecken sind am Gerät nicht zu sehen (`panel::kCornerRadius`, [[spec_visu#Panel-Geometrie]]).
- Display-VCC liegt an 3,3 V, die Hintergrundbeleuchtung (BLK) an GPIO15, an bei
  HIGH.

**Bewährte Software-Einstellungen** (Bibliothek TFT_eSPI 2.5.43):

| Einstellung | Wert |
|---|---|
| Treiber | `ST7789_DRIVER` |
| Größe | `TFT_WIDTH 240`, `TFT_HEIGHT 280` (natives Hochformat; die Bibliothek setzt die Zeilen-Offsets daraus selbst) |
| Farbreihenfolge | `TFT_BGR` (Einstellung der Bibliothek im PV-Monitor; die Display-HAL dieses Projekts braucht RGB, s. o.) |
| Invertierung | Standard der Bibliothek (an, `INVON`) |
| SPI-Takt | 40 MHz |
| Pins (dieses Projekt) | MOSI 23, SCLK 18, CS 5, DC 2, RST 4, BL 15 (aktiv HIGH), MISO −1 |

**Befund: Backlight-Flackern bei WLAN-Modem-Sleep.** Ist beim WLAN der
Modem-Sleep aktiv (Standard des Cores), bricht die 3,3-V-Versorgung durch die
periodischen Aufwachspitzen ein, und das Backlight flackert sichtbar: Display-VCC
und BLK hängen an dieser 3,3-V-Versorgung bzw. an GPIO15. Ohne Modem-Sleep
(`WiFi.setSleep(false)`) verschwindet das Flackern. Für Firmware mit WLAN und
diesem Display ist das relevant. Die Firmware hält das WLAN nur kurz für NTP an
([[arch_wlan]]) und stellt den Modem-Sleep nicht um.

## Stromversorgung

**Betrieb am USB-Kabel.** Die Schaltung funktioniert wie gezeichnet: Der
Spannungsregler auf dem Board macht aus den 5 V vom USB-Anschluss 3,3 V. Der
5V-Pin liefert dann etwa 4,7 V, der 3V3-Pin 3,3 V. Display, Uhr-Modul und
Taster-Widerstände hängen am 3V3-Pin, das MP3-Modul am 5V-Pin. Grenzen: Am
3V3-Pin sind höchstens etwa 250 mA für Zusatzteile einzuplanen (das Display
braucht nur einen Bruchteil); am 5V-Pin begrenzt der USB-Anschluss auf rund
500 mA, das reicht für das MP3-Modul bei normaler Lautstärke.

**Akkubetrieb ist nicht vollständig.** Das Lademodul gibt am Ausgang die
Akkuspannung aus (3,0 bis 4,2 V). ESP32 und MP3-Modul hängen aber am 5-V-Netz,
und dieses Netz hat im Plan keine Quelle; das 4,2-V-Netz des Lademoduls führt
nirgendwohin. Es fehlen:

- ein **5-V-Step-up-Wandler** zwischen OUT+ des Lademoduls und dem 5-V-Netz
  (Empfehlung der Schaltplan-Seite: z. B. MT3608, mindestens 1 A),
- ein **Ein/Aus-Schalter** in dieser Leitung.

Den Akku direkt an den 5V-Pin zu legen reicht nicht: Der Regler auf dem Board
braucht typisch mindestens etwa 4,5 V, sonst stürzt der ESP32 bei etwas
leererem Akku ab.

## Board-Layouts

Auf beiden Boards sitzt derselbe Baustein (ESP32-WROOM-32). Die GPIO-Nummern
sind gleich, deshalb sind Verdrahtung und Firmware identisch und es gibt ein
einziges Build-Target. Unterschiedlich sind nur Pin-Positionen und Aufdrucke.
Beim Verdrahten gilt der Aufdruck auf dem Board, nicht die Position im
KiCad-Plan (der nutzt ein 30-poliges Symbol).

| | 30 Pins · ESP32 DevKit | 38 Pins · NodeMCU-32S |
|---|---|---|
| 3,3-V-Pin | unten rechts | oben links |
| 5-V-Pin | unten links, beschriftet „VIN" | unten links, beschriftet „5V" |
| GND | je einer unten links und rechts | drei: links Mitte, rechts oben, rechts Mitte |
| Aufdruck | „D23", „VN", „TX2", „RX2" | „P23" oder „23", „SVN", „17", „16" |
| Zusätzliche Pins | keine | GPIO0 und sechs Flash-Pins (SD0–SD3, CMD, CLK) |

An die sechs Flash-Pins des 38er-Boards darf nichts angeschlossen werden, sie
gehören zum internen Speicher. Für diese Schaltung sind auf beiden Boards alle
benötigten Pins vorhanden.

Pin-Reihenfolge des NodeMCU-32S (von oben, Antenne, nach unten, USB-Buchse);
fett die in dieser Schaltung belegten Pins:

| | Linke Reihe | Rechte Reihe |
|---|---|---|
| 1 | **3V3** | **GND** |
| 2 | **EN** | **GPIO23** |
| 3 | GPIO36 (SVP) | **GPIO22** |
| 4 | **GPIO39** (SVN) | TX |
| 5 | **GPIO34** | RX |
| 6 | **GPIO35** | **GPIO21** |
| 7 | GPIO32 | GND |
| 8 | GPIO33 | GPIO19 |
| 9 | GPIO25 | **GPIO18** |
| 10 | GPIO26 | **GPIO5** |
| 11 | GPIO27 | **GPIO17** |
| 12 | GPIO14 | **GPIO16** |
| 13 | GPIO12 | **GPIO4** |
| 14 | **GND** | GPIO0 |
| 15 | GPIO13 | **GPIO2** |
| 16 | SD2 | **GPIO15** |
| 17 | SD3 | SD1 |
| 18 | CMD | SD0 |
| 19 | **5V** | CLK |

## Offene Punkte

Diese Punkte sind **nicht gesichert**.

| Punkt | Stand | Was zu prüfen ist |
|---|---|---|
| Lautsprecher-Anschluss | Im Original-KiCad-Plan sah es aus, als läge Minus an GND | Richtig ist nur SPK+/SPK−, kein Draht an GND; am Original prüfen |
| Typ des Lademoduls | Unbekannt | Es gibt Lademodule mit eingebautem 5-V-Wandler; ist das eingesetzte so eines, stimmt nur die Beschriftung „4,2 V" im Plan nicht |
| 5-V-Wandler und Schalter | Fehlen im Plan | Für Akkubetrieb ergänzen, siehe [[#Stromversorgung]] |
| Uhr-Modul | Am Board verdrahtet und geprüft (s. [[#Pinbelegung]]) | Welche Knopfzelle das Modul mitbringt (CR2032 oder LIR2032), ist zu prüfen; davon hängt die Ladeschaltung ab, siehe [[#Empfehlungen aus der Schaltplan-Seite]] |

## Empfehlungen aus der Schaltplan-Seite

Diese Maßnahmen sind **nicht verbaut**, sondern Hinweise zur Absicherung:

- **Elko 470 µF** direkt zwischen VCC und GND des MP3-Moduls: Bei lautem Ton
  zieht das Modul kurzzeitig viel Strom, die Spannung kann einbrechen und den
  ESP32 neu starten.
- **1-kΩ-Widerstand** in der Leitung von GPIO17 zum RX-Pin des Moduls
  verringert Störgeräusche.
- **Ladeschaltung des Uhr-Moduls** (200-Ω-Widerstand und Diode von VCC zur
  Knopfzelle) bei einer CR2032 auslöten: Sie ist für einen Akku vom Typ LIR2032
  gedacht, eine CR2032 darf nicht geladen werden. An 3,3 V wird eine LIR2032
  ohnehin nie voll.
- **Vorwiderstand der Power-LED des Uhr-Moduls** für den Akkubetrieb auslöten:
  Die LED leuchtet ständig und verbraucht dauerhaft Strom.
