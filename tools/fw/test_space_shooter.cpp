// Tests of the space shooter (src/minigames/space_shooter): deterministic, the buttons, the automatic fire, an automatic player beats the
// boss in every round (also when it is 100 ms late), doing nothing loses early, schedule, extras, super bomb, boss and salvos, hits,
// limits of actors and shots, ids and action times, own shots destroy enemies but no rocks.
//
// Where a test needs a player with another aim (fetch or miss an extra, keep away from the boss), that player tries its moves on copies of
// the game: the public interface only.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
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
constexpr int stepsOf(uint32_t ms) { return static_cast<int>(ms / minigame::kStepMs); }
constexpr int kRunSteps = stepsOf(tune::kRunMs);
constexpr int kPoseSteps = stepsOf(tune::kPoseMs);
constexpr int kBossSteps = stepsOf(tune::kBossMs);
constexpr int kBlastSteps = stepsOf(tune::kBlastMs);
constexpr int kMinActionSteps = 100 / minigame::kStepMs;
constexpr int kShipFront = tune::kShipX + tune::kShipW;
constexpr int kShipLowest = tune::kShipMaxY - tune::kShipH;  // upper edge of the ship at the bottom of its range
constexpr int kMiddle = (tune::kShipMinY + kShipLowest) / 2;
constexpr int kLookSteps = 90;  // how far a trying player looks ahead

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

const Actor* extraOf(const Stage& s) {
    for (const Thing thing : {Thing::ExtraShot, Thing::ExtraBomb, Thing::ExtraHeart}) {
        if (const Actor* a = find(s, thing)) return a;
    }
    return nullptr;
}

bool isEnemy(Thing thing) { return thing == Thing::Flyer || thing == Thing::Wobbler || thing == Thing::Gunner || thing == Thing::Rock; }

int enemyShots(const Stage& s) {
    int n = 0;
    for (uint8_t i = 0; i < s.shotCount; ++i) n += s.shots[i].kind == ShotKind::Enemy ? 1 : 0;
    return n;
}

// Own shots that have just left the ship.
int freshShots(const Stage& s) {
    int n = 0;
    for (uint8_t i = 0; i < s.shotCount; ++i) n += s.shots[i].kind == ShotKind::Own && s.shots[i].box.x == kShipFront ? 1 : 0;
    return n;
}

// Energy of the boss from its bar (one point is more than one percent), -1: no bar.
int energy(const Stage& s) { return s.bossPercent < 0 ? -1 : s.bossPercent * tune::kBossEnergy / 100; }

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

// ---- Players that try their moves on copies of the game -----------------------------------------------------------------------------

uint8_t towards(int top, int wish) { return top < wish - 1 ? kBtnR : (top > wish + 1 ? kBtnL : 0); }

// Heads for the height closest to the wished one that can be reached and held without a hit.
uint8_t safeToward(const SpaceShooter& game, int wish) {
    const uint8_t hits = game.outcome().hits;
    std::vector<int> tops{wish};
    for (int t = tune::kShipMinY; t <= kShipLowest; t += 8) tops.push_back(t);
    std::stable_sort(tops.begin(), tops.end(), [wish](int a, int b) { return std::abs(a - wish) < std::abs(b - wish); });
    const int now = ship(stageOf(game)).box.y;
    for (const int t : tops) {
        SpaceShooter copy = game;
        int top = now;
        bool hurt = false;
        for (int k = 0; k < kLookSteps && !hurt; ++k) {
            if (!copy.step(Input{towards(top, t), 0})) break;
            hurt = copy.outcome().hits != hits;
            top = ship(stageOf(copy)).box.y;
        }
        if (!hurt) return towards(now, t);
    }
    return 0;
}

// Height at which the ship meets the middle of this box.
int levelWith(const Box& box) { return box.y + (box.h - tune::kShipH) / 2; }

// Unhurt, fetching every extra, never pressing M.
uint8_t fetcher(const SpaceShooter& game) {
    const Stage s = stageOf(game);
    const Actor* extra = extraOf(s);
    return safeToward(game, extra != nullptr ? levelWith(extra->box) : kMiddle);
}

// Unhurt and as far from the boss as it can, so most of its shots miss; never pressing M.
uint8_t evader(const SpaceShooter& game) {
    const Stage s = stageOf(game);
    const Actor* boss = find(s, Thing::Boss);
    int wish = kMiddle;
    if (boss != nullptr) wish = boss->box.y + boss->box.h / 2 < kMiddle + tune::kShipH / 2 ? kShipLowest : tune::kShipMinY;
    return safeToward(game, wish);
}

