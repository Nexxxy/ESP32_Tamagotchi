#include "src/app.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <Log/Log.h>

#include "app_config.h"  // APP_SERIAL_BAUD (h/app_config.h)
#include "src/hal/display.h"
#include "src/hal/power.h"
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
// Timeline: the HAL test pattern stays visible for kTestPatternMs (timer "demo-start"); then
// the pet is shown through the visualization API (src/visu): cat, dog and owl in turn, each
// kPhaseMs idle and then kPhaseMs walking; the facing changes every round. The timer "frame"
// (every kFrameMs) advances the picture by the real elapsed time, the timer "demo" switches
// the phase. The timer "alive" logs one line per second.

constexpr uint32_t kTestPatternMs = 3000;  // HAL test pattern, before the first pet
constexpr uint32_t kPhaseMs = 4000;        // time each pet stays in one state
constexpr uint32_t kFrameMs = 50;          // frame step, about 20 fps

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
    bool running = false;       // the pet is shown (after "demo-start")
    uint32_t phase = 0;         // pet = phase / 2, odd phases walk
    uint64_t lastFrameUs = 0;   // time up to which the animation was advanced
    uint32_t frames = 0;        // frames sent since the last stats line
    uint32_t frameMaxUs = 0;    // longest frame step since the last stats line
};

DemoState g_demo;
unsigned long g_aliveCount = 0;

const DemoPet& currentPet() { return kDemoPets[(g_demo.phase / 2) % kDemoPetCount]; }

const char* currentStateName() { return (g_demo.phase % 2) != 0 ? "walking" : "idle"; }

void showPhase() {
    const DemoPet& pet = currentPet();
    const bool leftRound = (g_demo.phase / (2 * kDemoPetCount)) % 2 != 0;
    const uint64_t t0 = timeNowUs();
    visu::setPetState((g_demo.phase % 2) != 0 ? visu::PetState::Walking : visu::PetState::Idle);
    visu::setPet(pet.species, pet.seed);
    visu::setFacing(leftRound ? visu::Facing::Left : visu::Facing::Right);
    Log::info << "demo: " << pet.name << " " << currentStateName() << " (set up in " << ul(timeNowUs() - t0)
              << " us)" << Log::endd;
}

void phaseTick(void*) {
    ++g_demo.phase;
    showPhase();
}

void frameTick(void*) {
    const uint64_t t0 = timeNowUs();
    const uint32_t dtMs = static_cast<uint32_t>((t0 - g_demo.lastFrameUs) / 1000);
    g_demo.lastFrameUs += static_cast<uint64_t>(dtMs) * 1000;  // keep the sub-millisecond rest
    if (visu::tick(dtMs)) ++g_demo.frames;
    const uint32_t us = static_cast<uint32_t>(timeNowUs() - t0);
    if (us > g_demo.frameMaxUs) g_demo.frameMaxUs = us;
}

void demoStart(void*) {
    g_demo.running = true;
    visu::init(g_display);
    showPhase();
    g_demo.lastFrameUs = timeNowUs();

    sched::Options frame;
    frame.name = "frame";
    frame.wakes = true;
    g_sched.every(kFrameMs, &frameTick, nullptr, frame);

    sched::Options phase;
    phase.name = "demo";
    phase.wakes = true;
    g_sched.every(kPhaseMs, &phaseTick, nullptr, phase);
}

// Once per second: one line with the alive counter, the pet, the frame counters of the last
// second (then reset) and the free heap.
void aliveTick(void*) {
    const unsigned long heap = ul(esp_get_free_heap_size());
    if (!g_demo.running) {
        Log::info << "alive #" << g_aliveCount++ << " visu=off heap=" << heap << Log::endd;
        return;
    }
    Log::info << "alive #" << g_aliveCount++ << " pet=" << currentPet().name << " state=" << currentStateName()
              << " frames=" << ul(g_demo.frames) << " max_frame_us=" << ul(g_demo.frameMaxUs) << " heap=" << heap
              << Log::endd;
    g_demo.frames = 0;
    g_demo.frameMaxUs = 0;
}

// Brings up the display and shows the test pattern once; logs time and memory.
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

    const uint64_t t1 = timeNowUs();
    const bool drawn = display::drawTestPattern(g_display);
    Log::info << "display: test pattern " << (drawn ? "sent" : "FAILED") << " in "
              << static_cast<unsigned long>((timeNowUs() - t1) / 1000) << " ms" << Log::endd;
    Log::info << "display: heap free=" << static_cast<unsigned long>(esp_get_free_heap_size())
              << " free_dma=" << static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_DMA))
              << Log::endd;
}

}  // namespace

sched::Scheduler& scheduler() { return g_sched; }

gfx::PixelSink& displaySink() { return g_display; }

bool displayReady() { return g_display.ready(); }

void boot() {
    Serial.begin(APP_SERIAL_BAUD);
    Log::setGlobalOutputDev(&Serial);  // writes the boot marker
    reportMemory();
    bootDisplay();

    sched::Options opt;
    opt.name = "alive";
    opt.wakes = true;
    g_sched.every(1000, &aliveTick, nullptr, opt);

    if (g_display.ready()) {
        // The HAL test pattern stays on for a while so the colors can be checked, then the
        // demo takes over (timers "demo-start", "frame", "demo").
        sched::Options start;
        start.name = "demo-start";
        start.wakes = true;
        g_sched.after(kTestPatternMs, &demoStart, nullptr, start);
        Log::info << "demo: test pattern for " << ul(kTestPatternMs) << " ms, then " << ul(kDemoPetCount)
                  << " pets, " << ul(kPhaseMs) << " ms per state" << Log::endd;
    } else {
        Log::warn << "demo: display not ready, visualization not started" << Log::endd;
    }
}

void run() {
    g_sched.run();
    power::idle(g_sched.nextWakeMs());
}

}  // namespace app
