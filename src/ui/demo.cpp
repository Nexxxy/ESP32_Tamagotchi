#include "src/ui/demo.h"

#include <cstring>

namespace ui {

namespace {

using gfx::Color;
using gfx::SpriteId;
using gfx::Vec2;

constexpr Vec2 vec(int x, int y) { return Vec2{static_cast<int16_t>(x), static_cast<int16_t>(y)}; }

// ---- testpattern -------------------------------------------------------------------------

// Base colors in palette order: short name and whether dark text reads better on it.
struct Swatch {
    const char* name;
    bool darkText;
};

constexpr Swatch kSwatches[16] = {
    {"Black", false},  {"White", true},   {"DkGray", false}, {"LtGray", true},
    {"Red", false},    {"DkRed", false},  {"Orange", true},  {"Yellow", true},
    {"Green", true},   {"DkGreen", false}, {"Blue", false},  {"DkBlue", false},
    {"LtBlue", true},  {"Purple", false}, {"Brown", false},  {"Pink", true},
};

// Safe area: the rounded corners (radius gfx::kCornerRadius = 26) hide the pixels near the
// corners; a frame inset by 8 px has its corner pixels just inside the round corner.
constexpr int kSafeInset = 8;

// Appends the decimal digits of v to buf at pos; returns the new length.
size_t appendUnsigned(char* buf, size_t pos, uint32_t v) {
    char tmp[10];
    size_t n = 0;
    do {
        tmp[n++] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (v);
    while (n) buf[pos++] = tmp[--n];
    return pos;
}

size_t appendText(char* buf, size_t pos, const char* text) {
    while (*text) buf[pos++] = *text++;
    return pos;
}

void testpattern(gfx::Engine& e, uint32_t) {
    e.clear(Color::Black);
    e.beginScene();

    // Screen frame (corners are cut by the display) and the safe-area frame.
    e.box({vec(0, 0), vec(gfx::kScreenW, gfx::kScreenH), Color::White, Color::None});
    e.box({vec(kSafeInset, kSafeInset),
           vec(gfx::kScreenW - 2 * kSafeInset, gfx::kScreenH - 2 * kSafeInset),
           Color::Yellow,
           Color::None});

    // Centered label (size 2: 12 px per character).
    e.text({vec((gfx::kScreenW - 8 * 12) / 2, 16), 2, "Testbild", Color::White, Color::None});

    // 4 x 4 swatches: index (size 2) and name (size 1).
    constexpr int kCols = 4, kCellW = 50, kCellH = 50, kGap = 4;
    constexpr int kGridW = kCols * kCellW + (kCols - 1) * kGap;  // 212
    constexpr int kLeft = (gfx::kScreenW - kGridW) / 2;
    constexpr int kTop = 42;
    for (int i = 0; i < 16; ++i) {
        const int x = kLeft + (i % kCols) * (kCellW + kGap);
        const int y = kTop + (i / kCols) * (kCellH + kGap);
        const Color base = static_cast<Color>(i);
        // A swatch next to the same-colored frame would vanish: use a contrasting outline.
        const Color outline = (i == 2 || i == 0) ? Color::LightGray : Color::DarkGray;
        e.box({vec(x, y), vec(kCellW, kCellH), outline, base});
        const Color ink = kSwatches[i].darkText ? Color::Black : Color::White;
        char idx[3];
        const size_t n = appendUnsigned(idx, 0, static_cast<uint32_t>(i));
        idx[n] = '\0';
        e.text({vec(x + 4, y + 5), 2, idx, ink, Color::None});
        e.text({vec(x + 4, y + 28), 1, kSwatches[i].name, ink, Color::None});
    }

    char info[32];
    size_t n = appendUnsigned(info, 0, gfx::kScreenW);
    n = appendText(info, n, "x");
    n = appendUnsigned(info, n, gfx::kScreenH);
    n = appendText(info, n, "  corner R");
    n = appendUnsigned(info, n, gfx::kCornerRadius);
    info[n] = '\0';
    e.text({vec((gfx::kScreenW - static_cast<int>(n) * 6) / 2, 260), 1, info, Color::LightGray,
            Color::None});
    e.endScene();
}

// ---- status ------------------------------------------------------------------------------

struct StatusBar {
    const char* label;
    uint16_t period;  // steps for one up-and-down (even)
    uint16_t offset;  // start position within the period
    Color full;
};

constexpr StatusBar kStatus[kStatusBars] = {
    {"Hunger", 30, 0, Color::Orange},
    {"Durst", 44, 11, Color::LightBlue},
    {"Energie", 58, 25, Color::Yellow},
    {"Laune", 36, 7, Color::Pink},
    {"Hygiene", 70, 40, Color::Green},
};

void status(gfx::Engine& e, uint32_t step) {
    e.clear(Color::Black);
    e.beginScene();
    e.text({vec((gfx::kScreenW - 6 * 12) / 2, 12), 2, "Status", Color::White, Color::None});
    e.anim({vec((gfx::kScreenW - 96) / 2, 34), SpriteId::CAT_BABY_IDLE});

    constexpr int kLabelX = 14, kBarX = 64, kBarW = 156, kBarH = 18, kTop = 146, kPitch = 24;
    for (size_t i = 0; i < kStatusBars; ++i) {
        const int y = kTop + static_cast<int>(i) * kPitch;
        e.text({vec(kLabelX, y + (kBarH - 7) / 2), 1, kStatus[i].label, Color::White,
                Color::None});
        e.bar({{vec(kBarX, y), vec(kBarW, kBarH), Color::White, Color::None},
               statusValue(i, step),
               kStatus[i].full,
               Color::DarkGray,
               {25, 0},
               true});
    }
    e.endScene();
}

// ---- room --------------------------------------------------------------------------------

// Room: window and lamp, the cat sleeps, a poo lies in front of the lamp (drawn later = on top).
void room(gfx::Engine& e, uint32_t) {
    e.clear(Color::Black);
    e.beginScene();
    e.sprite({vec(160, 24), SpriteId::ROOM_WINDOW_SUN});
    e.sprite({vec(0, 80), SpriteId::ROOM_LAMP_ON});
    e.anim({vec(100, 100), SpriteId::CAT_BABY_SLEEPING});
    e.anim({vec(0, 100), SpriteId::ROOM_POO_FRESH});
    e.endScene();
}

// ---- gallery -----------------------------------------------------------------------------

constexpr int kGalleryGap = 2;
constexpr int kGalleryFooterH = 10;                      // bottom strip for the page label
constexpr int kGalleryAreaH = gfx::kScreenH - kGalleryFooterH;

// Shelf layout of the sprites from `first` on: left to right, a new row when the next one
// does not fit the width; the page ends when the next one does not fit the height (the first
// sprite of a page is always placed, even a full-screen one). Places the sprites on the
// engine if it is given. Returns the index after the last sprite of the page.
uint16_t layoutPage(uint16_t first, gfx::Engine* e) {
    int x = 0, y = 0, rowH = 0;
    uint16_t i = first;
    for (; i < gfx::kSpriteCount; ++i) {
        const SpriteId id = static_cast<SpriteId>(i);
        const gfx::SpriteInfo& info = gfx::spriteInfo(id);
        const int w = info.width, h = info.height;
        if (x > 0 && x + w > gfx::kScreenW) {  // next row
            y += rowH + kGalleryGap;
            x = 0;
            rowH = 0;
        }
        if (i > first && y + h > kGalleryAreaH) break;  // page full
        if (e) {
            if (info.phases > 1) e->anim({vec(x, y), id});
            else e->sprite({vec(x, y), id});
        }
        x += w + kGalleryGap;
        if (h > rowH) rowH = h;
    }
    return i;
}

// First sprite index of every page (the last entry is the end marker kSpriteCount).
uint16_t pageStart(uint32_t page) {
    uint16_t first = 0;
    for (uint32_t p = 0; p < page && first < gfx::kSpriteCount; ++p) first = layoutPage(first, nullptr);
    return first;
}

void gallery(gfx::Engine& e, uint32_t step) {
    const uint32_t pages = galleryPageCount();
    const uint32_t page = step % pages;
    const uint16_t first = pageStart(page);

    e.clear(Color::Black);
    e.beginScene();
    const uint16_t end = layoutPage(first, &e);

    // Footer "page 3/72  #12-15" (sprite numbers are 1-based).
    char label[40];
    size_t n = appendText(label, 0, "page ");
    n = appendUnsigned(label, n, page + 1);
    n = appendText(label, n, "/");
    n = appendUnsigned(label, n, pages);
    n = appendText(label, n, "  #");
    n = appendUnsigned(label, n, static_cast<uint32_t>(first) + 1);
    n = appendText(label, n, "-");
    n = appendUnsigned(label, n, end);
    label[n] = '\0';
    e.text({vec(30, gfx::kScreenH - 9), 1, label, Color::LightGray, Color::Black});
    e.endScene();
}

// ---- scene list --------------------------------------------------------------------------

struct SceneEntry {
    const char* name;
    void (*build)(gfx::Engine&, uint32_t step);
    uint32_t stepMs;  // 0 = no step
};

const SceneEntry kScenes[] = {
    {"testpattern", testpattern, 0},
    {"status", status, 1000},
    {"room", room, 0},
    {"gallery", gallery, 2000},
};

constexpr size_t kSceneCount = sizeof(kScenes) / sizeof(kScenes[0]);

const SceneEntry* find(const char* name) {
    if (!name) return nullptr;
    for (const SceneEntry& s : kScenes)
        if (std::strcmp(s.name, name) == 0) return &s;
    return nullptr;
}

}  // namespace

size_t sceneCount() { return kSceneCount; }

const char* sceneName(size_t i) { return i < kSceneCount ? kScenes[i].name : nullptr; }

bool buildScene(const char* name, gfx::Engine& engine, uint32_t step) {
    const SceneEntry* s = find(name);
    if (!s) return false;
    s->build(engine, step);
    return true;
}

uint32_t sceneStepMs(const char* name) {
    const SceneEntry* s = find(name);
    return s ? s->stepMs : 0;
}

uint8_t statusValue(size_t index, uint32_t step) {
    if (index >= kStatusBars) return 0;
    const StatusBar& b = kStatus[index];
    const uint32_t t = (step + b.offset) % b.period;
    const uint32_t half = b.period / 2;
    const uint32_t up = t <= half ? t : b.period - t;  // 0 .. half .. 0
    return static_cast<uint8_t>(up * 100 / half);
}

uint32_t galleryPageCount() {
    uint32_t pages = 0;
    for (uint16_t first = 0; first < gfx::kSpriteCount; first = layoutPage(first, nullptr)) ++pages;
    return pages ? pages : 1;
}

}  // namespace ui
