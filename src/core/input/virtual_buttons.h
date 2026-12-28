// Virtual buttons (namespace input): lets the serial console press and hold buttons the same way the real
// buttons are read. Platform neutral, header only, no heap. The button drivers (src/hal/buttons.cpp,
// src/hal/pc/buttons_pc.cpp) join them with the real ones through pollButtons(), so a virtual press takes the same
// way as a real one (driver -> events -> ui::Machine, hold detection through input::HoldDetector).
//
// Mask bits are the ones of buttons::mask() (src/hal/buttons.h): L = 1, M = 2, R = 4.
//
//   press(mask)    remembers a press; takePresses() returns it once (at the next poll) and clears it.
//   hold(mask, ms) holds the buttons for exactly ceil(ms / pollMs) polls.
//   step()         call once per poll: returns the mask held virtually in THIS poll and moves the hold on by one poll.
//   pollButtons()  one driver poll; the release of a hold of one button counts as a press, as with a real button (F10).
//
// Text commands (parseButtonCommand), the same notation as the trigger in the button diagram, with a leading '>':
//   >L  >M  >R            press
//   >L+R 5s   >M 6s       hold for n seconds (0 < n <= 600, decimal point allowed, at most 3 decimals, 's' optional)
//   >L+R                  a combination without a duration holds for 5 s
// Keys are case insensitive, the order does not matter (">R+L" is ">L+R"); a repeated or unknown key is an error.
// A single key without a duration is a press, with a duration a hold. No blank between '>' and the keys; the
// duration is the second word.
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/core/input/single_press.h"

namespace input {

constexpr uint8_t kBtnL = 1;
constexpr uint8_t kBtnM = 2;
constexpr uint8_t kBtnR = 4;

constexpr uint32_t kDefaultHoldMs = 5000;
constexpr uint32_t kMaxHoldMs = 600000;

class VirtualButtons {
public:
    // pollMs: the polling period of the driver (buttons::kPollMs).
    explicit constexpr VirtualButtons(uint32_t pollMs) : pollMs_(pollMs == 0 ? 1 : pollMs) {}

    // Remembers a press of the buttons in mask for the next takePresses().
    void press(uint8_t mask) { presses_ = static_cast<uint8_t>(presses_ | mask); }

    // Holds the buttons in mask for ceil(ms / pollMs) polls (at least one); replaces a hold in progress.
    // An empty mask or 0 ms ends a hold in progress.
    void hold(uint8_t mask, uint32_t ms) {
        if (mask == 0 || ms == 0) {
            holdMask_ = 0;
            holdPolls_ = 0;
            return;
        }
        holdMask_ = mask;
        holdPolls_ = static_cast<uint32_t>((static_cast<uint64_t>(ms) + pollMs_ - 1) / pollMs_);
    }

    // Returns the remembered presses once and clears them.
    uint8_t takePresses() {
        const uint8_t p = presses_;
        presses_ = 0;
        return p;
    }

    // One poll of a virtual hold: returns the held mask of this poll (0 when no hold is running) and uses up one poll.
    uint8_t step() {
        if (holdPolls_ == 0) return 0;
        const uint8_t m = holdMask_;
        if (--holdPolls_ == 0) holdMask_ = 0;
        return m;
    }

    // True while a virtual hold has polls left.
    bool holding() const { return holdPolls_ > 0; }

