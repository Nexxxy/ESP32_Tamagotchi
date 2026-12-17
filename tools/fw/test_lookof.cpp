// Tests of the mapping game core -> picture state (src/core/pet/from_game.h, lookOf) with a real
// tama::game::Pet started with the default balance and driven with tick() and the public values
// (hp, satt, fit, spass, hyg): egg, hatching, the living states, sleeping (night and nap), sickness,
// death and the angel, the priority order of the rules, the overlays, and a check that every picture
// state the mapping can return has a picture.

#include <cstdint>
#include <functional>
#include <string>

#include "src/core/balance/balance_gen.h"
#include "src/core/game/game.h"
#include "src/core/pet/from_game.h"
#include "src/core/pet/pet.h"
#include "src/core/rng/rng.h"
#include "src/visu/image_id.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

using pet::Overlay;
using pet::Stage;
using pet::State;
namespace game = tama::game;

constexpr int32_t kStartClock = 600;  // 10:00, the start time of the PoC

// A life of the game core with the default balance. The core keeps pointers to the rules and the random
// generator, so the object stays where it is.
struct Life {
    tama::Balance bal = tama::defaultBalance();
    game::Rules rules;
    tama::rng::Mulberry32 rng;
    game::Pet core;

    explicit Life(uint32_t seed = 1, int32_t clock = kStartClock) {
        game::compile(bal, rules);
        rng.seed(seed);
        core.start(rules, rng, clock);
    }
    Life(const Life&) = delete;
    Life& operator=(const Life&) = delete;

    // All values full: the pet is well and never dies of neglect while the test moves on.
    void topUp() { core.hp = core.satt = core.fit = core.spass = core.hyg = 100; }

    // One game minute with full values (as the console does it: clamp first).
    void tickWell() {
        core.clampAll();
        topUp();
        core.tick();
    }

    // Moves on with full values until pred() holds (at most maxMinutes); returns whether it holds.
    bool runUntil(const std::function<bool()>& pred, int maxMinutes = 4 * game::kMinPerDay) {
        for (int i = 0; i < maxMinutes && core.alive(); ++i) {
            if (pred()) return true;
            tickWell();
        }
        return pred();
    }

    // To the first minute of a core stage (full values on the way).
    bool toStage(int stage) {
        return runUntil([&] { return core.stage() == stage && core.minute() >= 0; }, 40 * game::kMinPerDay);
    }

    // To an awake minute in the daytime (10:00 - 15:00), outside the quiet time, in the given stage or later.
    bool toDay(int stage) {
        if (!toStage(stage)) return false;
        return runUntil([&] { return core.mode() == game::kAwake && core.info().mod >= 600 && core.info().mod < 900; });
    }

    // One minute with the given values (the pet was just looked after: no nap starts).
    void tickWith(double hp, double satt, double fit, double spass, double hyg) {
        core.wake();  // an awake pet: only resets the rest time for the nap
        core.hp = hp;
        core.satt = satt;
        core.fit = fit;
        core.spass = spass;
        core.hyg = hyg;
        core.tick();
    }
};

pet::Look look(const Life& life, Overlay overlay = Overlay::None) { return pet::lookOf(life.core, overlay); }

const char* const kSpeciesNames[] = {"CAT", "DOG", "OWL"};
const char* const kStageNames[] = {"BABY", "CHILD", "TEEN", "ADULT", "GRAND"};

std::string describe(const pet::Look& l) { return std::string(pet::stateName(l.state)) + " stage " + std::to_string(static_cast<int>(l.stage)); }

void expectLook(const pet::Look& got, Stage stage, State state, const std::string& what) {
    check(got.stage == stage && got.state == state,
          what + ": want " + pet::stateName(state) + " stage " + std::to_string(static_cast<int>(stage)) + ", got " + describe(got));
}

}  // namespace

