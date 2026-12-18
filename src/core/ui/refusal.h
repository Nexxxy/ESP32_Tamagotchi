// What the player sees of a refusal (namespace ui): whether it gets a result picture (the head shake) and which symbol gives the
// reason. A pure mapping of tama::console::Refusal (src/core/console/console.h), platform neutral; tested on the PC in //tools/fw:test.
//
//   Full (feed: satiety too high)            -> Full          PlayHp -> Weak     PlayFitness -> Tired     PlayHungry -> Hunger
//   BathClean (bath: clean enough)           -> Clean         NoPoop (clean: no heap) -> NoPoo
//   MedicineDeficit (a strong deficit)       -> by the cause: hunger -> Hunger, boredom -> Boredom, dirt -> Dirt
//   MedicineActive (the healing still works) -> Clock         MedicineNotSick -> no symbol, only the head shake
//   LightStillDay (lamp off before dusk)     -> StillDay
//   Egg, NoMinute                            -> Cross
// Every other reason (no life, dead, cake not possible, heap index, lamp already on/off, day care) cannot be reached with the
// three buttons: no result picture, no symbol (the app only logs it).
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

// cause: ActResult::cause (game::Cause), only read for MedicineDeficit.
inline RefusalView refusalView(tama::console::Refusal reason, int cause) {
    using tama::console::Refusal;
    using visu::Symbol;
    switch (reason) {
        case Refusal::Full: return {true, Symbol::Full};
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
        case Refusal::LightStillDay: return {true, Symbol::StillDay};
        case Refusal::Egg:
        case Refusal::NoMinute: return {true, Symbol::Cross};
        default: break;
    }
    return {};
}

}  // namespace ui
