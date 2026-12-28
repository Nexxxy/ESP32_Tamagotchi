// The interface every minigame implements (namespace minigame). A minigame is pure game logic: it gets a seed and the buttons of each
// fixed time step, describes what is to be seen as a Stage and reports how well the player did. It knows neither the graphics nor the
// game core. A game is created in a fixed memory area of the Session (session.h) and is never destroyed, so it has to be trivially
// destructible. Platform neutral: no heap, no exceptions.
#pragma once

#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>

#include "src/core/minigame/stage.h"

namespace minigame {

constexpr uint32_t kStepMs = 20;  // length of one game step

// Memory available for one game object. Raise it if a new game needs more (create<T>() checks it at compile time).
constexpr size_t kArenaSize = 128;
constexpr size_t kArenaAlign = 8;

// Buttons of one step. Masks as input::kBtnL / kBtnM / kBtnR (1 / 2 / 4).
struct Input {
    uint8_t held;     // down during this step
    uint8_t pressed;  // just went down
};

struct Setup {
    uint32_t seed;  // same seed and same inputs give the same round
};

struct Outcome {
    uint8_t scorePercent;  // success, 0..100
    uint32_t survivedMs;
    uint8_t hits;
};

class Minigame {
public:
    virtual void start(const Setup& setup) = 0;
    // One step of kStepMs. false: the game is over for good, including its short final pose.
    virtual bool step(const Input& input) = 0;
    virtual void describe(Stage& stage) const = 0;
    virtual Outcome outcome() const = 0;
    // What a good player would press in the next step (demo mode and tests).
    virtual Input demoInput() const = 0;

protected:
    ~Minigame() = default;  // not virtual: a game is never destroyed through this interface
};

struct Entry {
    const char* id;      // code name, e.g. for the console
    const char* splash;  // code name of the splash picture
    // Creates the game in the given memory; nullptr if it does not fit.
    Minigame* (*create)(void* arena, size_t size);
};

// The create function of an Entry for the game class T.
template <typename T>
Minigame* create(void* arena, size_t size) {
    static_assert(sizeof(T) <= kArenaSize, "game object does not fit into the arena");
    static_assert(alignof(T) <= kArenaAlign, "game object needs a stricter alignment than the arena has");
    static_assert(std::is_trivially_destructible<T>::value, "games are never destroyed");
    if (arena == nullptr || size < sizeof(T)) return nullptr;
    return new (arena) T();
}

}  // namespace minigame
