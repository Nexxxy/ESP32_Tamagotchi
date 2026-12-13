/*
 * Application settings (own headers live in h/).
 *
 * Included without a path prefix: #include "app_config.h" (target //h:headers, -Ih).
 * Display values: docs/arch/arch_hardware.md#Display (proven in the PV-Monitor project).
 */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* Baud rate of the serial output (Serial.begin). */
#define APP_SERIAL_BAUD 115200

/* Display ST7789 (SPI, VSPI pins), wiring: docs/arch/arch_hardware.md */
#define APP_DISPLAY_PIN_MOSI 23
#define APP_DISPLAY_PIN_SCK  18
#define APP_DISPLAY_PIN_CS   15
#define APP_DISPLAY_PIN_DC   2
#define APP_DISPLAY_PIN_RST  4
#define APP_DISPLAY_PIN_BL   22 /* backlight, on at HIGH */

#define APP_DISPLAY_SPI_HZ   40000000 /* SPI clock, 40 MHz */
#define APP_DISPLAY_WIDTH    240
#define APP_DISPLAY_HEIGHT   280
#define APP_DISPLAY_ROW_OFFSET 20 /* the panel uses GRAM rows 20..299 of 320 */
#define APP_DISPLAY_BGR      1    /* color order BGR (verified on the panel) */
#define APP_DISPLAY_INVERT   1    /* color inversion on (INVON) */

#endif /* APP_CONFIG_H */
