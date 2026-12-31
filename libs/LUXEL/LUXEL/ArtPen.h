/*
 * LUXEL - helpers of the figure graphics (ActorArt.cpp, SpaceArt.cpp). Internal to the library.
 */
#ifndef LUXEL_ARTPEN_H
#define LUXEL_ARTPEN_H

#include <string.h>

#include "LUXEL/FixedMath.h"
#include "LUXEL/Scene.h"

namespace luxel {
namespace pen {

// ---- Shape list ----------------------------------------------------------------------------------------------------

constexpr uint8_t cGreen = 8, cDkGreen = 9, cBlue = 10, cLtBlue = 12, cPurple = 13;
constexpr uint8_t cBlack = 0, cWhite = 1, cDkGray = 2, cLtGray = 3, cRed = 4, cDkRed = 5, cOrange = 6, cYellow = 7;
constexpr uint8_t cDkBlue = 11, cBrown = 14, cPink = 15;

// Collects the shapes of a figure. Coordinates are signed, relative to a base point inside the element and scaled by k/256;
// what would lie outside the element is cut off.
struct Pen {
    ArtShape* out;
    int max;
    int ox, oy;  // base point in the element
    int k = 256;
    int n = 0;

    int sx(int x) const { return ox + (x * k + 128) / 256; }
    int sy(int y) const { return oy + (y * k + 128) / 256; }

    void put(uint8_t op, uint8_t color, int x, int y, int w, int h, uint8_t fx = 0, uint8_t color2 = 0) {
        if (n >= max) return;
        out[n++] = ArtShape{op, color, static_cast<uint8_t>(pvClamp(x, 0, 255)), static_cast<uint8_t>(pvClamp(y, 0, 255)),
                            static_cast<uint8_t>(pvClamp(w, 0, 255)), static_cast<uint8_t>(pvClamp(h, 0, 255)), fx, color2};
    }
    // A shape in the box from (x, y) with the size (w, h).
    void box(ShapeKind kind, uint8_t color, int x, int y, int w, int h, uint8_t fx = 0) {
        int x0 = sx(x), y0 = sy(y);
        int x1 = sx(x + w), y1 = sy(y + h);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 <= x0 || y1 <= y0) return;
        put(static_cast<uint8_t>(kind), color, x0, y0, x1 - x0, y1 - y0, fx);
    }
    void rect(uint8_t color, int x, int y, int w, int h, uint8_t fx = 0) { box(ShapeKind::Rect, color, x, y, w, h, fx); }
    void ell(uint8_t color, int cx, int cy, int rx, int ry, uint8_t fx = 0) { box(ShapeKind::Ellipse, color, cx - rx, cy - ry, 2 * rx, 2 * ry, fx); }
    void line(uint8_t color, int x0, int y0, int x1, int y1, int thick = 1, uint8_t fx = 0) {
        const int t = pvClamp((thick * k + 128) / 256, 1, 4);
        put(static_cast<uint8_t>(static_cast<uint8_t>(ShapeKind::Line) | ((t - 1) << 5)), color, sx(x0), sy(y0), sx(x1), sy(y1), fx);
    }
};

// len units in the direction of angle (256 per turn), 0 = down, 64 = forward (right).
inline int along(int len, int angle) {
    return (len * sinQ14(angle & 255) + 8192) >> 14;
}
inline int down(int len, int angle) {
    return (len * cosQ14(angle & 255) + 8192) >> 14;
}
// A swing of the amplitude amp with the phase t.
inline int swing(int amp, int t) {
    return along(amp, t);
}

inline uint32_t size(int w, int h) {
    return static_cast<uint32_t>(w) | (static_cast<uint32_t>(h) << 16);
}

inline bool is(const char* a, const char* b) {
    return strcmp(a, b) == 0;
}

// An element around a box with a margin for what overhangs it.
inline void figureAround(Scene& scene, const SceneRect& b, int margin, FigureFn fn, uint32_t p0, uint32_t p1, int scale = 1) {
    const int w = b.w + 2 * margin, h = b.h + 2 * margin;
    if (w > 255 || h > 255 || b.w <= 0 || b.h <= 0) return;
    scene.figure(b.x - margin * scale, b.y - margin * scale, w * scale, h * scale, fn, p0, p1, scale);
}

}  // namespace pen
}  // namespace luxel

#endif /* LUXEL_ARTPEN_H */
