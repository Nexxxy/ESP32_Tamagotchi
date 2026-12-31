/*
 * LUXEL - 16 base colours, image ids with size/phases and the test images.
 *
 * All images are created procedurally from shape lists (Art.h); there are no bitmaps.
 */
#ifndef LUXEL_ASSETS_H
#define LUXEL_ASSETS_H

#include <stdint.h>

#include "LUXEL/Types.h"

namespace luxel {

class Scene;

enum class Color : uint8_t {
    Black = 0,
    White,
    DarkGray,
    LightGray,
    Red,
    DarkRed,
    Orange,
    Yellow,
    Green,
    DarkGreen,
    Blue,
    DarkBlue,
    LightBlue,
    Purple,
    Brown,
    Pink,
    None = 255  // do not draw
};
constexpr int kColorCount = 16;

uint16_t color565(Color c);  // RGB565 (CPU byte order); None -> 0
const char* colorName(Color c);

// Art palette: the images use 64 colours. 0..15 are the Color values above, 16..63 are extra shades
// (wood, sky, metal, highlights ...) that only the shape lists (Art.h) can address by number.
constexpr int kArtColorCount = 64;
Rgb artRgb(uint8_t index);  // 8:8:8 of an art colour (index >= 64 -> black)
Rgb colorRgb(Color c);      // 8:8:8 of a base colour (None -> black)
uint16_t artColor565(uint8_t index);

// Id, name, width, height, phases, frames per second.
// clang-format off
#define LUXEL_IMAGES(X)                             \
    X(RoomBackground, "Zimmer", 280, 240, 1, 0)     \
    X(RoomKitchen, "Küche", 280, 240, 1, 0)         \
    X(RoomBathroom, "Bad", 280, 240, 1, 0)          \
    X(RoomSickroom, "Krankenzimmer", 280, 240, 1, 0)\
    X(RoomPlayroom, "Spielzimmer", 280, 240, 1, 0)  \
    X(RoomUtility, "Abstellraum", 280, 240, 1, 0)   \
    X(WindowSun, "Sonne", 64, 64, 3, 2)             \
    X(WindowMoon, "Mond", 64, 64, 3, 2)             \
    X(Star, "Stern", 8, 8, 1, 0)                    \
    X(LampOn, "An", 32, 64, 1, 0)                   \
    X(LampOff, "Aus", 32, 64, 1, 0)                 \
    X(Door, "Tür", 80, 136, 1, 0)                   \
    X(DoorNote, "Zettel", 80, 136, 1, 0)            \
    X(DoorOpen, "Offen", 80, 136, 1, 0)             \
    X(Poop, "Haufen", 40, 40, 2, 2)                 \
    X(Stink, "Gestank", 40, 24, 2, 2)               \
    X(Flies, "Fliegen", 40, 24, 2, 2)               \
    X(SymHunger, "Hungr", 32, 32, 1, 0)             \
    X(SymBored, "Lang", 32, 32, 1, 0)               \
    X(SymDirty, "Dreck", 32, 32, 1, 0)              \
    X(SymFull, "Voll", 32, 32, 1, 0)                \
    X(SymTired, "Müde", 32, 32, 1, 0)               \
    X(SymWeak, "Matt", 32, 32, 1, 0)                \
    X(SymAlreadyClean, "Saub", 32, 32, 1, 0)        \
    X(SymNoPoop, "Kein", 32, 32, 1, 0)              \
    X(SymStillDay, "Tag", 32, 32, 1, 0)             \
    X(SymClock, "Uhr", 32, 32, 1, 0)                \
    X(SymIllnessDeath, "Ursa", 32, 32, 1, 0)        \
    X(SymSick, "Krank", 32, 32, 1, 0)               \
    X(SymZzz, "Zzz", 32, 32, 2, 2)                  \
    X(SymCross, "Kreuz", 32, 32, 1, 0)              \
    X(MenuPlay, "Spielen", 144, 144, 1, 0)          \
    X(MenuFeed, "Füttern", 144, 144, 1, 0)          \
    X(MenuClean, "Putzen", 144, 144, 1, 0)          \
    X(MenuBathe, "Baden", 144, 144, 1, 0)           \
    X(MenuMedicine, "Medizin", 144, 144, 1, 0)      \
    X(MenuCare, "Betreuung", 144, 144, 1, 0)        \
    X(MenuBack, "Zurück", 144, 144, 1, 0)           \
    X(MenuSelect, "Wahl", 144, 144, 1, 0)           \
    X(FoodFish, "Fisch", 144, 144, 1, 0)            \
    X(FoodOwlFish, "E-Fisch", 144, 144, 1, 0)       \
    X(FoodBone, "Knochen", 144, 144, 1, 0)          \
    X(FoodCake, "Kuchen", 144, 144, 1, 0)           \
    X(DiffEasy, "Leicht", 144, 144, 1, 0)           \
    X(DiffEasySmall, "Leicht", 24, 24, 1, 0)        \
    X(DiffNormal, "Normal", 144, 144, 1, 0)         \
    X(DiffNormalSmall, "Normal", 24, 24, 1, 0)      \
    X(DiffHard, "Schwer", 144, 144, 1, 0)           \
    X(DiffHardSmall, "Schwer", 24, 24, 1, 0)        \
    X(DiffUltra, "Ultra", 144, 144, 1, 0)           \
    X(DiffUltraSmall, "Ultra", 24, 24, 1, 0)        \
    X(KeyIdle, "Taste", 48, 48, 1, 0)               \
    X(KeyHold, "Halten", 48, 48, 1, 0)              \
    X(StatHp, "HP", 48, 48, 1, 0)                   \
    X(StatSatiety, "Satt", 48, 48, 1, 0)            \
    X(StatFitness, "Fitness", 48, 48, 1, 0)         \
    X(StatFun, "Spaß", 48, 48, 1, 0)                \
    X(StatHygiene, "Hygiene", 48, 48, 1, 0)         \
    X(LevelNormal, "Normal", 48, 48, 1, 0)          \
    X(LevelHard, "Schwer", 48, 48, 1, 0)            \
    X(LevelUltra, "Ultra", 48, 48, 1, 0)            \
    X(AnswerYes, "Ja", 144, 144, 1, 0)              \
    X(AnswerNo, "Nein", 144, 144, 1, 0)             \
    X(CodeDot, "o", 24, 24, 1, 0)                   \
    X(CodeDotEmpty, ".", 24, 24, 1, 0)              \
    X(ScreenTitle, "Neu (Titelbild)", 280, 240, 1, 0)\
    X(ScreenComingSoon, "Coming soon", 280, 240, 1, 0)\
    X(ScreenReset, "Reset", 280, 240, 1, 0)         \
    X(HealPlus, "Heilt", 24, 24, 1, 0)              \
    X(SickLampOn, "Licht", 80, 32, 1, 0)
// clang-format on

enum class ImageId : uint8_t {
#define LUXEL_ID(id, name, w, h, phases, fps) id,
    LUXEL_IMAGES(LUXEL_ID)
#undef LUXEL_ID
        Count
};

struct ImageInfo {
    const char* name;
    uint16_t w, h;
    uint8_t phases;
    uint8_t fps;
};

const ImageInfo& imageInfo(ImageId id);

// Test image: frame at the edge and 8 px inside, 16 colour swatches with number and name, size.
// The functions call scene.begin() themselves; afterwards only scene.draw() is needed.
void buildTestScreen(Scene& scene, uint32_t nowMs);
// Gallery of all image ids with page count; page 0 .. galleryPageCount()-1.
int galleryPageCount();
void buildGallery(Scene& scene, int page, uint32_t nowMs);

}  // namespace luxel

#endif /* LUXEL_ASSETS_H */
