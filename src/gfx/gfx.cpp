#include "src/gfx/gfx.h"

namespace gfx {

void Engine::clear(Color background) {
    pastErrors_ += scene_.errors();
    scene_.reset();
    defining_ = false;
    background_ = background == Color::None ? Color::Black : background;
}

void Engine::beginScene() {
    pastErrors_ += scene_.errors();
    scene_.reset();
    defining_ = true;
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
    sceneStartUs_ = now_();
    renderFull(sceneStartUs_);
}

void Engine::renderFull(uint64_t nowUs) {
    renderRect(0, 0, kScreenW, kScreenH, nowUs);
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

    const uint64_t elapsed = nowUs > sceneStartUs_ ? nowUs - sceneStartUs_ : 0;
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
