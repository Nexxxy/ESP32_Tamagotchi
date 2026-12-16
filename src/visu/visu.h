// Visualization API of the game: everything visible on the screen, described in game terms.
//
// The game code only says WHAT is shown; the pet rendering library (libs/LUXEL, used only
// by visu.cpp) decides how it looks. No library type appears here. What the library cannot
// do yet is a stub that returns false and changes nothing; no drawing code of our own stands
// in for it. When the library gains a feature, only visu.cpp has to change.
//
// Use: init() once, set what is to be shown, then call tick() at a fixed rate. One screen,
// one global state, not thread-safe (call everything from the loop task). Platform neutral,
// no heap; the output goes into a luxel::SceneOutput (LUXEL/Scene.h, implemented by the display
// HAL), only forward declared here. The picture is composed by the library's scene (room,
// lamp, window, heaps, pet); it sends only what changed since the last tick().
#pragma once

#include <cstdint>

namespace luxel {
class SceneOutput;
}

namespace visu {

enum class Species : uint8_t { Cat, Dog, Owl };
enum class Stage : uint8_t { Baby, Child, Teen, Adult, Senior };
enum class PetState : uint8_t {
    Idle,
    Walking,
    Lying,
    Sick,
    Tired,
    Bored,
    Hungry,
    Sleeping,
    FallingAsleep,
    WakingUp,
    Eating,
    HeadShake,
    Happy,
    TakingPill,
    Bathing,
    Evolving,
    Dead
};
enum class Facing : uint8_t { Right, Left };
enum class EggPhase : uint8_t { Select, Lying, Hatching };
enum class AngelPhase : uint8_t { Flying, Floating };
enum class Sky : uint8_t { Day, Night };  // what the window of the room shows
enum class Symbol : uint8_t { None, Hunger, Boredom, Dirt, Full, Tired, Weak, Clean, NoPoo, StillDay, Clock, Disease, Sick, Zzz };
enum class Menu : uint8_t { None, Action, Food, Status, Difficulty, Confirm, Lock };
enum class Screen : uint8_t { Room, New, ComingSoon, Reset };

// Values of the five status bars, percent (0..100, larger values are shown as 100).
struct StatusValues {
    uint8_t hp;
    uint8_t satiety;
    uint8_t fitness;
    uint8_t fun;
    uint8_t hygiene;
    bool sick;  // the view shows a fever thermometer
};

constexpr uint8_t kMaxPoo = 3;

// ---- Frame ---------------------------------------------------------------------------------

// Binds the output (must outlive all later calls). The next tick() draws the whole screen.
void init(luxel::SceneOutput& output);

// Forces the next tick() to draw the whole screen again (something else wrote to the display).
void invalidate();

// Advances the animations by dtMs and sends what changed to the sink. Returns true if pixels
// were sent (false: nothing changed, not initialized, or the output had no buffer).
bool tick(uint32_t dtMs);

// ---- Pet -----------------------------------------------------------------------------------
// All functions below return true if the request is shown, false if it is not supported yet.

// The pet: species and seed (the same seed gives the same individual with the same library
// version). Expensive when one of them changes, cheap otherwise.
bool setPet(Species species, uint32_t seed);
bool setStage(Stage stage);
bool setPetState(PetState state);
bool setFacing(Facing facing);
bool showEgg(Species species, EggPhase phase);
bool showAngel(Species species, AngelPhase phase);

// ---- Room ----------------------------------------------------------------------------------

bool setSky(Sky sky, uint16_t stars);  // stars: one per angel, visible at night (the room shows at most 4)
bool setLamp(bool on);
bool setPoo(uint8_t count);            // 0..kMaxPoo heaps; the room has space for 2: more shows 2 and returns false
bool setDoorNote(bool shown);          // note on the door (pet is in day care)

// ---- Overlays and screens ------------------------------------------------------------------

bool setStatusBars(const StatusValues& values);  // switches to the status view (icon and bar per value), again: new values
bool showSymbol(Symbol symbol);                 // Symbol::None removes it
bool showMenu(Menu menu, uint8_t cursor);       // cursor: selected entry; Menu::Lock: filled dots
bool showScreen(Screen screen);                 // Screen::Room: back to the room; other screens: not supported yet
bool showText(const char* utf8);                // nullptr or "" removes it

}  // namespace visu
