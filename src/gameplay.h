// The game on the device (namespace gameplay): owns the game core behind the serial console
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
//   "overlay"     right after the release of a pending stage change (releaseEvolution()) the hatching or evolution picture runs until visu says
//                 it is done (see "Hatching and evolution" below); the timer is only a guard of 10 s (a warning in the log). After an
//                 action of the buttons (the result: feeding, cake, bathing, medicine, playing, cleaning, or a refusal, or the remaining
//                 day care time box) kResultMs / kRefuseMs, but only from the moment the pet has
//                 arrived in the room of the action (see below), not from the action. The overlay PlayWalk (see "Playing") has no time.
//                 At its end the picture goes back to the state
//                 of the core and the pet goes home. A hatching or an evolution replaces a running result (the app is told:
//                 Hooks::resultEnded()); an action does not replace a running hatching or evolution (it takes effect, but shows no
//                 result). A change of the day care mode (hand-over, return) ends a running result as well.
//
// Hatching and evolution (after the release, see "Evolution pending"): the picture ends when visu reports it finished
// (visu::petImageDone() after showing it), not after a fixed time. waitingForImage() says one runs; the app calls imageDone() when visu says so, or at once when nothing can show it (no frames,
// display off, the room is not on the screen: menu, status, egg selection). Cake and feeding both use the overlay Eating: eatingCake()
// tells the app which one runs (the cake in the bowl).
//
// Playing (the menu entry Play with a round of a minigame): beginPlay() checks the rules of the action (Console::check()). Refused: the
// same as ever (act(Play)). Allowed: a sleeping pet is woken (that alone is saved), and the result overlay PlayWalk begins: the pet walks
// to the Playroom. Nothing of the game is booked yet. PlayWalk counts as a result (the death of the pet, a new life, the reset and the day
// care end it like any result) but has no timer. What was allowed at beginPlay() counts: the rules are not asked again, even if the wake or
// the game time of the way has used up what they need. When the pet has arrived (petArrived()) playRoundDue() is true and the app runs the
// round; the core stands still while it does (no timers). At its end finishPlay(skill) books the round like act(Play, skill)
// (Console::bookPlay(); overlay Play in the Playroom, then home), runs the game minutes that are due and saves; cancelPlay() drops it (the
// round does not count, the pet goes home). A power cut during the walk or the round: not counted.
//
// Rooms: while a result runs the pet is in the room of the action, current_room (currentRoom(): Playroom for playing, Kitchen
// for feeding and cake, Utility for cleaning, Bathroom for bathing, Sickroom for medicine). Between the results it rests in Home, and in
// the Sickroom as long as the medicine works (Pet::medicineActive()); if it sleeps there when the medicine wears off it stays until it wakes
// (pet::restsInSickroom(), followed minute by minute through the console's minute hook; the flag is part of the save data). Always Home:
// without a life, after its end, in the egg and in day care. A hatching, an evolution and the day care info stay where the pet rests (the
// room does not change during the animation). A refusal takes place in the room of the refused action (head shake and symbol there, then
// back); one without an action room (the lamp, the day care hand-over and pick-up) where the pet rests. An egg does not walk: while the
// picture shows the egg (also while a hatching is pending) every result, executed or refused, stays in Home. A refusal without a picture (a
// refused cleaning of a sleeping pet) starts no walk. A result starts "waiting for arrival" (waitingForArrival(), no timer); the app tells
// the game when the pet has arrived (petArrived(): visu has finished the walk, or at once when no frames run); then the timer starts.
//
// Day care: the game remembers whether the pet is in day care (inDaycare(): the core is in the mode day care and its life goes on)
// and compares it with the core after every game minute step (advance: also the catch-up, "time warp", "time run": by=max), after an
// action of the buttons (by=buttons) and after a console command "act ..." (by=console). A change is logged, ends a running result
// and reaches the app as Change::kDaycareChange (the app asks inDaycare()). After the end of the life no day care scene is reported
// (a hand-over by the console after the end is ignored); when the maximum duration and the end of the life come in the same minute
// step, "daycare=out" comes first. The remaining time box (showDaycareInfo()) is a result of its own (overlay DaycareInfo, kResultMs,
// room Home); the day care ends it, too.
//
// Save data, loading at the boot and keeping a stage change until the player looks: see "save data" and "Evolution pending" below.
//
// Log lines (formats in src/gameplay.cpp): "game: life start ...","game: pet=<picture> (<state>) min=.. clock=..",
// "game: poo=..", "game: poo_harmful=<n> min=.." (heaps that harm), "game: lamp=..",
// "game: speed=..", "game: catch-up ...", "game: current_room=<room>" when current_room changes,
// "game: arrived current_room=<room>" when the pet has arrived (rooms: playroom kitchen home utility bathroom sickroom),
//   game: play begin woke=0                           "play" chosen and allowed: the way to the Playroom (woke=1: the pet was asleep)
//   game: play skill=14                               the round is over (result 0-100), "game: act=play done ..." follows
//   game: play catch-up min=12                        the game minutes that were due after the round (only when there are any)
//   game: play cancelled stop                         the round does not count (stop, "display off")
//   game: symbol=full                                 (debug) the symbol in the room changed: of a refusal from the arrival on, of the cause
//                                                      of death from the death on; none when it goes
//   game: death cause=haeufchen symbol=dirt           the pet died (also at the start with a saved life whose pet is dead); cause: the names
//                                                      of tama::console::causeName() (hunger muedigkeit langeweile haeufchen schmutz, - none)
//   game: daycare=in by=buttons                       the pet went into day care / came back (by=buttons|console|max)
//   game: daycare info=wrong_code return_in=09:12     the remaining time box starts (info=wrong_code|too_short; time to the return, hh:mm)
// and one line per action of the buttons:
//   game: act=feed done woke=0 -> PET_EATING          the action took effect; the state is the picture that follows (the
//                                                      result picture, or what the core shows now; cake: the same, PET_EATING in the
//                                                      kitchen; daycare_in, daycare_out: no result picture)
//   game: act=play refused=play_fitness symbol=tired  the action was refused: reason and symbol (none: head shake only or no picture)
//   game: act=feed refused=full symbol=full woke=1    ... and it woke the sleeping pet (feed, cake, bath, play and medicine do, also
//                                                      when refused; the awake pet shakes its head); no "woke=1": it did not wake
//                                                      it (a refused cleaning does not wake it and shows no picture, symbol=none;
//                                                      an executed cleaning wakes: "act=clean_all done woke=1")
// Actions: look feed cake play bath clean clean_all medicine light_off light_on light_toggle daycare_in daycare_out wake.
// Reasons: no_life no_minute dead egg full cake_weak play_hp play_fitness play_hungry bath_clean no_poop poop_index
// medicine_deficit medicine_not_sick medicine_active light_already_off light_already_on already_in_daycare
// not_in_daycare daycare_too_short. Symbols: none hunger boredom dirt full tired weak clean no_poo still_day clock disease sick zzz cross.
// Cake refused: cake_weak (HP too low, checked first, symbol weak) or full (symbol full). daycare_in refused in the egg: egg (symbol
// cross); daycare_out refused before the minimum duration: daycare_too_short, symbol none (the app shows the remaining time box).
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/core/console/console.h"
#include "src/core/pet/from_game.h"
#include "src/core/pet/pet.h"
#include "src/core/sched/sched.h"
#include "src/visu/symbol.h"

