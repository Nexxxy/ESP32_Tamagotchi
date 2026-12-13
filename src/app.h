// Application wiring: serial/logging, scheduler, timers. main.cpp only calls boot() and run().
#pragma once

#include "src/core/sched/sched.h"

namespace app {

// Once from setup(): serial port, logger (boot marker), memory report, demo timer.
void boot();

// One pass of loop(): runs the due timers, then waits until the next one is due.
void run();

// The one scheduler of the firmware (time source: esp_timer_get_time).
sched::Scheduler& scheduler();

}  // namespace app
