// Mapping of the game core to the picture state (see from_game.h).
#include "src/core/pet/from_game.h"

namespace pet {

namespace {

Stage stageOf(int coreStage) {
    switch (coreStage) {
        case 1: return Stage::Baby;
        case 2: return Stage::Child;
        case 3: return Stage::Teen;
        case 4: return Stage::Adult;
        case 5: return Stage::Grand;
        default: return Stage::Egg;  // 0 (and anything out of range)
    }
}

}  // namespace

bool restsInSickroom(const tama::game::Pet& core, bool before) {
    if (core.minute() < 0 || !core.alive() || core.stage() == 0 || core.mode() == tama::game::kDaycare) return false;
    return core.medicineActive() || (before && core.asleep());
}

Room roomOf(Overlay overlay, Overlay refused, Room resting) {
    if (overlay == Overlay::Refuse) overlay = refused == Overlay::Refuse ? Overlay::None : refused;  // the room of the refused action
    switch (overlay) {
        case Overlay::Eating: return Room::Kitchen;
        case Overlay::Bath: return Room::Bathroom;
        case Overlay::Medicine: return Room::Sickroom;
        case Overlay::Play:
        case Overlay::PlayWalk: return Room::Playroom;
        case Overlay::Clean: return Room::Utility;
        case Overlay::None:
        case Overlay::Hatching:
        case Overlay::Evolution:
        case Overlay::Refuse:
        case Overlay::DaycareInfo: break;
    }
    return resting;
}

Look lookOf(const tama::game::Pet& core, Overlay overlay, int shownStage) {
    using namespace tama::game;
    const Stage coreStage = stageOf(core.stage());
    const int shown = shownStage >= 0 ? shownStage : core.stage();
    const Stage stage = stageOf(shown);
    // 1. not started: no game minute yet (the console started a life but nothing ran)
    if (core.minute() < 0) return {Stage::Egg, State::Egg};
    // 2. the endings
    if (core.dead()) return {coreStage, State::DeadGhost};
    if (!core.alive()) return {coreStage, State::DeadAngel};
    // 3.-4. egg and hatching
    if (overlay == Overlay::Hatching) return {Stage::Egg, State::EggHatch};
    if (shown == 0) return {Stage::Egg, State::Egg};
    // 5. evolution
    if (overlay == Overlay::Evolution) return {stage, State::Evolution};
    // 5b. the result picture of an action (above sleeping: an action wakes the pet, and the picture shows what happened); Clean,
    // DaycareInfo and PlayWalk have none (only their room, see roomOf()): they fall through to the normal priority
    if (overlay == Overlay::Eating) return {stage, State::Eating};
    if (overlay == Overlay::Bath) return {stage, State::Bath};
    if (overlay == Overlay::Medicine) return {stage, State::Medicine};
    if (overlay == Overlay::Play) return {stage, State::Happy};
    if (overlay == Overlay::Refuse) return {stage, State::Refuse};
    // 6. sleeping
    if (core.mode() == kNightSleep || core.mode() == kNap) return {stage, State::Sleeping};
    // 7. sick
    if (core.sick()) return {stage, State::Sick};
    // 8. deficits from the current values (poop is not mapped: the heaps are visible in the room)
    if (core.deficitNow(kCauseHunger)) return {stage, State::Hungry};
    if (core.deficitNow(kCauseTired)) return {stage, State::Tired};
    if (core.deficitNow(kCauseDirt)) return {stage, State::Dirty};
    if (core.deficitNow(kCauseBored)) return {stage, State::Bored};
    // 9. otherwise normal (the mode daycare has no picture of its own, it counts as awake)
    return {stage, State::Normal};
}

}  // namespace pet
