// LUXEL - scene (see LUXEL/Scene.h).

#include "LUXEL/Scene.h"

#include "LUXEL/Art.h"
#include "LUXEL/Font.h"
#include "LUXEL/Materials.h"

namespace luxel {

namespace {

int16_t i16(int v) {
    return static_cast<int16_t>(pvClamp<int>(v, -16000, 16000));
}

uint32_t fnv(uint32_t h, uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        h ^= (v >> (8 * i)) & 0xFF;
        h *= 16777619u;
    }
    return h;
}

// Merge two rectangles when they overlap or when the common one is hardly larger than both together.
bool touches(const SceneRect& a, const SceneRect& b) {
    if (a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h) return true;
    const int w = pvMax<int>(a.x + a.w, b.x + b.w) - pvMin<int>(a.x, b.x), h = pvMax<int>(a.y + a.h, b.y + b.h) - pvMin<int>(a.y, b.y);
    return w * h <= a.w * a.h + b.w * b.h + 128;
}

SceneRect unite(const SceneRect& a, const SceneRect& b) {
    const int x = pvMin<int>(a.x, b.x), y = pvMin<int>(a.y, b.y);
    return SceneRect{i16(x), i16(y), i16(pvMax<int>(a.x + a.w, b.x + b.w) - x), i16(pvMax<int>(a.y + a.h, b.y + b.h) - y)};
}

// Covering of the ground shadow of the creature (0..255); the rim of the shadow gets half of it.
constexpr int kShadowAlpha = 120;

// Largest n with n * n <= v (v >= 0, up to 2^40).
int64_t isqrt(int64_t v) {
    int64_t r = 0;
    for (int64_t bit = int64_t{1} << 20; bit != 0; bit >>= 1) {
        const int64_t t = r + bit;
        if (t * t <= v) r = t;
    }
    return r;
}

}  // namespace

void Scene::Strip::fill(int fx, int fy, int fw, int fh, uint16_t color) {
    int x0 = fx - x, y0 = fy - y;
    int x1 = x0 + fw, y1 = y0 + fh;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    for (int j = y0; j < y1; ++j) {
        uint16_t* row = p + j * w;
        for (int i = x0; i < x1; ++i) row[i] = color;
    }
}

void Scene::Strip::fillAlpha(int fx, int fy, int fw, int fh, uint16_t color, int alpha) {
    if (alpha >= 255) {
        fill(fx, fy, fw, fh, color);
        return;
    }
    if (alpha <= 0) return;
    int x0 = fx - x, y0 = fy - y;
    int x1 = x0 + fw, y1 = y0 + fh;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    const uint16_t fg = swap16(color);
    for (int j = y0; j < y1; ++j) {
        uint16_t* row = p + j * w;
        for (int i = x0; i < x1; ++i) row[i] = swap16(blend565(fg, swap16(row[i]), static_cast<uint32_t>(alpha)));
    }
}

Scene::Scene(int width, int height) : width_(pvClamp(width, 1, kStripPixels)), height_(pvClamp(height, 1, 4096)) {}

void Scene::begin(Color background, uint32_t nowMs) {
    background_ = background == Color::None ? Color::Black : background;
    now_ = nowMs;
    count_ = 0;
    textUsed_ = 0;
    dropped_ = 0;
    nextMs_ = Creature::kNeverMs;
}

void Scene::setPetAntialiasing(bool on) {
    if (petAa_ == on) return;
    petAa_ = on;
    full_ = true;
}

void Scene::setDisplayProfile(const DisplayProfile& profile) {
    profile_ = profile;
    full_ = true;  // every colour changes
}

Scene::Item* Scene::add(Kind kind, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return nullptr;
    if (count_ >= kMaxItems) {
        ++dropped_;
        return nullptr;
    }
    Item& it = items_[count_++];
    it = Item{};
    it.kind = kind;
    it.x = i16(x);
    it.y = i16(y);
    it.w = i16(w);
    it.h = i16(h);
    return &it;
}

void Scene::rect(int x, int y, int w, int h, Color border, Color fill) {
    if (Item* it = add(Kind::Rect, x, y, w, h)) {
        it->a = static_cast<uint8_t>(border);
        it->b = static_cast<uint8_t>(fill);
    }
}

void Scene::shade(int x, int y, int w, int h, Color color, int alpha, int alphaBottom) {
    if (color == Color::None) return;
    if (Item* it = add(Kind::Shade, x, y, w, h)) {
        it->a = static_cast<uint8_t>(color);
        it->b = static_cast<uint8_t>(pvClamp(alpha, 0, 255));
        it->v0 = i16(alphaBottom < 0 ? -1 : pvMin(alphaBottom, 255));
    }
}

void Scene::glow(int cx, int cy, int rx, int ry, Color color, int alpha) {
    if (color == Color::None) return;
    rx = pvClamp(rx, 1, 140);  // the width of one row is bounded by the 280 columns of a strip
    ry = pvClamp(ry, 1, 140);
    if (Item* it = add(Kind::Glow, cx - rx, cy - ry, 2 * rx, 2 * ry)) {
        it->a = static_cast<uint8_t>(color);
        it->b = static_cast<uint8_t>(pvClamp(alpha, 0, 255));
        it->v1 = static_cast<int16_t>(rx);
        it->v2 = static_cast<int16_t>(ry);
    }
}

