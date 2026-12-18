// Platform seam (namespace platform): the few services of the chip that the application wiring (src/app.cpp, src/commands.cpp,
// src/timekeeping.cpp) needs besides the hardware layer (src/hal) and the logger: time, memory figures, the serial console and
// the time sources. One implementation per platform:
//
//   platform_esp32.cpp   the ESP32 (Arduino core, IDF): esp_timer, heap_caps, Serial, DS3231, SNTP, retained system time
//   platform_pc.cpp      the PC simulator (tools/pcsim): simulated time (scalable, pausable), console queue, host clock as RTC
//
// So src/app.cpp and friends include no Arduino.h and no esp_*.h. The behaviour on the ESP32 is the one of the calls that were
// made directly before (same time sources, same figures).
#pragma once

#include <cstdint>

#include <WorldTime/Sources.h>

namespace platform {

#ifdef TAMA_PLATFORM_PC
constexpr bool kIsSimulator = true;
#else
constexpr bool kIsSimulator = false;
#endif

// ---- time ----

// Monotonic microseconds since boot (ESP32: esp_timer_get_time). In the simulator this is simulated time (it may run faster
// than real time, stand still when paused, or only move when the simulator waits).
uint64_t nowUs();
uint32_t nowMs();  // like Arduino millis(): nowUs() / 1000, wraps at 32 bit

// Monotonic microseconds of real time, for measuring how long a computation takes (on the ESP32 the same as nowUs()).
uint64_t cpuUs();

// ---- memory figures for the log ----

uint32_t freeHeap();
uint32_t minFreeHeap();
uint32_t largestFreeBlock();
uint32_t freeDmaMemory();
uint32_t staticDataBytes();  // .data size of the image (0 where it does not exist)
uint32_t staticBssBytes();   // .bss size of the image

// ---- serial console ----

void serialBegin(uint32_t baud);
// Connects the logger (NexLogMonitor) to the serial console; the first call writes the boot marker. Call after serialBegin().
void attachLogger();
void serialFlush();
int serialAvailable();  // characters ready to read
int serialRead();       // next character or -1
void delayMs(uint32_t ms);

// A 32 bit random number (ESP32: hardware generator; PC: from the clock and a counter, not for security).
uint32_t random32();

// ---- time sources for WorldTime (src/timekeeping) ----

worldtime::MonotonicClock& monotonicClock();
worldtime::RtcSource* rtcSource();         // nullptr: no RTC
worldtime::NtpSource* ntpSource();         // nullptr: no NTP
worldtime::SystemTime* systemTimeSource();  // nullptr: no retained system time
// Sets the RTC up (ESP32: installs the I2C driver); false if that fails.
bool rtcBegin();
// "I2C0 sda=21 scl=22": what the RTC hangs on, for the log line of timekeeping::init().
const char* rtcDescription();

}  // namespace platform
