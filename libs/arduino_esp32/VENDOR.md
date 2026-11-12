# Arduino-Core arduino-esp32 (vendored)

Erzeugt von `tools/ps/vendor-arduino.ps1 -Update` - nicht von Hand aendern.

**Nicht automatisch aktualisieren.** Ein Update laeuft nur bewusst per
`tools/ps/vendor-arduino.ps1 -Update` (nach einer Aenderung des Pins `framework` in
`tools/pio-pins.yaml`); `tools/ps/vendor-arduino.ps1` ohne Parameter prueft die Kopie
gegen `SHA256SUMS` und schreibt nichts. `setup.ps1` ruft das Skript nie auf.

## Herkunft

- Upstream: https://github.com/espressif/arduino-esp32
- Version (aus `cores/esp32/esp_arduino_version.h`): 2.0.17
- `ARDUINO_ESP32_GIT_VER` (aus `cores/esp32/core_version.h`): 0x5e19e086
- PlatformIO-Paket (Pin `framework` in `tools/pio-pins.yaml`): `platformio/framework-arduinoespressif32@3.20017.241212+sha.dcc1105b`
- Commit-Hash-Teil der Paketversion (`+sha.<hash>`): dcc1105b

## Quellpfade und Umfang

`<Framework>` ist der Ordner des PlatformIO-Pakets (`ESP_FRAMEWORK_DIR` in
`.env.local.ps1`, von `setup.ps1` erzeugt).

- `<Framework>/cores/esp32` -> `libs/arduino_esp32/cores/esp32` (103 Dateien)
- `<Framework>/variants/nodemcu-32s` -> `libs/arduino_esp32/variants/nodemcu-32s` (1 Dateien)

Kopiert wird VOLLSTAENDIG: alle Dateien beider Ordner rekursiv und binaergetreu (auch
Header, `libb64/AUTHORS` und `libb64/LICENSE`, Zeilenenden unveraendert), insgesamt
104 Dateien, 608351 Byte. Pruefsummen: `SHA256SUMS` (sha256sum-Format, ordinal nach
Pfad sortiert, nur ueber die kopierten Dateien).

Nicht von Upstream: `BUILD.bazel` (Bazel-Definition, von uns), `VENDOR.md` und
`SHA256SUMS` (vom Skript erzeugt).

## Lizenz

Ermittelt aus den Lizenzvermerken in den Datei-Koepfen (erste 60 Zeilen) der Kopie;
die Zuordnung ist eine Textsuche, keine rechtliche Bewertung. Eine Lizenzdatei fuer
den ganzen Core liegt nicht in den kopierten Ordnern.

- Apache-2.0 (45 Datei(en)):
  - `cores/esp32/FirmwareMSC.cpp`
  - `cores/esp32/FirmwareMSC.h`
  - `cores/esp32/HWCDC.cpp`
  - `cores/esp32/HWCDC.h`
  - `cores/esp32/USB.cpp`
  - `cores/esp32/USB.h`
  - `cores/esp32/USBCDC.cpp`
  - `cores/esp32/USBCDC.h`
  - `cores/esp32/USBMSC.cpp`
  - `cores/esp32/USBMSC.h`
  - `cores/esp32/esp32-hal-adc.c`
  - `cores/esp32/esp32-hal-bt.c`
  - `cores/esp32/esp32-hal-bt.h`
  - `cores/esp32/esp32-hal-cpu.c`
  - `cores/esp32/esp32-hal-cpu.h`
  - `cores/esp32/esp32-hal-dac.c`
  - `cores/esp32/esp32-hal-gpio.c`
  - `cores/esp32/esp32-hal-i2c-slave.c`
  - `cores/esp32/esp32-hal-i2c-slave.h`
  - `cores/esp32/esp32-hal-i2c.c`
  - `cores/esp32/esp32-hal-i2c.h`
  - `cores/esp32/esp32-hal-ledc.c`
  - `cores/esp32/esp32-hal-ledc.h`
  - `cores/esp32/esp32-hal-log.h`
  - `cores/esp32/esp32-hal-matrix.c`
  - `cores/esp32/esp32-hal-matrix.h`
  - `cores/esp32/esp32-hal-misc.c`
  - `cores/esp32/esp32-hal-psram.c`
  - `cores/esp32/esp32-hal-psram.h`
  - `cores/esp32/esp32-hal-rmt.c`
  - `cores/esp32/esp32-hal-rmt.h`
  - `cores/esp32/esp32-hal-sigmadelta.c`
  - `cores/esp32/esp32-hal-sigmadelta.h`
  - `cores/esp32/esp32-hal-spi.c`
  - `cores/esp32/esp32-hal-spi.h`
  - `cores/esp32/esp32-hal-time.c`
  - `cores/esp32/esp32-hal-timer.c`
  - `cores/esp32/esp32-hal-tinyusb.h`
  - `cores/esp32/esp32-hal-touch.c`
  - `cores/esp32/esp32-hal-uart.c`
  - `cores/esp32/esp32-hal-uart.h`
  - `cores/esp32/esp8266-compat.h`
  - `cores/esp32/esp_arduino_version.h`
  - `cores/esp32/firmware_msc_fat.c`
  - `cores/esp32/firmware_msc_fat.h`