// Steps of the fetcher until the run is at this step.
Stage fetchUntil(SpaceShooter& game, int& step, int until) {
    while (step < until) {
        game.step(Input{fetcher(game), 0});
        ++step;
    }
    return stageOf(game);
}

// The same with the automatic player (it goes for the extras too).
Stage demoUntil(SpaceShooter& game, int& step, int until) {
    while (step < until) {
        game.step(game.demoInput());
        ++step;
    }
    return stageOf(game);
}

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
        mix(static_cast<uint64_t>(stage.hearts) << 16 | static_cast<uint64_t>(stage.bombs) << 8 | static_cast<uint8_t>(stage.bossPercent));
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
    check(s.bombs == 0 && s.maxBombs == 2, "the one bomb is used up");
    check(s.hearts == 2 && s.maxHearts == 2 && s.backdrop == minigame::Backdrop::Space && s.groundY == 240 && s.bossPercent == -1, "stage");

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
    check(s.shots[0].kind == ShotKind::Own && s.shots[0].box.x == kShipFront, "from the front of the ship");
    const int x = s.shots[0].box.x;
    int step = 1;
    while (step < 100 && (s = stepped(game)).shotCount < 2) ++step;
    expectEq(step, tune::kFireMs / minigame::kStepMs, "steps between two shots");
    check(s.shots[0].box.x - x >= 69 && s.shots[0].box.x - x <= 71, "320 px/s: " + str(s.shots[0].box.x - x) + " px in 220 ms");
}

void testAutomaticPlayer(int lateSteps) {
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        const Outcome o = playOut(seed, true, lateSteps);
        check(o.scorePercent == 100 && minigame::starsFor(o.scorePercent) == 3, "seed " + str(seed) + ": boss beaten, score " + str(o.scorePercent));
        check(o.survivedMs > tune::kBossMs && o.survivedMs < tune::kRunMs, "seed " + str(seed) + ": ends early, after " + str(o.survivedMs) + " ms");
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
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        std::set<Thing> seen;
        std::set<int> ids;
        bool doubled = false, hadShotExtra = false;
        for (int step = 1; step <= kRunSteps; ++step) {
            if (!game.step(game.demoInput())) break;
            const Stage s = stageOf(game);
            const uint32_t ms = step * minigame::kStepMs;
            for (uint8_t i = 0; i < s.shotCount; ++i) {
                if (s.shots[i].kind == ShotKind::Enemy) check(ms > tune::kGunnerFromMs, "no enemy shot before the gunners: " + str(ms));
            }
            if (freshShots(s) == 2) {
                doubled = true;
                check(hadShotExtra && find(s, Thing::ExtraShot) == nullptr, name + ": double shot only with the extra: " + str(ms));
            }
            for (uint8_t i = 0; i < s.count; ++i) {
                const Actor& a = s.actors[i];
                if (seen.insert(a.thing).second) {
                    if (a.thing == Thing::ExtraShot) expectEq(ms, tune::kExtraShotMs, name + ": extra shot at 10 s");
                    if (a.thing == Thing::ExtraBomb) expectEq(ms, tune::kExtraBombMs, name + ": extra bomb at 20 s");
                    if (a.thing == Thing::Boss) expectEq(ms, tune::kBossMs, name + ": the boss at 40 s");
                }
                if (a.thing == Thing::ExtraShot) hadShotExtra = true;
                if (a.thing == Thing::Wobbler) check(ms >= tune::kWobblerFromMs, "no wobbler before 10 s: " + str(ms));
                if (a.thing == Thing::Rock) check(ms >= tune::kFirstRockMs, "no rock before 10 s: " + str(ms));
                if (a.thing == Thing::Gunner) check(ms >= tune::kGunnerFromMs, "no gunner before 20 s: " + str(ms));
                if (!isEnemy(a.thing) || !ids.insert(a.id).second) continue;
                check(ms < tune::kSpawnEndMs, name + ": no new enemy or rock from 37 s on: " + str(ms));
                if (a.thing != Thing::Rock) continue;
                // a new rock flies at the height of the ship
                const Box me = ship(s).box;
                const int off = (a.box.y + a.box.h / 2) - (me.y + me.h / 2);
                check(off >= -10 && off <= 10, name + ": rock aims at the ship, off by " + str(off));
            }
        }
        check(seen.count(Thing::Flyer) && seen.count(Thing::Wobbler) && seen.count(Thing::Gunner) && seen.count(Thing::Rock) &&
                  seen.count(Thing::ExtraShot) && seen.count(Thing::ExtraBomb) && seen.count(Thing::Boss) && seen.count(Thing::Blast) && doubled,
              name + ": everything showed up");
        check(!seen.count(Thing::ExtraHeart) || game.outcome().hits > 0, name + ": no heart for an unhurt ship");
    }
}

