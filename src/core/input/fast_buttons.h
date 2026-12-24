// Fast button handling for the minigames (namespace input). Platform neutral, header only, no heap. The normal driver path debounces for
// 30 ms and counts a press on release (debounce.h, single_press.h); a game needs the press at once. So in the fast mode of the button
// drivers (src/hal/buttons.cpp, src/hal/pc/buttons_pc.cpp: beginFast() .. endFast()) the raw levels of all three buttons are sampled every
// kFastPollMs:
//   FastButtons  the real buttons: the FIRST low sample is a press at once, a button is released only after kReleaseMs high in a row
//                (bounces give no second press). Several buttons are independent of each other.
//   FastVirtual  the virtual buttons of the serial console in the fast mode: they last in real time, not in polls.
//   SampleClock  how many samples are due, for a driver that samples from the loop.
//   BlockedKeys, blockKeys()  what is still held when the fast mode ends counts for nothing: no press, no part of a hold.
//
// Mask bits are the ones of buttons::mask() (src/hal/buttons.h): L = 1, M = 2, R = 4.
#pragma once

#include <cstdint>

#include "src/core/input/debounce.h"
#include "src/core/input/single_press.h"
#include "src/core/input/virtual_buttons.h"

namespace input {

constexpr uint32_t kFastPollMs = 5;
constexpr uint32_t kFastReleaseMs = 20;
constexpr int kFastKeys = 3;

class FastButtons {
public:
    static constexpr uint8_t kReleaseSamples = kFastReleaseMs / kFastPollMs;  // high samples in a row that release a button

    // Start of the fast mode: the buttons in downMask are held, without a press.
    void reset(uint8_t downMask) {
        held_ = static_cast<uint8_t>(downMask & kAllKeys);
        pressed_ = 0;
        for (uint8_t& h : highs_) h = 0;
    }

    // One sample of the raw levels (a set bit: the button reads "pressed").
    void sample(uint8_t downMask) {
        for (int i = 0; i < kFastKeys; ++i) {
            const uint8_t bit = static_cast<uint8_t>(1u << i);
            if ((downMask & bit) != 0) {
                highs_[i] = 0;
                if ((held_ & bit) == 0) {
                    held_ = static_cast<uint8_t>(held_ | bit);
                    pressed_ = static_cast<uint8_t>(pressed_ | bit);
                }
            } else if ((held_ & bit) != 0 && ++highs_[i] >= kReleaseSamples) {
                held_ = static_cast<uint8_t>(held_ & ~bit);
                highs_[i] = 0;
            }
        }
    }

    uint8_t held() const { return held_; }
    // The buttons that went down since the last call (collected until taken).
    uint8_t takePressed() {
        const uint8_t p = pressed_;
        pressed_ = 0;
        return p;
    }

private:
    static constexpr uint8_t kAllKeys = (1u << kFastKeys) - 1;

    uint8_t held_ = 0;
    uint8_t pressed_ = 0;
    uint8_t highs_[kFastKeys] = {};  // high samples in a row of a held button
};

// The virtual buttons while the fast mode runs. Times are real time in microseconds (the clock of the caller).
class FastVirtual {
public:
    static constexpr uint32_t kMinHeldMs = 20;  // one step of a game: a press is seen as held by at least one step

    void clear() {
        pressHeld_ = 0;
        holdMask_ = 0;
        pressed_ = 0;
    }

    // A virtual press: pressed once, held for at least kMinHeldMs.
    void press(uint8_t mask, uint64_t nowUs) {
        pressed_ = static_cast<uint8_t>(pressed_ | mask);
        pressHeld_ = static_cast<uint8_t>(pressHeld_ | mask);
        pressUntilUs_ = nowUs + kMinHeldMs * 1000ULL;
    }

    // Holds the buttons in mask for ms (at least kMinHeldMs); replaces a running hold. asPress: its begin counts as a press of the
    // buttons that were not held before (not for a hold that began before the fast mode). mask 0 ends a running hold.
    void hold(uint8_t mask, uint32_t ms, uint64_t nowUs, bool asPress) {
        if (asPress) pressed_ = static_cast<uint8_t>(pressed_ | (mask & ~(holdMask_ | pressHeld_)));
        holdMask_ = mask;
        holdUntilUs_ = nowUs + (ms < kMinHeldMs ? kMinHeldMs : ms) * 1000ULL;
    }

    // Adds what is held and pressed now to held and pressed. A press or hold whose time is up is reported once more and then dropped,
    // so a game step that is due at any time of it sees it.
    void take(uint64_t nowUs, uint8_t& held, uint8_t& pressed) {
        held = static_cast<uint8_t>(held | pressHeld_ | holdMask_);
        pressed = static_cast<uint8_t>(pressed | pressed_);
        pressed_ = 0;
        if (nowUs >= pressUntilUs_) pressHeld_ = 0;
        if (nowUs >= holdUntilUs_) holdMask_ = 0;
    }

private:
    uint64_t pressUntilUs_ = 0;
    uint64_t holdUntilUs_ = 0;
    uint8_t pressHeld_ = 0;  // held because of a press
    uint8_t holdMask_ = 0;   // held because of a hold
    uint8_t pressed_ = 0;    // not taken yet
};

// Takes the presses and a new hold of the console buttons over into the fast mode.
inline void feedVirtual(VirtualButtons& source, FastVirtual& fast, uint64_t nowUs) {
    uint8_t mask = 0;
    uint32_t ms = 0;
    if (source.takeHold(mask, ms)) fast.hold(mask, ms, nowUs, true);
    const uint8_t presses = source.takePresses();
    if (presses != 0) fast.press(presses, nowUs);
}

// Samples that are due at a fixed period of kFastPollMs, for a driver without a timer.
class SampleClock {
public:
    static constexpr uint32_t kMaxSamples = 2 * FastButtons::kReleaseSamples;  // a longer gap counts as this

    void reset(uint64_t nowUs) { nextUs_ = nowUs + kPeriodUs; }

    // Number of samples due up to nowUs since the last call (or reset()).
    uint32_t due(uint64_t nowUs) {
        uint32_t n = 0;
        while (nowUs >= nextUs_ && n < kMaxSamples) {
            nextUs_ += kPeriodUs;
            ++n;
        }
        if (nowUs >= nextUs_) nextUs_ = nowUs + kPeriodUs;
        return n;
    }

private:
    static constexpr uint64_t kPeriodUs = kFastPollMs * 1000ULL;
    uint64_t nextUs_ = 0;
};

// Buttons that were still down when the fast mode ended: they are not held until they have been let go.
struct BlockedKeys {
    uint8_t mask = 0;

    // debounced: held mask of the debouncers of this poll. Returns it without the blocked buttons; a button that is no longer held is
    // free again.
    uint8_t filter(uint8_t debounced) {
        mask = static_cast<uint8_t>(mask & debounced);
        return static_cast<uint8_t>(debounced & ~mask);
    }
};

// Hands the normal path over at the end of the fast mode: the buttons in downMask are blocked (their debouncers start as pressed), the
// others start fresh, and the grip that is going on or about to start gives no single press.
inline void blockKeys(Debouncer (&debounce)[kFastKeys], SinglePress& single, BlockedKeys& blocked, uint8_t downMask) {
    for (int i = 0; i < kFastKeys; ++i) {
        debounce[i] = Debouncer();
        debounce[i].update((downMask >> i & 1u) != 0);
    }
    blocked.mask = downMask;
    single.swallow();
}

}  // namespace input
