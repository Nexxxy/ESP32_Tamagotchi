// Internal to visu: the scene of the minigame screen (placeholder graphics from LUXEL shapes).
#pragma once

#include <cstdint>

#include "src/visu/visu.h"

namespace luxel {
class Scene;
}

namespace visu {

// Describes the whole minigame picture anew (calls scene.begin(); the scene itself sends only what changed).
void buildMinigame(luxel::Scene& scene, const MinigameView& view, uint32_t nowMs);

}  // namespace visu
