// Tests of the obstacle run (src/minigames/obstacle_run): deterministic, every button works, an automatic player gets through every
// round (also when it is 100 ms late), doing nothing or braking all the time does not, stages, action times, boxes and ids.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "src/core/input/virtual_buttons.h"
#include "src/core/rng/rng.h"
#include "src/minigames/obstacle_run/obstacle_run.h"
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
using minigame::ObstacleRun;
using minigame::Outcome;
using minigame::Setup;
using minigame::Stage;
using minigame::Thing;
namespace tune = minigame::obstacle;

constexpr uint32_t kSeeds = 1000;
constexpr int kLateSteps = 5;  // 100 ms
constexpr int kRunSteps = tune::kRunMs / minigame::kStepMs;
constexpr int kMidLeft = tune::kMidX - tune::kRunnerW / 2;  // x of the standing figure in the middle
constexpr int kStandY = tune::kGroundY - tune::kRunnerH;

std::string str(long long v) { return std::to_string(v); }

void expectEq(long long got, long long want, const std::string& what) { check(got == want, what + ": got " + str(got) + ", expected " + str(want)); }

const Actor& figure(const Stage& s) {
    for (uint8_t i = 0; i < s.count; ++i) {
        if (s.actors[i].thing == Thing::Runner) return s.actors[i];
    }
    static const Actor kNone = {};
    return kNone;
}

const Actor* byId(const Stage& s, uint8_t id) {
    for (uint8_t i = 0; i < s.count; ++i) {
        if (s.actors[i].id == id) return &s.actors[i];
    }
    return nullptr;
}

bool touches(const Box& a, const Box& b) {
    const int w = (a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w) - (a.x > b.x ? a.x : b.x);
    const int h = (a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h) - (a.y > b.y ? a.y : b.y);
    return w >= tune::kHitGrace && h >= tune::kHitGrace;
}

bool canHit(const Actor& a) { return a.thing == Thing::Crate || a.thing == Thing::Bird || (a.thing == Thing::Stone && a.action == Action::Fall); }

ObstacleRun started(uint32_t seed) {
    ObstacleRun game;
    game.start(Setup{seed});
    return game;
}

// The automatic player, lateSteps behind, with some buttons held all the time.
class Player {
public:
    Player(int lateSteps, uint8_t alwaysHeld) : queue_(static_cast<size_t>(lateSteps), Input{0, 0}), always_(alwaysHeld) {}

    Input next(const ObstacleRun& game) {
        Input want = game.demoInput();
        if (queue_.empty()) return withAlways(want);
        const Input now = queue_[at_];
        queue_[at_] = want;
        at_ = (at_ + 1) % queue_.size();
        return withAlways(now);
    }

private:
    Input withAlways(Input in) {
        in.held = static_cast<uint8_t>(in.held | always_);
        if (first_) in.pressed = static_cast<uint8_t>(in.pressed | always_);
        first_ = false;
        return in;
    }

    std::vector<Input> queue_;
    size_t at_ = 0;
    uint8_t always_;
    bool first_ = true;
};

Outcome playOut(uint32_t seed, int lateSteps, uint8_t alwaysHeld, bool automatic = true) {
    ObstacleRun game = started(seed);
    Player player(lateSteps, alwaysHeld);
    for (int i = 0; i < 2 * kRunSteps; ++i) {
        Input in{alwaysHeld, 0};
        if (automatic) in = player.next(game);
        if (!game.step(in)) break;
    }
    return game.outcome();
}

