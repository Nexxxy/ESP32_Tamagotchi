// Application wiring: serial/logging, scheduler, timers. main.cpp only calls boot() and run().
#pragma once

#include "src/core/sched/sched.h"

namespace app {

// Once from setup(): serial port, logger (boot marker), memory report, display (cleared to
// black), buttons (timer "buttons", polled every 10 ms), timers: "alive" (one log line per
// second with the frame counters), and right away the visualization demo on src/visu
// ("frame"; skipped with a warning if the display failed): the room with a cat, no automatic
// changes; button R changes the species, L the heaps of poo, M the lamp.
void boot();

// One pass of loop(): runs the due timers, then waits until the next one is due.
void run();

// The one scheduler of the firmware (time source: esp_timer_get_time).
sched::Scheduler& scheduler();

// True once the display was brought up successfully in boot().
bool displayReady();

}  // namespace app
