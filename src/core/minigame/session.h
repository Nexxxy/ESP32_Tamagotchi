// One round of a minigame (namespace minigame): holds the game object in a fixed memory area and runs it through the phases
// Splash -> Play -> Stars -> Done on a fixed step of kStepMs, whatever the frame rate is. The caller feeds it the time and the
// buttons; if frames take longer, the missed steps are caught up (at most 1 s per call), so the game does not slow down.
// Platform neutral: no heap, no exceptions, no clock of its own.
#pragma once

#include <cstdint>

#include "src/core/minigame/minigame.h"

namespace minigame {

enum class Phase : uint8_t { Idle, Splash, Play, Stars, Done };

// Stars for a result: under 40 % one, up to 99 % two, 100 % three.
constexpr uint8_t starsFor(uint8_t scorePercent) { return scorePercent < 40 ? 1 : (scorePercent < 100 ? 2 : 3); }

class Session {
public:
    static constexpr uint32_t kSplashMs = 3000;
    static constexpr uint32_t kStarsMs = 3000;
    static constexpr uint32_t kMaxPlayMs = 65000;  // safety limit, above the longest game (60 s) with its final pose
    static constexpr uint32_t kMaxGapMs = 1000;    // a longer gap between two calls counts as this

    // Creates and starts the game and shows the splash. demo: the game plays itself (Minigame::demoInput()).
    // false (and Idle) if the game cannot be created. A running round is dropped.
    bool start(const Entry& entry, uint32_t seed, bool demo, uint64_t nowUs);
    // Brings the round up to nowUs. held / pressed: buttons now and buttons that went down since the last call. A press that comes
    // in before the next step is due is kept for it; presses during the splash do not count. true: something moved or the phase
    // changed, a new frame makes sense.
    bool advance(uint64_t nowUs, uint8_t held, uint8_t pressed);
    // Ends the round at once, without a result.
    void stop();

    Phase phase() const { return phase_; }
    bool active() const { return phase_ == Phase::Splash || phase_ == Phase::Play || phase_ == Phase::Stars; }
    // The game of the round, nullptr when Idle.
    const Entry* entry() const { return entry_; }
    // Picture of the game (empty when Idle).
    void describe(Stage& stage) const;
    // Result so far; final from the phase Stars on, all zero when Idle.
    Outcome outcome() const;
    // 1..3 in the phases Stars and Done, else 0.
    uint8_t stars() const;

private:
    bool tick(uint8_t held);
    void enter(Phase phase);

    alignas(kArenaAlign) unsigned char arena_[kArenaSize] = {};
    Minigame* game_ = nullptr;
    const Entry* entry_ = nullptr;
    uint64_t lastUs_ = 0;
    uint32_t carryUs_ = 0;     // time not yet used up by a step
    uint16_t phaseSteps_ = 0;  // steps done in the current phase
    Phase phase_ = Phase::Idle;
    uint8_t pendingPressed_ = 0;
    bool demo_ = false;
};

static_assert(sizeof(Session) <= kArenaSize + 64, "Session grew: check the memory budget");

}  // namespace minigame