void testExtras() {
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        int step = 0;
        Stage s = demoUntil(game, step, stepsOf(tune::kExtraShotMs) - 1);
        check(extraOf(s) == nullptr, name + ": no extra before 10 s");
        s = demoUntil(game, step, step + 1);
        const Actor* extra = extraOf(s);
        check(extra != nullptr && extra->thing == Thing::ExtraShot && extra->box.x == tune::kScreenW && extra->box.w == tune::kExtraSize &&
                  extra->box.h == tune::kExtraSize && extra->box.y >= tune::kShipMinY && extra->box.y + extra->box.h <= tune::kShipMaxY,
              name + ": the double shot flies in from the right");
        s = demoUntil(game, step, step + 10);
        extra = extraOf(s);
        check(extra != nullptr && tune::kScreenW - extra->box.x >= 16 && tune::kScreenW - extra->box.x <= 18, name + ": 85 px/s");
        s = demoUntil(game, step, stepsOf(tune::kExtraShotMs) + 250);
        check(extraOf(s) == nullptr, name + ": collected or gone");
        int most = 0;
        for (int i = 0; i < 60; ++i) most = std::max(most, freshShots(s = demoUntil(game, step, step + 1)));
        expectEq(most, 2, name + ": double shot");

        s = demoUntil(game, step, stepsOf(tune::kExtraBombMs));
        check(extraOf(s) != nullptr && extraOf(s)->thing == Thing::ExtraBomb && s.bombs == 1, name + ": a bomb flies in at 20 s");
        s = demoUntil(game, step, stepsOf(tune::kExtraBombMs) + 250);
        expectEq(s.bombs, tune::kMaxBombs, name + ": one more bomb");

        // unhurt at 37 s: no heart
        expectEq(game.outcome().hits, 0, name + ": the player is not hit");
        s = demoUntil(game, step, stepsOf(tune::kExtraHeartMs));
        check(extraOf(s) == nullptr, name + ": no heart without a missing one");
    }

    // hurt once: the double shot stays, a heart flies in at 37 s and gives two again
    int healed = 0;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        int step = 0;
        Stage s = demoUntil(game, step, stepsOf(tune::kExtraShotMs) + 250);
        // into the next rock
        while (s.hearts == 2 && step < stepsOf(tune::kExtraHeartMs) - 200) {
            const Actor* rock = find(s, Thing::Rock);
            s = stepped(game, towards(ship(s).box.y, rock != nullptr ? levelWith(rock->box) : kMiddle));
            ++step;
        }
        if (s.hearts != 1) continue;
        // long enough for the rock to be past: it swallows shots right at the ship
        int most = 0;
        for (int i = 0; i < 80; ++i) most = std::max(most, freshShots(s = fetchUntil(game, step, step + 1)));
        expectEq(most, 2, name + ": the double shot stays after a hit");
        s = fetchUntil(game, step, stepsOf(tune::kExtraHeartMs));
        if (s.hearts != 1) continue;
        check(extraOf(s) != nullptr && extraOf(s)->thing == Thing::ExtraHeart, name + ": a heart flies in");
        s = fetchUntil(game, step, stepsOf(tune::kExtraHeartMs) + 200);
        expectEq(s.hearts, 2, name + ": two hearts again");
        expectEq(game.outcome().hits, 1, name + ": the hits still count");
        ++healed;
    }
    check(healed >= 8, "a heart was fetched: " + str(healed));

    // missed is gone
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        int step = 0;
        Stage s = fetchUntil(game, step, stepsOf(tune::kExtraShotMs));
        while (step < stepsOf(tune::kExtraShotMs) + 250) {
            const Actor* extra = extraOf(s);
            const bool low = extra != nullptr && extra->box.y + extra->box.h / 2 > (tune::kShipMinY + tune::kShipMaxY) / 2;
            s = stepped(game, safeToward(game, low ? tune::kShipMinY : kShipLowest));
            ++step;
        }
        check(extraOf(s) == nullptr, name + ": the extra left");
        int most = 0;
        for (int i = 0; i < 30; ++i) most = std::max(most, freshShots(s = stepped(game, safeToward(game, kMiddle))));
        expectEq(most, 1, name + ": still a single shot");
    }
}

