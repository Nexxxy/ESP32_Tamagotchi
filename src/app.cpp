#include "src/app.h"

#include <cstdio>

#include <Log/Log.h>

#include "app_config.h"  // APP_SERIAL_BAUD (h/app_config.h)
#include "src/commands.h"
#include "src/core/balance/balance_gen.h"
#include "src/core/input/hold.h"
#include "src/core/pet/pet.h"
#include "src/core/ui/machine.h"
#include "src/hal/buttons.h"
#include "src/hal/display.h"
#include "src/hal/power.h"
#include "src/hal/system.h"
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

// ---- PoC 2: egg selection, room, action menu, status view, display off and light sleep ------
//
// The game logic is the screen machine ui::Machine on the pet model pet::Pet (src/core): the app
// only turns buttons and timers into ui::Event, calls handle(), and shows the result (src/visu)
// and logs it. The logic also runs without a display.
//
// Timers (all wake = false except "timesync" of src/timekeeping; only waking timers count for the sleep time of
// the light sleep, so in the sleep nothing but the buttons, the serial port and "timesync" wakes the device; awake,
// run() waits for the next timer of ALL timers):
//   "buttons"  (every buttons::kPollMs): a press becomes Event::L/M/R (in the order L, M, R); L+R held for
//              kResetHoldMs (input::HoldDetector) becomes Event::HoldLR. Every press and every hold restarts "idle".
//   "idle"     one-shot, kIdleTimeoutMs after the last press: Event::IdleTimeout -> screen DisplayOff
//   "pet"      one-shot, at the next change of the pet (pet::Pet::msToNextChange()): advancePet(); plans itself anew.
//              Runs also in menu and status view; not in the sleep (the catch-up does it after the wake)
//   "frame"    (every kFrameMs, only with a display and not while the display is off): advances the picture by the
//              real elapsed time
//   "alive"    one log line per second (also checks the window: day or night)
//   "serial"   the command line (src/commands); "rtcpoll"/"timesync": src/timekeeping
// After every handle() with an effect: the state goes to visu and exactly one "ui:" log line is
// written (an event without effect is a debug line).
//
// One way of time for the pet (tick and catch-up): g_lastAdvanceUs is the esp_time up to which the pet has been advanced;
// advancePet() advances it by the whole milliseconds since then (the sub-millisecond rest stays). The "pet" timer calls
// it at the next change, the wake from the sleep calls it before the wake event (the esp_timer time runs on in light sleep).
//
// Display off: IdleTimeout -> screen DisplayOff -> "frame" and "idle" stop, display.sleep(), and run() sleeps in a loop
// (power::lightSleep() until a waking timer is due). A wake by a button or the serial port: catch-up, the machine goes to
// the room (Event::Wake), display.wake(), whole picture again, "frame" and "idle" start; the press that woke the device
// does nothing else (buttons::swallowPress()). A wake by a timer runs the due timers and sleeps again.

constexpr uint32_t kFrameMs = 50;        // frame step, about 20 fps
constexpr uint32_t kResetHoldMs = 5000;  // L+R held this long resets the pet (at its end)
constexpr uint32_t kIdleTimeoutMs = static_cast<uint32_t>(APP_IDLE_TIMEOUT_S) * 1000u;
static_assert(sched::kNever == power::kNoTimer, "no timer is the same value for the scheduler and the sleep");

// Status view in PoC 2: fixed demo values (decision X4), different so that bars, marks and percent are visible; the marks
// are the zone limits of the balance defaults (tools/sim/schema/params.json): HP dying/sick, satiety starving/medium, fitness
// tired, fun bored/medium. Real values come with the game core.
constexpr uint8_t kDemoHp = 60;
constexpr uint8_t kDemoSatiety = 40;
constexpr uint8_t kDemoFitness = 80;
constexpr uint8_t kDemoFun = 45;
constexpr int8_t kMarkHpDying = static_cast<int8_t>(tama::defaultBalance().hp.sterben_unter);
constexpr int8_t kMarkHpSick = static_cast<int8_t>(tama::defaultBalance().hp.krank_unter);
constexpr int8_t kMarkSatietyStarving = static_cast<int8_t>(tama::defaultBalance().hp.verhungern_unter);
constexpr int8_t kMarkMedium = static_cast<int8_t>(tama::defaultBalance().hp.mittel_unter);
constexpr int8_t kMarkFitnessTired = static_cast<int8_t>(tama::defaultBalance().hp.muede_unter);
constexpr int8_t kMarkFunBored = static_cast<int8_t>(tama::defaultBalance().hp.langeweile_unter);
static_assert(kMarkHpDying == 20 && kMarkHpSick == 50 && kMarkSatietyStarving == 20 && kMarkMedium == 50 && kMarkFitnessTired == 10 &&
                  kMarkFunBored == 20,
              "zone limits changed in the schema defaults");

