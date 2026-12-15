// ESP32 adapter: esp_time from the IDF high-resolution timer (esp_timer_get_time): microseconds since boot, monotonic.
#pragma once

#include <esp_timer.h>

#include <WorldTime/Sources.h>

namespace worldtime {

class Esp32Timer final : public MonotonicClock {
public:
    uint64_t nowUs() override { return static_cast<uint64_t>(esp_timer_get_time()); }
};

}  // namespace worldtime