int Scene::textWidth(const char* utf8, int scale) {
    return fontLength(utf8) * kFontCellW * scale;
}

void Scene::text(int x, int y, const char* utf8, int scale, Color fg, Color bg) {
    if (utf8 == nullptr || scale < 1) return;
    int len = 0;
    while (utf8[len] != '\0' && len < kTextBytes) ++len;
    if (len == 0) return;
    if (textUsed_ + len + 1 > kTextBytes) {
        ++dropped_;
        return;
    }
    if (Item* it = add(Kind::Text, x, y, textWidth(utf8, scale), kFontCellH * scale)) {
        it->a = static_cast<uint8_t>(fg);
        it->b = static_cast<uint8_t>(bg);
        it->v0 = i16(scale);
        it->v1 = i16(textUsed_);
        for (int i = 0; i <= len; ++i) text_[textUsed_ + i] = utf8[i];
        textUsed_ += len + 1;
    }
}

void Scene::bar(int x, int y, int w, int h, int percent, Color fill, Color empty, Color border, int mark1, int mark2, bool label) {
    if (Item* it = add(Kind::Bar, x, y, w, h)) {
        it->a = static_cast<uint8_t>(fill);
        it->b = static_cast<uint8_t>(empty);
        it->c = static_cast<uint8_t>(border);
        it->v0 = i16(pvClamp(percent, 0, 100));
        it->v1 = i16(mark1 > 100 ? 100 : mark1);
        it->v2 = i16(mark2 > 100 ? 100 : mark2);
        it->ox = label ? 1 : 0;
    }
}

void Scene::image(ImageId id, int x, int y) {
    const ImageInfo& info = imageInfo(id);
    int phase = 0;
    if (info.phases > 1 && info.fps > 0) {
        const uint32_t period = 1000u / info.fps;
        phase = static_cast<int>((now_ / period) % info.phases);
        wake(period - now_ % period);
    }
    imagePhase(id, x, y, phase);
}

void Scene::imagePhase(ImageId id, int x, int y, int phase) {
    const ImageInfo& info = imageInfo(id);
    if (Item* it = add(Kind::Image, x, y, info.w, info.h)) {
        it->a = static_cast<uint8_t>(id);
        it->v0 = i16(info.phases ? (phase < 0 ? 0 : phase % info.phases) : 0);
    }
}

void Scene::pet(Creature& c, PetCanvas& canvas, int x, int y, int scale, Color shadow, int clipRight) {
    if (scale < 1) return;
    c.render(canvas);
    wake(c.nextChangeMs());
    // Rectangle from the occupied pixels: also includes accessories and clothing.
    int x0 = PetCanvas::kWidth, y0 = PetCanvas::kHeight, x1 = -1, y1 = -1;
    for (int j = 0; j < PetCanvas::kHeight; ++j) {
        for (int i = 0; i < PetCanvas::kWidth; ++i) {
            const uint8_t v = canvas.pixels[j * PetCanvas::kWidth + i];
            if (v == 0 || (v == kPalGroundShadow && shadow == Color::None)) continue;
            if (i < x0) x0 = i;
            if (i > x1) x1 = i;
            if (j < y0) y0 = j;
            if (j > y1) y1 = j;
        }
    }
    if (x1 < x0) return;
    const int w = pvMin((x1 - x0 + 1) * scale, clipRight - (x + x0 * scale));
    if (w <= 0) return;
    if (Item* it = add(Kind::Pet, x + x0 * scale, y + y0 * scale, w, (y1 - y0 + 1) * scale)) {
        it->a = static_cast<uint8_t>(shadow);
        it->v0 = i16(scale);
        it->v1 = i16(pvMin(clipRight, static_cast<int>(kNoClip)));
        it->canvas = &canvas;
        it->ox = i16(x);
        it->oy = i16(y);
    }
}

void Scene::petInBox(Creature& c, PetCanvas& canvas, int x, int y, int w, int h, Color shadow) {
    const PetRect b = c.getBounds();
    if (b.w <= 0 || b.h <= 0) return;
    const int scale = pvMax(1, pvMin(w / b.w, h / b.h));
    pet(c, canvas, x + (w - b.w * scale) / 2 - b.x * scale, y + h - (b.y + b.h) * scale, scale, shadow);
}

void Scene::particles(const ParticleSystem& system) {
    if (system.count() > 0 || system.emitting()) wake(Creature::kAnimFrameMs);
    int x, y, w, h;
    system.bounds(x, y, w, h);
    if (w <= 0) return;
    if (Item* it = add(Kind::Particles, x, y, w, h)) it->particles = &system;
}

void Scene::figure(int x, int y, int w, int h, FigureFn fn, uint32_t p0, uint32_t p1, int scale) {
    if (fn == nullptr || scale < 1) return;
    if (Item* it = add(Kind::Figure, x, y, w, h)) {
        it->fn = fn;
        it->v0 = static_cast<int16_t>(p0 & 0xFFFF);
        it->v1 = static_cast<int16_t>(p0 >> 16);
        it->v2 = static_cast<int16_t>(p1 & 0xFFFF);
        it->oy = static_cast<int16_t>(p1 >> 16);
        it->ox = i16(scale);
    }
}

