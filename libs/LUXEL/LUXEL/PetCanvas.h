/*
 * LUXEL - native offscreen buffer: 25x20 pixels, 8-bit indexed, RGB565 palette.
 *
 * Index 0 is transparent (the display adapter fills in its background there), the
 * other indices point into palette[] (PaletteIndex in Materials.h). 500 bytes of pixels +
 * 32 bytes of palette, no heap. Upscaling happens only on output (integer, e.g. x8
 * -> 200x160).
 */
#ifndef LUXEL_PETCANVAS_H
#define LUXEL_PETCANVAS_H

#include <stdint.h>

namespace luxel {

struct PetCanvas {
    static constexpr int kWidth = 25;
    static constexpr int kHeight = 20;
    static constexpr int kPixels = kWidth * kHeight;
    static constexpr int kPaletteSize = 48;  // 0..15 animal, 16..31 clothing, 32.. extras

    uint8_t pixels[kPixels];
    uint16_t palette[kPaletteSize];  // RGB565; entry 0 has no meaning (transparent)

    void clear() {
        for (int i = 0; i < kPixels; ++i) pixels[i] = 0;
    }

    // Index at (x, y); 0 outside.
    uint8_t at(int x, int y) const {
        if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) return 0;
        return pixels[y * kWidth + x];
    }
};

// Integer scale factor of the default output (25x20 -> 200x160).
constexpr int kPetDefaultScale = 8;

}  // namespace luxel

#endif /* LUXEL_PETCANVAS_H */
