#include "src/hal/buttons.h"

#include <driver/gpio.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <Log/Log.h>

#include "app_config.h"  // APP_BUTTON_PIN_* (h/app_config.h)
#include "src/core/input/debounce.h"
#include "src/core/input/fast_buttons.h"
#include "src/core/input/single_press.h"
#include "src/core/input/virtual_buttons.h"

namespace buttons {

namespace {

constexpr int kPins[kCount] = {APP_BUTTON_PIN_L, APP_BUTTON_PIN_M, APP_BUTTON_PIN_R};
constexpr const char* kNames[kCount] = {"L", "M", "R"};
static_assert(kCount == input::kFastKeys, "the fast mode handles the same buttons");

input::Debouncer g_debounce[kCount];
input::SinglePress g_single;               // single presses of the real buttons, counted on release (F10)
input::VirtualButtons g_virtual(kPollMs);  // presses and holds injected by the serial console
uint8_t g_virtualHeld = 0;                 // virtual hold of the last poll()
input::BlockedKeys g_blocked;              // still down since the end of the fast mode

// Fast mode. g_fast is shared with the callback of the timer (task "esp_timer", possibly on the other core) and only touched under
// g_fastMux; everything else belongs to the loop task.
portMUX_TYPE g_fastMux = portMUX_INITIALIZER_UNLOCKED;
input::FastButtons g_fast;
input::FastVirtual g_fastVirtual;
input::SampleClock g_sampleClock;          // only used if there is no timer
esp_timer_handle_t g_fastTimer = nullptr;  // created once, then kept
bool g_fastOn = false;
bool g_timerRuns = false;

uint8_t readDown() {
    uint8_t bits = 0;
    for (int i = 0; i < kCount; ++i) {
        if (gpio_get_level(static_cast<gpio_num_t>(kPins[i])) == 0) bits |= mask(static_cast<Button>(i));
    }
    return bits;
}

void sampleFast() {
    const uint8_t down = readDown();
    portENTER_CRITICAL(&g_fastMux);
    g_fast.sample(down);
    portEXIT_CRITICAL(&g_fastMux);
}

void onFastTimer(void*) { sampleFast(); }  // no logging here

// Starts the periodic timer; on failure the sampling happens in takeFast() instead.
bool startTimer() {
    if (g_fastTimer == nullptr) {
        esp_timer_create_args_t args = {};
        args.callback = &onFastTimer;
        args.dispatch_method = ESP_TIMER_TASK;
        args.name = "fastbtn";
        args.skip_unhandled_events = true;
        const esp_err_t err = esp_timer_create(&args, &g_fastTimer);
        if (err != ESP_OK) {
            g_fastTimer = nullptr;
            Log::error << "buttons: esp_timer_create failed: " << esp_err_to_name(err) << Log::endd;
            return false;
        }
    }
    const esp_err_t err = esp_timer_start_periodic(g_fastTimer, input::kFastPollMs * 1000ULL);
    if (err != ESP_OK) {
        Log::error << "buttons: esp_timer_start_periodic failed: " << esp_err_to_name(err) << Log::endd;
        return false;
    }
    return true;
}

uint64_t nowUs() { return static_cast<uint64_t>(esp_timer_get_time()); }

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
    uint8_t debounced = 0;  // debounced state of the real buttons
    bool anyDown = false;   // a real button is down (raw) or still counted as held (debounced)
    for (int i = 0; i < kCount; ++i) {
        const bool low = gpio_get_level(static_cast<gpio_num_t>(kPins[i])) == 0;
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
    const uint8_t down = readDown();
    portENTER_CRITICAL(&g_fastMux);
    g_fast.reset(down);
    portEXIT_CRITICAL(&g_fastMux);
    g_fastVirtual.clear();
    uint8_t held = 0;
    uint32_t ms = 0;
    if (g_virtual.takeHold(held, ms)) g_fastVirtual.hold(held, ms, nowUs(), false);  // held before the start: no press
    g_virtualHeld = 0;
    g_sampleClock.reset(nowUs());
    g_fastOn = true;
    g_timerRuns = startTimer();
}

void endFast() {
    if (!g_fastOn) return;
    if (g_timerRuns) esp_timer_stop(g_fastTimer);
    g_timerRuns = false;
    g_fastOn = false;
    portENTER_CRITICAL(&g_fastMux);
    const uint8_t fastHeld = g_fast.held();
    portEXIT_CRITICAL(&g_fastMux);
    input::blockKeys(g_debounce, g_single, g_blocked, static_cast<uint8_t>(readDown() | fastHeld));
    g_virtual.takePresses();
    g_virtual.hold(0, 0);
    g_virtualHeld = 0;
    g_fastVirtual.clear();
}

FastState takeFast() {
    FastState state = {0, 0};
    if (!g_fastOn) return state;
    if (!g_timerRuns) {
        for (uint32_t n = g_sampleClock.due(nowUs()); n > 0; --n) sampleFast();
    }
    portENTER_CRITICAL(&g_fastMux);
    state.held = g_fast.held();
    state.pressed = g_fast.takePressed();
    portEXIT_CRITICAL(&g_fastMux);
    const uint64_t now = nowUs();
    input::feedVirtual(g_virtual, g_fastVirtual, now);
    g_fastVirtual.take(now, state.held, state.pressed);
    return state;
}

const char* name(Button b) { return kNames[static_cast<int>(b)]; }

int pin(Button b) { return kPins[static_cast<int>(b)]; }

}  // namespace buttons