uint32_t Scene::hashOf(const Item& it) const {
    uint32_t h = 2166136261u;
    h = fnv(h, static_cast<uint32_t>(it.kind) | (static_cast<uint32_t>(it.a) << 8) | (static_cast<uint32_t>(it.b) << 16) |
                   (static_cast<uint32_t>(it.c) << 24));
    h = fnv(h, static_cast<uint16_t>(it.v0) | (static_cast<uint32_t>(static_cast<uint16_t>(it.v2)) << 16));
    h = fnv(h, static_cast<uint16_t>(it.ox) | (static_cast<uint32_t>(static_cast<uint16_t>(it.oy)) << 16));
    if (it.kind == Kind::Text) {
        for (const char* t = text_ + it.v1; *t != '\0'; ++t) h = fnv(h, static_cast<uint8_t>(*t));
    } else {
        h = fnv(h, static_cast<uint16_t>(it.v1));
    }
    if (it.kind == Kind::Pet) h = fnv(h, canvasHash(*it.canvas));
    if (it.kind == Kind::Particles) h = fnv(h, it.particles->hash());
    if (it.kind == Kind::Figure) h = fnv(h, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(it.fn)));
    return h;
}

void Scene::drawText(Strip& s, int x, int y, const char* t, int scale, uint16_t fg) const {
    if (y >= s.y + s.h || y + kFontCellH * scale <= s.y) return;
    for (uint8_t g = fontNextGlyph(t); g != 0; g = fontNextGlyph(t), x += kFontCellW * scale) {
        if (x >= s.x + s.w) break;
        if (x + kFontCellW * scale <= s.x) continue;
        const uint8_t* col = fontGlyph(g);
        for (int i = 0; i < kFontWidth; ++i) {
            for (int j = 0; j < kFontHeight; ++j) {
                if (col[i] & (1u << j)) s.fill(x + i * scale, y + j * scale, scale, scale, fg);
            }
        }
    }
}

void Scene::drawArt(Strip& s, ImageId id, int ix, int iy, int phase) const {
    const ImageInfo& info = imageInfo(id);
    drawShapes(s, imageArt(id), ix, iy, info.w, info.h, phase);
}

void Scene::drawFigure(const Item& it, Strip& s) const {
    ArtShape shapes[kFigureShapes];
    const uint32_t p0 = static_cast<uint16_t>(it.v0) | (static_cast<uint32_t>(static_cast<uint16_t>(it.v1)) << 16);
    const uint32_t p1 = static_cast<uint16_t>(it.v2) | (static_cast<uint32_t>(static_cast<uint16_t>(it.oy)) << 16);
    const int n = pvClamp(it.fn(p0, p1, shapes, kFigureShapes), 0, kFigureShapes);
    const int scale = it.ox;
    // A grid of the size of the element divided by the scale; rounded up, so that one unit is exactly scale pixels.
    const int gw = pvClamp((it.w + scale - 1) / scale, 1, 255), gh = pvClamp((it.h + scale - 1) / scale, 1, 255);
    const ArtDef art{shapes, static_cast<uint8_t>(n), static_cast<uint8_t>(gw), static_cast<uint8_t>(gh)};
    drawShapes(s, art, it.x, it.y, gw * scale, gh * scale, 0);
}

