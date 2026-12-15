// Application wiring: serial/logging, scheduler, timers. main.cpp only calls boot() and run().
#pragma once

#include "src/core/sched/sched.h"

namespace app {

// Once from setup(): serial port, logger (boot marker), memory report, display (cleared to
// black), time (src/timekeeping: first sync, then the timer "timesync" once a day), serial
// commands (src/commands, timer "serial"), buttons (timer "buttons", polled every 10 ms),
// timers: "alive" (one log line per second with screen, pet picture, frame counters, UTC/local time
// and its quality), and right away PoC 1 of the game: egg selection and room (screen machine
// src/core/ui on the pet model src/core/pet; timer "gametick" every 5 s; shown through src/visu with
// the timer "frame", skipped with a warning if the display failed): buttons L/R choose the egg, M
// takes it, L+R held for 5 s at the end of the pet starts over.
void boot();

// One pass of loop(): runs the due timers, then waits until the next one is due.
void run();

// The one scheduler of the firmware (time source: esp_timer_get_time).
sched::Scheduler& scheduler();

// True once the display was brought up successfully in boot().
bool displayReady();

}  // namespace app
