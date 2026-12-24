#include "src/minigame_bench.h"

#include <Log/Log.h>

#include "src/core/minigame/stage.h"
#include "src/platform/platform.h"
#include "src/visu/visu.h"

namespace minigame_bench {

namespace {

using minigame::Action;
using minigame::Actor;
using minigame::Backdrop;
using minigame::Box;
using minigame::Thing;

constexpr uint32_t kStepMs = 20;
constexpr uint32_t kStepsPerSecond = 1000 / kStepMs;

// The loads: backdrop and number of things next to the runner (a set of three: crate, bird, stone).
struct Load {
    Backdrop backdrop;
    uint8_t things;
};
constexpr Load kLoads[] = {{Backdrop::Meadow, 3}, {Backdrop::Meadow, 6}, {Backdrop::None, 3}, {Backdrop::None, 6}};
constexpr int kStages = static_cast<int>(sizeof(kLoads) / sizeof(kLoads[0]));
constexpr int kKinds = 3;

// Speed of the world: 4 px per step = 200 px/s (the top speed of the game).
constexpr uint32_t distanceAt(uint32_t step) { return step * 4; }

constexpr int kGroundY = 192;
constexpr int kCentreX = 140;
constexpr int kLeftX = 60;
constexpr uint32_t kBrakeCycle = 150;  // steps (3 s): brakes from kBrakeFrom, then comes back
constexpr uint32_t kBrakeFrom = 60;
constexpr uint32_t kBrakeSteps = 35;
constexpr uint32_t kJumpMs = 750;
constexpr uint32_t kJumpHeight = 74;
constexpr uint32_t kLandSteps = 6;
constexpr uint32_t kHitSteps = 20;     // the (pretended) hit in the middle of a stage ...
constexpr uint32_t kBlinkSteps = 60;   // ... and how long the runner blinks after it

constexpr int kRunnerW = 28, kRunnerH = 48;
constexpr int kDuckW = 40, kDuckH = 24;
constexpr int kCrateW = 24, kCrateH = 28;
constexpr int kBirdW = 36, kBirdH = 24;
constexpr int kBirdBottom = kGroundY - 30;  // the ducked figure passes below
constexpr int kStoneSize = 22;

// Crates and birds come from the right edge and are back there kWrapPx later; per set its own phase.
constexpr uint32_t kWrapPx = 320;
constexpr uint32_t kCratePhase[2] = {100, 260};
constexpr uint32_t kBirdPhase[2] = {240, 80};
// A stone is announced, falls and shatters; then the next one starts.
constexpr uint32_t kAnnounceSteps = 40;
constexpr uint32_t kFallSteps = 70;
constexpr uint32_t kShatterSteps = 25;
constexpr uint32_t kStoneCycle = kAnnounceSteps + kFallSteps + kShatterSteps;
constexpr uint32_t kStoneOffset[2] = {0, 67};
constexpr int16_t kLandingX[2][2] = {{146, 90}, {210, 50}};  // centre, alternating from stone to stone

// Ids: the runner is 0, the things 1..6 by their place; the generation (next thing at the same place) in the bits above.
constexpr uint8_t kRunnerId = 0;
constexpr uint8_t thingId(int set, int kind, uint32_t generation) { return static_cast<uint8_t>(1 + set * kKinds + kind + 8 * (generation % 32)); }

constexpr int kBins = 150;  // histogram of the frame times in ms, the last bin takes all longer ones

struct State {
    bool active = false;
    bool begun = false;
    uint32_t stageSteps = 0;  // length of a stage
    int stage = 0;
    uint32_t step = 0;        // steps of the current stage
    uint64_t stageStartUs = 0;
    uint64_t stepUs = 0;      // time up to which the scene was advanced
    uint64_t frameUs = 0;     // time of the last frame
    // runner
    int runnerX = kCentreX;
    uint32_t jumpStep = 0;    // 0: not jumping
    uint32_t landStep = 0;    // 0: not landing
    // figures of the current stage
    uint32_t frames = 0;
    uint64_t sumUs = 0;
    uint32_t maxUs = 0;
    uint32_t rects0 = 0;
    uint32_t pixels0 = 0;
    uint16_t bins[kBins] = {};
    uint32_t minHeap = 0;
};

State g;

int sets() { return kLoads[g.stage].things / kKinds; }

// Distance a thing of a moving place has covered, and its left edge.
uint32_t travelled(uint32_t phase) { return distanceAt(g.step) + phase; }
int movingX(uint32_t phase) { return 280 - static_cast<int>(travelled(phase) % kWrapPx); }

bool braking() {
    const uint32_t cycle = g.step % kBrakeCycle;
    return cycle >= kBrakeFrom && cycle < kBrakeFrom + kBrakeSteps;
}

// Advances the runner to step g.step (called once per step, in order); everything else follows from the step alone.
void advanceRunner() {
    if (braking()) {
        g.runnerX = g.runnerX > kLeftX + 2 ? g.runnerX - 2 : kLeftX;
    } else if (g.runnerX < kCentreX) {
        g.runnerX = g.runnerX + 2 < kCentreX ? g.runnerX + 2 : kCentreX;
    }

    if (g.jumpStep > 0) {
        if (++g.jumpStep * kStepMs >= kJumpMs) {
            g.jumpStep = 0;
            g.landStep = 1;
        }
        return;
    }
    if (g.landStep > 0 && ++g.landStep > kLandSteps) g.landStep = 0;
    // Jumps so that the middle of the jump is about above a crate.
    for (int set = 0; set < sets(); ++set) {
        const int ahead = movingX(kCratePhase[set]) + kCrateW / 2 - g.runnerX;
        if (ahead > 70 && ahead <= 80) {
            g.jumpStep = 1;
            g.landStep = 0;
        }
    }
}

bool birdAbove() {
    for (int set = 0; set < sets(); ++set) {
        const int x = movingX(kBirdPhase[set]);
        if (x < g.runnerX + 50 && x + kBirdW > g.runnerX - 20) return true;
    }
    return false;
}

Box box(int x, int y, int w, int h) {
    return Box{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(w), static_cast<int16_t>(h)};
}

Actor runner() {
    const uint32_t hitAt = g.stageSteps / 2;
    Action action = Action::Run;
    uint32_t progress = 0;
    int lift = 0;
    if (g.jumpStep > 0) {
        const uint32_t t = g.jumpStep * kStepMs;
        lift = static_cast<int>(4 * kJumpHeight * t * (kJumpMs - t) / (kJumpMs * kJumpMs));
    }
    if (g.step >= hitAt && g.step < hitAt + kHitSteps) {
        action = Action::Hit;
    } else if (g.jumpStep > 0) {
        action = Action::Jump;
        progress = g.jumpStep * kStepMs * 255 / kJumpMs;
    } else if (g.landStep > 0) {
        action = Action::Land;
        progress = (g.landStep - 1) * 255 / kLandSteps;
    } else if (braking()) {
        action = Action::Brake;
    } else if (g.runnerX < kCentreX) {
        action = Action::CatchUp;
    } else if (birdAbove()) {
        action = Action::Duck;
    }
    const int w = action == Action::Duck ? kDuckW : kRunnerW;
    const int h = action == Action::Duck ? kDuckH : kRunnerH;
    const bool blinking = g.step >= hitAt && g.step < hitAt + kBlinkSteps;
    return Actor{kRunnerId,
                 Thing::Runner,
                 action,
                 static_cast<uint8_t>(progress),
                 static_cast<uint8_t>(blinking ? minigame::kInvulnerable : 0),
                 box(g.runnerX - w / 2, kGroundY - lift - h, w, h)};
}

Actor crate(int set) {
    return Actor{thingId(set, 0, travelled(kCratePhase[set]) / kWrapPx), Thing::Crate, Action::Idle, 0, 0,
                 box(movingX(kCratePhase[set]), kGroundY - kCrateH, kCrateW, kCrateH)};
}

Actor bird(int set) {
    return Actor{thingId(set, 1, travelled(kBirdPhase[set]) / kWrapPx), Thing::Bird, Action::Fly, 0, 0,
                 box(movingX(kBirdPhase[set]), kBirdBottom - kBirdH, kBirdW, kBirdH)};
}

Actor stone(int set) {
    const uint32_t t = g.step + kStoneOffset[set];
    const uint32_t generation = t / kStoneCycle;
    uint32_t p = t % kStoneCycle;
    const int x = kLandingX[set][generation % 2] - kStoneSize / 2;
    const uint8_t id = thingId(set, 2, generation);
    const Box landing = box(x, kGroundY - kStoneSize, kStoneSize, kStoneSize);
    if (p < kAnnounceSteps) {
        return Actor{id, Thing::Stone, Action::Announce, static_cast<uint8_t>(p * 255 / kAnnounceSteps), 0, landing};
    }
    p -= kAnnounceSteps;
    if (p < kFallSteps) {
        const int y = -kStoneSize + static_cast<int>(p * kGroundY / kFallSteps);
        return Actor{id, Thing::Stone, Action::Fall, static_cast<uint8_t>(p * 255 / kFallSteps), 0, box(x, y, kStoneSize, kStoneSize)};
    }
    p -= kFallSteps;
    return Actor{id, Thing::Stone, Action::Shatter, static_cast<uint8_t>(p * 255 / kShatterSteps), 0, landing};
}

// The stage of step g.step: the things in drawing order, the runner on top.
void describe(minigame::Stage& stage) {
    stage.clear();
    stage.backdrop = kLoads[g.stage].backdrop;
    stage.scroll = distanceAt(g.step);
    stage.groundY = kGroundY;
    stage.maxHearts = 2;
    stage.hearts = g.step < g.stageSteps / 2 ? 2 : 1;
    stage.timePercent = static_cast<int8_t>(g.step >= g.stageSteps ? 0 : 100 - g.step * 100 / g.stageSteps);
    for (int set = 0; set < sets(); ++set) {
        stage.add(crate(set));
        stage.add(bird(set));
        stage.add(stone(set));
    }
    stage.add(runner());
}

void startStage(int stage, uint64_t nowUs) {
    g.stage = stage;
    g.step = 0;
    g.stageStartUs = nowUs;
    g.stepUs = nowUs;
    g.runnerX = kCentreX;
    g.jumpStep = 0;
    g.landStep = 0;
    g.frames = 0;
    g.sumUs = 0;
    g.maxUs = 0;
    for (uint16_t& bin : g.bins) bin = 0;
    visu::drawTotals(g.rects0, g.pixels0);
}

void sampleHeap() {
    const uint32_t heap = platform::freeHeap();
    if (heap < g.minHeap) g.minHeap = heap;
}

void drawFrame(uint64_t nowUs) {
    const uint32_t dtMs = static_cast<uint32_t>((nowUs - g.frameUs) / 1000);
    g.frameUs += static_cast<uint64_t>(dtMs) * 1000;
    minigame::Stage stage;
    describe(stage);
    const uint64_t c0 = platform::cpuUs();
    visu::showStage(stage);
    visu::tick(dtMs);
    const uint32_t us = static_cast<uint32_t>(platform::cpuUs() - c0);
    ++g.frames;
    g.sumUs += us;
    if (us > g.maxUs) g.maxUs = us;
    const uint32_t ms = us / 1000;
    ++g.bins[ms < kBins ? ms : kBins - 1];
    sampleHeap();
}

// Upper edge of the bin in which the 95th percentile lies, at most the longest frame.
uint32_t percentile95() {
    const uint32_t target = (g.frames * 95 + 99) / 100;
    uint32_t seen = 0;
    for (int i = 0; i < kBins - 1; ++i) {
        seen += g.bins[i];
        if (seen >= target) {
            const uint32_t edge = static_cast<uint32_t>(i + 1) * 1000;
            return edge < g.maxUs ? edge : g.maxUs;
        }
    }
    return g.maxUs;
}

void logStage(uint64_t nowUs) {
    const uint32_t ms = static_cast<uint32_t>((nowUs - g.stageStartUs) / 1000);
    uint32_t rects = 0;
    uint32_t pixels = 0;
    visu::drawTotals(rects, pixels);
    rects -= g.rects0;
    pixels -= g.pixels0;
    const uint32_t n = g.frames > 0 ? g.frames : 1;
    const char* backdrop = minigame::nameOf(kLoads[g.stage].backdrop);
    Log::info << "minigame bench: backdrop=" << (backdrop != nullptr ? backdrop : "none")
              << " things=" << static_cast<unsigned long>(kLoads[g.stage].things) << " frames=" << static_cast<unsigned long>(g.frames)
              << " ms=" << static_cast<unsigned long>(ms) << " fps_x10=" << static_cast<unsigned long>(ms > 0 ? g.frames * 10000u / ms : 0)
              << " avg_us=" << static_cast<unsigned long>(g.sumUs / n) << " p95_us=" << static_cast<unsigned long>(percentile95())
              << " max_us=" << static_cast<unsigned long>(g.maxUs) << " rects_per_frame_x10=" << static_cast<unsigned long>(rects * 10u / n)
              << " pixels_per_frame=" << static_cast<unsigned long>(pixels / n) << Log::endd;
}

}  // namespace

void request(uint32_t secondsPerStage) {
    g.stageSteps = secondsPerStage * kStepsPerSecond;
    g.begun = false;
    g.active = true;
}

bool active() { return g.active; }

bool step() {
    if (!g.active) return false;
    const uint64_t now = platform::nowUs();
    if (!g.begun) {
        g.begun = true;
        g.minHeap = platform::freeHeap();
        g.frameUs = now;
        Log::info << "minigame bench: start seconds=" << static_cast<unsigned long>(g.stageSteps / kStepsPerSecond) << Log::endd;
        startStage(0, now);
        drawFrame(now);
        return true;
    }
    if (now - g.stageStartUs >= static_cast<uint64_t>(g.stageSteps) * kStepMs * 1000) {
        logStage(now);
        if (g.stage + 1 >= kStages) {
            g.active = false;
            Log::info << "minigame bench: done min_heap=" << static_cast<unsigned long>(g.minHeap) << Log::endd;
            return false;
        }
        startStage(g.stage + 1, platform::nowUs());  // the time of the log line is not part of the next stage
        drawFrame(platform::nowUs());
        return true;
    }
    bool moved = false;
    while (now - g.stepUs >= kStepMs * 1000) {  // catch up the steps of a slow frame
        g.stepUs += kStepMs * 1000;
        ++g.step;
        advanceRunner();
        moved = true;
    }
    if (moved) drawFrame(now);
    return true;
}

}  // namespace minigame_bench