// Window: sun from 07:00 until before 18:00 local time, else moon. The limits are the defaults of the
// parameters schlaf.schonzeit_bis (420) and schlaf.schonzeit_ab (1080) (tools/sim/schema/params.json),
// minutes since midnight.
constexpr int kDayStartMin = static_cast<int>(tama::defaultBalance().schlaf.schonzeit_bis);
constexpr int kNightStartMin = static_cast<int>(tama::defaultBalance().schlaf.schonzeit_ab);
static_assert(kDayStartMin == 420 && kNightStartMin == 1080, "window limits changed in the schema defaults");

pet::Pet g_pet;
ui::Machine g_ui(g_pet);
input::HoldDetector g_hold(buttons::mask(buttons::Button::L) | buttons::mask(buttons::Button::R), kResetHoldMs);
sched::Handle g_petTimer = sched::kInvalidHandle;
sched::Handle g_idleTimer = sched::kInvalidHandle;
sched::Handle g_frameTimer = sched::kInvalidHandle;
uint64_t g_lastAdvanceUs = 0;  // esp_time up to which the pet has been advanced
uint64_t g_sleepStartUs = 0;   // esp_time of the start of the sleep (display off)

struct Visu {
    bool on = false;                         // visu is bound to the display
    visu::Sky sky = visu::Sky::Day;          // what the window shows
    uint64_t lastFrameUs = 0;                // time up to which the animation was advanced
    uint32_t frames = 0;                     // frames sent since the last stats line
    uint32_t frameMaxUs = 0;                 // longest frame step since the last stats line
};

Visu g_visu;
unsigned long g_aliveCount = 0;