    // Hands a running hold over to a caller that counts time instead of polls (fast_buttons.h): its mask and the time left in ms; the
    // hold ends here. false: none is running.
    bool takeHold(uint8_t& mask, uint32_t& ms) {
        if (holdPolls_ == 0) return false;
        mask = holdMask_;
        const uint64_t left = static_cast<uint64_t>(holdPolls_) * pollMs_;
        ms = left > 0xFFFFFFFFu ? 0xFFFFFFFFu : static_cast<uint32_t>(left);
        holdMask_ = 0;
        holdPolls_ = 0;
        return true;
    }

private:
    uint32_t pollMs_;
    uint8_t presses_ = 0;
    uint8_t holdMask_ = 0;
    uint32_t holdPolls_ = 0;
};

// One poll of a button driver: joins the real buttons and the virtual ones and returns the single presses counted now.
// A virtual hold is part of the grip like a real button (single_press.h): a hold of one button counts as one press when it ends,
// a combination or a second button (real or virtual) gives none, and single.swallow() drops it too. A virtual press without
// a duration counts at once; while another button is held it is only the second button of that grip.
// heldReal, anyDown: as for SinglePress::update() of the real buttons. virtualHeld: set to the virtual hold of this poll.
inline uint8_t pollButtons(SinglePress& single, VirtualButtons& virt, uint8_t heldReal, bool anyDown, uint8_t& virtualHeld) {
    virtualHeld = virt.step();
    uint8_t held = static_cast<uint8_t>(heldReal | virtualHeld);
    uint8_t tapped = virt.takePresses();
    if (held != 0) {
        held = static_cast<uint8_t>(held | tapped);
        tapped = 0;
    }
    return static_cast<uint8_t>(single.update(held, anyDown || virtualHeld != 0) | tapped);
}

// Result of parseButtonCommand().
struct ButtonCommand {
    bool isHold = false;   // false: press, true: hold
    uint8_t mask = 0;      // buttons (kBtnL | kBtnM | kBtnR)
    uint32_t holdMs = 0;   // hold time, only for isHold
};

namespace detail {

inline char upper(char c) { return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c; }

// Parses "L", "M", "R" joined by '+' into a mask, up to a blank or the end; returns the rest or nullptr on an empty part,
// an unknown or a repeated key.
inline const char* parseKeys(const char* s, uint8_t& mask) {
    mask = 0;
    for (;;) {
        uint8_t bit = 0;
        switch (upper(*s)) {
            case 'L': bit = kBtnL; break;
            case 'M': bit = kBtnM; break;
            case 'R': bit = kBtnR; break;
            default: return nullptr;
        }
        if ((mask & bit) != 0) return nullptr;
        mask = static_cast<uint8_t>(mask | bit);
        ++s;
        if (*s == '\0' || *s == ' ') return s;
        if (*s != '+') return nullptr;
        ++s;
    }
}

// Parses "5", "0.25", "12.5s" (seconds, optional trailing 's'/'S', at most 3 decimals) up to the end of the string
// (trailing blanks allowed) into ms; false if invalid or out of range.
inline bool parseSeconds(const char* s, uint32_t& ms) {
    uint32_t whole = 0;
    size_t digits = 0;
    for (; *s >= '0' && *s <= '9'; ++s, ++digits) {
        whole = whole * 10 + static_cast<uint32_t>(*s - '0');
        if (whole > 100000) return false;  // far above the limit, also prevents overflow
    }
    if (digits == 0) return false;
    uint32_t frac = 0;
    if (*s == '.') {
        ++s;
        size_t fracDigits = 0;
        for (; *s >= '0' && *s <= '9'; ++s, ++fracDigits) {
            if (fracDigits >= 3) return false;
            frac = frac * 10 + static_cast<uint32_t>(*s - '0');
        }
        if (fracDigits == 0) return false;
        for (; fracDigits < 3; ++fracDigits) frac *= 10;
    }
    if (*s == 's' || *s == 'S') ++s;
    while (*s == ' ') ++s;
    if (*s != '\0') return false;
    const uint32_t total = whole * 1000 + frac;
    if (total == 0 || total > kMaxHoldMs) return false;
    ms = total;
    return true;
}

}  // namespace detail

// Parses a whole command line (">L", ">r", ">L+R", ">L+R 5s", ">M 6.5"). Returns false on a syntax error; out is only
// written on success.
inline bool parseButtonCommand(const char* text, ButtonCommand& out) {
    if (text == nullptr || text[0] != '>') return false;
    uint8_t mask = 0;
    const char* rest = detail::parseKeys(text + 1, mask);
    if (rest == nullptr) return false;
    while (*rest == ' ') ++rest;
    ButtonCommand cmd;
    cmd.mask = mask;
    if (*rest != '\0') {
        if (!detail::parseSeconds(rest, cmd.holdMs)) return false;
        cmd.isHold = true;
    } else if (mask == kBtnL || mask == kBtnM || mask == kBtnR) {
        cmd.isHold = false;
    } else {
        cmd.isHold = true;
        cmd.holdMs = kDefaultHoldMs;
    }
    out = cmd;
    return true;
}

}  // namespace input
