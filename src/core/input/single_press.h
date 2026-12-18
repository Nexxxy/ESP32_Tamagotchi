// Single press counted on release (namespace input). Platform neutral, header only, no heap: the caller samples the
// debounced hold state of the real buttons at a fixed rate (the pressed() of the Debouncers) and feeds it into update().
//
// A grip lasts from the first button going down until all buttons are up again. When it ends, update() returns the mask
// of the one button of the grip, however long it was held - but only if no second button was down at any time during
// the grip. A grip with two or more buttons (L+R held for the reset, the hidden menu) gives no single press at all, and
// neither does a button that was released while another one was still held. Non-overlapping presses are separate grips.
//
// swallow() drops the grip that is going on or about to start (the press that woke the device from light sleep): no
// single press comes out of it, not even when the button is released. A grip that is down at the very first update()
// (a button held while the device boots) is swallowed the same way.
//
// The mask bits are the ones of buttons::mask() (src/hal/buttons.h): L = 1, M = 2, R = 4.
#pragma once

#include <cstdint>

namespace input {

class SinglePress {
public:
    // heldMask: debounced "held" state of the real buttons. anyDown: a real button reads down (raw) or is still counted as
    // held (debounced); only used to end a swallowed grip - a button that was released before it was debounced as pressed
    // must not leave the swallow state armed. Returns the mask of the single press counted now (0 = none).
    uint8_t update(uint8_t heldMask, bool anyDown) {
        if (first_) {
            first_ = false;
            if (anyDown) swallowing_ = true;  // held while booting
        }
        if (heldMask != 0) {
            grip_ |= heldMask;
            inGrip_ = true;
        }
        if (swallowing_) {
            if (!anyDown) {  // everything is up: the swallowed grip is over, nothing is reported
                swallowing_ = false;
                grip_ = 0;
                inGrip_ = false;
            }
            return 0;
        }
        if (heldMask == 0 && inGrip_) {  // the grip ends: count it if it was one button only
            const uint8_t grip = grip_;
            grip_ = 0;
            inGrip_ = false;
            return (grip & (grip - 1)) == 0 ? grip : 0;
        }
        return 0;
    }

    // The grip that is going on or about to start gives no single press (until all buttons are up).
    void swallow() { swallowing_ = true; }

private:
    uint8_t grip_ = 0;           // union of the buttons that were down during the current grip
    bool inGrip_ = false;        // a grip is going on
    bool swallowing_ = false;    // the current grip is dropped
    bool first_ = true;          // update() was not called yet
};

}  // namespace input
