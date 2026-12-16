// Pet model (see pet.h): PoC 2 timeline, state names and the translator to the picture ID.
#include "src/core/pet/pet.h"

namespace pet {

namespace {

struct TimelineEntry {
    Stage stage;
    State state;
    uint32_t durationMs;  // time until the next entry; 0 for the last one (the end)
};

// PoC 2 TIMELINE (state machine tools/html-helper/poc2_state_machine.md, pet level): the egg lies for
// kEggMs, hatches for kHatchMs, then every stage and, in ADULT, every living state follows for kGrowMs
// each, then the ghost. This is a demo, not game logic: later PoCs replace it by the game core (values,
// rules, events); until then Pet::advance() just walks the list.
constexpr TimelineEntry kTimeline[] = {
    {Stage::Egg, State::Egg, kEggMs},
    {Stage::Egg, State::EggHatch, kHatchMs},
    {Stage::Baby, State::Normal, kGrowMs},
    {Stage::Child, State::Normal, kGrowMs},
    {Stage::Teen, State::Normal, kGrowMs},
    {Stage::Adult, State::Normal, kGrowMs},
    {Stage::Adult, State::Tired, kGrowMs},
    {Stage::Adult, State::Hungry, kGrowMs},
    {Stage::Adult, State::Sick, kGrowMs},
    {Stage::Adult, State::Bored, kGrowMs},
    {Stage::Adult, State::Dirty, kGrowMs},
    {Stage::Adult, State::Sleeping, kGrowMs},
    {Stage::Adult, State::Eating, kGrowMs},
    {Stage::Adult, State::Bath, kGrowMs},
    {Stage::Adult, State::Medicine, kGrowMs},
    {Stage::Adult, State::Refuse, kGrowMs},
    {Stage::Adult, State::Evolution, kGrowMs},
    {Stage::Grand, State::Normal, kGrowMs},
    {Stage::Grand, State::DeadGhost, 0},  // the end; the angel is not reachable in PoC 2
};
constexpr uint8_t kTimelineLength = sizeof(kTimeline) / sizeof(kTimeline[0]);
constexpr uint8_t kLastEntry = kTimelineLength - 1;
static_assert(kTimelineLength == 2 + kGrowEntries + 1, "egg, hatch, kGrowEntries grow entries, ghost");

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
    }
    return "?";
}

void Pet::start(Species species) {
    hasPet_ = true;
    species_ = species;
    entry_ = 0;
    elapsedMs_ = 0;
    stage_ = kTimeline[0].stage;
    state_ = kTimeline[0].state;
}

void Pet::reset() {
    hasPet_ = false;
    species_ = Species::Cat;
    entry_ = 0;
    elapsedMs_ = 0;
    stage_ = Stage::Egg;
    state_ = State::Egg;
}

uint16_t Pet::advance(uint32_t ms) {
    if (!hasPet_ || entry_ >= kLastEntry) return 0;
    uint64_t time = static_cast<uint64_t>(elapsedMs_) + ms;  // 64 bit: elapsed + a huge ms must not wrap
    uint16_t changes = 0;
    while (entry_ < kLastEntry && time >= kTimeline[entry_].durationMs) {
        time -= kTimeline[entry_].durationMs;
        ++entry_;
        ++changes;
    }
    elapsedMs_ = entry_ >= kLastEntry ? 0 : static_cast<uint32_t>(time);  // the rest is below the duration of the entry
    stage_ = kTimeline[entry_].stage;
    state_ = kTimeline[entry_].state;
    return changes;
}

uint32_t Pet::msToNextChange() const {
    if (!hasPet_ || entry_ >= kLastEntry) return kNever;
    return kTimeline[entry_].durationMs - elapsedMs_;
}

void Pet::force(Stage stage, State state) {
    if (!hasPet_) return;
    stage_ = stage;
    state_ = state;
    entry_ = kLastEntry;
    elapsedMs_ = 0;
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
