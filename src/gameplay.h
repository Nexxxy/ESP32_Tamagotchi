// The game on the device (namespace gameplay), PoC 4: owns the game core behind the serial console
// (tama::console::Console), the game clock (gametime::GameClock), the one-shot overlays (hatching, evolution and the result
// pictures of the buttons' actions) and what the screen needs from the core (picture of the pet, lamp, heaps, status values,
// the symbol of a refusal, time of day for the window).
//
// The app (src/app.cpp) owns the screens (ui::Machine), the pet picture model (pet::Pet), visu, buttons and sleep; it tells
// this module when the player took an egg (startLife), when the pet was reset (stopLife), when the device woke from light
// sleep (catchUp), what the player did with the buttons (act, look), and gets told through Hooks when something on the screen
// changed or a result picture ended.
//
// Every serial line goes to the console first (execute()); commands the console does not know reach the firmware commands in
// src/commands.cpp (that is the console's Host). One reply line per command, written as a log line:
//   "> ok ...", "> err <command>: <text>", events "#evt <game minute> <name> ..." (event stream on from the boot).
//
// Timers of this module (both one-shot, wakes = false, so only a waking timer or a wake source ends the light sleep):
//   "gameminute"  at the next whole game minute of the game clock (not with speed 0, no life or after its end): advances the
//                 core by the minutes that are due and shows the result; plans itself anew.
//   "overlay"     real time kHatchMs / kEvolutionMs after a stage change, kEatingMs / kBathMs / kMedicineMs / kRefuseMs after an
//                 action of the buttons (the result picture): the picture goes back to the state of the core. A hatching or an
//                 evolution replaces a running result picture (the app is told: Hooks::resultEnded()); an action does not
//                 replace a running hatching or evolution (it takes effect, but shows no result picture).
//
// Log lines (formats in src/gameplay.cpp): "game: life start ...", "game: pet=<picture> (<state>) min=.. clock=..",
// "game: poo=..", "game: lamp=..", "game: speed=..", "game: catch-up ...", and one line per action of the buttons:
//   game: act=feed done woke=0 -> PET_EATING          the action took effect; the state is the picture that follows (the
//                                                      result picture, or what the core shows now)
//   game: act=play refused=play_fitness symbol=tired  the action was refused: reason and symbol (none: head shake only or no picture)
// Actions: look feed cake play bath clean clean_all medicine light_off light_on light_toggle daycare_in daycare_out wake.
// Reasons: no_life no_minute dead egg full cake_not_possible play_hp play_fitness play_hungry bath_clean no_poop poop_index
// medicine_deficit medicine_not_sick medicine_active light_still_day light_already_off light_already_on already_in_daycare
// not_in_daycare daycare_too_short. Symbols: none hunger boredom dirt full tired weak clean no_poo still_day clock disease sick zzz cross.
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/core/console/console.h"
#include "src/core/pet/pet.h"
#include "src/core/sched/sched.h"
#include "src/visu/symbol.h"

namespace gameplay {

// What changed on the screen (bit mask for Hooks::changed()).
enum Change : uint8_t {
    kPicture = 1,  // the picture of the pet (stage or state)
    kLamp = 2,     // lamp on/off (lampOn())
    kPoo = 4,      // number of heaps (poopCount())
    kStatus = 8,   // a value of the status view (status())
    kSymbol = 16   // the symbol of a refusal (resultSymbol())
};

// Implemented by the app.
class Hooks {
public:
    // The console started a life (command start/reset): feed ui::Event::LifeStarted into the screen machine (it starts the
    // pet). Called inside execute().
    virtual void lifeStartedByConsole() = 0;
    // Something changed on the screen: update visu (picture, lamp, heaps, status view) as far as it is shown.
    virtual void changed(uint8_t changes) = 0;
    // The result picture of an action is over (its time ran out, or a hatching or an evolution replaced it, or the pet died):
    // feed ui::Event::ResultDone into the screen machine. Called after changed().
    virtual void resultEnded() = 0;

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

// What one action of the buttons did.
struct ActOutcome {
    bool done = false;     // the action took effect
    bool picture = false;  // a result picture runs now (the app feeds ui::Event::ResultShown into the screen machine)
};

// One care action of the player with the buttons (menu entry or R in the room): Console::act() with the skill 1 (playing counts as
// fully succeeded), then the picture follows (refresh) and the timers are planned anew. Starts the result picture for feeding, bathing,
// medicine and every refusal that has a reason the buttons can reach (not for playing, cleaning and the lamp, which show none); the
// symbol of a refusal comes with it. One log line (see above). Without a life it does nothing.
ActOutcome act(tama::console::Action action);

// The player looked at the pet (every press of a button, real or virtual, also one that has no effect on the screen; the press that
// woke the display, after catchUp()): Console::act(Look). Logs "game: look" at debug level when it counted; a refusal (egg, no game
// minute yet, dead) is ignored without a log line.
void look();

// The symbol of the refusal whose result picture runs, None otherwise.
visu::Symbol resultSymbol();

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