// Draw shapes scaled to a size of dw x dh, clipped to it and to the strip.
// Calculation is in half pixels (pixel center = 2x + 1).
void Scene::drawShapes(Strip& s, const ArtDef& art, int ix, int iy, int dw, int dh, int phase) const {
    const struct {
        int w, h;
    } info{dw, dh};
    const int clipX0 = pvMax(ix, s.x), clipX1 = pvMin(ix + info.w, s.x + s.w);
    const int clipY0 = pvMax(iy, s.y), clipY1 = pvMin(iy + info.h, s.y + s.h);
    if (clipX0 >= clipX1 || clipY0 >= clipY1) return;
    auto gx = [&](int v) { return ix + v * info.w / art.gridW; };
    auto gy = [&](int v) { return iy + v * info.h / art.gridH; };

    for (int k = 0; k < art.count; ++k) {
        const ArtShape& sh = art.shapes[k];
        if (sh.phase() >= 0 && sh.phase() != phase) continue;
        const int mode = sh.mode();
        const int alpha = sh.alpha();
        const Rgb c1 = applyProfile(artRgb(sh.color), profile_);
        const uint16_t color = swap16(toRgb565(c1));
        const ShapeKind kind = sh.kind();
        const int thick = pvMax(1, sh.thick() * info.w / art.gridW);
        int x0, y0, x1, y1;
        if (kind == ShapeKind::Line) {
            x0 = pvMin(gx(sh.x), gx(sh.w)) - thick;
            x1 = pvMax(gx(sh.x), gx(sh.w)) + thick + 1;
            y0 = pvMin(gy(sh.y), gy(sh.h)) - thick;
            y1 = pvMax(gy(sh.y), gy(sh.h)) + thick + 1;
        } else {
            x0 = gx(sh.x);
            x1 = gx(sh.x + sh.w);
            y0 = gy(sh.y);
            y1 = gy(sh.y + sh.h);
        }
        const int cx0 = pvMax(x0, clipX0), cx1 = pvMin(x1, clipX1);
        const int cy0 = pvMax(y0, clipY0), cy1 = pvMin(y1, clipY1);
        if (cx0 >= cx1 || cy0 >= cy1) continue;
        if (kind == ShapeKind::Rect && mode == 0) {
            s.fillAlpha(cx0, cy0, cx1 - cx0, cy1 - cy0, color, alpha);
            continue;
        }
        const int64_t bw = x1 - x0, bh = y1 - y0;
        const int spanX = pvMax(1, x1 - x0), spanY = pvMax(1, y1 - y0);
        const Rgb c2 = applyProfile(artRgb(sh.color2), profile_);
        // Line: segment in half pixels.
        const int64_t ax = 2 * gx(sh.x), ay = 2 * gy(sh.y);
        const int64_t vx = 2 * gx(sh.w) - ax, vy = 2 * gy(sh.h) - ay;
        const int64_t len2 = vx * vx + vy * vy;
        const int64_t thickSq = static_cast<int64_t>(thick) * thick + 1;
        // Ring: size of the hole.
        const int64_t iw = bw - 2 * thick, ih = bh - 2 * thick;
        for (int y = cy0; y < cy1; ++y) {
            // Per-row values of the effect: gradient colour (1/16 steps of the channel) or alpha.
            int rowAlpha = alpha;
            uint16_t rowColor[4] = {color, color, color, color};  // by x & 3: the dither pattern repeats
            if (mode == 1 || mode == 3 || mode == 4) {
                const int t = ((y - y0) * 2 + 1) * 256 / (spanY * 2);  // 0..255 from top to bottom
                if (mode == 1) {
                    const int r = (c1.r * (256 - t) + c2.r * t) >> 4;
                    const int g = (c1.g * (256 - t) + c2.g * t) >> 4;
                    const int b = (c1.b * (256 - t) + c2.b * t) >> 4;
                    for (int i = 0; i < 4; ++i) rowColor[i] = swap16(packDithered(r, g, b, i, y));
                } else {
                    rowAlpha = alpha * (mode == 3 ? 256 - t : t) >> 8;
                }
            }
            uint16_t* row = s.p + (y - s.y) * s.w - s.x;
            auto span = [&](int xa, int xb) {  // pixels xa..xb-1 of this row
                xa = pvMax(xa, cx0);
                xb = pvMin(xb, cx1);
                if (xa >= xb) return;
                if (mode == 2 || mode == 5 || mode == 6) {  // changes along the row
                    for (int x = xa; x < xb; ++x) {
                        const int t = ((x - x0) * 2 + 1) * 256 / (spanX * 2);
                        uint16_t c = color;
                        int a = rowAlpha;
                        if (mode == 2) {
                            c = swap16(packDithered((c1.r * (256 - t) + c2.r * t) >> 4, (c1.g * (256 - t) + c2.g * t) >> 4,
                                                    (c1.b * (256 - t) + c2.b * t) >> 4, x, y));
                        } else {
                            a = alpha * (mode == 5 ? 256 - t : t) >> 8;
                        }
                        if (a >= 255) {
                            row[x] = c;
                        } else if (a > 0) {
                            row[x] = blendWire(c, row[x], static_cast<uint32_t>(a));
                        }
                    }
                } else if (rowAlpha >= 255) {
                    for (int x = xa; x < xb; ++x) row[x] = rowColor[x & 3];
                } else if (rowAlpha > 0) {
                    for (int x = xa; x < xb; ++x) row[x] = blendWire(rowColor[x & 3], row[x], static_cast<uint32_t>(rowAlpha));
                }
            };

            // Which pixels of the row belong to the shape: found once per row, in half pixels relative to the centre or a corner.
            const int64_t dy = 2 * y + 1 - (y0 + y1);
            const int64_t ady = dy < 0 ? -dy : dy;
            const int64_t fromTop = 2 * (y - y0) + 2;
            // Columns whose centre is at most m half pixels from the middle of the shape.
            const int mid = x0 + x1 - 1;
            auto first = [&](int64_t m) { return static_cast<int>((mid - m + 1) >> 1); };
            auto behind = [&](int64_t m) { return static_cast<int>((mid + m) >> 1) + 1; };
            switch (kind) {
                case ShapeKind::Rect:
                    span(cx0, cx1);
                    break;
                case ShapeKind::Ellipse:
                case ShapeKind::Ring: {
                    if (ady > bh) break;
                    const int64_t m = isqrt(bw * bw * (bh * bh - dy * dy) / (bh * bh));
                    if (kind == ShapeKind::Ring && iw > 0 && ih > 0 && ady <= ih) {
                        const int64_t hole = isqrt(iw * iw * (ih * ih - dy * dy) / (ih * ih));
                        const int holeFrom = first(hole), holeTo = behind(hole);
                        if (holeFrom < holeTo) {
                            span(first(m), holeFrom);
                            span(holeTo, behind(m));
                            break;
                        }
                    }
                    span(first(m), behind(m));
                    break;
                }
                case ShapeKind::TriUp:
                case ShapeKind::TriDown: {
                    const int64_t m = bw * (kind == ShapeKind::TriUp ? fromTop : 2 * bh - fromTop + 2) / (2 * bh);
                    span(first(m), behind(m));
                    break;
                }
                case ShapeKind::TriLeft:
                case ShapeKind::TriRight: {
                    const int64_t need = (ady * 2 * bw + bh - 1) / bh;  // least distance from the tip, in half pixels
                    if (kind == ShapeKind::TriLeft) {
                        span(x0 + static_cast<int>((need - 1) >> 1), cx1);
                    } else {
                        span(cx0, x0 + static_cast<int>((2 * bw - need) >> 1) + 1);
                    }
                    break;
                }
                case ShapeKind::Line: {
                    int from = -1;
                    for (int x = cx0; x < cx1; ++x) {
                        const int64_t px = 2 * x + 1 - ax, py = 2 * y + 1 - ay;
                        int64_t t = px * vx + py * vy;
                        t = t < 0 ? 0 : (t > len2 ? len2 : t);
                        // Distance to the nearest point of the segment <= half the thickness.
                        const int64_t ex = len2 ? px - vx * t / len2 : px, ey = len2 ? py - vy * t / len2 : py;
                        if (ex * ex + ey * ey <= thickSq) {
                            if (from < 0) from = x;
                        } else if (from >= 0) {
                            span(from, x);
                            from = -1;
                        }
                    }
                    if (from >= 0) span(from, cx1);
                    break;
                }
                default:
                    break;
            }
        }
    }
}

