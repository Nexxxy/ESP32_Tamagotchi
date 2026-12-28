// Tests of the space shooter (src/minigames/space_shooter): deterministic, the buttons, the automatic fire, an automatic player gets
// through every round (also when it is 100 ms late), doing nothing does not, schedule, hits, limits of actors and shots, ids and
// action times, own shots destroy enemies but no rocks.

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "src/core/input/virtual_buttons.h"
#include "src/core/minigame/registry.h"
#include "src/core/minigame/session.h"
#include "src/minigames/space_shooter/space_shooter.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

using input::kBtnL;
using input::kBtnM;
using input::kBtnR;
using minigame::Action;
using minigame::Actor;
using minigame::Box;
using minigame::Input;
using minigame::Outcome;
using minigame::Setup;
using minigame::Shot;
using minigame::ShotKind;
using minigame::SpaceShooter;
using minigame::Stage;
using minigame::Thing;
namespace tune = minigame::shooter;

constexpr uint32_t kSeeds = 1000;
constexpr int kLateSteps = 5;  // 100 ms
constexpr int kRunSteps = tune::kRunMs / minigame::kStepMs;
constexpr int kPoseSteps = tune::kPoseMs / minigame::kStepMs;
constexpr int kMinActionSteps = 100 / minigame::kStepMs;

std::string str(long long v) { return std::to_string(v); }

void expectEq(long long got, long long want, const std::string& what) { check(got == want, what + ": got " + str(got) + ", expected " + str(want)); }

const Actor* find(const Stage& s, Thing thing) {
    for (uint8_t i = 0; i < s.count; ++i) {
        if (s.actors[i].thing == thing) return &s.actors[i];
    }
    return nullptr;
}

Actor ship(const Stage& s) {
    const Actor* a = find(s, Thing::Ship);
    return a != nullptr ? *a : Actor{};
}

bool overlap(const Box& a, const Box& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

SpaceShooter started(uint32_t seed) {
    SpaceShooter game;
    game.start(Setup{seed});
    return game;
}

Stage stageOf(const SpaceShooter& game) {
    Stage s;
    game.describe(s);
    return s;
}

// One step, then the stage.
Stage stepped(SpaceShooter& game, uint8_t held = 0, uint8_t pressed = 0) {
    game.step(Input{held, pressed});
    return stageOf(game);
}

// The automatic player, lateSteps behind.
class Player {
public:
    explicit Player(int lateSteps) : queue_(static_cast<size_t>(lateSteps), Input{0, 0}) {}

    Input next(const SpaceShooter& game) {
        const Input want = game.demoInput();
        if (queue_.empty()) return want;
        const Input now = queue_[at_];
        queue_[at_] = want;
        at_ = (at_ + 1) % queue_.size();
        return now;
    }

private:
    std::vector<Input> queue_;
    size_t at_ = 0;
};

// Runs a round to its end (at most twice its length); automatic: with the automatic player, else without a press.
Outcome playOut(uint32_t seed, bool automatic, int lateSteps = 0) {
    SpaceShooter game = started(seed);
    Player player(lateSteps);
    for (int i = 0; i < 2 * kRunSteps; ++i) {
        Input in{0, 0};
        if (automatic) in = player.next(game);
        if (!game.step(in)) break;
    }
    return game.outcome();
}

// Everything the stage shows, folded into one number.
uint64_t traceOfRound(uint32_t seed) {
    SpaceShooter game = started(seed);
    uint64_t hash = 1469598103934665603ull;
    const auto mix = [&hash](uint64_t v) { hash = (hash ^ v) * 1099511628211ull; };
    Stage stage;
    for (int i = 0; i < 2 * kRunSteps; ++i) {
        const bool running = game.step(game.demoInput());
        game.describe(stage);
        mix(stage.scroll);
        mix(stage.count);
        mix(stage.shotCount);
        for (uint8_t k = 0; k < stage.count; ++k) {
            const Actor& a = stage.actors[k];
            mix(a.id);
            mix(static_cast<uint64_t>(a.thing) << 8 | static_cast<uint64_t>(a.action));
            mix(static_cast<uint64_t>(a.progress) << 8 | a.flags);
            mix(static_cast<uint64_t>(static_cast<uint16_t>(a.box.x)) << 16 | static_cast<uint16_t>(a.box.y));
        }
        for (uint8_t k = 0; k < stage.shotCount; ++k) {
            const Shot& s = stage.shots[k];
            mix(static_cast<uint64_t>(s.kind));
            mix(static_cast<uint64_t>(static_cast<uint16_t>(s.box.x)) << 16 | static_cast<uint16_t>(s.box.y));
        }
        if (!running) break;
    }
    return hash;
}

void testDeterministic() {
    std::vector<uint64_t> traces;
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        const uint64_t a = traceOfRound(seed);
        check(a == traceOfRound(seed), "seed " + str(seed) + ": same seed and inputs, same round");
        for (uint64_t other : traces) check(other != a, "seed " + str(seed) + ": different from the others");
        traces.push_back(a);
    }
}