// The wave: one press, a narrow band from the ship to the right edge, nothing without stock and no second one while it runs.
void testBombButton() {
    SpaceShooter game = started(1);
    Stage s = stepped(game);
    check(s.bombs == 1 && s.maxBombs == 2, "one bomb at the start, room for two");
    s = stepped(game, kBtnM);
    check(s.bombs == 1 && find(s, Thing::Blast) == nullptr, "holding M is not a press");
    s = stepped(game, kBtnM | kBtnL, kBtnM);
    check(s.bombs == 0 && find(s, Thing::Blast) != nullptr, "M sets the bomb off, also with L held");
    int steps = 0, front = 0, progress = -1;
    while (const Actor* blast = find(s, Thing::Blast)) {
        const Box box = blast->box;
        check(box.w == tune::kBlastW && box.h == tune::kShipMaxY - tune::kShipMinY && box.y == tune::kShipMinY, "a narrow high band");
        check(blast->action == Action::Fly && blast->progress > progress && box.x + box.w >= front, "runs to the right");
        if (steps == 0) expectEq(box.x + box.w, kShipFront, "starts at the ship");
        progress = blast->progress;
        front = box.x + box.w;
        ++steps;
        s = stepped(game, kBtnM, kBtnM);  // another press while it runs, without stock anyway
    }
    expectEq(steps, kBlastSteps, "steps of the wave");
    check(front == tune::kScreenW && progress == 255, "up to the right edge");
    s = stepped(game, kBtnM, kBtnM);
    check(find(s, Thing::Blast) == nullptr && s.bombs == 0, "nothing without stock");

    // two in stock: the second waits for the first wave to end
    SpaceShooter two = started(2);
    int step = 0;
    s = fetchUntil(two, step, stepsOf(tune::kExtraBombMs) + 250);
    expectEq(s.bombs, 2, "two in stock");
    s = stepped(two, kBtnM, kBtnM);
    expectEq(s.bombs, 1, "first one");
    for (int i = 1; i < kBlastSteps; ++i) s = stepped(two, kBtnM, kBtnM);
    check(s.bombs == 1 && find(s, Thing::Blast) != nullptr, "no second one while the wave runs");
    s = stepped(two);
    check(find(s, Thing::Blast) == nullptr, "over");
    s = stepped(two, kBtnM, kBtnM);
    check(s.bombs == 0 && find(s, Thing::Blast) != nullptr, "second one");
}

// Enemies and rocks burst, enemy shots vanish, extras stay.
void testBombClears() {
    int rocks = 0, shotsGone = 0, others = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        int step = 0;
        Stage s = fetchUntil(game, step, stepsOf(tune::kGunnerFromMs) + 100);
        const auto busy = [&] { return find(s, Thing::Rock) != nullptr && enemyShots(s) > 0; };
        while (!busy() && step < kBossSteps - 200) s = fetchUntil(game, step, step + 1);
        if (!busy()) continue;
        std::map<int, Thing> before;
        for (uint8_t i = 0; i < s.count; ++i) {
            const Actor& a = s.actors[i];
            if (isEnemy(a.thing) && a.action != Action::Burst && a.box.x < tune::kScreenW - 20) before[a.id] = a.thing;
        }
        shotsGone += enemyShots(s);
        std::set<int> burst;
        s = stepped(game, kBtnM, kBtnM);
        for (int i = 0; i < kBlastSteps; ++i) {
            for (uint8_t k = 0; k < s.count; ++k) {
                if (s.actors[k].action == Action::Burst) burst.insert(s.actors[k].id);
            }
            if (i + 1 < kBlastSteps) s = stepped(game);
        }
        for (const auto& [id, thing] : before) {
            check(burst.count(id) == 1, name + ": everything on the picture bursts");
            (thing == Thing::Rock ? rocks : others) += 1;
        }
        const Actor* blast = find(s, Thing::Blast);
        check(blast != nullptr && blast->progress == 255, name + ": end of the wave");
        expectEq(enemyShots(s), 0, name + ": no enemy shot left");
        for (uint8_t i = 0; i < s.count; ++i) {
            const Actor& a = s.actors[i];
            check(!isEnemy(a.thing) || a.action == Action::Burst || a.box.x + a.box.w >= tune::kScreenW, name + ": nothing left whole");
        }
    }
    check(rocks >= 30 && others >= 30 && shotsGone >= 30, "enough to clear: " + str(rocks) + " rocks, " + str(others) + " others");

    for (uint32_t seed = 1; seed <= 10; ++seed) {
        SpaceShooter game = started(seed);
        int step = 0;
        Stage s = fetchUntil(game, step, stepsOf(tune::kExtraShotMs));
        // keep away until the extra is near, then the wave runs over it
        for (int i = 0; i < 80; ++i) {
            const int away = extraOf(s)->box.y + tune::kExtraSize / 2 > (tune::kShipMinY + tune::kShipMaxY) / 2 ? tune::kShipMinY : kShipLowest;
            s = stepped(game, safeToward(game, away));
        }
        s = stepped(game, kBtnM, kBtnM);
        for (int i = 1; i < kBlastSteps; ++i) s = stepped(game);
        check(extraOf(s) != nullptr && extraOf(s)->action == Action::Fly, "seed " + str(seed) + ": the wave leaves the extra");
    }
}

