// PC simulator version of the button driver: the "pins" are the keys of the simulator window (pchost::setKey: Left/Down/Right and A/S/D
// for L/M/R, or the script runner). The debouncing, the virtual buttons of the console and the swallowing of the waking press are the
// same code as in the ESP32 version (src/hal/buttons.cpp), only the raw level comes from the key state.
#include "src/hal/buttons.h"

#include <Log/Log.h>

#include "app_config.h"  // APP_BUTTON_PIN_* (h/app_config.h)
#include "src/core/input/debounce.h"
#include "src/core/input/single_press.h"
#include "src/core/input/virtual_buttons.h"
#include "src/platform/pchost.h"

namespace buttons {

namespace {

constexpr const char* kNames[kCount] = {"L", "M", "R"};
constexpr int kPins[kCount] = {APP_BUTTON_PIN_L, APP_BUTTON_PIN_M, APP_BUTTON_PIN_R};  // for the log only

input::Debouncer g_debounce[kCount];
input::VirtualButtons g_virtual(kPollMs);  // presses and holds injected by the console
uint8_t g_virtualHeld = 0;
input::SinglePress g_single;  // single presses of the keys, counted on release (F10)

}  // namespace

void init() {
    Log::info << "buttons: L=GPIO" << kPins[0] << " M=GPIO" << kPins[1] << " R=GPIO" << kPins[2] << " (poll "
              << static_cast<unsigned long>(kPollMs) << " ms, pressed = LOW)" << Log::endd;
}

uint8_t poll() {
    uint8_t heldReal = 0;
    bool anyDown = false;
    for (int i = 0; i < kCount; ++i) {
        const bool low = pchost::keyDown(i);
        g_debounce[i].update(low);
        if (g_debounce[i].pressed()) heldReal |= mask(static_cast<Button>(i));
        if (low || g_debounce[i].pressed()) anyDown = true;
    }
    uint8_t pressed = g_single.update(heldReal, anyDown);  // a single press counts when the button is released
    pressed |= g_virtual.takePresses();
    g_virtualHeld = g_virtual.step();
    return pressed;
}

uint8_t held() {
    uint8_t bits = g_virtualHeld;
    for (int i = 0; i < kCount; ++i) {
        if (g_debounce[i].pressed()) bits |= mask(static_cast<Button>(i));
    }
    return bits;
}

void swallowPress() { g_single.swallow(); }

void injectPress(uint8_t buttonMask) { g_virtual.press(buttonMask); }

void injectHold(uint8_t buttonMask, uint32_t ms) { g_virtual.hold(buttonMask, ms); }

const char* name(Button b) { return kNames[static_cast<int>(b)]; }

int pin(Button b) { return kPins[static_cast<int>(b)]; }

}  // namespace buttons