void testButtons() {
    SpaceShooter game = started(1);
    const Actor start = ship(stepped(game));
    check(start.box.x == tune::kShipX && start.box.w == tune::kShipW && start.box.h == tune::kShipH, "place and size of the ship");
    check(start.action == Action::Fly, "flies");
    Actor a = ship(stepped(game, kBtnL, kBtnL));
    check(a.box.y < start.box.y && a.box.x == tune::kShipX, "L moves up");
    const int up = a.box.y;
    a = ship(stepped(game, kBtnR, kBtnR));
    check(a.box.y > up, "R moves down");
    const int here = a.box.y;
    for (int i = 0; i < 20; ++i) a = ship(stepped(game, kBtnL | kBtnR));
    expectEq(a.box.y, here, "both: stays");
    for (int i = 0; i < 20; ++i) a = ship(stepped(game, kBtnM, i == 0 ? kBtnM : 0));
    expectEq(a.box.y, here, "M moves nothing");
    const Stage s = stageOf(game);
    check(s.bombs == 0 && s.maxBombs == 0, "no bombs yet");
    check(s.hearts == 2 && s.maxHearts == 2 && s.backdrop == minigame::Backdrop::Space && s.groundY == 240, "stage");

    // a tap between two steps counts
    const int before = here;
    check(ship(stepped(game, 0, kBtnL)).box.y < before, "a tap moves");

    // speed and limits
    SpaceShooter low = started(2);
    const int from = ship(stepped(low)).box.y;
    for (int i = 0; i < 10; ++i) a = ship(stepped(low, kBtnR));
    check(a.box.y - from >= 32 && a.box.y - from <= 36, "170 px/s: " + str(a.box.y - from) + " px in 200 ms");
    for (int i = 0; i < 100; ++i) a = ship(stepped(low, kBtnR));
    expectEq(a.box.y + a.box.h, tune::kShipMaxY, "bottom of the range");
    for (int i = 0; i < 100; ++i) a = ship(stepped(low, kBtnL));
    expectEq(a.box.y, tune::kShipMinY, "top of the range");
}

void testFire() {
    SpaceShooter game = started(3);
    Stage s = stepped(game);
    expectEq(s.shotCount, 1, "fires at once, on its own");
    check(s.shots[0].kind == ShotKind::Own && s.shots[0].box.x == tune::kShipX + tune::kShipW, "from the front of the ship");
    const int x = s.shots[0].box.x;
    int step = 1;
    while (step < 100 && (s = stepped(game)).shotCount < 2) ++step;
    expectEq(step, tune::kFireMs / minigame::kStepMs, "steps between two shots");
    check(s.shots[0].box.x - x >= 69 && s.shots[0].box.x - x <= 71, "320 px/s: " + str(s.shots[0].box.x - x) + " px in 220 ms");
}

void testAutomaticPlayer(int lateSteps) {
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        const Outcome o = playOut(seed, true, lateSteps);
        check(o.survivedMs == tune::kRunMs, "seed " + str(seed) + ": survived " + str(o.survivedMs) + " ms");
        check(o.scorePercent == 99, "seed " + str(seed) + ": score " + str(o.scorePercent));
    }
}

void testDoingNothing() {
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        const Outcome o = playOut(seed, false);
        check(o.hits == tune::kHearts, "seed " + str(seed) + ": both hearts lost");
        check(o.survivedMs < 24000, "seed " + str(seed) + ": lost before 24 s, survived " + str(o.survivedMs));
        check(o.scorePercent < 40, "seed " + str(seed) + ": one star only, score " + str(o.scorePercent));
    }
}

