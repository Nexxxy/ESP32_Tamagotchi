#include <Arduino.h>

static unsigned long counter = 0;

void setup() {
  Serial.begin(115200);
}

void loop() {
  Serial.printf("Hello ESP32 NodeMCU #%lu\n", counter);
  counter++;
  delay(1000);
}