// Everything the stage shows, folded into one number.
uint64_t traceOfRound(uint32_t seed) {
    ObstacleRun game = started(seed);
    uint64_t hash = 1469598103934665603ull;
    const auto mix = [&hash](uint64_t v) { hash = (hash ^ v) * 1099511628211ull; };
    Stage stage;
    for (int i = 0; i < 2 * kRunSteps; ++i) {
        const bool running = game.step(game.demoInput());
        game.describe(stage);
        mix(stage.scroll);
        mix(stage.count);
        for (uint8_t k = 0; k < stage.count; ++k) {
            const Actor& a = stage.actors[k];
            mix(a.id);
            mix(static_cast<uint64_t>(a.thing) << 8 | static_cast<uint64_t>(a.action));
            mix(static_cast<uint64_t>(a.progress) << 8 | a.flags);
            mix(static_cast<uint64_t>(static_cast<uint16_t>(a.box.x)) << 16 | static_cast<uint16_t>(a.box.y));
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

// One step, then the figure as it is shown.
Actor stepped(ObstacleRun& game, uint8_t held = 0, uint8_t pressed = 0) {
    game.step(Input{held, pressed});
    Stage stage;
    game.describe(stage);
    return figure(stage);
}

void testJump() {
    ObstacleRun game = started(1);
    Actor a = stepped(game, kBtnL, kBtnL);
    check(a.action == Action::Jump && a.box.y < kStandY, "L jumps at once");
    int top = a.box.y, steps = 1;
    int lastProgress = a.progress;
    while (a.action == Action::Jump && steps < 100) {
        a = stepped(game);
        ++steps;
        if (a.action == Action::Jump) {
            check(a.progress >= lastProgress, "jump progress rises");
            lastProgress = a.progress;
            if (a.box.y < top) top = a.box.y;
        }
        check(a.box.w == tune::kRunnerW && a.box.h == tune::kRunnerH, "standing size in the air");
    }
    check(top >= kStandY - tune::kJumpHeight && top <= kStandY - tune::kJumpHeight + 2, "top of the jump " + str(top));
    expectEq(steps, (tune::kJumpMs + 19) / 20, "step of the landing");
    check(a.action == Action::Land && a.box.y == kStandY, "lands");
    int landed = 1;
    while ((a = stepped(game)).action == Action::Land) ++landed;
    expectEq(landed, tune::kLandMs / 20, "landing steps");
    check(a.action == Action::Run, "runs again");
}

void testJumpBuffer() {
    // step 1 starts the jump; before step n the jump is (n - 1) * 20 ms old, it lands in step 38
    for (const int again : {10, 31, 33, 37}) {
        ObstacleRun game = started(1);
        stepped(game, kBtnL, kBtnL);
        Actor a{};
        for (int n = 2; n <= 40; ++n) a = stepped(game, 0, n == again ? kBtnL : 0);
        const bool buffered = tune::kJumpMs - (again - 1) * 20 <= static_cast<int>(tune::kJumpBufferMs);
        check((a.action == Action::Jump) == buffered, "press in step " + str(again) + (buffered ? " jumps again on landing" : " is ignored"));
    }
}

void testDuck() {
    ObstacleRun game = started(1);
    Actor a = stepped(game, kBtnR, kBtnR);
    check(a.action == Action::Duck && a.box.w == tune::kDuckW && a.box.h == tune::kDuckH && a.box.y == tune::kGroundY - tune::kDuckH,
          "R ducks at once");
    expectEq(a.box.x, tune::kMidX - tune::kDuckW / 2, "ducked box around the middle");
    for (int i = 0; i < 20; ++i) a = stepped(game, kBtnR);
    check(a.action == Action::Duck, "stays down while held");
    a = stepped(game);
    check(a.action == Action::Run && a.box.h == tune::kRunnerH, "stands up on release");

    ObstacleRun tap = started(1);
    int ducked = stepped(tap, 0, kBtnR).box.h == tune::kDuckH ? 1 : 0;
    for (int i = 0; i < 20; ++i) ducked += stepped(tap).box.h == tune::kDuckH ? 1 : 0;
    expectEq(ducked, tune::kMinActionMs / 20, "a short tap ducks for 100 ms");

    ObstacleRun air = started(1);
    stepped(air, kBtnL, kBtnL);
    a = stepped(air, kBtnR, kBtnR);
    check(a.action == Action::Jump && a.box.h == tune::kRunnerH, "R does nothing in the air");
    for (int i = 0; i < 40 && a.action == Action::Jump; ++i) a = stepped(air, kBtnR);
    check(a.action == Action::Duck && a.box.h == tune::kDuckH, "held R ducks right after landing");
    a = stepped(air, kBtnR | kBtnL, kBtnL);
    check(a.action == Action::Jump && a.box.h == tune::kRunnerH, "a jump out of a duck");
}

void testBrake() {
    ObstacleRun game = started(1), free = started(1);
    Actor a = stepped(game, kBtnM, kBtnM);
    stepped(free);
    check(a.action == Action::Brake, "M brakes at once");
    expectEq(a.box.x, kMidLeft - 2, "falls back with 100 px/s");
    for (int i = 0; i < 60; ++i) {
        a = stepped(game, kBtnM);
        stepped(free);
        check(a.action == Action::Brake, "brakes while held, also at the left edge");
    }
    expectEq(a.box.x, tune::kLeftX - tune::kRunnerW / 2, "stops at the left edge");
    Stage braked, running;
    game.describe(braked);
    free.describe(running);
    expectEq(braked.scroll, running.scroll, "the world keeps its speed");
    a = stepped(game);
    check(a.action == Action::CatchUp, "catches up after release");
    int steps = 1;
    while ((a = stepped(game)).action == Action::CatchUp) ++steps;
    expectEq(steps, (tune::kMidX - tune::kLeftX) / 2 - 1, "steps back to the middle");
    check(a.action == Action::Run && a.box.x == kMidLeft, "in the middle again");

    ObstacleRun tap = started(1);
    int lowest = stepped(tap, 0, kBtnM).box.x;
    for (int i = 0; i < 20; ++i) {
        const int now = stepped(tap).box.x;
        if (now < lowest) lowest = now;
    }
    expectEq(lowest, kMidLeft - 2 * static_cast<int>(tune::kMinActionMs / 20), "a short tap brakes for 100 ms");

    ObstacleRun jump = started(1);
    for (int i = 0; i < 20; ++i) stepped(jump, kBtnM);
    a = stepped(jump, kBtnM | kBtnL, kBtnL);
    const int x = a.box.x;
    check(a.action == Action::Jump, "a jump while braking");
    a = stepped(jump, kBtnM);
    check(a.action == Action::Jump && a.box.x < x, "keeps falling back in the air");
}

// Doing nothing: the first crate takes a heart.
void testFirstHit() {
    ObstacleRun game = started(1);
    Stage s;
    while (game.outcome().hits == 0) game.step(Input{0, 0});
    game.describe(s);
    expectEq(s.hearts, 1, "one heart left");
    expectEq(s.maxHearts, 2, "of two");
    int hit = 0, blinking = 0;
    while (figure(s).flags == minigame::kInvulnerable && blinking < 200) {
        ++blinking;
        if (figure(s).action == Action::Hit) ++hit;
        game.step(Input{0, 0});
        game.describe(s);
    }
    expectEq(hit, tune::kHitMs / 20, "steps of the hit action");
    expectEq(blinking, tune::kInvulnerableMs / 20, "steps invulnerable");
    expectEq(game.outcome().hits, 1, "the crate hits only once");
}

void testAutomaticPlayer(int lateSteps) {
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        const Outcome o = playOut(seed, lateSteps, 0);
        check(o.hits == 0 && o.scorePercent == 100 && o.survivedMs == tune::kRunMs,
              "seed " + str(seed) + ": " + str(o.hits) + " hits, " + str(o.survivedMs) + " ms");
    }
}

void testDoingNothing() {
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        ObstacleRun game = started(seed);
        uint32_t firstHit = 0;
        for (int n = 1; n <= kRunSteps; ++n) {
            game.step(Input{0, 0});
            if (firstHit == 0 && game.outcome().hits > 0) firstHit = n * minigame::kStepMs;
        }
        const Outcome o = game.outcome();
        const std::string who = "seed " + str(seed) + ": ";
        expectEq(o.hits, 2, who + "loses both hearts");
        check(firstHit >= 2500, who + "first hit not before 2.5 s, was " + str(firstHit));
        check(o.survivedMs <= 7000, who + "both hearts gone soon, after " + str(o.survivedMs));
        expectEq(o.scorePercent, o.survivedMs * 100 / tune::kRunMs, who + "score rounded down");
    }
}

void testAlwaysBraking() {
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        check(playOut(seed, 0, kBtnM).hits > 0, "seed " + str(seed) + ": braking all the time, jumping and ducking right, gets hit");
        check(playOut(seed, 0, kBtnM, false).scorePercent < 100, "seed " + str(seed) + ": braking only loses");
    }
}

