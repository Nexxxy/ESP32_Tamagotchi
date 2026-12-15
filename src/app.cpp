#include "src/app.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_timer.h>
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
#include "src/timekeeping.h"
#include "src/visu/image_id.h"
#include "src/visu/visu.h"

// Section boundaries from the linker script (static RAM: .data incl. IRAM data, .bss).
extern "C" {
extern char _data_start, _data_end, _bss_start, _bss_end;
}

namespace app {

namespace {

uint64_t timeNowUs() { return static_cast<uint64_t>(esp_timer_get_time()); }

sched::Scheduler g_sched(&timeNowUs);
display::Display g_display;

unsigned long ul(uint64_t v) { return static_cast<unsigned long>(v); }

void reportMemory() {
    Log::info << "heap: free=" << static_cast<unsigned long>(esp_get_free_heap_size())
              << " min_free=" << static_cast<unsigned long>(esp_get_minimum_free_heap_size())
              << " largest_block="
              << static_cast<unsigned long>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT))
              << " free_dma="
              << static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_DMA))
              << Log::endd;
    Log::info << "static ram: data="
              << static_cast<unsigned long>(&_data_end - &_data_start)
              << " bss=" << static_cast<unsigned long>(&_bss_end - &_bss_start) << Log::endd;
}

// ---- PoC 1: egg selection and room ---------------------------------------------------------
//
// The game logic is the screen machine ui::Machine on the pet model pet::Pet (src/core): the app
// only turns buttons and timers into ui::Event, calls handle(), and shows the result (src/visu)
// and logs it. The logic also runs without a display.
//   timer "buttons"   (every buttons::kPollMs): a press becomes Event::L/M/R (in the order L, M, R);
//                     L+R held for kResetHoldMs (input::HoldDetector) becomes Event::HoldLR
//   timer "gametick"  (every kGameTickMs): Event::Tick; restarted when the room is entered, so the
//                     first step of the pet comes kGameTickMs after the choice of the egg
//   timer "frame"     (every kFrameMs, only with a display): advances the picture by the real
//                     elapsed time
//   timer "alive"     one log line per second (also checks the window: day or night)
// After every handle() with an effect: the state goes to visu and exactly one "ui:" log line is
// written (an event without effect is a debug line).

constexpr uint32_t kFrameMs = 50;        // frame step, about 20 fps
constexpr uint32_t kGameTickMs = 5000;   // PoC 1: one step of the pet every 5 s
constexpr uint32_t kResetHoldMs = 5000;  // L+R held this long resets the pet (at its end)

// Window: sun from 07:00 until before 18:00 local time, else moon. The limits are the defaults of the
// parameters schlaf.schonzeit_bis (420) and schlaf.schonzeit_ab (1080) (tools/sim/schema/params.json),
// minutes since midnight.
constexpr int kDayStartMin = static_cast<int>(tama::defaultBalance().schlaf.schonzeit_bis);
constexpr int kNightStartMin = static_cast<int>(tama::defaultBalance().schlaf.schonzeit_ab);
static_assert(kDayStartMin == 420 && kNightStartMin == 1080, "window limits changed in the schema defaults");

pet::Pet g_pet;
ui::Machine g_ui(g_pet);
input::HoldDetector g_hold(buttons::mask(buttons::Button::L) | buttons::mask(buttons::Button::R), kResetHoldMs);
sched::Handle g_gameTimer = sched::kInvalidHandle;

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

// Hands the state of the machine to visu: the egg screen of the selected egg, or the room with the
// picture of the pet. Debug text: the screen name or the picture name.
void showState() {
    if (!g_visu.on) return;
    if (g_ui.screen() == ui::Screen::EggSelect) {
        const pet::Species egg = g_ui.selectedEgg();
        visu::setPet(toVisu(egg), seedOf(egg));
        visu::showEgg(toVisu(egg), visu::EggPhase::Select);
        visu::showText(g_ui.screenName());
        return;
    }
    const pet::Species species = g_pet.species();
    const visu::ImageId id = pet::imageId(g_pet);
    visu::setPet(toVisu(species), seedOf(species));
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
        case ui::Event::Tick: return "tick";
    }
    return "?";
}

// One line for an event with effect.
void logChange(ui::Event event) {
    switch (event) {
        case ui::Event::Tick:
            Log::info << "ui: tick pet=" << petImageName() << " (" << pet::stateName(g_pet.state()) << ")" << Log::endd;
            break;
        case ui::Event::HoldLR:
            Log::info << "ui: " << eventName(event) << " -> " << g_ui.screenName() << " (reset)" << Log::endd;
            break;
        case ui::Event::L:
        case ui::Event::M:
        case ui::Event::R:
            if (g_ui.screen() == ui::Screen::Room) {
                Log::info << "ui: " << eventName(event) << " -> " << g_ui.screenName() << " pet=" << petImageName() << Log::endd;
            } else {
                Log::info << "ui: " << eventName(event) << " -> " << g_ui.screenName() << Log::endd;
            }
            break;
    }
}

