// Stage of a minigame: what is to be seen, as plain data. A minigame fills it, the visualization (src/visu) draws it. It names
// things, actions and backdrops, it never says how they look. Platform neutral: no LUXEL, no visu, no heap.
#pragma once

#include <cstdint>

namespace minigame {

struct Box {
    int16_t x, y, w, h;  // hit box in screen pixels, may lie outside the screen
};

enum class Thing : uint8_t { Runner, Crate, Bird, Stone, Count };
enum class Action : uint8_t { Run, Jump, Land, Duck, Brake, CatchUp, Hit, Win, Lose, Idle, Fly, Announce, Fall, Shatter, Count };
enum class Backdrop : uint8_t { None, Meadow, Count };

constexpr uint8_t kInvulnerable = 1;  // Actor::flags

// Names the graphics catalog knows ("Runner", "Jump", "Meadow"); static strings. Backdrop::None and values out of range: nullptr.
const char* nameOf(Thing thing);
const char* nameOf(Action action);
const char* nameOf(Backdrop backdrop);

struct Actor {
    uint8_t id;        // keeps the same thing for as long as it is on the stage (the graphics keep its animation state by it)
    Thing thing;
    Action action;
    uint8_t progress;  // of the action, 0..255, for actions with a known length (jump, fall)
    uint8_t flags;     // kInvulnerable
    Box box;
};

struct Stage {
    static constexpr uint8_t kMaxActors = 12;

    Backdrop backdrop = Backdrop::None;
    uint32_t scroll = 0;       // pixels the ground has moved to the left so far
    int16_t groundY = 192;     // y of the ground line
    uint8_t hearts = 0, maxHearts = 0;
    int8_t timePercent = -1;   // time left, < 0: no bar
    uint8_t count = 0;         // used entries of actors
    Actor actors[kMaxActors] = {};  // in drawing order

    // Back to an empty stage (the defaults above).
    void clear();
    // Appends an actor; false (nothing changes) if the stage is full.
    bool add(const Actor& actor);
};

}  // namespace minigame
