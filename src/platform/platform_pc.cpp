// PC simulator version of the platform seam. Time comes from src/platform/pchost.h (simulated, scalable); the RTC is the PC clock
// (set by --utc, running with the simulated time); there is no NTP and no retained system time.
#include "src/platform/platform.h"

#include <Arduino.h>

#include <chrono>

#include <Log/Log.h>

#include "src/platform/pchost.h"

namespace platform {

namespace {

// The RTC of the simulator: the world time at start (PC clock or --utc) plus the simulated time since start, plus what write() set.
class PcRtc final : public worldtime::RtcSource {
public:
    worldtime::RtcState read(worldtime::Seconds& utc) override {
        utc = pchost::startUtcSeconds() + static_cast<worldtime::Seconds>(pchost::nowUs() / 1000000ULL) + offsetS_;
        return worldtime::RtcState::Valid;
    }
    bool write(worldtime::Seconds utc) override {
        worldtime::Seconds now = 0;
        read(now);
        offsetS_ += utc - now;
        return true;
    }

private:
    worldtime::Seconds offsetS_ = 0;
};

class PcMonotonic final : public worldtime::MonotonicClock {
public:
    uint64_t nowUs() override { return pchost::nowUs(); }
};

PcRtc g_rtc;
PcMonotonic g_mono;

}  // namespace

uint64_t nowUs() { return pchost::nowUs(); }
uint32_t nowMs() { return static_cast<uint32_t>(pchost::nowUs() / 1000); }
uint64_t cpuUs() { return pchost::realUs(); }

// Memory of the ESP32 is not emulated: the figures are 0.
uint32_t freeHeap() { return 0; }
uint32_t minFreeHeap() { return 0; }
uint32_t largestFreeBlock() { return 0; }
uint32_t freeDmaMemory() { return 0; }
uint32_t staticDataBytes() { return 0; }
uint32_t staticBssBytes() { return 0; }

void serialBegin(uint32_t baud) { Serial.begin(baud); }
void attachLogger() { Log::setGlobalOutputDev(&Serial); }  // the real logger, writes the boot marker
void serialFlush() { Serial.flush(); }
int serialAvailable() { return Serial.available(); }
int serialRead() { return Serial.read(); }
void delayMs(uint32_t ms) { pchost::pump(ms); }
uint32_t random32() {
    static uint64_t state = static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count()) | 1u;
    state = state * 6364136223846793005ULL + 1442695040888963407ULL;  // LCG, high bits are the better ones
    return static_cast<uint32_t>(state >> 32);
}

worldtime::MonotonicClock& monotonicClock() { return g_mono; }
worldtime::RtcSource* rtcSource() { return &g_rtc; }
worldtime::NtpSource* ntpSource() { return nullptr; }
worldtime::SystemTime* systemTimeSource() { return nullptr; }
bool rtcBegin() { return true; }
const char* rtcDescription() { return "PC clock (simulated)"; }

}  // namespace platform
