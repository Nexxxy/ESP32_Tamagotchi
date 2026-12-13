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

// "Never": no phase change will happen (static sprite) / no animation is due.
constexpr uint64_t kNever = UINT64_MAX;

// Animation phase (0-based) of a sprite entry after elapsedUs: (elapsed * fps / 1e6) mod phases.
// The one definition of the phase formula: rendering and change detection both use it.
unsigned animPhase(const SpriteInfo& info, uint64_t elapsedUs);

// Smallest elapsed time (microseconds since the scene start) after elapsedUs at which the
// phase of the entry changes: the start of frame index floor(elapsed * fps / 1e6) + 1, i.e.
// ceil(index * 1e6 / fps). Exact integer math, so the grid of changes does not drift.
// kNever for a static entry (phases <= 1) or fps 0.
uint64_t animNextChangeUs(const SpriteInfo& info, uint64_t elapsedUs);

}  // namespace gfx
