// Pet model (see pet.h): PoC 1 script, state names and the translator to the picture ID.
#include "src/core/pet/pet.h"

namespace pet {

namespace {

struct ScriptEntry {
    Stage stage;
    State state;
};

// PoC 1 SCRIPT (state machine tools/html-helper/poc1_state_machine.md): one entry per game tick (5 s),
// every stage and, in ADULT, every living state once. This is a demo, not game logic: later PoCs
// replace it by the game core (values, rules, events); until then Pet::step() just walks the list.
constexpr ScriptEntry kScript[] = {
    {Stage::Egg, State::Egg},
    {Stage::Baby, State::Normal},
    {Stage::Child, State::Normal},
    {Stage::Teen, State::Normal},
    {Stage::Adult, State::Normal},
    {Stage::Adult, State::Tired},
    {Stage::Adult, State::Hungry},
    {Stage::Adult, State::Sick},
    {Stage::Adult, State::Bored},
    {Stage::Adult, State::Dirty},
    {Stage::Adult, State::Sleeping},
    {Stage::Adult, State::Eating},
    {Stage::Adult, State::Bath},
    {Stage::Adult, State::Medicine},
    {Stage::Adult, State::Refuse},
    {Stage::Adult, State::Evolution},
    {Stage::Grand, State::Normal},
    {Stage::Grand, State::DeadGhost},  // the end; the angel is not reachable in PoC 1
};
constexpr uint8_t kScriptLength = sizeof(kScript) / sizeof(kScript[0]);

visu::ImageState imageStateOf(State state) {
    switch (state) {
        case State::Tired: return visu::ImageState::Tired;
        case State::Hungry: return visu::ImageState::Hungry;
        case State::Sick: return visu::ImageState::Sick;
        case State::Bored: return visu::ImageState::Bored;
        case State::Dirty: return visu::ImageState::Dirty;
        case State::Sleeping: return visu::ImageState::Sleeping;
        case State::Eating: return visu::ImageState::Eating;
        case State::Bath: return visu::ImageState::Bath;
        case State::Medicine: return visu::ImageState::Medicine;
        case State::Refuse: return visu::ImageState::Refuse;
        case State::Evolution: return visu::ImageState::Evolution;
        default: return visu::ImageState::Normal;  // Normal (Egg and the endings never get here)
    }
}

visu::ImageStage imageStageOf(Stage stage) {
    switch (stage) {
        case Stage::Child: return visu::ImageStage::Child;
        case Stage::Teen: return visu::ImageStage::Teen;
        case Stage::Adult: return visu::ImageStage::Adult;
        case Stage::Grand: return visu::ImageStage::Grand;
        default: return visu::ImageStage::Baby;  // Baby (Egg never gets here)
    }
}

}  // namespace

const char* stateName(State state) {
    switch (state) {
        case State::Egg: return "PET_EGG";
        case State::Normal: return "PET_NORMAL";
        case State::Sick: return "PET_SICK";
        case State::Bored: return "PET_BORED";
        case State::Dirty: return "PET_DIRTY";
        case State::Sleeping: return "PET_SLEEPING";
        case State::Eating: return "PET_EATING";
        case State::Bath: return "PET_BATH";
        case State::Medicine: return "PET_MEDICINE";
        case State::Evolution: return "PET_EVOLUTION";
        case State::DeadGhost: return "PET_DEAD_GHOST";
        case State::DeadAngel: return "PET_DEAD_ANGEL";
        case State::Hungry: return "PET_HUNGRY";
        case State::Tired: return "PET_TIRED";
        case State::Refuse: return "PET_REFUSE";
    }
    return "?";
}

void Pet::start(Species species) {
    hasPet_ = true;
    species_ = species;
    scriptPos_ = 0;
    stage_ = kScript[0].stage;
    state_ = kScript[0].state;
}

void Pet::reset() {
    hasPet_ = false;
    species_ = Species::Cat;
    scriptPos_ = 0;
    stage_ = Stage::Egg;
    state_ = State::Egg;
}

bool Pet::step() {
    if (!hasPet_ || scriptPos_ + 1 >= kScriptLength) return false;
    ++scriptPos_;
    stage_ = kScript[scriptPos_].stage;
    state_ = kScript[scriptPos_].state;
    return true;
}

void Pet::force(Stage stage, State state) {
    if (!hasPet_) return;
    stage_ = stage;
    state_ = state;
    scriptPos_ = kScriptLength - 1;
}

visu::ImageId imageId(const Pet& pet) {
    const visu::ImageSpecies species = static_cast<visu::ImageSpecies>(pet.species());  // same order
    if (!pet.hasPet()) return visu::eggImage(visu::ImageSpecies::Cat);
    if (pet.state() == State::Egg || pet.stage() == Stage::Egg) return visu::eggImage(species);
    if (pet.state() == State::DeadGhost) return visu::ghostImage(species);
    if (pet.state() == State::DeadAngel) return visu::angelImage(species);
    return visu::livingImage(species, imageStageOf(pet.stage()), imageStateOf(pet.state()));
}

}  // namespace pet