void Scene::drawPet(const Item& it, Strip& s) const {
    const Color shadow = static_cast<Color>(it.a);
    const PetCanvas& cv = *it.canvas;
    const int scale = it.v0;
    constexpr int W = PetCanvas::kWidth;
    constexpr int H = PetCanvas::kHeight;
    uint16_t pal[PetCanvas::kPaletteSize];
    for (int i = 0; i < PetCanvas::kPaletteSize; ++i) pal[i] = wire565(cv.palette[i]);
    const uint16_t shadowColor = shadow == Color::None ? 0 : wire(shadow);
    const bool aa = petAa_ && scale <= 2;
    // The pixel at (i, j) exists and is part of the creature: 1 = creature, 2 = ground shadow, 0 = empty or outside.
    auto kind = [&](int i, int j) -> int {
        if (static_cast<unsigned>(i) >= static_cast<unsigned>(W) || static_cast<unsigned>(j) >= static_cast<unsigned>(H)) return 0;
        const uint8_t v = cv.pixels[j * W + i];
        return v == 0 ? 0 : (v == kPalGroundShadow ? 2 : 1);
    };
    for (int j = 0; j < H; ++j) {
        const int y = it.oy + j * scale;
        if (y >= s.y + s.h || y + scale <= s.y) continue;
        for (int i = 0; i < W; ++i) {
            if (it.ox + (i + 1) * scale > it.v1) break;  // behind the clip edge
            const uint8_t v = cv.pixels[j * W + i];
            if (v == 0) {
                if (!aa) continue;
                // Halo: an empty pixel that touches the creature on two or more sides picks up a little of its colour.
                const int k[4] = {kind(i, j - 1), kind(i - 1, j), kind(i + 1, j), kind(i, j + 1)};
                int n = 0, from = -1;
                for (int d = 0; d < 4; ++d) {
                    if (k[d] == 1) {
                        ++n;
                        if (from < 0) from = d;
                    }
                }
                if (n < 2) continue;
                const uint8_t nv = cv.pixels[(j + (from == 0 ? -1 : from == 3 ? 1 : 0)) * W + i + (from == 1 ? -1 : from == 2 ? 1 : 0)];
                s.fillAlpha(it.ox + i * scale, y, scale, scale, pal[nv], n == 2 ? 64 : n == 3 ? 96 : 128);
                continue;
            }
            if (v == kPalGroundShadow) {
                if (shadow == Color::None) continue;
                // Soft rim: a shadow pixel that touches empty space only half covers.
                const bool rim = cv.at(i - 1, j) == 0 || cv.at(i + 1, j) == 0 || cv.at(i, j - 1) == 0 || cv.at(i, j + 1) == 0;
                s.fillAlpha(it.ox + i * scale, y, scale, scale, shadowColor, rim ? kShadowAlpha / 2 : kShadowAlpha);
                continue;
            }
            if (aa) {
                // Corner pixel of the silhouette: the fewer neighbours it has, the more translucent it is.
                const int n = (kind(i, j - 1) != 0) + (kind(i - 1, j) != 0) + (kind(i + 1, j) != 0) + (kind(i, j + 1) != 0);
                if (n <= 2) {
                    s.fillAlpha(it.ox + i * scale, y, scale, scale, pal[v], n == 2 ? 192 : n == 1 ? 160 : 128);
                    continue;
                }
            }
            s.fill(it.ox + i * scale, y, scale, scale, pal[v]);
        }
    }
}

