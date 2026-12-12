// Firmware: loggt nur ueber NexLogMonitor (//libs/NexLogMonitor), nie per Serial.print.
// Log::setGlobalOutputDev(&Serial) schreibt beim ersten Aufruf den Boot-Marker
// "#NEXLOG BOOT reason=..." (info-Kanal), an dem der debugMonitor den Boot erkennt.

#include <Arduino.h>
#include <Log/Log.h>
#include "app_config.h"  // APP_SERIAL_BAUD, APP_GREETING (h/app_config.h)

static unsigned long counter = 0;

void setup() {
  Serial.begin(APP_SERIAL_BAUD);
  Log::setGlobalOutputDev(&Serial);
}

void loop() {
  Log::info << APP_GREETING << " #" << counter << Log::endd;
  counter++;
  delay(1000);
}
