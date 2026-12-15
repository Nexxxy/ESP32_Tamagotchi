/*
 * LUXEL - rasterizer for small indexed buffers (clipping, no antialiasing).
 *
 * Coordinates in Q8.8 in buffer space (pixel (i, j) has its center at (i + 0.5 | j + 0.5));
 * a pixel belongs to a shape if its center lies inside it. All primitives clamp
 * their loops to the buffer, and put() checks every address once more: nothing is ever
 * written outside [0, w) x [0, h), not even with wild inputs
 * (centers are clamped to +-4096 px, radii to 0..64 px).
 *
 * Visitor variants (ellipse/capsule/polygon) call f(x, y, nx, ny) for every
 * covered pixel; nx/ny is the position within the part (Q8, -256..256, for lighting).
 * The fill* variants write a fixed index.
 */
#ifndef LUXEL_RASTER_H
#define LUXEL_RASTER_H

#include <stdint.h>

#include "LUXEL/FixedMath.h"

namespace luxel {

// Target buffer: color = palette index per pixel (0 = transparent), tag = optional
// second buffer of the same size (e.g. contour group), nullptr = none.
struct RasterTarget {
    uint8_t* color;
    uint8_t* tag;
    int w;
    int h;
};

namespace raster {

constexpr fx kMaxCoord = 4096 * kFxOne;
constexpr fx kMaxRadius = 64 * kFxOne;

// Inclusive pixel range; empty if x0 > x1 or y0 > y1.
struct PixelRect {
    int x0, y0, x1, y1;
    bool empty() const { return x0 > x1 || y0 > y1; }
};

// Pixels whose centers lie in [minX, maxX] x [minY, maxY], clamped to the buffer.
PixelRect covering(fx minX, fx minY, fx maxX, fx maxY, int w, int h);

inline fx clampCoord(fx v) {
    return pvClamp<fx>(v, -kMaxCoord, kMaxCoord);
}
inline fx clampRadius(fx v) {
    return pvClamp<fx>(v, 0, kMaxRadius);
}

inline void put(const RasterTarget& t, int x, int y, uint8_t c, uint8_t tag) {
    if (static_cast<unsigned>(x) >= static_cast<unsigned>(t.w) || static_cast<unsigned>(y) >= static_cast<unsigned>(t.h) || t.color == nullptr) {
        return;
    }
    const int i = y * t.w + x;
    t.color[i] = c;
    if (t.tag != nullptr) t.tag[i] = tag;
}

inline int normQ8(int64_t d, int64_t r) {
    if (r <= 0) return 0;
    const int64_t v = d * 256 / r;
    return static_cast<int>(pvClamp<int64_t>(v, -256, 256));
}

// Axis-aligned ellipse.
template <class F>
void ellipse(int w, int h, fx cx, fx cy, fx rx, fx ry, F&& f) {
    cx = clampCoord(cx);
    cy = clampCoord(cy);
    rx = clampRadius(rx);
    ry = clampRadius(ry);
    if (rx <= 0 || ry <= 0) return;
    const PixelRect r = covering(cx - rx, cy - ry, cx + rx, cy + ry, w, h);
    if (r.empty()) return;
    const int64_t rx2 = static_cast<int64_t>(rx) * rx;
    const int64_t ry2 = static_cast<int64_t>(ry) * ry;
    const int64_t lim = rx2 * ry2;
    for (int y = r.y0; y <= r.y1; ++y) {
        const int64_t dy = static_cast<int64_t>(y) * kFxOne + kFxHalf - cy;
        const int64_t dy2rx2 = dy * dy * rx2;
        for (int x = r.x0; x <= r.x1; ++x) {
            const int64_t dx = static_cast<int64_t>(x) * kFxOne + kFxHalf - cx;
            if (dx * dx * ry2 + dy2rx2 <= lim) f(x, y, normQ8(dx, rx), normQ8(dy, ry));
        }
    }
}

// Rotated ellipse (radii rx/ry in the system rotated by angle, angle in 1/256
// of a turn). angle = 0 is bit-identical to ellipse(). nx/ny are returned in world direction
// (the light stays at the top left, no matter how the part is rotated).
template <class F>
void ellipseRot(int w, int h, fx cx, fx cy, fx rx, fx ry, int angle, F&& f) {
    if ((angle & 255) == 0) {
        ellipse(w, h, cx, cy, rx, ry, f);
        return;
    }
    cx = clampCoord(cx);
    cy = clampCoord(cy);
    rx = clampRadius(rx);
    ry = clampRadius(ry);
    if (rx <= 0 || ry <= 0) return;
    const int64_t c = cosQ14(angle);
    const int64_t s = sinQ14(angle);
    // Half extent of the rotated ellipse (+1/256 reserve).
    const int64_t rxc = rx * c, rys = ry * s, rxs = rx * s, ryc = ry * c;
    const fx ex = static_cast<fx>(isqrt64(static_cast<uint64_t>(rxc * rxc + rys * rys)) >> 14) + 1;
    const fx ey = static_cast<fx>(isqrt64(static_cast<uint64_t>(rxs * rxs + ryc * ryc)) >> 14) + 1;
    const PixelRect r = covering(cx - ex, cy - ey, cx + ex, cy + ey, w, h);
    if (r.empty()) return;
    const int64_t rx2 = static_cast<int64_t>(rx) * rx;
    const int64_t ry2 = static_cast<int64_t>(ry) * ry;
    const int64_t lim = rx2 * ry2;
    for (int y = r.y0; y <= r.y1; ++y) {
        const int64_t dy = static_cast<int64_t>(y) * kFxOne + kFxHalf - cy;
        for (int x = r.x0; x <= r.x1; ++x) {
            const int64_t dx = static_cast<int64_t>(x) * kFxOne + kFxHalf - cx;
            const int64_t u = (dx * c + dy * s) >> 14;  // rotated back into the ellipse system
            const int64_t v = (dy * c - dx * s) >> 14;
            if (u * u * ry2 + v * v * rx2 <= lim) {
                const int64_t nu = normQ8(u, rx);
                const int64_t nv = normQ8(v, ry);
                f(x, y, static_cast<int>((nu * c - nv * s) >> 14), static_cast<int>((nu * s + nv * c) >> 14));
            }
        }
    }
}

// Capsule: segment (x0,y0)-(x1,y1) with a linearly varying radius r0 -> r1.
template <class F>
void capsule(int w, int h, fx x0, fx y0, fx x1, fx y1, fx r0, fx r1, F&& f) {
    x0 = clampCoord(x0);
    y0 = clampCoord(y0);
    x1 = clampCoord(x1);
    y1 = clampCoord(y1);
    r0 = clampRadius(r0);
    r1 = clampRadius(r1);
    if (r0 <= 0 && r1 <= 0) return;
    const fx rm = pvMax(r0, r1);
    const PixelRect r = covering(pvMin(x0, x1) - rm, pvMin(y0, y1) - rm, pvMax(x0, x1) + rm, pvMax(y0, y1) + rm, w, h);
    if (r.empty()) return;
    const int64_t dx = static_cast<int64_t>(x1) - x0;
    const int64_t dy = static_cast<int64_t>(y1) - y0;
    const int64_t len2 = dx * dx + dy * dy;
    for (int y = r.y0; y <= r.y1; ++y) {
        const int64_t py = static_cast<int64_t>(y) * kFxOne + kFxHalf;
        for (int x = r.x0; x <= r.x1; ++x) {
            const int64_t px = static_cast<int64_t>(x) * kFxOne + kFxHalf;
            int64_t t = 0;  // Q8 (0..256)
            if (len2 > 0) {
                t = ((px - x0) * dx + (py - y0) * dy) * 256 / len2;
                t = pvClamp<int64_t>(t, 0, 256);
            }
            const int64_t qx = x0 + dx * t / 256;
            const int64_t qy = y0 + dy * t / 256;
            const int64_t rad = r0 + (static_cast<int64_t>(r1) - r0) * t / 256;
            const int64_t ex = px - qx;
            const int64_t ey = py - qy;
            if (rad > 0 && ex * ex + ey * ey <= rad * rad) f(x, y, normQ8(ex, rad), normQ8(ey, rad));
        }
    }
}

// Filled polygon (3..8 vertices, xy = x0,y0,x1,y1,...), even-odd rule.
template <class F>
void polygon(int w, int h, const fx* xy, int n, F&& f) {
    if (n < 3 || n > 8 || xy == nullptr) return;
    fx vx[8], vy[8];
    fx minX = 0, minY = 0, maxX = 0, maxY = 0;
    for (int i = 0; i < n; ++i) {
        vx[i] = clampCoord(xy[2 * i]);
        vy[i] = clampCoord(xy[2 * i + 1]);
        if (i == 0) {
            minX = maxX = vx[0];
            minY = maxY = vy[0];
        } else {
            minX = pvMin(minX, vx[i]);
            maxX = pvMax(maxX, vx[i]);
            minY = pvMin(minY, vy[i]);
            maxY = pvMax(maxY, vy[i]);
        }
    }
    const PixelRect r = covering(minX, minY, maxX, maxY, w, h);
    if (r.empty()) return;
    const fx cx = (minX + maxX) / 2;
    const fx cy = (minY + maxY) / 2;
    const fx hx = pvMax<fx>((maxX - minX) / 2, 1);
    const fx hy = pvMax<fx>((maxY - minY) / 2, 1);
    for (int y = r.y0; y <= r.y1; ++y) {
        const fx py = static_cast<fx>(y) * kFxOne + kFxHalf;
        fx xs[8];
        int k = 0;
        for (int i = 0; i < n; ++i) {
            const int j = (i + 1) % n;
            const fx ay = vy[i], by = vy[j];
            if ((ay <= py && py < by) || (by <= py && py < ay)) {
                const int64_t t = static_cast<int64_t>(py - ay);
                xs[k++] = static_cast<fx>(vx[i] + (static_cast<int64_t>(vx[j]) - vx[i]) * t / (by - ay));
            }
        }
        // Sort the intersections (at most 8).
        for (int a = 1; a < k; ++a) {
            const fx v = xs[a];
            int b = a - 1;
            while (b >= 0 && xs[b] > v) {
                xs[b + 1] = xs[b];
                --b;
            }
            xs[b + 1] = v;
        }
        for (int s = 0; s + 1 < k; s += 2) {
            const PixelRect span = covering(xs[s], py, xs[s + 1], py, w, h);
            for (int x = pvMax(span.x0, r.x0); x <= pvMin(span.x1, r.x1); ++x) {
                const fx px = static_cast<fx>(x) * kFxOne + kFxHalf;
                f(x, y, normQ8(px - cx, hx), normQ8(py - cy, hy));
            }
        }
    }
}

// Fixed indices.
void pixel(const RasterTarget& t, int x, int y, uint8_t c, uint8_t tag = 0);
void hspan(const RasterTarget& t, int x0, int x1, int y, uint8_t c, uint8_t tag = 0);
void fillRect(const RasterTarget& t, int x, int y, int w, int h, uint8_t c, uint8_t tag = 0);
void line(const RasterTarget& t, int x0, int y0, int x1, int y1, uint8_t c, uint8_t tag = 0);
void fillEllipse(const RasterTarget& t, fx cx, fx cy, fx rx, fx ry, uint8_t c, uint8_t tag = 0);
void fillCapsule(const RasterTarget& t, fx x0, fx y0, fx x1, fx y1, fx r0, fx r1, uint8_t c, uint8_t tag = 0);
void fillPolygon(const RasterTarget& t, const fx* xy, int n, uint8_t c, uint8_t tag = 0);

}  // namespace raster
}  // namespace luxel

#endif /* LUXEL_RASTER_H */
