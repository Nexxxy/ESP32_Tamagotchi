/*
 * LUXEL - procedural images: for each image id a short list of shapes (6 bytes per
 * shape) on its own design grid, which is scaled to the image size when drawing. No
 * bitmaps in flash.
 */
#ifndef LUXEL_ART_H
#define LUXEL_ART_H

#include <stdint.h>

#include "LUXEL/Assets.h"

namespace luxel {

enum class ShapeKind : uint8_t {
    Rect = 0,
    Ellipse,
    TriUp,  // apex at the top (in the box x, y, w, h)
    TriDown,
    TriLeft,
    TriRight,
    Line,  // from (x, y) to (w, h), thickness thick()
    Ring,  // ellipse border, thickness thick()
};

struct ArtShape {
    uint8_t op;  // bits 0..2 kind, 3..4 phase (0: always, n: only phase n-1), 5..6 thickness-1
    uint8_t color;
    uint8_t x, y, w, h;  // grid coordinates

    ShapeKind kind() const { return static_cast<ShapeKind>(op & 7); }
    int phase() const { return ((op >> 3) & 3) - 1; }
    int thick() const { return ((op >> 5) & 3) + 1; }
};

struct ArtDef {
    const ArtShape* shapes;
    uint8_t count;
    uint8_t gridW, gridH;
};

const ArtDef& imageArt(ImageId id);

}  // namespace luxel

#endif /* LUXEL_ART_H */
