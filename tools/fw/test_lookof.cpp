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

    runCase("lookOf: the deficits come from the current values, an action between two game minutes shows at once", [] {
        Life life;
        check(life.toDay(2), "daytime");
        life.tickWith(100, 10, 100, 100, 100);
        expectLook(look(life), Stage::Child, State::Hungry, "hungry after the minute");
        int meals = 0;
        while (life.core.canFeed() && life.core.satt < 50) {
            life.core.feed();
            ++meals;
        }
        check(meals >= 1, "fed");
        check(life.core.deficit(game::kCauseHunger), "the flag of the last minute step still says hungry");
        expectLook(look(life), Stage::Child, State::Normal, "fed above 50: normal at once, before the next minute");
        life.tickWith(100, 10, 100, 100, 100);
        life.core.feed();
        check(life.core.satt < 50, "one portion does not reach 50 from 10");
        expectLook(look(life), Stage::Child, State::Hungry, "one portion is not enough: still hungry");
        life.core.hyg = 20;
        expectLook(look(life), Stage::Child, State::Hungry, "hungry beats dirty");
        life.core.satt = 100;
        expectLook(look(life), Stage::Child, State::Dirty, "values set between minutes: dirty at once");
        while (life.core.canBath() && life.core.hyg < 50) life.core.bath();
        expectLook(look(life), Stage::Child, State::Normal, "bathed: normal at once");
        // the egg and the time before the first minute never show a deficit
        Life egg;
        egg.core.satt = 0;
        expectLook(look(egg), Stage::Egg, State::Egg, "not started, bad values");
        egg.tickWell();
        egg.core.satt = 0;
        egg.core.hyg = 0;
        expectLook(look(egg), Stage::Egg, State::Egg, "egg, bad values");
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
        check(life.runUntil([&] { return life.core.canLightOff() && life.core.info().schon && life.core.mode() == game::kAwake; }),
              "evening (quiet time), light can go off");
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

    runCase("lookOf: the result overlays (eating, bath, medicine, playing, refusal) and their priority", [] {
        struct Row {
            Overlay overlay;
            State state;
            const char* name;
        };
        const Row rows[] = {{Overlay::Eating, State::Eating, "eating"},
                            {Overlay::Bath, State::Bath, "bath"},
                            {Overlay::Medicine, State::Medicine, "medicine"},
                            {Overlay::Play, State::Happy, "playing"},
                            {Overlay::Refuse, State::Refuse, "refusal"}};
        // an awake, well pet
        Life life;
        check(life.toDay(2), "daytime");
        life.tickWith(100, 100, 100, 100, 100);
        for (const Row& row : rows) expectLook(look(life, row.overlay), Stage::Child, row.state, std::string(row.name) + " on a well pet");

        // above sleeping, sick and the deficits: an action wakes the pet, the picture shows what happened
        life.tickWith(30, 10, 5, 10, 10);
        check(life.core.sick() && life.core.deficitNow(game::kCauseHunger), "sick and hungry");
        for (const Row& row : rows) {
            expectLook(look(life, row.overlay), Stage::Child, row.state, std::string(row.name) + " beats sick and the deficits");
        }
        expectLook(look(life), Stage::Child, State::Sick, "without the overlay: sick again");

        // (a hatching or an evolution replaces a running result picture: gameplay keeps only one overlay, so there is nothing to rank here)

        // asleep
        Life sleeper;
        check(sleeper.toStage(2), "child");
        check(sleeper.runUntil([&] { return sleeper.core.canLightOff() && sleeper.core.info().schon && sleeper.core.mode() == game::kAwake; }),
              "evening (quiet time)");
        sleeper.core.lightOff();
        check(sleeper.runUntil([&] { return sleeper.core.mode() == game::kNightSleep; }, 60), "falls asleep");
        expectLook(look(sleeper), Stage::Child, State::Sleeping, "asleep");
        for (const Row& row : rows) expectLook(look(sleeper, row.overlay), Stage::Child, row.state, std::string(row.name) + " beats sleeping");

        // the egg shows the egg, a refusal there as well (the symbol is the reason, the egg stays)
        Life egg;
        egg.tickWell();
        check(egg.core.stage() == 0, "still an egg");
        for (const Row& row : rows) expectLook(look(egg, row.overlay), Stage::Egg, State::Egg, std::string(row.name) + " in the egg: the egg");
        // before the first game minute as well
        Life fresh;
        for (const Row& row : rows) {
            expectLook(look(fresh, row.overlay), Stage::Egg, State::Egg, std::string(row.name) + " before the first minute: the egg");
        }

        // the end of the pet beats the result pictures
        Life dead;
        check(dead.toDay(2), "daytime");
        dead.core.hp = 0;
        dead.core.satt = 0;
        dead.core.tick();
        check(dead.core.dead(), "dead");
        for (const Row& row : rows) expectLook(look(dead, row.overlay), Stage::Child, State::DeadGhost, std::string(row.name) + ": the ghost");
    });

    runCase("lookOf: the overlay Clean has no picture of its own (normal priority)", [] {
        const Overlay quiet[] = {Overlay::Clean};
        // an awake, well pet: normal
        Life life;
        check(life.toDay(2), "daytime");
        life.tickWith(100, 100, 100, 100, 100);
        for (Overlay o : quiet)
            expectLook(look(life, o), Stage::Child, State::Normal, "well pet with the overlay " + std::to_string(static_cast<int>(o)));
        // sick and hungry: the picture is the one without the overlay (AD3: the pet is honest in every room)
        life.tickWith(30, 10, 5, 10, 10);
        check(life.core.sick() && life.core.deficitNow(game::kCauseHunger), "sick and hungry");
        for (Overlay o : quiet)
            expectLook(look(life, o), Stage::Child, State::Sick, "sick pet with the overlay " + std::to_string(static_cast<int>(o)));
        // asleep: sleeping (cleaning wakes the core first, so in practice the core is awake; the mapping itself does not care)
        Life sleeper;
        check(sleeper.toStage(2), "child");
        check(sleeper.runUntil([&] { return sleeper.core.canLightOff() && sleeper.core.info().schon && sleeper.core.mode() == game::kAwake; }),
              "evening (quiet time)");
        sleeper.core.lightOff();
        check(sleeper.runUntil([&] { return sleeper.core.mode() == game::kNightSleep; }, 60), "falls asleep");
        for (Overlay o : quiet)
            expectLook(look(sleeper, o), Stage::Child, State::Sleeping, "sleeper with the overlay " + std::to_string(static_cast<int>(o)));
        // the egg and the endings stay what they are
        Life egg;
        egg.tickWell();
        check(egg.core.stage() == 0, "still an egg");
        for (Overlay o : quiet) expectLook(look(egg, o), Stage::Egg, State::Egg, "egg with the overlay " + std::to_string(static_cast<int>(o)));
        Life dead;
        check(dead.toDay(2), "daytime");
        dead.core.hp = 0;
        dead.core.satt = 0;
        dead.core.tick();
        check(dead.core.dead(), "dead");
        for (Overlay o : quiet)
            expectLook(look(dead, o), Stage::Child, State::DeadGhost, "ghost with the overlay " + std::to_string(static_cast<int>(o)));
    });

    runCase("lookOf: the overlay PlayWalk has no picture of its own (normal priority, room Playroom)", [] {
        // the way to the Playroom and the round there: the pet is shown as it is
        Life life;
        check(life.toDay(2), "daytime");
        life.tickWith(100, 100, 100, 100, 100);
        expectLook(look(life, Overlay::PlayWalk), Stage::Child, State::Normal, "well pet on its way to play");
        // sick and hungry: the picture is the one without the overlay
        life.tickWith(30, 10, 5, 10, 10);
        check(life.core.sick() && life.core.deficitNow(game::kCauseHunger), "sick and hungry");
        expectLook(look(life, Overlay::PlayWalk), Stage::Child, State::Sick, "sick pet with PlayWalk");
        // the egg and the ghost stay what they are
        Life egg;
        egg.tickWell();
        check(egg.core.stage() == 0, "still an egg");
        expectLook(look(egg, Overlay::PlayWalk), Stage::Egg, State::Egg, "egg with PlayWalk");
        Life dead;
        check(dead.toDay(2), "daytime");
        dead.core.hp = 0;
        dead.core.satt = 0;
        dead.core.tick();
        check(dead.core.dead(), "dead");
        expectLook(look(dead, Overlay::PlayWalk), Stage::Child, State::DeadGhost, "ghost with PlayWalk");
        check(pet::roomOf(Overlay::PlayWalk) == pet::Room::Playroom, "the room of PlayWalk is the Playroom");
    });

    runCase("lookOf: the overlay DaycareInfo has no picture of its own (normal priority, room Home)", [] {
        // the day care time box: the pet is shown like an awake pet, the box itself is the display's business
        Life life;
        check(life.toDay(2), "daytime");
        life.tickWith(100, 100, 100, 100, 100);
        expectLook(look(life, Overlay::DaycareInfo), Stage::Child, State::Normal, "well pet with DaycareInfo");
        check(look(life, Overlay::DaycareInfo).state == look(life).state, "same look as without the overlay");
        // sick and hungry: the picture is the one without the overlay
        life.tickWith(30, 10, 5, 10, 10);
        check(life.core.sick() && life.core.deficitNow(game::kCauseHunger), "sick and hungry");
        expectLook(look(life, Overlay::DaycareInfo), Stage::Child, State::Sick, "sick pet with DaycareInfo");
        // the egg and the ghost stay what they are
        Life egg;
        egg.tickWell();
        check(egg.core.stage() == 0, "still an egg");
        expectLook(look(egg, Overlay::DaycareInfo), Stage::Egg, State::Egg, "egg with DaycareInfo");
        Life dead;
        check(dead.toDay(2), "daytime");
        dead.core.hp = 0;
        dead.core.satt = 0;
        dead.core.tick();
        check(dead.core.dead(), "dead");
        expectLook(look(dead, Overlay::DaycareInfo), Stage::Child, State::DeadGhost, "ghost with DaycareInfo");
        check(pet::roomOf(Overlay::DaycareInfo) == pet::Room::Home, "the room of DaycareInfo is Home");
    });

    runCase("roomOf: the room of every overlay (current_room)", [] {
        struct Row {
            Overlay overlay;
            pet::Room room;
            const char* name;
        };
        const Row rows[] = {{Overlay::None, pet::Room::Home, "none"},          {Overlay::Hatching, pet::Room::Home, "hatching"},
                            {Overlay::Evolution, pet::Room::Home, "evolution"}, {Overlay::Refuse, pet::Room::Home, "refusal"},
                            {Overlay::Eating, pet::Room::Kitchen, "eating"},    {Overlay::Bath, pet::Room::Bathroom, "bath"},
                            {Overlay::Medicine, pet::Room::Sickroom, "medicine"}, {Overlay::Play, pet::Room::Playroom, "play"},
                            {Overlay::Clean, pet::Room::Utility, "clean"},        {Overlay::DaycareInfo, pet::Room::Home, "daycare info"},
                            {Overlay::PlayWalk, pet::Room::Playroom, "play walk"}};
        for (const Row& row : rows) {
            check(pet::roomOf(row.overlay) == row.room, std::string("roomOf(") + row.name + ")");
        }
        // a refusal takes place in the room of the refused action; without one (or with an overlay without a room) in Home
        const Row refusals[] = {{Overlay::Eating, pet::Room::Kitchen, "eating"},     {Overlay::Bath, pet::Room::Bathroom, "bath"},
                                {Overlay::Medicine, pet::Room::Sickroom, "medicine"}, {Overlay::Play, pet::Room::Playroom, "play"},
                                {Overlay::Clean, pet::Room::Utility, "clean"},        {Overlay::None, pet::Room::Home, "none"},
                                {Overlay::DaycareInfo, pet::Room::Home, "daycare info"}, {Overlay::Hatching, pet::Room::Home, "hatching"},
                                {Overlay::Evolution, pet::Room::Home, "evolution"},   {Overlay::Refuse, pet::Room::Home, "refusal"},
                                {Overlay::PlayWalk, pet::Room::Playroom, "play walk"}};
        for (const Row& row : refusals) {
            check(pet::roomOf(Overlay::Refuse, row.overlay) == row.room, std::string("roomOf(refusal of ") + row.name + ")");
        }
        // the refused action is only read for a refusal
        for (const Row& row : rows) {
            if (row.overlay == Overlay::Refuse) continue;
            check(pet::roomOf(row.overlay, Overlay::Bath) == row.room, std::string("roomOf(") + row.name + ") ignores the refused action");
        }
        // the order of visu::Room (the app maps by value and checks it with static_asserts in src/app.cpp)
        check(static_cast<int>(pet::Room::Playroom) == 0 && static_cast<int>(pet::Room::Kitchen) == 1 && static_cast<int>(pet::Room::Home) == 2 &&
                  static_cast<int>(pet::Room::Utility) == 3 && static_cast<int>(pet::Room::Bathroom) == 4 &&
                  static_cast<int>(pet::Room::Sickroom) == 5,
              "pet::Room has the order of visu::Room");
    });

    runCase("roomOf: overlays without a room of their own stay where the pet rests", [] {
        const pet::Room bed = pet::Room::Sickroom;
        for (const Overlay o : {Overlay::None, Overlay::Hatching, Overlay::Evolution, Overlay::Refuse, Overlay::DaycareInfo}) {
            check(pet::roomOf(o, Overlay::None, bed) == bed, "no room of its own, overlay " + std::to_string(static_cast<int>(o)));
        }
        check(pet::roomOf(Overlay::Eating, Overlay::None, bed) == pet::Room::Kitchen, "feeding goes to the kitchen");
        check(pet::roomOf(Overlay::Refuse, Overlay::Play, bed) == pet::Room::Playroom, "a refused game in the playroom");
        check(pet::roomOf(Overlay::Clean, Overlay::None, bed) == pet::Room::Utility, "cleaning goes to the utility room");
    });

    runCase("restsInSickroom: while the medicine works, then as long as the pet sleeps there", [] {
        Life life;
        check(!pet::restsInSickroom(game::Pet(), true), "never started");
        check(!pet::restsInSickroom(life.core, true), "started, no game minute yet");
        life.tickWell();
        check(!pet::restsInSickroom(life.core, true), "egg");
        check(life.toDay(2), "daytime");
        check(!life.core.medicineActive() && !pet::restsInSickroom(life.core, false), "healthy");
        check(!pet::restsInSickroom(life.core, true), "awake without medicine: home, whatever was before");
        life.tickWith(30, 100, 100, 100, 100);
        check(life.core.sick() && life.core.canMedicine(), "sick pet takes the medicine");
        life.core.giveMedicine();
        check(life.core.medicineActive() && pet::restsInSickroom(life.core, false), "the medicine works");
        check(life.runUntil([&] { return !life.core.sick(); }, 300) && life.core.medicineActive(), "healthy again while it still works");
        check(pet::restsInSickroom(life.core, false), "healthy, but it still works");
        const int32_t last = static_cast<int32_t>(life.core.buffUntil());
        while (life.core.minute() < last - 1) life.tickWell();
        check(life.core.medicineActive(), "one minute before the end");
        life.tickWell();
        check(!life.core.medicineActive(), "over after its last minute");
        check(life.core.mode() == game::kAwake && !pet::restsInSickroom(life.core, true), "awake at the end: home");

        // the same asleep: the night starts while the medicine works, the pet stays until it wakes
        Life night;
        check(night.runUntil([&] { return night.core.stage() == 2 && night.core.canLightOff() && night.core.info().schon; }, 40 * game::kMinPerDay),
              "evening");
        night.tickWith(30, 100, 100, 100, 100);
        check(night.core.canMedicine(), "medicine in the evening");
        night.core.giveMedicine();
        night.core.lightOff();
        check(night.runUntil([&] { return !night.core.medicineActive(); }, 300), "the medicine wears off");
        check(night.core.asleep(), "asleep by then");
        check(pet::restsInSickroom(night.core, true), "stays in the sickroom while it sleeps");
        check(!pet::restsInSickroom(night.core, false), "a pet that sleeps at home stays at home");
        check(night.core.wake() && !pet::restsInSickroom(night.core, true), "awake again: home");
        night.core.giveMedicine();
        night.core.daycareStart();
        check(!pet::restsInSickroom(night.core, true), "day care");
        night.core.daycareEnd();
    });

    runCase("restsInSickroom: not after the death of the pet", [] {
        Life life;
        check(life.toDay(2), "daytime");
        life.tickWith(30, 100, 100, 100, 100);
        life.core.giveMedicine();
        check(pet::restsInSickroom(life.core, false), "the medicine works");
        life.core.hp = 0;
        life.core.satt = 0;
        life.core.spass = 0;
        life.core.hyg = 0;
        for (int i = 0; i < 120 && life.core.alive(); ++i) {
            life.core.hp = 0;
            life.core.tick();
        }
        check(life.core.dead() && !life.core.medicineActive() && !pet::restsInSickroom(life.core, true), "dead");
    });

    runCase("lookOf: the pictures of the result states exist for every species and stage", [] {
        const State states[] = {State::Eating, State::Bath, State::Medicine, State::Refuse, State::Happy};
        const char* const names[] = {"EATING", "BATH", "MEDICINE", "REFUSE", "HAPPY"};
        const Stage stages[] = {Stage::Baby, Stage::Child, Stage::Teen, Stage::Adult, Stage::Grand};
        for (int sp = 0; sp < 3; ++sp) {
            pet::Pet p;
            p.start(static_cast<pet::Species>(sp));
            for (int st = 0; st < 5; ++st) {
                for (int se = 0; se < 5; ++se) {
                    p.set(stages[st], states[se]);
                    const std::string want = std::string(kSpeciesNames[sp]) + "_" + kStageNames[st] + "_" + names[se];
                    check(want == visu::imageName(pet::imageId(p)), "want " + want + ", got " + visu::imageName(pet::imageId(p)));
                }
            }
        }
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

    runCase("lookOf: shownStage keeps the old stage of a pending stage change (hatching, evolution)", [] {
        Life life;
        check(life.toStage(1), "to stage 1");
        // hatching pending: the core is in stage 1, the picture still shows the egg
        expectLook(pet::lookOf(life.core, Overlay::None, 0), Stage::Egg, State::Egg, "stage 1, shown 0: the egg");
        expectLook(pet::lookOf(life.core, Overlay::Hatching, 0), Stage::Egg, State::EggHatch, "the hatching overlay shows the hatching egg");
        expectLook(pet::lookOf(life.core, Overlay::None, -1), Stage::Baby, State::Normal, "-1: the core's stage");
        check(life.toStage(2), "to stage 2");
        // evolution pending: the state is the core's, the stage the old one
        expectLook(pet::lookOf(life.core, Overlay::None, 1), Stage::Baby, State::Normal, "stage 2, shown 1: a baby");
        expectLook(pet::lookOf(life.core, Overlay::Eating, 1), Stage::Baby, State::Eating, "a result picture of the old stage");
        expectLook(pet::lookOf(life.core, Overlay::Evolution, 2), Stage::Child, State::Evolution, "the animation of the released change");
        // the endings always show the core's stage
        check(life.toDay(2), "daytime");
        life.core.hp = 0;
        life.core.satt = 0;
        life.core.tick();
        check(life.core.dead(), "the pet died");
        expectLook(pet::lookOf(life.core, Overlay::None, 1), Stage::Child, State::DeadGhost, "the ghost shows the core's stage");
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
