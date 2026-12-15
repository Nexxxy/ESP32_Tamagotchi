// Time zones of WorldTime: world seconds (UTC) -> local time, with daylight saving time (DST) from a POSIX-TZ-like
// rule. Own small implementation (no newlib setenv/tzset/localtime), so it works the same on the ESP32 and in the
// host tests.
//
// A zone is the data of a POSIX TZ string, "std offset [dst [offset] [,start[/time],end[/time]]]", restricted to the
// "Mm.w.d" rule form (month, week 1..5 where 5 = last, weekday 0 = Sunday):
//
//   Zone z;
//   parsePosixTz("CET-1CEST,M3.5.0,M10.5.0/3", z);   // Central Europe, same as kEuropeBerlin
//   LocalTime lt = toLocal(z, utcSeconds);
//
// The offsets are seconds EAST of UTC (the POSIX string has the opposite sign: "CET-1" is UTC+1). The rule times
// are wall-clock times: the start time is read on the standard clock (before the change), the end time on the
// daylight clock (before the change), like POSIX. The EU rule "last Sunday of March/October at 01:00 UTC" is
// 02:00 CET -> 03:00 CEST and 03:00 CEST -> 02:00 CET, i.e. "M3.5.0,M10.5.0/3".
#pragma once

#include <cstdint>

#include <WorldTime/Civil.h>

namespace worldtime {

// "Mm.w.d/time": the d-th weekday of week w of month m, at timeS seconds after local midnight.
struct TransitionRule {
    uint8_t month = 3;      // 1..12
    uint8_t week = 5;       // 1..5 (5 = last)
    uint8_t weekday = 0;    // 0 = Sunday .. 6 = Saturday
    int32_t timeS = 7200;   // seconds after local midnight (POSIX default 02:00)
};

struct Zone {
    char stdName[8] = "UTC";
    char dstName[8] = "";
    int32_t stdOffsetS = 0;  // seconds east of UTC
    int32_t dstOffsetS = 0;  // seconds east of UTC (only used if hasDst)
    bool hasDst = false;
    TransitionRule dstStart;  // start of the daylight saving time
    TransitionRule dstEnd;    // end of the daylight saving time
};

struct LocalTime {
    DateTime time;               // local calendar date and time
    int32_t offsetS = 0;         // offset from UTC that applies (seconds east)
    bool dst = false;            // daylight saving time in effect
    const char* name = "";       // abbreviation ("CET"/"CEST"); points into the Zone passed to toLocal()
};

// Central Europe (Berlin and others): CET-1CEST,M3.5.0,M10.5.0/3.
inline constexpr Zone kEuropeBerlin = {"CET", "CEST", 3600, 7200, true, {3, 5, 0, 7200}, {10, 5, 0, 10800}};

// Parses a POSIX TZ string (see top of the file). Returns false and leaves out untouched for anything else
// (the forms "Jn" and "n" of the rules are not supported). Names longer than 7 characters are cut.
bool parsePosixTz(const char* tz, Zone& out);

// Day of month (1..31) of the transition rule in a year.
uint8_t ruleDay(int32_t year, const TransitionRule& rule);

// World seconds (UTC) of the start / end of the daylight saving time in the local year `year` of the zone.
// Only valid if zone.hasDst.
Seconds dstStartUtc(const Zone& zone, int32_t year);
Seconds dstEndUtc(const Zone& zone, int32_t year);

// Local time of world seconds in a zone.
LocalTime toLocal(const Zone& zone, Seconds utc);

// The next instant (world seconds, STRICTLY after utcNow) at which the local wall clock of the zone shows hour:minute
// (second 0): "the next 02:00". Daylight saving time is taken into account:
//  - if hour:minute does not exist on that local day (the clock jumps over it), the result is the first instant that does
//    exist afterwards (the moment of the change, e.g. 03:00 for 02:00 .. 02:59 at the start of the daylight saving time);
//  - if it exists twice (the clock is set back), only the first occurrence counts: once it has passed, the next result
//    is the following local day (never the repetition an hour later).
// Returns false (out untouched) for hour outside 0..23 or minute outside 0..59.
bool nextLocalTime(Seconds utcNow, const Zone& zone, int hour, int minute, Seconds& out);

}  // namespace worldtime
