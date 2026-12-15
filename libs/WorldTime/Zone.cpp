#include <WorldTime/Zone.h>

namespace worldtime {

namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }

bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

// Reads an unsigned decimal number (1 to 4 digits).
bool parseNumber(const char*& p, int32_t& out) {
    if (!isDigit(*p)) return false;
    int32_t v = 0;
    int digits = 0;
    while (isDigit(*p)) {
        if (++digits > 4) return false;
        v = v * 10 + (*p - '0');
        ++p;
    }
    out = v;
    return true;
}

// Zone name: three or more letters, or any characters between '<' and '>'.
bool parseName(const char*& p, char (&dest)[8]) {
    const char* start = p;
    size_t len = 0;
    if (*p == '<') {
        ++p;
        start = p;
        while (*p != '\0' && *p != '>') ++p;
        if (*p != '>') return false;
        len = static_cast<size_t>(p - start);
        ++p;
    } else {
        while (isAlpha(*p)) ++p;
        len = static_cast<size_t>(p - start);
    }
    if (len < 3) return false;
    const size_t n = len < sizeof(dest) - 1 ? len : sizeof(dest) - 1;
    for (size_t i = 0; i < n; ++i) dest[i] = start[i];
    dest[n] = '\0';
    return true;
}

// [+|-]hh[:mm[:ss]] -> signed seconds as written (POSIX sign: positive = west of UTC).
bool parseOffset(const char*& p, int32_t& out) {
    int32_t sign = 1;
    if (*p == '+') ++p;
    else if (*p == '-') {
        sign = -1;
        ++p;
    }
    int32_t h = 0, m = 0, s = 0;
    if (!parseNumber(p, h)) return false;
    if (*p == ':') {
        ++p;
        if (!parseNumber(p, m)) return false;
        if (*p == ':') {
            ++p;
            if (!parseNumber(p, s)) return false;
        }
    }
    if (m > 59 || s > 59) return false;
    out = sign * (h * 3600 + m * 60 + s);
    return true;
}

// Mm.w.d[/time]
bool parseRule(const char*& p, TransitionRule& out) {
    if (*p != 'M') return false;
    ++p;
    int32_t m = 0, w = 0, d = 0;
    if (!parseNumber(p, m) || *p != '.') return false;
    ++p;
    if (!parseNumber(p, w) || *p != '.') return false;
    ++p;
    if (!parseNumber(p, d)) return false;
    if (m < 1 || m > 12 || w < 1 || w > 5 || d > 6) return false;
    TransitionRule r;
    r.month = static_cast<uint8_t>(m);
    r.week = static_cast<uint8_t>(w);
    r.weekday = static_cast<uint8_t>(d);
    r.timeS = 7200;
    if (*p == '/') {
        ++p;
        int32_t t = 0;
        if (!parseOffset(p, t)) return false;
        r.timeS = t;
    }
    out = r;
    return true;
}

// Local wall-clock instant of a rule in a year, as "seconds" in a timeline where the wall clock is read as if it was UTC.
Seconds ruleWallSeconds(int32_t year, const TransitionRule& rule) {
    return daysFromCivil(year, rule.month, ruleDay(year, rule)) * 86400 + rule.timeS;
}

// The first instant at which the local wall clock of the zone reads `wall` (a wall time written as "seconds as if it was UTC"),
// or, if the clock jumps over it, the first instant after the gap.
Seconds firstInstantOfWall(const Zone& zone, Seconds wall) {
    const int32_t offsets[2] = {zone.stdOffsetS, zone.dstOffsetS};
    const int count = zone.hasDst ? 2 : 1;
    bool found = false;
    Seconds best = 0;
    for (int i = 0; i < count; ++i) {   // a candidate counts if the zone really uses that offset at that instant
        const Seconds u = wall - offsets[i];
        if (toLocal(zone, u).offsetS != offsets[i]) continue;
        if (!found || u < best) best = u;
        found = true;
    }
    if (found) return best;

    // In a gap: the two candidates enclose the change of the offset; search it (the first instant with the new offset).
    Seconds lo = wall - zone.stdOffsetS;
    Seconds hi = wall - zone.dstOffsetS;
    if (lo > hi) {
        const Seconds t = lo;
        lo = hi;
        hi = t;
    }
    const int32_t before = toLocal(zone, lo).offsetS;
    if (toLocal(zone, hi).offsetS == before) return hi;   // not expected: no change between the candidates
    while (hi - lo > 1) {
        const Seconds mid = lo + (hi - lo) / 2;
        if (toLocal(zone, mid).offsetS == before) lo = mid;
        else hi = mid;
    }
    return hi;
}

}  // namespace