// Feeds one event into the machine; on an effect: log, restart the game tick when the room is entered, show.
void handleEvent(ui::Event event) {
    const ui::Result result = g_ui.handle(event);
    if (!result.any()) {
        // The tick without effect in the egg selection is the normal case (the timer runs all the time): no line.
        if (event != ui::Event::Tick || g_ui.screen() == ui::Screen::Room) {
            Log::debug << "ui: " << eventName(event) << " ignored in " << g_ui.screenName() << Log::endd;
        }
        return;
    }
    logChange(event);
    if (result.screenChanged && g_ui.screen() == ui::Screen::Room) g_sched.restart(g_gameTimer);
    showState();
}

void buttonsTick(void*) {
    const uint8_t pressed = buttons::poll();
    if (pressed != 0) {
        constexpr ui::Event kEvents[buttons::kCount] = {ui::Event::L, ui::Event::M, ui::Event::R};
        for (int i = 0; i < buttons::kCount; ++i) {
            if ((pressed & buttons::mask(static_cast<buttons::Button>(i))) != 0) handleEvent(kEvents[i]);
        }
    }
    if (g_hold.update(buttons::held(), buttons::kPollMs)) handleEvent(ui::Event::HoldLR);
}

void gameTick(void*) { handleEvent(ui::Event::Tick); }

void frameTick(void*) {
    const uint64_t t0 = timeNowUs();
    const uint32_t dtMs = static_cast<uint32_t>((t0 - g_visu.lastFrameUs) / 1000);
    g_visu.lastFrameUs += static_cast<uint64_t>(dtMs) * 1000;  // keep the sub-millisecond rest
    if (visu::tick(dtMs)) ++g_visu.frames;
    const uint32_t us = static_cast<uint32_t>(timeNowUs() - t0);
    if (us > g_visu.frameMaxUs) g_visu.frameMaxUs = us;
}

// Starts the game: binds visu to the display (if it is up) with lamp on, no heaps, looking right, the
// window by the time of day, and the first screen; starts the timers "frame" and "gametick".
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
        g_visu.lastFrameUs = timeNowUs();

        sched::Options frame;
        frame.name = "frame";
        frame.wakes = true;
        g_sched.every(kFrameMs, &frameTick, nullptr, frame);
    } else {
        Log::warn << "game: display not ready, visualization not started" << Log::endd;
    }

    sched::Options tick;
    tick.name = "gametick";
    tick.wakes = true;
    g_gameTimer = g_sched.every(kGameTickMs, &gameTick, nullptr, tick);

    Log::info << "game: PoC 1 started, screen=" << g_ui.screenName() << Log::endd;
}

// Once per second: one line with the alive counter, screen and pet picture, the frame counters of the
// last second (then reset), the free heap and the time. Also checks the window (day or night).
void aliveTick(void*) {
    const unsigned long heap = ul(esp_get_free_heap_size());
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
    const uint64_t t0 = timeNowUs();
    const bool ok = g_display.init();
    const unsigned long ms = static_cast<unsigned long>((timeNowUs() - t0) / 1000);
    if (!ok) {
        Log::error << "display: init failed after " << ms << " ms" << Log::endd;
        return;
    }
    Log::info << "display: init ok in " << ms << " ms (" << APP_DISPLAY_WIDTH << "x"
              << APP_DISPLAY_HEIGHT << ", rot " << APP_DISPLAY_ROTATION << ", "
              << (APP_DISPLAY_BGR ? "BGR" : "RGB") << ", "
              << (APP_DISPLAY_SPI_HZ / 1000000) << " MHz)"
              << Log::endd;

    Log::info << "display: heap free=" << static_cast<unsigned long>(esp_get_free_heap_size())
              << " free_dma=" << static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_DMA))
              << Log::endd;
}

}  // namespace

sched::Scheduler& scheduler() { return g_sched; }

bool displayReady() { return g_display.ready(); }

void boot() {
    Serial.begin(APP_SERIAL_BAUD);
    Log::setGlobalOutputDev(&Serial);  // writes the boot marker
    sys::init();                       // NVS ready, boot counter (used by timekeeping and wlan)
    reportMemory();
    bootDisplay();
    timekeeping::init(g_sched);  // first sync (may block, see timekeeping.h), then the timer "timesync" once a day
    commands::init(g_sched);     // serial commands (timer "serial")

    sched::Options opt;
    opt.name = "alive";
    opt.wakes = true;
    g_sched.every(1000, &aliveTick, nullptr, opt);

    buttons::init();
    sched::Options btn;
    btn.name = "buttons";
    btn.wakes = true;
    g_sched.every(buttons::kPollMs, &buttonsTick, nullptr, btn);

    gameStart();  // starts the timers "gametick" and (with a display) "frame"

    // Fixed "boot finished" line: guided_build.ps1 waits for it (pattern "boot: ready"), keep the wording.
    Log::info << "boot: ready in " << ul(timeNowUs() / 1000) << " ms" << Log::endd;
}

void run() {
    g_sched.run();
    power::idle(g_sched.nextWakeMs());
}

}  // namespace app
