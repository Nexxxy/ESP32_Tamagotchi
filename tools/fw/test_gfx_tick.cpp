// Tests of the partial redraw of the graphics engine (src/gfx): tick(), nextDueUs(), the
// merging of rectangles, the full-redraw fallback, the counters and the scheduler timer. A
// fake clock drives everything; the memory sink shows what was sent.
//
// Sprites used (src/gfx/sprites.def): CAT_BABY_IDLE 96 x 96, 2 phases; CAT_BABY_EVOLVING
// 96 x 96, 3 phases; CAT_BABY_DEAD 96 x 96, static animation (1 phase); ICON_ZZZ 32 x 32,
// 2 phases; all with 2 fps (a phase change every 500 ms). Placeholder frames: phase 1 has a
// yellow frame, phase 2 an orange one.

#include <climits>
#include <cstring>
#include <string>

#include "src/core/sched/sched.h"
#include "src/gfx/gfx.h"
#include "src/gfx/raster.h"
#include "tools/fw/mem_sink.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

using gfx::Color;
using gfx::SpriteId;

uint64_t g_nowUs = 0;
uint64_t g_stepUs = 0;  // the clock advances by this much per reading (time measurement tests)
uint64_t clockNow() {
    const uint64_t v = g_nowUs;
    g_nowUs += g_stepUs;
    return v;
}

struct Rig {
    fw::MemorySink sink;
    gfx::Engine engine;
    Rig() : engine(sink, &clockNow) {
        g_nowUs = 0;
        g_stepUs = 0;
    }
    Color at(int x, int y) const { return sink.colorAt(x, y); }
};

std::string str(long long v) { return std::to_string(v); }

// Bounding box, count and total area of the windows pushed since the last clearLog().
struct Cover {
    int n = 0;
    int x0 = INT_MAX, y0 = INT_MAX, x1 = INT_MIN, y1 = INT_MIN;
    long area = 0;
};

Cover cover(const fw::MemorySink& sink) {
    Cover c;
    for (const fw::MemorySink::Window& w : sink.windows()) {
        ++c.n;
        if (w.x < c.x0) c.x0 = w.x;
        if (w.y < c.y0) c.y0 = w.y;
        if (w.x + w.w > c.x1) c.x1 = w.x + w.w;
        if (w.y + w.h > c.y1) c.y1 = w.y + w.h;
        c.area += static_cast<long>(w.w) * w.h;
    }
    return c;
}

// Same image in both sinks? Reports the first difference.
void expectSameImage(const fw::MemorySink& a, const fw::MemorySink& b, const std::string& what) {
    for (int y = 0; y < gfx::kScreenH; ++y)
        for (int x = 0; x < gfx::kScreenW; ++x)
            if (a.raw(x, y) != b.raw(x, y)) {
                check(false, what + ": first difference at (" + str(x) + "," + str(y) + ")");
                return;
            }
    check(true, what);
}

// Scene of nothing but animations: every anim is {x, y, sprite}.
struct AnimAt {
    int x, y;
    SpriteId sprite;
};

template <size_t N>
void sceneOfAnims(Rig& r, const AnimAt (&anims)[N]) {
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    for (const AnimAt& a : anims)
        r.engine.anim({{static_cast<int16_t>(a.x), static_cast<int16_t>(a.y)}, a.sprite});
    r.engine.endScene();
    r.sink.clearLog();
}

// ---- tick: what is sent ----------------------------------------------------------------