// What is seen when, over automatic rounds.
void testSchedule() {
    for (uint32_t seed = 1; seed <= 30; ++seed) {
        SpaceShooter game = started(seed);
        std::set<Thing> seen;
        std::set<int> ids;
        bool doubled = false;
        for (int step = 1; step <= kRunSteps; ++step) {
            if (!game.step(game.demoInput())) break;
            const Stage s = stageOf(game);
            const uint32_t ms = step * minigame::kStepMs;
            int fresh = 0;  // own shots that have just left the ship
            for (uint8_t i = 0; i < s.shotCount; ++i) {
                if (s.shots[i].kind == ShotKind::Own && s.shots[i].box.x == tune::kShipX + tune::kShipW) ++fresh;
                if (s.shots[i].kind == ShotKind::Enemy) check(ms > tune::kGunnerFromMs, "no enemy shot before the gunners: " + str(ms));
            }
            if (fresh == 2) {
                doubled = true;
                check(ms >= tune::load::kFromMs, "double shot only in the load phase: " + str(ms));
            }
            for (uint8_t i = 0; i < s.count; ++i) {
                const Actor& a = s.actors[i];
                seen.insert(a.thing);
                if (a.thing == Thing::Wobbler) check(ms >= tune::kWobblerFromMs, "no wobbler before 10 s: " + str(ms));
                if (a.thing == Thing::Rock) check(ms >= tune::kFirstRockMs, "no rock before 10 s: " + str(ms));
                if (a.thing == Thing::Gunner) check(ms >= tune::kGunnerFromMs, "no gunner before 20 s: " + str(ms));
                if (a.thing != Thing::Rock || !ids.insert(a.id).second) continue;
                // a new rock flies at the height of the ship
                const Box me = ship(s).box;
                const int off = (a.box.y + a.box.h / 2) - (me.y + me.h / 2);
                check(off >= -10 && off <= 10, "seed " + str(seed) + ": rock aims at the ship, off by " + str(off));
            }
        }
        check(seen.count(Thing::Flyer) && seen.count(Thing::Wobbler) && seen.count(Thing::Gunner) && seen.count(Thing::Rock) && doubled,
              "seed " + str(seed) + ": everything showed up");
    }
}

void testHits() {
    for (uint32_t seed = 1; seed <= 50; ++seed) {
        SpaceShooter game = started(seed);
        Stage s = stageOf(game);
        int step = 0;
        while (s.hearts == 2 && step < kRunSteps) {
            s = stepped(game);
            ++step;
        }
        const std::string name = "seed " + str(seed);
        expectEq(s.hearts, 1, name + ": a hit takes a heart");
        Actor me = ship(s);
        check(me.action == Action::Hit && (me.flags & minigame::kInvulnerable) != 0, name + ": hit and protected");
        int hitSteps = 1, protectedSteps = 1;
        while (protectedSteps < 200) {
            s = stepped(game);
            me = ship(s);
            if ((me.flags & minigame::kInvulnerable) == 0) break;
            ++protectedSteps;
            if (me.action == Action::Hit) ++hitSteps;
            check(s.hearts == 1, name + ": nothing hits while protected");
        }
        expectEq(hitSteps, tune::kHitMs / minigame::kStepMs, name + ": steps of the hit");
        expectEq(protectedSteps, tune::kInvulnerableMs / minigame::kStepMs, name + ": steps of the protection");
        while (s.hearts > 0 && step < kRunSteps) s = stepped(game);
        me = ship(s);
        check(me.action == Action::Lose && s.shotCount == 0, name + ": the second hit ends the round, no shots in the pose");
        const Outcome o = game.outcome();
        int pose = 0, progress = 0;
        while (game.step(Input{kBtnL, 0})) {
            const Actor now = ship(stageOf(game));
            check(now.action == Action::Lose && now.box.y == me.box.y && now.progress >= progress, name + ": calm final pose");
            progress = now.progress;
            ++pose;
        }
        expectEq(pose + 1, kPoseSteps, name + ": steps of the pose");
        check(!game.step(Input{0, 0}), name + ": over for good");
        expectEq(game.outcome().survivedMs, o.survivedMs, name + ": the pose does not count");
    }
}

void testWin() {
    SpaceShooter game = started(5);
    int steps = 0;
    Stage s;
    while (steps < kRunSteps) {
        check(game.step(game.demoInput()), "running");
        ++steps;
    }
    s = stageOf(game);
    check(ship(s).action == Action::Win && s.timePercent == 0, "won after 60 s");
    expectEq(game.outcome().scorePercent, 99, "99 %: 100 is for the boss");
    expectEq(game.outcome().survivedMs, tune::kRunMs, "survived");
    int pose = 1;
    while (game.step(Input{0, 0})) ++pose;
    expectEq(pose, kPoseSteps, "steps of the pose");
}

// Through the session, as on the device.
void testRealRound() {
    const minigame::Entry* entry = minigame::find("space_shooter");
    minigame::Session s;
    uint64_t us = 0;
    check(entry != nullptr && s.start(*entry, 123, true, us), "starts");
    uint32_t ms = 0;
    while (s.active() && ms < 120000) {
        us += 33000;  // about 30 frames a second
        ms += 33;
        s.advance(us, 0, 0);
    }
    check(s.phase() == minigame::Phase::Done, "round done");
    expectEq(s.stars(), 2, "two stars at most without the boss");
    check(ms >= 67000 && ms <= 67500, "splash 3 s, run 60 s, pose 1.2 s, stars 3 s: took " + str(ms) + " ms");
}

