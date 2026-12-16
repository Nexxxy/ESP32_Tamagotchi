// Pet model of the game (namespace pet): species, life stage and pet state (PET_*), plus the
// translator that turns them into the flat picture ID of visu. Platform neutral (no Arduino/IDF,
// no heap, no exceptions); tested on the PC in //tools/fw:test.
//
// PoC 2: the pet has no values and no game rules. It follows a fixed timeline (see pet.cpp): every
// entry has a duration (egg 5 s, hatching 2.1 s, then 10 s each) and advance(ms) moves along it by any
// amount of time, so the normal game tick and the catch-up after a sleep use the same call. Later PoCs
// replace the timeline by the game core; the enums, the translator and the interface of Pet stay.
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

// Durations of the timeline entries.
constexpr uint32_t kEggMs = 5000;    // the egg lies in the room
constexpr uint32_t kHatchMs = 2100;  // hatching: the LUXEL animation Hatching, 3 phases x 700 ms (libs/LUXEL/States.cpp)
constexpr uint32_t kGrowMs = 10000;  // every further entry
// Number of kGrowMs entries: baby, child, teen, adult (normal, tired, hungry, sick, bored, dirty, sleeping, eating,
// bath, medicine, refuse, evolution), grand normal. The ghost after them has no duration (the end).
constexpr uint8_t kGrowEntries = 16;
// Time from the start until the pet is a ghost.
constexpr uint32_t kTimeToEndMs = kEggMs + kHatchMs + kGrowEntries * kGrowMs;

class Pet {
public:
    // msToNextChange() result without a pet or at the end of the timeline.
    static constexpr uint32_t kNever = UINT32_MAX;

    // No pet at the start.
    bool hasPet() const { return hasPet_; }

    // A new pet as an egg (stage Egg, state Egg); starts the timeline from its beginning.
    void start(Species species);

    // Removes the pet.
    void reset();

    // Moves the timeline forward by ms: goes on through as many entries as the time covers (the rest
    // stays in the current entry). One call with T gives exactly the same pet as several calls whose
    // times add up to T. Returns the number of changes (entries passed); 0 without a pet, at the end
    // and for ms = 0.
    uint16_t advance(uint32_t ms);

    // Time until the next change (rest of the current entry); kNever without a pet and at the end.
    uint32_t msToNextChange() const;

    // Set stage and state directly (tests, later PoCs); the timeline moves to its end, so advance()
    // does nothing afterwards. Needs a pet.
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
    uint8_t entry_ = 0;      // index of the current timeline entry (pet.cpp)
    uint32_t elapsedMs_ = 0;  // time spent in the current entry (below its duration)
};

// Translator: pet model -> flat picture ID. Egg -> <ART>_EGG, EggHatch -> <ART>_EGG_HATCH,
// DeadGhost -> <ART>_GHOST, DeadAngel -> <ART>_ANGEL, otherwise stage + state (<ART>_<STAGE>_<STATE>).
// Only meaningful with a pet; without one the result is CAT_EGG.
visu::ImageId imageId(const Pet& pet);

}  // namespace pet
