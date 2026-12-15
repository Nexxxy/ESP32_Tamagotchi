// Time of the firmware (namespace timekeeping): wires the WorldTime library (libs/WorldTime) to the project: DS3231 on I2C
// (APP_RTC_*), NTP over the WLAN module (src/hal/wlan), the retained system time and the Europe/Berlin zone. Syncs at boot
// and then every night at APP_TIME_SYNC_HOUR:APP_TIME_SYNC_MINUTE local_time (one-shot timer "timesync", set again after every
// sync; APP_TIME_SYNC_INTERVAL_S later while no world_time is known), probes a missing RTC every APP_RTC_PROBE_INTERVAL_S (timer
// "rtcpoll", syncs as soon as it answers), and logs sync results, source changes, jumps and the next sync date.
#pragma once

#include <cstddef>

#include <WorldTime/WorldTime.h>

#include "src/core/sched/sched.h"

namespace timekeeping {

// Once from boot() after the logger is up: sets up the sources, runs the first sync (may block: RTC bus transfer; without
// a valid RTC also WLAN connect, a prompt for the WLAN credentials on the serial port and the NTP query), logs one
// line "time: boot ..." with source, quality, UTC, local time and reset reason, and starts the sync timer (next night).
void init(sched::Scheduler& scheduler);

// The clock (valid after init()).
worldtime::Clock& clock();

// Current time as text for log lines; "-" if there is no world time.
struct TimeText {
    char utc[24];     // "2026-12-15 12:00:00"
    char local[32];   // "2026-12-15 13:00:00 CET"
    const char* quality;  // "rtc", "ntp", "retained", "none"
};
void describe(TimeText& out);

// Serial command "time": logs world_time (UTC), local_time, quality, RTC state (read now), the last sync and the WLAN setting.
void logStatus();

// Serial command "time ntp": sets the RTC from NTP (WLAN prompt allowed), logs the result and then the status.
void setRtcFromNtp();

}  // namespace timekeeping
