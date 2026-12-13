#include "src/gfx/raster.h"

#include <cstddef>
#include <cstring>

#include "src/gfx/font.h"

namespace gfx {

namespace {

inline int imin(int a, int b) { return a < b ? a : b; }
inline int imax(int a, int b) { return a > b ? a : b; }

// Drawing target: a strip plus a clip rectangle (screen coordinates, half-open) that is
// always inside the strip.
struct Canvas {
    const Surface& s;
    int cx0, cy0, cx1, cy1;

    explicit Canvas(const Surface& surface) : s(surface) { resetClip(); }

    void resetClip() {
        cx0 = s.x;
        cy0 = s.y;
        cx1 = s.x + s.w;
        cy1 = s.y + s.h;
    }

    // Restricts the clip to the strip AND the given rectangle.
    void clipTo(int x, int y, int w, int h) {
        resetClip();
        cx0 = imax(cx0, x);
        cy0 = imax(cy0, y);
        cx1 = imin(cx1, x + w);
        cy1 = imin(cy1, y + h);
    }

    void fill(int x, int y, int w, int h, Color color) {
        if (color == Color::None || w <= 0 || h <= 0) return;
        const int x0 = imax(x, cx0), x1 = imin(x + w, cx1);
        const int y0 = imax(y, cy0), y1 = imin(y + h, cy1);
        if (x0 >= x1 || y0 >= y1) return;
        const uint8_t v = static_cast<uint8_t>(color);
        for (int yy = y0; yy < y1; ++yy)
            std::memset(s.px + static_cast<size_t>(yy - s.y) * s.w + (x0 - s.x), v,
                        static_cast<size_t>(x1 - x0));
    }
};

// Box with 1 px border: fill first (whole area), then the border on top.
void drawBox(Canvas& cv, int x, int y, int w, int h, Color border, Color fill) {
    if (w <= 0 || h <= 0) return;
    cv.fill(x, y, w, h, fill);
    if (border == Color::None) return;
    cv.fill(x, y, w, 1, border);
    cv.fill(x, y + h - 1, w, 1, border);
    cv.fill(x, y + 1, 1, h - 2, border);
    cv.fill(x + w - 1, y + 1, 1, h - 2, border);
}

void drawGlyph(Canvas& cv, uint32_t cp, int x, int y, int size, Color color) {
    const uint8_t* rows = glyphRows(cp);
    for (int r = 0; r < kGlyphH; ++r) {
        const int ry = y + r * size;
        if (ry + size <= cv.cy0 || ry >= cv.cy1) continue;
        const uint8_t bits = rows[r];
        int col = 0;
        while (col < kGlyphW) {
            if (!(bits & (0x80 >> col))) {
                ++col;
                continue;
            }
            const int start = col;
            while (col < kGlyphW && (bits & (0x80 >> col))) ++col;
            cv.fill(x + start * size, ry, (col - start) * size, size, color);
        }
    }
}

// Text from (x, y) (top left of the first cell). glyphs = number of characters in text[0..len).
void drawText(Canvas& cv, int x, int y, int size, const char* text, size_t len, size_t glyphs,
              Color color, Color bg) {
    const int cellW = kCellW * size, cellH = kCellH * size;
    if (bg != Color::None) cv.fill(x, y, static_cast<int>(glyphs) * cellW, cellH, bg);
    if (color == Color::None) return;
    if (y + cellH <= cv.cy0 || y >= cv.cy1) return;
    const char* p = text;
    const char* end = text + len;
    int gx = x;
    while (p < end && gx < cv.cx1) {
        const uint32_t cp = nextCodepoint(p, end);
        if (gx + cellW > cv.cx0) drawGlyph(cv, cp, gx, y, size, color);
        gx += cellW;
    }
}

// Decimal digits of v (at most 3 used) into buf; returns the length.
size_t formatUnsigned(char* buf, unsigned v) {
    char tmp[4];
    size_t n = 0;
    do {
        tmp[n++] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (v && n < sizeof(tmp));
    for (size_t i = 0; i < n; ++i) buf[i] = tmp[n - 1 - i];
    return n;
}

// Placeholder for a sprite: gray box with a 1 px frame, the name wrapped onto several lines
// (wrapLabel(); font size 1, 2 px padding, top left, as many lines as the height allows) and,
// for animations, the 1-based phase number in the bottom right corner, 2 px inside the frame
// (font size 3 for boxes at least 64 px high, else 1). Name lines beside the number are
// shortened so the name never runs under it. The frame is a debug aid; real sprites have none.
void drawPlaceholder(Canvas& cv, Vec2 pos, const SpriteInfo& info, bool animated,
                     uint64_t elapsedUs) {
    static const Color kPhaseBorder[4] = {Color::Yellow, Color::Orange, Color::LightBlue,
                                          Color::Pink};
    const int x = pos.x, y = pos.y, w = info.width, h = info.height;
    const unsigned phase = animated ? animPhase(info, elapsedUs) : 0;
    const Color border = animated ? kPhaseBorder[phase % 4] : Color::White;
    drawBox(cv, x, y, w, h, border, Color::DarkGray);

    // Phase number geometry (also decides which name lines have to stay short).
    char num[4];
    size_t numLen = 0;
    int numSize = 1, numX = x + w, numY = y + h;
    if (animated) {
        numLen = formatUnsigned(num, phase + 1);
        numSize = h >= 64 ? 3 : 1;
        numX = x + w - 2 - static_cast<int>(numLen) * kCellW * numSize;
        numY = y + h - 2 - kCellH * numSize;
    }

    // Name lines: text pixels run from x + 2 to x + w - 3 (one gap pixel to the frame); n
    // characters take 6n - 1 pixels. Lines whose rows reach the number end before it.
    const int maxLines = (h - 4) / kCellH;
    const int normalChars = (w - 3) / kCellW;
    const int narrowChars = animated ? (numX - x - 3 + 1) / kCellW : normalChars;
    size_t firstNarrow = static_cast<size_t>(maxLines > 0 ? maxLines : 0);  // none
    for (int k = 0; animated && k < maxLines; ++k)
        if (y + 2 + k * kCellH + kCellH > numY) {
            firstNarrow = static_cast<size_t>(k);
            break;
        }
    LabelLine lines[16];
    const size_t lineCount =
        maxLines > 0 ? wrapLabel(info.name, std::strlen(info.name), normalChars, narrowChars,
                                 firstNarrow, lines, maxLines < 16 ? maxLines : 16)
                     : 0;

    cv.clipTo(x, y, w, h);  // content stays inside the box
    for (size_t k = 0; k < lineCount; ++k)
        drawText(cv, x + 2, y + 2 + static_cast<int>(k) * kCellH, 1, info.name + lines[k].start,
                 lines[k].len, lines[k].len, Color::White, Color::None);
    if (animated)
        drawText(cv, numX, numY, numSize, num, numLen, numLen, Color::White, Color::None);
    cv.resetClip();
}

void drawBar(Canvas& cv, const Bar2d& b) {
    const int x = b.box.pos.x, y = b.box.pos.y, w = b.box.size.x, h = b.box.size.y;
    if (w <= 0 || h <= 0) return;
    int ix = x, iy = y, iw = w, ih = h;
    if (b.box.border != Color::None) {
        drawBox(cv, x, y, w, h, b.box.border, Color::None);
        ix++;
        iy++;
        iw -= 2;
        ih -= 2;
    }
    if (iw <= 0 || ih <= 0) return;

    const int pct = b.percent > 100 ? 100 : b.percent;
    const int fw = (iw * pct + 50) / 100;
    cv.fill(ix, iy, fw, ih, b.full);
    cv.fill(ix + fw, iy, iw - fw, ih, b.empty);

    // Marks: first pixel right of the mark's percent position, in a color that contrasts
    // with both bar colors.
    const Color markColor =
        (b.full == Color::White || b.empty == Color::White) ? Color::Black : Color::White;
    for (int i = 0; i < 2; ++i) {
        if (b.marks[i] == 0) continue;
        const int m = b.marks[i] > 100 ? 100 : b.marks[i];
        int mx = ix + (iw * m + 50) / 100;
        if (mx > ix + iw - 1) mx = ix + iw - 1;
        cv.fill(mx, iy, 1, ih, markColor);
    }

    if (b.showValue) {
        char txt[5];
        size_t n = formatUnsigned(txt, static_cast<unsigned>(pct));
        txt[n++] = '%';
        const int size = ih >= 16 ? 2 : 1;
        const int textW = static_cast<int>(n) * kCellW * size - size;  // without trailing gap
        const int textH = kGlyphH * size;
        cv.clipTo(x, y, w, h);
        drawText(cv, x + (w - textW) / 2, y + (h - textH) / 2, size, txt, n, n, Color::White,
                 Color::None);
        cv.resetClip();
    }
}

// Bounding rectangle of an element (for skipping strips it cannot touch).
void bounds(const Element& e, int& x, int& y, int& w, int& h) {
    switch (e.op) {
        case Op::Sprite:
        case Op::Anim: {
            const SpriteInfo& info = spriteInfo(e.sprite.sprite);
            x = e.sprite.pos.x;
            y = e.sprite.pos.y;
            w = info.width;
            h = info.height;
            break;
        }
        case Op::Box:
            x = e.box.pos.x;
            y = e.box.pos.y;
            w = e.box.size.x;
            h = e.box.size.y;
            break;
        case Op::Text:
            x = e.text.pos.x;
            y = e.text.pos.y;
            w = static_cast<int>(e.text.glyphs) * kCellW * e.text.size;
            h = kCellH * e.text.size;
            break;
        case Op::Bar:
            x = e.bar.box.pos.x;
            y = e.bar.box.pos.y;
            w = e.bar.box.size.x;
            h = e.bar.box.size.y;
            break;
    }
}

}  // namespace

size_t wrapLabel(const char* text, size_t len, int charsPerLine, int narrowChars,
                 size_t firstNarrowLine, LabelLine* out, size_t maxLines) {
    size_t lines = 0, pos = 0;
    while (pos < len && lines < maxLines) {
        const int cap = lines >= firstNarrowLine ? narrowChars : charsPerLine;
        if (cap <= 0) break;
        const size_t capacity = static_cast<size_t>(cap);

        size_t consumed = 0;  // bytes taken from the text for this line
        size_t visible = 0;   // ... of which drawn (a final '_' may be left out)
        size_t end = pos;
        while (end < len) {
            size_t pieceEnd = end;  // piece = characters up to and including the next '_'
            while (pieceEnd < len && text[pieceEnd] != '_') ++pieceEnd;
            if (pieceEnd < len) ++pieceEnd;
            const size_t total = pieceEnd - pos;
            if (total <= capacity) {
                consumed = visible = total;
            } else if (text[pieceEnd - 1] == '_' && total - 1 <= capacity) {
                consumed = total;  // only the '_' is too much: leave it out
                visible = total - 1;
                break;
            } else {
                break;
            }
            end = pieceEnd;
        }
        if (consumed == 0) consumed = visible = (len - pos < capacity ? len - pos : capacity);

        if (visible > 0) {
            out[lines].start = static_cast<uint16_t>(pos);
            out[lines].len = static_cast<uint16_t>(visible);
            ++lines;
        }
        pos += consumed;
    }
    return lines;
}

unsigned animPhase(const SpriteInfo& info, uint64_t elapsedUs) {
    if (info.phases <= 1) return 0;
    return static_cast<unsigned>((elapsedUs * info.fps / 1000000ULL) % info.phases);
}

uint64_t animNextChangeUs(const SpriteInfo& info, uint64_t elapsedUs) {
    if (info.phases <= 1 || info.fps == 0) return kNever;
    const uint64_t fps = info.fps;
    const uint64_t nextFrame = elapsedUs * fps / 1000000ULL + 1;
    return (nextFrame * 1000000ULL + fps - 1) / fps;
}

void renderStrip(const Surface& s, const Scene& scene, Color background, uint64_t elapsedUs) {
    const uint8_t bg = background == Color::None ? 0 : static_cast<uint8_t>(background);
    std::memset(s.px, bg, static_cast<size_t>(s.w) * s.h);

    Canvas cv(s);
    for (size_t i = 0; i < scene.count(); ++i) {
        const Element& e = scene.element(i);
        int x = 0, y = 0, w = 0, h = 0;
        bounds(e, x, y, w, h);
        if (w <= 0 || h <= 0 || x >= s.x + s.w || x + w <= s.x || y >= s.y + s.h ||
            y + h <= s.y)
            continue;
        switch (e.op) {
            case Op::Sprite:
                drawPlaceholder(cv, e.sprite.pos, spriteInfo(e.sprite.sprite), false, elapsedUs);
                break;
            case Op::Anim:
                drawPlaceholder(cv, e.sprite.pos, spriteInfo(e.sprite.sprite), true, elapsedUs);
                break;
            case Op::Box:
                drawBox(cv, x, y, w, h, e.box.border, e.box.fill);
                break;
            case Op::Text:
                drawText(cv, x, y, e.text.size, scene.textOf(e.text), e.text.length,
                         e.text.glyphs, e.text.color, e.text.bg);
                break;
            case Op::Bar:
                drawBar(cv, e.bar);
                break;
        }
    }
}

}  // namespace gfx
