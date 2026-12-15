/*
 * Application settings (own headers live in h/).
 *
 * Included without a path prefix: #include "app_config.h" (target //h:headers, -Ih).
 * Display values: docs/arch/arch_hardware.md#Display (panel settings proven in the PV-Monitor
 * project; the pins CS and BL differ from it).
 */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* Baud rate of the serial output (Serial.begin). */
#define APP_SERIAL_BAUD 115200

/* Display ST7789 (SPI, VSPI pins), wiring: docs/arch/arch_hardware.md */
#define APP_DISPLAY_PIN_MOSI 23
#define APP_DISPLAY_PIN_SCK  18
#define APP_DISPLAY_PIN_CS   5
#define APP_DISPLAY_PIN_DC   2
#define APP_DISPLAY_PIN_RST  4
#define APP_DISPLAY_PIN_BL   15 /* backlight, on at HIGH */

#define APP_DISPLAY_SPI_HZ   40000000 /* SPI clock, 40 MHz */
/* Logical (rotated) screen size in pixels, as the graphics engine sees it. */
#define APP_DISPLAY_WIDTH    280
#define APP_DISPLAY_HEIGHT   240
/* Rotation of the image relative to the panel's native portrait orientation (240x280),
 * counter-clockwise in degrees: 0, 90, 180 or 270. 90 = the image top lies on the native left
 * edge of the panel. WIDTH/HEIGHT above must match (swapped for 90/270). */
#define APP_DISPLAY_ROTATION 90
/* Native GRAM row offset of the panel: the 240x280 glass uses the GRAM rows 20..299 of 320
 * (centered, 20 spare rows on both sides), independent of the rotation. */
#define APP_DISPLAY_NATIVE_ROW_OFFSET 20
/* Color order of the panel: 0 = RGB, 1 = BGR (MADCTL bit 3). This panel is RGB order, verified
 * by a photo of the test pattern (with 1, red and blue were swapped). */
#define APP_DISPLAY_BGR      0
#define APP_DISPLAY_INVERT   1    /* color inversion on (INVON) */

/* Buttons L/M/R (left/middle/right). GPIO34/35/39 are input-only without internal pull-up: external
 * 10 kOhm to 3.3 V, so the pin reads HIGH released and LOW pressed. The assignment of the pins to
 * left/middle/right is verified on the device (pressing each button and reading the log). */
#define APP_BUTTON_PIN_L 35
#define APP_BUTTON_PIN_M 34
#define APP_BUTTON_PIN_R 39

#endif /* APP_CONFIG_H */