// A child brakes as soon as a stone is announced over the middle. That must never collide with a crate or bird still to come.
void testEagerBraking() {
    for (const int lateSteps : {0, kLateSteps}) {
        for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
            ObstacleRun game = started(seed);
            Player player(lateSteps, 0);
            Stage s;
            bool braking = false;
            for (int n = 1; n <= 2 * kRunSteps; ++n) {
                Input in = player.next(game);
                game.describe(s);
                bool stone = false;
                for (uint8_t i = 0; i < s.count; ++i) {
                    const Actor& a = s.actors[i];
                    stone = stone || (a.thing == Thing::Stone && a.action != Action::Shatter && a.box.x + tune::kStoneSize / 2 == tune::kMidX);
                }
                in.held = static_cast<uint8_t>(stone ? in.held | kBtnM : in.held & ~kBtnM);
                in.pressed = static_cast<uint8_t>(stone && !braking ? in.pressed | kBtnM : in.pressed & ~kBtnM);
                braking = stone;
                if (!game.step(in)) break;
            }
            const Outcome o = game.outcome();
            check(o.hits == 0, "seed " + str(seed) + ", late " + str(lateSteps) + ": " + str(o.hits) + " hits after " + str(o.survivedMs) + " ms");
        }
    }
}

void testStages() {
    for (uint32_t seed = 1; seed <= 300; ++seed) {
        ObstacleRun game = started(seed);
        Player player(0, 0);
        bool crate = false, bird = false, stoneMid = false, stoneLeft = false;
        Stage s;
        for (int n = 1; n <= kRunSteps; ++n) {
            game.step(player.next(game));
            game.describe(s);
            for (uint8_t i = 0; i < s.count; ++i) {
                const Actor& a = s.actors[i];
                const std::string who = "seed " + str(seed) + " step " + str(n);
                if (a.thing == Thing::Crate) crate = true;
                if (a.thing == Thing::Bird) {
                    bird = true;
                    check(n >= static_cast<int>(tune::kBirdFromMs / 20), who + ": bird before its stage");
                }
                if (a.thing != Thing::Stone) continue;
                check(n >= static_cast<int>(tune::kStoneFromMs / 20), who + ": stone before its stage");
                const int spot = a.box.x + tune::kStoneSize / 2;
                check(spot == tune::kMidX || spot == tune::kLeftX, who + ": stone at " + str(spot));
                stoneMid = stoneMid || spot == tune::kMidX;
                stoneLeft = stoneLeft || spot == tune::kLeftX;
            }
        }
        check(crate && bird && stoneMid && stoneLeft, "seed " + str(seed) + ": every kind and both stone places");
    }
}

