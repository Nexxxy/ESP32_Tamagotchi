// LUXEL - colours, image table and test images (see LUXEL/Assets.h).

#include "LUXEL/Assets.h"

#include "LUXEL/Scene.h"
#include "LUXEL/Types.h"

namespace luxel {

namespace {

struct Named {
    Rgb rgb;
    const char* name;
};

constexpr Named kColors[kColorCount] = {
    {{0, 0, 0}, "Schwarz"},        {{255, 255, 255}, "Weiß"},   {{80, 80, 88}, "Dunkelgr"}, {{180, 180, 188}, "Hellgr"},
    {{224, 56, 56}, "Rot"},        {{136, 24, 32}, "Dkl-rot"},  {{244, 140, 32}, "Orange"}, {{248, 212, 48}, "Gelb"},
    {{64, 176, 72}, "Grün"},       {{24, 100, 48}, "Dkl-grün"}, {{48, 104, 224}, "Blau"},   {{24, 40, 120}, "Dkl-blau"},
    {{140, 200, 244}, "Hellblau"}, {{140, 72, 196}, "Lila"},    {{140, 92, 52}, "Braun"},   {{244, 144, 184}, "Rosa"},
};

constexpr ImageInfo kImages[] = {
#define LUXEL_INFO(id, name, w, h, phases, fps) {name, w, h, phases, fps},
    LUXEL_IMAGES(LUXEL_INFO)
#undef LUXEL_INFO
};

constexpr int kImageCount = static_cast<int>(ImageId::Count);
constexpr int kGalleryTop = 34, kGalleryLeft = 12, kGalleryRight = 268, kGalleryBottom = 226;

// Shelf packing of the images in id order; calls f(id, x, y) for the images of the
// page and returns the page count. Full-screen images take one page each (from 0,0).
template <class F>
int packGallery(int page, F&& f) {
    int p = 0, x = kGalleryLeft, y = kGalleryTop, rowH = 0;
    bool used = false;
    for (int i = 0; i < kImageCount; ++i) {
        const ImageInfo& in = kImages[i];
        const bool full = in.w > kGalleryRight - kGalleryLeft || in.h > kGalleryBottom - kGalleryTop;
        if (full) {
            if (used) ++p;
            if (p == page) f(static_cast<ImageId>(i), 0, 0);
            ++p;
            x = kGalleryLeft;
            y = kGalleryTop;
            rowH = 0;
            used = false;
            continue;
        }
        if (x + in.w > kGalleryRight) {
            x = kGalleryLeft;
            y += rowH + 4;
            rowH = 0;
        }
        if (y + in.h > kGalleryBottom) {
            ++p;
            x = kGalleryLeft;
            y = kGalleryTop;
            rowH = 0;
        }
        if (p == page) f(static_cast<ImageId>(i), x, y);
        used = true;
        x += in.w + 4;
        if (in.h > rowH) rowH = in.h;
    }
    return p + (used ? 1 : 0);
}

char* number(char* out, int v) {
    char tmp[12];
    int n = 0;
    do {
        tmp[n++] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (v > 0 && n < 11);
    while (n > 0) *out++ = tmp[--n];
    *out = '\0';
    return out;
}

}  // namespace

uint16_t color565(Color c) {
    const int i = static_cast<int>(c);
    return i < kColorCount ? toRgb565(kColors[i].rgb) : 0;
}

const char* colorName(Color c) {
    const int i = static_cast<int>(c);
    return i < kColorCount ? kColors[i].name : "";
}

const ImageInfo& imageInfo(ImageId id) {
    const int i = static_cast<int>(id);
    return kImages[i < kImageCount ? i : 0];
}

void buildTestScreen(Scene& s, uint32_t nowMs) {
    const int w = s.width(), h = s.height();
    s.begin(Color::Black, nowMs);
    s.rect(0, 0, w, h, Color::White, Color::None);
    s.rect(8, 8, w - 16, h - 16, Color::Yellow, Color::None);
    char t[32];
    char* p = number(t, w);
    *p++ = 'x';
    number(p, h);
    s.text((w - Scene::textWidth(t, 2)) / 2, 20, t, 2, Color::White);
    const int cw = (w - 40) / 4, ch = (h - 72) / 4;
    for (int i = 0; i < kColorCount; ++i) {
        const int x = 20 + (i % 4) * cw, y = 44 + (i / 4) * ch;
        const Color c = static_cast<Color>(i);
        s.rect(x, y, cw - 4, ch - 4, Color::LightGray, c);
        const Color ink = (i == 0 || i == 2 || i == 5 || i == 9 || i == 11) ? Color::White : Color::Black;
        char n[8];
        number(n, i);
        s.text(x + 3, y + 3, n, 1, ink);
        s.text(x + 3, y + ch - 14, colorName(c), 1, ink);
    }
}

int galleryPageCount() {
    return packGallery(-1, [](ImageId, int, int) {});
}

void buildGallery(Scene& s, int page, uint32_t nowMs) {
    const int pages = galleryPageCount();
    page = page < 0 ? 0 : (page >= pages ? pages - 1 : page);
    s.begin(Color::Black, nowMs);
    packGallery(page, [&](ImageId id, int x, int y) { s.image(id, x, y); });
    char t[24] = "Seite ";
    char* p = number(t + 6, page + 1);
    *p++ = '/';
    number(p, pages);
    s.text((s.width() - Scene::textWidth(t, 1)) / 2, 14, t, 1, Color::White, Color::Black);
}

}  // namespace luxel
