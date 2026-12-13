// Rasterizer: draws a scene into one strip of palette indices (clipped, in element order).
#pragma once

#include <cstddef>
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

// One line of a wrapped label: `len` bytes of the text starting at byte `start`.
struct LabelLine {
    uint16_t start;
    uint16_t len;
};

// Wraps an identifier-like label (ASCII, e.g. "ROOM_POO_FRESH") onto lines of limited width,
// as used by the sprite placeholders. A line holds at most charsPerLine characters, or
// narrowChars from line index firstNarrowLine on (room for something drawn at the side).
//   - Pieces end after a '_'. As many whole pieces as fit are packed onto one line.
//   - The '_' at the end of a line is not drawn if only it does not fit ("ICON_" on a
//     4-character line gives "ICON"); the following line starts after it.
//   - A piece longer than a line is split hard at the line width.
// At most maxLines lines are produced (the rest of the text is dropped), and none for a
// capacity of 0 or less. Returns the number of lines written to `out`.
size_t wrapLabel(const char* text, size_t len, int charsPerLine, int narrowChars,
                 size_t firstNarrowLine, LabelLine* out, size_t maxLines);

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