// One automatic round, frame by frame: limits, ids, action times, rocks stay, own shots are used up on what they meet.
void watchRound(uint32_t seed, int lateSteps, int& burstFlyers) {
    const std::string name = "seed " + str(seed);
    SpaceShooter game = started(seed);
    Player player(lateSteps);
    struct Seen {
        Thing thing;
        Action action;
        int steps;
        int lastStep;
    };
    std::map<int, Seen> seen;
    bool ok = true;
    const auto expect = [&](bool good, const std::string& what) {
        if (!good && ok) check(false, name + ": " + what);
        ok = ok && good;
    };
    for (int step = 1; step <= kRunSteps + kPoseSteps; ++step) {
        const bool running = game.step(player.next(game));
        const Stage s = stageOf(game);
        const std::string at = " at step " + str(step);
        expect(s.count >= 1 && s.count <= Stage::kMaxActors && s.shotCount <= Stage::kMaxShots, "limits" + at);
        expect(s.count >= 1 && s.actors[s.count - 1].thing == Thing::Ship, "the ship is there, on top" + at);
        int enemyShots = 0;
        for (uint8_t i = 0; i < s.shotCount; ++i) enemyShots += s.shots[i].kind == ShotKind::Enemy ? 1 : 0;
        expect(enemyShots <= tune::kMaxEnemyShots, "enemy shots" + at);
        std::set<int> now;
        for (uint8_t i = 0; i < s.count; ++i) {
            const Actor& a = s.actors[i];
            expect(now.insert(a.id).second, "ids are unique" + at);
            auto it = seen.find(a.id);
            if (it == seen.end()) {
                seen[a.id] = Seen{a.thing, a.action, 1, step};
                continue;
            }
            Seen& old = it->second;
            expect(old.thing == a.thing, "an id keeps its thing" + at);
            expect(old.lastStep == step - 1, "a gone id does not come back" + at);
            old.lastStep = step;
            if (old.action == a.action) {
                ++old.steps;
                continue;
            }
            // a hit and the end of the round cut an action off, everything else lasts long enough to be seen
            const bool cut = a.action == Action::Burst || a.action == Action::Hit || a.action == Action::Win || a.action == Action::Lose;
            expect(cut || old.steps >= kMinActionSteps, "an action lasts 100 ms" + at);
            expect(old.action != Action::Burst, "what bursts is gone afterwards" + at);
            if (a.action == Action::Burst && a.thing != Thing::Rock) ++burstFlyers;
            old.action = a.action;
            old.steps = 1;
        }
        for (uint8_t i = 0; i < s.count; ++i) {
            const Actor& a = s.actors[i];
            expect(a.thing != Thing::Rock || a.action == Action::Fly, "a rock is never destroyed" + at);
            if (a.thing != Thing::Rock) continue;
            for (uint8_t k = 0; k < s.shotCount; ++k) {
                expect(s.shots[k].kind != ShotKind::Own || !overlap(s.shots[k].box, a.box), "a rock swallows the shot" + at);
            }
        }
        if (!running) break;
    }
}

void testActionsAndLimits() {
    int burst = 0;
    for (uint32_t seed = 1; seed <= 100; ++seed) watchRound(seed, 0, burst);
    for (uint32_t seed = 101; seed <= 150; ++seed) watchRound(seed, kLateSteps, burst);
    check(burst > 1000, "own shots destroy enemies: " + str(burst));
}

// The load phase fills the list of the shots (for the measurement of the frame rate).
void testLoadFillsShots() {
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        SpaceShooter game = started(seed);
        int most = 0;
        for (int step = 1; step <= kRunSteps; ++step) {
            if (!game.step(game.demoInput())) break;
            const Stage s = stageOf(game);
            if (s.shotCount > most) most = s.shotCount;
        }
        check(most >= Stage::kMaxShots - 2, "seed " + str(seed) + ": almost full list, most " + str(most));
    }
}

}  // namespace

void spaceShooterCases() {
    runCase("space shooter: same seed and inputs, same round", testDeterministic);
    runCase("space shooter: L up, R down, both stay, M nothing yet", testButtons);
    runCase("space shooter: fires on its own", testFire);
    runCase("space shooter: the automatic player gets through 1000 rounds", [] { testAutomaticPlayer(0); });
    runCase("space shooter: the automatic player 100 ms late gets through 1000 rounds", [] { testAutomaticPlayer(kLateSteps); });
    runCase("space shooter: doing nothing loses before 24 s", testDoingNothing);
    runCase("space shooter: schedule, rocks aim at the ship", testSchedule);
    runCase("space shooter: hits, protection, final pose", testHits);
    runCase("space shooter: a whole run is won with 99 %", testWin);
    runCase("space shooter: limits, ids, action times, rocks stay", testActionsAndLimits);
    runCase("space shooter: the load phase fills the shot list", testLoadFillsShots);
    runCase("space shooter: a whole demo round through the session", testRealRound);
}

}  // namespace fwtest
