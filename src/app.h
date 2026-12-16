// Application wiring: serial/logging, scheduler, timers. main.cpp only calls boot() and run().
#pragma once

#include "src/core/sched/sched.h"

namespace app {

// Once from setup(): serial port, logger (boot marker), memory report, display (cleared to
// black), time (src/timekeeping: first sync, then the timer "timesync" once a day), serial
// commands (src/commands, timer "serial"), buttons (timer "buttons", polled every 10 ms),
// timers: "alive" (one log line per second with screen, pet picture, frame counters, UTC/local time
// and its quality), and right away PoC 2 of the game (screen machine src/core/ui on the pet model
// src/core/pet; shown through src/visu with the timer "frame", skipped with a warning if the display
// failed): buttons L/R choose the egg, M takes it; the egg lies 5 s, hatches, and the pet then changes
// every 10 s (timer "pet", also in menu and status view); M in the room opens the action menu, L the status
// view; L+R held for 5 s at the end of the pet starts over. After APP_IDLE_TIMEOUT_S without a press the
// display goes off and the device goes to light sleep (src/hal/power); a button or the serial port wakes it,
// the pet is caught up for the time asleep, the first press only wakes. Log lines: "game: ...", "ui: ...",
// "power: ..." (formats in src/app.cpp).
void boot();

// One pass of loop(): runs the due timers, then waits until the next one is due (awake: power::idle; display
// off: light sleep until a waking timer is due or a wake source fires).
void run();

// The one scheduler of the firmware (time source: esp_timer_get_time).
sched::Scheduler& scheduler();

// True once the display was brought up successfully in boot().
bool displayReady();

}  // namespace app
