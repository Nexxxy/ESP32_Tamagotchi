// The game on the device (namespace gameplay), PoC 3: owns the game core behind the serial console
// (tama::console::Console), the game clock (gametime::GameClock), the one-shot overlays (hatching, evolution) and what the
// screen needs from the core (picture of the pet, lamp, heaps, status values, time of day for the window).
//
// The app (src/app.cpp) owns the screens (ui::Machine), the pet picture model (pet::Pet), visu, buttons and sleep; it tells
// this module when the player took an egg (startLife), when the pet was reset (stopLife) and when the device woke from light
// sleep (catchUp), and gets told through Hooks when something on the screen changed.
//
// Every serial line goes to the console first (execute()); commands the console does not know reach the firmware commands in
// src/commands.cpp (that is the console's Host). One reply line per command, written as a log line:
//   "> ok ...", "> err <command>: <text>", events "#evt <game minute> <name> ..." (event stream on from the boot).
//
// Timers of this module (both one-shot, wakes = false, so only a waking timer or a wake source ends the light sleep):
//   "gameminute"  at the next whole game minute of the game clock (not with speed 0, no life or after its end): advances the
//                 core by the minutes that are due and shows the result; plans itself anew.
//   "overlay"     real time kHatchMs / kEvolutionMs after a stage change: the picture goes back to the state of the core.
//
// Log lines (formats in src/gameplay.cpp): "game: life start ...", "game: pet=<picture> (<state>) min=.. clock=..",
// "game: poo=..", "game: lamp=..", "game: speed=..", "game: catch-up ...".
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/core/pet/pet.h"
#include "src/core/sched/sched.h"

namespace gameplay {

// What changed on the screen (bit mask for Hooks::changed()).
enum Change : uint8_t {
    kPicture = 1,  // the picture of the pet (stage or state)
    kLamp = 2,     // lamp on/off (lampOn())
    kPoo = 4,      // number of heaps (poopCount())
    kStatus = 8    // a value of the status view (status())
};

// Implemented by the app.
class Hooks {
public:
    // The console started a life (command start/reset): feed ui::Event::LifeStarted into the screen machine (it starts the
    // pet). Called inside execute().
    virtual void lifeStartedByConsole() = 0;
    // Something changed on the screen: update visu (picture, lamp, heaps, status view) as far as it is shown.
    virtual void changed(uint8_t changes) = 0;

protected:
    ~Hooks() = default;
};

// Once from the app's boot: the pet model the app shows (set after every game minute), the hooks; the event stream of the
// console goes on. The game clock stands at factor 1.
void init(sched::Scheduler& scheduler, pet::Pet& pet, Hooks& hooks);

// A line from the serial port (or any other source): to the console, then the effects (life started by a command,
// pictures). The console writes the reply line(s) to the log.
void execute(const char* line);

// The player took the egg (M on the egg selection; the screen machine has started the pet): a new life with the constants
// APP_GAME_SEED and APP_GAME_START_CLOCK, the clock starts. Logs "game: life start ...".
void startLife();

// The pet was reset (L+R at its end): the timers stop; the old console life stays untouched until the next life.
void stopLife();

// The device woke from light sleep: runs the game minutes that are due (time slept: elapsedMs, only for the log line)
// and shows the result; before the wake event. Without a life it does nothing.
//   "game: catch-up 35.2 s, 36 min -> CAT_BABY_NORMAL (PET_NORMAL)"
void catchUp(uint64_t elapsedMs);

// Game speed factor (0..1440, 0 = paused). setSpeed() limits to 1440, replans the minute timer and logs "game: speed=<n>".
uint32_t speed();
void setSpeed(uint32_t factor);

// What the screen shows of the game. Without a life: lamp on, no heaps, no time of day.
bool running();         // a life of the console runs (the pet exists and the life has begun)
bool lampOn();
int poopCount();        // heaps lying in the core (the room shows at most visu::kMaxPoo)
// Minute of the day (0..1439) of the game clock as of the last game minute; false without a life or before its first minute.
bool gameMinuteOfDay(int& minuteOfDay);

// Values of the status view, rounded and limited to 0..100; sick = the core's flag.
struct Status {
    uint8_t hp = 0;
    uint8_t satiety = 0;
    uint8_t fitness = 0;
    uint8_t fun = 0;
    bool sick = false;
};
Status status();

// Everything the "alive" line shows, as integers (valid with running()).
struct Info {
    int32_t minute = 0;    // game minute since the start (-1 before the first)
    int32_t clock = 0;     // minute of the day of the game clock
    uint32_t speed = 1;
    int hp = 0, satt = 0, fit = 0, spass = 0, hyg = 0;
    int poo = 0;
};
bool info(Info& out);

// "10:00" for minute 600 (out must hold 6 characters).
void formatClock(char* out, int32_t minuteOfDay);

// The start time of the next life as the app logs it at the boot: "10:00", or "local" (APP_GAME_START_CLOCK < 0).
void startClockText(char* out, size_t size);
// The seed of the next life as the app logs it at the boot: "1", or "hw" (APP_GAME_SEED < 0).
void seedText(char* out, size_t size);

}  // namespace gameplay
