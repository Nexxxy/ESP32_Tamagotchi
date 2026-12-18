#include "src/platform/platform.h"

#include <Arduino.h>

#include <cstdio>

#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <Log/Log.h>

#include <WorldTime/Ds3231.h>
#include <WorldTime/Esp32Sntp.h>
#include <WorldTime/Esp32SystemTime.h>
#include <WorldTime/Esp32Timer.h>

#include "app_config.h"

// Section boundaries from the linker script (static RAM: .data incl. IRAM data, .bss).
extern "C" {
extern char _data_start, _data_end, _bss_start, _bss_end;
}

namespace platform {

namespace {

worldtime::Esp32Timer g_espTime;
worldtime::Esp32SystemTime g_systemTime;
worldtime::Esp32Sntp g_ntp(APP_NTP_SERVER_1, APP_NTP_SERVER_2);

worldtime::Ds3231::Config rtcConfig() {
    worldtime::Ds3231::Config c;
    c.port = APP_RTC_I2C_PORT;
    c.sdaPin = APP_RTC_SDA;
    c.sclPin = APP_RTC_SCL;
    c.address = APP_RTC_ADDR;
    c.speedHz = APP_RTC_I2C_HZ;
    c.timeoutMs = APP_RTC_TIMEOUT_MS;
    return c;
}

worldtime::Ds3231 g_rtc(rtcConfig());

}  // namespace

uint64_t nowUs() { return static_cast<uint64_t>(esp_timer_get_time()); }
uint32_t nowMs() { return static_cast<uint32_t>(nowUs() / 1000); }
uint64_t cpuUs() { return nowUs(); }

uint32_t freeHeap() { return static_cast<uint32_t>(esp_get_free_heap_size()); }
uint32_t minFreeHeap() { return static_cast<uint32_t>(esp_get_minimum_free_heap_size()); }
uint32_t largestFreeBlock() { return static_cast<uint32_t>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)); }
uint32_t freeDmaMemory() { return static_cast<uint32_t>(heap_caps_get_free_size(MALLOC_CAP_DMA)); }
uint32_t staticDataBytes() { return static_cast<uint32_t>(&_data_end - &_data_start); }
uint32_t staticBssBytes() { return static_cast<uint32_t>(&_bss_end - &_bss_start); }

void serialBegin(uint32_t baud) { Serial.begin(baud); }
void attachLogger() { Log::setGlobalOutputDev(&Serial); }  // writes the boot marker
void serialFlush() { Serial.flush(); }
int serialAvailable() { return Serial.available(); }
int serialRead() { return Serial.read(); }
void delayMs(uint32_t ms) { delay(ms); }
uint32_t random32() { return esp_random(); }

worldtime::MonotonicClock& monotonicClock() { return g_espTime; }
worldtime::RtcSource* rtcSource() { return &g_rtc; }
worldtime::NtpSource* ntpSource() { return &g_ntp; }
worldtime::SystemTime* systemTimeSource() { return &g_systemTime; }
bool rtcBegin() { return g_rtc.begin(); }

const char* rtcDescription() {
    static char text[32];
    std::snprintf(text, sizeof(text), "I2C%d sda=%d scl=%d", APP_RTC_I2C_PORT, APP_RTC_SDA, APP_RTC_SCL);
    return text;
}

}  // namespace platform