void onlyAnimationRect() {
    Rig r;
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.box({{0, 0}, {240, 280}, Color::None, Color::DarkBlue});
    r.engine.anim({{10, 30}, SpriteId::CAT_BABY_IDLE});  // x 10..105, y 30..125
    r.engine.endScene();
    r.sink.clearLog();
    check(r.at(10, 30) == Color::Yellow, "after endScene: phase 1 (yellow frame)");

    r.engine.tick(499999);
    check(r.sink.pushes() == 0, "no phase change before 500 ms: nothing sent");

    r.engine.tick(500000);
    const Cover c = cover(r.sink);
    check(c.x0 == 10 && c.y0 == 30 && c.x1 == 106 && c.y1 == 126,
          "phase change: window is exactly the animation rectangle (10,30)-(106,126)");
    check(c.area == 96 * 96, "area sent = 96 x 96 (no pixel twice)");
    check(c.n == 5, "96 rows in strips of 20 = 5 windows");
    check(r.sink.errors() == 0, "windows and pixel counts consistent");
    check(r.at(10, 30) == Color::Orange, "inside: phase 2 (orange frame)");
    check(r.at(0, 0) == Color::DarkBlue && r.at(200, 250) == Color::DarkBlue,
          "outside: background box untouched");
    check(r.sink.writes(0, 0) == 1 && r.sink.writes(50, 50) == 2,
          "outside written once (scene), inside twice (scene + tick)");

    r.sink.clearLog();
    r.engine.tick(500000);
    r.engine.tick(700000);
    check(r.sink.pushes() == 0, "same phase again: nothing sent");
}

void lateTickSkippingPeriod() {
    // A late tick that skips a whole period lands on the shown phase again: nothing to
    // draw. Phase index at 1.0 s is 2 mod 2 = 0; the shown phase (after endScene) is 0.
    Rig r;
    const AnimAt anims[] = {{10, 30, SpriteId::CAT_BABY_IDLE}};
    sceneOfAnims(r, anims);
    r.engine.tick(1000000);
    check(r.sink.pushes() == 0, "late tick on the same phase as shown: nothing sent");
    check(r.at(10, 30) == Color::Yellow, "frame still yellow");
    r.engine.tick(1500000);
    check(r.sink.pushes() > 0 && r.at(10, 30) == Color::Orange, "1.5 s: phase 2 drawn");
}

void elementAboveStaysOnTop() {
    Rig r;
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.box({{0, 0}, {240, 280}, Color::None, Color::DarkBlue});
    r.engine.anim({{10, 30}, SpriteId::CAT_BABY_IDLE});               // x 10..105, y 30..125
    r.engine.box({{50, 60}, {100, 30}, Color::None, Color::Red});     // x 50..149, y 60..89, above
    r.engine.text({{20, 100}, 1, "TOP", Color::White, Color::Green});  // above, inside the anim
    r.engine.endScene();
    check(r.at(60, 70) == Color::Red, "full image: box above the animation");
    r.sink.clearLog();

    r.engine.tick(500000);
    const Cover c = cover(r.sink);
    check(c.x0 == 10 && c.x1 == 106 && c.area == 96 * 96, "only the animation rectangle is sent");
    check(r.at(10, 30) == Color::Orange, "animation is in phase 2");
    check(r.at(60, 70) == Color::Red && r.at(100, 80) == Color::Red,
          "box above the animation stays on top inside the partial image");
    check(r.at(120, 70) == Color::Red, "box part outside the rectangle is untouched");
    check(r.at(20, 100) == Color::Green || r.at(20, 100) == Color::White,
          "text above the animation (green background / white glyph) stays on top");
}

void partialEqualsFull() {
    // Scene with overlapping animations, static parts below/above, text and a bar.
    auto build = [](gfx::Engine& e) {
        e.clear(Color::Black);
        e.beginScene();
        e.sprite({{0, 80}, SpriteId::ROOM_LAMP_ON});
        e.anim({{100, 100}, SpriteId::CAT_BABY_IDLE});
        e.anim({{0, 100}, SpriteId::ROOM_POO_FRESH});
        e.anim({{130, 10}, SpriteId::CAT_BABY_EVOLVING});  // overlaps the cat in rows 100..105
        e.box({{90, 90}, {60, 20}, Color::Blue, Color::Purple});
        e.text({{105, 150}, 2, "OK", Color::White, Color::None});
        e.bar({{{20, 250}, {200, 16}, Color::White, Color::None}, 60, Color::Green, Color::DarkRed,
               {30, 0}, true});
        e.endScene();
    };
    Rig a;  // incremental: endScene + ticks
    Rig b;  // reference: full redraw at the same time
    g_nowUs = 0;
    build(a.engine);
    g_nowUs = 0;
    build(b.engine);
    expectSameImage(a.sink, b.sink, "t = 0: scene image equal");
    const uint64_t times[] = {500000, 1000000, 1500000, 1700000, 2100000, 2600000, 5000000};
    for (uint64_t t : times) {
        a.engine.tick(t);
        b.engine.renderFull(t);
        expectSameImage(a.sink, b.sink, "t = " + str(static_cast<long long>(t)) +
                                            " us: partial image equals full redraw");
    }
}

