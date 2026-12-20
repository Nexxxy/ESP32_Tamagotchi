// Pet model of the game (namespace pet): species, life stage and pet state (PET_*), plus the
// translator that turns them into the flat picture ID of visu. Platform neutral (no Arduino/IDF,
// no heap, no exceptions); tested on the PC in //tools/fw:test.
//
// PoC 3: the pet has no values, no rules and no time. It only holds what the screen shows: the species
// the player picked and the stage and state that the game core (tama::game::Pet, src/core/game) maps to a
// picture (pet/from_game.h, lookOf()). The app sets them with set() after every game minute; the screen
// machine (src/core/ui) starts and resets the pet.
#pragma once

#include <cstdint>

#include "src/visu/image_id.h"

namespace pet {

enum class Species : uint8_t { Cat, Dog, Owl };
enum class Stage : uint8_t { Egg, Baby, Child, Teen, Adult, Grand };

// What the pet is or does right now (PET_* of the state machine). Egg, EggHatch and the two endings
// stand outside the priority order of the living states.
enum class State : uint8_t {
    Egg,        // PET_EGG
    Normal,     // PET_NORMAL
    Sick,       // PET_SICK
    Bored,      // PET_BORED
    Dirty,      // PET_DIRTY
    Sleeping,   // PET_SLEEPING
    Eating,     // PET_EATING
    Bath,       // PET_BATH
    Medicine,   // PET_MEDICINE
    Evolution,  // PET_EVOLUTION
    DeadGhost,  // PET_DEAD_GHOST: bad ending
    DeadAngel,  // PET_DEAD_ANGEL: good ending
    Hungry,     // PET_HUNGRY
    Tired,      // PET_TIRED
    Refuse,     // PET_REFUSE
    EggHatch    // PET_EGG_HATCH: the egg hatches (stage stays Egg)
};

// "PET_EGG", "PET_NORMAL", ..., "PET_DEAD_GHOST", "PET_DEAD_ANGEL", "PET_HUNGRY", "PET_TIRED", "PET_REFUSE", "PET_EGG_HATCH".
const char* stateName(State state);

// Length of the one-shot LUXEL animations that the app plays (real time) after a stage change.
constexpr uint32_t kHatchMs = 2100;      // hatching: the LUXEL animation Hatching, 3 phases x 700 ms (libs/LUXEL/States.cpp)
constexpr uint32_t kEvolutionMs = 2100;  // evolution: the LUXEL animation Evolving, 3 phases x 700 ms (libs/LUXEL/States.cpp)

// Length of the result of an action (real time; the buttons do nothing while it is shown). It starts when the pet has arrived in the
// room of the action (src/gameplay: petArrived()), the walk there does not count.
constexpr uint32_t kResultMs = 5000;  // feeding, bathing, medicine, playing, cleaning (the game decides; the animations loop endlessly)
constexpr uint32_t kRefuseMs = 2000;  // refusal: head shake with the symbol of the reason (in Home)

class Pet {
public:
    // No pet at the start.
    bool hasPet() const { return hasPet_; }

    // A new pet as an egg (stage Egg, state Egg).
    void start(Species species);

    // Removes the pet.
    void reset();

    // Sets stage and state directly (the app after every game minute, tests). Needs a pet; without one it does nothing.
    void set(Stage stage, State state);

    Species species() const { return species_; }
    Stage stage() const { return stage_; }
    State state() const { return state_; }

    // The pet is at an ending (ghost or angel).
    bool ended() const { return hasPet_ && (state_ == State::DeadGhost || state_ == State::DeadAngel); }

private:
    bool hasPet_ = false;
    Species species_ = Species::Cat;
    Stage stage_ = Stage::Egg;
    State state_ = State::Egg;
};

// Translator: pet model -> flat picture ID. Egg -> <ART>_EGG, EggHatch -> <ART>_EGG_HATCH,
// DeadGhost -> <ART>_GHOST, DeadAngel -> <ART>_ANGEL, otherwise stage + state (<ART>_<STAGE>_<STATE>).
// Only meaningful with a pet; without one the result is CAT_EGG.
visu::ImageId imageId(const Pet& pet);

}  // namespace pet