// Watches a round step by step: action times, boxes, ids, hits.
struct Watch {
    Action action = Action::Run;
    int length = 0;
    uint8_t lastDown = 0;
    uint8_t hits = 0;
    int thingOfId[256];
    bool present[256] = {};

    Watch() {
        for (int& t : thingOfId) t = -1;
    }

    void see(const Stage& s, const Input& in, const Outcome& o, const std::string& who) {
        check(s.count >= 1 && s.count <= Stage::kMaxActors, who + ": number of actors");
        const Actor& me = figure(s);
        check(me.thing == Thing::Runner && me.id == 1, who + ": the figure with its fixed id");

        bool now[256] = {};
        for (uint8_t i = 0; i < s.count; ++i) {
            const Actor& a = s.actors[i];
            check(!now[a.id], who + ": id twice");
            now[a.id] = true;
            check(thingOfId[a.id] < 0 || (present[a.id] && thingOfId[a.id] == static_cast<int>(a.thing)), who + ": id reused");
            thingOfId[a.id] = static_cast<int>(a.thing);
        }
        for (int i = 0; i < 256; ++i) present[i] = now[i];

        // the box belongs to the action
        const Box& b = me.box;
        const bool standing = b.w == tune::kRunnerW && b.h == tune::kRunnerH;
        const bool ducked = b.w == tune::kDuckW && b.h == tune::kDuckH && b.y == tune::kGroundY - tune::kDuckH;
        if (me.action == Action::Duck) check(ducked, who + ": duck box");
        else if (me.action == Action::Jump) check(standing && b.y <= kStandY, who + ": jump box");
        else if (me.action == Action::Hit) check(ducked || (standing && b.y <= kStandY), who + ": hit box");
        else check(standing && b.y == kStandY, who + ": standing box for action " + str(static_cast<int>(me.action)));
        const int middle = b.x + b.w / 2;
        check(middle >= tune::kLeftX && middle <= tune::kMidX, who + ": between left edge and middle");

        // every action is visible for 100 ms; only a new press, a hit or the end may cut it short
        const uint8_t down = static_cast<uint8_t>(in.held | in.pressed);
        if (me.action != action) {
            const bool ended = me.action == Action::Hit || me.action == Action::Win || me.action == Action::Lose;
            const bool jumped = me.action == Action::Jump && (in.pressed & kBtnL) != 0;
            const bool duckedNow = me.action == Action::Duck && (down & kBtnR) != 0;
            const bool braked = me.action == Action::Brake && (down & kBtnM) != 0 && (lastDown & kBtnM) == 0;
            const bool cut = action == Action::Land ? (me.action == Action::Jump || me.action == Action::Duck || ended)
                                                    : (ended || jumped || duckedNow || braked);
            check(length >= static_cast<int>(tune::kMinActionMs / 20) || cut,
                  who + ": action " + str(static_cast<int>(action)) + " only " + str(length) + " steps before " + str(static_cast<int>(me.action)));
            action = me.action;
            length = 0;
        }
        ++length;
        lastDown = down;

        // hits and boxes agree (first heart: nothing is used up or protected yet)
        if (hits == 0) {
            bool overlap = false;
            for (uint8_t i = 0; i < s.count; ++i) overlap = overlap || (canHit(s.actors[i]) && touches(b, s.actors[i].box));
            check(overlap == (o.hits == 1), who + (overlap ? ": touches but no hit" : ": hit without a touch"));
        }
        hits = o.hits;
    }
};

