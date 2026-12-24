// Application wiring: serial/logging, scheduler, timers. main.cpp only calls boot() and run().
#pragma once

#include "src/core/pet/from_game.h"
#include "src/core/sched/sched.h"

namespace display {
class Display;
}

namespace minigame {
struct Entry;
}

namespace app {

// Once from setup(): serial port, logger (boot marker), memory report, display (cleared to
// black), time (src/timekeeping: first sync, then the timer "timesync" once a day), serial
// commands (src/commands, timer "serial"), buttons (timer "buttons", polled every 10 ms),
// timers: "alive" (every second; one log line with screen, pet picture, the values of the game, frame counters, UTC/local
// time and its quality, unless switched off with "alive off"; once a minute of awake time the line "health: ..."), and right away
// the game: the game core on the device (src/gameplay: the console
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

// The display of the firmware, for the diagnostics command "disp" (src/commands).
display::Display& displayDevice();

// The whole picture anew: visu redraws everything, the next frame step is due at once (no effect without visu or while the display is off).
void redrawAll();

// A serial line arrived: a person is active, the idle time starts anew (no effect while the display is off).
void noteActivity();

// Command "alive on|off": switches the writing of the line "alive" (once a second) until the restart; after the boot it is APP_ALIVE_LOG
// (h/app_config.h). Everything else that happens once a second goes on.
void setAliveLog(bool on);

// Command "health": writes the line "health: ..." of the running window at once (same format, span and awake = the time so far) and starts a
// new window.
void writeHealth();

// Command "minigame bench": requests the frame rate measurement (src/minigame_bench). From the next pass of run() on it has the loop
// to itself (no timers) until it is over; then the screen of before comes back. Busy: the measurement runs; RoundRunning: a round of a
// minigame runs; Playing: the menu entry Play runs (the walk to the Playroom and its round).
enum class BenchStart : uint8_t { Ok, NoDisplay, DisplayOff, Busy, RoundRunning, Playing };
BenchStart startMinigameBench(uint32_t secondsPerStage);

// Command "minigame run|demo": requests a round (src/minigame_run) of the game, which has the loop to itself like the measurement. The
// entry must stay valid (an entry of the registry). RoundRunning: a round runs already; BenchRunning: the measurement runs; Playing: the
// menu entry Play runs.
enum class RoundStart : uint8_t { Ok, NoDisplay, DisplayOff, RoundRunning, BenchRunning, Playing };
RoundStart startMinigame(const minigame::Entry& entry, uint32_t seed, bool demo);

// Command "minigame result": a fixed result (0-100) for the menu entry Play, which then books it at once like without a minigame (no
// round); -1 = real (the round is played). In RAM only: real after every start.
void setFixedPlayResult(int percent);
int fixedPlayResult();

// Debug (command "room"): shows the pet in this room instead of current_room of the game until clearDebugRoom() (a result of the game
// waits for no walk then: its time starts at once). Shows the state again at once.
void setDebugRoom(pet::Room room);
void clearDebugRoom();
// The room set with setDebugRoom(), false without one (then room is not touched).
bool debugRoom(pet::Room& room);
// What visu shows of the rooms, for the reply of the command "room": the room drawn now and whether the pet is on its way.
pet::Room shownRoom();
bool shownInTransit();

}  // namespace app
