// Pixel font 5x7 (cell 6x8) and UTF-8 text helpers.
//
// The glyph table (font5x7.cpp) is generated from the public-domain X11 misc-fixed font
// 5x7 by tools/fw/bdf_to_c.py; origin in src/gfx/VERSION.md. Covered: ASCII 32..126 plus
// the German umlauts and the sharp s (decoded from UTF-8); anything else shows as '?'.
#pragma once

#include <cstddef>
#include <cstdint>

namespace gfx {

constexpr int kGlyphW = 5;  // visible glyph columns
constexpr int kGlyphH = 7;  // visible glyph rows
constexpr int kCellW = 6;   // advance: glyph plus one empty column
constexpr int kCellH = 8;   // line height: glyph plus one empty row

// Table data (generated, font5x7.cpp): 7 row bytes per glyph, top row first,
// bit 7 = leftmost column.
struct FontExtra {
    uint16_t codepoint;
    uint8_t rows[kGlyphH];
};
extern const uint8_t kFontAscii[95][kGlyphH];  // code points 32..126
extern const FontExtra kFontExtra[];           // sorted by code point
extern const int kFontExtraCount;

// The 7 row bytes of a code point; unknown code points give the glyph of '?'.
const uint8_t* glyphRows(uint32_t codepoint);

// Decodes the next UTF-8 sequence at p (p < end) and advances p. Invalid or truncated
// sequences yield '?' and consume one byte.
uint32_t nextCodepoint(const char*& p, const char* end);

// Number of glyphs (decoded characters) in text[0..len).
size_t countGlyphs(const char* text, size_t len);

}  // namespace gfx