visu::Species toVisu(pet::Species species) {
    switch (species) {
        case pet::Species::Cat: return visu::Species::Cat;
        case pet::Species::Dog: return visu::Species::Dog;
        case pet::Species::Owl: return visu::Species::Owl;
    }
    return visu::Species::Cat;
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

// Day or night by the local time; without a valid world_time it is day.
visu::Sky skyNow() {
    const worldtime::Now now = timekeeping::clock().now();
    if (!now.valid()) return visu::Sky::Day;
    const worldtime::LocalTime lt = worldtime::toLocal(worldtime::kEuropeBerlin, now.utc);
    const int minutes = lt.time.hour * 60 + lt.time.minute;
    return (minutes >= kDayStartMin && minutes < kNightStartMin) ? visu::Sky::Day : visu::Sky::Night;
}

const char* skyName(visu::Sky sky) { return sky == visu::Sky::Day ? "day" : "night"; }

// Checks the window and hands a change to visu (also logged).
void updateSky() {
    const visu::Sky sky = skyNow();
    if (sky == g_visu.sky) return;
    g_visu.sky = sky;
    visu::setSky(sky, 0);
    Log::info << "game: window -> " << skyName(sky) << Log::endd;
}

// Name of the picture of the pet ("CAT_BABY_NORMAL"), "-" without a pet.
const char* petImageName() { return g_pet.hasPet() ? visu::imageName(pet::imageId(g_pet)) : "-"; }

// The status view from the demo values and the pet (the thermometer shows while it is sick).
visu::StatusView statusView() {
    visu::StatusView v;
    v.hp = {kDemoHp, kMarkHpDying, kMarkHpSick};
    v.satiety = {kDemoSatiety, kMarkSatietyStarving, kMarkMedium};
    v.fitness = {kDemoFitness, kMarkFitnessTired, -1};
    v.fun = {kDemoFun, kMarkFunBored, kMarkMedium};
    v.sick = g_pet.hasPet() && g_pet.state() == pet::State::Sick;
    return v;
}

// Hands the state of the machine to visu: the egg screen of the selected egg, the action menu entry, the status
// view or the room with the picture of the pet (nothing while the display is off). Debug text: the screen name or
// the picture name. Called after every change of the machine and of the pet (the status view is live).
void showState() {
    if (!g_visu.on) return;
    switch (g_ui.screen()) {
        case ui::Screen::DisplayOff: return;
        case ui::Screen::EggSelect: {
            const pet::Species egg = g_ui.selectedEgg();
            const uint64_t c0 = platform::cpuUs();
            visu::setPet(toVisu(egg), seedOf(egg));
            logComputeTime("visu::setPet", c0);
            visu::showEgg(toVisu(egg), visu::EggPhase::Select);
            visu::showText(g_ui.screenName());
            return;
        }
        case ui::Screen::ActionMenu:
            visu::showActionMenu(ui::menuImage(g_ui.menuItem()));
            visu::showText(g_ui.screenName());
            return;
        case ui::Screen::Status:
            visu::showStatus(statusView());
            visu::showText(g_ui.screenName());
            return;
        case ui::Screen::Room: break;
    }
    const pet::Species species = g_pet.species();
    const visu::ImageId id = pet::imageId(g_pet);
    const uint64_t c0 = platform::cpuUs();
    visu::setPet(toVisu(species), seedOf(species));
    logComputeTime("visu::setPet", c0);
    visu::setFacing(visu::Facing::Right);
    if (!visu::showPetImage(id)) Log::warn << "game: picture " << visu::imageName(id) << " does not fit the pet" << Log::endd;
    visu::showText(visu::imageName(id));
}

const char* eventName(ui::Event event) {
    switch (event) {
        case ui::Event::L: return "L";
        case ui::Event::M: return "M";
        case ui::Event::R: return "R";
        case ui::Event::HoldLR: return "L+R 5s";
        case ui::Event::IdleTimeout: return "idle";
        case ui::Event::Wake: return "wake";
    }
    return "?";
}

// "35.2" for 35234 ms (one decimal, rounded down).
void formatSeconds(char* out, size_t size, uint64_t ms) {
    std::snprintf(out, size, "%lu.%lu", ul(ms / 1000), ul(ms % 1000 / 100));
}

// One line for an event with effect: "ui: <event> -> <screen>", with " pet=<picture>" when the pet was started, or
// "ui: <event> -> <menu entry> (no effect) -> <screen>" for M on a menu entry.
void logChange(ui::Event event, const ui::Result& result) {
    switch (event) {
        case ui::Event::HoldLR:
            Log::info << "ui: " << eventName(event) << " -> " << g_ui.screenName() << " (reset)" << Log::endd;
            break;
        case ui::Event::L:
        case ui::Event::M:
        case ui::Event::R:
        case ui::Event::IdleTimeout:
        case ui::Event::Wake:
            if (result.menuItemChosen) {
                Log::info << "ui: " << eventName(event) << " -> " << visu::imageName(ui::menuImage(result.chosenItem)) << " (no effect) -> "
                          << g_ui.screenName() << Log::endd;
            } else if (result.petChanged && g_pet.hasPet()) {
                Log::info << "ui: " << eventName(event) << " -> " << g_ui.screenName() << " pet=" << petImageName() << Log::endd;
            } else {
                Log::info << "ui: " << eventName(event) << " -> " << g_ui.screenName() << Log::endd;
            }
            break;
    }
}

// ---- pet time ----

void petTick(void*);

// Plans the timer "pet" at the next change of the pet (restarts it or creates it); no change ahead: no timer.
void schedulePetTimer() {
    const uint32_t ms = g_pet.msToNextChange();
    if (ms == pet::Pet::kNever) {
        g_sched.cancel(g_petTimer);
        g_petTimer = sched::kInvalidHandle;
        return;
    }
    if (g_sched.restart(g_petTimer, ms)) return;
    sched::Options opt;
    opt.name = "pet";
    opt.wakes = false;  // the game time does not wake the device: the catch-up after the wake does the work
    g_petTimer = g_sched.after(ms, &petTick, nullptr, opt);
    if (g_petTimer == sched::kInvalidHandle) Log::error << "game: no timer left for the pet" << Log::endd;
}

// Advances the pet by the esp_time since the last advance (whole ms, the rest stays), plans the next change, shows the
// result and logs it: the tick (only when something changed) or the catch-up after a sleep (always).
//   tick:     "game: pet=CAT_EGG_HATCH (PET_EGG_HATCH) screen=ROOM"  (only the end state when several changes at once)
//   catch-up: "game: catch-up 35.2 s, 3 steps -> CAT_ADULT_SICK (PET_SICK)"
void advancePet(bool catchUp) {
    if (!g_pet.hasPet()) return;
    const uint64_t elapsedMs = (timeNowUs() - g_lastAdvanceUs) / 1000;
    g_lastAdvanceUs += elapsedMs * 1000;
    const uint16_t steps = g_pet.advance(elapsedMs > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(elapsedMs));
    schedulePetTimer();
    if (catchUp) {
        char secs[16];
        formatSeconds(secs, sizeof(secs), elapsedMs);
        Log::info << "game: catch-up " << secs << " s, " << ul(steps) << " steps -> " << petImageName() << " ("
                  << pet::stateName(g_pet.state()) << ")" << Log::endd;
    } else if (steps > 0) {
        Log::info << "game: pet=" << petImageName() << " (" << pet::stateName(g_pet.state()) << ") screen=" << g_ui.screenName() << Log::endd;
    }
    if (steps > 0) showState();
}

void petTick(void*) { advancePet(false); }

// ---- idle time, display off and the sleep ----

void onIdle(void*);
void handleEvent(ui::Event event);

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
    if (visu::tick(dtMs)) ++g_visu.frames;
    const uint32_t us = static_cast<uint32_t>(platform::cpuUs() - c0);
    if (us > g_visu.frameMaxUs) g_visu.frameMaxUs = us;
}

