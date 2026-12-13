#include "src/app.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <Log/Log.h>

#include "app_config.h"  // APP_SERIAL_BAUD (h/app_config.h)
#include "src/hal/display.h"
#include "src/hal/power.h"
#include "src/ui/demo.h"

// Section boundaries from the linker script (static RAM: .data incl. IRAM data, .bss).
extern "C" {
extern char _data_start, _data_end, _bss_start, _bss_end;
}

namespace app {

namespace {

uint64_t timeNowUs() { return static_cast<uint64_t>(esp_timer_get_time()); }

sched::Scheduler g_sched(&timeNowUs);
display::Display g_display;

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

// ---- Graphics demo -----------------------------------------------------------------------
//
// Timeline: the HAL test pattern stays visible for kTestPatternMs (timer "demo-start"); then
// the engine shows the demo scenes in order, kSceneSlotMs each. One periodic timer "demo"
// (every kDemoTickMs) counts the time in the slot, advances the scene's step every
// ui::sceneStepMs() and switches the scene at the end of the slot. The engine owns its own
// timer "gfx" for the animation phases. The timer "alive" logs one line per second.

constexpr uint32_t kTestPatternMs = 3000;  // HAL test pattern, before the first scene
constexpr uint32_t kSceneSlotMs = 8000;    // time each demo scene stays on
constexpr uint32_t kDemoTickMs = 500;      // base period of the demo timer
constexpr size_t kMaxDemoScenes = 8;

gfx::Engine g_engine(g_display, &timeNowUs);

struct DemoState {
    bool running = false;                // the engine shows scenes (after "demo-start")
    size_t scene = 0;                    // index in ui::sceneName()
    uint32_t inSlotMs = 0;               // time in the current scene
    uint32_t steps[kMaxDemoScenes] = {}; // step of every scene (kept over the rounds)
    bool visited[kMaxDemoScenes] = {};
    uint32_t buildMaxUs = 0;             // longest scene build since the last stats line
};

DemoState g_demo;
unsigned long g_aliveCount = 0;

unsigned long ul(uint64_t v) { return static_cast<unsigned long>(v); }

// Builds the current scene (clear ... endScene = one full redraw) and returns the time it took.
uint32_t buildCurrentScene() {
    const uint64_t t0 = timeNowUs();
    ui::buildScene(ui::sceneName(g_demo.scene), g_engine, g_demo.steps[g_demo.scene]);
    const uint64_t dt = timeNowUs() - t0;
    const uint32_t us = dt > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<uint32_t>(dt);
    if (us > g_demo.buildMaxUs) g_demo.buildMaxUs = us;
    return us;
}

void enterScene(size_t index) {
    const size_t count = ui::sceneCount();
    g_demo.scene = index % count;
    g_demo.inSlotMs = 0;
    if (g_demo.scene < kMaxDemoScenes) {
        // Back again: continue with the next step (next gallery page, further status values).
        if (g_demo.visited[g_demo.scene] && ui::sceneStepMs(ui::sceneName(g_demo.scene)) != 0)
            ++g_demo.steps[g_demo.scene];
        g_demo.visited[g_demo.scene] = true;
    }
    const uint32_t us = buildCurrentScene();
    Log::info << "demo: scene -> " << ui::sceneName(g_demo.scene) << " (step "
              << ul(g_demo.steps[g_demo.scene]) << ") built in " << ul(us) << " us"
              << Log::endd;
}

void demoTick(void*) {
    g_demo.inSlotMs += kDemoTickMs;
    if (g_demo.inSlotMs >= kSceneSlotMs) {
        enterScene(g_demo.scene + 1);
        return;
    }
    const uint32_t stepMs = ui::sceneStepMs(ui::sceneName(g_demo.scene));
    if (stepMs != 0 && g_demo.inSlotMs % stepMs == 0) {
        ++g_demo.steps[g_demo.scene];
        buildCurrentScene();
    }
}

void demoStart(void*) {
    g_demo.running = true;
    g_engine.attach(&g_sched);
    enterScene(0);
    sched::Options opt;
    opt.name = "demo";
    opt.wakes = true;
    g_sched.every(kDemoTickMs, &demoTick, nullptr, opt);
}

// Once per second: one line with the alive counter, the scene and the engine counters of the
// last second (then reset), plus the free heap.
void aliveTick(void*) {
    const unsigned long heap = ul(esp_get_free_heap_size());
    if (!g_demo.running) {
        Log::info << "alive #" << g_aliveCount++ << " gfx=off heap=" << heap << Log::endd;
        return;
    }
    const gfx::Engine::Stats& s = g_engine.stats();
    Log::info << "alive #" << g_aliveCount++ << " scene=" << ui::sceneName(g_demo.scene)
              << " step=" << ul(g_demo.steps[g_demo.scene]) << " ticks=" << ul(s.ticks)
              << " rendered=" << ul(s.renderedTicks) << " full=" << ul(s.fullRedraws)
              << " rects=" << ul(s.rects) << " px=" << ul(s.pixels)
              << " max_tick_us=" << ul(s.maxTickUs) << " scene_redraws=" << ul(s.sceneRedraws)
              << " build_max_us=" << ul(g_demo.buildMaxUs) << " heap=" << heap << Log::endd;
    g_engine.resetStats();
    g_demo.buildMaxUs = 0;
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
        // engine takes over (timers "demo-start", "demo", "gfx").
        sched::Options start;
        start.name = "demo-start";
        start.wakes = true;
        g_sched.after(kTestPatternMs, &demoStart, nullptr, start);
        Log::info << "demo: test pattern for " << ul(kTestPatternMs) << " ms, then "
                  << ul(ui::sceneCount()) << " scenes of " << ul(kSceneSlotMs) << " ms"
                  << Log::endd;
    } else {
        Log::warn << "demo: display not ready, graphics engine not started" << Log::endd;
    }
}

void run() {
    g_sched.run();
    power::idle(g_sched.nextWakeMs());
}

}  // namespace app