// Pressed in the very step in which the ship would be hit, the bomb still saves it.
void testBombRescue() {
    int rescued = 0;
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        SpaceShooter game = started(seed);
        for (int step = 1; step <= kBossSteps; ++step) {
            SpaceShooter copy = game;
            copy.step(Input{0, 0});
            if (copy.outcome().hits == game.outcome().hits) {
                game.step(Input{0, 0});
                continue;
            }
            const uint8_t hits = game.outcome().hits;
            game.step(Input{kBtnM, kBtnM});
            expectEq(game.outcome().hits, hits, "seed " + str(seed) + ": saved at the last moment");
            ++rescued;
            break;
        }
    }
    expectEq(rescued, 200, "rounds with a rescue");
}

// A third of the energy per wave, once.
void testBombAtBoss() {
    for (uint32_t seed = 1; seed <= 15; ++seed) {
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        Stage s;
        for (int step = 1; step <= kBossSteps + 100; ++step) s = stepped(game, evader(game));
        check(find(s, Thing::Boss) != nullptr && s.bombs >= 1, name + ": at the boss with a bomb");
        int before = energy(s);
        s = stepped(game, kBtnM, kBtnM);
        int hitSteps = 0, strikes = 0, bombDrop = 0;
        bool hit = false;
        for (int i = 0; i < kBlastSteps + 20; ++i) {
            const bool now = find(s, Thing::Boss)->action == Action::Hit;
            const int drop = before - energy(s);
            if (now) ++hitSteps;
            if (now && !hit) {
                ++strikes;
                bombDrop = drop;
                expectEq(enemyShots(s), 0, name + ": its shots are gone");
            } else {
                check(drop >= 0 && drop <= 2, name + ": only own shots besides the wave: " + str(drop));
            }
            hit = now;
            before = energy(s);
            s = stepped(game, evader(game));
        }
        expectEq(strikes, 1, name + ": struck once");
        check(bombDrop >= tune::kBombDamage && bombDrop <= tune::kBombDamage + 2, name + ": a third of its energy: " + str(bombDrop));
        expectEq(hitSteps, tune::kBossHitMs / minigame::kStepMs, name + ": steps of the hit");
    }
}

// Entrance, range, nothing hurts it before it is all there.
void testBossArrives() {
    for (uint32_t seed = 1; seed <= 15; ++seed) {
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        Stage s;
        for (int step = 1; step < kBossSteps; ++step) s = stepped(game, evader(game));
        check(find(s, Thing::Boss) == nullptr && s.bossPercent == -1, name + ": no boss before 40 s");
        int last = tune::kScreenW + 1, top = 1000, bottom = 0, swallowed = 0;
        for (int step = kBossSteps; step < kBossSteps + stepsOf(8000); ++step) {
            // at its height, so the own shots reach it on the way in
            const Actor* there = find(s, Thing::Boss);
            const int wish = there != nullptr ? levelWith(there->box) : kMiddle;
            s = stepped(game, step < kBossSteps + stepsOf(tune::kBossEnterMs) ? safeToward(game, wish) : evader(game));
            const Actor* boss = find(s, Thing::Boss);
            if (boss == nullptr) {
                check(false, name + ": the boss stays");
                break;
            }
            const Box box = boss->box;
            if (step == kBossSteps) check(box.x == tune::kScreenW && s.bossPercent == -1, name + ": comes in from the right, no bar yet");
            check(box.w == tune::kBossW && box.h == tune::kBossH && box.x <= last, name + ": size, never back");
            last = box.x;
            if (step >= kBossSteps + stepsOf(tune::kBossEnterMs)) expectEq(box.x, tune::kBossX, name + ": stays at the right edge");
            if (box.x + box.w > tune::kScreenW) {
                expectEq(s.bossPercent, box.x < tune::kScreenW ? 100 : -1, name + ": unhurt while it comes in, the bar full");
                check(boss->action == Action::Fly, name + ": no salvo on the way in");
                for (uint8_t i = 0; i < s.shotCount; ++i) {
                    check(s.shots[i].kind != ShotKind::Own || !overlap(s.shots[i].box, box), name + ": it swallows the shots");
                }
                swallowed += box.x < tune::kScreenW - 20 ? 1 : 0;
            }
            top = std::min<int>(top, box.y);
            bottom = std::max<int>(bottom, box.y + box.h);
        }
        check(top >= tune::kShipMinY + tune::kBossBarRoom && top <= tune::kShipMinY + tune::kBossBarRoom + 4 && bottom <= tune::kShipMaxY &&
                  bottom >= tune::kShipMaxY - 4,
              name + ": flies up and down in the range: " + str(top) + " .. " + str(bottom));
        check(swallowed > 0 && s.bossPercent < 100, name + ": hurt once it is there");
    }
}

