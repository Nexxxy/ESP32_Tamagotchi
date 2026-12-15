// ESP32 adapter: the system time of the IDF (gettimeofday/settimeofday) as SystemTime. With
// CONFIG_ESP_TIME_FUNCS_USE_RTC_TIMER (the default of the Arduino core) the system time is kept by the RTC timer and
// may survive software resets and panics; whether it does is checked on the device. After a power-on reset it is
// never trusted: get() returns false.
#pragma once

#include <WorldTime/Sources.h>

namespace worldtime {

class Esp32SystemTime final : public SystemTime {
public:
    // False after a power-on reset (esp_reset_reason() == ESP_RST_POWERON), else true with the current system time.
    // Whether the value is a real time is for the Clock to judge (plausibility check).
    bool get(Seconds& utc) override;
    // settimeofday(utc, 0).
    void set(Seconds utc) override;
};

}  // namespace worldtime
