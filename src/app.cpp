#include "src/app.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <Log/Log.h>

#include "app_config.h"  // APP_SERIAL_BAUD (h/app_config.h)
#include "src/commands.h"
#include "src/hal/buttons.h"
#include "src/hal/display.h"
#include "src/hal/power.h"
#include "src/hal/system.h"
#include "src/timekeeping.h"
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

// ---- Visualization demo ------------------------------------------------------------------
//
// Timeline: right after the display is up, the room is shown through the visualization API
// (src/visu): cat (seed 1234), 2 heaps, lamp on, day, the pet idle. Nothing changes by itself;
// the three buttons (timer "buttons", every buttons::kPollMs) change the room, one log line
// per press:
//   R  species in turn: cat -> dog -> owl -> cat
//   L  heaps of poo: 2 -> 0 -> 1 -> 2
//   M  lamp on/off
// The timer "frame" (every kFrameMs) advances the picture by the real elapsed time; the timer
// "alive" logs one line per second. The buttons work from boot on (the state is kept in visu).

constexpr uint32_t kFrameMs = 50;          // frame step, about 20 fps
constexpr uint8_t kPooStates = 3;          // heaps of poo cycle through 0..2

struct DemoPet {
    visu::Species species;
    uint32_t seed;
    const char* name;
};

constexpr DemoPet kDemoPets[] = {
    {visu::Species::Cat, 1234, "cat"},
    {visu::Species::Dog, 4321, "dog"},
    {visu::Species::Owl, 2468, "owl"},
};
constexpr uint32_t kDemoPetCount = sizeof(kDemoPets) / sizeof(kDemoPets[0]);

struct DemoState {
    bool running = false;       // the room is shown (visu started)
    uint8_t pet = 0;            // index into kDemoPets
    uint8_t poo = 2;            // heaps of poo shown
    bool lamp = true;
    uint64_t lastFrameUs = 0;   // time up to which the animation was advanced
    uint32_t frames = 0;        // frames sent since the last stats line
    uint32_t frameMaxUs = 0;    // longest frame step since the last stats line
};

DemoState g_demo;
unsigned long g_aliveCount = 0;

const DemoPet& currentPet() { return kDemoPets[g_demo.pet]; }

const char* lampName() { return g_demo.lamp ? "on" : "off"; }

// Hands the whole demo state to visu (start of the demo and after every change).
void applyDemo() {
    const DemoPet& pet = currentPet();
    visu::setPet(pet.species, pet.seed);
    visu::setPetState(visu::PetState::Idle);
    visu::setFacing(visu::Facing::Right);
    visu::setSky(visu::Sky::Day, 0);
    visu::setLamp(g_demo.lamp);
    visu::setPoo(g_demo.poo);
}

// One press: changes the state, hands it to visu, logs exactly one line.
void onButton(buttons::Button b) {
    const char* name = buttons::name(b);
    const int pin = buttons::pin(b);
    switch (b) {
        case buttons::Button::R: {
            g_demo.pet = static_cast<uint8_t>((g_demo.pet + 1) % kDemoPetCount);
            const uint64_t t0 = timeNowUs();
            visu::setPet(currentPet().species, currentPet().seed);
            Log::info << "button " << name << " (GPIO" << pin << "): pet=" << currentPet().name << " (set up in "
                      << ul(timeNowUs() - t0) << " us)" << Log::endd;
            break;
        }
        case buttons::Button::L:
            g_demo.poo = static_cast<uint8_t>((g_demo.poo + 1) % kPooStates);
            visu::setPoo(g_demo.poo);
            Log::info << "button " << name << " (GPIO" << pin << "): poo=" << static_cast<unsigned long>(g_demo.poo)
                      << Log::endd;
            break;
        case buttons::Button::M:
            g_demo.lamp = !g_demo.lamp;
            visu::setLamp(g_demo.lamp);
            Log::info << "button " << name << " (GPIO" << pin << "): lamp=" << lampName() << Log::endd;
            break;
    }
}

void buttonsTick(void*) {
    const uint8_t pressed = buttons::poll();
    if (pressed == 0) return;
    for (int i = 0; i < buttons::kCount; ++i) {
        const buttons::Button b = static_cast<buttons::Button>(i);
        if ((pressed & buttons::mask(b)) != 0) onButton(b);
    }
}

void frameTick(void*) {
    const uint64_t t0 = timeNowUs();
    const uint32_t dtMs = static_cast<uint32_t>((t0 - g_demo.lastFrameUs) / 1000);
    g_demo.lastFrameUs += static_cast<uint64_t>(dtMs) * 1000;  // keep the sub-millisecond rest
    if (visu::tick(dtMs)) ++g_demo.frames;
    const uint32_t us = static_cast<uint32_t>(timeNowUs() - t0);
    if (us > g_demo.frameMaxUs) g_demo.frameMaxUs = us;
}

// Binds visu to the display, sets the demo room and starts the frame timer.
void demoStart() {
    g_demo.running = true;
    visu::init(g_display);
    const uint64_t t0 = timeNowUs();
    applyDemo();
    Log::info << "demo: room with " << currentPet().name << ", poo=" << static_cast<unsigned long>(g_demo.poo)
              << ", lamp=" << lampName() << ", day (set up in " << ul(timeNowUs() - t0) << " us)" << Log::endd;
    g_demo.lastFrameUs = timeNowUs();

    sched::Options frame;
    frame.name = "frame";
    frame.wakes = true;
    g_sched.every(kFrameMs, &frameTick, nullptr, frame);
}

// Once per second: one line with the alive counter, the room state, the frame counters of the
// last second (then reset) and the free heap.
void aliveTick(void*) {
    const unsigned long heap = ul(esp_get_free_heap_size());
    timekeeping::TimeText t;
    timekeeping::describe(t);
    if (!g_demo.running) {
        Log::info << "alive #" << g_aliveCount++ << " visu=off heap=" << heap << " utc=" << t.utc << " local=" << t.local
                  << " tq=" << t.quality << Log::endd;
        return;
    }
    Log::info << "alive #" << g_aliveCount++ << " pet=" << currentPet().name << " poo=" << ul(g_demo.poo)
              << " lamp=" << lampName() << " frames=" << ul(g_demo.frames) << " max_frame_us=" << ul(g_demo.frameMaxUs)
              << " heap=" << heap << " utc=" << t.utc << " local=" << t.local << " tq=" << t.quality << Log::endd;
    g_demo.frames = 0;
    g_demo.frameMaxUs = 0;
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

    if (g_display.ready()) {
        demoStart();  // starts the timer "frame"
    } else {
        Log::warn << "demo: display not ready, visualization not started" << Log::endd;
    }

    // Fixed "boot finished" line: guided_build.ps1 waits for it (pattern "boot: ready"), keep the wording.
    Log::info << "boot: ready in " << ul(timeNowUs() / 1000) << " ms" << Log::endd;
}

void run() {
    g_sched.run();
    power::idle(g_sched.nextWakeMs());
}

}  // namespace app
