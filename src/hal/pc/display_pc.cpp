// PC simulator version of the display HAL: the strips of the renderer go into a 280x240 frame buffer (display_pc.h).
#include "src/hal/display.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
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
int64_t g_sleptAtMs = 0;  // real time of sleep() (diagnostics only)

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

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

// The simulator has no pins: the backlight follows the simulated state, the other levels are fixed (idle levels of the panel pins).
void formatPins(char* out, size_t size) {
    std::snprintf(out, size, "bl=%d rst=1 dc=0 cs=1 bl_out=%d", g_state.backlight ? 1 : 0, g_state.backlight ? 1 : 0);
}

void formatRegs(char* out, size_t size) { std::snprintf(out, size, "n/a (simulator)"); }

void formatSpi(char* out, size_t size) { std::snprintf(out, size, "spi3 n/a (simulator)"); }

// Diagnostics of the serial command "disp": the simulator has no pads; the fill goes into the frame buffer, the rest has no effect.
bool Display::diagFill(uint16_t word) {
    if (!ready_ || asleep_) return false;
    for (uint16_t& pixel : g_state.pixels) pixel = word;
    ++g_state.sends;
    return true;
}

bool Display::diagReinit() {
    if (!ready_ || asleep_) return false;
    std::memset(g_state.pixels, 0, sizeof(g_state.pixels));
    setBacklight(true);
    ++g_state.sends;
    return true;
}

void Display::diagBacklightDrive() { setBacklight(true); }

int Display::diagRestoreSpiPads() { return 0; }

void Display::backlightOnWhenSent() {
    if (!ready_ || asleep_) return;
    setBacklight(true);  // the simulator sends synchronously, nothing to wait for
}

void Display::sleep() {
    if (!ready_ || asleep_) return;
    char pins[64];
    formatPins(pins, sizeof(pins));
    Log::info << "display: sleep pins " << pins << Log::endd;
    setBacklight(false);
    asleep_ = true;
    g_state.asleep = true;
    g_sleptAtMs = nowMs();
}

void Display::wake() {
    if (!ready_ || !asleep_) return;
    asleep_ = false;
    g_state.asleep = false;  // the backlight stays off until backlightOnWhenSent() (like the real display)
    char pins[64];
    formatPins(pins, sizeof(pins));
    Log::info << "display: wake slept_ms=" << static_cast<long>(nowMs() - g_sleptAtMs) << " pins " << pins << Log::endd;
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
