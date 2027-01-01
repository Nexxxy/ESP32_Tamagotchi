#include "src/app.h"

#include <cstdio>

#include <Log/Log.h>

#include "app_config.h"  // APP_SERIAL_BAUD (h/app_config.h)
#include "src/commands.h"
#include "src/core/balance/balance_gen.h"
#include "src/core/health/health.h"
#include "src/core/input/hold.h"
#include "src/core/minigame/registry.h"
#include "src/core/pet/pet.h"
#include "src/core/ui/machine.h"
#include "src/gameplay.h"
#include "src/hal/buttons.h"
#include "src/hal/display.h"
#include "src/hal/power.h"
#include "src/hal/system.h"
#include "src/minigame_run.h"
#include "src/platform/platform.h"
#include "src/timekeeping.h"
#include "src/visu/image_id.h"
#include "src/visu/visu.h"

namespace app {

namespace {

uint64_t timeNowUs() { return platform::nowUs(); }

sched::Scheduler g_sched(&timeNowUs);
display::Display g_display;

unsigned long ul(uint64_t v) { return static_cast<unsigned long>(v); }

void reportMemory() {
    Log::info << "heap: free=" << ul(platform::freeHeap()) << " min_free=" << ul(platform::minFreeHeap())
              << " largest_block=" << ul(platform::largestFreeBlock()) << " free_dma=" << ul(platform::freeDmaMemory()) << Log::endd;
    Log::info << "static ram: data=" << ul(platform::staticDataBytes()) << " bss=" << ul(platform::staticBssBytes()) << Log::endd;
}

// Simulator only: how long the PC needed for an expensive call (the ESP32 needs much longer for the same work).
void logComputeTime(const char* what, uint64_t startCpuUs) {
    if (!platform::kIsSimulator) return;
    Log::info << "sim: " << what << " took " << ul(platform::cpuUs() - startCpuUs) << " us (PC time)" << Log::endd;
}

// ---- The game core on the device: egg selection, room, action menu with its actions, result picture, status view,
// display off and light sleep ----
//
// The screens are the machine ui::Machine on the pet model pet::Pet (src/core); the game is the core behind the serial
// console (src/gameplay: tama::console::Console + gametime::GameClock). The app only turns buttons and timers into
// ui::Event, calls handle(), and shows the result (src/visu) and logs it; src/gameplay sets the picture of the pet from the
// core after every game minute and tells the app through gameplay::Hooks what changed. The logic also runs without a display.
// The care actions run through the same console as the serial command "act": M on a menu entry and R in the room (the lamp) call
// gameplay::act(); a result picture (eating, bath, medicine, refusal with the symbol of the reason) puts the machine on the screen
// Result (Event::ResultShown) until gameplay tells the app that it is over (Hooks::resultEnded -> Event::ResultDone); the buttons do
// nothing then. Every press of a button (also an ignored one) is a look at the pet (gameplay::look()).
// The walk through the door (hand-over: the pet leaves, pick-up or maximum duration: it comes back) takes the buttons too: while
// visu::inTransit() after visu::setDoorNote(), a press of L, M, R or the hold L+R does not reach the machine (it counts as a look only,
// "ui: <button> ignored (door walk)" on debug level), so no step of the lock code is counted before its dots can be seen. Walks between
// the rooms do not take the buttons.
// A hatching or an evolution ends when visu says the picture is done (visu::petImageDone() after showPetImage() of that picture,
// checked after every frame step), at once when no frame can show it (no display, display off, the room is not on the screen).
//
// Timers (all wake = false except "timesync" of src/timekeeping; only waking timers count for the sleep time of
// the light sleep, so in the sleep nothing but the buttons, the serial port and "timesync" wakes the device; awake,
// run() waits for the next timer of ALL timers):
//   "buttons"  (every buttons::kPollMs): a single press, counted when the button is released (not in a grip with a second
//              button), becomes Event::L/M/R (in the order L, M, R); L+R held for kDifficultyHoldMs (input::HoldDetector) becomes
//              Event::HoldLR (the difficulty ring), L+R held for kResetArmHoldMs Event::HoldLRLong (the reset question), M held for
//              kResetConfirmHoldMs while the question is open Event::HoldM (the reset). Every press and every hold restarts "idle".
//              The progress of the reset holds goes to visu from 1 s of holding on (updateResetProgress(), see "the reset" below).
//   "resetask" one-shot, kResetConfirmWaitMs after the reset question was asked: Event::ResetTimeout (unless M is being held)
//   "idle"     one-shot, kIdleTimeoutMs after the last press or serial line: Event::IdleTimeout -> screen DisplayOff
//   "gameminute"  one-shot (src/gameplay), at the next whole game minute: advances the core, plans itself anew. Runs also
//              in menu and status view; not in the sleep (the catch-up does it after the wake); none at speed 0
//   "overlay"  one-shot (src/gameplay), guard of 10 s for a hatching or an evolution (they end when visu says the picture is done,
//              see above); the result of an action (eating, bath, medicine, playing, cleaning: 5 s, refusal: 2 s) starts its time
//              only when the pet has arrived in the room of the action (see "Rooms"): the picture ends and the pet goes home
//   "frame"    one-shot that re-arms itself after every step with visu::nextTickMs() (only with a display and not while the
//              display is off): advances the picture by the real elapsed time; kickFrame() sets it to 0 after every change
//              of what visu shows (set.../show.../invalidate), so the next step comes at once
//   "alive"    every second: checks the window (day or night by the game clock while a life runs) and a waiting stage change, samples
//              the free heap for the health line (every minute, below) and writes the line "alive" (command "alive on|off",
//              APP_ALIVE_LOG is the state after the boot)
//   "serial"   the command line (src/commands); "rtcpoll"/"timesync": src/timekeeping
// After every handle() with an effect: the state goes to visu and exactly one "ui:" log line is
// written (an event without effect is a debug line).
//
// Playing: M on the menu entry Play calls gameplay::beginPlay(); the screen is Result, the pet walks to the Playroom. When it has arrived
// (gameplay::playRoundDue()), run() starts a round of a minigame (mode play, game and seed by chance, the game can be fixed with
// "minigame pick"); its end books the result
// (gameplay::finishPlay()) resp. drops it (cancelPlay(): stopped) before the room is shown again, then the pet is happy in the Playroom and
// goes home. The display going off on the way drops it too. With a fixed result ("minigame result <n>") the entry books at once like an
// action without a minigame; without a display it counts as fully succeeded.
//
// Exclusive mode: a round of a minigame ("minigame run|demo" or the menu entry Play, src/minigame_run) owns the loop: run() calls only its
// step, no timer runs (no frames, no game minutes, no idle time: the display stays on), the health window is paused. A round also reads
// the serial line itself (commands::pollSerial(), which refuses all but the commands of the round) and the buttons through the fast mode
// of src/hal/buttons. At the start a walk of the pet counts as over, a hatching or evolution as shown (their timers must not fire late).
// At the end the screen of before comes back, the idle time starts anew, the holds count from zero, and the due timers run once (the
// "gameminute" timer catches the game up by all minutes of the round, the result picture of an action ends if its time is over). Of the
// rounds only those of the menu entry Play are booked in the game.
//
// Log lines of the app:
//   game: started, screen=EGG_CAT idle=20 s speed=1 start=10:00 seed=1    at the start (start=local, seed=hw: see app_config.h)
//   ui: M -> ROOM pet=CAT_EGG                the screen machine; the pet starts as an egg, src/gameplay logs
//   ui: M -> MENU_FEED -> ROOM               M on a menu entry: the action follows, "game: act=feed done woke=0 -> PET_EATING" or
//                                            "game: act=feed refused=full symbol=full" (formats: src/gameplay.h), then
//   ui: result -> RESULT                     the result picture runs; later "ui: result end -> ROOM"
//   ui: M -> MENU_FOOD_CAKE -> ROOM          M on Meal or Cake of the food menu (MENU_FOOD_MEAL): "game: act=cake done ..." follows
//   ui: M -> MENU_CONFIRM_YES -> ROOM        M on Yes of the day care question: "game: act=daycare_in done ...", then the scene
//   ui: daycare in -> DAYCARE                the game reported the hand-over (also "daycare out -> ROOM"); "game: daycare=in by=buttons"
//   ui: L -> DAYCARE code=1/3                a step of the lock code (the complete code "code=3/3 pickup", a wrong press "code=0/3 wrong");
//                                            a wrong code or the code before the minimum duration shows the remaining time box: a result
//                                            "game: daycare info=wrong_code return_in=09:12" (box "Restzeit: 09:12" of visu), 5 s
//   ui: L ignored (door walk)                a press while the pet walks through the door (debug line, no effect on the lock code)
//   ui: R -> ROOM                            R in the room: the lamp, "game: act=light_toggle done ..."
//   game: life start species=cat seed=1 clock=10:00 speed=1    (by=console when a console command started the life)
//   game: pet=CAT_BABY_HUNGRY (PET_HUNGRY) min=412 clock=16:52  the picture of the pet changed (src/gameplay)
//   game: window -> night                    the window changed (day/night by the game clock, else by the local time)
//   game: catch-up 35.2 s, 36 min -> CAT_BABY_NORMAL (PET_NORMAL)   after the light sleep, always
//   power: sleep (idle 20 s), power: wake after 35.2 s (uart)
//   Diagnostics of the dark display after a light sleep (pin levels bl/rst/dc/cs, see display::formatPins()):
//   display: sleep pins bl=1 rst=1 dc=0 cs=1 bl_out=1, power: pins after sleep <pins> (button/uart wake only),
//   display: wake slept_ms=137900 pins <pins>, display: check pins <pins> since_wake_ms=1000 (one-shot "wakecheck", 1 s after the wake)
//   Register diagnostics (display::formatRegs()/formatSpi(), formats in src/hal/display.h), each next to a pins line:
//   display: init|sleep|wake|check regs <pad registers>, display: init|sleep|wake|check spi3 <SPI3 state>,
//   power: regs after sleep <pad registers>, power: spi after sleep <SPI3 state>; the serial command "disp" (src/commands)
//   alive #n screen=ROOM pet=CAT_BABY_NORMAL min=.. clock=.. speed=.. hp=.. satt=.. fit=.. spass=.. hyg=.. poo=.. current_room=home
//     shown_room=home in_transit=0 frames=.. max_frame_us=.. heap=.. utc=.. local=.. tq=.. daycare=0
//   (the values from min= to current_room= only while a life runs; shown_room= is the room visu draws; daycare=1 while the pet is in
//   day care, always the last field; further "game: poo=",
//   "game: lamp=", "game: speed=", "game: current_room=<room>", "game: arrived current_room=<room>" from src/gameplay)
//   health: span=60 s awake=60 s frames=540 max_frame_us=53012 min_heap=227792 screen=ROOM    once per minute of awake time, always on,
//     and on the command "health" (src/core/health): frames sent and the longest frame step of that time, the smallest free heap of
//     the samples taken once a second (0 in the simulator), the screen now. The time in the light sleep does not count as awake: the line
//     after a sleep comes when 60 s of awake time are reached and its span is longer by the time slept; there are no caught-up lines.
//
// Rooms: while the result of an action runs, the pet is in the room of that action (current_room of src/gameplay: Playroom, Kitchen,
// Utility, Bathroom, Sickroom; a refusal runs in the room of the refused action, too, except in the egg), between the results in Home, or
// in the sickroom while the medicine works. applyState() hands current_room to visu::setRoom() (screens room and result), visu walks the
// pet there and back (also while the menu or the status view is shown). After a wake of the display and at the boot the pet stands in its
// room at once. A result starts its time when the pet has arrived: frameTick()
// reports it after visu::tick() (gameplay::petArrived()) as soon as visu is not in transit and draws current_room; without frames (no
// display, display off) or with the command "room" at once. The heaps lie in Home and the sickroom (visu::showsPoo()): a change of them
// goes to visu when no such room is drawn any more (while the pet is on its way to Utility), so they are seen when the pet leaves and gone
// when it comes back. While the medicine works visu lets green plus signs rise around the pet (visu::setHealing()).
//
// The game time (src/gameplay) is real time x factor and runs on in light sleep (the esp_timer time does); the wake from the
// sleep catches the core up (gameplay::catchUp()) before the wake event.
//
// Save data (src/gameplay.h): boot() loads a saved life after the time is known (gameplay::load(): the off time since the save
// is caught up with the rules of the off time) and puts the machine on it (ui::Machine::restore(), then gameplay::resume()): the game
// goes on in the room or the day care scene, without a saved life it starts at the egg selection. The app saves when the display goes
// off (enterSleep()); the other save points are in src/gameplay.cpp. The reset erases the save data (the difficulty chosen last stays).
//
// Difficulty: the hidden ring (screen DifficultyMenu: egg selection on the owl egg, Hold L+R 5 s) takes over a grade with M; the app
// writes it to the storage (gameplay::setChosenLevel(), log "ui: difficulty <easy|normal|hard|ultra>") and every life started with the buttons
// gets it. visu shows the grade as a small symbol in the egg selection (the chosen grade) and the status view (the grade of the running life).
// The grade Easy has no day care: the action menu has six entries (ui::Machine::setDaycareOffered()).
//
// Reset: in the room with a pet (alive or at its end) Hold L+R for 6 s asks "Reset?" (screen ResetConfirm), then M held for 6 s
// within 10 s resets: the life and the save data are gone, the egg selection comes (the grade stays). Every press, the timeout (10 s without
// a hold of M), the idle time (the display goes off) or letting go too early give it up, nothing happens. While the question is asked the idle
// timer is not stopped (it is longer than the 10 s and restarts with every hold); visu shows the progress bar from the first second of every hold.
// Log lines (info): "ui: reset hold" (L+R held for 1 s, the screen shows), "ui: reset confirm" (the question), "ui: reset done",
// "ui: reset cancelled <released|blocked|timeout|button|idle|life|daycare>"; "ui: reset progress <phase> <percent>%" at debug level.
//
// Pending stage change (AF14): a hatching or an evolution of the core is kept by gameplay until the player can see it; the app starts
// its animation (releaseEvolutionIfDue(): display on, the screen room, no walk through the door, bright = lamp on or day by the game
// clock) after every change that can make it due (settleArrival(), the hook changed(), the end of the door walk, the timer "alive" for
// the day). Without a display it starts at once.
//
// Display off: IdleTimeout -> screen DisplayOff -> "frame" and "idle" stop, display.sleep(), and run() sleeps in a loop
// (power::lightSleep() until a waking timer is due). A wake by a button or the serial port: catch-up, the machine goes to
// the room (Event::Wake), display.wake() (backlight stays off), whole picture again, "frame" and "idle" start, the first frame turns
// the backlight on ("display: picture on after_wake_ms=<ms>"); the press that woke the device
// does nothing else (buttons::swallowPress()). A wake by a timer runs the due timers and sleeps again.

// The holds (all measured by input::HoldDetector from the debounced button state, see buttonsTick()):
constexpr uint32_t kDifficultyHoldMs = 5000;     // L+R: opens the difficulty ring (egg selection on the owl egg)
constexpr uint32_t kResetArmHoldMs = 6000;       // L+R: the reset question (room with a pet)
constexpr uint32_t kResetConfirmHoldMs = 6000;   // M: the reset itself (in the question)
constexpr uint32_t kResetConfirmWaitMs = 10000;  // the question waits this long for M to be held, then it is given up
constexpr uint32_t kResetProgressFromMs = 1000;  // the progress of a hold shows from this long held on (a normal grip shows nothing)
constexpr uint32_t kResetProgressStep = 5;       // the bar moves in steps of this many percent (every change marks a frame)
constexpr uint32_t kIdleTimeoutMs = static_cast<uint32_t>(APP_IDLE_TIMEOUT_S) * 1000u;
static_assert(sched::kNever == power::kNoTimer, "no timer is the same value for the scheduler and the sleep");

// Marks of the status view: the zone limits of the balance defaults (tools/sim/schema/params.json): HP dying/sick, satiety
// starving/medium, fitness tired, fun bored/medium. The values come from the game core (gameplay::status()).
constexpr int8_t kMarkHpDying = static_cast<int8_t>(tama::defaultBalance().hp.sterben_unter);
constexpr int8_t kMarkHpSick = static_cast<int8_t>(tama::defaultBalance().hp.krank_unter);
constexpr int8_t kMarkSatietyStarving = static_cast<int8_t>(tama::defaultBalance().hp.verhungern_unter);
constexpr int8_t kMarkMedium = static_cast<int8_t>(tama::defaultBalance().hp.mittel_unter);
constexpr int8_t kMarkFitnessTired = static_cast<int8_t>(tama::defaultBalance().hp.muede_unter);
constexpr int8_t kMarkFunBored = static_cast<int8_t>(tama::defaultBalance().hp.langeweile_unter);
static_assert(kMarkHpDying == 20 && kMarkHpSick == 50 && kMarkSatietyStarving == 20 && kMarkMedium == 50 && kMarkFitnessTired == 10 &&
                  kMarkFunBored == 20,
              "zone limits changed in the schema defaults");

// Window: sun from 07:00 until before 18:00, else moon: by the game clock while a life runs, else by the local time. The
// limits are the defaults of the parameters schlaf.schonzeit_bis (420) and schlaf.schonzeit_ab (1080)
// (tools/sim/schema/params.json), minutes since midnight.
constexpr int kDayStartMin = static_cast<int>(tama::defaultBalance().schlaf.schonzeit_bis);
constexpr int kNightStartMin = static_cast<int>(tama::defaultBalance().schlaf.schonzeit_ab);
static_assert(kDayStartMin == 420 && kNightStartMin == 1080, "window limits changed in the schema defaults");

pet::Pet g_pet;
ui::Machine g_ui(g_pet);
constexpr uint8_t kMaskLR = buttons::mask(buttons::Button::L) | buttons::mask(buttons::Button::R);
input::HoldDetector g_holdDifficulty(kMaskLR, kDifficultyHoldMs);
input::HoldDetector g_holdResetArm(kMaskLR, kResetArmHoldMs);
input::HoldDetector g_holdResetConfirm(buttons::mask(buttons::Button::M), kResetConfirmHoldMs);  // fed only while the question is open
sched::Handle g_idleTimer = sched::kInvalidHandle;
sched::Handle g_resetTimer = sched::kInvalidHandle;  // the question waits for M (one-shot kResetConfirmWaitMs)
uint64_t g_resetAskedUs = 0;                         // esp_time of the question
bool g_resetOverlay = false;                         // visu shows the reset screen while the machine is still in the room (L+R is held)
visu::ResetPhase g_resetPhase = visu::ResetPhase::HoldLR;  // what visu was last told
uint8_t g_resetPercent = 0;
bool g_resetShown = false;                           // g_resetPhase / g_resetPercent were handed to visu since the screen was shown
sched::Handle g_frameTimer = sched::kInvalidHandle;
uint64_t g_sleepStartUs = 0;   // esp_time of the start of the sleep (display off)
sched::Handle g_wakeCheckTimer = sched::kInvalidHandle;  // diagnostics: pin levels of the panel after the wake
uint64_t g_wakeAtUs = 0;       // esp_time of the wake of the display
bool g_backlightPending = false;  // the display woke with the backlight off; the first frame after the wake turns it on
constexpr uint32_t kWakeCheckMs = 1000;
bool g_roundEntered = false;      // the round of a minigame has taken over the loop (see roundPass())
int g_fixedPlayResult = -1;       // command "minigame result": 0-100 books Play without a round, -1 = a round is played
const minigame::Entry* g_pickedGame = nullptr;  // command "minigame pick": the game of Play, nullptr = by chance

struct Visu {
    bool on = false;                         // visu is bound to the display
    visu::Sky sky = visu::Sky::Day;          // what the window shows
    uint64_t lastFrameUs = 0;                // time up to which the animation was advanced
    uint32_t frames = 0;                     // frames sent since the last stats line
    uint32_t frameMaxUs = 0;                 // longest frame step since the last stats line
};

Visu g_visu;
unsigned long g_aliveCount = 0;
bool g_aliveLog = APP_ALIVE_LOG != 0;       // the line "alive" is written (command "alive on|off")
health::MinuteStats g_health;               // the figures of the line "health", paused while the display is off
bool g_debugRoomSet = false;                 // the command "room" overrides current_room of the game
pet::Room g_debugRoom = pet::Room::Home;
bool g_pooPending = false;                   // the heaps changed but visu has not been told yet (see flushPoo())
visu::Food g_food = visu::Food::Meal;        // the food last handed to visu (visu starts with Meal); setFood() marks everything as changed
visu::ImageId g_shownImage = visu::ImageId::CAT_EGG;  // the picture of the pet last handed to visu::showPetImage() ...
bool g_shownImageValid = false;              // ... and whether there is one
bool g_doorWalk = false;                     // the pet walks through the door (visu::setDoorNote() with frames): the buttons do nothing

// Frames run: visu is bound to the display and the display is on (the timer "frame" runs). Without frames nothing can wait for a tick.
bool framesRunning() { return g_visu.on && g_ui.screen() != ui::Screen::DisplayOff; }

// The room (with the pet) is on the screen: the screens room, result and day care. The other screens do not show the picture of the pet.
bool roomOnScreen() {
    const ui::Screen screen = g_ui.screen();
    return screen == ui::Screen::Room || screen == ui::Screen::Result || screen == ui::Screen::Daycare;
}

// The walk through the door is on (see g_doorWalk); it cannot be without frames.
bool doorWalkActive() {
    if (g_doorWalk && !framesRunning()) g_doorWalk = false;
    return g_doorWalk;
}

// Something visu shows has changed (set.../show.../invalidate): the next frame step is due at once, not after the wait that
// visu::nextTickMs() gave. Only while the frame timer runs (display on); 0 ms fires in the next run().
void kickFrame() {
    if (g_frameTimer != sched::kInvalidHandle) g_sched.restart(g_frameTimer, 0);
}

visu::Species toVisu(pet::Species species) {
    switch (species) {
        case pet::Species::Cat: return visu::Species::Cat;
        case pet::Species::Dog: return visu::Species::Dog;
        case pet::Species::Owl: return visu::Species::Owl;
    }
    return visu::Species::Cat;
}

// pet::Room has the names and the order of visu::Room.
static_assert(static_cast<int>(pet::Room::Playroom) == static_cast<int>(visu::Room::Playroom) &&
                  static_cast<int>(pet::Room::Kitchen) == static_cast<int>(visu::Room::Kitchen) &&
                  static_cast<int>(pet::Room::Home) == static_cast<int>(visu::Room::Home) &&
                  static_cast<int>(pet::Room::Utility) == static_cast<int>(visu::Room::Utility) &&
                  static_cast<int>(pet::Room::Bathroom) == static_cast<int>(visu::Room::Bathroom) &&
                  static_cast<int>(pet::Room::Sickroom) == static_cast<int>(visu::Room::Sickroom),
              "pet::Room and visu::Room must stay in step");

visu::Room toVisu(pet::Room room) {
    switch (room) {
        case pet::Room::Playroom: return visu::Room::Playroom;
        case pet::Room::Kitchen: return visu::Room::Kitchen;
        case pet::Room::Home: return visu::Room::Home;
        case pet::Room::Utility: return visu::Room::Utility;
        case pet::Room::Bathroom: return visu::Room::Bathroom;
        case pet::Room::Sickroom: return visu::Room::Sickroom;
    }
    return visu::Room::Home;
}

// The room the pet is to be shown in: the room of the command "room" if one is set, else current_room of the game.
pet::Room wantedRoom() { return g_debugRoomSet ? g_debugRoom : gameplay::currentRoom(); }

// The heaps lie in Home and in the sickroom: while the pet is on its way out of one of them for an action (current_room shows none,
// visu still draws such a room), visu is not told about changed heaps, so the player sees the heaps when the pet leaves and none when it
// comes back (AD2). The stink and the flies over the heaps that harm are part of the same hand-over, so they are held back with them.
bool pooHeldBack() { return framesRunning() && !visu::showsPoo(toVisu(wantedRoom())) && visu::showsPoo(visu::room()); }

// Hands the heaps of the game to visu once they may be shown (see pooHeldBack()); without frames at once.
void flushPoo() {
    if (!g_pooPending || !g_visu.on || pooHeldBack()) return;
    g_pooPending = false;
    const int heaps = gameplay::poopCount();
    const int harmful = gameplay::harmfulPoops();
    visu::setPoo(static_cast<uint8_t>(heaps < visu::kMaxPoo ? heaps : visu::kMaxPoo), static_cast<uint8_t>(harmful));
    kickFrame();
    Log::debug << "game: poo to visu=" << heaps << " shown_room=" << gameplay::roomName(static_cast<pet::Room>(visu::room()))
               << " harmful=" << harmful << Log::endd;
}

// A hatching or an evolution waits for visu to say its picture is done (frameTick()). When no frame can show the picture (no display,
// display off, a screen without the room: menu, status view, egg selection) it is done at once, so it cannot hang.
void settleImage() {
    if (gameplay::waitingForImage() && !(framesRunning() && roomOnScreen())) gameplay::imageDone();
}

void releaseEvolutionIfDue();

// A result waits for the pet to arrive in its room, which visu reports with its frames (frameTick()). Without frames (no display, display
// off) or with the command "room" nothing walks: the pet counts as arrived at once, so a result cannot hang. Also hands over heaps that no
// longer have to wait, starts a pending hatching or evolution when the player can see it (releaseEvolutionIfDue()) and settles one that
// nothing can show (settleImage()). Call after every change of what is shown.
void settleArrival() {
    if (gameplay::waitingForArrival() && (!framesRunning() || g_debugRoomSet)) gameplay::petArrived();
    flushPoo();
    releaseEvolutionIfDue();
    settleImage();
}

// Seeds of the three individuals (the same as in the former room demo).
uint32_t seedOf(pet::Species species) {
    switch (species) {
        case pet::Species::Cat: return 1234;
        case pet::Species::Dog: return 4321;
        case pet::Species::Owl: return 2468;
    }
    return 1234;
}

// Day or night by the game clock while a life runs (and its first game minute has passed), else by the local time; without a
// valid world_time it is day.
visu::Sky skyNow() {
    int minutes = 0;
    if (!gameplay::gameMinuteOfDay(minutes)) {
        const worldtime::Now now = timekeeping::clock().now();
        if (!now.valid()) return visu::Sky::Day;
        const worldtime::LocalTime lt = worldtime::toLocal(worldtime::kEuropeBerlin, now.utc);
        minutes = lt.time.hour * 60 + lt.time.minute;
    }
    return (minutes >= kDayStartMin && minutes < kNightStartMin) ? visu::Sky::Day : visu::Sky::Night;
}

const char* skyName(visu::Sky sky) { return sky == visu::Sky::Day ? "day" : "night"; }

// A stage change that the game keeps (gameplay::evolutionPending(): hatching or evolution) starts its animation once the player can see
// it: the display is on, the room is on the screen (the screen room, not a menu, a result, the day care scene or the reset screen), the pet is not on its way
// through the door (back from day care) and it is bright (the lamp is on, or it is day by the game clock). Without a display nothing can be
// seen: it starts at once (settleImage() ends it). A sleeping pet does not matter: the animation runs, the pet is asleep again after it. Call
// after every change that can make it due.
void releaseEvolutionIfDue() {
    if (!gameplay::evolutionPending()) return;
    if (g_visu.on) {
        if (!framesRunning() || g_ui.screen() != ui::Screen::Room || g_resetOverlay || doorWalkActive()) return;
        if (!gameplay::lampOn() && skyNow() != visu::Sky::Day) return;
    }
    gameplay::releaseEvolution();
}

// Checks the window and hands a change to visu (also logged).
void updateSky() {
    const visu::Sky sky = skyNow();
    if (sky == g_visu.sky) return;
    g_visu.sky = sky;
    visu::setSky(sky, 0);
    kickFrame();
    Log::info << "game: window -> " << skyName(sky) << Log::endd;
}

// Name of the picture of the pet ("CAT_BABY_NORMAL"), "-" without a pet.
const char* petImageName() { return g_pet.hasPet() ? visu::imageName(pet::imageId(g_pet)) : "-"; }

// The status view from the values of the game core (the thermometer shows while the core says the pet is sick).
visu::StatusView statusView() {
    const gameplay::Status s = gameplay::status();
    visu::StatusView v;
    v.hp = {s.hp, kMarkHpDying, kMarkHpSick};
    v.satiety = {s.satiety, kMarkSatietyStarving, kMarkMedium};
    v.fitness = {s.fitness, kMarkFitnessTired, -1};
    v.fun = {s.fun, kMarkFunBored, kMarkMedium};
    v.sick = s.sick;
    v.healing = s.healing;
    return v;
}

// The note on the door of the day care scene (visu::setDoorNote) follows the machine; handed over only when it changes.
bool g_doorNote = false;

void syncDoorNote() {
    const bool want = g_ui.inDaycare();
    if (want == g_doorNote) return;
    g_doorNote = want;
    visu::setDoorNote(want);
    g_doorWalk = framesRunning() && visu::inTransit();  // the pet walks through the door: the buttons do nothing until it has arrived
}

// The room with the pet in its picture, the symbol of a refusal and the box "remaining time": the screens room, result and day care.
// The food in the bowl follows the running result (cake or the meal of the species); visu is told only when it changes, as every call
// marks the whole picture as changed. The box is removed here, too, so the day care scene loses it as well. Debug text: the picture name.
void showRoomPicture() {
    const pet::Species species = g_pet.species();
    const visu::ImageId id = pet::imageId(g_pet);
    const uint64_t c0 = platform::cpuUs();
    visu::setPet(toVisu(species), seedOf(species));
    logComputeTime("visu::setPet", c0);
    visu::setRoom(toVisu(wantedRoom()));  // the room of the action while its result runs, else where the pet rests; visu walks it there
    visu::setHealing(gameplay::medicineActive());
    visu::setFacing(visu::Facing::Right);
    const visu::Food food = gameplay::eatingCake() ? visu::Food::Cake : visu::Food::Meal;
    if (food != g_food) {
        g_food = food;
        visu::setFood(food);
        Log::debug << "game: food=" << (food == visu::Food::Cake ? "cake" : "meal") << Log::endd;
    }
    if (!visu::showPetImage(id)) Log::warn << "game: picture " << visu::imageName(id) << " does not fit the pet" << Log::endd;
    g_shownImage = id;
    g_shownImageValid = true;
    visu::showSymbol(gameplay::shownSymbol());  // of a refusal (from the arrival in its room on) or of the cause of death, None removes it
    if (gameplay::daycareInfoShown()) {
        char text[8];
        gameplay::daycareReturnText(text, sizeof(text));
        char line[24];
        std::snprintf(line, sizeof(line), "Restzeit: %s", text);
        visu::showInfoBox(line);
    } else {
        visu::showInfoBox(nullptr);
    }
    visu::showText(visu::imageName(id));
}

// Menu of visu (food menu, day care question, lock code); false is not expected (every valid cursor is shown): a warning.
void showMenuOf(visu::Menu menu, uint8_t cursor) {
    if (visu::showMenu(menu, cursor)) return;
    Log::warn << "game: showMenu " << static_cast<unsigned>(menu) << " cursor " << static_cast<unsigned>(cursor) << " refused" << Log::endd;
}

// ui::Difficulty has the grades and the order of visu::Difficulty.
visu::Difficulty toVisu(ui::Difficulty difficulty) {
    switch (difficulty) {
        case ui::Difficulty::Easy: return visu::Difficulty::Easy;
        case ui::Difficulty::Normal: return visu::Difficulty::Normal;
        case ui::Difficulty::Hard: return visu::Difficulty::Hard;
        case ui::Difficulty::Ultra: return visu::Difficulty::Ultra;
    }
    return visu::Difficulty::Normal;
}

const char* resetPhaseName(visu::ResetPhase phase) {
    switch (phase) {
        case visu::ResetPhase::HoldLR: return "hold_lr";
        case visu::ResetPhase::WaitM: return "wait_m";
        case visu::ResetPhase::HoldM: return "hold_m";
    }
    return "?";
}

// Hands the progress of the reset to visu (the reset screen must be on): the bar moves in steps of kResetProgressStep percent and only
// when phase or step change (every call marks a frame). force: hand it over again (the screen was shown anew).
void pushResetProgress(visu::ResetPhase phase, uint32_t percent, bool force = false) {
    if (percent > 100) percent = 100;
    percent = percent / kResetProgressStep * kResetProgressStep;
    if (!force && g_resetShown && phase == g_resetPhase && percent == g_resetPercent) return;
    g_resetPhase = phase;
    g_resetPercent = static_cast<uint8_t>(percent);
    g_resetShown = true;
    if (!g_visu.on) return;
    visu::setResetProgress(phase, g_resetPercent);
    kickFrame();
    Log::debug << "ui: reset progress " << resetPhaseName(phase) << " " << static_cast<unsigned>(percent) << "%" << Log::endd;
}

// The reset screen of visu with what was last known (the question, or L+R held on in the room).
void showResetView() {
    if (!g_visu.on) return;
    visu::showScreen(visu::Screen::Reset);
    pushResetProgress(g_resetPhase, g_resetPercent, true);
}

// Hands the state of the machine to visu: the egg screen of the selected egg, the action menu entry, the food menu, the day care
// question, the status view or the room with the picture of the pet in current_room (nothing while the display is off). In the menu
// and the status view the room is not touched: a walk goes on there (visu advances it in every view). The food menu, the day care
// question and the lock code are menus of visu (visu::showMenu()). Debug text: the screen name or the picture name. Called after every
// change of the machine and of the pet (the status view is live).
void applyState() {
    if (!g_visu.on) return;
    if (g_ui.screen() == ui::Screen::DisplayOff) return;
    syncDoorNote();
    switch (g_ui.screen()) {
        case ui::Screen::DisplayOff: return;
        case ui::Screen::EggSelect: {
            const pet::Species egg = g_ui.selectedEgg();
            const uint64_t c0 = platform::cpuUs();
            visu::setPet(toVisu(egg), seedOf(egg));
            logComputeTime("visu::setPet", c0);
            visu::setDifficulty(toVisu(g_ui.difficulty()));  // the grade of the next life
            visu::showEgg(toVisu(egg), visu::EggPhase::Select);
            visu::showText(g_ui.screenName());
            return;
        }
        case ui::Screen::DifficultyMenu:  // cursor: Easy 0, Normal 1, Hard 2, Ultra 3, Back 4
            showMenuOf(visu::Menu::Difficulty, g_ui.difficultyCursor());
            visu::showText(g_ui.screenName());
            return;
        case ui::Screen::ResetConfirm:  // the question: visu shows the progress (the bar), see updateResetProgress()
            g_resetOverlay = false;
            g_resetPhase = visu::ResetPhase::WaitM;  // the question starts with the whole time left
            g_resetPercent = 100;
            showResetView();
            visu::showText(g_ui.screenName());
            return;
        case ui::Screen::ActionMenu:
            visu::showActionMenu(ui::menuImage(g_ui.menuItem()));
            visu::showText(g_ui.screenName());
            return;
        case ui::Screen::Status:
            visu::setDifficulty(toVisu(ui::difficultyOfLevel(gameplay::level())));  // the grade of the running life
            visu::showStatus(statusView());
            visu::showText(g_ui.screenName());
            return;
        case ui::Screen::FoodMenu:  // cursor: Meal 0, Cake 1, Back 2
            showMenuOf(visu::Menu::Food, static_cast<uint8_t>(g_ui.foodItem()));
            visu::showText(g_ui.screenName());
            return;
        case ui::Screen::Confirm:  // cursor: No 0, Yes 1
            showMenuOf(visu::Menu::Confirm, static_cast<uint8_t>(g_ui.confirmItem()));
            visu::showText(g_ui.screenName());
            return;
        case ui::Screen::Daycare:  // the room without the pet (door note) with the lock: the filled dots are the steps of the code
            showRoomPicture();
            showMenuOf(visu::Menu::Lock, g_ui.codeProgress());  // after showPetImage(): every other show...() removes the dots
            visu::showText(g_ui.screenName());
            return;
        case ui::Screen::Room:
            if (g_resetOverlay) {  // L+R is held for the reset question: the reset screen stays over the room
                showResetView();
                return;
            }
            showRoomPicture();
            return;
        case ui::Screen::Result:  // the result picture is the room with the pet in its result state and the symbol
            showRoomPicture();
            return;
    }
}

// applyState(), then the next frame step at once.
void showState() {
    applyState();
    kickFrame();
}

const char* eventName(ui::Event event) {
    switch (event) {
        case ui::Event::L: return "L";
        case ui::Event::M: return "M";
        case ui::Event::R: return "R";
        case ui::Event::HoldLR: return "L+R 5s";
        case ui::Event::HoldLRLong: return "L+R 6s";
        case ui::Event::HoldM: return "M 6s";
        case ui::Event::ResetTimeout: return "reset timeout";
        case ui::Event::IdleTimeout: return "idle";
        case ui::Event::Wake: return "wake";
        case ui::Event::LifeStarted: return "life";  // fed by gameplay::Hooks when a console command started the life
        case ui::Event::ResultShown: return "result";      // an action started a result picture
        case ui::Event::ResultDone: return "result end";   // fed by gameplay::Hooks when the result picture is over
        case ui::Event::DaycareStarted: return "daycare in";
        case ui::Event::DaycareEnded: return "daycare out";
    }
    return "?";
}

// The action of a menu entry (Back and Daycare have none: they never get here; the hand-over goes through the question, see
// Result::daycareChosen, and feeding through the food menu).
tama::console::Action actionOf(ui::MenuItem item) {
    using tama::console::Action;
    switch (item) {
        case ui::MenuItem::Play: return Action::Play;
        case ui::MenuItem::Feed: return Action::Feed;
        case ui::MenuItem::Clean: return Action::CleanAll;
        case ui::MenuItem::Bath: return Action::Bath;
        case ui::MenuItem::Medicine: return Action::Medicine;
        case ui::MenuItem::Daycare:
        case ui::MenuItem::Back: break;
    }
    return Action::Look;
}

// The action of an entry of the food menu: the meal of the species feeds, the cake is the cake (Back never gets here).
tama::console::Action actionOf(ui::FoodItem item) { return item == ui::FoodItem::Cake ? tama::console::Action::Cake : tama::console::Action::Feed; }

// Node name of the chosen food ("MENU_FOOD_CAKE", like the machine's screen name in the food menu).
const char* foodNodeName(ui::FoodItem item) {
    switch (item) {
        case ui::FoodItem::Meal: return "MENU_FOOD_MEAL";
        case ui::FoodItem::Cake: return "MENU_FOOD_CAKE";
        case ui::FoodItem::Back: return "MENU_FOOD_BACK";
    }
    return "?";
}

// "35.2" for 35234 ms (one decimal, rounded down).
void formatSeconds(char* out, size_t size, uint64_t ms) {
    std::snprintf(out, size, "%lu.%lu", ul(ms / 1000), ul(ms % 1000 / 100));
}

// One line for an event with effect: "ui: <event> -> <screen>", with " pet=<picture>" when the pet was started, or
// "ui: <event> -> <menu entry> -> <screen>" for M on a menu entry, on Meal or Cake of the food menu ("ui: M -> MENU_FOOD_CAKE -> ROOM")
// and on Yes of the day care question (the action follows as "game: act=..."); a step of the lock code is
// "ui: L -> DAYCARE code=1/3" (the complete code "code=3/3 pickup", the first wrong press "code=0/3 wrong").
void logChange(ui::Event event, const ui::Result& result) {
    switch (event) {
        case ui::Event::HoldM:
            Log::info << "ui: " << eventName(event) << " -> " << g_ui.screenName() << " (reset)" << Log::endd;
            break;
        case ui::Event::HoldLR:
        case ui::Event::HoldLRLong:
        case ui::Event::ResetTimeout:
        case ui::Event::L:
        case ui::Event::M:
        case ui::Event::R:
        case ui::Event::IdleTimeout:
        case ui::Event::Wake:
        case ui::Event::LifeStarted:
        case ui::Event::ResultShown:
        case ui::Event::ResultDone:
        case ui::Event::DaycareStarted:
        case ui::Event::DaycareEnded:
            if (result.menuItemChosen) {
                Log::info << "ui: " << eventName(event) << " -> " << visu::imageName(ui::menuImage(result.chosenItem)) << " -> "
                          << g_ui.screenName() << Log::endd;
            } else if (result.foodChosen) {
                Log::info << "ui: " << eventName(event) << " -> " << foodNodeName(result.food) << " -> " << g_ui.screenName() << Log::endd;
            } else if (result.daycareChosen) {
                Log::info << "ui: " << eventName(event) << " -> MENU_CONFIRM_YES -> " << g_ui.screenName() << Log::endd;
            } else if (result.codeChanged) {
                const unsigned steps = result.pickupRequested ? ui::kCodeLength : g_ui.codeProgress();
                Log::info << "ui: " << eventName(event) << " -> " << g_ui.screenName() << " code=" << steps << "/"
                          << static_cast<unsigned>(ui::kCodeLength) << (result.pickupRequested ? " pickup" : "")
                          << (result.codeWrong ? " wrong" : "") << Log::endd;
            } else if (result.petChanged && g_pet.hasPet()) {
                Log::info << "ui: " << eventName(event) << " -> " << g_ui.screenName() << " pet=" << petImageName() << Log::endd;
            } else {
                Log::info << "ui: " << eventName(event) << " -> " << g_ui.screenName() << Log::endd;
            }
            break;
    }
}

// ---- idle time, display off and the sleep ----

void onIdle(void*);
void handleEvent(ui::Event event, bool isPress = false);

// (Re)starts the idle time: kIdleTimeoutMs from now.
void armIdle() {
    if (g_sched.restart(g_idleTimer, kIdleTimeoutMs)) return;
    sched::Options opt;
    opt.name = "idle";
    opt.wakes = false;
    g_idleTimer = g_sched.after(kIdleTimeoutMs, &onIdle, nullptr, opt);
}

// A press or a hold: the idle time starts anew (not while the display is off: the wake starts it).
void resetIdle() {
    if (g_ui.screen() != ui::Screen::DisplayOff) armIdle();
}

void onIdle(void*) { handleEvent(ui::Event::IdleTimeout); }

void frameTick(void*) {
    const uint64_t t0 = timeNowUs();
    const uint64_t c0 = platform::cpuUs();  // duration of the frame: real time (in the simulator the game time may run differently)
    const uint32_t dtMs = static_cast<uint32_t>((t0 - g_visu.lastFrameUs) / 1000);
    g_visu.lastFrameUs += static_cast<uint64_t>(dtMs) * 1000;  // keep the sub-millisecond rest
    const bool sent = visu::tick(dtMs);
    if (sent) ++g_visu.frames;
    // The walk of the pet: the heaps go to visu once Home is no longer drawn, and a result whose time waits for the pet starts when the
    // pet has arrived in its room (visu is not on its way any more and draws the room the game wants; with the command "room" at once).
    flushPoo();
    if (gameplay::waitingForArrival() && (g_debugRoomSet || (!visu::inTransit() && visu::room() == toVisu(gameplay::currentRoom())))) {
        gameplay::petArrived();
    }
    // The walk through the door is over: the buttons work again.
    const bool doorWalkEnded = g_doorWalk && !visu::inTransit();
    if (doorWalkEnded) g_doorWalk = false;
    // A hatching or an evolution ends when visu says the picture of the pet now is done (or at once when this screen cannot show it).
    if (gameplay::waitingForImage()) {
        const bool shown = g_shownImageValid && g_shownImage == pet::imageId(g_pet) && visu::petImageDone();
        if (shown || !roomOnScreen()) gameplay::imageDone();
    }
    if (doorWalkEnded) releaseEvolutionIfDue();  // a stage change during day care waited for the pet to be back in the room
    if (g_backlightPending) {
        // First frame after the wake (the whole picture was rendered and queued): the backlight on once it has been sent.
        g_backlightPending = false;
        g_display.backlightOnWhenSent();
        Log::info << "display: picture on after_wake_ms=" << ul((timeNowUs() - g_wakeAtUs) / 1000) << Log::endd;
    }
    const uint32_t us = static_cast<uint32_t>(platform::cpuUs() - c0);
    if (us > g_visu.frameMaxUs) g_visu.frameMaxUs = us;
    g_health.frame(sent, us);
    // One-shot: the next step when visu needs it (a set.../show... call before that kicks the timer, see kickFrame()).
    g_sched.restart(g_frameTimer, visu::nextTickMs());
}

// Starts the timer "frame" (with a display): the first step is due at once, the picture advances from now on.
void startFrameTimer() {
    if (!g_visu.on) return;
    g_visu.lastFrameUs = timeNowUs();
    sched::Options frame;
    frame.name = "frame";
    frame.wakes = false;  // nothing to draw while the device sleeps; the timer is stopped then anyway
    g_frameTimer = g_sched.after(0, &frameTick, nullptr, frame);
}

void stopFrameTimer() {
    g_sched.cancel(g_frameTimer);
    g_frameTimer = sched::kInvalidHandle;
}

// Diagnostics of the dark display after a light sleep: the pin levels of the panel about 1 s after the wake (one-shot "wakecheck").
void onWakeCheck(void*) {
    char pins[64];
    display::formatPins(pins, sizeof(pins));
    Log::info << "display: check pins " << pins << " since_wake_ms=" << ul((timeNowUs() - g_wakeAtUs) / 1000) << Log::endd;
    char regs[288];
    char spi[96];
    display::formatRegs(regs, sizeof(regs));
    display::formatSpi(spi, sizeof(spi));
    Log::info << "display: check regs " << regs << Log::endd;
    Log::info << "display: check " << spi << Log::endd;
    g_wakeCheckTimer = sched::kInvalidHandle;
}

void startWakeCheck() {
    g_wakeAtUs = timeNowUs();
    g_sched.cancel(g_wakeCheckTimer);
    sched::Options opt;
    opt.name = "wakecheck";
    opt.wakes = false;
    g_wakeCheckTimer = g_sched.after(kWakeCheckMs, &onWakeCheck, nullptr, opt);
}

// The machine went to DisplayOff: stop the idle time and the frames, switch the display off. run() sleeps from here on.
void enterSleep() {
    g_sched.cancel(g_idleTimer);
    g_idleTimer = sched::kInvalidHandle;
    g_sched.cancel(g_wakeCheckTimer);
    g_wakeCheckTimer = sched::kInvalidHandle;
    g_backlightPending = false;  // a sleep before the first frame: the display sleeps with the backlight off anyway
    stopFrameTimer();
    // No frames from here on: a walk stands still, so every pending walk is over (visu), the pet counts as arrived (a running result goes
    // on), a running hatching or evolution is done, the buttons are free again and the heaps go to visu.
    if (g_visu.on) visu::finishWalk();
    g_doorWalk = false;
    if (gameplay::playing()) gameplay::cancelPlay("display off");  // no round with a dark display
    gameplay::petArrived();
    settleImage();
    flushPoo();
    gameplay::save("sleep");  // the game minutes stand still in the sleep (the catch-up after the wake runs them), so this is the last state
    Log::info << "power: sleep (idle " << APP_IDLE_TIMEOUT_S << " s)" << Log::endd;
    g_sleepStartUs = timeNowUs();
    g_health.pause(g_sleepStartUs);
    g_display.sleep();
}

// The machine left DisplayOff: display on, the whole picture anew (the hardware reset of the controller in wake() lost the old
// one), frames and idle time start. The backlight stays off until the first frame has been rendered and sent (frameTick()),
// so no black screen and no picture being built strip by strip is visible; without visu there is no frame, it goes on at once.
void leaveSleep() {
    g_health.resume(timeNowUs());
    g_display.wake();
    startWakeCheck();
    if (g_visu.on) {
        g_backlightPending = true;
        visu::invalidate();
        startFrameTimer();
    } else {
        g_display.backlightOnWhenSent();
    }
    armIdle();
}

// ---- the reset (L+R for 6 s, then M for 6 s) and the difficulty ----
//
// The progress of the holds is shown by the app, not by the machine: while L+R is held in the room (from kResetProgressFromMs on, a normal
// grip shows nothing) visu shows the reset screen over the room with the phase HoldLR (g_resetOverlay, the machine stays in the room); when
// the hold has run through the machine asks the question (screen ResetConfirm, phase WaitM: the bar is the time left of the
// kResetConfirmWaitMs), and the hold of M shows phase HoldM. A hold that is let go before it has run through only takes the screen away. The
// machine does not know the progress; it only gets the three events (HoldLRLong, HoldM, ResetTimeout) and the presses.

// The action menu has no day care on the grade Easy: told to the machine when a life starts or is loaded (the level of the console's life).
void syncDaycareOffer() { g_ui.setDaycareOffered(ui::difficultyOfLevel(gameplay::level()) != ui::Difficulty::Easy); }

// The question waited kResetConfirmWaitMs for M. A hold of M that has begun is left to run through (its end is a press or the reset).
void onResetTimeout(void*) {
    g_resetTimer = sched::kInvalidHandle;  // one-shot
    if (g_ui.screen() != ui::Screen::ResetConfirm) return;
    if (g_holdResetConfirm.elapsedMs() > 0) {
        Log::debug << "ui: reset timeout ignored (M is held)" << Log::endd;
        return;
    }
    Log::info << "ui: reset cancelled timeout" << Log::endd;
    handleEvent(ui::Event::ResetTimeout);
}

// The timer of the question runs exactly while the machine is in it.
void syncResetTimer() {
    const bool asked = g_ui.screen() == ui::Screen::ResetConfirm;
    if (asked && g_resetTimer == sched::kInvalidHandle) {
        g_resetAskedUs = timeNowUs();
        sched::Options opt;
        opt.name = "resetask";
        opt.wakes = false;
        g_resetTimer = g_sched.after(kResetConfirmWaitMs, &onResetTimeout, nullptr, opt);
    } else if (!asked && g_resetTimer != sched::kInvalidHandle) {
        g_sched.cancel(g_resetTimer);
        g_resetTimer = sched::kInvalidHandle;
    }
}

// Why the question was left (log line "ui: reset cancelled <reason>"; the timeout logs its own line in onResetTimeout()).
const char* resetCancelReason(ui::Event event) {
    switch (event) {
        case ui::Event::L:
        case ui::Event::M:
        case ui::Event::R: return "button";
        case ui::Event::IdleTimeout: return "idle";
        case ui::Event::LifeStarted: return "life";
        case ui::Event::DaycareStarted: return "daycare";
        default: return nullptr;
    }
}

// The progress of the holds (every buttons poll, after the detectors were updated and their events handled).
void updateResetProgress() {
    const ui::Screen screen = g_ui.screen();
    if (screen == ui::Screen::ResetConfirm) {
        const uint32_t heldM = g_holdResetConfirm.elapsedMs();
        if (heldM >= kResetProgressFromMs) {
            pushResetProgress(visu::ResetPhase::HoldM, heldM * 100 / kResetConfirmHoldMs);
        } else {
            const uint64_t waitedMs = (timeNowUs() - g_resetAskedUs) / 1000;
            const uint64_t left = waitedMs >= kResetConfirmWaitMs ? 0 : 100 - waitedMs * 100 / kResetConfirmWaitMs;
            pushResetProgress(visu::ResetPhase::WaitM, static_cast<uint32_t>(left));
        }
        return;
    }
    const uint32_t heldLR = g_holdResetArm.elapsedMs();
    const bool arming = screen == ui::Screen::Room && g_ui.resetPossible() && g_visu.on && !doorWalkActive() && !g_holdResetArm.fired() &&
                        heldLR >= kResetProgressFromMs;
    if (arming) {
        if (!g_resetOverlay) {
            g_resetOverlay = true;
            g_resetShown = false;
            g_resetPhase = visu::ResetPhase::HoldLR;
            g_resetPercent = static_cast<uint8_t>(heldLR * 100 / kResetArmHoldMs / kResetProgressStep * kResetProgressStep);
            Log::info << "ui: reset hold" << Log::endd;
            showResetView();
        }
        pushResetProgress(visu::ResetPhase::HoldLR, heldLR * 100 / kResetArmHoldMs);
    } else if (g_resetOverlay) {  // let go too early, or something else took the room: the room comes back
        g_resetOverlay = false;
        Log::info << "ui: reset cancelled " << (heldLR == 0 ? "released" : "blocked") << Log::endd;
        if (screen != ui::Screen::DisplayOff) {
            showState();
            settleArrival();
        }
    }
}

// A result picture is running (an action or the remaining time box): the machine goes to the result screen until it is over.
void feedResultShown() {
    const ui::Result shown = g_ui.handle(ui::Event::ResultShown);
    if (shown.any()) logChange(ui::Event::ResultShown, shown);
}

// One care action of the game (gameplay::act); a result picture puts the machine on the result screen. Play goes its own way: the pet walks
// to the Playroom first, then run() starts a round (gameplay::beginPlay()); with a fixed result ("minigame result") it is booked at once.
gameplay::ActOutcome performAction(tama::console::Action action) {
    gameplay::ActOutcome outcome;
    if (action != tama::console::Action::Play) {
        outcome = gameplay::act(action);
    } else if (g_fixedPlayResult >= 0) {
        outcome = gameplay::act(action, g_fixedPlayResult / 100.0);
    } else {
        outcome = gameplay::beginPlay();
    }
    if (outcome.picture) feedResultShown();
    return outcome;
}

// The box "remaining time" of the day care scene (wrong code, code before the minimum duration): a result of its own.
void showInfoBox(gameplay::DaycareInfoReason reason) {
    if (gameplay::showDaycareInfo(reason)) feedResultShown();
}

// Feeds one event into the machine; on an effect: log, start or stop the life, leave or enter the sleep, perform the action of a
// menu entry, of the food menu, of the day care question or of R (gameplay::act), show.
// A press (or Wake) while the display is off first catches the game up for the time of the sleep, then wakes the machine.
// isPress: the event comes from a button press (single press L/M/R, the hold L+R, or the press that woke the display from the
// light sleep): the player looked at the pet (gameplay::look()), also when the machine ignores the press. Order: catch-up,
// look, machine.
void handleEvent(ui::Event event, bool isPress) {
    const bool wakesDisplay = event == ui::Event::L || event == ui::Event::M || event == ui::Event::R || event == ui::Event::Wake;
    if (wakesDisplay && g_ui.screen() == ui::Screen::DisplayOff) {
        gameplay::catchUp((timeNowUs() - g_sleepStartUs) / 1000);
        settleImage();  // a stage change of the catch-up: nothing showed it, the display was off
    }
    if (isPress) gameplay::look();
    // The pet walks through the door: the press is a look, but the machine does not get it (the lock code counts what can be seen).
    const bool isButton = event == ui::Event::L || event == ui::Event::M || event == ui::Event::R || event == ui::Event::HoldLR ||
                          event == ui::Event::HoldLRLong || event == ui::Event::HoldM;
    if (isPress && isButton && doorWalkActive()) {
        Log::debug << "ui: " << eventName(event) << " ignored (door walk)" << Log::endd;
        return;
    }
    const ui::Screen before = g_ui.screen();
    const ui::Result result = g_ui.handle(event);
    if (!result.any()) {
        Log::debug << "ui: " << eventName(event) << " ignored in " << g_ui.screenName() << Log::endd;
        return;
    }
    logChange(event, result);
    // The phases of the reset: the question, the reasons to give it up, the reset (its line is the one of logChange()).
    if (before == ui::Screen::Room && g_ui.screen() == ui::Screen::ResetConfirm) {
        Log::info << "ui: reset confirm" << Log::endd;
    } else if (before == ui::Screen::ResetConfirm && g_ui.screen() != ui::Screen::ResetConfirm) {
        if (event == ui::Event::HoldM) {
            Log::info << "ui: reset done" << Log::endd;
        } else if (const char* reason = resetCancelReason(event)) {
            Log::info << "ui: reset cancelled " << reason << Log::endd;
        }
    }
    if (result.difficultyChosen) {
        Log::info << "ui: difficulty " << ui::difficultyName(g_ui.difficulty()) << Log::endd;
        gameplay::setChosenLevel(ui::levelOf(g_ui.difficulty()));
    }
    if (result.petChanged) {
        // The player took an egg: the game starts. A life started by a console command is already known to gameplay
        // (it is the one that fed the event).
        if (!g_pet.hasPet()) {
            gameplay::stopLife();
        } else if (event != ui::Event::LifeStarted) {
            gameplay::startLife();
        }
        syncDaycareOffer();  // the level of the new life (Easy: no day care in the menu)
    }
    syncResetTimer();
    if (result.woke) leaveSleep();
    if (result.screenChanged && g_ui.screen() == ui::Screen::DisplayOff) enterSleep();
    // The action of the menu entry, of the food menu, of the day care question or of R; a result picture (eating, bath, medicine,
    // refusal) puts the machine on the result screen. The hand-over and the pick-up change the screen through the hook
    // (kDaycareChange -> DaycareStarted / DaycareEnded).
    if (result.menuItemChosen) performAction(actionOf(result.chosenItem));
    if (result.lightToggle) performAction(tama::console::Action::LightToggle);
    if (result.foodChosen) performAction(actionOf(result.food));
    if (result.daycareChosen) performAction(tama::console::Action::DaycareIn);
    if (result.pickupRequested) {
        const gameplay::ActOutcome outcome = performAction(tama::console::Action::DaycareOut);
        if (!outcome.done && outcome.reason == tama::console::Refusal::DaycareTooShort) {
            showInfoBox(gameplay::DaycareInfoReason::TooShort);
        }
    }
    if (result.codeWrong) showInfoBox(gameplay::DaycareInfoReason::WrongCode);
    showState();
    // After the wake the pet is where the time of the sleep has brought it: no walk from the room of before (a walk through the door, the
    // return from day care, stays).
    if (result.woke && g_visu.on && !g_doorWalk) visu::finishWalk();
    settleArrival();
}

// What gameplay tells the app (picture, lamp, heaps and status values changed; a life started by a console command).
class GameHooks : public gameplay::Hooks {
public:
    void lifeStartedByConsole() override { handleEvent(ui::Event::LifeStarted); }