// ---- tick: rectangles ------------------------------------------------------------------

void mergeRects() {
    {   // exactly touching (shared edge): one rectangle 192 x 96
        Rig r;
        const AnimAt anims[] = {{0, 0, SpriteId::CAT_BABY_IDLE}, {96, 0, SpriteId::CAT_BABY_IDLE}};
        sceneOfAnims(r, anims);
        r.engine.tick(500000);
        const Cover c = cover(r.sink);
        check(r.engine.stats().rects == 1, "touching rectangles are merged into one");
        check(c.x0 == 0 && c.y0 == 0 && c.x1 == 192 && c.y1 == 96 && c.area == 192 * 96,
              "merged rectangle (0,0)-(192,96), every pixel once");
    }
    {   // one pixel apart: two rectangles
        Rig r;
        const AnimAt anims[] = {{0, 0, SpriteId::CAT_BABY_IDLE}, {97, 0, SpriteId::CAT_BABY_IDLE}};
        sceneOfAnims(r, anims);
        r.engine.tick(500000);
        check(r.engine.stats().rects == 2, "a gap of one pixel: two rectangles");
        check(cover(r.sink).area == 2 * 96 * 96, "area = two animations");
    }
    {   // diagonal corner contact counts as touching
        Rig r;
        const AnimAt anims[] = {{0, 0, SpriteId::CAT_BABY_IDLE}, {96, 96, SpriteId::CAT_BABY_IDLE}};
        sceneOfAnims(r, anims);
        r.engine.tick(500000);
        const Cover c = cover(r.sink);
        check(r.engine.stats().rects == 1 && c.x1 == 192 && c.y1 == 192 && c.area == 192 * 192,
              "corner contact: merged into the bounding box (192 x 192)");
    }
    {   // overlap: bounding box, the uncovered corners are drawn too
        Rig r;
        const AnimAt anims[] = {{0, 0, SpriteId::CAT_BABY_IDLE}, {50, 50, SpriteId::CAT_BABY_IDLE}};
        sceneOfAnims(r, anims);
        r.engine.tick(500000);
        const Cover c = cover(r.sink);
        check(r.engine.stats().rects == 1 && c.x1 == 146 && c.y1 == 146 && c.area == 146 * 146,
              "overlap: bounding box 146 x 146");
    }
    {   // the last rectangle bridges three that did not touch each other
        Rig r;
        const AnimAt anims[] = {{0, 0, SpriteId::ICON_ZZZ},   {40, 0, SpriteId::ICON_ZZZ},
                                {0, 40, SpriteId::ICON_ZZZ},  {20, 20, SpriteId::ICON_ZZZ}};
        sceneOfAnims(r, anims);
        r.engine.tick(500000);
        const Cover c = cover(r.sink);
        check(r.engine.stats().rects == 1 && c.x1 == 72 && c.y1 == 72 && c.area == 72 * 72,
              "the last rectangle bridges all earlier ones: one box (0,0)-(72,72)");
    }
    {   // anim at the top left corner partly off screen: clipped
        Rig r;
        const AnimAt anims[] = {{-50, -50, SpriteId::CAT_BABY_IDLE}};
        sceneOfAnims(r, anims);
        r.engine.tick(500000);
        const Cover c = cover(r.sink);
        check(c.x0 == 0 && c.y0 == 0 && c.x1 == 46 && c.y1 == 46 && c.area == 46 * 46,
              "partly off screen: rectangle clipped to (0,0)-(46,46)");
        check(r.sink.errors() == 0, "clipped rectangle: consistent windows");
    }
    {   // completely off screen: nothing to draw, but no error and no render
        Rig r;
        const AnimAt anims[] = {{300, 0, SpriteId::CAT_BABY_IDLE}};
        sceneOfAnims(r, anims);
        r.engine.tick(500000);
        check(r.sink.pushes() == 0 && r.engine.stats().renderedTicks == 0,
              "animation off screen: nothing sent");
        check(r.engine.nextDueUs() == gfx::kNever, "animation off screen: no wake-up needed");
    }
}

