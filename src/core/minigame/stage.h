// Stage of a minigame: what is to be seen, as plain data. A minigame fills it, the visualization (src/visu) draws it. It names
// things, actions and backdrops, it never says how they look. Platform neutral: no LUXEL, no visu, no heap.
//
// Shots are a list of their own beside the actors: many small things without an id, an action or an animation clock.
#pragma once

#include <cstdint>

namespace minigame {

struct Box {
    int16_t x, y, w, h;  // hit box in screen pixels, may lie outside the screen
};

// PowerUp, Boss and Blast have no game yet; they are named already so that the graphics can be ordered together with the rest.
enum class Thing : uint8_t { Runner, Crate, Bird, Stone, Ship, Flyer, Wobbler, Gunner, Rock, PowerUp, Boss, Blast, Count };
enum class Action : uint8_t { Run, Jump, Land, Duck, Brake, CatchUp, Hit, Win, Lose, Idle, Fly, Announce, Fall, Shatter, Burst, Shoot, Count };
enum class Backdrop : uint8_t { None, Meadow, Space, Count };
enum class ShotKind : uint8_t { Own, Enemy };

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

struct Shot {
    ShotKind kind;
    Box box;  // hit box in screen pixels
};

struct Stage {
    static constexpr uint8_t kMaxActors = 12;
    static constexpr uint8_t kMaxShots = 20;

    Backdrop backdrop = Backdrop::None;
    uint32_t scroll = 0;       // pixels the ground has moved to the left so far
    int16_t groundY = 192;     // y of the ground line
    uint8_t hearts = 0, maxHearts = 0;
    int8_t timePercent = -1;   // time left, < 0: no bar
    uint8_t bombs = 0, maxBombs = 0;  // stock of bombs (maxBombs 0: not shown)
    uint8_t count = 0;         // used entries of actors
    Actor actors[kMaxActors] = {};  // in drawing order
    uint8_t shotCount = 0;     // used entries of shots
    Shot shots[kMaxShots] = {};     // drawn over the actors

    // Back to an empty stage (the defaults above).
    void clear();
    // Appends an actor; false (nothing changes) if the stage is full.
    bool add(const Actor& actor);
    // Appends a shot; false (nothing changes) if the list is full.
    bool addShot(const Shot& shot);
};

}  // namespace minigame
