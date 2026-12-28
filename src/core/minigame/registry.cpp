#include "src/core/minigame/registry.h"

#include <cstring>

#include "src/minigames/obstacle_run/obstacle_run.h"
#include "src/minigames/space_shooter/space_shooter.h"

namespace minigame {

namespace {

constexpr Entry kEntries[] = {
    {"obstacle_run", "ObstacleRun", &create<ObstacleRun>},
    {"space_shooter", "SpaceShooter", &create<SpaceShooter>},
};
constexpr size_t kCount = sizeof(kEntries) / sizeof(kEntries[0]);

}  // namespace

size_t count() { return kCount; }

const Entry* at(size_t i) { return i < kCount ? &kEntries[i] : nullptr; }

const Entry* find(const char* id) {
    if (id == nullptr) return nullptr;
    for (const Entry& e : kEntries) {
        if (std::strcmp(e.id, id) == 0) return &e;
    }
    return nullptr;
}

const Entry& pick(uint32_t random32) { return kEntries[random32 % kCount]; }

}  // namespace minigame
