// Tests: the level Leicht (game::kLevelEasy): rules of the core (src/core/game) and the console (src/core/console).
//
// Leicht has the factors of Normal; special rules: sleep follows the clock (the lamp has no effect, no restless night), no daycare,
// HP guard (not below schwierigkeit.leicht.hp_boden) that lapses after schwierigkeit.leicht.tage_ohne_pflege days without care when
// satiety, fitness, fun and hygiene are all at most schwierigkeit.leicht.werte_unter.

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/console/console.h"
#include "src/core/game/game.h"
#include "tools/sim/test_life.h"
#include "tools/sim/test_session.h"
#include "tools/sim/test_util.h"

namespace tama {
namespace test {

namespace {

using game::kAwake;
using game::kNightSleep;
constexpr int32_t kHour = 60;

void testEasyCompile() {
    const Life E(game::kLevelEasy), N(0), A(3), S1(1), X(7);
    check(E.R.easy && E.R.level == game::kLevelEasy, "level 4: easy");
    check(!N.R.easy && N.R.level == 0 && !S1.R.easy && S1.R.level == 1, "levels 0 and 1: not easy");
    check(!A.R.easy && A.R.level == 0, "3 (Alle of the simulator) compiles like Normal");
    check(!X.R.easy && X.R.level == 0, "an invalid number compiles like Normal");
    // factors like Normal
    bool same = E.R.rSatt == N.R.rSatt && E.R.rFit == N.R.rFit && E.R.rSpass == N.R.rSpass && E.R.rHyg == N.R.rHyg && E.R.poopDrain == N.R.poopDrain;
    for (int c = 0; c < game::kCauseCount; c++) same = same && E.R.loss[c] == N.R.loss[c];
    for (int s = 1; s <= game::kStageCount; s++) same = same && E.R.krankP[s] == N.R.krankP[s];
    check(same, "the factors (decay, HP loss, illness) are those of Normal");
    check(E.R.easyHpFloor == 10 && E.R.easyDays == 2 && E.R.easyBelow == 10, "default parameters 10 HP, 2 days, 10 points");
    const Balance d = defaultBalance();
    check(d.schwierigkeit.leicht.hp_boden == 10 && d.schwierigkeit.leicht.tage_ohne_pflege == 2 && d.schwierigkeit.leicht.werte_unter == 10,
          "the defaults of the balancing");
    const Life T(game::kLevelEasy, 600, 1, [](Balance& b) {
        b.schwierigkeit.leicht.hp_boden = 25;
        b.schwierigkeit.leicht.tage_ohne_pflege = 3;
        b.schwierigkeit.leicht.werte_unter = 5;
    });
    check(T.R.easyHpFloor == 25 && T.R.easyDays == 3 && T.R.easyBelow == 5, "the parameters reach the rules");
}

// --- Sleep by the clock -----------------------------------------------------------------------------

void testEasySleepByClock() {
    Life E(game::kLevelEasy, 17 * kHour + 30), N(0, 17 * kHour + 30);
    check(E.runToClock(18 * kHour + 3) && N.runToClock(18 * kHour + 3), "setup: 18:03");
    check(E.pet.mode() == kAwake, "18:03: not yet asleep (einschlafen = 4 minutes after the start of the quiet time)");
    E.tick(true);
    N.tick(true);
    check(E.pet.mode() == kNightSleep, "18:04: asleep, the lamp is on");
    check(N.pet.mode() == kAwake, "control Normal: the lamp is on, the pet stays awake");

    // the lamp does what it likes: the pet sleeps on
    E.pet.lightOff();
    E.run(30, true);
    E.pet.lightOn();
    check(E.runToClock(3 * kHour) && E.pet.mode() == kNightSleep, "03:00: asleep");
    E.pet.lightOn();
    E.run(10, true);
    check(E.pet.mode() == kNightSleep, "03:10: the lamp on does not wake the pet (fitness 100)");

    // wakes in the daylight: Taghell 08:00 plus the 3 minutes of "Licht an länger als"
    check(E.runToClock(8 * kHour + 2) && E.pet.mode() == kNightSleep, "08:02: asleep");
    E.tick(true);
    check(E.pet.mode() == kAwake, "08:03: awake (fitness above the wake-up value, daylight)");

    // the control with the lamp: off at 18:00 (so it sleeps), on at 03:00: it wakes
    Life C(0, 17 * kHour + 30);
    check(C.runToClock(18 * kHour), "setup: 18:00");
    C.pet.lightOff();
    check(C.runToClock(3 * kHour), "setup: 03:00");
    check(C.pet.mode() == kNightSleep, "setup: control asleep");
    C.pet.lightOn();
    C.run(10, true);
    check(C.pet.mode() == kAwake, "control Normal: the lamp wakes the pet at 03:00");
}

void testEasyWakeAtNightAndNoRestlessNight() {
    Life E(game::kLevelEasy, 17 * kHour + 30), N(0, 17 * kHour + 30);
    check(E.runToClock(22 * kHour) && N.runToClock(22 * kHour), "setup: 22:00");
    check(E.pet.mode() == kNightSleep, "setup: asleep");
    check(E.pet.wake() && E.pet.mode() == kAwake, "woken at 22:00");
    bool restless = false;
    for (int i = 0; i < 3; i++) {
        E.tick(true);
        restless = restless || E.pet.restlessNight();
        check(E.pet.mode() == kAwake, "awake in the first minutes after waking");
    }
    check(!restless, "Leicht: no restless night");
    E.tick(true);
    check(E.pet.mode() == kNightSleep, "back to sleep einschlafen minutes after waking");
    N.tick(true);
    check(N.pet.restlessNight(), "control Normal: awake at 22:00 with the lamp on is a restless night");
}

void testEasyOffKeepsRules() {
    // the off time works as on every level: asleep at 22:00 (by the clock), on at noon: awake
    Life E(game::kLevelEasy, 17 * kHour + 30);
    check(E.runToClock(22 * kHour) && E.pet.mode() == kNightSleep, "setup: asleep at 22:00");
    E.pet.fit = 45;
    const int32_t lastCare = E.pet.lastCare();
    const game::OffReport rep = E.pet.restOff(14 * kHour);
    check(rep.woke && E.pet.mode() == kAwake && E.pet.fit == 100, "off time on Leicht: awake, fitness regained");
    check(E.pet.lastCare() == lastCare && E.pet.minute() - E.pet.lastCare() < 2880, "the off time does not count for the days without care");
}

// --- Console -----------------------------------------------------------------------------------------

void testEasyConsole() {
    Session S;
    check(S.ok("start seed=1 stufe=leicht uhr=10:00"), "start stufe=leicht");
    check(field(S.reply("info"), "schwierigkeit") == "leicht", "info: leicht");
    check(S.reply("get schwierigkeit") == "> ok schwierigkeit=leicht", "get schwierigkeit");
    check(S.ok("time warp 30"), "warp");
    check(S.pet().mode() == kAwake, "hatched");
    check(S.err("act abgabe", "keine Betreuung auf Leicht") && S.err("act betreuung", "keine Betreuung auf Leicht"), "no daycare on Leicht");
    check(S.con().act(console::Action::DaycareIn).reason == console::Refusal::NoDaycare, "Console::act: Refusal::NoDaycare");
    check(S.pet().mode() == kAwake, "the pet was not handed over");
    check(S.ok("act licht") && S.ok("act licht_an"), "the lamp can be switched");
    check(S.ok("reset") && field(S.reply("info"), "schwierigkeit") == "leicht", "reset keeps the level");
    check(S.ok("start stufe=normal") && field(S.reply("info"), "schwierigkeit") == "normal", "start stufe=normal");
    check(S.ok("time warp 30") && S.ok("act abgabe"), "Normal: daycare works");
    check(S.err("start stufe=4", "stufe") && S.err("start stufe=3", "stufe"), "the numbers 3 and 4 are no level in the command");
    check(S.reply("get schwierigkeit.leicht.hp_boden") == "> ok schwierigkeit.leicht.hp_boden=10", "parameter hp_boden");
    check(S.ok("set schwierigkeit.leicht.tage_ohne_pflege 3") && S.reply("get schwierigkeit.leicht.tage_ohne_pflege") ==
                                                                     "> ok schwierigkeit.leicht.tage_ohne_pflege=3",
          "parameter tage_ohne_pflege");
    check(S.err("set schwierigkeit.leicht.werte_unter 99"), "parameter werte_unter: out of range");
    check(S.ok("set schwierigkeit.leicht.werte_unter 12"), "parameter werte_unter");
    check(S.con().setLevel(game::kLevelEasy) && S.con().level() == game::kLevelEasy && !S.con().setLevel(3), "Console::setLevel");
}

// --- HP guard ---------------------------------------------------------------------------------------

// Sets the four values (not HP) before the minute step.
void setValues(game::Pet& p, double satt, double fit, double spass, double hyg) {
    p.satt = satt;
    p.fit = fit;
    p.spass = spass;
    p.hyg = hyg;
}

void testEasyHpGuard() {
    // all deficits, but fitness 50 (not at most 10): the guard never lapses, HP sinks to 10 and stays
    {
        Life L(game::kLevelEasy, 10 * kHour);
        L.run(6, true);
        double lowest = 1000;
        for (int i = 0; i < 4 * 1440 && L.pet.alive(); i++) {
            setValues(L.pet, 0, 50, 0, 0);
            L.tick();
            if (L.pet.hp < lowest) lowest = L.pet.hp;
        }
        check(L.pet.alive(), "guard on: the pet lives through four days of neglect");
        check(lowest >= 10 - 1e-9 && lowest <= 10 + 1e-6, "guard on: HP falls to 10 and not below (lowest " + num(lowest) + ")");
    }
    // everything at 0 and no care for two days: the guard lapses and the pet can die
    {
        Life L(game::kLevelEasy, 10 * kHour);
        L.run(6, true);
        double lowestBefore = 1000;
        int32_t deathMinute = -1;
        for (int i = 0; i < 6000 && L.pet.alive(); i++) {
            setValues(L.pet, 0, 0, 0, 0);
            L.tick();
            if (L.pet.minute() < 2880 && L.pet.hp < lowestBefore) lowestBefore = L.pet.hp;
            if (L.pet.dead()) deathMinute = L.pet.minute();
        }
        check(lowestBefore >= 10 - 1e-9, "guard lapses only after 2880 minutes (lowest before: " + num(lowestBefore) + ")");
        check(L.pet.dead() && deathMinute >= 2880, "no care, all at most 10: the guard lapsed, the pet died at minute " + std::to_string(deathMinute));
    }
    // the next care sets the guard again
    {
        Life L(game::kLevelEasy, 10 * kHour);
        L.run(6, true);
        while (L.pet.alive() && L.pet.minute() < 2890) {
            setValues(L.pet, 0, 0, 0, 0);
            L.tick();
        }
        check(L.pet.alive() && L.pet.hp < 10, "setup: the guard lapsed, HP below 10 (" + num(L.pet.hp) + ")");
        L.pet.feed();
        const double hp = L.pet.hp;
        for (int i = 0; i < 60; i++) {
            setValues(L.pet, 0, 0, 0, 0);
            L.tick();
        }
        check(L.pet.alive() && L.pet.hp == hp, "after a care the guard works again: HP does not sink further (" + num(L.pet.hp) + ")");
    }
    // one value above 10 keeps the guard even after two days (here hygiene 11)
    {
        Life L(game::kLevelEasy, 10 * kHour);
        L.run(6, true);
        for (int i = 0; i < 4000 && L.pet.alive(); i++) {
            setValues(L.pet, 0, 0, 0, 11);
            L.tick();
        }
        check(L.pet.alive() && L.pet.hp >= 10 - 1e-9, "one value above the threshold keeps the guard");
    }
    // no guard on the other levels: the same neglect kills a Normal pet within the two days
    {
        Life L(0, 10 * kHour);
        L.run(6, true);
        for (int i = 0; i < 2000 && L.pet.alive(); i++) {
            setValues(L.pet, 0, 50, 0, 0);
            L.tick();
        }
        check(L.pet.dead(), "control Normal: no guard, the pet dies");
    }
}

void testEasyLastCare() {
    Life L(game::kLevelEasy, 10 * kHour);
    game::Pet& p = L.pet;
    L.run(6, true);
    p.feed();
    for (int i = 0; i < 400 && p.poopCount() < 1; i++) L.tick(true);
    check(p.poopCount() == 1, "setup: a heap lies");
    // what does not count as care
    L.run(10, true);
    const int32_t before = p.lastCare();
    p.noteLook();
    p.lightOff();
    p.lightOn();
    L.run(5, true);
    check(p.lastCare() == before, "looking and the lamp are no care");
    // what counts
    struct Care {
        const char* name;
        void (*act)(game::Pet&);
    };
    const Care cares[] = {{"feed", [](game::Pet& q) { q.feed(); }},
                          {"cake", [](game::Pet& q) { q.cake(); }},
                          {"play", [](game::Pet& q) { q.play(1); }},
                          {"bath", [](game::Pet& q) { q.bath(); }},
                          {"clean", [](game::Pet& q) { q.clean(0); }},
                          {"medicine", [](game::Pet& q) { q.giveMedicine(); }}};
    for (const Care& c : cares) {
        L.run(3, true);
        const int32_t m = p.minute();
        if (std::string(c.name) == "clean" && p.poopCount() == 0) continue;
        c.act(p);
        check(p.lastCare() == m, std::string("care counts: ") + c.name);
    }
}

}  // namespace

void easyCases() {
    runCase("Leicht: compile (level number, factors like Normal, parameters)", testEasyCompile);
    runCase("Leicht: sleep by the clock, the lamp has no effect, waking in the daylight", testEasySleepByClock);
    runCase("Leicht: woken at night sleeps again, no restless night", testEasyWakeAtNightAndNoRestlessNight);
    runCase("Leicht: off time", testEasyOffKeepsRules);
    runCase("Leicht: console (start stufe=leicht, no daycare, parameters, reset)", testEasyConsole);
    runCase("Leicht: HP guard (floor, lapse after two days without care, care sets it again)", testEasyHpGuard);
    runCase("Leicht: last care (feed, cake, play, bath, clean, medicine; not looking, not the lamp)", testEasyLastCare);
}

}  // namespace test
}  // namespace tama
