#include "src/gfx/gfx.h"

namespace gfx {

namespace {

// Half-open pixel rectangle [x0, x1) x [y0, y1).
struct Rect {
    int x0, y0, x1, y1;
};

// Rectangles that overlap or touch (share an edge or a corner) are merged.
bool touches(const Rect& a, const Rect& b) {
    return a.x0 <= b.x1 && b.x0 <= a.x1 && a.y0 <= b.y1 && b.y0 <= a.y1;
}

Rect boundingBox(const Rect& a, const Rect& b) {
    return Rect{a.x0 < b.x0 ? a.x0 : b.x0, a.y0 < b.y0 ? a.y0 : b.y0,
                a.x1 > b.x1 ? a.x1 : b.x1, a.y1 > b.y1 ? a.y1 : b.y1};
}

// Screen rectangle of an animation element, clipped to the screen; false if it is empty
// (completely off screen).
bool animRect(const Element& e, Rect& out) {
    const SpriteInfo& info = spriteInfo(e.sprite.sprite);
    Rect r{e.sprite.pos.x, e.sprite.pos.y, e.sprite.pos.x + info.width,
           e.sprite.pos.y + info.height};
    if (r.x0 < 0) r.x0 = 0;
    if (r.y0 < 0) r.y0 = 0;
    if (r.x1 > kScreenW) r.x1 = kScreenW;
    if (r.y1 > kScreenH) r.y1 = kScreenH;
    if (r.x0 >= r.x1 || r.y0 >= r.y1) return false;
    out = r;
    return true;
}

// Adds r to the list (n entries, pairwise non-touching): everything that touches r is merged
// into r first (repeated, since the grown r can touch more). The list holds up to
// Engine::kMaxRects + 1 entries; returns false once it has grown beyond kMaxRects.
bool addMerged(Rect* list, int& n, Rect r) {
    for (bool merged = true; merged;) {
        merged = false;
        for (int k = 0; k < n;) {
            if (touches(list[k], r)) {
                r = boundingBox(list[k], r);
                list[k] = list[--n];
                merged = true;
            } else {
                ++k;
            }
        }
    }
    list[n++] = r;
    return n <= Engine::kMaxRects;
}

uint64_t elapsedSince(uint64_t startUs, uint64_t nowUs) {
    return nowUs > startUs ? nowUs - startUs : 0;
}

}  // namespace

Engine::~Engine() {
    if (sched_) sched_->cancel(timer_);
}

void Engine::attach(sched::Scheduler* scheduler) {
    if (sched_ && sched_ != scheduler) sched_->cancel(timer_);
    if (sched_ != scheduler) timer_ = sched::kInvalidHandle;
    sched_ = scheduler;
    rearm();
}

void Engine::clear(Color background) {
    pastErrors_ += scene_.errors();
    scene_.reset();
    defining_ = false;
    ready_ = false;
    background_ = background == Color::None ? Color::Black : background;
    rearm();
}

void Engine::beginScene() {
    pastErrors_ += scene_.errors();
    scene_.reset();
    defining_ = true;
    ready_ = false;
    rearm();
}

bool Engine::defining() {
    if (!defining_) scene_.countError();
    return defining_;
}

void Engine::sprite(const Sprite2d& s) {
    if (defining()) scene_.addSprite(s);
}

void Engine::anim(const Anim2d& a) {
    if (defining()) scene_.addAnim(a);
}

void Engine::box(const Box2d& b) {
    if (defining()) scene_.addBox(b);
}

void Engine::text(const Text2d& t) {
    if (defining()) scene_.addText(t);
}

void Engine::bar(const Bar2d& b) {
    if (defining()) scene_.addBar(b);
}

void Engine::endScene() {
    defining_ = false;
    ready_ = true;
    sceneStartUs_ = now_();
    shownAtUs_ = sceneStartUs_;
    for (size_t i = 0; i < kMaxElements; ++i) shown_[i] = 0;  // phase 1 everywhere
    renderFull(sceneStartUs_);
    ++stats_.sceneRedraws;
    stats_.pixels += static_cast<uint64_t>(kScreenW) * kScreenH;
    rearm();
}

void Engine::renderFull(uint64_t nowUs) {
    renderRect(0, 0, kScreenW, kScreenH, nowUs);
}

void Engine::tick(uint64_t nowUs) {
    ++stats_.ticks;
    stats_.lastTickAtUs = nowUs;
    if (!ready_) return;

    const uint64_t t0 = now_();
    const uint64_t elapsed = elapsedSince(sceneStartUs_, nowUs);

    // Collect the rectangles of the animations whose phase changed (a changed phase is
    // remembered even if its rectangle is off screen or the rectangle list overflows).
    Rect rects[kMaxRects + 1];
    int n = 0;
    bool full = false;
    for (size_t i = 0; i < scene_.count(); ++i) {
        const Element& e = scene_.element(i);
        if (e.op != Op::Anim) continue;
        const SpriteInfo& info = spriteInfo(e.sprite.sprite);
        if (info.phases <= 1) continue;
        const uint8_t phase = static_cast<uint8_t>(animPhase(info, elapsed));
        if (phase == shown_[i]) continue;
        shown_[i] = phase;
        Rect r;
        if (!full && animRect(e, r) && !addMerged(rects, n, r)) full = true;
    }
    shownAtUs_ = nowUs;

    if (full) {
        renderFull(nowUs);
        ++stats_.fullRedraws;
        stats_.pixels += static_cast<uint64_t>(kScreenW) * kScreenH;
    } else {
        for (int k = 0; k < n; ++k) {
            const Rect& r = rects[k];
            renderRect(r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0, nowUs);
            ++stats_.rects;
            stats_.pixels += static_cast<uint64_t>(r.x1 - r.x0) * (r.y1 - r.y0);
        }
    }
    if (full || n > 0) ++stats_.renderedTicks;

    const uint64_t t1 = now_();
    const uint64_t dt = t1 > t0 ? t1 - t0 : 0;
    const uint32_t dtUs = dt > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<uint32_t>(dt);
    stats_.lastTickUs = dtUs;
    if (dtUs > stats_.maxTickUs) stats_.maxTickUs = dtUs;
    stats_.totalTickUs += dtUs;

    rearm();
}

uint64_t Engine::nextDueUs() const {
    if (!ready_) return kNever;
    const uint64_t elapsed = elapsedSince(sceneStartUs_, shownAtUs_);
    uint64_t best = kNever;
    for (size_t i = 0; i < scene_.count(); ++i) {
        const Element& e = scene_.element(i);
        if (e.op != Op::Anim) continue;
        Rect r;
        if (!animRect(e, r)) continue;  // off screen: nothing to redraw
        const uint64_t change = animNextChangeUs(spriteInfo(e.sprite.sprite), elapsed);
        if (change < best) best = change;
    }
    return best == kNever ? kNever : sceneStartUs_ + best;
}

void Engine::onTimer(void* self) {
    Engine* engine = static_cast<Engine*>(self);
    engine->tick(engine->now_());
}

// Keeps exactly one timer: restart it if it is alive (also inside its own callback), create
// it otherwise, cancel it when nothing is due.
void Engine::rearm() {
    if (!sched_) return;
    const uint64_t due = nextDueUs();
    if (due == kNever) {
        sched_->cancel(timer_);
        timer_ = sched::kInvalidHandle;
        return;
    }
    const uint64_t now = now_();
    uint64_t ms = due > now ? (due - now + 999) / 1000 : 1;
    if (ms < 1) ms = 1;
    if (ms > 0xFFFFFFF0ull) ms = 0xFFFFFFF0ull;
    const uint32_t delayMs = static_cast<uint32_t>(ms);
    if (sched_->valid(timer_) && sched_->restart(timer_, delayMs)) return;
    sched::Options options;
    options.name = "gfx";
    options.wakes = true;
    timer_ = sched_->after(delayMs, &Engine::onTimer, this, options);
}

// Renders the rectangle in strips of up to kStripRows rows; the rectangle is clamped to the
// screen. Per strip: index strip -> RGB565 (swapped) in a sink buffer -> window + push.
void Engine::renderRect(int x, int y, int w, int h, uint64_t nowUs) {
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x + w > kScreenW) w = kScreenW - x;
    if (y + h > kScreenH) h = kScreenH - y;
    if (w <= 0 || h <= 0) return;

    const uint64_t elapsed = elapsedSince(sceneStartUs_, nowUs);
    const uint16_t* palette = paletteTable();
    for (int sy = y; sy < y + h; sy += kStripRows) {
        const int rows = (y + h - sy) < kStripRows ? (y + h - sy) : kStripRows;
        const Surface surface = {strip_, x, sy, w, rows};
        renderStrip(surface, scene_, background_, elapsed);

        uint16_t* out = sink_.acquireBuffer();
        const size_t count = static_cast<size_t>(w) * rows;
        for (size_t i = 0; i < count; ++i) out[i] = palette[strip_[i]];
        sink_.setWindow(x, sy, w, rows);
        sink_.push(out, count);
    }
}

}  // namespace gfx
