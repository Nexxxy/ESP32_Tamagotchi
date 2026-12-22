// Hold detection for a button combination (namespace input). Platform neutral, header only, no heap:
// the caller samples the debounced state of all buttons at a fixed rate and feeds it into update()
// together with the time that has passed since the previous call.
//
// update() returns true exactly once per grip: when exactly the configured buttons (no other
// button) have been held without interruption for at least the hold time. After that it stays
// silent until the combination was left (any other button state) and is held again. The elapsed
// time saturates at the hold time, so a very long hold cannot overflow the counter. elapsedMs() gives
// the time held so far (for a progress bar), fired() whether the hold time was reached in this grip.
//
// The mask bits are the ones of buttons::mask() (src/hal/buttons.h): L = 1, M = 2, R = 4.
#pragma once

#include <cstdint>

namespace input {

class HoldDetector {
public:
    // buttonMask: the buttons that must be held (and no others); holdMs: required hold time in ms.
    // An empty mask never fires.
    constexpr HoldDetector(uint8_t buttonMask, uint32_t holdMs) : mask_(buttonMask), holdMs_(holdMs) {}

    // heldMask: debounced "held" state of all buttons; dtMs: time since the previous call.
    // Returns true once, when the hold time is reached.
    bool update(uint8_t heldMask, uint32_t dtMs) {
        if (mask_ == 0 || heldMask != mask_) {
            elapsed_ = 0;
            fired_ = false;
            return false;
        }
        if (fired_) return false;
        elapsed_ = (dtMs >= holdMs_ - elapsed_) ? holdMs_ : elapsed_ + dtMs;  // saturating add
        if (elapsed_ < holdMs_) return false;
        fired_ = true;
        return true;
    }

    // Forgets the current grip (the next one counts from zero).
    void reset() {
        elapsed_ = 0;
        fired_ = false;
    }

    // How long the configured buttons have been held without interruption, in ms (0 while they are not held; saturates at holdMs()). For a
    // progress display: valid as of the last update().
    uint32_t elapsedMs() const { return elapsed_; }
    // The required hold time.
    uint32_t holdMs() const { return holdMs_; }
    // The hold time was reached in this grip (update() has returned true for it; false again once the combination is left).
    bool fired() const { return fired_; }

private:
    uint8_t mask_;
    uint32_t holdMs_;
    uint32_t elapsed_ = 0;  // ms the combination has been held (<= holdMs_)
    bool fired_ = false;    // already reported for this grip
};

}  // namespace input