// Each salvo is announced, comes out as a whole and leaves exactly one place for the ship.
void testSalvos() {
    int salvos = 0, fewest = 100, smallest = 1000;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        Stage s;
        for (int step = 1; step < kBossSteps; ++step) s = stepped(game, evader(game));
        Action last = Action::Fly;
        int announced = 0, lastShot = 0, shots = 0, x = 0;
        bool waiting = false;
        for (int step = kBossSteps; step <= kRunSteps; ++step) {
            const int before = enemyShots(s);
            const uint8_t held = evader(game);
            s = stepped(game, held);
            const Actor* boss = find(s, Thing::Boss);
            if (boss == nullptr || boss->action == Action::Burst || boss->action == Action::Win) break;
            if (boss->action == Action::Announce) ++announced;
            if (boss->action == Action::Shoot && last != Action::Shoot) {
                check(announced * static_cast<int>(minigame::kStepMs) >= 300, name + ": announced for " + str(announced) + " steps");
                check(lastShot == 0 || step - lastShot >= stepsOf(tune::kSalvoMinMs), name + ": time between salvos");
                lastShot = step;
                announced = 0;
                shots = enemyShots(s) - before;
                x = boss->box.x - tune::kEnemyShotSize;
                waiting = true;
            }
            if (boss->action == Action::Hit) announced = 0;
            last = boss->action;
            if (!waiting) continue;
            // where the shots of this salvo are now (they share their place from left to right)
            std::vector<int> tops;
            for (uint8_t i = 0; i < s.shotCount; ++i) {
                if (s.shots[i].kind == ShotKind::Enemy && s.shots[i].box.x == x) tops.push_back(s.shots[i].box.y);
            }
            if (x <= kShipFront) {
                waiting = false;
                ++salvos;
                expectEq(static_cast<int>(tops.size()), shots, name + ": the salvo arrives as a whole");
                fewest = std::min(fewest, shots);
                // every height of the ship: unhurt ones have to lie together, in one gap
                std::sort(tops.begin(), tops.end());
                const auto hits = [&tops](int top) {
                    for (const int t : tops) {
                        const int both = std::min(top + tune::kShipH, t + tune::kEnemyShotSize) - std::max<int>(top, t);
                        if (both >= tune::kShotGrace) return true;
                    }
                    return false;
                };
                int places = 0;
                for (int top = tune::kShipMinY; top <= kShipLowest; ++top) {
                    if (!hits(top) && (top == tune::kShipMinY || hits(top - 1))) ++places;
                }
                expectEq(places, 1, name + ": one gap and no other place");
                // the free height of the gap between the shots (or a shot and the edge of the range)
                tops.push_back(tune::kShipMaxY);
                int from = tune::kShipMinY, room = 0;
                for (const int t : tops) {
                    room = std::max(room, t - from);
                    from = t + tune::kEnemyShotSize;
                }
                smallest = std::min(smallest, room);
            }
            x -= 2;
        }
    }
    check(salvos > 200 && fewest >= 6, "salvos seen: " + str(salvos) + ", fewest shots " + str(fewest));
    check(smallest >= tune::kShipH + 30, "smallest gap: " + str(smallest));
}

