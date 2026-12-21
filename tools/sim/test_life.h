// Test helper: a game life on the pet level (game::Pet with rules, no console), for the off time and level Leicht tests.
#pragma once

#include <cstdint>
#include <functional>

#include "src/core/balance/balance_gen.h"
#include "src/core/game/game.h"
#include "src/core/rng/rng.h"

namespace tama {
namespace test {

// A pet with the default balancing (level as given), started at startClock (minute of the day). The rules and the random generator
// belong to the object, so it can neither be copied nor moved (the pet holds pointers to them).
struct Life {
    Balance bal = defaultBalance();
    game::Rules R;
    rng::Mulberry32 rng;
    game::Pet pet;

    explicit Life(int level = 0, int32_t startClock = 600, uint32_t seed = 1, const std::function<void(Balance&)>& tweak = nullptr)
        : rng(seed) {
        bal.schwierigkeit.stufe = level;
        if (tweak) tweak(bal);
        game::compile(bal, R);
        pet.start(R, rng, startClock);
    }
    Life(const Life&) = delete;
    Life& operator=(const Life&) = delete;

    void refill() { pet.hp = pet.satt = pet.fit = pet.spass = pet.hyg = 100; }
    // One minute step like the console does (limit first); refilled: all values back to 100 before it.
    void tick(bool refilled = false) {
        if (refilled) refill();
        pet.clampAll();
        pet.tick();
    }
    void run(int minutes, bool refilled = false) {
        for (int i = 0; i < minutes && pet.alive(); i++) tick(refilled);
    }
    // Ticks until the clock of the last minute step is minuteOfDay (at most 3 days); false if not reached.
    bool runToClock(int32_t minuteOfDay, bool refilled = true) {
        for (int i = 0; i < 3 * game::kMinPerDay && pet.alive(); i++) {
            if (pet.minute() >= 0 && pet.info().mod == minuteOfDay) return true;
            tick(refilled);
        }
        return pet.minute() >= 0 && pet.info().mod == minuteOfDay;
    }
    int32_t clock() const { return pet.info().mod; }
};

inline bool near(double a, double b, double eps = 1e-6) { return a - b < eps && b - a < eps; }

}  // namespace test
}  // namespace tama
