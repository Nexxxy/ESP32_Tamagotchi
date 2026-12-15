// Firmware entry point: all wiring lives in src/app.cpp.

#include "src/app.h"

void setup() { app::boot(); }

void loop() { app::run(); }