// Starts the timer "frame" (with a display): the picture advances from now on.
void startFrameTimer() {
    if (!g_visu.on) return;
    g_visu.lastFrameUs = timeNowUs();
    sched::Options frame;
    frame.name = "frame";
    frame.wakes = false;  // nothing to draw while the device sleeps; the timer is stopped then anyway
    g_frameTimer = g_sched.every(kFrameMs, &frameTick, nullptr, frame);
}

void stopFrameTimer() {
    g_sched.cancel(g_frameTimer);
    g_frameTimer = sched::kInvalidHandle;
}

// The machine went to DisplayOff: stop the idle time and the frames, switch the display off. run() sleeps from here on.
void enterSleep() {
    g_sched.cancel(g_idleTimer);
    g_idleTimer = sched::kInvalidHandle;
    stopFrameTimer();
    Log::info << "power: sleep (idle " << APP_IDLE_TIMEOUT_S << " s)" << Log::endd;
    g_sleepStartUs = timeNowUs();
    g_display.sleep();
}

// The machine left DisplayOff: display on, the whole picture anew (the controller kept the old one, the scene must not
// rely on it), frames and idle time start.
void leaveSleep() {
    g_display.wake();
    if (g_visu.on) {
        visu::invalidate();
        startFrameTimer();
    }
    armIdle();
}

// Feeds one event into the machine; on an effect: log, start or stop the pet, leave or enter the sleep, show.
// A press (or Wake) while the display is off first catches up on the pet for the time of the sleep, then wakes the machine.
void handleEvent(ui::Event event) {
    const bool wakesDisplay = event == ui::Event::L || event == ui::Event::M || event == ui::Event::R || event == ui::Event::Wake;
    if (wakesDisplay && g_ui.screen() == ui::Screen::DisplayOff) advancePet(true);
    const ui::Result result = g_ui.handle(event);
    if (!result.any()) {
        Log::debug << "ui: " << eventName(event) << " ignored in " << g_ui.screenName() << Log::endd;
        return;
    }
    logChange(event, result);
    if (result.petChanged) {
        if (g_pet.hasPet()) {
            g_lastAdvanceUs = timeNowUs();
            schedulePetTimer();
        } else {
            g_sched.cancel(g_petTimer);
            g_petTimer = sched::kInvalidHandle;
        }
    }
    if (result.woke) leaveSleep();
    if (result.screenChanged && g_ui.screen() == ui::Screen::DisplayOff) enterSleep();
    showState();
}