bool parsePosixTz(const char* tz, Zone& out) {
    if (tz == nullptr) return false;
    Zone z;
    const char* p = tz;
    int32_t off = 0;
    if (!parseName(p, z.stdName) || !parseOffset(p, off)) return false;
    z.stdOffsetS = -off;
    if (*p == '\0') {
        out = z;
        return true;
    }
    if (!parseName(p, z.dstName)) return false;
    z.hasDst = true;
    z.dstOffsetS = z.stdOffsetS + 3600;
    if (*p != ',' && *p != '\0') {
        if (!parseOffset(p, off)) return false;
        z.dstOffsetS = -off;
    }
    if (*p == '\0') {
        // POSIX leaves the default to the implementation; use the US rule like glibc: second Sunday of March to first
        // Sunday of November, 02:00.
        z.dstStart = TransitionRule{3, 2, 0, 7200};
        z.dstEnd = TransitionRule{11, 1, 0, 7200};
    } else {
        if (*p != ',') return false;
        ++p;
        if (!parseRule(p, z.dstStart)) return false;
        if (*p != ',') return false;
        ++p;
        if (!parseRule(p, z.dstEnd)) return false;
        if (*p != '\0') return false;
    }
    out = z;
    return true;
}

uint8_t ruleDay(int32_t year, const TransitionRule& rule) {
    const int64_t first = daysFromCivil(year, rule.month, 1);
    const int firstWeekday = weekdayOfDays(first);
    int day = 1 + ((rule.weekday - firstWeekday + 7) % 7) + 7 * (rule.week - 1);  // first matching weekday + weeks
    const int len = daysInMonth(year, rule.month);
    while (day > len) day -= 7;  // week 5 = last
    return static_cast<uint8_t>(day);
}

Seconds dstStartUtc(const Zone& zone, int32_t year) { return ruleWallSeconds(year, zone.dstStart) - zone.stdOffsetS; }

Seconds dstEndUtc(const Zone& zone, int32_t year) { return ruleWallSeconds(year, zone.dstEnd) - zone.dstOffsetS; }

LocalTime toLocal(const Zone& zone, Seconds utc) {
    bool dst = false;
    if (zone.hasDst) {
        const int32_t year = fromSeconds(utc + zone.stdOffsetS).year;
        const Seconds start = dstStartUtc(zone, year);
        const Seconds end = dstEndUtc(zone, year);
        if (start < end) dst = utc >= start && utc < end;       // northern hemisphere
        else dst = !(utc >= end && utc < start);                // southern hemisphere: DST wraps around New Year
    }
    LocalTime lt;
    lt.dst = dst;
    lt.offsetS = dst ? zone.dstOffsetS : zone.stdOffsetS;
    lt.name = dst ? zone.dstName : zone.stdName;
    lt.time = fromSeconds(utc + lt.offsetS);
    return lt;
}

bool nextLocalTime(Seconds utcNow, const Zone& zone, int hour, int minute, Seconds& out) {
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
    const DateTime today = toLocal(zone, utcNow).time;
    const int64_t day0 = daysFromCivil(today.year, today.month, today.day);
    // Today's instant may have passed already; the next local day always lies ahead. The third day only covers odd zones.
    for (int k = 0; k < 3; ++k) {
        const Seconds wall = (day0 + k) * 86400 + hour * 3600 + minute * 60;
        const Seconds at = firstInstantOfWall(zone, wall);
        if (at > utcNow) {
            out = at;
            return true;
        }
    }
    return false;   // not reached for real zones
}

}  // namespace worldtime
