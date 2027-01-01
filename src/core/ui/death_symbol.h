// Which symbol the room shows beside the ghost (namespace ui): the cause of the death (tama::game::Cause, Pet::cause()). A pure mapping,
// platform neutral; tested on the PC in //tools/fw:test.
//
//   hunger -> Hunger      tired -> Tired      bored -> Boredom      poop, dirt -> Dirt      none or unknown -> Disease
#pragma once

#include "src/core/game/game.h"
#include "src/visu/symbol.h"

namespace ui {

inline visu::Symbol deathSymbol(int cause) {
    using visu::Symbol;
    switch (cause) {
        case tama::game::kCauseHunger: return Symbol::Hunger;
        case tama::game::kCauseTired: return Symbol::Tired;
        case tama::game::kCauseBored: return Symbol::Boredom;
        case tama::game::kCausePoop:
        case tama::game::kCauseDirt: return Symbol::Dirt;
        default: return Symbol::Disease;
    }
}

}  // namespace ui
