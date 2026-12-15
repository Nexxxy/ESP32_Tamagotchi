// LUXEL - rasterizer, non-generic part (see LUXEL/Raster.h).

#include "LUXEL/Raster.h"

namespace luxel {
namespace raster {

PixelRect covering(fx minX, fx minY, fx maxX, fx maxY, int w, int h) {
    // Pixel i has its center at i*256+128: i >= ceil((min-128)/256), i <= floor((max-128)/256).
    PixelRect r;
    r.x0 = pvMax(0, fxCeil(clampCoord(minX) - kFxHalf));
    r.y0 = pvMax(0, fxCeil(clampCoord(minY) - kFxHalf));
    r.x1 = pvMin(w - 1, fxFloor(clampCoord(maxX) - kFxHalf));
    r.y1 = pvMin(h - 1, fxFloor(clampCoord(maxY) - kFxHalf));
    return r;
}

void pixel(const RasterTarget& t, int x, int y, uint8_t c, uint8_t tag) {
    put(t, x, y, c, tag);
}

void hspan(const RasterTarget& t, int x0, int x1, int y, uint8_t c, uint8_t tag) {
    if (y < 0 || y >= t.h) return;
    if (x0 > x1) {
        const int s = x0;
        x0 = x1;
        x1 = s;
    }
    x0 = pvMax(x0, 0);
    x1 = pvMin(x1, t.w - 1);
    for (int x = x0; x <= x1; ++x) put(t, x, y, c, tag);
}

void fillRect(const RasterTarget& t, int x, int y, int w, int h, uint8_t c, uint8_t tag) {
    if (w <= 0 || h <= 0) return;
    // Clamp in 64 bit: x + w must not overflow.
    const int64_t x1 = pvMin<int64_t>(static_cast<int64_t>(x) + w - 1, t.w - 1);
    const int64_t y1 = pvMin<int64_t>(static_cast<int64_t>(y) + h - 1, t.h - 1);
    for (int64_t yy = pvMax(y, 0); yy <= y1; ++yy) {
        for (int64_t xx = pvMax(x, 0); xx <= x1; ++xx) {
            put(t, static_cast<int>(xx), static_cast<int>(yy), c, tag);
        }
    }
}

void line(const RasterTarget& t, int x0, int y0, int x1, int y1, uint8_t c, uint8_t tag) {
    // Bresenham; endpoints clamped to a range around the buffer (limits the number of steps).
    const int lim = 4096;
    x0 = pvClamp(x0, -lim, lim);
    y0 = pvClamp(y0, -lim, lim);
    x1 = pvClamp(x1, -lim, lim);
    y1 = pvClamp(y1, -lim, lim);
    const int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    const int dy = -(y1 > y0 ? y1 - y0 : y0 - y1);
    const int sx = x0 < x1 ? 1 : -1;
    const int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put(t, x0, y0, c, tag);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void fillEllipse(const RasterTarget& t, fx cx, fx cy, fx rx, fx ry, uint8_t c, uint8_t tag) {
    ellipse(t.w, t.h, cx, cy, rx, ry, [&](int x, int y, int, int) { put(t, x, y, c, tag); });
}

void fillCapsule(const RasterTarget& t, fx x0, fx y0, fx x1, fx y1, fx r0, fx r1, uint8_t c, uint8_t tag) {
    capsule(t.w, t.h, x0, y0, x1, y1, r0, r1, [&](int x, int y, int, int) { put(t, x, y, c, tag); });
}

void fillPolygon(const RasterTarget& t, const fx* xy, int n, uint8_t c, uint8_t tag) {
    polygon(t.w, t.h, xy, n, [&](int x, int y, int, int) { put(t, x, y, c, tag); });
}

}  // namespace raster
}  // namespace luxel
