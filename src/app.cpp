#include "src/app.h"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <Log/Log.h>

#include "app_config.h"  // APP_SERIAL_BAUD (h/app_config.h)
#include "src/hal/power.h"

// Section boundaries from the linker script (static RAM: .data incl. IRAM data, .bss).
extern "C" {
extern char _data_start, _data_end, _bss_start, _bss_end;
}

namespace app {

namespace {

uint64_t timeNowUs() { return static_cast<uint64_t>(esp_timer_get_time()); }

sched::Scheduler g_sched(&timeNowUs);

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

// Demo timer: shows that the scheduler runs on the device (one line per second).
void aliveTick(void* ctx) {
    unsigned long* count = static_cast<unsigned long*>(ctx);
    Log::info << "alive #" << *count << Log::endd;
    ++*count;
}

unsigned long g_aliveCount = 0;

}  // namespace

sched::Scheduler& scheduler() { return g_sched; }

void boot() {
    Serial.begin(APP_SERIAL_BAUD);
    Log::setGlobalOutputDev(&Serial);  // writes the boot marker
    reportMemory();

    sched::Options opt;
    opt.name = "alive";
    opt.wakes = true;
    g_sched.every(1000, &aliveTick, &g_aliveCount, opt);
}

void run() {
    g_sched.run();
    power::idle(g_sched.nextWakeMs());
}

}  // namespace app
