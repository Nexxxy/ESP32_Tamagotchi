// The symbols of the game (visu::Symbol): the small pictures (32 x 32) that give the reason of a refusal. Kept apart from visu.h so that
// platform-neutral code (the mapping of a refusal to its symbol, src/core/ui/refusal.h) can name them without the LUXEL dependency.
#pragma once

#include <cstdint>

namespace visu {

// Cross: refusal "egg" (LUXEL has no cross yet: drawn as a placeholder from scene elements).
enum class Symbol : uint8_t { None, Hunger, Boredom, Dirt, Full, Tired, Weak, Clean, NoPoo, StillDay, Clock, Disease, Sick, Zzz, Cross };

}  // namespace visu