// One pass in the display-off state: sleeps until a waking timer is due, a button is pressed or a character arrives on
// the serial port. A wake by a timer returns (run() then runs the due timers and the next pass sleeps again); a wake by
// a button or the serial port wakes the machine (Event::Wake).
//   "power: wake after 35.2 s (uart)"   the time since the start of the sleep and the cause
void sleepStep() {
    const power::WakeCause cause = power::lightSleep(g_sched.nextWakeMs(true));
    char secs[16];
    formatSeconds(secs, sizeof(secs), (timeNowUs() - g_sleepStartUs) / 1000);
    Log::info << "power: wake after " << secs << " s (" << power::wakeCauseName(cause) << ")" << Log::endd;
    if (cause == power::WakeCause::Timer) return;
    if (cause == power::WakeCause::Uart) {
        commands::noteUartWake();
    } else {
        buttons::swallowPress();  // the press that woke the device does nothing else
    }
    handleEvent(ui::Event::Wake);
}

void buttonsTick(void*) {
    const uint8_t pressed = buttons::poll();
    if (pressed != 0 || buttons::held() != 0) resetIdle();
    if (pressed != 0) {
        constexpr ui::Event kEvents[buttons::kCount] = {ui::Event::L, ui::Event::M, ui::Event::R};
        for (int i = 0; i < buttons::kCount; ++i) {
            if ((pressed & buttons::mask(static_cast<buttons::Button>(i))) != 0) handleEvent(kEvents[i]);
        }
    }
    if (g_hold.update(buttons::held(), buttons::kPollMs)) handleEvent(ui::Event::HoldLR);
}

// Starts the game: binds visu to the display (if it is up) with lamp on, no heaps, looking right, the
// window by the time of day, and the first screen; starts the timers "frame" and "idle".
void gameStart() {
    if (g_display.ready()) {
        g_visu.on = true;
        visu::init(g_display);
        visu::setLamp(true);
        visu::setPoo(0);
        visu::setFacing(visu::Facing::Right);
        g_visu.sky = skyNow();
        visu::setSky(g_visu.sky, 0);
        showState();
        startFrameTimer();
    } else {
        Log::warn << "game: display not ready, visualization not started" << Log::endd;
    }

    armIdle();

    Log::info << "game: PoC 2 started, screen=" << g_ui.screenName() << " idle=" << APP_IDLE_TIMEOUT_S << " s" << Log::endd;
}

// Once per second: one line with the alive counter, screen and pet picture, the frame counters of the
// last second (then reset), the free heap and the time. Also checks the window (day or night).
void aliveTick(void*) {
    const unsigned long heap = ul(platform::freeHeap());
    timekeeping::TimeText t;
    timekeeping::describe(t);
    if (!g_visu.on) {
        Log::info << "alive #" << g_aliveCount++ << " visu=off screen=" << g_ui.screenName() << " pet=" << petImageName()
                  << " heap=" << heap << " utc=" << t.utc << " local=" << t.local << " tq=" << t.quality << Log::endd;
        return;
    }
    updateSky();
    Log::info << "alive #" << g_aliveCount++ << " screen=" << g_ui.screenName() << " pet=" << petImageName()
              << " frames=" << ul(g_visu.frames) << " max_frame_us=" << ul(g_visu.frameMaxUs)
              << " heap=" << heap << " utc=" << t.utc << " local=" << t.local << " tq=" << t.quality << Log::endd;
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

}  // namespace

sched::Scheduler& scheduler() { return g_sched; }

bool displayReady() { return g_display.ready(); }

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
    commands::init(g_sched);     // serial commands (timer "serial")

    // wakes = false: these timers do not wake the device from light sleep (only "timesync" does; the buttons and the
    // serial port wake it by their own wake sources). Awake they run normally.
    sched::Options opt;
    opt.name = "alive";
    opt.wakes = false;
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
    g_sched.run();
    if (g_ui.screen() == ui::Screen::DisplayOff) {
        sleepStep();  // light sleep until a waking timer is due, a button is pressed or the serial port gets a character
    } else {
        power::idle(g_sched.nextWakeMs());  // awake: wait for the next of all timers
    }
}

}  // namespace app
