// Calendar arithmetic of WorldTime: world seconds (UTC, seconds since 1970-01-01 00:00:00) <-> civil date and
// time, leap years, weekday. Pure integer math in the proleptic Gregorian calendar; no <ctime>, no time zone
// database, no global state, so it behaves the same on the PC and on the ESP32.
#pragma once

#include <cstddef>
#include <cstdint>

namespace worldtime {

// World seconds: seconds since 1970-01-01 00:00:00 UTC (leap seconds are not counted, like POSIX time).
using Seconds = int64_t;

struct DateTime {
    int32_t year = 1970;
    uint8_t month = 1;    // 1..12
    uint8_t day = 1;      // 1..31
    uint8_t hour = 0;     // 0..23
    uint8_t minute = 0;   // 0..59
    uint8_t second = 0;   // 0..59
    uint8_t weekday = 4;  // 0 = Sunday .. 6 = Saturday (1970-01-01 was a Thursday)
};

bool isLeapYear(int32_t year);
// Days of a month (1..12) in a year; 0 for an invalid month.
uint8_t daysInMonth(int32_t year, uint8_t month);
// True if all fields are in range (day checked against the month, weekday ignored).
bool isValid(const DateTime& dt);

// Days since 1970-01-01 of a civil date (negative before 1970). The date is not validated.
int64_t daysFromCivil(int32_t year, unsigned month, unsigned day);
// Weekday (0 = Sunday) of a day number as returned by daysFromCivil().
uint8_t weekdayOfDays(int64_t days);

// World seconds of a civil date and time. The fields are not validated (see isValid()); weekday is ignored.
Seconds toSeconds(const DateTime& dt);
// Civil date and time of world seconds (weekday filled in).
DateTime fromSeconds(Seconds s);

// Writes "YYYY-MM-DD HH:MM:SS" plus the terminating zero into buf (19 characters + 1). Returns the length
// (19), or 0 if cap is too small (buf then holds an empty string if cap > 0).
size_t formatDateTime(char* buf, size_t cap, const DateTime& dt);

}  // namespace worldtime
