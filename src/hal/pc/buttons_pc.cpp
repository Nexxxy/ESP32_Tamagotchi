// PC simulator version of the button driver: the "pins" are the keys of the simulator window (pchost::setKey: Left/Down/Right and A/S/D
// for L/M/R, or the script runner). The debouncing, the virtual buttons of the console, the swallowing of the waking press and the fast
// mode are the same code as in the ESP32 version (src/hal/buttons.cpp), only the raw level comes from the key state. The fast mode has no
// timer here: takeFast() takes the samples that are due since the last call (deterministic in virtual time).
#include "src/hal/buttons.h"

#include <Log/Log.h>

#include "app_config.h"  // APP_BUTTON_PIN_* (h/app_config.h)
#include "src/core/input/debounce.h"
#include "src/core/input/fast_buttons.h"
#include "src/core/input/single_press.h"
#include "src/core/input/virtual_buttons.h"
#include "src/platform/pchost.h"

namespace buttons {

namespace {

constexpr const char* kNames[kCount] = {"L", "M", "R"};
constexpr int kPins[kCount] = {APP_BUTTON_PIN_L, APP_BUTTON_PIN_M, APP_BUTTON_PIN_R};  // for the log only
static_assert(kCount == input::kFastKeys, "the fast mode handles the same buttons");

input::Debouncer g_debounce[kCount];
input::VirtualButtons g_virtual(kPollMs);  // presses and holds injected by the console
uint8_t g_virtualHeld = 0;
input::SinglePress g_single;  // single presses of the keys, counted on release (F10)
input::BlockedKeys g_blocked;  // still down since the end of the fast mode

input::FastButtons g_fast;
input::FastVirtual g_fastVirtual;
input::SampleClock g_sampleClock;
bool g_fastOn = false;

uint8_t readDown() {
    uint8_t bits = 0;
    for (int i = 0; i < kCount; ++i) {
        if (pchost::keyDown(i)) bits |= mask(static_cast<Button>(i));
    }
    return bits;
}

}  // namespace

void init() {
    Log::info << "buttons: L=GPIO" << kPins[0] << " M=GPIO" << kPins[1] << " R=GPIO" << kPins[2] << " (poll "
              << static_cast<unsigned long>(kPollMs) << " ms, pressed = LOW)" << Log::endd;
}

uint8_t poll() {
    uint8_t debounced = 0;
    bool anyDown = false;
    for (int i = 0; i < kCount; ++i) {
        const bool low = pchost::keyDown(i);
        g_debounce[i].update(low);
        if (g_debounce[i].pressed()) debounced |= mask(static_cast<Button>(i));
        if (low || g_debounce[i].pressed()) anyDown = true;
    }
    const uint8_t heldReal = g_blocked.filter(debounced);
    return input::pollButtons(g_single, g_virtual, heldReal, anyDown, g_virtualHeld);  // a single press counts on release
}

uint8_t held() {
    uint8_t bits = 0;
    for (int i = 0; i < kCount; ++i) {
        if (g_debounce[i].pressed()) bits |= mask(static_cast<Button>(i));
    }
    return static_cast<uint8_t>(g_virtualHeld | (bits & ~g_blocked.mask));
}

void swallowPress() { g_single.swallow(); }

uint8_t swallowed() { return g_blocked.mask; }

void injectPress(uint8_t buttonMask) { g_virtual.press(buttonMask); }

void injectHold(uint8_t buttonMask, uint32_t ms) { g_virtual.hold(buttonMask, ms); }

void beginFast() {
    if (g_fastOn) return;
    const uint64_t now = pchost::nowUs();
    g_fast.reset(readDown());
    g_fastVirtual.clear();
    uint8_t held = 0;
    uint32_t ms = 0;
    if (g_virtual.takeHold(held, ms)) g_fastVirtual.hold(held, ms, now, false);  // held before the start: no press
    g_virtualHeld = 0;
    g_sampleClock.reset(now);
    g_fastOn = true;
}

void endFast() {
    if (!g_fastOn) return;
    g_fastOn = false;
    input::blockKeys(g_debounce, g_single, g_blocked, static_cast<uint8_t>(readDown() | g_fast.held()));
    g_virtual.takePresses();
    g_virtual.hold(0, 0);
    g_virtualHeld = 0;
    g_fastVirtual.clear();
}

FastState takeFast() {
    FastState state = {0, 0};
    if (!g_fastOn) return state;
    const uint64_t now = pchost::nowUs();
    for (uint32_t n = g_sampleClock.due(now); n > 0; --n) g_fast.sample(readDown());
    state.held = g_fast.held();
    state.pressed = g_fast.takePressed();
    input::feedVirtual(g_virtual, g_fastVirtual, now);
    g_fastVirtual.take(now, state.held, state.pressed);
    return state;
}

const char* name(Button b) { return kNames[static_cast<int>(b)]; }

int pin(Button b) { return kPins[static_cast<int>(b)]; }

}  // namespace buttons