void Scene::drawGlow(const Item& it, Strip& s) const {
    const int rx = it.v1, ry = it.v2;
    const int cx = it.x + rx, cy = it.y + ry;
    const Rgb fg = applyProfile(colorRgb(static_cast<Color>(it.a)), profile_);
    const int x0 = pvMax<int>(it.x, s.x), x1 = pvMin<int>(it.x + it.w, s.x + s.w);
    const int y0 = pvMax<int>(it.y, s.y), y1 = pvMin<int>(it.y + it.h, s.y + s.h);
    if (x0 >= x1 || y0 >= y1) return;
    // Squared distance from the centre in 1/256 of the squared radius, per column and per row.
    uint16_t col[280];
    for (int x = x0; x < x1; ++x) {
        const int d = (2 * (x - cx) + 1);  // half pixels
        col[x - x0] = static_cast<uint16_t>(pvMin<int>(d * d * 256 / (4 * rx * rx), 512));
    }
    for (int y = y0; y < y1; ++y) {
        const int dy = (2 * (y - cy) + 1);
        const int rowT = pvMin<int>(dy * dy * 256 / (4 * ry * ry), 512);
        if (rowT >= 256) continue;
        uint16_t* row = s.p + (y - s.y) * s.w - s.x;
        for (int x = x0; x < x1; ++x) {
            const int t = col[x - x0] + rowT;
            if (t >= 256) continue;
            const int f = (256 - t) * (256 - t) >> 8;  // 0..256, soft shoulder
            const int a = it.b * f >> 8;
            if (a <= 0) continue;
            // Blend in 8 bits and pack with an ordered dither: a soft glow over a flat wall would show rings in RGB565.
            const Rgb bg = expand565(swap16(row[x]));
            const int ia = 255 - a;
            row[x] = swap16(packDithered((bg.r * ia + fg.r * a) * 16 / 255, (bg.g * ia + fg.g * a) * 16 / 255, (bg.b * ia + fg.b * a) * 16 / 255, x, y));
        }
    }
}

void Scene::drawParticles(const Item& it, Strip& s) const {
    const ParticleSystem& ps = *it.particles;
    ParticleDraw d;
    for (int i = 0; i < ps.count(); ++i) {
        if (!ps.describe(i, d)) continue;
        if (d.x >= s.x + s.w || d.x + d.sprite->w <= s.x || d.y >= s.y + s.h || d.y + d.sprite->h <= s.y) continue;
        const uint16_t ca = wireRgb(d.a), cb = wireRgb(d.b);
        for (int j = 0; j < d.sprite->h; ++j) {
            const int y = d.y + j;
            if (y < s.y || y >= s.y + s.h) continue;
            for (int k = 0; k < d.sprite->w; ++k) {
                const int x = d.x + k;
                if (x < s.x || x >= s.x + s.w) continue;
                const char ch = d.sprite->rows[j][k];
                if (ch == '.' || ch == '\0') continue;
                const int a = ch == 'h' ? d.alpha * 100 / 255 : d.alpha;
                uint16_t& px = s.p[(y - s.y) * s.w + (x - s.x)];
                px = a >= 255 ? (ch == 'w' ? ca : cb)
                              : blendWire(ch == 'w' ? ca : cb, px, static_cast<uint32_t>(a));
            }
        }
    }
}

void Scene::drawItem(const Item& it, Strip& s) const {
    if (it.x >= s.x + s.w || it.x + it.w <= s.x || it.y >= s.y + s.h || it.y + it.h <= s.y) return;
    const Color a = static_cast<Color>(it.a), b = static_cast<Color>(it.b), c = static_cast<Color>(it.c);
    auto frame = [&](Color col) {
        if (col == Color::None) return;
        const uint16_t v = wire(col);
        s.fill(it.x, it.y, it.w, 1, v);
        s.fill(it.x, it.y + it.h - 1, it.w, 1, v);
        s.fill(it.x, it.y, 1, it.h, v);
        s.fill(it.x + it.w - 1, it.y, 1, it.h, v);
    };
    switch (it.kind) {
        case Kind::Rect:
            if (b != Color::None) s.fill(it.x, it.y, it.w, it.h, wire(b));
            frame(a);
            break;
        case Kind::Text:
            if (b != Color::None) s.fill(it.x, it.y, it.w, it.h, wire(b));
            if (a != Color::None) drawText(s, it.x, it.y, text_ + it.v1, it.v0, wire(a));
            break;
        case Kind::Bar: {
            const int inner = it.w - 2;
            const int filled = inner * it.v0 / 100;
            if (b != Color::None) s.fill(it.x + 1, it.y + 1, inner, it.h - 2, wire(b));
            if (a != Color::None) s.fill(it.x + 1, it.y + 1, filled, it.h - 2, wire(a));
            char t[8];
            int n = 0, scale = 1, tx = 0, ty = 0;
            if (it.ox != 0) {
                if (it.v0 >= 100) t[n++] = '1';
                if (it.v0 >= 10) t[n++] = static_cast<char>('0' + it.v0 / 10 % 10);
                t[n++] = static_cast<char>('0' + it.v0 % 10);
                t[n++] = '%';
                scale = pvMax(1, (it.h - 4) / kFontCellH);
                tx = it.x + (it.w - n * kFontCellW * scale) / 2;
                ty = it.y + (it.h - kFontHeight * scale) / 2;
            }
            t[n] = '\0';
            for (int k = 0; k < 2; ++k) {
                const int m = k == 0 ? it.v1 : it.v2;
                if (m < 0) continue;
                const int mx = it.x + 1 + (inner - 1) * m / 100;
                // A mark that would cross the number is interrupted there.
                if (n > 0 && mx >= tx - 2 && mx <= tx + n * kFontCellW * scale + 1) {
                    s.fill(mx, it.y + 1, 1, ty - 1 - (it.y + 1), wire(Color::White));
                    const int below = ty + kFontHeight * scale + 2;
                    s.fill(mx, below, 1, it.y + it.h - 1 - below, wire(Color::White));
                } else {
                    s.fill(mx, it.y + 1, 1, it.h - 2, wire(Color::White));
                }
            }
            frame(c);
            if (n > 0) {
                drawText(s, tx + 1, ty + 1, t, scale, wire(Color::Black));
                drawText(s, tx, ty, t, scale, wire(Color::White));
            }
            break;
        }
        case Kind::Image:
            drawArt(s, static_cast<ImageId>(it.a), it.x, it.y, it.v0);
            break;
        case Kind::Pet:
            drawPet(it, s);
            break;
        case Kind::Shade: {
            const uint16_t color = wire(a);
            if (it.v0 < 0) {
                s.fillAlpha(it.x, it.y, it.w, it.h, color, it.b);
                break;
            }
            for (int y = pvMax<int>(it.y, s.y); y < pvMin<int>(it.y + it.h, s.y + s.h); ++y) {
                const int alpha = it.b + (it.v0 - it.b) * (2 * (y - it.y) + 1) / (2 * it.h);
                s.fillAlpha(it.x, y, it.w, 1, color, alpha);
            }
            break;
        }
        case Kind::Glow:
            drawGlow(it, s);
            break;
        case Kind::Particles:
            drawParticles(it, s);
            break;
        case Kind::Figure:
            drawFigure(it, s);
            break;
    }
}

