// Pet model (see pet.h): state names and the translator to the picture ID.
#include "src/core/pet/pet.h"

namespace pet {

namespace {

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
        case State::Happy: return visu::ImageState::Happy;
        default: return visu::ImageState::Normal;  // Normal (egg, hatch and the endings never get here)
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
        case State::EggHatch: return "PET_EGG_HATCH";
        case State::Happy: return "PET_HAPPY";
    }
    return "?";
}

void Pet::start(Species species) {
    hasPet_ = true;
    species_ = species;
    stage_ = Stage::Egg;
    state_ = State::Egg;
}

void Pet::reset() {
    hasPet_ = false;
    species_ = Species::Cat;
    stage_ = Stage::Egg;
    state_ = State::Egg;
}

void Pet::set(Stage stage, State state) {
    if (!hasPet_) return;
    stage_ = stage;
    state_ = state;
}

visu::ImageId imageId(const Pet& pet) {
    const visu::ImageSpecies species = static_cast<visu::ImageSpecies>(pet.species());  // same order
    if (!pet.hasPet()) return visu::eggImage(visu::ImageSpecies::Cat);
    if (pet.state() == State::EggHatch) return visu::eggHatchImage(species);
    if (pet.state() == State::Egg || pet.stage() == Stage::Egg) return visu::eggImage(species);
    if (pet.state() == State::DeadGhost) return visu::ghostImage(species);
    if (pet.state() == State::DeadAngel) return visu::angelImage(species);
    return visu::livingImage(species, imageStageOf(pet.stage()), imageStateOf(pet.state()));
}

}  // namespace pet
