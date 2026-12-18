// Debouncing of one button (namespace input). Platform neutral, header only, no heap: the caller
// samples the raw pin at a fixed rate (polling) and feeds every sample into update().
//
// The stable state changes only after kStableSamples equal samples in a row that differ from it
// (3 samples at 10 ms = 30 ms). update() returns true exactly once per press (stable change from
// released to pressed); the release is not reported, there is no long press and no auto repeat. The buttons driver
// (src/hal/buttons.cpp) does not use the return value: it feeds pressed() into input::SinglePress (single_press.h),
// which counts a single press on release.
// The first sample only sets the initial state without an event, so a button held while the
// device boots does not count as a press.
#pragma once

#include <cstdint>

namespace input {

class Debouncer {
public:
    static constexpr uint8_t kStableSamples = 3;

    // pressedRaw: the pin reads "pressed" right now. Returns true on a debounced press.
    bool update(bool pressedRaw) {
        if (!initialized_) {
            initialized_ = true;
            pressed_ = pressedRaw;
            count_ = 0;
            return false;
        }
        if (pressedRaw == pressed_) {
            count_ = 0;
            return false;
        }
        if (++count_ < kStableSamples) return false;
        pressed_ = pressedRaw;
        count_ = 0;
        return pressed_;
    }

    // Debounced state (true while the button is held).
    bool pressed() const { return pressed_; }

private:
    bool initialized_ = false;
    bool pressed_ = false;
    uint8_t count_ = 0;  // consecutive samples that differ from pressed_
};

}  // namespace input
