// pet_blit: scales the 25x20 buffer of LUXEL by an integer factor into RGB565 lines.
// Display independent: the caller handles the output (TFT_eSPI, LovyanGFX, ...).
#ifndef PET_BLIT_H
#define PET_BLIT_H

#include <stdint.h>

#include <LUXEL/Creature.h>

namespace petblit {

// Output the region r (in buffer pixels) enlarged by the factor scale.
//   line        line buffer with at least r.w * scale entries
//   background  uint16_t background(int x, int y): color for transparent pixels
//   push        void push(uint16_t* line, int n): called r.h * scale times
// Colors are RGB565 in the CPU's byte order (TFT_eSPI: pushColors(.., true)).
template <class Background, class Push>
void blit(const luxel::PetCanvas& canvas, const luxel::PetRect& r, int scale, uint16_t* line, Background background, Push push) {
    if (r.w <= 0 || r.h <= 0 || scale < 1) return;
    for (int y = r.y; y < r.y + r.h; ++y) {
        for (int k = 0; k < scale; ++k) {
            // Refill on every repetition: push may modify the line buffer (byte swap, DMA).
            uint16_t* out = line;
            for (int x = r.x; x < r.x + r.w; ++x) {
                const uint8_t i = canvas.pixels[y * luxel::PetCanvas::kWidth + x];
                const uint16_t c = i ? canvas.palette[i] : background(x, y);
                for (int s = 0; s < scale; ++s) *out++ = c;
            }
            push(line, r.w * scale);
        }
    }
}

}  // namespace petblit

#endif /* PET_BLIT_H */
