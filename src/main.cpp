#include <Arduino.h>
#include "app_config.h"  // APP_SERIAL_BAUD, APP_GREETING (h/app_config.h)

static unsigned long counter = 0;

void setup() {
  Serial.begin(APP_SERIAL_BAUD);
}

void loop() {
  Serial.printf(APP_GREETING " #%lu\n", counter);
  counter++;
  delay(1000);
}
