/*
 * LUXEL - native offscreen buffer: (25 * detail) x (20 * detail) pixels, 8-bit indexed, RGB565 palette.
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

// Detail factor S of the pet drawing (build setting, 1..6): the creature is modelled on a 25x20
// grid ("logical pixels": anatomy, animation and gait fitting) and rasterized into a canvas that is
// S times finer in each direction. 1 = the classic coarse 25x20 look; larger = finer pets, but the
// canvas, the work buffer and the drawing time grow with S^2. Set by the Bazel flag
// --//libs/LUXEL:pet_detail (libs/LUXEL/pet_detail.bzl); without it the header default 1 applies.
#ifndef LUXEL_PET_DETAIL
#define LUXEL_PET_DETAIL 1
#endif
static_assert(LUXEL_PET_DETAIL >= 1 && LUXEL_PET_DETAIL <= 6, "LUXEL_PET_DETAIL must be 1..6");

struct PetCanvas {
    static constexpr int kDetail = LUXEL_PET_DETAIL;
    static constexpr int kLogicalWidth = 25;  // modelling grid, independent of the detail
    static constexpr int kLogicalHeight = 20;
    static constexpr int kWidth = kLogicalWidth * kDetail;
    static constexpr int kHeight = kLogicalHeight * kDetail;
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

// Integer scale factor of the default output: 8 / detail, at least 1 (200x160 on screen for detail 1, 2 and 4, 150x120 for
// 3, 5 and 6 at 1:1 for 5 and 6, which draws the pet smaller).
constexpr int kPetDefaultScale = (8 / PetCanvas::kDetail) > 1 ? (8 / PetCanvas::kDetail) : 1;

}  // namespace luxel

#endif /* LUXEL_PETCANVAS_H */