void fullRedrawOverEightRects() {
    // Eight separate rectangles are still drawn partially, the ninth means a full redraw.
    const AnimAt eight[] = {
        {0, 0, SpriteId::ICON_ZZZ},   {40, 0, SpriteId::ICON_ZZZ},   {80, 0, SpriteId::ICON_ZZZ},
        {120, 0, SpriteId::ICON_ZZZ}, {160, 0, SpriteId::ICON_ZZZ},  {200, 0, SpriteId::ICON_ZZZ},
        {0, 100, SpriteId::ICON_ZZZ}, {40, 100, SpriteId::ICON_ZZZ},
    };
    {
        Rig r;
        sceneOfAnims(r, eight);
        r.engine.tick(500000);
        const Cover c = cover(r.sink);
        check(r.engine.stats().rects == 8 && r.engine.stats().fullRedraws == 0,
              "8 rectangles: partial redraw");
        check(c.area == 8 * 32 * 32 && c.n == 16, "8 x (32 x 32) pixels in 8 x 2 windows");
    }
    {
        const AnimAt nine[] = {
            {0, 0, SpriteId::ICON_ZZZ},   {40, 0, SpriteId::ICON_ZZZ},   {80, 0, SpriteId::ICON_ZZZ},
            {120, 0, SpriteId::ICON_ZZZ}, {160, 0, SpriteId::ICON_ZZZ},  {200, 0, SpriteId::ICON_ZZZ},
            {0, 100, SpriteId::ICON_ZZZ}, {40, 100, SpriteId::ICON_ZZZ}, {80, 100, SpriteId::ICON_ZZZ},
        };
        Rig r;
        sceneOfAnims(r, nine);
        r.engine.tick(500000);
        const Cover c = cover(r.sink);
        check(r.engine.stats().fullRedraws == 1 && r.engine.stats().rects == 0,
              "9 rectangles: one full redraw instead");
        check(c.n == 14 && c.x0 == 0 && c.y0 == 0 && c.x1 == 240 && c.y1 == 280 &&
                  c.area == 240 * 280,
              "full redraw: all 14 strips");
        check(r.at(0, 0) == Color::Orange && r.at(80, 100) == Color::Orange,
              "all nine animations show phase 2");
        // The phases were remembered: the next tick in the same phase sends nothing.
        r.sink.clearLog();
        r.engine.tick(600000);
        check(r.sink.pushes() == 0, "after the full redraw: same phase, nothing sent");
    }
    {   // nine animations, but two touch: eight rectangles remain, no fallback
        const AnimAt touching[] = {
            {0, 0, SpriteId::ICON_ZZZ},   {40, 0, SpriteId::ICON_ZZZ},   {80, 0, SpriteId::ICON_ZZZ},
            {120, 0, SpriteId::ICON_ZZZ}, {160, 0, SpriteId::ICON_ZZZ},  {200, 0, SpriteId::ICON_ZZZ},
            {0, 100, SpriteId::ICON_ZZZ}, {40, 100, SpriteId::ICON_ZZZ}, {0, 132, SpriteId::ICON_ZZZ},
        };
        Rig r;
        sceneOfAnims(r, touching);
        r.engine.tick(500000);
        check(r.engine.stats().rects == 8 && r.engine.stats().fullRedraws == 0,
              "merging counts: 9 animations, 8 rectangles, no full redraw");
    }
}

// ---- phases and next due time ----------------------------------------------------------

