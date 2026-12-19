// LUXEL - colours, image table and test images (see LUXEL/Assets.h).

#include "LUXEL/Assets.h"

#include "LUXEL/Art.h"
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

// Extra shades of the art palette (indices 16.., names in Art.h namespace ac, same order).
// clang-format off
constexpr Rgb kArtExtra[] = {
    // Room and window
    {146, 194, 236}, {190, 222, 244}, {236, 230, 218}, {178, 168, 154}, {182, 124,  70}, {132,  86,  48}, { 92,  58,  32}, {212, 156,  96},
    { 64, 136, 230}, {176, 224, 252}, {  8,  12,  48}, { 38,  52, 120}, {196, 198, 210}, {255, 238, 130}, {255, 200,  60}, {196, 210, 232},
    // Icons
    {255, 124, 112}, {255, 196, 108}, {212, 160,  24}, {132, 176, 255}, { 30,  72, 176}, {192, 140,  86}, { 96,  60,  30}, {136, 224, 124},
    { 28, 118,  54}, {255, 200, 224}, {204,  92, 138}, {128, 128, 140}, {224, 224, 232}, {250, 234, 200}, {214, 188, 148}, {150, 164, 186},
    { 88, 100, 126}, {216, 228, 242}, {234, 198,  92}, {190, 146,  50}, {176, 224, 255}, {194, 136, 242}, {178, 122,  62}, {255, 214,  80},
    {236, 236, 214}, {196, 196, 176}, { 10,  14,  40}, {255, 226, 150}, {116,  66, 104}, {164, 108, 144},
    // Rooms
    {226, 240, 246}, {170, 198, 214},
};
// clang-format on
static_assert(16 + sizeof(kArtExtra) / sizeof(kArtExtra[0]) == ac::End, "kArtExtra must have one entry per name in ac");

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

Rgb colorRgb(Color c) {
    const int i = static_cast<int>(c);
    return i < kColorCount ? kColors[i].rgb : Rgb{0, 0, 0};
}

Rgb artRgb(uint8_t index) {
    if (index < kColorCount) return kColors[index].rgb;
    const int e = index - kColorCount;
    return e < static_cast<int>(sizeof(kArtExtra) / sizeof(kArtExtra[0])) ? kArtExtra[e] : Rgb{0, 0, 0};
}

uint16_t artColor565(uint8_t index) {
    return toRgb565(artRgb(index));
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