// Beaten: 100 % and over at once.
void testBossBeaten() {
    for (uint32_t seed = 1; seed <= 50; ++seed) {
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        Stage s;
        int step = 0;
        while (step < kRunSteps) {
            check(game.step(game.demoInput()), name + ": running");
            ++step;
            s = stageOf(game);
            const Actor* boss = find(s, Thing::Boss);
            if (boss != nullptr && boss->action == Action::Burst) break;
        }
        check(step < kRunSteps && ship(s).action == Action::Win, name + ": the ship wins");
        check(s.shotCount == 0 && s.bossPercent == -1 && extraOf(s) == nullptr && find(s, Thing::Blast) == nullptr, name + ": a calm picture");
        for (uint8_t i = 0; i < s.count; ++i) {
            check(!isEnemy(s.actors[i].thing) || s.actors[i].action == Action::Burst, name + ": the rest bursts too");
        }
        const Outcome o = game.outcome();
        expectEq(o.scorePercent, 100, name + ": score");
        expectEq(o.survivedMs, step * minigame::kStepMs, name + ": the real time");
        int pose = 1, progress = 0;
        while (game.step(Input{0, 0})) {
            s = stageOf(game);
            const Actor* boss = find(s, Thing::Boss);
            check(boss != nullptr && boss->action == Action::Burst && boss->progress >= progress, name + ": it bursts over the pose");
            progress = boss->progress;
            ++pose;
        }
        expectEq(pose, kPoseSteps, name + ": steps of the pose");
        expectEq(game.outcome().survivedMs, o.survivedMs, name + ": the pose does not count");
    }
}

// Not beaten when the time is up: 99 % and the boss leaves.
void testBossEscapes() {
    for (uint32_t seed = 1; seed <= 15; ++seed) {
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        Stage s;
        for (int step = 1; step <= kRunSteps; ++step) {
            check(game.step(Input{evader(game), 0}), name + ": running");
        }
        s = stageOf(game);
        check(ship(s).action == Action::Win && s.timePercent == 0 && s.bossPercent > 0, name + ": the time is up, the boss still there");
        expectEq(game.outcome().scorePercent, 99, name + ": 100 only with the boss beaten");
        expectEq(game.outcome().survivedMs, tune::kRunMs, name + ": survived");
        int last = find(s, Thing::Boss)->box.x, pose = 1;
        while (game.step(Input{0, 0})) {
            s = stageOf(game);
            const Actor* boss = find(s, Thing::Boss);
            check(boss != nullptr && boss->box.x > last && (boss->action == Action::Fly || boss->action == Action::Hit), name + ": it flies off");
            last = boss->box.x;
            ++pose;
        }
        check(last >= tune::kScreenW && stageOf(game).bossPercent == -1, name + ": gone, and its bar with it");
        expectEq(pose, kPoseSteps, name + ": steps of the pose");
    }
}

