/*
 * Einstellungen der Anwendung (Beispiel-Header fuer h/).
 *
 * Eingebunden ohne Pfadpraefix: #include "app_config.h" (Ziel //h:headers, -Ih).
 * Die Werte entsprechen dem PlatformIO-Referenz-Sketch (tools/ref-pio/project/src/main.cpp);
 * src/main.cpp nutzt sie so, dass Code und Strings gleich bleiben.
 */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* Baudrate der seriellen Ausgabe (Serial.begin). */
#define APP_SERIAL_BAUD 115200

/* Text jeder Ausgabezeile; main.cpp haengt " #<Zaehler>" an (String-Literal). */
#define APP_GREETING "Hello ESP32 NodeMCU"

#endif /* APP_CONFIG_H */
