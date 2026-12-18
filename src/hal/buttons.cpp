#include "src/hal/buttons.h"

#include <driver/gpio.h>
#include <Log/Log.h>

#include "app_config.h"  // APP_BUTTON_PIN_* (h/app_config.h)
#include "src/core/input/debounce.h"
#include "src/core/input/single_press.h"
#include "src/core/input/virtual_buttons.h"

namespace buttons {

namespace {

constexpr int kPins[kCount] = {APP_BUTTON_PIN_L, APP_BUTTON_PIN_M, APP_BUTTON_PIN_R};
constexpr const char* kNames[kCount] = {"L", "M", "R"};

input::Debouncer g_debounce[kCount];
input::SinglePress g_single;               // single presses of the real buttons, counted on release (F10)
input::VirtualButtons g_virtual(kPollMs);  // presses and holds injected by the serial console
uint8_t g_virtualHeld = 0;                 // virtual hold of the last poll()

}  // namespace

void init() {
    gpio_config_t cfg = {};
    cfg.mode = GPIO_MODE_INPUT;
    cfg.pull_up_en = GPIO_PULLUP_DISABLE;  // GPIO34/35/39 have none; the external 10 kOhm pulls up
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type = GPIO_INTR_DISABLE;
    for (int i = 0; i < kCount; ++i) cfg.pin_bit_mask |= 1ULL << kPins[i];
    const esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        Log::error << "buttons: gpio_config failed: " << esp_err_to_name(err) << Log::endd;
        return;
    }
    Log::info << "buttons: L=GPIO" << kPins[0] << " M=GPIO" << kPins[1] << " R=GPIO" << kPins[2]
              << " (poll " << static_cast<unsigned long>(kPollMs) << " ms, pressed = LOW)" << Log::endd;
}

uint8_t poll() {
    uint8_t heldReal = 0;  // debounced state of the real buttons
    bool anyDown = false;  // a real button is down (raw) or still counted as held (debounced)
    for (int i = 0; i < kCount; ++i) {
        const bool low = gpio_get_level(static_cast<gpio_num_t>(kPins[i])) == 0;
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
