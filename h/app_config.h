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

/* Idle time: after this many seconds without a button press (real or virtual) or serial line the display goes off and the
 * device goes to light sleep (src/app.cpp, src/hal/power). A constant of the build: another value means rebuild and flash;
 * the firmware logs it at the start ("game: started, ... idle=20 s"). 20 s is the value for testing; in the game it is 120. */
#define APP_IDLE_TIMEOUT_S 20

/* Game clock start (src/gameplay.cpp): the minute of the day (0-1439) the game clock starts at when the egg is taken.
 * 600 = 10:00, always the same, so that the device test is repeatable. -1 = the local_time of that moment (and without
 * a valid world_time the default of the balancing parameter simulation.start_uhrzeit, 15:00). The game time then runs at
 * real time x factor (APP_GAME_SPEED after the boot, serial command "time speed <n>"). */
#define APP_GAME_START_CLOCK 600

/* Game speed after every boot (src/gameplay.cpp): game time = real time x factor, 0 = paused, at most 1440. 1 is the value of the
 * game; a larger one (e.g. 5) is for trying it out. The serial command "time speed <n>" changes it until the restart. The time with the
 * device off always counts as real time. */
#define APP_GAME_SPEED 1

/* Seed of the random numbers of a life (the game core, src/core/game). 1, always the same, so that a life is
 * repeatable and can be compared with the simulator (tests/usecases). -1 = a hardware random number
 * (esp_random()) at every start. The seed is logged ("game: life start ... seed=<n>"). */
#define APP_GAME_SEED 1

/* Line "alive #n ..." once a second in the log (src/app.cpp): 1 = on after the boot, 0 = off. The serial command "alive on|off"
 * switches it until the restart. */
#define APP_ALIVE_LOG 0

/* RTC DS3231 on I2C (battery-backed clock, address 0x68; the module also carries an EEPROM at 0x57). Driven through
 * the I2C driver of the IDF (libs/WorldTime, Ds3231), not through Wire. Short timeouts keep the boot from hanging
 * when the module is not fitted. */
#define APP_RTC_SDA        21
#define APP_RTC_SCL        22
#define APP_RTC_ADDR       0x68
#define APP_RTC_I2C_PORT   0       /* I2C_NUM_0 */
#define APP_RTC_I2C_HZ     100000
#define APP_RTC_TIMEOUT_MS 30      /* limit of one bus transfer */

/* Time sync (libs/WorldTime): at boot, then every night at APP_TIME_SYNC_HOUR:APP_TIME_SYNC_MINUTE local_time (Europe/Berlin;
 * if that time does not exist on a day because of the change to daylight saving time, at the first time after it; if it exists
 * twice, only the first time). As long as no world_time is known there is no local time to wait for: then the sync is repeated
 * after APP_TIME_SYNC_INTERVAL_S. The next date is worked out again after every sync. */
#define APP_TIME_SYNC_HOUR       2
#define APP_TIME_SYNC_MINUTE     0
#define APP_TIME_SYNC_INTERVAL_S 86400 /* 24 h, fallback while no world_time is known */
/* A sync that moves world_time by more than this many seconds is reported as a jump (warning in the log). */
#define APP_TIME_JUMP_THRESHOLD_S 5
#define APP_RTC_PROBE_INTERVAL_S 60    /* while the RTC is missing: probe it this often (one bus transfer), sync when it appears */
#define APP_NTP_SERVER_1         "pool.ntp.org"
#define APP_NTP_SERVER_2         "time.google.com"
#define APP_NTP_TIMEOUT_MS       10000 /* limit of one NTP query (after the connection is up) */

/* WLAN (src/hal/wlan): only used to fetch ntp_time when the RTC is missing or invalid, and for the serial command
 * "time ntp". APP_WLAN_STATUS: 1 = enabled, 0 = disabled (never initialised, src/timekeeping makes no NTP query).
 * It is NOT defined here: it is a per-machine setting. Source: the environment variable
 * APP_WLAN_STATUS (enabled|disabled|1|0, default enabled), normally set in the git-ignored .env.local.ps1 (setup.ps1
 * -WlanStatus), turned into -DAPP_WLAN_STATUS=0/1 by the repository rule tools/config/local_config.bzl and passed on by
 * the dependency @local_config//:config (targets that read it must depend on it, see src/BUILD.bazel, src/hal/BUILD.bazel).
 * Switching means rebuilding (Bazel does it by itself when the variable changes) and flashing. */
#ifndef APP_WLAN_STATUS
#error "APP_WLAN_STATUS is not defined: add the dependency @local_config//:config to the target (per-machine setting, see above)"
#endif
/* Blocking wait for SSID and for the password on the serial port when the stored credentials are missing or do not
 * work (only at boot and for "time ntp"), per input, in seconds. After the timeout the firmware goes on without WLAN. */
#define APP_WLAN_PROMPT_S 30
/* Limit for connecting to the access point and getting an IP address, in seconds. */
#define APP_WLAN_CONNECT_TIMEOUT_S 15

#endif /* APP_CONFIG_H */
