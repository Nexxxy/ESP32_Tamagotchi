// What the player sees of a refusal (namespace ui): whether it gets a result picture (the head shake) and which symbol gives the
// reason. A pure mapping of tama::console::Refusal (src/core/console/console.h), platform neutral; tested on the PC in //tools/fw:test.
//
//   Full (feed, cake: satiety too high)      -> Full          PlayHp -> Weak     PlayFitness -> Tired     PlayHungry -> Hunger
//   CakeWeak (cake: HP too low, wins over Full when both apply) -> Weak
//   BathClean (bath: clean enough)           -> Clean         NoPoop (clean: no heap) -> NoPoo
//   MedicineDeficit (a strong deficit)       -> by the cause: hunger -> Hunger, boredom -> Boredom, dirt -> Dirt
//   MedicineActive (the healing still works) -> Clock         MedicineNotSick -> no symbol, only the head shake
//   Egg, NoMinute                            -> Cross
// Every other reason (no life, dead, heap index, lamp already on/off, day care) cannot be reached with the three buttons: no result
// picture, no symbol (the app only logs it). Cake is reached with the buttons through the food menu.
//
// A refusal that left the pet asleep (stillAsleep: ActResult::asleep && !woke, only a refused cleaning, i.e. without a heap) shows
// nothing at all: no result picture, no symbol, the screen stays in the room (the app only logs it). A refusal that woke the pet
// (feed, cake, bath, play and medicine wake a sleeping pet even when refused) is shown as usual: the awake pet shakes its head with
// the reason symbol. An executed cleaning wakes a sleeping pet too (and shows its result); a refused one never wakes it.
#pragma once

#include <cstdint>

#include "src/core/console/console.h"
#include "src/core/game/game.h"
#include "src/visu/symbol.h"

namespace ui {

struct RefusalView {
    bool picture = false;                        // the refusal gets the result picture (head shake)
    visu::Symbol symbol = visu::Symbol::None;    // the reason, None: head shake only (or no picture)
};

// cause: ActResult::cause (game::Cause), only read for MedicineDeficit. stillAsleep: the pet slept when the action came and still
// sleeps (ActResult::asleep && !ActResult::woke): nothing is shown.
inline RefusalView refusalView(tama::console::Refusal reason, int cause, bool stillAsleep = false) {
    using tama::console::Refusal;
    using visu::Symbol;
    if (stillAsleep) return {};
    switch (reason) {
        case Refusal::Full: return {true, Symbol::Full};
        case Refusal::CakeWeak:
        case Refusal::PlayHp: return {true, Symbol::Weak};
        case Refusal::PlayFitness: return {true, Symbol::Tired};
        case Refusal::PlayHungry: return {true, Symbol::Hunger};
        case Refusal::BathClean: return {true, Symbol::Clean};
        case Refusal::NoPoop: return {true, Symbol::NoPoo};
        case Refusal::MedicineDeficit:
            switch (cause) {
                case tama::game::kCauseHunger: return {true, Symbol::Hunger};
                case tama::game::kCauseBored: return {true, Symbol::Boredom};
                case tama::game::kCauseDirt: return {true, Symbol::Dirt};
                default: return {true, Symbol::None};
            }
        case Refusal::MedicineActive: return {true, Symbol::Clock};
        case Refusal::MedicineNotSick: return {true, Symbol::None};
        case Refusal::Egg:
        case Refusal::NoMinute: return {true, Symbol::Cross};
        default: break;
    }
    return {};
}

}  // namespace ui
