// Interfaces of WorldTime: where time comes from and how the network is reached. The core (Clock) knows only
// these abstract classes; the user injects the implementations (ESP32 adapters: Ds3231.h, Esp32Sntp.h,
// Esp32SystemTime.h, Esp32Timer.h; fakes in the host tests). No Arduino/IDF includes here.
//
// Terms
//   rtc_time    time of a battery-backed RTC chip (RtcSource)
//   ntp_time    time from NTP over a network connection (NtpSource + NetworkLink)
//   esp_time    monotonic microseconds since boot (MonotonicClock), never jumps, restarts at 0 after a reset
//   world_time  UTC seconds delivered by Clock
//   retained    the system time of the platform if it survived a reset (SystemTime)
#pragma once

#include <cstdint>

#include <WorldTime/Civil.h>

namespace worldtime {

// Where a world_time comes from. Ordered by trust, None is the lowest.
enum class Quality : uint8_t {
    None = 0,      // no world time: only the time since boot (esp_time) is known
    Retained = 1,  // the platform's system time survived a reset (accuracy unknown, drifted since the last sync)
    Ntp = 2,       // from NTP
    Rtc = 3,       // from the RTC chip
};

// "none", "retained", "ntp", "rtc".
const char* qualityName(Quality q);

// True if the quality means a real world time (everything except None).
constexpr bool isReal(Quality q) { return q != Quality::None; }

// esp_time: monotonic microseconds, starting around 0 at boot.
class MonotonicClock {
public:
    virtual ~MonotonicClock() = default;
    virtual uint64_t nowUs() = 0;
};

enum class RtcState : uint8_t {
    Absent,   // the chip does not answer (not fitted, bus error), or there is no RtcSource
    Invalid,  // it answers but holds no valid time (oscillator-stop flag OSF set, or the time is garbage)
    Valid,    // it answers and holds a valid time
};

// "absent", "invalid", "valid".
const char* rtcStateName(RtcState s);

// A battery-backed RTC chip (DS3231). All times are UTC world seconds. Implementations must not crash or hang on bus
// errors: they report Absent / false instead.
class RtcSource {
public:
    virtual ~RtcSource() = default;
    // Reads the time. On Valid, utc is set; on Invalid it may hold the unreliable stored time; on Absent it is untouched.
    virtual RtcState read(Seconds& utc) = 0;
    // Sets the time and marks it valid (clears the oscillator-stop flag). False on any error.
    virtual bool write(Seconds utc) = 0;
};

enum class NtpResult : uint8_t { Ok, Timeout, Error };

// NTP client. The network connection is already up when fetch() is called (Clock requests it from the NetworkLink).
class NtpSource {
public:
    virtual ~NtpSource() = default;
    // Queries the time and waits at most timeoutMs. On Ok, utc is the current UTC time in whole seconds.
    virtual NtpResult fetch(uint32_t timeoutMs, Seconds& utc) = 0;
};

// Network connection provided by the user of the library (WLAN, Ethernet, ...). It is only up while somebody has
// requested it, so the radio can stay off the rest of the time. The library never touches credentials.
class NetworkLink {
public:
    virtual ~NetworkLink() = default;
    // False if the connection can never be requested (e.g. disabled in the build); acquire() is then not called.
    virtual bool available() = 0;
    // Brings the connection up and blocks until it is usable or fails. `interactive` allows the provider to ask
    // the user for missing data (blocking); it is false for unattended background syncs. True if connected.
    virtual bool acquire(bool interactive) = 0;
    // Gives the connection back (may switch the radio off). Harmless if it is not up.
    virtual void release() = 0;
    // True while the connection is up.
    virtual bool connected() = 0;
};

// The system time of the platform (gettimeofday/settimeofday). Used for the retained time over resets.
class SystemTime {
public:
    virtual ~SystemTime() = default;
    // The current system time as UTC seconds, or false if it cannot be trusted (e.g. after a power-on reset).
    virtual bool get(Seconds& utc) = 0;
    // Sets the system time. Called by Clock after every good sync, so it survives a soft reset.
    virtual void set(Seconds utc) = 0;
};

}  // namespace worldtime