    void changed(uint8_t changes) override {
        // The mode of the day care changed (hand-over, pick-up, maximum duration): the machine first, the rest shows the new screen.
        if ((changes & gameplay::kDaycareChange) != 0) {
            handleEvent(gameplay::inDaycare() ? ui::Event::DaycareStarted : ui::Event::DaycareEnded);
        }
        if (g_visu.on) {
            if ((changes & gameplay::kLamp) != 0) visu::setLamp(gameplay::lampOn());
            if ((changes & gameplay::kPoo) != 0) {
                // The heaps may have to wait until the pet has left Home (cleaning); this runs before applyState() has sent the pet away,
                // so the room to compare with is the one the game now wants (current_room).
                g_pooPending = true;
                flushPoo();
            }
            if ((changes & gameplay::kLamp) != 0) kickFrame();
            // The plus signs of the medicine can end without a change of the room or the picture (the pet sleeps on in the sickroom).
            if ((changes & gameplay::kStatus) != 0) {
                visu::setHealing(gameplay::medicineActive());
                kickFrame();
            }
        }
        // The picture and the room show in the room and the day care scene, the values in the status view (the other screens show neither).
        const ui::Screen screen = g_ui.screen();
        const bool roomShown = screen == ui::Screen::Room || screen == ui::Screen::Result || screen == ui::Screen::Daycare;
        if (((changes & (gameplay::kPicture | gameplay::kSymbol | gameplay::kRoom)) != 0 && roomShown) ||
            ((changes & gameplay::kStatus) != 0 && screen == ui::Screen::Status)) {
            showState();
        }
        releaseEvolutionIfDue();  // a pending change may have become due (lamp on, a screen change reported by the game)
    }