void newSceneStartsAtPhaseOne() {
    Rig r;
    const AnimAt anims[] = {{10, 30, SpriteId::CAT_BABY_IDLE}};
    sceneOfAnims(r, anims);
    r.engine.tick(500000);
    check(r.at(10, 30) == Color::Orange, "first scene: phase 2 at 0.5 s");

    g_nowUs = 700000;
    r.engine.beginScene();
    r.engine.anim({{10, 30}, SpriteId::CAT_BABY_IDLE});
    r.engine.endScene();
    r.sink.clearLog();
    check(r.at(10, 30) == Color::Yellow, "new scene: phase 1 again (yellow)");
    check(r.engine.sceneStartUs() == 700000, "scene start = endScene time");

    r.engine.tick(1199999);
    check(r.sink.pushes() == 0 && r.at(10, 30) == Color::Yellow,
          "0.4999 s into the new scene: still phase 1");
    r.engine.tick(1200000);
    check(r.sink.pushes() > 0 && r.at(10, 30) == Color::Orange,
          "0.5 s into the new scene: phase 2");

    // Redefining the very same scene resets the shown phase although it shows phase 2 now.
    g_nowUs = 1300000;
    r.engine.beginScene();
    r.engine.anim({{10, 30}, SpriteId::CAT_BABY_IDLE});
    r.engine.endScene();
    check(r.at(10, 30) == Color::Yellow, "same scene again: phase 1");
}

void ticksOutsideAScene() {
    Rig r;
    r.engine.tick(500000);  // nothing defined
    check(r.sink.pushes() == 0, "tick without a scene: nothing sent");
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
    r.engine.tick(500000);  // still being defined
    check(r.sink.pushes() == 0, "tick while the scene is being defined: nothing sent");
    check(r.engine.nextDueUs() == gfx::kNever, "no next due time while defining");
    r.engine.endScene();
    r.sink.clearLog();
    r.engine.tick(0);
    check(r.sink.pushes() == 0, "tick on the scene start: nothing sent");
    r.engine.clear(Color::Black);
    check(r.engine.nextDueUs() == gfx::kNever, "no next due time after clear()");
    r.engine.tick(500000);
    check(r.sink.pushes() == 0, "tick after clear(): nothing sent");
}

void nextChangeMath() {
    using gfx::animNextChangeUs;
    const gfx::SpriteInfo fps2 = {"fps2", 16, 16, 2, 2};
    const gfx::SpriteInfo fps5 = {"fps5", 16, 16, 3, 5};
    const gfx::SpriteInfo fps3 = {"fps3", 16, 16, 4, 3};
    const gfx::SpriteInfo still = {"still", 16, 16, 1, 2};
    const gfx::SpriteInfo noFps = {"nofps", 16, 16, 2, 0};

    check(animNextChangeUs(fps2, 0) == 500000, "2 fps at 0: 500000");
    check(animNextChangeUs(fps2, 499999) == 500000, "2 fps at 499999: 500000");
    check(animNextChangeUs(fps2, 500000) == 1000000, "2 fps at 500000: the next one, 1000000");
    check(animNextChangeUs(fps5, 0) == 200000, "5 fps at 0: 200000");
    check(animNextChangeUs(fps5, 200000) == 400000, "5 fps at 200000: 400000");
    check(animNextChangeUs(fps5, 399999) == 400000, "5 fps at 399999: 400000");
    // Two animations (2 and 5 fps): the earlier change wins.
    const uint64_t a = animNextChangeUs(fps2, 0), b = animNextChangeUs(fps5, 0);
    check((a < b ? a : b) == 200000, "2 and 5 fps: earlier change is 200000");
    const uint64_t a2 = animNextChangeUs(fps2, 200000), b2 = animNextChangeUs(fps5, 200000);
    check((a2 < b2 ? a2 : b2) == 400000, "2 and 5 fps after 200 ms: next earlier change is 400000");
    // Rounding up on a rate that does not divide 1e6: ceil(1e6 / 3) = 333334, ceil(2e6 / 3) = 666667.
    check(animNextChangeUs(fps3, 0) == 333334, "3 fps at 0: 333334 (rounded up)");
    check(animNextChangeUs(fps3, 333333) == 333334, "3 fps at 333333: 333334");
    check(animNextChangeUs(fps3, 333334) == 666667, "3 fps at 333334: 666667");
    check(gfx::animPhase(fps3, 333333) == 0 && gfx::animPhase(fps3, 333334) == 1,
          "phase formula agrees: index 1 starts at 333334");
    // No drift: far away the grid is still exact (frame 3'000'000 starts at 1e12 us).
    check(animNextChangeUs(fps3, 999999999999ULL) == 1000000000000ULL, "3 fps far away: exact");
    check(animNextChangeUs(fps2, 3600ULL * 1000000ULL * 24 * 30) ==
              3600ULL * 1000000ULL * 24 * 30 + 500000,
          "2 fps after 30 days: exact");
    check(animNextChangeUs(still, 0) == gfx::kNever, "static entry: never");
    check(animNextChangeUs(noFps, 0) == gfx::kNever, "fps 0: never");
}

