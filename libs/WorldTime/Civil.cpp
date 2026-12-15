#include <WorldTime/Civil.h>

namespace worldtime {

namespace {

int64_t floorDiv(int64_t a, int64_t b) {
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}

void put2(char* p, unsigned v) {
    p[0] = static_cast<char>('0' + (v / 10) % 10);
    p[1] = static_cast<char>('0' + v % 10);
}

}  // namespace

bool isLeapYear(int32_t y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

uint8_t daysInMonth(int32_t year, uint8_t month) {
    static const uint8_t kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) return 0;
    if (month == 2 && isLeapYear(year)) return 29;
    return kDays[month - 1];
}

bool isValid(const DateTime& dt) {
    return dt.month >= 1 && dt.month <= 12 && dt.day >= 1 && dt.day <= daysInMonth(dt.year, dt.month) && dt.hour < 24 && dt.minute < 60 &&
           dt.second < 60;
}

// Days from civil (public domain algorithm of Howard Hinnant): shifts the year to start in March so the leap day is the
// last day of the "year".
int64_t daysFromCivil(int32_t year, unsigned month, unsigned day) {
    int64_t y = year;
    if (month <= 2) --y;
    const int64_t era = floorDiv(y, 400);
    const int64_t yoe = y - era * 400;                                                    // 0..399
    const int64_t doy = (153 * (static_cast<int64_t>(month) + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;  // 0..365
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;                            // 0..146096
    return era * 146097 + doe - 719468;
}

uint8_t weekdayOfDays(int64_t days) { return static_cast<uint8_t>(((days % 7) + 7 + 4) % 7); }

Seconds toSeconds(const DateTime& dt) {
    return daysFromCivil(dt.year, dt.month, dt.day) * 86400 + static_cast<int64_t>(dt.hour) * 3600 + static_cast<int64_t>(dt.minute) * 60 + dt.second;
}

DateTime fromSeconds(Seconds s) {
    const int64_t days = floorDiv(s, 86400);
    const int64_t rem = s - days * 86400;

    const int64_t z = days + 719468;
    const int64_t era = floorDiv(z, 146097);
    const int64_t doe = z - era * 146097;                                                       // 0..146096
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;                  // 0..399
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);                                // 0..365
    const int64_t mp = (5 * doy + 2) / 153;                                                     // 0..11
    const int64_t d = doy - (153 * mp + 2) / 5 + 1;                                             // 1..31
    const int64_t m = mp < 10 ? mp + 3 : mp - 9;                                                // 1..12

    DateTime dt;
    dt.year = static_cast<int32_t>(yoe + era * 400 + (m <= 2 ? 1 : 0));
    dt.month = static_cast<uint8_t>(m);
    dt.day = static_cast<uint8_t>(d);
    dt.hour = static_cast<uint8_t>(rem / 3600);
    dt.minute = static_cast<uint8_t>((rem % 3600) / 60);
    dt.second = static_cast<uint8_t>(rem % 60);
    dt.weekday = weekdayOfDays(days);
    return dt;
}

size_t formatDateTime(char* buf, size_t cap, const DateTime& dt) {
    if (cap == 0) return 0;
    if (cap < 20) {
        buf[0] = '\0';
        return 0;
    }
    const unsigned y = static_cast<unsigned>(dt.year < 0 ? 0 : dt.year > 9999 ? 9999 : dt.year);
    put2(buf, y / 100);
    put2(buf + 2, y % 100);
    buf[4] = '-';
    put2(buf + 5, dt.month);
    buf[7] = '-';
    put2(buf + 8, dt.day);
    buf[10] = ' ';
    put2(buf + 11, dt.hour);
    buf[13] = ':';
    put2(buf + 14, dt.minute);
    buf[16] = ':';
    put2(buf + 17, dt.second);
    buf[19] = '\0';
    return 19;
}

}  // namespace worldtime
