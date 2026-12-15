// Pet model of the game (namespace pet): species, life stage and pet state (PET_*), plus the
// translator that turns them into the flat picture ID of visu. Platform neutral (no Arduino/IDF,
// no heap, no exceptions); tested on the PC in //tools/fw:test.
//
// PoC 1: the pet has no values and no game rules. step() runs a fixed script that shows every
// stage and every living state once (see pet.cpp). Later PoCs replace the script by the game
// core; the enums, the translator and the interface of Pet stay.
#pragma once

#include <cstdint>

#include "src/visu/image_id.h"

namespace pet {

enum class Species : uint8_t { Cat, Dog, Owl };
enum class Stage : uint8_t { Egg, Baby, Child, Teen, Adult, Grand };

// What the pet is or does right now (PET_* of the state machine). Egg and the two endings stand
// outside the priority order of the living states.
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
    Refuse      // PET_REFUSE
};

// "PET_EGG", "PET_NORMAL", ..., "PET_DEAD_GHOST", "PET_DEAD_ANGEL", "PET_HUNGRY", "PET_TIRED", "PET_REFUSE".
const char* stateName(State state);

class Pet {
public:
    // No pet at the start.
    bool hasPet() const { return hasPet_; }

    // A new pet as an egg (stage Egg, state Egg); starts the PoC script from its beginning.
    void start(Species species);

    // Removes the pet.
    void reset();

    // One step of the PoC 1 script. Returns true if stage or state changed. Does nothing without a
    // pet and at the end of the script (ghost).
    bool step();

    // Set stage and state directly (tests, later PoCs); the script position moves to its end,
    // so step() does nothing afterwards. Needs a pet.
    void force(Stage stage, State state);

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
    uint8_t scriptPos_ = 0;  // index of the current script entry (pet.cpp)
};

// Translator: pet model -> flat picture ID. Egg -> <ART>_EGG, DeadGhost -> <ART>_GHOST,
// DeadAngel -> <ART>_ANGEL, otherwise stage + state (<ART>_<STAGE>_<STATE>). Only meaningful with a
// pet; without one the result is CAT_EGG.
visu::ImageId imageId(const Pet& pet);

}  // namespace pet