void nextDueAtEngineLevel() {
    {   // no animation of any kind
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.box({{0, 0}, {50, 50}, Color::Red, Color::Blue});
        r.engine.sprite({{60, 0}, SpriteId::ROOM_LAMP_ON});
        r.engine.text({{0, 100}, 1, "A", Color::White, Color::None});
        r.engine.endScene();
        check(r.engine.nextDueUs() == gfx::kNever, "static scene: never");
    }
    {   // an "animation" with one phase never changes
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.anim({{0, 0}, SpriteId::CAT_BABY_DEAD});
        r.engine.endScene();
        check(r.engine.nextDueUs() == gfx::kNever, "animation with one phase: never");
        r.sink.clearLog();
        r.engine.tick(5000000);
        check(r.sink.pushes() == 0, "animation with one phase: tick sends nothing");
    }
    {   // static sprite next to an animation: the animation decides
        Rig r;
        g_nowUs = 1000000;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.sprite({{0, 0}, SpriteId::ROOM_LAMP_ON});
        r.engine.anim({{100, 100}, SpriteId::CAT_BABY_IDLE});
        r.engine.endScene();
        check(r.engine.nextDueUs() == 1500000, "scene start 1 s: next change at 1.5 s");
        r.engine.tick(1500000);
        check(r.engine.nextDueUs() == 2000000, "after the tick at 1.5 s: next at 2 s");
        r.engine.tick(1730000);  // the tick is late within the phase: no drift
        check(r.engine.nextDueUs() == 2000000, "tick at 1.73 s: grid stays, next at 2 s");
        r.engine.tick(2600000);  // overdue by 0.6 s: next change is on the grid again
        check(r.engine.nextDueUs() == 3000000, "late tick at 2.6 s: next at 3 s");
    }
    {   // scene start not a multiple of anything: the grid is anchored at the scene start
        Rig r;
        g_nowUs = 123457;
        const AnimAt anims[] = {{10, 30, SpriteId::CAT_BABY_IDLE}, {120, 30, SpriteId::CAT_BABY_EVOLVING}};
        sceneOfAnims(r, anims);
        bool ok = true;
        std::string bad;
        for (int k = 1; k <= 12 && ok; ++k) {
            const uint64_t due = 123457ULL + 500000ULL * k;
            if (r.engine.nextDueUs() != due) {
                ok = false;
                bad = "k=" + str(k) + ": nextDueUs " + str(static_cast<long long>(r.engine.nextDueUs())) +
                      ", expected " + str(static_cast<long long>(due));
                break;
            }
            r.sink.clearLog();
            r.engine.tick(due - 1);
            if (r.sink.pushes() != 0) {
                ok = false;
                bad = "k=" + str(k) + ": sent something 1 us before the change";
                break;
            }
            r.engine.tick(due);
            if (r.sink.pushes() == 0) {
                ok = false;
                bad = "k=" + str(k) + ": nothing sent at the change";
            }
        }
        check(ok, "12 periods: nextDueUs is the exact grid; 1 us before nothing, at it a redraw " + bad);
    }
}

// ---- counters --------------------------------------------------------------------------