namespace gameplay {

// What changed on the screen (bit mask for Hooks::changed()).
enum Change : uint8_t {
    kPicture = 1,  // the picture of the pet (stage or state)
    kLamp = 2,     // lamp on/off (lampOn())
    kPoo = 4,      // number of heaps (poopCount()) or of those that harm (harmfulPoops())
    kStatus = 8,   // a value of the status view (status())
    kSymbol = 16,  // the symbol in the room: of a refusal or of the cause of death (shownSymbol())
    kRoom = 32,    // current_room (currentRoom())
    kDaycareChange = 64  // the pet went into day care or came back (inDaycare()); not tama::game::kDaycare, which is a mode of the core
};

// Implemented by the app.
class Hooks {
public:
    // The console started a life (command start/reset): feed ui::Event::LifeStarted into the screen machine (it starts the
    // pet). Called inside execute().
    virtual void lifeStartedByConsole() = 0;
    // Something changed on the screen: update visu (picture, lamp, heaps, status view) as far as it is shown. With kDaycareChange the
    // app first feeds ui::Event::DaycareStarted / DaycareEnded (by inDaycare()) into the screen machine.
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

// The pet was reset (L+R for 6 s, then M for 6 s, see src/app.cpp): the timers stop; the old console life stays untouched until the next
// life. The save data are erased ("game: save erased (reset)"); the chosen level (below) stays.
void stopLife();

// ---- difficulty ----
//
// The level that every life started with the buttons gets (startLife() makes the console use it): the one chosen last in the hidden difficulty
// ring (ui::DifficultyMenu), in the storage (namespace "game", key "level", one byte, game::validLevel) so that it survives the reset and the
// restart; without an entry (the first life) 0 = Normal. Read once in init(). A life loaded from the save data keeps its own level (the one
// of the save data), a life started by a console command "start stufe=..." its own as well; neither changes the chosen level.
// Levels: 0 Normal, 1 Schwer, 2 Ultra, tama::game::kLevelEasy (4) Leicht (ui::levelOf()).
int chosenLevel();
// Takes over a level as the chosen one and writes it down; false for an invalid level or when the write failed (the level counts for this
// run anyway). Log line "game: level=<n> chosen" (a warning when the write fails).
bool setChosenLevel(int level);
// The level of the running life, without a life the chosen one (for the small symbol of the screens).
int level();

// ---- save data ----
//
// The running life is kept in the storage (src/hal/storage.h, namespace "game", key "save": tama::console::SaveData with the time stamp
// world_time UTC in seconds, 0 = unknown). Save points (log line "game: save <reason>" at debug level, a warning when it fails):
//   "sleep"        before the light sleep (the app: save() when the display goes off)
//   "act"          after every action of the buttons that took effect or woke the pet
//   "command"      after the console commands act, set and time run|warp|off
//   "life start"   a life begins (by the buttons, "life start (console)" by a console command start/reset)
//   "stage"        every stage change of the core (also while the picture still waits, see "Evolution pending")
//   "evolution"    a waiting stage change is released (releaseEvolution(); not when the "stage" save of the same change follows anyway)
//   "end"          the life is over (ghost, angel)
//   "reboot"       the command reboot
// Only the life is saved; the time speed is not (it is APP_GAME_SPEED after every boot), and neither are balancing values changed with "set".
// The reset (stopLife()) erases the save data. The flags of SaveData::flags that belong to this module: bit 0 evolution pending, bits 4..6
// the stage the picture shows while it is pending, bits 8..9 the species (pet::Species), bit 10 the pet rests in the sickroom.

// Writes the running life to the storage now. False without a life or when the write failed. reason: text for the log line.
bool save(const char* reason);
// Deletes the save data from the storage (the running life goes on). False when the storage failed.
bool eraseSave(const char* reason);
// Deletes the stored grade (the key "level") from the storage, log line "game: level erased (<reason>)": the next start takes the default
// ("game: level=0 (default)"). The chosen grade of the running program stays. False when the storage failed.
bool eraseStoredLevel(const char* reason);

enum class LoadStatus : uint8_t {
    None,      // no save data (or the storage does not work): the game starts at the egg selection
    Restored,  // the life of the save data is loaded and the off time is caught up
    Rejected   // save data of another format version, damaged or not valid: erased, a warning logged, the game starts at the egg selection
};

struct LoadResult {
    LoadStatus status = LoadStatus::None;
    pet::Species species = pet::Species::Cat;  // the species of the saved pet
    bool inDaycare = false;                    // the pet is in day care (the app starts on the day care scene)
    int32_t offMinutes = 0;                    // the off time that was caught up (whole minutes, 0 = none or unknown)
};

// Step 1 of the start with a saved life, once from the boot after init() and timekeeping::init() (world_time is known now): reads the
// save data and restores the life of the console. Off time = world_time now minus the time stamp, in whole minutes of real time (the
// time speed of the last run does not count); an unknown time (no world_time, time stamp 0) or a clock that went backwards counts as 0
// with a warning. Then Console::catchUp(off, false) rules the off time (src/core/game). Log lines:
//   game: load none                      no save data
//   game: load ok off=120 min (run 120) species=cat level=0 stage=2 min=400 clock=16:52 [ended] [daycare]
//   game: load rejected bad_version      (bad_magic, bad_checksum, invalid, size, flags, no_life): the save data are erased
// With Restored the app puts the screen machine on the life (ui::Machine::restore(species, inDaycare)) and calls resume().
LoadResult load();
// Step 2: the pet model exists again (the machine has started it): the picture follows the core, the trackers and the game clock start
// like after a life start (time speed APP_GAME_SPEED), the minute timer is planned. Logs "game: resume ...".
void resume();

// ---- Evolution pending (AF14) ----
//
// A stage change of the core (hatching, evolution) is not shown at once: it is kept ("game: evolution pending stage=<n> shown=<old>") and
// the picture stays on the old stage (the egg until the first hatching) while the rules of the core go on. The app calls
// releaseEvolution() when the player can see it: the display is on, the room is on the screen and it is bright (lamp on, or day by the
// game clock). The animation (overlay Hatching or Evolution, ends like before: imageDone()) then runs exactly once. The flag is in the
// save data, so it survives a restart. A sleeping pet is not woken by it (it runs, the pet is asleep again after it). A change during day
// care is kept too, but not released while the pet is away: it comes back in the old stage, and the app releases the animation once the pet
// has walked in through the door. Dropped at the end of the life.
bool evolutionPending();
// Starts the pending animation ("game: evolution start (hatching|evolution) stage=<n>") and saves the life without the pending flag (save
// point "evolution"), so the animation does not run again after a restart. False (nothing done) when none is pending, the
// pet is in day care or a result or the animation is running.
bool releaseEvolution();

// The device woke from light sleep: runs the game minutes that are due (time slept: elapsedMs, only for the log line)
// and shows the result; before the wake event. Without a life it does nothing.
//   "game: catch-up 35.2 s, 36 min -> CAT_BABY_NORMAL (PET_NORMAL)"
void catchUp(uint64_t elapsedMs);

// What one action of the buttons did.
struct ActOutcome {
    bool done = false;     // the action took effect
    bool picture = false;  // a result picture runs now (the app feeds ui::Event::ResultShown into the screen machine)
    tama::console::Refusal reason = tama::console::Refusal::None;  // why it was refused (None when done)
};

// One care action of the player with the buttons (menu entry or R in the room): Console::act(), then the picture follows (refresh) and
// the timers are planned anew. Starts the result for feeding, bathing, medicine,
// playing, cleaning (all heaps, Action::CleanAll) and every refusal that has a reason the buttons can reach (not for the lamp, which
// shows none); the symbol of a refusal shows from the arrival of the pet (shownSymbol()). The result waits for the arrival of the pet in
// its room (petArrived()). An executed cleaning wakes a sleeping pet and shows its result (the pet is awake then). A refusal that left a
// sleeping pet asleep (cleaning without a heap) shows nothing; one that woke it (feed, cake, bath, play, medicine) shows the head shake as
// usual. The lamp (R) is always done or refused only when it is on/off already (not reachable with the toggle). One log line (see above).
// skill: the result of the minigame 0-1, only read for Play (1 = fully succeeded). Without a life it does nothing.
ActOutcome act(tama::console::Action action, double skill = 1.0);

// The menu entry Play with a round (see "Playing" above). Refused: exactly act(Play). Allowed: done = picture = true (the app puts the
// screen machine on the result screen like for every result), a hatching or evolution picture that still runs is over. Without a life it
// does nothing.
ActOutcome beginPlay();
// The overlay PlayWalk runs: the pet is on its way to play or the round is on.
bool playing();
// ... and the pet has arrived: the app runs the round now.
bool playRoundDue();
// The round is over with the result skill (0-1): books it, catches up the due game minutes and saves. Only while playing().
void finishPlay(double skill);
// The round does not count: the overlay ends, the pet goes home (Hooks::resultEnded()). Only while playing().
void cancelPlay(const char* reason);

// The pet is in day care (the game's remembered state, see "Day care" above): the core is in the day care mode and the life goes on.
// False without a life. The app asks it after Hooks::changed(kDaycareChange).
bool inDaycare();

// Why the remaining time box is shown.
enum class DaycareInfoReason : uint8_t {
    WrongCode,  // a press that does not fit the lock code
    TooShort    // the right code before the minimum duration (act daycare_out refused: daycare_too_short)
};

// The box "remaining time" of the day care scene: starts the result DaycareInfo (kResultMs from the arrival, the pet is in Home and has
// arrived at once; no symbol) and logs "game: daycare info=wrong_code|too_short return_in=<hh:mm>". Returns true when the result runs
// (the app feeds ui::Event::ResultShown); false without a life, outside the day care, or while a hatching or an evolution runs.
bool showDaycareInfo(DaycareInfoReason reason);
// The remaining time box runs (the overlay DaycareInfo).
bool daycareInfoShown();
// "hh:mm": game time until the pet comes back by itself (the maximum duration; 0 outside the day care). size: at least 8.
void daycareReturnText(char* out, size_t size);

// The room the pet is in (current_room, see "Rooms" above): the room of the running result (pet::roomOf(overlay)), else the room it rests
// in (Home, or the Sickroom while the medicine works). Changes with the start and the end of a result and by the passing of time (the end of
// the medicine, waking up): Hooks::changed(kRoom) and the log line "game: current_room=<room>".
pet::Room currentRoom();

// "playroom", "kitchen", "home", "utility", "bathroom", "sickroom" (the names of the log lines and of the command "room").
const char* roomName(pet::Room room);
// The room of a name (case sensitive, as roomName() writes it); false for any other text.
bool roomFromName(const char* name, pet::Room& room);

// A result is set and its time has not started yet: the pet is on its way to current_room (or the app has not looked yet).
bool waitingForArrival();

// The app tells the game that the pet has arrived in current_room (after the walk, or at once when no frames run): the time of the result
// starts (kResultMs, a refusal kRefuseMs), "game: arrived current_room=<room>" is logged and the symbol of a refusal shows
// (Hooks::changed(kSymbol), called from inside this function). Without a result waiting it does nothing, so repeated calls are harmless.
void petArrived();

// A hatching or an evolution picture runs and waits for visu (or for the guard of 10 s).
bool waitingForImage();

// The app tells the game that the picture of the hatching or the evolution is done (visu::petImageDone(), or no frame can show it): the
// overlay ends like a result: the picture goes to the state of the core. Without a hatching or an evolution it does nothing, so repeated
// calls are harmless.
void imageDone();

// The running result is the eating picture of the action Cake (the bowl holds the cake); false for feeding, any other result and none.
bool eatingCake();

// The player looked at the pet (every press of a button, real or virtual, also one that has no effect on the screen; the press that
// woke the display, after catchUp()): Console::act(Look). Logs "game: look" at debug level when it counted; a refusal (egg, no game
// minute yet, dead) is ignored without a log line.
void look();

// The symbol in the room. A dead pet (tama::game::Pet::dead(), the ghost): the cause of its death (ui::deathSymbol()), for as long as the
// ghost shows, also after a start with a saved life. Else the symbol of the refusal whose result picture runs, from the arrival of the pet in
// its room on (None while it is still on its way, see petArrived()). None otherwise, also for the angel.
visu::Symbol shownSymbol();

// Game speed factor (0..1440, 0 = paused). setSpeed() limits to 1440, replans the minute timer and logs "game: speed=<n>".
uint32_t speed();
void setSpeed(uint32_t factor);

// What the screen shows of the game. Without a life: lamp on, no heaps, no time of day.
bool running();         // a life of the console runs (the pet exists and the life has begun)
bool lampOn();
int poopCount();        // heaps lying in the core (the room shows at most visu::kMaxPoo)
int harmfulPoops();     // ... of which these lie long enough to harm (the oldest ones: stink and flies)
bool medicineActive();  // the medicine works (Pet::medicineActive())
// Minute of the day (0..1439) of the game clock as of the last game minute; false without a life or before its first minute.
bool gameMinuteOfDay(int& minuteOfDay);

// Values of the status view, rounded and limited to 0..100; sick = the core's flag, healing = the medicine works (Pet::medicineActive()).
struct Status {
    uint8_t hp = 0;
    uint8_t satiety = 0;
    uint8_t fitness = 0;
    uint8_t fun = 0;
    bool sick = false;
    bool healing = false;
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
