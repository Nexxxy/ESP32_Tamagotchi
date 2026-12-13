#include "src/gfx/font.h"

namespace gfx {

const uint8_t* glyphRows(uint32_t cp) {
    if (cp >= 32 && cp <= 126) return kFontAscii[cp - 32];
    // Binary search in the sorted extra table.
    int lo = 0, hi = kFontExtraCount - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const uint32_t c = kFontExtra[mid].codepoint;
        if (c == cp) return kFontExtra[mid].rows;
        if (c < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    return kFontAscii['?' - 32];
}

uint32_t nextCodepoint(const char*& p, const char* end) {
    const uint8_t b0 = static_cast<uint8_t>(*p);
    if (b0 < 0x80) {
        ++p;
        return b0;
    }
    int extra = 0;
    uint32_t cp = 0;
    if ((b0 & 0xE0) == 0xC0) {
        extra = 1;
        cp = b0 & 0x1F;
    } else if ((b0 & 0xF0) == 0xE0) {
        extra = 2;
        cp = b0 & 0x0F;
    } else if ((b0 & 0xF8) == 0xF0) {
        extra = 3;
        cp = b0 & 0x07;
    } else {
        ++p;
        return '?';
    }
    if (end - p < extra + 1) {
        ++p;
        return '?';
    }
    for (int i = 1; i <= extra; ++i) {
        const uint8_t b = static_cast<uint8_t>(p[i]);
        if ((b & 0xC0) != 0x80) {
            ++p;
            return '?';
        }
        cp = (cp << 6) | (b & 0x3F);
    }
    p += extra + 1;
    return cp;
}

size_t countGlyphs(const char* text, size_t len) {
    const char* p = text;
    const char* end = text + len;
    size_t n = 0;
    while (p < end) {
        nextCodepoint(p, end);
        ++n;
    }
    return n;
}

}  // namespace gfx
