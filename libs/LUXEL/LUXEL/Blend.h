/*
 * LUXEL - pixel arithmetic of the compositor: alpha blending of RGB565, ordered dithering when a
 * gradient is reduced to 565, and the display profile (gamma / saturation of the panel).
 *
 * Everything is integer arithmetic and header-only (inline), so the strip loops of the scene can use it
 * without a call. Strip pixels are byte-swapped RGB565 (SceneOutput); the helpers named *Wire work on
 * those, the others on normal RGB565.
 */
#ifndef LUXEL_BLEND_H
#define LUXEL_BLEND_H

#include <stdint.h>

#include "LUXEL/Types.h"

namespace luxel {

constexpr uint16_t swap16(uint16_t c) {
    return static_cast<uint16_t>((c << 8) | (c >> 8));
}

// Blends fg over bg (RGB565) with alpha 0..255 (255 = only fg). Red/blue and green are computed in two
// multiplications; the result is exact enough that alpha 0 and 255 return bg and fg unchanged.
inline uint16_t blend565(uint16_t fg, uint16_t bg, uint32_t alpha) {
    if (alpha >= 255) return fg;
    if (alpha == 0) return bg;
    uint32_t rb = bg & 0xF81Fu;
    rb += (((fg & 0xF81Fu) - rb) * (alpha >> 2)) >> 6;
    uint32_t g = bg & 0x07E0u;
    g += (((fg & 0x07E0u) - g) * alpha) >> 8;
    return static_cast<uint16_t>((rb & 0xF81Fu) | (g & 0x07E0u));
}

// The same on byte-swapped pixels (the strip memory): fg and the result are swapped, bg too.
inline uint16_t blendWire(uint16_t fgWire, uint16_t bgWire, uint32_t alpha) {
    return swap16(blend565(swap16(fgWire), swap16(bgWire), alpha));
}

// Ordered dither (Bayer 4x4, 0..15) of the pixel position. Fixed to the screen position, so the pattern
// does not move when a strip or a dirty rectangle starts elsewhere.
inline int bayer4(int x, int y) {
    static const uint8_t kBayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    return kBayer[((y & 3) << 2) | (x & 3)];
}

// Packs a colour given with 4 fractional bits per channel (0..255*16) into RGB565 with an ordered dither.
inline uint16_t packDithered(int r16, int g16, int b16, int x, int y) {
    const int t = bayer4(x, y);
    int r = (r16 + t * 8) >> 7;
    int g = (g16 + t * 4) >> 6;
    int b = (b16 + t * 8) >> 7;
    if (r > 31) r = 31;
    if (g > 63) g = 63;
    if (b > 31) b = 31;
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

// Display profile: corrects what the panel does to the colours. midtone > 0 darkens the midtones
// (gamma above 1), < 0 lightens them; saturation 128 = unchanged, below it grayer, above it more colourful.
// The neutral profile (0, 128) leaves every colour as it is.
struct DisplayProfile {
    int8_t midtone = 0;       // -64..64
    uint8_t saturation = 128;  // 0..255
    constexpr bool neutral() const { return midtone == 0 && saturation == 128; }
};

inline int profileChannel(int v, int midtone) {
    // v - v*(255-v)/256 * midtone/128: smooth, monotonic for |midtone| <= 64, black and white stay.
    const int d = (v * (255 - v) >> 8) * midtone / 128;
    v -= d;
    return v < 0 ? 0 : (v > 255 ? 255 : v);
}

inline Rgb applyProfile(Rgb c, const DisplayProfile& p) {
    if (p.neutral()) return c;
    int r = c.r, g = c.g, b = c.b;
    if (p.saturation != 128) {
        const int l = (r * 77 + g * 150 + b * 29) >> 8;
        r = l + (((r - l) * p.saturation) >> 7);
        g = l + (((g - l) * p.saturation) >> 7);
        b = l + (((b - l) * p.saturation) >> 7);
        r = r < 0 ? 0 : (r > 255 ? 255 : r);
        g = g < 0 ? 0 : (g > 255 ? 255 : g);
        b = b < 0 ? 0 : (b > 255 ? 255 : b);
    }
    if (p.midtone != 0) {
        r = profileChannel(r, p.midtone);
        g = profileChannel(g, p.midtone);
        b = profileChannel(b, p.midtone);
    }
    return Rgb{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b)};
}

// RGB565 -> 8:8:8 with replicated low bits (565 -> 888 -> 565 gives the same value back).
inline Rgb expand565(uint16_t c) {
    const int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    return Rgb{static_cast<uint8_t>((r << 3) | (r >> 2)), static_cast<uint8_t>((g << 2) | (g >> 4)), static_cast<uint8_t>((b << 3) | (b >> 2))};
}

}  // namespace luxel

#endif /* LUXEL_BLEND_H */