// Lost at the boss: the time counts, two stars.
void testDeathAtBoss() {
    for (uint32_t seed = 1; seed <= 15; ++seed) {
        const std::string name = "seed " + str(seed);
        SpaceShooter game = started(seed);
        Stage s;
        for (int step = 1; step < kBossSteps; ++step) s = stepped(game, evader(game));
        // into every shot
        for (int step = kBossSteps; step <= kRunSteps && ship(s).action != Action::Lose; ++step) {
            int wish = -1, nearest = 1000;
            for (uint8_t i = 0; i < s.shotCount; ++i) {
                const Box& box = s.shots[i].box;
                if (s.shots[i].kind != ShotKind::Enemy || box.x < kShipFront - 10 || box.x >= nearest) continue;
                nearest = box.x;
                wish = levelWith(box);
            }
            s = stepped(game, wish < 0 ? 0 : towards(ship(s).box.y, wish));
        }
        check(ship(s).action == Action::Lose && s.hearts == 0 && s.shotCount == 0, name + ": lost at the boss");
        const Outcome o = game.outcome();
        check(o.survivedMs > tune::kBossMs && o.scorePercent >= 66 && o.scorePercent < 100 && minigame::starsFor(o.scorePercent) == 2,
              name + ": two stars, score " + str(o.scorePercent));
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
    expectEq(s.stars(), 3, "three stars");
    const uint32_t expected = minigame::Session::kSplashMs + s.outcome().survivedMs + tune::kPoseMs + minigame::Session::kStarsMs;
    check(ms >= expected - 100 && ms <= expected + 400, "splash 3 s, run, pose 1.2 s, stars 3 s: took " + str(ms) + " ms");
}

// One round, frame by frame: limits, ids, action times, rocks only burst under a bomb, own shots are used up on what they meet.
void watchRound(uint32_t seed, const std::function<Input(const SpaceShooter&)>& play, int& burstFlyers) {
    const std::string name = "seed " + str(seed);
    SpaceShooter game = started(seed);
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
    int lastBlast = -100;
    bool beaten = false;
    for (int step = 1; step <= kRunSteps + kPoseSteps; ++step) {
        const bool running = game.step(play(game));
        const Stage s = stageOf(game);
        const std::string at = " at step " + str(step);
        expect(s.count >= 1 && s.count <= Stage::kMaxActors && s.shotCount <= Stage::kMaxShots, "limits" + at);
        expect(s.count >= 1 && s.actors[s.count - 1].thing == Thing::Ship, "the ship is there, on top" + at);
        expect(enemyShots(s) <= tune::kMaxEnemyShots, "enemy shots" + at);
        expect(s.shotCount - enemyShots(s) <= tune::kOwnShotPlaces, "own shots within their places" + at);
        expect(s.hearts <= tune::kHearts && s.bombs <= tune::kMaxBombs, "stock" + at);
        if (find(s, Thing::Blast) != nullptr) lastBlast = step;
        if (const Actor* boss = find(s, Thing::Boss)) beaten = beaten || boss->action == Action::Burst;
        std::set<int> now;
        int extras = 0, bosses = 0, blasts = 0;
        for (uint8_t i = 0; i < s.count; ++i) {
            const Actor& a = s.actors[i];
            extras += a.thing == Thing::ExtraShot || a.thing == Thing::ExtraBomb || a.thing == Thing::ExtraHeart ? 1 : 0;
            bosses += a.thing == Thing::Boss ? 1 : 0;
            blasts += a.thing == Thing::Blast ? 1 : 0;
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
            // a wave ends at most a step before its last burst is first seen
            expect(a.action != Action::Burst || a.thing != Thing::Rock || step - lastBlast <= 1 || beaten, "a rock bursts only under a bomb" + at);
            old.action = a.action;
            old.steps = 1;
        }
        expect(extras <= 1 && bosses <= 1 && blasts <= 1, "one extra, one boss, one wave" + at);
        for (uint8_t i = 0; i < s.count; ++i) {
            const Actor& a = s.actors[i];
            if (a.thing != Thing::Rock || a.action != Action::Fly) continue;
            for (uint8_t k = 0; k < s.shotCount; ++k) {
                expect(s.shots[k].kind != ShotKind::Own || !overlap(s.shots[k].box, a.box), "a rock swallows the shot" + at);
            }
        }
        if (!running) break;
    }
}

void testActionsAndLimits() {
    int burst = 0;
    for (uint32_t seed = 1; seed <= 150; ++seed) {
        Player player(seed <= 100 ? 0 : kLateSteps);
        watchRound(seed, [&player](const SpaceShooter& game) { return player.next(game); }, burst);
    }
    // without a press (lost early), and unhurt past the boss (it flies off), with a bomb now and then
    for (uint32_t seed = 151; seed <= 170; ++seed) watchRound(seed, [](const SpaceShooter&) { return Input{0, 0}; }, burst);
    for (uint32_t seed = 171; seed <= 180; ++seed) {
        int step = 0;
        watchRound(
            seed,
            [&step](const SpaceShooter& game) {
                const uint8_t bomb = ++step % 450 == 0 ? kBtnM : 0;
                return Input{static_cast<uint8_t>(evader(game) | bomb), bomb};
            },
            burst);
    }
    check(burst > 1000, "own shots destroy enemies: " + str(burst));
}

}  // namespace

void spaceShooterCases() {
    runCase("space shooter: same seed and inputs, same round", testDeterministic);
    runCase("space shooter: L up, R down, both stay, M moves nothing", testButtons);
    runCase("space shooter: fires on its own", testFire);
    runCase("space shooter: the automatic player beats the boss in 1000 rounds", [] { testAutomaticPlayer(0); });
    runCase("space shooter: the automatic player 100 ms late beats the boss in 1000 rounds", [] { testAutomaticPlayer(kLateSteps); });
    runCase("space shooter: doing nothing loses before 24 s", testDoingNothing);
    runCase("space shooter: schedule, rocks aim at the ship", testSchedule);
    runCase("space shooter: extras: times, effects, a heart only if one is missing, missed is gone", testExtras);
    runCase("space shooter: bomb: stock, press, wave", testBombButton);
    runCase("space shooter: bomb clears enemies, rocks and shots, leaves extras", testBombClears);
    runCase("space shooter: bomb saves at the last moment", testBombRescue);
    runCase("space shooter: bomb takes a third of the boss once", testBombAtBoss);
    runCase("space shooter: the boss arrives at 40 s, unhurt until it is all there", testBossArrives);
    runCase("space shooter: salvos are announced and leave one gap", testSalvos);
    runCase("space shooter: the boss beaten ends the round with 100 %", testBossBeaten);
    runCase("space shooter: the boss not beaten flies off, 99 %", testBossEscapes);
    runCase("space shooter: lost at the boss, two stars", testDeathAtBoss);
    runCase("space shooter: hits, protection, final pose", testHits);
    runCase("space shooter: limits, ids, action times, rocks", testActionsAndLimits);
    runCase("space shooter: a whole demo round through the session", testRealRound);
}

}  // namespace fwtest