- LGPL-2.1-or-later (39 Datei(en)):
  - `cores/esp32/Arduino.h`
  - `cores/esp32/Client.h`
  - `cores/esp32/Esp.cpp`
  - `cores/esp32/Esp.h`
  - `cores/esp32/HardwareSerial.h`
  - `cores/esp32/IPAddress.cpp`
  - `cores/esp32/IPAddress.h`
  - `cores/esp32/IPv6Address.cpp`
  - `cores/esp32/IPv6Address.h`
  - `cores/esp32/MD5Builder.cpp`
  - `cores/esp32/MD5Builder.h`
  - `cores/esp32/Print.cpp`
  - `cores/esp32/Print.h`
  - `cores/esp32/Printable.h`
  - `cores/esp32/Server.h`
  - `cores/esp32/Stream.cpp`
  - `cores/esp32/Stream.h`
  - `cores/esp32/StreamString.cpp`
  - `cores/esp32/StreamString.h`
  - `cores/esp32/WCharacter.h`
  - `cores/esp32/WMath.cpp`
  - `cores/esp32/WString.cpp`
  - `cores/esp32/WString.h`
  - `cores/esp32/base64.cpp`
  - `cores/esp32/binary.h`
  - `cores/esp32/cbuf.cpp`
  - `cores/esp32/cbuf.h`
  - `cores/esp32/esp32-hal-adc.h`
  - `cores/esp32/esp32-hal-dac.h`
  - `cores/esp32/esp32-hal-gpio.h`
  - `cores/esp32/esp32-hal-timer.h`
  - `cores/esp32/esp32-hal-touch.h`
  - `cores/esp32/esp32-hal.h`
  - `cores/esp32/pgmspace.h`
  - `cores/esp32/stdlib_noniso.c`
  - `cores/esp32/stdlib_noniso.h`
  - `cores/esp32/wiring_private.h`
  - `cores/esp32/wiring_pulse.c`
  - `cores/esp32/wiring_shift.c`
- MIT (1 Datei(en)):
  - `cores/esp32/Udp.h`
- gemeinfrei (public domain) (5 Datei(en)):
  - `cores/esp32/libb64/LICENSE`
  - `cores/esp32/libb64/cdecode.c`
  - `cores/esp32/libb64/cdecode.h`
  - `cores/esp32/libb64/cencode.c`
  - `cores/esp32/libb64/cencode.h`
- ohne Lizenzvermerk in der Datei (14 Datei(en)):
  - `cores/esp32/FunctionalInterrupt.cpp`
  - `cores/esp32/FunctionalInterrupt.h`
  - `cores/esp32/HardwareSerial.cpp`
  - `cores/esp32/Tone.cpp`
  - `cores/esp32/apps/sntp/sntp.h`
  - `cores/esp32/base64.h`
  - `cores/esp32/core_version.h`
  - `cores/esp32/esp32-hal-rgb-led.c`
  - `cores/esp32/esp32-hal-rgb-led.h`
  - `cores/esp32/esp32-hal-tinyusb.c`
  - `cores/esp32/io_pin_remap.h`
  - `cores/esp32/libb64/AUTHORS`
  - `cores/esp32/main.cpp`
  - `variants/nodemcu-32s/pins_arduino.h`

libb64 hat eine eigene Lizenzdatei. Woertlich aus der Kopie:

- `cores/esp32/libb64/LICENSE`, die ersten Zeilen:
  `Copyright-Only Dedication (based on United States law)`
  `or Public Domain Certification`
- `cores/esp32/libb64/AUTHORS`, Autor(en):
  `Chris Venter chris.venter@gmail.com http://rocketpod.blogspot.com`
- `cores/esp32/libb64/cdecode.c`, Vermerk:
  `This is part of the libb64 project, and has been placed in the public domain.`
- `cores/esp32/libb64/cencode.c`, Vermerk:
  `This is part of the libb64 project, and has been placed in the public domain.`