    void resultEnded() override { handleEvent(ui::Event::ResultDone); }
};

GameHooks g_gameHooks;

// One pass in the display-off state: sleeps until a waking timer is due, a button is pressed or a character arrives on
// the serial port. A wake by a timer returns (run() then runs the due timers and the next pass sleeps again); a wake by
// a button or the serial port wakes the machine (Event::Wake).
//   "power: wake after 35.2 s (uart)"   the time since the start of the sleep and the cause
void sleepStep() {
    const power::WakeCause cause = power::lightSleep(g_sched.nextWakeMs(true));
    if (cause != power::WakeCause::Timer) {  // diagnostics: the pins before anything touches the display
        char pins[64];
        display::formatPins(pins, sizeof(pins));
        Log::info << "power: pins after sleep " << pins << Log::endd;
        char regs[288];
        char spi[96];
        display::formatRegs(regs, sizeof(regs));
        display::formatSpi(spi, sizeof(spi));
        Log::info << "power: regs after sleep " << regs << Log::endd;
        Log::info << "power: spi after sleep " << spi << Log::endd;
    }
    char secs[16];
    formatSeconds(secs, sizeof(secs), (timeNowUs() - g_sleepStartUs) / 1000);
    Log::info << "power: wake after " << secs << " s (" << power::wakeCauseName(cause) << ")" << Log::endd;
    if (cause == power::WakeCause::Timer) return;
    const bool byButton = cause != power::WakeCause::Uart;
    if (byButton) {
        buttons::swallowPress();  // the press that woke the device does nothing else
    } else {
        commands::noteUartWake();
    }
    handleEvent(ui::Event::Wake, byButton);  // a wake by a button counts as a look (after the catch-up), a wake by serial does not
}

void buttonsTick(void*) {
    const uint8_t pressed = buttons::poll();
    if (pressed != 0 || buttons::held() != 0 || buttons::swallowed() != 0) resetIdle();
    if (pressed != 0) {
        constexpr ui::Event kEvents[buttons::kCount] = {ui::Event::L, ui::Event::M, ui::Event::R};
        for (int i = 0; i < buttons::kCount; ++i) {
            if ((pressed & buttons::mask(static_cast<buttons::Button>(i))) != 0) handleEvent(kEvents[i], true);
        }
    }
    // The holds: L+R for 5 s (difficulty ring), L+R for 6 s (reset question), M for 6 s (the reset, only while the question is open, so an
    // M that is held before the question does not count). All see the same debounced state, so a grip that goes through 5 s and 6 s gives
    // both events in turn.
    const uint8_t held = buttons::held();
    const bool holdDifficulty = g_holdDifficulty.update(held, buttons::kPollMs);
    const bool holdResetArm = g_holdResetArm.update(held, buttons::kPollMs);
    const bool holdReset = g_holdResetConfirm.update(g_ui.screen() == ui::Screen::ResetConfirm ? held : 0, buttons::kPollMs);
    if (holdDifficulty) handleEvent(ui::Event::HoldLR, true);
    if (holdResetArm) handleEvent(ui::Event::HoldLRLong, true);
    if (holdReset) {
        // The hold of M ends with the release of M, which must not count as a press (it would pick the egg the reset leads to).
        buttons::swallowPress();
        handleEvent(ui::Event::HoldM, true);
    }
    updateResetProgress();
}

// Starts the game: binds visu to the display (if it is up) with lamp on, no heaps, looking right, the
// window by the time of day, and the first screen; starts the timers "frame" and "idle".
void gameStart() {
    if (g_display.ready()) {
        g_visu.on = true;
        visu::init(g_display);
        g_food = visu::Food::Meal;  // visu starts with the meal
        g_shownImageValid = false;
        g_doorWalk = false;
        visu::setLamp(gameplay::lampOn());  // a life loaded from the save data may be in the dark with heaps (no life: lamp on, no heaps)
        const int heaps = gameplay::poopCount();
        visu::setPoo(static_cast<uint8_t>(heaps < visu::kMaxPoo ? heaps : visu::kMaxPoo), static_cast<uint8_t>(gameplay::harmfulPoops()));
        visu::setFacing(visu::Facing::Right);
        g_visu.sky = skyNow();
        visu::setSky(g_visu.sky, 0);
        showState();
        if (wantedRoom() != pet::Room::Home) visu::finishWalk();  // a life loaded in the sickroom: the pet is there, no walk at the boot
        startFrameTimer();
    } else {
        Log::warn << "game: display not ready, visualization not started" << Log::endd;
    }

    armIdle();

    char start[8];
    char seed[12];
    gameplay::startClockText(start, sizeof(start));
    gameplay::seedText(seed, sizeof(seed));
    Log::info << "game: started, screen=" << g_ui.screenName() << " idle=" << APP_IDLE_TIMEOUT_S << " s speed=" << ul(gameplay::speed())
              << " start=" << start << " seed=" << seed << Log::endd;
}

// While a life runs: the values of the game for the "alive" line (" min=412 clock=16:52 speed=1 hp=85 ..."), else nothing.
const char* gameValues(char* out, size_t size) {
    gameplay::Info in;
    if (!gameplay::info(in)) {
        out[0] = '\0';
        return out;
    }
    char hhmm[8];
    gameplay::formatClock(hhmm, in.clock);
    std::snprintf(out, size, " min=%ld clock=%s speed=%lu hp=%d satt=%d fit=%d spass=%d hyg=%d poo=%d current_room=%s", static_cast<long>(in.minute),
                  hhmm, ul(in.speed), in.hp, in.satt, in.fit, in.spass, in.hyg, in.poo, gameplay::roomName(gameplay::currentRoom()));
    return out;
}

void logHealth(const health::Summary& s) {
    Log::info << "health: span=" << ul(s.spanS) << " s awake=" << ul(s.awakeS) << " s frames=" << ul(s.frames) << " max_frame_us="
              << ul(s.maxFrameUs) << " min_heap=" << ul(s.minHeap) << " screen=" << g_ui.screenName() << Log::endd;
}

// The health figures: samples the free heap and writes the line of the minute when it is over (nothing while the display is off).
void healthSample() {
    health::Summary s;
    if (g_health.sample(timeNowUs(), platform::freeHeap(), s)) logHealth(s);
}

// One line with the alive counter, screen and pet picture, the values of the game (while a life runs), the frame counters of the last
// second, the free heap and the time.
void writeAlive() {
    const unsigned long heap = ul(platform::freeHeap());
    timekeeping::TimeText t;
    timekeeping::describe(t);
    char game[160];
    gameValues(game, sizeof(game));
    if (!g_visu.on) {
        Log::info << "alive #" << g_aliveCount++ << " visu=off screen=" << g_ui.screenName() << " pet=" << petImageName() << game
                  << " heap=" << heap << " utc=" << t.utc << " local=" << t.local << " tq=" << t.quality
                  << " daycare=" << (gameplay::inDaycare() ? 1 : 0) << Log::endd;
        return;
    }
    Log::info << "alive #" << g_aliveCount++ << " screen=" << g_ui.screenName() << " pet=" << petImageName() << game
              << " shown_room=" << gameplay::roomName(shownRoom()) << " in_transit=" << (shownInTransit() ? 1 : 0)
              << " frames=" << ul(g_visu.frames) << " max_frame_us=" << ul(g_visu.frameMaxUs)
              << " heap=" << heap << " utc=" << t.utc << " local=" << t.local << " tq=" << t.quality
              << " daycare=" << (gameplay::inDaycare() ? 1 : 0) << Log::endd;
}

// Once per second: the window (day or night), a waiting stage change and the health figures, then the line "alive" (if it is on).
void aliveTick(void*) {
    if (g_visu.on) updateSky();
    releaseEvolutionIfDue();  // a pending change becomes due when the day comes (checked every second)
    healthSample();
    if (g_aliveLog) writeAlive();
    // The frame counters of the line are those of the last second, also while the line is off.
    g_visu.frames = 0;
    g_visu.frameMaxUs = 0;
}

// Brings up the display (cleared to black); logs time and memory.
void bootDisplay() {
    const uint64_t t0 = platform::cpuUs();
    const bool ok = g_display.init();
    const unsigned long ms = static_cast<unsigned long>((platform::cpuUs() - t0) / 1000);
    if (!ok) {
        Log::error << "display: init failed after " << ms << " ms" << Log::endd;
        return;
    }
    Log::info << "display: init ok in " << ms << " ms (" << APP_DISPLAY_WIDTH << "x"
              << APP_DISPLAY_HEIGHT << ", rot " << APP_DISPLAY_ROTATION << ", "
              << (APP_DISPLAY_BGR ? "BGR" : "RGB") << ", "
              << (APP_DISPLAY_SPI_HZ / 1000000) << " MHz)"
              << Log::endd;

    Log::info << "display: heap free=" << ul(platform::freeHeap()) << " free_dma=" << ul(platform::freeDmaMemory()) << Log::endd;
}

// ---- the exclusive mode (see the top of this file) ----

// The loop is back: the screen of before, the idle time anew.
void leaveExclusive() {
    g_health.resume(timeNowUs());
    g_visu.lastFrameUs = timeNowUs();  // no jump of the animations by the time away
    g_holdDifficulty.reset();          // the time away is no time of a hold
    g_holdResetArm.reset();
    g_holdResetConfirm.reset();
    resetIdle();
    showState();
    settleArrival();
}

// Before the first step of a round: nothing may wait for frames of the room, as when the display goes off (see enterSleep()).
void enterRound() {
    if (g_visu.on) visu::finishWalk();
    g_doorWalk = false;
    gameplay::petArrived();
    if (gameplay::waitingForImage()) gameplay::imageDone();
    flushPoo();
}

// The end of a round of the menu entry Play books it (or drops it) before the room comes back, so no outdated picture shows. A round of the
// console books nothing.
void roundOver() {
    const minigame_run::Result result = minigame_run::lastResult();
    if (result.mode != minigame_run::Mode::Play) return;
    if (result.done) {
        gameplay::finishPlay(result.score / 100.0);
    } else {
        gameplay::cancelPlay("stop");
    }
}

// One pass in the exclusive mode: no timers. The health window is paused, so neither the frame times of the round nor the gap count. When
// the round is over it is booked first, then the screen of before comes back.
void roundPass() {
    if (!g_roundEntered) {
        g_roundEntered = true;
        enterRound();
    }
    commands::pollSerial();
    g_health.pause(timeNowUs());  // no effect while paused
    if (!minigame_run::step()) {
        roundOver();
        leaveExclusive();
        g_roundEntered = false;
    }
    power::idle(1);  // lets the idle task run (in the simulator this also moves the time on and serves the window)
}

// The pet has arrived to play (gameplay::playRoundDue()): a round of a game of the registry. Without a display there is no round: the
// action counts as fully succeeded, as ever.
void startPlayRound() {
    if (!g_visu.on) {
        gameplay::finishPlay(1.0);
        settleArrival();
        return;
    }
    const minigame::Entry& entry = g_pickedGame != nullptr ? *g_pickedGame : minigame::pick(platform::random32());
    minigame_run::request(entry, platform::random32(), minigame_run::Mode::Play);
}

}  // namespace

sched::Scheduler& scheduler() { return g_sched; }

bool displayReady() { return g_display.ready(); }

display::Display& displayDevice() { return g_display; }

void redrawAll() {
    if (!g_visu.on || g_ui.screen() == ui::Screen::DisplayOff) return;
    visu::invalidate();
    kickFrame();
}

void noteActivity() { resetIdle(); }

void setAliveLog(bool on) { g_aliveLog = on; }

void writeHealth() {
    health::Summary s;
    if (g_health.flush(timeNowUs(), platform::freeHeap(), s)) logHealth(s);
}

RoundStart startMinigame(const minigame::Entry& entry, uint32_t seed, bool demo) {
    if (!g_visu.on) return RoundStart::NoDisplay;
    if (g_ui.screen() == ui::Screen::DisplayOff) return RoundStart::DisplayOff;
    if (minigame_run::active()) return RoundStart::RoundRunning;
    if (gameplay::playing()) return RoundStart::Playing;
    minigame_run::request(entry, seed, demo ? minigame_run::Mode::Demo : minigame_run::Mode::Run);
    return RoundStart::Ok;
}

void setFixedPlayResult(int percent) { g_fixedPlayResult = percent < 0 ? -1 : (percent > 100 ? 100 : percent); }

int fixedPlayResult() { return g_fixedPlayResult; }

void setPickedGame(const minigame::Entry* entry) { g_pickedGame = entry; }

const minigame::Entry* pickedGame() { return g_pickedGame; }

void setDebugRoom(pet::Room room) {
    g_debugRoomSet = true;
    g_debugRoom = room;
    showState();
    settleArrival();
}

void clearDebugRoom() {
    g_debugRoomSet = false;
    showState();
    settleArrival();
}

bool debugRoom(pet::Room& room) {
    if (!g_debugRoomSet) return false;
    room = g_debugRoom;
    return true;
}

pet::Room shownRoom() { return g_visu.on ? static_cast<pet::Room>(visu::room()) : pet::Room::Home; }

bool shownInTransit() { return g_visu.on && visu::inTransit(); }

void boot() {
    platform::serialBegin(APP_SERIAL_BAUD);
    platform::attachLogger();  // the logger writes to the serial console, boot marker
    if (platform::kIsSimulator) {
        Log::warn << "sim: PC simulator - the timing of the ESP32 is much slower (SPI, CPU), RAM, DMA and light sleep are not emulated"
                  << Log::endd;
    }
    sys::init();  // NVS ready, boot counter (used by timekeeping and wlan)
    reportMemory();
    bootDisplay();
    timekeeping::init(g_sched);  // first sync (may block, see timekeeping.h), then the timer "timesync" once a day
    gameplay::init(g_sched, g_pet, g_gameHooks);  // the game: console, game clock (before the first serial line)
    g_ui.setDifficulty(ui::difficultyOfLevel(gameplay::chosenLevel()));  // the grade chosen last (the difficulty ring opens on it)
    // A saved life goes on (the off time since the save is caught up with the rules of the off time): the machine starts in the room or the
    // day care scene with the pet; without save data (or with rejected ones) the game starts at the egg selection. world_time is known here.
    const gameplay::LoadResult saved = gameplay::load();
    if (saved.status == gameplay::LoadStatus::Restored) {
        g_ui.restore(saved.species, saved.inDaycare);
        syncDaycareOffer();  // a life of the grade Easy has no day care, a life of another grade has
        gameplay::resume();
    }
    commands::init(g_sched);     // serial commands (timer "serial")

    // wakes = false: these timers do not wake the device from light sleep (only "timesync" does; the buttons and the
    // serial port wake it by their own wake sources). Awake they run normally.
    sched::Options opt;
    opt.name = "alive";
    opt.wakes = false;
    g_health.start(timeNowUs());
    g_sched.every(1000, &aliveTick, nullptr, opt);

    buttons::init();
    sched::Options btn;
    btn.name = "buttons";
    btn.wakes = false;
    g_sched.every(buttons::kPollMs, &buttonsTick, nullptr, btn);

    gameStart();  // starts the timer "idle" and (with a display) "frame"

    // Fixed "boot finished" line: guided_build.ps1 waits for it (pattern "boot: ready"), keep the wording.
    Log::info << "boot: ready in " << ul(timeNowUs() / 1000) << " ms" << Log::endd;
}

void run() {
    // The round of the menu entry Play starts here, not from inside a frame step or a hook.
    if (gameplay::playRoundDue() && !minigame_run::active()) startPlayRound();
    if (minigame_run::active()) {
        roundPass();
        return;
    }
    g_sched.run();
    if (g_ui.screen() == ui::Screen::DisplayOff) {
        sleepStep();  // light sleep until a waking timer is due, a button is pressed or the serial port gets a character
    } else {
        power::idle(g_sched.nextWakeMs());  // awake: wait for the next of all timers
    }
}

}  // namespace app
