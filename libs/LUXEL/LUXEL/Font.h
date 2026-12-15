/*
 * LUXEL - 5x7 pixel font (cell 6x8): ASCII 32..126 and the German umlauts.
 * Column-wise, bit 0 = top row.
 */
#ifndef LUXEL_FONT_H
#define LUXEL_FONT_H

#include <stdint.h>

namespace luxel {

constexpr int kFontWidth = 5;
constexpr int kFontHeight = 7;
constexpr int kFontCellW = 6;
constexpr int kFontCellH = 8;

// Reads the next character from UTF-8 and advances s; 0 at the end of the text. Characters
// outside the font yield '?'.
uint8_t fontNextGlyph(const char*& s);

// 5 column bytes for the result of fontNextGlyph.
const uint8_t* fontGlyph(uint8_t glyph);

// Number of characters (not bytes) of a UTF-8 text.
int fontLength(const char* s);

}  // namespace luxel

#endif /* LUXEL_FONT_H */