void Scene::addDirty(SceneRect r) {
    if (full_) return;
    // Clip to the screen.
    int x0 = pvMax<int>(r.x, 0), y0 = pvMax<int>(r.y, 0);
    int x1 = pvMin<int>(r.x + r.w, width_), y1 = pvMin<int>(r.y + r.h, height_);
    if (x1 <= x0 || y1 <= y0) return;
    SceneRect u{i16(x0), i16(y0), i16(x1 - x0), i16(y1 - y0)};
    // Merge with all touching ones until nothing fits any more.
    for (int i = 0; i < dirtyCount_;) {
        const SceneRect& d = dirty_[i];
        if (!touches(u, d)) {
            ++i;
            continue;
        }
        const int ax = pvMin<int>(u.x, d.x), ay = pvMin<int>(u.y, d.y);
        const int bx = pvMax<int>(u.x + u.w, d.x + d.w), by = pvMax<int>(u.y + u.h, d.y + d.h);
        u = SceneRect{i16(ax), i16(ay), i16(bx - ax), i16(by - ay)};
        dirty_[i] = dirty_[--dirtyCount_];
        i = 0;
    }
    dirty_[dirtyCount_++] = u;
    if (dirtyCount_ <= kMaxDirty) return;
    // One too many: merge the pair that adds the least area (sending the whole screen would be the longest frame there is).
    int best = 0x7FFFFFFF, bi = 0, bj = 1;
    for (int i = 0; i < dirtyCount_; ++i) {
        for (int j = i + 1; j < dirtyCount_; ++j) {
            const SceneRect m = unite(dirty_[i], dirty_[j]);
            const int extra = m.w * m.h - dirty_[i].w * dirty_[i].h - dirty_[j].w * dirty_[j].h;
            if (extra < best) best = extra, bi = i, bj = j;
        }
    }
    const SceneRect m = unite(dirty_[bi], dirty_[bj]);
    dirty_[bj] = dirty_[--dirtyCount_];  // bj > bi: the higher index first
    dirty_[bi] = dirty_[--dirtyCount_];
    addDirty(m);  // the common rectangle may overlap others now
}

// The pet is drawn at the same place with the same colours as last time: only cells of its canvas can differ.
bool Scene::petMovedOnly(const Item& it) const {
    if (!petValid_ || it.ox != petItem_.ox || it.oy != petItem_.oy || it.v0 != petItem_.v0 || it.v1 != petItem_.v1 || it.a != petItem_.a) return false;
    for (int i = 0; i < PetCanvas::kPaletteSize; ++i) {
        if (petPalette_[i] != it.canvas->palette[i]) return false;
    }
    return true;
}

void Scene::addPetChanges(const Item& it) {
    constexpr int W = PetCanvas::kWidth, H = PetCanvas::kHeight, kBand = 2;
    const int scale = it.v0;
    for (int band = 0; band < H; band += kBand) {
        int x0 = W, x1 = -1, y0 = H, y1 = -1;
        for (int j = band; j < pvMin(band + kBand, H); ++j) {
            const uint8_t* now = it.canvas->pixels + j * W;
            const uint8_t* old = petPixels_ + j * W;
            for (int i = 0; i < W; ++i) {
                if (now[i] == old[i]) continue;
                x0 = pvMin(x0, i);
                x1 = pvMax(x1, i);
                y0 = pvMin(y0, j);
                y1 = pvMax(y1, j);
            }
        }
        if (x1 < 0) continue;
        // One cell more on every side: smoothed edges and the rim of the shadow look at the neighbours.
        const int cx = it.ox + (x0 - 1) * scale, cw = pvMin<int>((x1 - x0 + 3) * scale, it.v1 - cx);
        if (cw > 0) addDirty(SceneRect{i16(cx), i16(it.oy + (y0 - 1) * scale), i16(cw), i16((y1 - y0 + 3) * scale)});
    }
}

