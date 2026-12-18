// PC simulator: what the display HAL (src/hal/display.h) shows, as seen by the simulator window and the screenshots. The Display of the
// PC version writes the strips that the renderer sends into this frame buffer (the "panel RAM"); like the ST7789 it keeps its picture
// while the display sleeps.
#pragma once

#include <cstdint>

namespace display {
namespace pc {

constexpr int kWidth = 280;
constexpr int kHeight = 240;

struct State {
    uint16_t pixels[kWidth * kHeight] = {};  // as the renderer sends them: RGB565 with swapped bytes (libs/LUXEL/examples/preview_scene.cpp)
    uint32_t sends = 0;                      // strips received so far (changes whenever pixels may have changed)
    bool ready = false;                      // init() succeeded
    bool asleep = false;                     // display off (sleep())
    bool backlight = false;
};

const State& state();

// A pixel of State::pixels as 0x00RRGGBB.
inline uint32_t rgb888(uint16_t swapped) {
    const uint16_t c = static_cast<uint16_t>((swapped << 8) | (swapped >> 8));
    const uint32_t r = ((c >> 11) & 31) * 255 / 31;
    const uint32_t g = ((c >> 5) & 63) * 255 / 63;
    const uint32_t b = (c & 31) * 255 / 31;
    return (r << 16) | (g << 8) | b;
}

}  // namespace pc
}  // namespace display
