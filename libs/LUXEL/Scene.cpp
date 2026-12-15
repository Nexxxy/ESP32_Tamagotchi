// LUXEL - scene (see LUXEL/Scene.h).

#include "LUXEL/Scene.h"

#include "LUXEL/Art.h"
#include "LUXEL/Font.h"
#include "LUXEL/Materials.h"

namespace luxel {

namespace {

constexpr uint16_t swap16(uint16_t c) {
    return static_cast<uint16_t>((c << 8) | (c >> 8));
}
uint16_t wire(Color c) {
    return swap16(color565(c));
}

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

bool touches(const SceneRect& a, const SceneRect& b) {
    return a.x <= b.x + b.w && b.x <= a.x + a.w && a.y <= b.y + b.h && b.y <= a.y + a.h;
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

Scene::Scene(int width, int height) : width_(pvClamp(width, 1, kStripPixels)), height_(pvClamp(height, 1, 4096)) {}

void Scene::begin(Color background, uint32_t nowMs) {
    background_ = background == Color::None ? Color::Black : background;
    now_ = nowMs;
    count_ = 0;
    textUsed_ = 0;
    dropped_ = 0;
    nextMs_ = Creature::kNeverMs;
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

void Scene::pet(Creature& c, PetCanvas& canvas, int x, int y, int scale, Color shadow) {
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
    if (Item* it = add(Kind::Pet, x + x0 * scale, y + y0 * scale, (x1 - x0 + 1) * scale, (y1 - y0 + 1) * scale)) {
        it->a = static_cast<uint8_t>(shadow);
        it->v0 = i16(scale);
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

// Draw the shapes of an image scaled to its size, clipped to the image and
// the strip. Calculation is in half pixels (pixel center = 2x + 1).
void Scene::drawArt(Strip& s, ImageId id, int ix, int iy, int phase) const {
    const ImageInfo& info = imageInfo(id);
    const ArtDef& art = imageArt(id);
    const int clipX0 = pvMax(ix, s.x), clipX1 = pvMin(ix + static_cast<int>(info.w), s.x + s.w);
    const int clipY0 = pvMax(iy, s.y), clipY1 = pvMin(iy + static_cast<int>(info.h), s.y + s.h);
    if (clipX0 >= clipX1 || clipY0 >= clipY1) return;
    auto gx = [&](int v) { return ix + v * info.w / art.gridW; };
    auto gy = [&](int v) { return iy + v * info.h / art.gridH; };

    for (int k = 0; k < art.count; ++k) {
        const ArtShape& sh = art.shapes[k];
        if (sh.phase() >= 0 && sh.phase() != phase) continue;
        const uint16_t color = wire(static_cast<Color>(sh.color));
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
        if (kind == ShapeKind::Rect) {
            s.fill(cx0, cy0, cx1 - cx0, cy1 - cy0, color);
            continue;
        }
        const int64_t bw = x1 - x0, bh = y1 - y0;
        for (int y = cy0; y < cy1; ++y) {
            for (int x = cx0; x < cx1; ++x) {
                // Position relative to the center or corner in half pixels.
                const int64_t dx = 2 * x + 1 - (x0 + x1), dy = 2 * y + 1 - (y0 + y1);
                const int64_t fromTop = 2 * (y - y0) + 2, fromLeft = 2 * (x - x0) + 2;
                const int64_t adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
                bool in = false;
                switch (kind) {
                    case ShapeKind::Ellipse:
                        in = dx * dx * bh * bh + dy * dy * bw * bw <= bw * bw * bh * bh;
                        break;
                    case ShapeKind::Ring: {
                        const int64_t iw = bw - 2 * thick, ih = bh - 2 * thick;
                        in = dx * dx * bh * bh + dy * dy * bw * bw <= bw * bw * bh * bh &&
                             (iw <= 0 || ih <= 0 || dx * dx * ih * ih + dy * dy * iw * iw > iw * iw * ih * ih);
                        break;
                    }
                    case ShapeKind::TriUp:
                        in = adx * 2 * bh <= bw * fromTop;
                        break;
                    case ShapeKind::TriDown:
                        in = adx * 2 * bh <= bw * (2 * bh - fromTop + 2);
                        break;
                    case ShapeKind::TriLeft:
                        in = ady * 2 * bw <= bh * fromLeft;
                        break;
                    case ShapeKind::TriRight:
                        in = ady * 2 * bw <= bh * (2 * bw - fromLeft + 2);
                        break;
                    case ShapeKind::Line: {
                        const int64_t ax = 2 * gx(sh.x), ay = 2 * gy(sh.y);
                        const int64_t vx = 2 * gx(sh.w) - ax, vy = 2 * gy(sh.h) - ay;
                        const int64_t px = 2 * x + 1 - ax, py = 2 * y + 1 - ay;
                        const int64_t len2 = vx * vx + vy * vy;
                        int64_t t = px * vx + py * vy;
                        t = t < 0 ? 0 : (t > len2 ? len2 : t);
                        // Distance to the nearest point of the segment <= half the thickness.
                        const int64_t ex = len2 ? px - vx * t / len2 : px, ey = len2 ? py - vy * t / len2 : py;
                        in = ex * ex + ey * ey <= static_cast<int64_t>(thick) * thick + 1;
                        break;
                    }
                    default:
                        break;
                }
                if (in) s.p[(y - s.y) * s.w + (x - s.x)] = color;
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
            for (int k = 0; k < 2; ++k) {
                const int m = k == 0 ? it.v1 : it.v2;
                if (m < 0) continue;
                s.fill(it.x + 1 + (inner - 1) * m / 100, it.y + 1, 1, it.h - 2, wire(Color::White));
            }
            frame(c);
            if (it.ox != 0) {
                char t[8];
                int n = 0;
                if (it.v0 >= 100) t[n++] = '1';
                if (it.v0 >= 10) t[n++] = static_cast<char>('0' + it.v0 / 10 % 10);
                t[n++] = static_cast<char>('0' + it.v0 % 10);
                t[n++] = '%';
                t[n] = '\0';
                const int scale = pvMax(1, (it.h - 4) / kFontCellH);
                const int tx = it.x + (it.w - n * kFontCellW * scale) / 2;
                const int ty = it.y + (it.h - kFontHeight * scale) / 2;
                drawText(s, tx + 1, ty + 1, t, scale, wire(Color::Black));
                drawText(s, tx, ty, t, scale, wire(Color::White));
            }
            break;
        }
        case Kind::Image:
            drawArt(s, static_cast<ImageId>(it.a), it.x, it.y, it.v0);
            break;
        case Kind::Pet: {
            const PetCanvas& cv = *it.canvas;
            const int scale = it.v0;
            for (int j = 0; j < PetCanvas::kHeight; ++j) {
                const int y = it.oy + j * scale;
                if (y >= s.y + s.h || y + scale <= s.y) continue;
                for (int i = 0; i < PetCanvas::kWidth; ++i) {
                    const uint8_t v = cv.pixels[j * PetCanvas::kWidth + i];
                    if (v == 0) continue;
                    uint16_t col;
                    if (v == kPalGroundShadow) {
                        if (a == Color::None) continue;
                        col = wire(a);
                    } else {
                        col = swap16(cv.palette[v]);
                    }
                    s.fill(it.ox + i * scale, y, scale, scale, col);
                }
            }
            break;
        }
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
    if (dirtyCount_ > kMaxDirty) full_ = true;
}

bool Scene::draw(SceneOutput& out) {
    const uint32_t t0 = clock_ ? clock_() : 0;
    if (background_ != shownBackground_) full_ = true;
    dirtyCount_ = 0;

    // Comparison in drawing order: identical elements stay, everything in between is
    // changed (removed, new or reordered).
    Shown now[kMaxItems];
    int next = 0;
    for (int i = 0; i < count_; ++i) {
        const Item& it = items_[i];
        now[i] = Shown{hashOf(it), SceneRect{it.x, it.y, it.w, it.h}};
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
    for (int i = 0; i < count_; ++i) shown_[i] = now[i];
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
