// WorldTime: umbrella header of the platform-neutral core (namespace worldtime).
//   Civil.h    world seconds <-> calendar date and time
//   Zone.h     time zones with daylight saving time (POSIX-TZ-like), local time
//   Sources.h  interfaces: MonotonicClock, RtcSource, NtpSource, SystemTime
//   Clock.h    the clock: source order, sync, syncFromNtp, world_time, time stamps and durations
// ESP32 adapters are separate headers (target //libs/WorldTime:esp32): Ds3231.h, Esp32Sntp.h, Esp32SystemTime.h,
// Esp32Timer.h.
#pragma once

#include <WorldTime/Civil.h>
#include <WorldTime/Clock.h>
#include <WorldTime/Sources.h>
#include <WorldTime/Zone.h>