// mode 0: buttons at random. mode 1: the automatic player, disturbed now and then.
void watchRound(uint32_t seed, int mode) {
    ObstacleRun game = started(seed);
    Player player(static_cast<int>(seed % 7), 0);
    tama::rng::Mulberry32 dice(seed * 31 + 7);
    Watch watch;
    Stage s;
    uint8_t held = 0;
    for (int n = 1; n <= 2 * kRunSteps; ++n) {
        Input in{0, 0};
        if (mode == 1) in = player.next(game);
        if (dice.next() < (mode == 0 ? 0.12 : 0.02)) held = static_cast<uint8_t>(dice.next() * 8);
        if (mode == 1 && dice.next() < 0.1) held = 0;
        in.pressed = static_cast<uint8_t>(in.pressed | (held & ~watch.lastDown));
        in.held = static_cast<uint8_t>(in.held | held);
        if (!game.step(in)) break;
        game.describe(s);
        watch.see(s, in, game.outcome(), "mode " + str(mode) + " seed " + str(seed) + " step " + str(n));
    }
}

void testActionsAndBoxes() {
    for (uint32_t seed = 1; seed <= 300; ++seed) {
        watchRound(seed, 0);
        watchRound(seed, 1);
    }
}

void testEndPose() {
    for (const bool win : {false, true}) {
        ObstacleRun game = started(5);
        Player player(0, 0);
        Stage s;
        int n = 0;
        Action action = Action::Run;
        while (action != Action::Win && action != Action::Lose && n < kRunSteps + 10) {
            // jumping into the obstacles when losing: the figure is in the air at the second hit
            game.step(win ? player.next(game) : Input{0, 0});
            game.describe(s);
            action = figure(s).action;
            ++n;
        }
        const std::string who = win ? "win" : "lose";
        check(action == (win ? Action::Win : Action::Lose), who + ": pose");
        const Outcome o = game.outcome();
        const uint32_t scroll = s.scroll;
        const Actor me = figure(s);
        check(me.box.y == kStandY && me.flags == 0, who + ": on the ground, not blinking");
        if (win) {
            expectEq(n, kRunSteps, "the run takes 40 s");
            expectEq(s.timePercent, 0, "no time left");
        }
        int steps = 0;
        bool running = true;
        while (running && steps < 200) {
            running = game.step(Input{kBtnL | kBtnM, kBtnL | kBtnM});
            game.describe(s);
            ++steps;
            check(s.scroll == scroll && figure(s).box.x == me.box.x && figure(s).box.y == me.box.y, who + ": the world stands");
        }
        expectEq(steps, tune::kPoseMs / 20, who + ": length of the pose");
        check(!game.step(Input{0, 0}), who + ": over stays over");
        const Outcome after = game.outcome();
        check(after.hits == o.hits && after.survivedMs == o.survivedMs && after.scorePercent == o.scorePercent, who + ": result unchanged");
    }
}

// Number of consecutive steps at which the right button can be pressed (or started to be held) and the obstacle is passed.
struct Windows {
    int crate = 1000, bird = 1000, stone = 1000;  // the smallest window, in steps
};

bool survives(ObstacleRun game, uint8_t id, uint8_t key, int pressAt) {
    Stage s;
    const uint8_t hits = game.outcome().hits;
    for (int i = 0; i < 200; ++i) {
        // the other obstacles are handled by the automatic player, without the key under test
        Input in = game.demoInput();
        in.held = static_cast<uint8_t>(in.held & ~key);
        in.pressed = static_cast<uint8_t>(in.pressed & ~key);
        if (i >= pressAt && (key != kBtnL || i == pressAt)) {
            in.held = static_cast<uint8_t>(in.held | key);
            if (i == pressAt) in.pressed = static_cast<uint8_t>(in.pressed | key);
        }
        game.step(in);
        if (game.outcome().hits != hits) return false;
        game.describe(s);
        const Actor* a = byId(s, id);
        if (a == nullptr || a->action == Action::Shatter || (a->thing != Thing::Stone && a->box.x + a->box.w < kMidLeft - 10)) return true;
    }
    return false;
}

