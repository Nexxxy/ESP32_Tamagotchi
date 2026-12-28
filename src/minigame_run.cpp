#include "src/minigame_run.h"

#include <string.h>

#include <Log/Log.h>

#include "src/core/minigame/session.h"
#include "src/core/minigame/stage.h"
#include "src/hal/buttons.h"
#include "src/platform/platform.h"
#include "src/visu/visu.h"

namespace minigame_run {

namespace {

using minigame::Phase;

constexpr uint32_t kMinRateMs = 1000;  // no frame rate from a shorter play phase

unsigned long ul(uint64_t v) { return static_cast<unsigned long>(v); }

struct State {
    minigame::Session session;
    const minigame::Entry* entry = nullptr;
    uint32_t seed = 0;
    Mode mode = Mode::Run;
    Result last;
    bool active = false;
    bool begun = false;
    bool stopRequested = false;
    uint8_t hits = 0;
    uint64_t tickUs = 0;       // time up to which visu has been advanced
    uint64_t dueUs = 0;        // splash and stars: when visu wants the next tick
    uint64_t playStartUs = 0;  // 0: the play phase has not begun
    uint64_t playEndUs = 0;    // 0: it has not ended
    uint32_t frames = 0;
    uint64_t sumUs = 0;
    uint32_t maxUs = 0;
    uint32_t minHeap = 0;
};

State g;

void sampleHeap() {
    const uint32_t heap = platform::freeHeap();
    if (heap < g.minHeap) g.minHeap = heap;
}

const char* modeName(Mode mode) {
    switch (mode) {
        case Mode::Run: return "run";
        case Mode::Demo: return "demo";
        case Mode::Play: return "play";
    }
    return "?";
}

uint32_t elapsedMs(uint64_t nowUs) {
    const uint32_t dtMs = static_cast<uint32_t>((nowUs - g.tickUs) / 1000);
    g.tickUs += static_cast<uint64_t>(dtMs) * 1000;  // keep the sub-millisecond rest
    return dtMs;
}

// Splash and stars: visu says when the picture changes next.
void tickStill(uint64_t nowUs) {
    visu::tick(elapsedMs(nowUs));
    g.dueUs = nowUs + static_cast<uint64_t>(visu::nextTickMs()) * 1000;
    sampleHeap();
}

void drawStage(uint64_t nowUs) {
    minigame::Stage stage;
    g.session.describe(stage);
    const uint32_t dtMs = elapsedMs(nowUs);
    const uint64_t c0 = platform::cpuUs();
    visu::showStage(stage);
    visu::tick(dtMs);
    const uint32_t us = static_cast<uint32_t>(platform::cpuUs() - c0);
    ++g.frames;
    g.sumUs += us;
    if (us > g.maxUs) g.maxUs = us;
    sampleHeap();
}

void logHits() {
    const uint8_t hits = g.session.outcome().hits;
    if (hits == g.hits) return;
    g.hits = hits;
    Log::debug << "minigame: hit hits=" << static_cast<unsigned>(hits) << Log::endd;
}

void logResult() {
    const minigame::Outcome o = g.session.outcome();
    Log::info << "minigame: result game=" << g.entry->id << " seed=" << ul(g.seed) << " score=" << static_cast<unsigned>(o.scorePercent)
              << " survived_ms=" << ul(o.survivedMs) << " hits=" << static_cast<unsigned>(o.hits)
              << " stars=" << static_cast<unsigned>(g.session.stars()) << Log::endd;
}

void finish(const char* reason) {
    const uint64_t endUs = g.playEndUs != 0 ? g.playEndUs : platform::nowUs();
    const uint32_t playMs = g.playStartUs != 0 ? static_cast<uint32_t>((endUs - g.playStartUs) / 1000) : 0;
    const uint32_t frames = g.playStartUs != 0 ? g.frames : 0;
    g.last.mode = g.mode;
    g.last.done = strcmp(reason, "done") == 0;
    g.last.score = g.last.done ? g.session.outcome().scorePercent : 0;  // before stop(): the outcome is gone then
    g.session.stop();
    buttons::endFast();
    g.active = false;
    Log::info << "minigame: end reason=" << reason << " frames=" << ul(frames)
              << " fps_x10=" << ul(playMs >= kMinRateMs ? static_cast<uint64_t>(frames) * 10000 / playMs : 0)
              << " avg_us=" << ul(frames > 0 ? g.sumUs / frames : 0) << " max_us=" << ul(g.maxUs) << " min_heap=" << ul(g.minHeap) << Log::endd;
}

bool begin(uint64_t nowUs) {
    g.begun = true;
    g.hits = 0;
    g.tickUs = nowUs;
    g.dueUs = nowUs;
    g.playStartUs = 0;
    g.playEndUs = 0;
    g.frames = 0;
    g.sumUs = 0;
    g.maxUs = 0;
    g.minHeap = platform::freeHeap();
    if (!g.session.start(*g.entry, g.seed, g.mode == Mode::Demo, nowUs)) {
        Log::error << "minigame: game=" << g.entry->id << " cannot be created" << Log::endd;
        g.last = Result{};
        g.last.mode = g.mode;
        g.active = false;
        return false;
    }
    buttons::beginFast();
    Log::info << "minigame: start game=" << g.entry->id << " seed=" << ul(g.seed) << " mode=" << modeName(g.mode) << Log::endd;
    visu::showSplash(g.entry->splash);
    tickStill(nowUs);
    return true;
}

// What a change of the phase brings; false: the round is over.
bool enterPhase(Phase before, Phase phase, uint64_t nowUs) {
    if (before == Phase::Splash && phase != Phase::Splash) {
        g.playStartUs = nowUs;
        Log::info << "minigame: play" << Log::endd;
    }
    if ((before == Phase::Splash || before == Phase::Play) && (phase == Phase::Stars || phase == Phase::Done)) {
        g.playEndUs = nowUs;
        logResult();
        visu::showStars(g.session.stars());
        g.dueUs = nowUs;
    }
    if (phase == Phase::Done) {
        finish("done");
        return false;
    }
    return true;
}

}  // namespace

void request(const minigame::Entry& entry, uint32_t seed, Mode mode) {
    g.entry = &entry;
    g.seed = seed;
    g.mode = mode;
    g.begun = false;
    g.stopRequested = false;
    g.active = true;
}

bool active() { return g.active; }

Result lastResult() { return g.last; }

void stop() {
    if (g.active) g.stopRequested = true;
}

void setBoxes(bool on) {
    visu::setStageBoxes(on);
    g.dueUs = 0;
}

bool step() {
    if (!g.active) return false;
    const uint64_t now = platform::nowUs();
    if (!g.begun) {
        if (!begin(now)) return false;
        if (!g.stopRequested) return true;
    }
    if (g.stopRequested) {
        finish("stop");
        return false;
    }
    const Phase before = g.session.phase();
    const buttons::FastState keys = buttons::takeFast();
    const bool moved = g.session.advance(now, keys.held, keys.pressed);
    const Phase phase = g.session.phase();
    if (phase == Phase::Play || phase == Phase::Stars) logHits();
    if (phase != before && !enterPhase(before, phase, now)) return false;
    if (phase == Phase::Play) {
        if (moved) drawStage(now);
    } else if (now >= g.dueUs) {
        tickStill(now);
    }
    return true;
}

}  // namespace minigame_run
