// Application wiring: serial/logging, scheduler, timers. main.cpp only calls boot() and run().
#pragma once

#include "src/core/sched/sched.h"
#include "src/gfx/sink.h"

namespace app {

// Once from setup(): serial port, logger (boot marker), memory report, display (with test
// pattern), timers: "alive" (one log line per second with the frame counters), and after a
// few seconds the visualization demo on src/visu ("demo-start", "frame", "demo"; skipped with
// a warning if the display failed).
void boot();

// One pass of loop(): runs the due timers, then waits until the next one is due.
void run();

// The one scheduler of the firmware (time source: esp_timer_get_time).
sched::Scheduler& scheduler();

// The display as pixel sink for the renderer. Only usable if displayReady() is true;
// otherwise acquireBuffer() returns nullptr.
gfx::PixelSink& displaySink();

// True once the display was brought up successfully in boot().
bool displayReady();

}  // namespace app
