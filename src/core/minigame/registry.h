// The list of the minigames (namespace minigame). A new game is a folder under src/minigames plus one line in registry.cpp.
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/core/minigame/minigame.h"

namespace minigame {

size_t count();
// Game number i, nullptr if there is no such number.
const Entry* at(size_t i);
// Game with this id, nullptr if unknown.
const Entry* find(const char* id);
// Any game, chosen by a random number.
const Entry& pick(uint32_t random32);

}  // namespace minigame
