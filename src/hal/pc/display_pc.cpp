// PC simulator version of the display HAL: the strips of the renderer go into a 280x240 frame buffer (display_pc.h).
#include "src/hal/display.h"

#include <cstring>
#include <new>

#include <Log/Log.h>

#include "src/hal/pc/display_pc.h"
#include "src/hal/panel.h"

static_assert(display::pc::kWidth == panel::kWidth && display::pc::kHeight == panel::kHeight, "frame buffer size differs from the panel");
static_assert(panel::kHeight % luxel::kStripRows == 0, "screen height must be a multiple of the strip");
static_assert(luxel::kStripPixels == panel::kWidth * luxel::kStripRows, "a strip of the library must be full screen width");

namespace display {

namespace {

pc::State g_state;

}  // namespace

namespace pc {
const State& state() { return g_state; }
}  // namespace pc

struct Display::Impl {
    uint16_t strip[luxel::kStripPixels];
    bool acquired = false;  // acquire() was called and its send() not yet
    int winX = 0, winY = 0, winW = 0, winH = 0;
};

bool Display::init() {
    if (ready_) return true;
    if (impl_ == nullptr) impl_ = new Impl;
    std::memset(g_state.pixels, 0, sizeof(g_state.pixels));  // cleared to black like the real display
    ready_ = true;
    g_state.ready = true;
    setBacklight(true);
    ++g_state.sends;
    return true;
}

void Display::setBacklight(bool on) { g_state.backlight = on; }

void Display::sleep() {
    if (!ready_ || asleep_) return;
    setBacklight(false);
    asleep_ = true;
    g_state.asleep = true;
    Log::info << "display: sleep" << Log::endd;
}

void Display::wake() {
    if (!ready_ || !asleep_) return;
    asleep_ = false;
    g_state.asleep = false;
    setBacklight(true);
    Log::info << "display: wake" << Log::endd;
}

void Display::window(int x, int y, int w, int h) {
    if (impl_ == nullptr) return;
    impl_->winX = x;
    impl_->winY = y;
    impl_->winW = w;
    impl_->winH = h;
}

uint16_t* Display::acquire() {
    if (!ready_ || asleep_) return nullptr;
    impl_->acquired = true;
    return impl_->strip;
}

void Display::giveBackLast() { impl_->acquired = false; }

void Display::release() { ready_ = false; }

bool Display::clearScreen() { return true; }  // init() clears the frame buffer itself

void Display::send(uint16_t* buffer, int pixels) {
    if (!ready_) return;
    Impl& m = *impl_;
    const int expected = m.winW * m.winH;
    if (m.winW <= 0 || m.winH <= 0 || pixels != expected || pixels > luxel::kStripPixels || buffer != m.strip || m.winX < 0 || m.winY < 0 ||
        m.winX + m.winW > panel::kWidth || m.winY + m.winH > panel::kHeight) {
        Log::error << "display: send rejected (count=" << pixels << " window=" << m.winW << "x" << m.winH << ")" << Log::endd;
        giveBackLast();
        return;
    }
    for (int j = 0; j < m.winH; ++j) {
        std::memcpy(&g_state.pixels[(m.winY + j) * panel::kWidth + m.winX], &buffer[j * m.winW], static_cast<size_t>(m.winW) * sizeof(uint16_t));
    }
    m.acquired = false;
    ++g_state.sends;
}

}  // namespace display
