// Application wiring: serial/logging, scheduler, timers. main.cpp only calls boot() and run().
#pragma once

#include "src/core/sched/sched.h"

namespace app {

// Once from setup(): serial port, logger (boot marker), memory report, display (cleared to
// black), time (src/timekeeping: first sync, then the timer "timesync" once a day), serial
// commands (src/commands, timer "serial"), buttons (timer "buttons", polled every 10 ms),
// timers: "alive" (one log line per second with screen, pet picture, the values of the game, frame counters, UTC/local
// time and its quality), and right away PoC 3 of the game: the game core on the device (src/gameplay: the console
// tama::console::Console owns the life, gametime::GameClock turns real time x factor into game minutes; serial lines go
// to the console first), the screens (screen machine src/core/ui on the pet model src/core/pet; shown through src/visu
// with the timer "frame", skipped with a warning if the display failed): buttons L/R choose the egg, M takes it and
// starts the life (game clock APP_GAME_START_CLOCK, seed APP_GAME_SEED); the picture of the pet follows the core (egg,
// hatching, stages, sleep, sick, hungry, ...); M in the room opens the action menu (no effect yet), L the status view with
// the real values; L+R held for 5 s at the end of the pet starts over. After APP_IDLE_TIMEOUT_S without a press or serial
// line the display goes off and the device goes to light sleep (src/hal/power); a button or the serial port wakes it,
// the game is caught up for the time asleep, the first press only wakes. Log lines: "game: ...", "ui: ...",
// "power: ...", the console's reply lines "> ok ..." and events "#evt ..." (formats in src/app.cpp and src/gameplay.cpp).
void boot();

// One pass of loop(): runs the due timers, then waits until the next one is due (awake: power::idle; display
// off: light sleep until a waking timer is due or a wake source fires).
void run();

// The one scheduler of the firmware (time source: esp_timer_get_time).
sched::Scheduler& scheduler();

// True once the display was brought up successfully in boot().
bool displayReady();

// A serial line arrived: a person is active, the idle time starts anew (no effect while the display is off).
void noteActivity();

}  // namespace app