void Scene::rememberPet(const Item& it) {
    for (int i = 0; i < PetCanvas::kPixels; ++i) petPixels_[i] = it.canvas->pixels[i];
    for (int i = 0; i < PetCanvas::kPaletteSize; ++i) petPalette_[i] = it.canvas->palette[i];
    petItem_ = it;
    petValid_ = true;
}

bool Scene::draw(SceneOutput& out) {
    const uint32_t t0 = clock_ ? clock_() : 0;
    if (background_ != shownBackground_) full_ = true;
    dirtyCount_ = 0;

    // Comparison in drawing order: identical elements stay, everything in between is
    // changed (removed, new or reordered).
    Shown now[kMaxItems];
    int next = 0;
    // Partial redraw knows one pet and one particle system per scene; with more of them their whole rectangles are drawn.
    int pets = 0, particles = 0;
    for (int i = 0; i < count_; ++i) {
        pets += items_[i].kind == Kind::Pet;
        particles += items_[i].kind == Kind::Particles;
    }
    for (int i = 0; i < count_; ++i) {
        const Item& it = items_[i];
        now[i] = Shown{hashOf(it), SceneRect{it.x, it.y, it.w, it.h}, it.kind};
        if ((it.kind == Kind::Particles && particles == 1 && fxValid_) || (it.kind == Kind::Pet && pets == 1 && petMovedOnly(it))) {
            int j = next;
            while (j < shownCount_ && shown_[j].kind != it.kind) ++j;
            if (it.kind == Kind::Particles) {
                const bool changed = j >= shownCount_ || shown_[j].hash != now[i].hash;
                if (changed) {
                    for (int k = 0; k < fxCount_; ++k) addDirty(fxRects_[k]);
                    ParticleDraw d;
                    for (int k = 0; k < it.particles->count(); ++k) {
                        if (!it.particles->describe(k, d)) continue;
                        addDirty(SceneRect{d.x, d.y, i16(d.sprite->w), i16(d.sprite->h)});
                    }
                }
                if (j < shownCount_) {
                    while (next < j) addDirty(shown_[next++].rect);
                    next = j + 1;
                }
                continue;
            }
            if (j < shownCount_) {
                while (next < j) addDirty(shown_[next++].rect);
                next = j + 1;
                if (shown_[j].hash != now[i].hash) addPetChanges(it);
                continue;
            }
        }
        int j = next;
        while (j < shownCount_ && !(shown_[j].hash == now[i].hash && shown_[j].rect.x == it.x && shown_[j].rect.y == it.y &&
                                    shown_[j].rect.w == it.w && shown_[j].rect.h == it.h)) {
            ++j;
        }
        if (j < shownCount_) {
            while (next < j) addDirty(shown_[next++].rect);
            next = j + 1;
        } else {
            addDirty(now[i].rect);
        }
    }
    while (next < shownCount_) addDirty(shown_[next++].rect);
    petValid_ = false;
    fxValid_ = particles == 1;
    fxCount_ = 0;
    for (int i = 0; i < count_; ++i) {
        shown_[i] = now[i];
        if (items_[i].kind == Kind::Pet && pets == 1) rememberPet(items_[i]);
        if (items_[i].kind == Kind::Particles && particles == 1) {
            ParticleDraw d;
            for (int k = 0; k < items_[i].particles->count(); ++k) {
                if (items_[i].particles->describe(k, d)) fxRects_[fxCount_++] = SceneRect{d.x, d.y, i16(d.sprite->w), i16(d.sprite->h)};
            }
        }
    }
    shownCount_ = count_;
    shownBackground_ = background_;

    if (full_) {
        dirty_[0] = SceneRect{0, 0, i16(width_), i16(height_)};
        dirtyCount_ = 1;
        full_ = false;
    }
    if (dirtyCount_ == 0) return false;

    const uint16_t bg = wire(background_);
    for (int d = 0; d < dirtyCount_; ++d) {
        const SceneRect& r = dirty_[d];
        const int rows = pvMin<int>(kStripRows, kStripPixels / r.w);
        for (int y = r.y; y < r.y + r.h; y += rows) {
            uint16_t* buf = out.acquire();
            if (buf == nullptr) {
                full_ = true;  // image incomplete: everything next time
                return false;
            }
            Strip s{buf, r.x, y, r.w, pvMin<int>(rows, r.y + r.h - y)};
            s.fill(s.x, s.y, s.w, s.h, bg);
            for (int i = 0; i < count_; ++i) drawItem(items_[i], s);
            out.window(s.x, s.y, s.w, s.h);
            out.send(buf, s.w * s.h);
            stats_.pixels += static_cast<uint32_t>(s.w * s.h);
        }
        ++stats_.rects;
    }
    ++stats_.frames;
    if (clock_) {
        stats_.lastUs = clock_() - t0;
        if (stats_.lastUs > stats_.maxUs) stats_.maxUs = stats_.lastUs;
    }
    return true;
}

}  // namespace luxel
