// Button driver (namespace buttons): three buttons L, M, R on GPIO35, GPIO34, GPIO39 (pins in
// h/app_config.h, assignment verified on the device). These pins are input-only without internal
// pull-ups; each button has an external 10 kOhm pull-up to 3.3 V, so the pin reads HIGH released
// and LOW pressed.
//
// Polling, no interrupts: app calls poll() every kPollMs from a scheduler timer. The raw pin
// level is debounced per button (src/core/input/debounce.h). poll() reports a single press when the button is
// RELEASED, however long it was held, and only if no second button was down during the grip
// (src/core/input/single_press.h): a grip with two buttons (L+R held for the reset) gives no single press. No auto
// repeat. The debounced hold state of all buttons is available through held() (for long-press detection,
// src/core/input/hold.h).
//
// Virtual buttons: the serial console (src/commands.cpp, ">R", ">L+R 5s") injects presses and holds with
// injectPress()/injectHold(). poll() joins them with the real ones and held() ORs them into the hold state, so the app
// sees them like the real buttons (src/core/input/virtual_buttons.h): a virtual press counts at once, a virtual hold of
// one button counts as a press when it ends.
//
// Light sleep (src/hal/power): the three pins wake the device while it sleeps (GPIO wakeup, LOW level); the timer
// "buttons" does not wake the device (its polls pile up and run once after the wake). swallowPress() keeps the waking press from counting as a button,
// also when it is released.
//
// Fast mode (minigames): between beginFast() and endFast() the raw pins are sampled every input::kFastPollMs (ESP32: a periodic
// esp_timer of its own, so a slow frame does not delay the sampling; the simulator samples in takeFast()) and a press counts at
// once, not on release (src/core/input/fast_buttons.h). poll() is not called meanwhile; takeFast() takes the state. The virtual
// buttons of the console arrive there, too. A button that is still down (or virtually held) at endFast() counts for nothing afterwards.
#pragma once

#include <cstdint>

namespace buttons {

enum class Button : uint8_t { L = 0, M = 1, R = 2 };
constexpr int kCount = 3;

constexpr uint32_t kPollMs = 10;  // sampling period: 3 equal samples = 30 ms debounce time

// Bit of a button in the mask returned by poll(). (Not named bit(): Arduino.h defines a macro bit().)
constexpr uint8_t mask(Button b) { return static_cast<uint8_t>(1u << static_cast<uint8_t>(b)); }

// Configures the three pins as plain inputs (no pull-up/-down, no interrupt) and logs the pins.
void init();

// Samples all buttons once. Returns a bit mask (mask(Button)) of the single presses counted since the last call: real
// buttons released now after a grip of that one button (any length; a virtual hold counts like a real grip), and presses
// injected by injectPress(). Call every kPollMs.
uint8_t poll();

// Debounced hold state of all buttons as a bit mask (mask(Button)): a bit is set while the button is
// held down (really or by injectHold()). Valid as of the last poll().
uint8_t held();

// The press that woke the device from light sleep must only wake it. After a wake by a button, call this: poll()
// then reports no press of the grip going on (virtual presses still count) until all buttons are up again, so neither the press
// that is still down (and not yet debounced) nor its release counts; a virtual hold in progress is dropped the same way.
// If no button is down at the next poll() it has no effect.
void swallowPress();

// Virtual buttons (serial console). injectPress(): the buttons in the mask count as pressed in the next poll().
// injectHold(): the buttons in the mask count as held for ms (ceil(ms / kPollMs) polls); the end of a hold of one button
// counts as its press. Call from the scheduler task only (the same one that calls poll()).
void injectPress(uint8_t buttonMask);
void injectHold(uint8_t buttonMask, uint32_t ms);

// Fast mode (see above). Call from the loop task only.
struct FastState {
    uint8_t held;     // buttons down now (mask(Button))
    uint8_t pressed;  // buttons that went down since the last takeFast()
};
// Starts the sampling; a button that is down now is held, without a press. Does nothing if it runs already.
void beginFast();
// Ends the sampling and hands back to poll(): pending virtual buttons are dropped, a button that is still down is swallowed (no press,
// no part of a hold) until it is let go. Does nothing without beginFast().
void endFast();
// The state of the fast mode now; all zero without beginFast().
FastState takeFast();
// Buttons that are still down since endFast() and therefore count for nothing (mask(Button)), as of the last poll(). The player is at
// the device nevertheless: for the idle time they are activity.
uint8_t swallowed();

// Name ("L", "M", "R") and GPIO number of a button, for log lines.
const char* name(Button b);
int pin(Button b);

}  // namespace buttons
