// Order list for the graphics developer: every name the core can put on a minigame screen for which the LUXEL catalog has no graphic
// yet (there LUXEL draws a box with the name, a plain backdrop or the name as title). Informs only: the exit code is always 0.
//
//   bz run //tools/fw:catalog
#include <cstdint>
#include <cstdio>

#include <LUXEL/Actors.h>

#include "src/core/minigame/stage.h"

namespace {

// Title pictures of the games (until the list of the games exists, a fixed text).
constexpr const char* kSplashNames[] = {"ObstacleRun", "SpaceShooter"};

int g_checked = 0;
int g_missing = 0;

void check(const char* kind, const char* name, bool known) {
    ++g_checked;
    if (known) return;
    ++g_missing;
    std::printf("fehlt: %-8s %s\n", kind, name);
}

}  // namespace

int main() {
    for (int i = 0; i < static_cast<int>(minigame::Thing::Count); ++i) {
        const char* name = minigame::nameOf(static_cast<minigame::Thing>(i));
        check("Ding", name, luxel::hasThing(name));
    }
    for (int i = 0; i < static_cast<int>(minigame::Backdrop::Count); ++i) {
        const char* name = minigame::nameOf(static_cast<minigame::Backdrop>(i));
        if (name != nullptr) check("Kulisse", name, luxel::hasBackdrop(name));  // Backdrop::None has no name
    }
    for (const char* name : kSplashNames) check("Splash", name, luxel::hasSplash(name));
    std::printf("Grafik-Bestellliste: %d von %d Namen ohne Grafik\n", g_missing, g_checked);
    return 0;
}