int windowOf(const ObstacleRun& game, uint8_t id, uint8_t key) {
    int best = 0, run = 0;
    for (int at = 0; at < 120; ++at) {
        run = survives(game, id, key, at) ? run + 1 : 0;
        if (run > best) best = run;
    }
    return best;
}

void testPressWindows() {
    Windows early, late;
    for (uint32_t seed = 1; seed <= 25; ++seed) {
        ObstacleRun game = started(seed);
        Player player(0, 0);
        Stage s;
        bool measured[256] = {};
        // not in the last 4 s: the run ends before such an obstacle has arrived
        for (int n = 1; n <= kRunSteps - 200; ++n) {
            game.step(player.next(game));
            game.describe(s);
            for (uint8_t i = 0; i < s.count; ++i) {
                const Actor& a = s.actors[i];
                if (a.thing == Thing::Runner || measured[a.id]) continue;
                Windows& w = n < kRunSteps / 2 ? early : late;
                if (a.thing == Thing::Stone) {
                    if (a.box.x + tune::kStoneSize / 2 != tune::kMidX || a.action != Action::Announce) continue;
                    // Not while another stone in the middle still needs the same button (the test takes it away).
                    int inTheMiddle = 0;
                    for (uint8_t k = 0; k < s.count; ++k) {
                        inTheMiddle += s.actors[k].thing == Thing::Stone && s.actors[k].box.x + tune::kStoneSize / 2 == tune::kMidX ? 1 : 0;
                    }
                    if (inTheMiddle > 1) {
                        measured[a.id] = true;
                        continue;
                    }
                    const int steps = windowOf(game, a.id, kBtnM);
                    if (steps < w.stone) w.stone = steps;
                } else {
                    if (a.box.x > 250) continue;  // the one before has passed and the figure stands again
                    const bool bird = a.thing == Thing::Bird;
                    const int steps = windowOf(game, a.id, bird ? kBtnR : kBtnL);
                    int& best = bird ? w.bird : w.crate;
                    if (steps < best) best = steps;
                }
                measured[a.id] = true;
            }
        }
    }
    for (const Windows* w : {&early, &late}) {
        const std::string who = w == &early ? "first half: " : "second half: ";
        const auto ms = [](int steps) { return steps == 1000 ? std::string("-") : str(steps * 20) + " ms"; };
        std::printf("     %ssmallest window to press: crate %s, bird %s, stone %s\n", who.c_str(), ms(w->crate).c_str(), ms(w->bird).c_str(),
                    ms(w->stone).c_str());
        check(w->crate >= 10, who + "at least 200 ms to jump over a crate");
        check(w->bird >= 10, who + "at least 200 ms to duck under a bird");
        check(w->stone >= 25, who + "at least 500 ms to brake for a stone");
    }
}

}  // namespace

void obstacleRunCases() {
    runCase("obstacle run: same seed and inputs, same round", testDeterministic);
    runCase("obstacle run: L jumps", testJump);
    runCase("obstacle run: a press shortly before landing is kept", testJumpBuffer);
    runCase("obstacle run: R ducks", testDuck);
    runCase("obstacle run: M brakes", testBrake);
    runCase("obstacle run: a hit takes a heart and protects for a while", testFirstHit);
    runCase("obstacle run: the automatic player gets through 1000 rounds", [] { testAutomaticPlayer(0); });
    runCase("obstacle run: the automatic player 100 ms late gets through 1000 rounds", [] { testAutomaticPlayer(kLateSteps); });
    runCase("obstacle run: doing nothing loses both hearts soon", testDoingNothing);
    runCase("obstacle run: braking all the time does not work", testAlwaysBraking);
    runCase("obstacle run: braking as soon as a stone is announced is safe", testEagerBraking);
    runCase("obstacle run: stages and both stone places", testStages);
    runCase("obstacle run: action times, boxes, ids, hits", testActionsAndBoxes);
    runCase("obstacle run: final pose", testEndPose);
    runCase("obstacle run: time windows to press", testPressWindows);
}

}  // namespace fwtest
