// Rasterizer: draws a scene into one strip of palette indices (clipped, in element order).
#pragma once

#include <cstdint>

#include "src/gfx/scene.h"
#include "src/gfx/types.h"

namespace gfx {

// A strip of palette indices (row-major, stride = w) covering the screen rectangle
// [x, x+w) x [y, y+h).
struct Surface {
    uint8_t* px;
    int x, y, w, h;
};

// Fills the strip with the background, then draws every element that intersects it, in
// order. elapsedUs = time since the scene start (selects animation phases).
void renderStrip(const Surface& s, const Scene& scene, Color background, uint64_t elapsedUs);

// Animation phase (0-based) of a sprite entry after elapsedUs: (elapsed * fps / 1e6) mod phases.
unsigned animPhase(const SpriteInfo& info, uint64_t elapsedUs);

}  // namespace gfx
