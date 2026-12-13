#include "src/gfx/palette.h"

namespace gfx {

namespace {

struct Rgb {
    uint8_t r, g, b;
};

// Base colors in the order of enum Color (0..15).
constexpr Rgb kBase[16] = {
    {0, 0, 0},        // Black
    {255, 255, 255},  // White
    {64, 64, 64},     // DarkGray
    {176, 176, 176},  // LightGray
    {230, 57, 70},    // Red
    {139, 26, 43},    // DarkRed
    {255, 140, 0},    // Orange
    {255, 214, 10},   // Yellow
    {60, 190, 80},    // Green
    {24, 110, 50},    // DarkGreen
    {50, 100, 230},   // Blue
    {20, 40, 130},    // DarkBlue
    {110, 190, 255},  // LightBlue
    {150, 80, 200},   // Purple
    {130, 85, 50},    // Brown
    {255, 140, 190},  // Pink
};

constexpr Rgb kReserved = {255, 0, 255};  // magenta: index not defined yet

constexpr uint16_t toRgb565(Rgb c) {
    return static_cast<uint16_t>(((c.r >> 3) << 11) | ((c.g >> 2) << 5) | (c.b >> 3));
}

constexpr uint16_t swapBytes(uint16_t v) {
    return static_cast<uint16_t>((v >> 8) | (v << 8));
}

struct Table {
    uint16_t plain[256];
    uint16_t swapped[256];
};

constexpr Table makeTable() {
    Table t{};
    for (int i = 0; i < 256; ++i) {
        const uint16_t v = toRgb565(i < 16 ? kBase[i] : kReserved);
        t.plain[i] = v;
        t.swapped[i] = swapBytes(v);
    }
    // Color::None is never drawn; keep black there so a stray index is harmless.
    t.plain[255] = 0;
    t.swapped[255] = 0;
    return t;
}

constexpr Table kTable = makeTable();

}  // namespace

uint16_t paletteSwapped(uint8_t index) { return kTable.swapped[index]; }
uint16_t paletteRgb565(uint8_t index) { return kTable.plain[index]; }
const uint16_t* paletteTable() { return kTable.swapped; }

}  // namespace gfx
