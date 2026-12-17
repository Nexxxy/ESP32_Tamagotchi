// Game clock (namespace gametime): turns real time into whole game minutes, with a speed factor.
// Platform neutral (no Arduino/IDF, no heap, no exceptions); tested on the PC in //tools/fw:test.
//
// The game core (tama::game::Pet) runs one tick() per game minute. The firmware asks the clock how many
// game minutes are due (take()) and when the next one is due (usToNextMinute(), for a timer):
//
//   real time x factor = game time;  1 game minute = 60 000 000 game-us
//   factor 1 = real time (the default of the firmware), factor 0 = paused, factor 1440 = one day per real minute (maximum)
//
// The time source is injected: every call gets the current real time nowUs (monotonic, microseconds, any
// origin). The sub-minute rest is kept, so calling take() often or once gives the same total minutes.
// Time that has elapsed before a setFactor() is accounted with the OLD factor and stays pending until the
// next take() (the caller does not have to take() before it). If nowUs jumps back it counts as no time.
#pragma once

#include <cstdint>

namespace gametime {

// usToNextMinute() result when no minute will ever be due (factor 0).
constexpr uint64_t kNever = UINT64_MAX;

constexpr uint32_t kMaxFactor = 1440;
constexpr uint64_t kGameUsPerMinute = 60000000ull;

class GameClock {
public:
    // Starts counting from nowUs: nothing pending, the rest is 0. The factor is kept.
    void reset(uint64_t nowUs);

    // Sets the speed factor (0 = paused, values above kMaxFactor are limited to kMaxFactor). The time up to
    // nowUs is accounted with the old factor and stays pending (see above).
    void setFactor(uint32_t factor, uint64_t nowUs);
    uint32_t factor() const { return factor_; }

    // Number of whole game minutes that elapsed since the last take() or reset(); the sub-minute rest is kept.
    // Saturates at UINT32_MAX minutes (a sleep of many years at factor 1440).
    uint32_t take(uint64_t nowUs);

    // Real microseconds from nowUs until the next whole game minute is due (rounded up: a timer at that time
    // finds the minute due); 0 when one is due already; kNever when the factor is 0.
    uint64_t usToNextMinute(uint64_t nowUs) const;

private:
    // Game-us pending at nowUs (saturating): the stored pending value plus the time since lastUs_ at the current factor.
    uint64_t pendingAt(uint64_t nowUs) const;
    // Moves the pending value up to nowUs.
    void accrue(uint64_t nowUs);

    uint32_t factor_ = 1;
    uint64_t lastUs_ = 0;     // real time up to which pendingUs_ is accounted
    uint64_t pendingUs_ = 0;  // game-us accounted but not yet taken (whole minutes and the rest)
};

}  // namespace gametime
