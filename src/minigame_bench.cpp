#include "src/minigame_bench.h"

#include <Log/Log.h>

#include "src/platform/platform.h"
#include "src/visu/visu.h"

namespace minigame_bench {

namespace {

constexpr uint32_t kStepMs = 20;
constexpr uint32_t kStepsPerSecond = 1000 / kStepMs;
constexpr int kStages = 3;

// Speed of the world: 2.8 px per step = 140 px/s.
constexpr uint32_t distanceAt(uint32_t step) { return step * 14 / 5; }

constexpr int kCentreX = 140;
constexpr int kLeftX = 60;
constexpr uint32_t kBrakeCycle = 300;  // steps (6 s): brakes from kBrakeFrom, then comes back
constexpr uint32_t kBrakeFrom = 100;
constexpr uint32_t kBrakeSteps = 70;
constexpr uint32_t kJumpSteps = 30;    // 0.6 s
constexpr int kJumpHeight = 62;
constexpr uint32_t kObstaclePeriod = 360;  // px between two low (and two high) obstacles; the high ones come half way between
constexpr uint32_t kFallPeriod = 150;      // steps (3 s)
constexpr uint32_t kFallSteps = 115;
constexpr uint32_t kBlinkSteps = 60;       // blinking after the (pretended) hit in the middle of a stage

constexpr int kLowW = 24, kLowH = 28;
constexpr int kHighW = 36, kHighH = 24;
constexpr int kHighBottom = visu::kMinigameGroundY - 30;  // the ducked figure (24 px) passes below
constexpr int kRockW = 22, kRockH = 22;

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
    // scene
    int runnerX = kCentreX;
    uint32_t jumpStep = 0;    // 0: on the ground
    visu::MinigameView view = {};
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

int lowX(uint32_t dist) { return 280 - static_cast<int>(dist % kObstaclePeriod); }
int highX(uint32_t dist) { return 280 - static_cast<int>((dist + kObstaclePeriod / 2) % kObstaclePeriod); }

void addObject(visu::MinigameObjectKind kind, int x, int y, int w, int h) {
    visu::MinigameObject& o = g.view.objects[g.view.objectCount++];
    o = {kind, static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(w), static_cast<int16_t>(h)};
}

// Advances the scene to step g.step (called once per step, in order).
void advanceScene() {
    const uint32_t dist = distanceAt(g.step);
    const uint32_t cycle = g.step % kBrakeCycle;
    if (cycle >= kBrakeFrom && cycle < kBrakeFrom + kBrakeSteps) {
        g.runnerX = g.runnerX > kLeftX + 2 ? g.runnerX - 2 : kLeftX;
    } else if (g.runnerX < kCentreX) {
        g.runnerX = g.runnerX + 1 < kCentreX ? g.runnerX + 1 : kCentreX;
    }

    const int low = lowX(dist);
    const int high = highX(dist);
    // The figure jumps over the low and ducks under the high obstacles (no hits are counted).
    if (g.jumpStep > 0) {
        g.jumpStep = g.jumpStep < kJumpSteps ? g.jumpStep + 1 : 0;
    } else if (low > g.runnerX && low < g.runnerX + 40) {
        g.jumpStep = 1;
    }
    const bool duck = g.jumpStep == 0 && high < g.runnerX + 50 && high + kHighW > g.runnerX - 22;
    const int lift = static_cast<int>(4u * kJumpHeight * g.jumpStep * (kJumpSteps - g.jumpStep) / (kJumpSteps * kJumpSteps));

    visu::MinigameView& v = g.view;
    v.runnerX = static_cast<int16_t>(g.runnerX);
    v.runnerFootY = static_cast<int16_t>(visu::kMinigameGroundY - (g.jumpStep > 0 ? lift : 0));
    v.pose = g.jumpStep > 0 ? visu::RunnerPose::Jump : (duck ? visu::RunnerPose::Duck : visu::RunnerPose::Run);

    const uint32_t hitAt = g.stageSteps / 2;
    v.maxHearts = visu::kMaxMinigameHearts;
    v.hearts = g.step < hitAt ? 2 : 1;
    v.runnerVisible = g.step < hitAt || g.step >= hitAt + kBlinkSteps || ((g.step - hitAt) / 6) % 2 == 1;

    v.objectCount = 0;
    addObject(visu::MinigameObjectKind::Low, low, visu::kMinigameGroundY - kLowH, kLowW, kLowH);
    addObject(visu::MinigameObjectKind::High, high, kHighBottom - kHighH, kHighW, kHighH);
    const uint32_t fall = g.step % kFallPeriod;
    if (fall < kFallSteps) {
        const int centre = (g.step / kFallPeriod) % 2 == 0 ? kCentreX + 6 : 90;
        const int y = -kRockH + static_cast<int>(fall * visu::kMinigameGroundY / kFallSteps);
        const int grow = static_cast<int>(fall * 7 / kFallSteps) * 4;  // in steps of 4 px: fewer redraws
        const int w = 12 + grow;
        addObject(visu::MinigameObjectKind::Shadow, centre - w / 2, visu::kMinigameGroundY, w, 6);
        addObject(visu::MinigameObjectKind::Falling, centre - kRockW / 2, y, kRockW, kRockH);
    }

    v.groundScroll = dist;
    v.timeLeftPercent = static_cast<uint8_t>(g.step >= g.stageSteps ? 0 : 100 - g.step * 100 / g.stageSteps);
    v.detail = static_cast<uint8_t>(g.stage);
}

void startStage(int stage, uint64_t nowUs) {
    g.stage = stage;
    g.step = 0;
    g.stageStartUs = nowUs;
    g.stepUs = nowUs;
    g.runnerX = kCentreX;
    g.jumpStep = 0;
    g.frames = 0;
    g.sumUs = 0;
    g.maxUs = 0;
    for (uint16_t& bin : g.bins) bin = 0;
    visu::drawTotals(g.rects0, g.pixels0);
    advanceScene();
}

void sampleHeap() {
    const uint32_t heap = platform::freeHeap();
    if (heap < g.minHeap) g.minHeap = heap;
}

void drawFrame(uint64_t nowUs) {
    const uint32_t dtMs = static_cast<uint32_t>((nowUs - g.frameUs) / 1000);
    g.frameUs += static_cast<uint64_t>(dtMs) * 1000;
    const uint64_t c0 = platform::cpuUs();
    visu::showMinigame(g.view);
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
    Log::info << "minigame bench: detail=" << g.stage << " frames=" << static_cast<unsigned long>(g.frames) << " ms=" << static_cast<unsigned long>(ms)
              << " fps_x10=" << static_cast<unsigned long>(ms > 0 ? g.frames * 10000u / ms : 0)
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
        advanceScene();
        moved = true;
    }
    if (moved) drawFrame(now);
    return true;
}

}  // namespace minigame_bench
