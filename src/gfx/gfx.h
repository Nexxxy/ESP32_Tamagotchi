// Graphics engine: a scene is an ordered list of draw commands; the engine renders it in
// horizontal strips into a PixelSink. Platform neutral (no Arduino/IDF, no heap).
//
//   engine.clear(Color::Black);
//   engine.beginScene();
//   engine.sprite({{0, 80},    SpriteId::ROOM_LAMP_ON});
//   engine.anim  ({{100, 100}, SpriteId::CAT_BABY_SLEEPING});
//   engine.endScene();            // full redraw; animation phases start at 1 now
//
// Later elements overwrite earlier pixels (no alpha). Color::None skips that part. Time comes
// from an injected source (microseconds), like the scheduler.
//
// Animations (partial redraw): after endScene() the engine shows phase 1 of every animation.
// tick(nowUs) redraws only the screen rectangles of the animations whose phase changed since
// the last tick (see tick()); nextDueUs() tells when the next change is due. Two ways to
// drive it:
//   - polling: call tick(now) when now >= nextDueUs();
//   - scheduler: attach(&scheduler) once; the engine then owns one timer (name "gfx") that
//     it arms for the next phase change and re-arms after every endScene()/tick().
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/core/sched/sched.h"
#include "src/gfx/palette.h"
#include "src/gfx/raster.h"
#include "src/gfx/scene.h"
#include "src/gfx/screen.h"
#include "src/gfx/sink.h"
#include "src/gfx/types.h"

namespace gfx {

class Engine {
public:
    using TimeSource = uint64_t (*)();  // microseconds, monotonic

    // Counters of the partial redraw; the app reads them (e.g. once per second) and resets.
    struct Stats {
        uint32_t ticks = 0;           // tick() calls
        uint32_t renderedTicks = 0;   // ticks that drew something (partial or full)
        uint32_t fullRedraws = 0;     // ticks that fell back to a full redraw (> kMaxRects)
        uint32_t sceneRedraws = 0;    // full redraws by endScene()
        uint32_t rects = 0;           // partial rectangles drawn by ticks (after merging)
        uint64_t pixels = 0;          // area drawn by ticks and endScene(), in pixels
        uint32_t lastTickUs = 0;      // duration of the last tick (render part)
        uint32_t maxTickUs = 0;       // longest tick (render part)
        uint64_t totalTickUs = 0;     // sum of all tick durations
        uint64_t lastTickAtUs = 0;    // nowUs the last tick was called with
    };

    // More merged rectangles than this in one tick: a full redraw instead.
    static constexpr int kMaxRects = 8;

    Engine(PixelSink& sink, TimeSource now) : sink_(sink), now_(now) {}
    ~Engine();
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    // Hands the engine a scheduler (nullptr detaches; cancels the engine's timer). From then
    // on the engine keeps exactly one one-shot timer ("gfx", wakes) armed to the next phase
    // change (milliseconds, rounded up, at least 1) and cancels it when no animation is due;
    // the timer callback calls tick(now). The scheduler must use the same clock as the
    // engine's time source and must outlive the engine (or be detached first).
    void attach(sched::Scheduler* scheduler);

    // Sets the background color and discards the current scene. Nothing is sent to the
    // sink here; the screen is filled by the full redraw at endScene().
    void clear(Color background);

    // Starts defining a new scene (discards the current one, keeps the background).
    void beginScene();

    void sprite(const Sprite2d& s);
    void anim(const Anim2d& a);
    void box(const Box2d& b);
    void text(const Text2d& t);
    void bar(const Bar2d& b);

    // Scene complete: remembers the start time (animations show phase 1 now, all shown
    // phases are reset) and redraws the whole screen into the sink.
    void endScene();

    // Partial redraw for time nowUs (same clock as the time source; call with a
    // non-decreasing time). For every animation whose phase at nowUs differs from the phase
    // shown so far, its rectangle (clipped to the screen) is collected; rectangles that
    // overlap or touch are merged into their bounding box; if more than kMaxRects remain the
    // whole screen is redrawn instead. Each rectangle is drawn with ALL scene elements that
    // intersect it, in scene order (an element above an animation stays on top). Nothing
    // changed: nothing is sent. Does nothing outside a finished scene. Re-arms the timer.
    void tick(uint64_t nowUs);

    // Absolute time (time source clock) of the earliest next phase change of any visible
    // animation, counted from the last endScene()/tick(); gfx::kNever if there is none (no
    // animation, only static sprites, or no finished scene). May lie in the past if a tick
    // is overdue. Phase changes lie on the grid scene start + ceil(index * 1e6 / fps).
    uint64_t nextDueUs() const;

    const Stats& stats() const { return stats_; }
    void resetStats() { stats_ = Stats(); }

    // Full redraw of the current scene as it looks nowUs (same clock as the time source).
    // For previews and tests; does not change the scene start or the shown phases.
    void renderFull(uint64_t nowUs);

    const Scene& scene() const { return scene_; }
    uint64_t sceneStartUs() const { return sceneStartUs_; }

    // Overflow/misuse errors of the current scene (see Scene) and since construction.
    uint32_t sceneErrors() const { return scene_.errors(); }
    uint32_t totalErrors() const { return pastErrors_ + scene_.errors(); }

private:
    void renderRect(int x, int y, int w, int h, uint64_t nowUs);
    bool defining();  // false (and an error) if called outside beginScene()/endScene()
    void rearm();     // arms/cancels the scheduler timer for nextDueUs()
    static void onTimer(void* self);

    PixelSink& sink_;
    TimeSource now_;
    Scene scene_;
    Color background_ = Color::Black;
    bool defining_ = false;
    bool ready_ = false;           // a finished scene is on screen (endScene() ran)
    uint64_t sceneStartUs_ = 0;
    uint64_t shownAtUs_ = 0;       // time of the last endScene()/tick(): what is on screen
    uint8_t shown_[kMaxElements] = {};  // shown phase per scene element (animations only)
    Stats stats_;
    sched::Scheduler* sched_ = nullptr;
    sched::Handle timer_ = sched::kInvalidHandle;
    uint32_t pastErrors_ = 0;  // errors of discarded scenes
    uint8_t strip_[kStripPixels];
};

}  // namespace gfx
