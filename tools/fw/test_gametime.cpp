// Tests of the game clock (src/core/gametime): whole game minutes from real time x factor, the rest is
// kept (many small take() calls give the same total as one), factor change in the middle, factor 0
// (paused), large values (weeks at factor 1440, saturation) and usToNextMinute().

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/gametime/gametime.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

constexpr uint64_t kMin = 60000000ull;  // one real minute in us
constexpr uint64_t kSec = 1000000ull;

// Total minutes taken when real time runs from 0 to total in pieces of chunk us at the given factor.
uint64_t chunkedTotal(uint32_t factor, uint64_t total, uint64_t chunk, uint64_t origin = 0) {
    gametime::GameClock c;
    c.reset(origin);
    c.setFactor(factor, origin);
    uint64_t minutes = 0;
    for (uint64_t t = 0; t < total;) {
        t = t + chunk < total ? t + chunk : total;
        minutes += c.take(origin + t);
    }
    return minutes;
}

}  // namespace

void gametimeCases() {
    runCase("gametime: constants and defaults", [] {
        check(gametime::kNever == UINT64_MAX, "kNever is UINT64_MAX");
        check(gametime::kMaxFactor == 1440, "maximum factor 1440");
        check(gametime::kGameUsPerMinute == 60000000ull, "a game minute is 60 000 000 game-us");
        gametime::GameClock c;
        check(c.factor() == 1, "the default factor is 1");
        c.reset(5 * kSec);
        check(c.take(5 * kSec) == 0, "nothing at the reset time");
    });

    runCase("gametime: factor 1 is real time, the rest is kept", [] {
        gametime::GameClock c;
        c.reset(1000);
        check(c.take(1000 + kMin - 1) == 0, "one us before the first minute: 0");
        check(c.take(1000 + kMin) == 1, "the first minute");
        check(c.take(1000 + kMin) == 0, "the same time again: 0");
        check(c.take(1000 + 2 * kMin - 1) == 0, "just before the second minute: 0");
        check(c.take(1000 + 2 * kMin) == 1, "the second minute (the rest was kept)");
        check(c.take(1000 + 5 * kMin + 30 * kSec) == 3, "3 minutes at once, 30 s rest");
        check(c.take(1000 + 6 * kMin) == 1, "the rest of 30 s plus 30 s makes a minute");
    });

    runCase("gametime: factor 60 and 1440", [] {
        gametime::GameClock c;
        c.reset(0);
        c.setFactor(60, 0);
        check(c.factor() == 60, "factor 60");
        check(c.take(kSec) == 1, "1 real second = 1 game minute at 60");
        check(c.take(10 * kSec) == 9, "9 more");
        c.setFactor(1440, 10 * kSec);
        check(c.take(10 * kSec + kSec) == 24, "1440: 1 s = 24 minutes");
        check(c.take(10 * kSec + kSec + 41666) == 0, "41666 us = 59.99904 game s: not yet a minute");
        check(c.take(10 * kSec + kSec + 41667) == 1, "41667 us at 1440: a minute");
    });

    runCase("gametime: one take equals many takes (every factor, every piece size)", [] {
        const uint32_t factors[] = {1, 2, 3, 7, 60, 100, 999, 1440};
        const uint64_t totals[] = {300001, kMin - 1, kMin, 90 * kSec, 7 * kMin + 12345, 3600 * kSec + 1, 86400 * kSec};
        const uint64_t chunks[] = {1, 7, 1000, 123457, kSec, 59 * kSec, kMin, 17 * kMin};
        unsigned compared = 0;
        for (uint32_t f : factors) {
            for (uint64_t total : totals) {
                const uint64_t once = chunkedTotal(f, total, total);
                const uint64_t expected = total * f / kMin;  // the exact whole minutes
                check(once == expected, "factor " + std::to_string(f) + ", " + std::to_string(total) + " us in one take: " +
                                            std::to_string(once) + ", want " + std::to_string(expected));
                for (uint64_t chunk : chunks) {
                    if (total / chunk > 100000) continue;  // not too many pieces (run time)
                    const uint64_t many = chunkedTotal(f, total, chunk, 7 * kSec);  // a non-zero origin too
                    check(many == once, "factor " + std::to_string(f) + ", " + std::to_string(total) + " us in pieces of " +
                                            std::to_string(chunk) + ": " + std::to_string(many) + ", want " + std::to_string(once));
                    ++compared;
                }
            }
        }
        check(compared > 200, "many comparisons: " + std::to_string(compared));
    });

    runCase("gametime: factor change in the middle counts the time before with the old factor", [] {
        gametime::GameClock c;
        c.reset(0);
        // 30 s at factor 1, then factor 60: 30 s game time + 90 s real at 60 = 30 s + 90 min
        c.setFactor(1, 0);
        c.setFactor(60, 30 * kSec);
        check(c.take(30 * kSec) == 0, "30 s game time pending: no minute yet");
        check(c.take(31 * kSec) == 1, "after 1 more second at 60: 30 s + 60 s = a minute");
        check(c.take(31 * kSec + 30 * kSec) == 30, "30 s at 60 = 30 minutes");
        // the caller does not have to take() before setFactor(): a whole minute stays pending
        gametime::GameClock d;
        d.reset(0);
        d.setFactor(1440, 0);
        d.setFactor(1, kSec);  // 1 s at 1440 = 24 minutes, taken later
        check(d.take(kSec) == 24, "24 minutes of the old factor were kept pending");
        check(d.take(kSec + kMin) == 1, "then real time");
        // a change to the same factor changes nothing
        gametime::GameClock e;
        e.reset(0);
        e.setFactor(5, 0);
        e.setFactor(5, 20 * kSec);
        e.setFactor(5, 40 * kSec);
        check(e.take(60 * kSec) == 5, "60 s at 5 = 5 minutes, changes to the same factor are neutral");
        // limited to the maximum
        gametime::GameClock f;
        f.reset(0);
        f.setFactor(100000, 0);
        check(f.factor() == 1440, "factors above 1440 are limited to 1440");
    });

    runCase("gametime: factor 0 pauses; the time of the pause does not count", [] {
        gametime::GameClock c;
        c.reset(0);
        c.setFactor(0, 0);
        check(c.factor() == 0, "factor 0");
        check(c.take(100 * kMin) == 0, "paused: no minutes however long");
        check(c.usToNextMinute(100 * kMin) == gametime::kNever, "paused: never");
        c.setFactor(1, 100 * kMin);
        check(c.take(100 * kMin + 30 * kSec) == 0, "after the pause only the new time counts");
        check(c.take(100 * kMin + kMin) == 1, "one minute after the end of the pause");
        // pausing in the middle keeps the pending rest
        gametime::GameClock d;
        d.reset(0);
        d.setFactor(1, 0);
        d.setFactor(0, 40 * kSec);
        check(d.take(1000 * kMin) == 0, "40 s rest, paused");
        d.setFactor(1, 1000 * kMin);
        check(d.take(1000 * kMin + 20 * kSec) == 1, "the 40 s rest plus 20 s make a minute");
        // factor 0 from the start
        gametime::GameClock e;
        e.setFactor(0, 0);
        e.reset(kMin);
        check(e.take(5 * kMin) == 0 && e.usToNextMinute(5 * kMin) == gametime::kNever, "reset keeps the factor 0");
    });

    runCase("gametime: large values do not overflow (weeks at factor 1440)", [] {
        gametime::GameClock c;
        c.reset(0);
        c.setFactor(1440, 0);
        const uint64_t thirtyDays = 30ull * 86400ull * kSec;
        check(c.take(thirtyDays) == 62208000u, "30 days at 1440 = 62 208 000 minutes");
        // 12 weeks in one take, a non-zero origin near the 2^63 mark of the time counter
        gametime::GameClock d;
        const uint64_t origin = 1ull << 62;
        d.reset(origin);
        d.setFactor(1440, origin);
        check(d.take(origin + 84ull * 86400ull * kSec) == 84u * 1440u * 1440u, "84 days at 1440 from a huge origin");
        // an absurd value saturates instead of wrapping
        gametime::GameClock e;
        e.reset(0);
        e.setFactor(1440, 0);
        check(e.usToNextMinute(UINT64_MAX / 2) == 0, "saturated: a minute is due");
        check(e.take(UINT64_MAX / 2) == UINT32_MAX, "saturates at UINT32_MAX minutes");
        gametime::GameClock f;
        f.reset(0);
        f.setFactor(1, 0);
        const uint64_t years = 20ull * 365ull * 86400ull * kSec;
        check(f.take(years) == 20u * 365u * 1440u, "20 years at factor 1");
    });

    runCase("gametime: time going backwards counts as no time", [] {
        gametime::GameClock c;
        c.reset(10 * kMin);
        check(c.take(5 * kMin) == 0, "earlier than the reset: nothing");
        check(c.take(10 * kMin + 30 * kSec) == 0, "30 s after the reset");
        check(c.take(10 * kMin + kMin) == 1, "a minute after the reset");
        check(c.take(10 * kMin) == 0, "backwards again: nothing");
        check(c.take(10 * kMin + 2 * kMin) == 1, "and on: exactly the time since the last take counts");
    });

    runCase("gametime: usToNextMinute", [] {
        gametime::GameClock c;
        c.reset(0);
        check(c.usToNextMinute(0) == kMin, "factor 1 at the reset: a full minute");
        check(c.usToNextMinute(1) == kMin - 1, "1 us later");
        check(c.usToNextMinute(kMin - 1) == 1, "1 us before");
        check(c.usToNextMinute(kMin) == 0, "due now");
        check(c.usToNextMinute(5 * kMin) == 0, "overdue: 0");
        check(c.take(kMin + 10 * kSec) == 1, "take one");
        check(c.usToNextMinute(kMin + 10 * kSec) == 50 * kSec, "50 s to the next, from the rest of 10 s");
        // the result is exact for every factor: due at the time, not yet one us earlier (rounded up)
        const uint32_t factors[] = {1, 2, 3, 7, 11, 60, 99, 100, 1000, 1439, 1440};
        for (uint32_t f : factors) {
            for (uint64_t start : {0ull, 12345ull, 5 * kSec + 7}) {
                gametime::GameClock g;
                g.reset(1000);
                g.setFactor(f, 1000);
                g.take(1000 + start);  // some rest is pending
                const uint64_t now = 1000 + start;
                const uint64_t us = g.usToNextMinute(now);
                check(us != gametime::kNever && us > 0, "a time ahead at factor " + std::to_string(f));
                gametime::GameClock before = g, at = g;
                check(before.take(now + us - 1) == 0, "factor " + std::to_string(f) + ": 1 us before it is not due");
                check(at.take(now + us) == 1, "factor " + std::to_string(f) + ": at that time it is due");
            }
        }
        const gametime::GameClock& cc = c;
        check(cc.usToNextMinute(2 * kMin) == 0, "const access");
    });
}

}  // namespace fwtest
