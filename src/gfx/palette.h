// 256-entry palette: Color index -> RGB565. Indices 0..15 are the base colors; 16..254 are
// reserved for assets and show as magenta until they are defined; 255 (Color::None) is
// never drawn.
#pragma once

#include <cstdint>

#include "src/gfx/types.h"

namespace gfx {

// RGB565 of a palette index, byte-swapped for SPI (see sink.h).
uint16_t paletteSwapped(uint8_t index);
inline uint16_t paletteSwapped(Color c) { return paletteSwapped(static_cast<uint8_t>(c)); }

// The same, plain RGB565 (high byte holds the red bits).
uint16_t paletteRgb565(uint8_t index);

// The whole swapped table (256 entries).
const uint16_t* paletteTable();

}  // namespace gfx