void counters() {
    Rig r;
    const AnimAt anims[] = {{10, 30, SpriteId::CAT_BABY_IDLE}};
    sceneOfAnims(r, anims);
    const gfx::Engine::Stats& s = r.engine.stats();
    check(s.ticks == 0 && s.sceneRedraws == 1 && s.pixels == 240 * 280,
          "after endScene: one scene redraw (full screen), no ticks");
    g_stepUs = 10;  // every clock reading advances by 10 us: each tick measures 10 us

    r.engine.tick(100000);
    check(s.ticks == 1 && s.renderedTicks == 0 && s.rects == 0, "tick without change: counted, not rendered");
    check(s.lastTickUs == 10 && s.maxTickUs == 10 && s.totalTickUs == 10, "tick time measured: 10 us");
    check(s.lastTickAtUs == 100000, "time of the last tick");

    r.engine.tick(500000);
    check(s.ticks == 2 && s.renderedTicks == 1 && s.rects == 1 && s.fullRedraws == 0,
          "tick with change: 1 rectangle");
    check(s.pixels == 240 * 280 + 96 * 96, "pixels = scene redraw + animation rectangle");
    check(s.totalTickUs == 20 && s.maxTickUs == 10 && s.lastTickUs == 10, "time sums up");

    r.engine.resetStats();
    check(s.ticks == 0 && s.renderedTicks == 0 && s.fullRedraws == 0 && s.sceneRedraws == 0 &&
              s.rects == 0 && s.pixels == 0 && s.lastTickUs == 0 && s.maxTickUs == 0 &&
              s.totalTickUs == 0 && s.lastTickAtUs == 0,
          "resetStats zeroes everything");
}

// ---- scheduler -------------------------------------------------------------------------

void schedulerTimer() {
    sched::Scheduler s(&clockNow);  // declared first: outlives the engine
    Rig r;
    r.engine.attach(&s);
    check(s.activeCount() == 0, "attached, no scene: no timer");

    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.anim({{10, 30}, SpriteId::CAT_BABY_IDLE});
    check(s.activeCount() == 0, "while the scene is defined: no timer");
    g_nowUs = 1000300;
    r.engine.endScene();
    check(s.activeCount() == 1, "scene with an animation: exactly one timer");
    sched::TimerInfo ti;
    check(s.infoAtSlot(0, ti), "timer in slot 0");
    check(std::strcmp(ti.name, "gfx") == 0 && ti.wakes && ti.kind == sched::Kind::OneShot,
          "one-shot, wakes, named gfx");
    check(ti.remainingMs == 500, "armed to the first phase change: 500 ms");
    check(s.nextWakeMs(true) == 500, "counts for the waking wait time");

    r.sink.clearLog();
    g_nowUs = 1500299;  // 1 us early: not due yet
    check(s.run() == 0 && r.sink.pushes() == 0, "1 us before the change: timer does not fire");
    g_nowUs = 1500300;
    check(s.run() == 1, "at the change: timer fires");
    check(r.sink.pushes() > 0 && r.at(10, 30) == Color::Orange, "timer callback redrew the animation");
    check(r.engine.stats().ticks == 1, "one tick");
    check(s.activeCount() == 1 && s.infoAtSlot(0, ti) && ti.remainingMs == 500,
          "re-armed from the callback: still one timer, next in 500 ms");

    bool alternates = true;
    for (int k = 2; k <= 6; ++k) {
        g_nowUs = 1000300ULL + 500000ULL * k;
        s.run();
        const Color want = (k % 2 == 0) ? Color::Yellow : Color::Orange;
        if (r.at(10, 30) != want || s.activeCount() != 1) alternates = false;
    }
    check(alternates, "6 periods on the timer: phases alternate, always one timer");
    check(s.highWater() == 1, "the timer slot is reused (never two timers at once)");

    // A late wake-up: the next wait is the rest to the grid, rounded up to whole milliseconds.
    // The last change was handled at 4'000'300 (3.0 s after the start); the timer is due at
    // 4'500'300; the wake-up comes at 4'600'000, the next change is at 5'000'300: 400.3 ms.
    g_nowUs = 4600000;
    check(s.run() == 1, "late wake-up: timer fires");
    s.infoAtSlot(0, ti);
    check(ti.remainingMs == 401, "next change in 400.3 ms: rounded up to 401 ms");
}

