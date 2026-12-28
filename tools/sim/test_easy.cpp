// Tests: the level Leicht (game::kLevelEasy): rules of the core (src/core/game) and the console (src/core/console).
//
// Leicht has factors of its own (schwierigkeit.leicht: abbau, hp_verlust, krankheit) and special rules: sleep follows the clock (the lamp
// has no effect, no restless night), no daycare (the test kid never hands the pet over), HP guard (not below schwierigkeit.leicht.hp_boden)
// that lapses after schwierigkeit.leicht.tage_ohne_pflege days without care when satiety, fitness, fun and hygiene are all at most
// schwierigkeit.leicht.werte_unter.

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/console/console.h"
#include "src/core/game/game.h"
#include "tools/sim/config.h"
#include "tools/sim/sim.h"
#include "tools/sim/test_life.h"
#include "tools/sim/test_session.h"
#include "tools/sim/test_util.h"

namespace tama {
namespace test {

namespace {

using game::kAwake;
using game::kNightSleep;
constexpr int32_t kHour = 60;

// The rates of a that come from the level factors equal those of b times decay, HP loss and illness.
bool factorsTimes(const game::Rules& a, const game::Rules& b, double decay, double loss, double illness) {
    auto eq = [](double x, double y) { return near(x, y, 1e-12); };
    bool ok = eq(a.rSatt, b.rSatt * decay) && eq(a.rFit, b.rFit * decay) && eq(a.rSpass, b.rSpass * decay) && eq(a.rHyg, b.rHyg * decay) &&
              eq(a.poopDrain, b.poopDrain * decay);
    for (int c = 0; c < game::kCauseCount; c++) ok = ok && eq(a.loss[c], b.loss[c] * loss);
    for (int s = 1; s <= game::kStageCount; s++) ok = ok && eq(a.krankP[s], b.krankP[s] * illness);
    return ok;
}

void testEasyCompile() {
    const Life E(game::kLevelEasy), N(0), A(3), S1(1), U(2), X(7);
    check(E.R.easy && E.R.level == game::kLevelEasy, "level 4: easy");
    check(!N.R.easy && N.R.level == 0 && !S1.R.easy && S1.R.level == 1, "levels 0 and 1: not easy");
    check(!A.R.easy && A.R.level == 0, "3 (Alle of the simulator) compiles like Normal");
    check(!X.R.easy && X.R.level == 0, "an invalid number compiles like Normal");
    // factors of its own: 50/50/100 against 80/70/300 of Normal
    check(factorsTimes(E.R, N.R, 50.0 / 80, 50.0 / 70, 100.0 / 300), "default factors of Leicht against Normal");
    const auto easyFactors = [](Balance& b) {
        b.schwierigkeit.leicht.abbau = 150;
        b.schwierigkeit.leicht.hp_verlust = 200;
        b.schwierigkeit.leicht.krankheit = 250;
    };
    const Life EL(game::kLevelEasy, 600, 1, easyFactors), NL(0, 600, 1, easyFactors), SL(1, 600, 1, easyFactors), UL(2, 600, 1, easyFactors);
    check(factorsTimes(EL.R, E.R, 3, 4, 2.5), "the factors of Leicht reach the rules of Leicht");
    check(factorsTimes(NL.R, N.R, 1, 1, 1) && factorsTimes(SL.R, S1.R, 1, 1, 1) && factorsTimes(UL.R, U.R, 1, 1, 1),
          "the factors of Leicht change neither Normal nor Schwer nor Ultra");
    const Life EN(game::kLevelEasy, 600, 1, [](Balance& b) {
        b.schwierigkeit.normal.abbau = 200;
        b.schwierigkeit.normal.hp_verlust = 300;
        b.schwierigkeit.normal.krankheit = 150;
    });
    check(factorsTimes(EN.R, E.R, 1, 1, 1), "the factors of Normal do not change Leicht");
    check(E.R.easyHpFloor == 10 && E.R.easyDays == 2 && E.R.easyBelow == 10, "default parameters 10 HP, 2 days, 10 points");
    const Balance d = defaultBalance();
    check(d.schwierigkeit.leicht.hp_boden == 10 && d.schwierigkeit.leicht.tage_ohne_pflege == 2 && d.schwierigkeit.leicht.werte_unter == 10,
          "the defaults of the balancing");
    check(d.schwierigkeit.leicht.abbau == 50 && d.schwierigkeit.leicht.hp_verlust == 50 && d.schwierigkeit.leicht.krankheit == 100,
          "default factors 50/50/100");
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

// --- Test kid ----------------------------------------------------------------------------------------

// Hash of a small run of all profiles at the level, with the same "Betreuung" value for every profile.
std::string kidHash(int level, double daycare) {
    SimConfig c;
    sim::setNum(c, "schwierigkeit.stufe", level);
    sim::setNum(c, "simulation.laeufe", 30);
    for (int pk = 0; pk < schema::kProfileCount; pk++) {
        sim::setNum(c, std::string("profile.") + schema::kProfileKeys[pk] + ".verhalten.betreuung", daycare);
    }
    sim::JobOptions opt;
    opt.traces = false;
    return sim::summaryHash(sim::runJob(c, opt).levels[0]);
}

void testEasyKidNeverUsesDaycare() {
    check(kidHash(game::kLevelEasy, 0) == kidHash(game::kLevelEasy, 90), "Leicht: betreuung 0 and 90 give the same numbers");
    check(kidHash(game::kLevelEasy, 0) == kidHash(game::kLevelEasy, 100), "Leicht: betreuung 0 and 100 give the same numbers");
    check(kidHash(0, 0) != kidHash(0, 90), "control Normal: betreuung changes the numbers");
}

}  // namespace

void easyCases() {
    runCase("Leicht: compile (level number, own factors, parameters)", testEasyCompile);
    runCase("Leicht: the test kid never hands the pet over (betreuung has no effect)", testEasyKidNeverUsesDaycare);
    runCase("Leicht: sleep by the clock, the lamp has no effect, waking in the daylight", testEasySleepByClock);
    runCase("Leicht: woken at night sleeps again, no restless night", testEasyWakeAtNightAndNoRestlessNight);
    runCase("Leicht: off time", testEasyOffKeepsRules);
    runCase("Leicht: console (start stufe=leicht, no daycare, parameters, reset)", testEasyConsole);
    runCase("Leicht: HP guard (floor, lapse after two days without care, care sets it again)", testEasyHpGuard);
    runCase("Leicht: last care (feed, cake, play, bath, clean, medicine; not looking, not the lamp)", testEasyLastCare);
}

}  // namespace test
}  // namespace tama
