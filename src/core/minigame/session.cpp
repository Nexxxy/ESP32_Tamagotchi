#include "src/core/minigame/session.h"

namespace minigame {

namespace {

constexpr uint32_t kStepUs = kStepMs * 1000;
constexpr uint32_t kMaxGapUs = Session::kMaxGapMs * 1000;
constexpr uint16_t kSplashSteps = Session::kSplashMs / kStepMs;
constexpr uint16_t kStarsSteps = Session::kStarsMs / kStepMs;
constexpr uint16_t kMaxPlaySteps = Session::kMaxPlayMs / kStepMs;

}  // namespace

bool Session::start(const Entry& entry, uint32_t seed, bool demo, uint64_t nowUs) {
    stop();
    Minigame* game = entry.create != nullptr ? entry.create(arena_, sizeof(arena_)) : nullptr;
    if (game == nullptr) return false;
    game->start(Setup{seed});
    game_ = game;
    entry_ = &entry;
    demo_ = demo;
    lastUs_ = nowUs;
    enter(Phase::Splash);
    return true;
}

void Session::stop() {
    // Games are trivially destructible: forgetting the pointer is enough.
    game_ = nullptr;
    entry_ = nullptr;
    carryUs_ = 0;
    demo_ = false;
    enter(Phase::Idle);
}

void Session::enter(Phase phase) {
    phase_ = phase;
    phaseSteps_ = 0;
    pendingPressed_ = 0;
}

bool Session::advance(uint64_t nowUs, uint8_t held, uint8_t pressed) {
    if (!active()) return false;
    uint64_t elapsed = 0;
    if (nowUs > lastUs_) {
        elapsed = nowUs - lastUs_;
        lastUs_ = nowUs;
    }
    carryUs_ += elapsed > kMaxGapUs ? kMaxGapUs : static_cast<uint32_t>(elapsed);
    // Only presses of a call that finds the run already going count.
    if (phase_ == Phase::Play) pendingPressed_ = static_cast<uint8_t>(pendingPressed_ | pressed);

    bool moved = false;
    while (carryUs_ >= kStepUs && active()) {
        carryUs_ -= kStepUs;
        if (tick(held)) moved = true;
    }
    return moved;
}

bool Session::tick(uint8_t held) {
    ++phaseSteps_;
    switch (phase_) {
        case Phase::Splash:
            if (phaseSteps_ < kSplashSteps) return false;
            enter(Phase::Play);
            return true;
        case Phase::Play: {
            const Input input = demo_ ? game_->demoInput() : Input{held, pendingPressed_};
            pendingPressed_ = 0;  // a press belongs to one step only
            const bool running = game_->step(input);
            if (!running || phaseSteps_ >= kMaxPlaySteps) enter(Phase::Stars);
            return true;
        }
        case Phase::Stars:
            if (phaseSteps_ < kStarsSteps) return false;
            enter(Phase::Done);
            return true;
        default:
            return false;
    }
}

void Session::describe(Stage& stage) const {
    if (game_ == nullptr) {
        stage.clear();
        return;
    }
    game_->describe(stage);
}

Outcome Session::outcome() const { return game_ != nullptr ? game_->outcome() : Outcome{0, 0, 0}; }

uint8_t Session::stars() const {
    return (phase_ == Phase::Stars || phase_ == Phase::Done) ? starsFor(outcome().scorePercent) : 0;
}

}  // namespace minigame