void schedulerTimerRearming() {
    sched::Scheduler s(&clockNow);  // declared first: outlives the engines
    Rig r;
    r.engine.attach(&s);

    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.sprite({{0, 0}, SpriteId::ROOM_LAMP_ON});
    r.engine.endScene();
    check(s.activeCount() == 0, "static scene: no timer");

    r.engine.beginScene();
    r.engine.anim({{0, 0}, SpriteId::CAT_BABY_DEAD});
    r.engine.endScene();
    check(s.activeCount() == 0, "animation with one phase: no timer");

    r.engine.beginScene();
    r.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
    r.engine.endScene();
    check(s.activeCount() == 1, "animation: one timer");
    r.engine.attach(&s);
    check(s.activeCount() == 1, "attach again: still one timer");

    r.engine.beginScene();
    r.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
    r.engine.anim({{100, 0}, SpriteId::CAT_BABY_EVOLVING});
    r.engine.endScene();
    check(s.activeCount() == 1, "two animations: still one timer");

    r.engine.beginScene();
    r.engine.box({{0, 0}, {10, 10}, Color::Red, Color::None});
    r.engine.endScene();
    check(s.activeCount() == 0, "next scene without animation: timer cancelled");

    r.engine.beginScene();
    r.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
    r.engine.endScene();
    check(s.activeCount() == 1, "animation again: timer again");
    r.engine.clear(Color::Black);
    check(s.activeCount() == 0, "clear(): timer cancelled");

    r.engine.beginScene();
    r.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
    r.engine.endScene();
    r.engine.attach(nullptr);
    check(s.activeCount() == 0, "attach(nullptr): timer cancelled");
    r.engine.beginScene();
    r.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
    r.engine.endScene();
    check(s.activeCount() == 0, "detached: no timer is created (the caller polls)");

    // Overdue next change (the caller ticks with an old time): minimum delay of 1 ms.
    r.engine.attach(&s);
    check(s.activeCount() == 1, "attach with a scene running: timer created");
    g_nowUs = 3000000;
    r.engine.tick(100000);
    sched::TimerInfo ti;
    check(s.infoAtSlot(0, ti) && ti.remainingMs == 1, "overdue: re-armed with the minimum of 1 ms");

    // Polling needs no scheduler at all.
    Rig p;
    p.engine.clear(Color::Black);
    p.engine.beginScene();
    p.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
    p.engine.endScene();
    check(p.engine.nextDueUs() == 500000, "polling: nextDueUs without a scheduler");
}

void schedulerEngineLifetime() {
    sched::Scheduler s(&clockNow);
    {
        Rig r;
        r.engine.attach(&s);
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
        r.engine.endScene();
        check(s.activeCount() == 1, "timer while the engine lives");
    }
    check(s.activeCount() == 0, "engine destroyed: its timer is gone");
    sched::Scheduler s2(&clockNow);
    Rig r2;
    r2.engine.attach(&s);
    r2.engine.clear(Color::Black);
    r2.engine.beginScene();
    r2.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
    r2.engine.endScene();
    r2.engine.attach(&s2);
    check(s.activeCount() == 0 && s2.activeCount() == 1, "switching schedulers moves the timer");
}

}  // namespace

void gfxTickCases() {
    runCase("gfx tick: only the animation rectangle is sent", onlyAnimationRect);
    runCase("gfx tick: late tick on the shown phase sends nothing", lateTickSkippingPeriod);
    runCase("gfx tick: element above the animation stays on top", elementAboveStaysOnTop);
    runCase("gfx tick: partial image equals full redraw", partialEqualsFull);
    runCase("gfx tick: rectangle merging and clipping", mergeRects);
    runCase("gfx tick: more than 8 rectangles = full redraw", fullRedrawOverEightRects);
    runCase("gfx tick: new scene starts all animations at phase 1", newSceneStartsAtPhaseOne);
    runCase("gfx tick: no scene, scene being defined, clear", ticksOutsideAScene);
    runCase("gfx next change math (2/3/5 fps, no drift)", nextChangeMath);
    runCase("gfx nextDueUs: never, grid, exact tick timing", nextDueAtEngineLevel);
    runCase("gfx counters and time measurement", counters);
    runCase("gfx scheduler: one timer, re-armed each phase change", schedulerTimer);
    runCase("gfx scheduler: cancel, re-arm, detach, overdue", schedulerTimerRearming);
    runCase("gfx scheduler: engine lifetime and switching", schedulerEngineLifetime);
}

}  // namespace fwtest
