// Tests: the off time (Pet::restOff, Console::catchUp(minutes, false), command "time off"). The rules: src/core/game/off_time.cpp.
//
// Pet level tests use a game::Pet with the default balancing (class Life); the console tests use the command and its events.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "src/core/console/console.h"
#include "src/core/game/game.h"
#include "src/core/rng/rng.h"
#include "tools/sim/test_life.h"
#include "tools/sim/test_session.h"
#include "tools/sim/test_util.h"

namespace tama {
namespace test {

namespace {

using game::kAwake;
using game::kDaycare;
using game::kEgg;
using game::kNap;
using game::kNightSleep;

constexpr int32_t kHour = 60;

// Baby rates per minute (the pet of these tests is in stage 1).
struct Rates {
    double satt, spass, hyg;
    explicit Rates(const game::Rules& R, int stage = 1)
        : satt(R.rSatt * R.hungerF[stage]), spass(R.rSpass * R.spielF[stage]), hyg(R.rHyg * R.hygF[stage]) {}
};

std::string fmtClock(int32_t m) {
    m = ((m % 1440) + 1440) % 1440;
    char b[8];
    std::snprintf(b, sizeof b, "%02d:%02d", m / 60, m % 60);
    return b;
}

// --- Day, quiet time, sleep ---------------------------------------------------------------------

void testOffDay() {
    Life L(0, 11 * kHour);
    check(L.runToClock(12 * kHour), "setup: 12:00 reached");
    game::Pet& p = L.pet;
    check(p.stage() == 1 && p.mode() == kAwake, "setup: awake baby");
    p.hp = 70, p.satt = 90, p.spass = 90, p.hyg = 90, p.fit = 80;
    const int32_t minute = p.minute(), total = p.total();
    const bool lamp = p.lampOn();
    const game::OffReport rep = p.restOff(120);  // 12:00 - 14:00, no quiet time
    const Rates r(L.R);
    check(rep.minutes == 120 && rep.poops == 0 && !rep.woke && !rep.daycareEnded, "report of the day");
    check(near(p.satt, 90 - r.satt * 120), "day: satiety sinks with the day rate");
    check(near(p.spass, 90 - r.spass * 120), "day: fun sinks with the day rate");
    check(near(p.hyg, 90 - r.hyg * 120), "day: hygiene sinks with the day rate");
    check(p.fit == 80 && p.hp == 70, "day: fitness and HP stay");
    check(p.minute() == minute && p.stage() == 1 && p.total() == total, "the game minute, the stage and the end of life stand still");
    check(p.clockOffset() == 120, "the clock offset grows by the off time");
    check(p.info().mod == (12 * kHour + 120) % 1440, "the clock runs on");
    check(p.graceUntil() == minute + game::kGraceMinutes, "grace period: 30 game minutes");
    check(p.mode() == kAwake && p.lampOn() == lamp && p.alive() && !p.sick(), "still awake, alive, not sick");
}

void testOffQuietTime() {
    // awake pet in the quiet time (lamp on: it does not sleep): the rates of the quiet time, fitness stays
    Life L(0, 19 * kHour + 30);
    check(L.runToClock(20 * kHour), "setup: 20:00");
    game::Pet& p = L.pet;
    check(p.mode() == kAwake, "setup: awake in the quiet time (lamp on)");
    p.satt = 90, p.spass = 90, p.hyg = 90, p.fit = 80;
    p.restOff(4 * kHour);  // 20:00 - 00:00
    const Rates r(L.R);
    check(near(p.satt, 90 - r.satt * L.R.brake * 240), "quiet time: satiety with brake");
    check(near(p.spass, 90 - r.spass * L.R.brakeSpass * 240), "quiet time: fun with brakeSpass");
    check(near(p.hyg, 90 - r.hyg * L.R.brake * 240), "quiet time: hygiene with brake");
    check(p.fit == 80, "an awake pet does not regain fitness");
    check(p.mode() == kAwake, "stays awake");
}

// A pet that sleeps at about 22:00 (lamp off since 18:00, kept at full values) for the sleep tests.
void sleepyPet(Life& L, int32_t clock) {
    check(L.runToClock(18 * kHour), "setup: 18:00");
    L.pet.lightOff();
    check(L.runToClock(clock), "setup: clock reached");
}

void testOffSleepKeepsSleeping() {
    Life L(0, 17 * kHour + 30);
    sleepyPet(L, 19 * kHour);
    game::Pet& p = L.pet;
    check(p.mode() == kNightSleep, "setup: night sleep");
    p.fit = 45, p.satt = 90, p.spass = 90, p.hyg = 90;
    const game::OffReport rep = p.restOff(5 * kHour);  // 19:00 - 00:00, quiet time all the way
    check(near(p.fit, 45 + L.R.gNight * 300), "sleeping through the quiet time: fitness like night sleep");
    check(p.mode() == kNightSleep && !rep.woke, "inside the quiet time the pet sleeps on");
    const Rates r(L.R);
    check(near(p.satt, 90 - r.satt * L.R.brake * 300), "the needs sink with the quiet time rates");
}

void testOffSleepWakesInTheDay() {
    // evening: asleep at 22:00 with fitness 45, switched on at noon: awake, fitness regained (AH4)
    Life L(0, 17 * kHour + 30);
    sleepyPet(L, 22 * kHour);
    game::Pet& p = L.pet;
    check(p.mode() == kNightSleep, "setup: night sleep at 22:00");
    p.fit = 45, p.satt = 100, p.spass = 100, p.hyg = 100;
    const game::OffReport rep = p.restOff(14 * kHour);  // 22:00 - 12:00
    check(p.mode() == kAwake && rep.woke, "outside the quiet time the pet is awake");
    check(p.fit == 100, "fitness regained in the quiet time (capped at 100)");
    check(p.satt == 20, "satiety at the floor of 20");
    check(p.spass > 20 && p.spass < 100, "fun sinks slowly in the quiet time (brakeSpass), above the floor");
    check(p.lampOn(), "the lamp went on at Taghell by itself");
    check(p.graceUntil() == p.minute() + game::kGraceMinutes, "grace period after waking");

    // the same off time that ends inside the quiet time (22:00 - 03:00): fitness 45 + 5 h of night sleep, still asleep
    Life M(0, 17 * kHour + 30);
    sleepyPet(M, 22 * kHour);
    M.pet.fit = 45;
    const game::OffReport rep2 = M.pet.restOff(5 * kHour);
    check(M.pet.mode() == kNightSleep && !rep2.woke && near(M.pet.fit, 45 + M.R.gNight * 300), "ends in the quiet time: sleeps on");
}

void testOffNap() {
    // a nap at noon (fitness 20): the day costs and gives no fitness, the pet wakes up at the end (outside the quiet time)
    Life L(0, 11 * kHour);
    check(L.runToClock(12 * kHour), "setup: noon");
    game::Pet& p = L.pet;
    for (int i = 0; i < 12; i++) {
        p.fit = 20;
        p.satt = p.spass = p.hyg = 100;
        L.tick();
    }
    check(p.mode() == kNap, "setup: nap");
    p.fit = 20;
    const game::OffReport rep = p.restOff(3 * kHour);  // about 12:12 - 15:12
    check(p.fit == 20 && p.mode() == kAwake && rep.woke, "nap in the day: fitness stays, awake at the end");

    // a nap that goes into the quiet time: 17:00 - 21:00 regains fitness for the two hours after 18:00 and sleeps on
    Life M(0, 16 * kHour + 30);
    check(M.runToClock(17 * kHour), "setup: 17:00");
    for (int i = 0; i < 12; i++) {
        M.pet.fit = 20;
        M.pet.satt = M.pet.spass = M.pet.hyg = 100;
        M.tick();
    }
    check(M.pet.mode() == kNap, "setup: nap at 17:12");
    const int32_t clock = M.clock();
    M.pet.fit = 20;
    const int32_t toQuiet = ((18 * kHour - clock) % 1440 + 1440) % 1440;
    const int32_t off = toQuiet + 119;  // two hours of the quiet time (the minute with the clock 18:00 is the first of them)
    M.pet.restOff(off);
    check(near(M.pet.fit, 20 + M.R.gNight * 120) && M.pet.mode() == kNap, "nap into the quiet time: fitness only in the quiet time, sleeps on");
}

void testOffOverMidnight() {
    Life L(0, 22 * kHour + 30);
    check(L.runToClock(23 * kHour), "setup: 23:00");
    game::Pet& p = L.pet;
    const int32_t day = p.info().day;
    p.restOff(4 * kHour);
    check(p.info().mod == 3 * kHour, "over midnight: 03:00");
    check(p.info().day == day + 1, "over midnight: the next calendar day");
    check(p.clockOffset() == 240, "offset");
}

void testOffLamp() {
    // lamp off at 22:00: still off after 4 hours (02:00), on after 12 hours (10:00, Taghell 08:00 passed)
    Life L(0, 17 * kHour + 30);
    sleepyPet(L, 22 * kHour);
    game::Pet& p = L.pet;
    check(!p.lampOn(), "setup: lamp off");
    p.restOff(4 * kHour);
    check(!p.lampOn(), "02:00: the lamp is still off");
    p.restOff(8 * kHour);  // 02:00 - 10:00
    check(p.lampOn(), "10:00: the lamp went on at Taghell");
}

// --- Egg -----------------------------------------------------------------------------------------

void testOffEgg() {
    Life L(0, 7 * kHour + 50);
    game::Pet& p = L.pet;
    L.tick();  // minute 0, still the egg (2-4 minutes)
    check(p.mode() == kEgg && p.minute() == 0, "setup: egg");
    p.lightOff();
    p.restOff(5);  // 07:50 + 5: before Taghell
    check(!p.lampOn() && p.mode() == kEgg, "egg: lamp stays off before Taghell");
    p.restOff(30);  // passes 08:00
    check(p.lampOn(), "egg: the lamp goes on at Taghell");
    check(p.mode() == kEgg && p.stage() == 0 && p.minute() == 0 && p.satt == 100 && p.hyg == 100, "egg: nothing else changes");
    check(p.clockOffset() == 35 && p.graceUntil() == -1, "egg: only the clock offset (no grace period)");

    // before the first minute step the clock offset moves the first minute
    Life M(0, 10 * kHour);
    M.pet.restOff(60);
    M.tick();
    check(M.pet.minute() == 0 && M.pet.info().mod == 11 * kHour, "before the first minute: the first minute step has the later clock");
}

// --- Floors, heaps, grace ---------------------------------------------------------------------

void testOffFloor() {
    Life L(0, 11 * kHour);
    check(L.runToClock(12 * kHour), "setup");
    game::Pet& p = L.pet;
    p.satt = 25, p.spass = 22, p.hyg = 5, p.fit = 80;
    p.restOff(600);
    check(p.satt == 20 && p.spass == 20, "satiety and fun do not fall below 20");
    check(p.hyg == 0, "hygiene may reach 0");

    Life M(0, 11 * kHour);
    check(M.runToClock(12 * kHour), "setup");
    M.pet.satt = 10, M.pet.spass = 0;
    M.pet.restOff(600);
    check(M.pet.satt == 10 && M.pet.spass == 0, "a value below the floor stays (not raised)");
}

void testOffNoHarm() {
    // low HP, empty needs, ten days off: no death, no illness, no aging
    Life L(0, 11 * kHour);
    check(L.runToClock(12 * kHour), "setup");
    game::Pet& p = L.pet;
    p.hp = 3, p.satt = 0, p.spass = 0, p.hyg = 0, p.fit = 5;
    const int32_t minute = p.minute();
    const bool sick = p.sick();
    p.restOff(10 * 1440);
    check(p.alive() && !p.dead() && p.hp == 3, "off time: no death, HP stays");
    check(p.sick() == sick, "off time: no illness");
    check(p.stage() == 1 && p.minute() == minute, "off time: no aging, no stage change");
    check(p.fit == 5, "off time: fitness never sinks");
    check(p.clockOffset() == 10 * 1440, "off time: the clock offset");
}

// Feeds the pet and ticks until the heap lies (the meal makes the heap clock produce one).
void feedUntilHeap(Life& L, int heaps) {
    L.pet.feed();
    for (int i = 0; i < 400 && L.pet.poopCount() < heaps; i++) L.tick(true);
}

void testOffHeaps() {
    // one meal, one heap: the heap clock runs on in the off time; a second run without a meal waits
    Life L(0, 11 * kHour);
    L.run(6, true);
    game::Pet& p = L.pet;
    check(p.stage() == 1 && p.poopCount() == 0, "setup: hatched, no heap");
    p.feed();
    p.satt = p.spass = p.hyg = 100;
    const game::OffReport rep = p.restOff(180);
    check(rep.poops == 1 && p.poopCount() == 1, "one meal: one heap appears in the off time");
    check(p.poopTime(0) == p.minute(), "the heap lies since the game minute that stands (age 0)");
    const Rates r(L.R);
    const double dD = L.R.poopDrain;
    check(p.hyg < 100 - r.hyg * 180 - dD * 50 && p.hyg > 100 - r.hyg * 180 - dD * 180, "the lying heap costs dirt from its time on");
    const game::OffReport rep2 = p.restOff(2000);
    check(rep2.poops == 0 && p.poopCount() == 1, "no second meal: no second heap");

    // up to poopMax: three heaps lie, a meal more and a long off time: no fourth
    Life M(0, 11 * kHour);
    M.run(6, true);
    for (int h = 1; h <= M.R.poopMax; h++) feedUntilHeap(M, h);
    check(M.pet.poopCount() == M.R.poopMax, "setup: poopMax heaps");
    M.pet.feed();
    const game::OffReport rep3 = M.pet.restOff(600);
    check(rep3.poops == 0 && M.pet.poopCount() == M.R.poopMax, "the limit holds in the off time");
}

void testOffGrace() {
    auto make = [](Life& L) {
        check(L.runToClock(12 * kHour), "setup");
        L.pet.hp = 80;
        L.pet.fit = 80;
    };
    Life A(0, 11 * kHour);
    make(A);
    A.pet.restOff(10);
    A.pet.satt = 5;  // a strong deficit: hunger
    for (int i = 0; i < game::kGraceMinutes; i++) A.tick();
    check(A.pet.hp == 80, "grace period: 30 minutes without HP loss from the deficit");
    A.tick();
    check(A.pet.hp < 80, "after the grace period the deficit costs HP again");

    Life B(0, 11 * kHour);  // control: no off time, the deficit costs HP at once
    make(B);
    B.pet.satt = 5;
    B.tick();
    check(B.pet.hp < 80, "control without an off time: the deficit costs HP in the first minute");
}

// --- Daycare ---------------------------------------------------------------------------------------

void testOffDaycare() {
    Life L(0, 9 * kHour + 30);
    check(L.runToClock(10 * kHour), "setup: 10:00");
    game::Pet& p = L.pet;
    L.refill();
    p.daycareStart();
    check(p.mode() == kDaycare && p.daycareMinutesToReturn() == L.R.betrMax, "setup: daycare, maximum duration");
    const Rates r(L.R);
    const double f = L.R.betrAbbau;
    p.restOff(300);
    check(p.mode() == kDaycare, "still in the daycare");
    check(p.daycareMinutesToReturn() == L.R.betrMax - 300, "the maximum duration counts in real time");
    check(near(p.satt, 100 - r.satt * f * 300) && near(p.fit, 100 - L.R.rFit * f * 300), "daycare rules: sinks slowly");
    check(p.hyg == 100, "daycare: hygiene does not sink");

    // 400 more minutes: the daycare ends after its remaining 299 minutes, 101 awake minutes in the quiet time follow (20:00 - 21:41)
    const game::OffReport rep = p.restOff(400);
    check(rep.daycareEnded && p.mode() == kAwake, "the maximum duration is over: the pet is back");
    check(near(p.satt, L.R.bSatt - r.satt * L.R.brake * 101), "satiety: the floor of the hand-over, then the off rules");
    check(near(p.hyg, 100 - r.hyg * L.R.brake * 101), "hygiene sinks only after the daycare");
    check(p.fit > L.R.bFit && p.fit < 100, "fitness sank in the daycare, not afterwards");
}

void testOffDaycareLowerLimits() {
    Life L(0, 9 * kHour + 30, 1, [](Balance& b) { b.betreuung.modus = 0; });
    check(L.runToClock(10 * kHour), "setup");
    game::Pet& p = L.pet;
    L.refill();
    p.daycareStart();
    p.restOff(590);
    check(p.mode() == kDaycare && p.satt == L.R.bSatt && p.fit == L.R.bFit, "mode lower limits: satiety and fitness at the limits");
    check(p.hyg == 100, "no dirt in the daycare");
}

// --- The blocks against the minute loop -----------------------------------------------------------

// What the off time does to satiety, fun, hygiene and fitness, minute by minute (the reference of the blocks).
void minuteLoop(const game::Rules& R, int stage, int heaps, bool slept, int32_t clock, int32_t minutes, double v[4]) {
    double& satt = v[0];
    double& spass = v[1];
    double& hyg = v[2];
    double& fit = v[3];
    const Rates r(R, stage);
    const double dD = R.poopDrain * heaps;
    for (int32_t k = 1; k <= minutes; k++) {
        const bool schon = R.schon.has((clock + k) % 1440);
        if (satt > 20) satt = std::max(20.0, satt - r.satt * (schon ? R.brake : 1));
        if (spass > 20) spass = std::max(20.0, spass - r.spass * (schon ? R.brakeSpass : 1));
        hyg = schon ? hyg - r.hyg * R.brake - (R.poopRest ? 0 : dD * R.brake) : hyg - r.hyg - dD;
        if (hyg < 0) hyg = 0;
        if (slept && schon) fit = std::min(100.0, fit + R.gNight);
    }
}

void testOffBlocksEqualMinutes() {
    rng::Mulberry32 dice(4242);
    int cases = 0, bad = 0;
    std::string first;
    for (int c = 0; c < 240; c++) {
        const bool sleepCase = c % 3 == 0;
        const bool heapCase = c % 4 == 1;
        Life L(0, 17 * kHour + 30, 1 + static_cast<uint32_t>(c));
        game::Pet& p = L.pet;
        L.run(6, true);
        if (heapCase) {
            for (int h = 1; h <= 1 + c % 2; h++) feedUntilHeap(L, h);
        }
        int32_t target;
        if (sleepCase) {
            L.runToClock(18 * kHour);
            p.lightOff();
            target = (18 * kHour + 10 + static_cast<int32_t>(dice.next() * 12 * kHour)) % 1440;  // 18:10 - 06:10
        } else {
            target = static_cast<int32_t>(dice.next() * 1440);
        }
        if (!L.runToClock(target)) continue;
        if (sleepCase && p.mode() != kNightSleep) continue;
        p.satt = 20 + dice.next() * 80, p.spass = 20 + dice.next() * 80, p.hyg = dice.next() * 100, p.fit = 20 + dice.next() * 80;
        double v[4] = {p.satt, p.spass, p.hyg, p.fit};
        const int32_t minutes = 1 + static_cast<int32_t>(dice.next() * 2500);
        const bool slept = p.asleep();
        const int heaps = p.poopCount();
        const int32_t clock = p.info().mod;
        minuteLoop(L.R, p.stage(), heaps, slept, clock, minutes, v);
        p.restOff(minutes);
        cases++;
        const bool same = near(p.satt, v[0]) && near(p.spass, v[1]) && near(p.hyg, v[2]) && near(p.fit, v[3]);
        if (!same) {
            bad++;
            if (first.empty()) {
                first = "case " + std::to_string(c) + " minutes " + std::to_string(minutes) + " clock " + fmtClock(clock) + ": satt " +
                        num(p.satt) + "/" + num(v[0]) + " spass " + num(p.spass) + "/" + num(v[1]) + " hyg " + num(p.hyg) + "/" +
                        num(v[2]) + " fit " + num(p.fit) + "/" + num(v[3]);
            }
        }
    }
    check(bad == 0, "blocks equal the minute loop: " + std::to_string(bad) + " of " + std::to_string(cases) + " differ " + first);
    check(cases > 150, "enough cases ran: " + std::to_string(cases));
    note(std::to_string(cases) + " off times (awake, asleep, with heaps) compared with the minute loop");
}

// --- Console -----------------------------------------------------------------------------------------

void testOffCommand() {
    Session S;
    check(S.err("time off 60", "kein Leben"), "time off without a life");
    check(S.ok("start seed=1 uhr=09:30"), "start");
    check(S.err("time off", "time off") && S.err("time off 0", "time off") && S.err("time off x", "time off") &&
              S.err("time off 1h 2", "time off"),
          "time off: wrong arguments");
    check(S.ok("time warp 40"), "warp");
    const std::string t0 = S.reply("time");
    const int32_t min0 = fieldInt(t0, "min");
    int32_t clock0 = 0;
    console::parseClock(field(t0, "uhr").c_str(), clock0);
    check(S.ok("evt on"), "evt on");
    S.send("time off 1");  // the first line carries the state word

    const std::vector<std::string> lines = S.send("time off 3h");
    check(!lines.empty() && startsWith(lines.back(), "> ok stop=aus lief=180"), "reply: stop=aus lief=180: " + (lines.empty() ? "" : lines.back()));
    check(fieldInt(lines.back(), "min") == min0, "reply: the game minute stands");
    bool evt = false;
    for (const std::string& l : lines) evt = evt || l == "#evt " + std::to_string(min0) + " aus dauer=180 haeufchen=0 wach=0 betreuung_ende=0";
    check(evt, "the event aus with the summary");
    const std::string t1 = S.reply("time");
    check(fieldInt(t1, "min") == min0, "time: the game minute stands");
    check(field(t1, "uhr") == fmtClock(clock0 + 1 + 180), "time: the clock ran on by the off time: " + field(t1, "uhr"));
    check(S.ok("evt off"), "evt off");
    check(S.send("time off 10").size() == 1, "events off: only the reply");
}

// The line "#evt <m> zustand 0x..." of a command's output: the word ("" if none).
std::string stateWordOf(const std::vector<std::string>& lines) {
    for (const std::string& l : lines) {
        const size_t p = l.find(" zustand ");
        if (startsWith(l, "#evt ") && p != std::string::npos) return l.substr(p + 9);
    }
    return "";
}

void testOffStateWord() {
    // the state word changes with the quiet time (12:00 -> 19:00): the console reports it after the event aus, only when it changed
    Session S;
    S.ok("start seed=1 uhr=11:00");
    S.ok("time warp 60");
    S.ok("evt on");
    check(!stateWordOf(S.send("time off 1h")).empty(), "after evt on the first line carries the state word");
    const std::string w = stateWordOf(S.send("time off 6h"));  // 13:00 -> 19:00: the quiet time began
    check(!w.empty(), "the state word changed with the quiet time");
    check(S.reply("get zustand") == "> ok zustand=" + w, "get zustand shows the reported word");
    check(stateWordOf(S.send("time off 30")).empty(), "unchanged: no state word line");
}

void testOffApi() {
    Session S;
    console::Console& c = S.con();
    check(c.catchUp(60, false) == 0, "catchUp(off) without a life runs nothing");
    S.ok("start seed=1 uhr=10:00");
    S.ok("time warp 30");
    check(c.catchUp(0, false) == 0 && c.catchUp(-5, false) == 0, "catchUp(off) with no minutes runs nothing");
    S.take();
    check(c.catchUp(90, false) == 90, "catchUp(off) returns the minutes");
    check(S.take().empty(), "events off: no output");
    // dead: nothing
    S.ok("set hp 1");
    S.ok("set satt 0");
    S.ok("set spass 0");
    S.ok("set hyg 0");
    S.ok("time run 2000");
    check(S.pet().dead() || !S.pet().alive(), "setup: the life is over");
    check(c.catchUp(60, false) == 0 && c.catchUp(60, true) == 0, "catchUp after the end runs nothing");
    check(S.err("time off 10", "Tier ist tot") || S.err("time off 10", "Leben zu Ende"), "time off after the end is refused");
}

}  // namespace

void offCases() {
    runCase("Off time: day (rates, fitness and HP stay, clock offset, grace period)", testOffDay);
    runCase("Off time: quiet time rates, awake pet keeps its fitness", testOffQuietTime);
    runCase("Off time: sleeping pet regains fitness in the quiet time and sleeps on", testOffSleepKeepsSleeping);
    runCase("Off time: evening off, noon on: awake, fitness regained (AH4)", testOffSleepWakesInTheDay);
    runCase("Off time: nap (day: nothing, into the quiet time: fitness)", testOffNap);
    runCase("Off time: over midnight", testOffOverMidnight);
    runCase("Off time: the lamp goes on at Taghell", testOffLamp);
    runCase("Off time: egg (only clock and lamp)", testOffEgg);
    runCase("Off time: floor of 20 for satiety and fun", testOffFloor);
    runCase("Off time: no death, illness or aging", testOffNoHarm);
    runCase("Off time: heaps (clock runs on, one per meal, poopMax)", testOffHeaps);
    runCase("Off time: grace period of 30 minutes", testOffGrace);
    runCase("Off time: daycare (real time, rules, end by the maximum duration)", testOffDaycare);
    runCase("Off time: daycare with lower limits", testOffDaycareLowerLimits);
    runCase("Off time: the blocks equal the minute loop (random cases)", testOffBlocksEqualMinutes);
    runCase("Off time: command time off, event aus, reply", testOffCommand);
    runCase("Off time: state word after the off time", testOffStateWord);
    runCase("Off time: Console::catchUp(minutes, false)", testOffApi);
}

}  // namespace test
}  // namespace tama