void lookofCases() {
    runCase("lookOf: a core that has not started shows the egg", [] {
        game::Pet never;  // never started
        expectLook(pet::lookOf(never, Overlay::None), Stage::Egg, State::Egg, "never started");
        expectLook(pet::lookOf(never, Overlay::Hatching), Stage::Egg, State::Egg, "never started, overlay Hatching");
        expectLook(pet::lookOf(never, Overlay::Evolution), Stage::Egg, State::Egg, "never started, overlay Evolution");
        Life life;  // started, no game minute yet
        check(life.core.minute() < 0, "no minute yet");
        expectLook(look(life), Stage::Egg, State::Egg, "started, minute -1");
        expectLook(look(life, Overlay::Hatching), Stage::Egg, State::Egg, "started, minute -1, overlay Hatching");
    });

    runCase("lookOf: egg until it hatches, then baby; the hatching overlay", [] {
        Life life;
        life.tickWell();
        check(life.core.minute() == 0 && life.core.stage() == 0 && life.core.mode() == game::kEgg, "first minute: still an egg");
        expectLook(look(life), Stage::Egg, State::Egg, "egg");
        expectLook(look(life, Overlay::Evolution), Stage::Egg, State::Egg, "egg ignores the evolution overlay");
        expectLook(look(life, Overlay::Hatching), Stage::Egg, State::EggHatch, "egg with the hatching overlay");
        check(life.toStage(1), "the egg hatches");
        check(life.core.mode() != game::kEgg, "no longer the mode egg");
        expectLook(look(life), Stage::Baby, State::Normal, "baby right after hatching");
        expectLook(look(life, Overlay::Hatching), Stage::Egg, State::EggHatch, "hatching overlay after the stage change shows the hatching egg");
        expectLook(look(life, Overlay::Evolution), Stage::Baby, State::Evolution, "evolution overlay");
    });

    runCase("lookOf: stages 1..5 map to baby, child, teen, adult, grand", [] {
        Life life;
        const Stage want[] = {Stage::Baby, Stage::Child, Stage::Teen, Stage::Adult, Stage::Grand};
        for (int s = 1; s <= 5; ++s) {
            check(life.toStage(s), "reaches stage " + std::to_string(s));
            check(life.runUntil([&] { return life.core.mode() == game::kAwake; }), "awake in stage " + std::to_string(s));
            expectLook(look(life), want[s - 1], State::Normal, "stage " + std::to_string(s) + " well");
            expectLook(look(life, Overlay::Evolution), want[s - 1], State::Evolution, "stage " + std::to_string(s) + " evolution overlay");
        }
    });

    runCase("lookOf: the four deficits show from the medium zone (below 50)", [] {
        struct Row {
            const char* name;
            State state;
            double satt, fit, spass, hyg;
        };
        const Row rows[] = {
            {"hungry (medium zone)", State::Hungry, 45, 100, 100, 100},
            {"hungry (strong zone)", State::Hungry, 10, 100, 100, 100},
            {"tired", State::Tired, 100, 5, 100, 100},
            {"dirty (medium zone)", State::Dirty, 100, 100, 100, 45},
            {"dirty (strong zone)", State::Dirty, 100, 100, 100, 5},
            {"bored (medium zone)", State::Bored, 100, 100, 45, 100},
            {"bored (strong zone)", State::Bored, 100, 100, 5, 100},
        };
        for (const Row& row : rows) {
            Life life;
            check(life.toDay(2), std::string("daytime for ") + row.name);
            life.tickWith(100, row.satt, row.fit, row.spass, row.hyg);
            check(life.core.mode() == game::kAwake && !life.core.sick(), std::string(row.name) + ": awake and not sick");
            expectLook(look(life), Stage::Child, row.state, row.name);
        }
    });

    runCase("lookOf: the thresholds: above 50 is normal, below 50 is a deficit; tired below 10", [] {
        Life life;
        check(life.toDay(3), "daytime");
        life.tickWith(100, 52, 100, 100, 100);
        expectLook(look(life), Stage::Teen, State::Normal, "satt 52 (above the medium zone, the tick lowers it a little)");
        life.tickWith(100, 49.5, 100, 100, 100);
        expectLook(look(life), Stage::Teen, State::Hungry, "satt 49.5");
        life.tickWith(100, 100, 100, 52, 100);
        expectLook(look(life), Stage::Teen, State::Normal, "spass 52");
        life.tickWith(100, 100, 100, 49.5, 100);
        expectLook(look(life), Stage::Teen, State::Bored, "spass 49.5");
        life.tickWith(100, 100, 100, 100, 52);
        expectLook(look(life), Stage::Teen, State::Normal, "hyg 52");
        life.tickWith(100, 100, 100, 100, 49.5);
        expectLook(look(life), Stage::Teen, State::Dirty, "hyg 49.5");
        life.tickWith(100, 100, 30, 100, 100);
        expectLook(look(life), Stage::Teen, State::Normal, "fit 30 is not tired yet (below 40 only a nap)");
        life.tickWith(100, 100, 9, 100, 100);
        expectLook(look(life), Stage::Teen, State::Tired, "fit 9");
    });

    runCase("lookOf: priority of the deficits: hungry, tired, dirty, bored", [] {
        Life life;
        check(life.toDay(4), "daytime");
        life.tickWith(100, 10, 5, 10, 10);
        expectLook(look(life), Stage::Adult, State::Hungry, "all four: hungry");
        life.tickWith(100, 100, 5, 10, 10);
        expectLook(look(life), Stage::Adult, State::Tired, "tired, dirty, bored: tired");
        life.tickWith(100, 100, 100, 10, 10);
        expectLook(look(life), Stage::Adult, State::Dirty, "dirty, bored: dirty");
        life.tickWith(100, 100, 100, 10, 100);
        expectLook(look(life), Stage::Adult, State::Bored, "bored");
        life.tickWith(100, 100, 100, 100, 100);
        expectLook(look(life), Stage::Adult, State::Normal, "well again");
    });

    runCase("lookOf: sick beats every deficit, the evolution overlay beats sick", [] {
        Life life;
        check(life.toDay(3), "daytime");
        life.tickWith(30, 10, 5, 10, 10);
        check(life.core.sick(), "hp 30: sick");
        expectLook(look(life), Stage::Teen, State::Sick, "sick and hungry, tired, dirty, bored: sick");
        expectLook(look(life, Overlay::Evolution), Stage::Teen, State::Evolution, "evolution overlay beats sick");
        expectLook(look(life, Overlay::Hatching), Stage::Egg, State::EggHatch, "hatching overlay beats sick");
        life.tickWith(100, 10, 100, 100, 100);
        check(!life.core.sick(), "hp 100: healthy again");
        expectLook(look(life), Stage::Teen, State::Hungry, "healthy, hungry");
    });

    runCase("lookOf: night sleep shows sleeping, even when sick or hungry", [] {
        Life life;
        check(life.toStage(2), "child");
        // evening: light off, the pet falls asleep after a few minutes
        check(life.runUntil([&] { return life.core.canLightOff() && life.core.mode() == game::kAwake; }), "evening, light can go off");
        life.core.lightOff();
        check(life.runUntil([&] { return life.core.mode() == game::kNightSleep; }, 60), "falls asleep");
        expectLook(look(life), Stage::Child, State::Sleeping, "night sleep");
        life.core.hp = 30;
        life.core.satt = 10;
        life.core.tick();
        check(life.core.mode() == game::kNightSleep, "still asleep");
        check(life.core.sick() && life.core.deficit(game::kCauseHunger), "sick and hungry while asleep");
        expectLook(look(life), Stage::Child, State::Sleeping, "sleeping beats sick and hungry");
        expectLook(look(life, Overlay::Evolution), Stage::Child, State::Evolution, "the evolution overlay beats sleeping");
    });

    runCase("lookOf: a nap shows sleeping", [] {
        Life life;
        check(life.toDay(2), "daytime");
        bool napping = false;
        for (int i = 0; i < 30 && !napping; ++i) {
            life.core.hp = life.core.satt = life.core.spass = life.core.hyg = 100;
            life.core.fit = 30;  // below the nap limit, not yet tired
            life.core.tick();
            napping = life.core.mode() == game::kNap;
        }
        check(napping, "a rested-up tired pet takes a nap");
        expectLook(look(life), Stage::Child, State::Sleeping, "nap");
    });

    runCase("lookOf: death shows the ghost, whatever else holds", [] {
        const Overlay overlays[] = {Overlay::None, Overlay::Hatching, Overlay::Evolution};
        Life life;
        check(life.toDay(2), "daytime");
        life.core.hp = 0;
        life.core.satt = 0;
        life.core.tick();
        check(life.core.dead() && !life.core.alive(), "dead");
        for (Overlay o : overlays) expectLook(pet::lookOf(life.core, o), Stage::Child, State::DeadGhost, "ghost with overlay " + std::to_string(static_cast<int>(o)));
    });

    runCase("lookOf: the end of a long life shows the angel in the last stage", [] {
        Life life;
        const int32_t total = life.core.total();
        check(total > 0, "a life has a length");
        for (int32_t i = 0; i < total + 10 && life.core.alive(); ++i) life.tickWell();
        check(!life.core.alive() && !life.core.dead(), "the life is over without a death");
        check(life.core.stage() == 5, "in the last stage");
        expectLook(look(life), Stage::Grand, State::DeadAngel, "angel");
        expectLook(look(life, Overlay::Evolution), Stage::Grand, State::DeadAngel, "the angel beats the evolution overlay");
        expectLook(look(life, Overlay::Hatching), Stage::Grand, State::DeadAngel, "the angel beats the hatching overlay");
    });

    runCase("lookOf: the mode daycare has no picture of its own (counts as awake)", [] {
        Life life;
        check(life.toDay(3), "daytime");
        life.core.daycareStart();
        check(life.core.mode() == game::kDaycare, "in daycare");
        life.core.hp = life.core.hyg = 100;
        life.core.tick();
        check(life.core.mode() == game::kDaycare, "still in daycare");
        expectLook(look(life), Stage::Teen, State::Normal, "daycare, well: normal");
        life.core.hp = 30;
        life.core.tick();
        check(life.core.sick(), "sick in daycare");
        expectLook(look(life), Stage::Teen, State::Sick, "daycare, sick: sick (the rules for an awake pet apply)");
    });

    runCase("lookOf: the same core state and overlay always give the same look", [] {
        Life a(7), b(7);
        check(a.toDay(3) && b.toDay(3), "both in the daytime");
        a.tickWith(100, 40, 100, 100, 100);
        b.tickWith(100, 40, 100, 100, 100);
        const pet::Look la = look(a), lb = look(b);
        check(la.stage == lb.stage && la.state == lb.state, "equal cores, equal looks");
        const pet::Look again = look(a);
        check(again.stage == la.stage && again.state == la.state, "the function has no state");
    });

    runCase("lookOf: every look the mapping can return has a picture of the right name", [] {
        const State living[] = {State::Normal, State::Sick, State::Bored, State::Dirty, State::Sleeping, State::Evolution, State::Hungry, State::Tired};
        const char* const livingNames[] = {"NORMAL", "SICK", "BORED", "DIRTY", "SLEEPING", "EVOLUTION", "HUNGRY", "TIRED"};
        const Stage stages[] = {Stage::Baby, Stage::Child, Stage::Teen, Stage::Adult, Stage::Grand};
        unsigned pictures = 0;
        for (int sp = 0; sp < 3; ++sp) {
            pet::Pet p;
            p.start(static_cast<pet::Species>(sp));
            const std::string art = kSpeciesNames[sp];
            for (int st = 0; st < 5; ++st) {
                for (int se = 0; se < 8; ++se) {
                    p.set(stages[st], living[se]);
                    const visu::ImageId id = pet::imageId(p);
                    const std::string want = art + "_" + kStageNames[st] + "_" + livingNames[se];
                    check(visu::isPetImage(id) && visu::imageKind(id) == visu::ImageKind::Living, "a living picture for " + want);
                    check(want == visu::imageName(id), "want " + want + ", got " + visu::imageName(id));
                    ++pictures;
                }
                // the ghost and the angel have a picture in every stage (the stage is not part of it)
                p.set(stages[st], State::DeadGhost);
                check(art + "_GHOST" == visu::imageName(pet::imageId(p)), art + " ghost in stage " + kStageNames[st]);
                p.set(stages[st], State::DeadAngel);
                check(art + "_ANGEL" == visu::imageName(pet::imageId(p)), art + " angel in stage " + kStageNames[st]);
            }
            p.set(Stage::Egg, State::Egg);
            check(art + "_EGG" == visu::imageName(pet::imageId(p)), art + " egg");
            p.set(Stage::Egg, State::EggHatch);
            check(art + "_EGG_HATCH" == visu::imageName(pet::imageId(p)), art + " hatching egg");
        }
        check(pictures == 120, "3 species x 5 stages x 8 states = 120 living pictures, all present");
    });

    runCase("lookOf: the look of a running life always translates to a picture", [] {
        // a life without care, 3 days of game time per seed: whatever shows up must be a valid picture
        for (uint32_t seed : {1u, 2u, 3u}) {
            Life life(seed);
            for (int i = 0; i < 3 * game::kMinPerDay && life.core.alive(); ++i) {
                life.core.clampAll();
                life.core.tick();
                const pet::Look l = look(life, i % 7 == 0 ? Overlay::Evolution : Overlay::None);
                pet::Pet p;
                p.start(pet::Species::Dog);
                p.set(l.stage, l.state);
                check(visu::isPetImage(pet::imageId(p)), "minute " + std::to_string(i) + ": " + describe(l));
            }
        }
    });
}

}  // namespace fwtest
