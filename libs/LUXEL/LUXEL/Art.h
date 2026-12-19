/*
 * LUXEL - procedural images: for each image id a short list of shapes (8 bytes per
 * shape) on its own design grid, which is scaled to the image size when drawing. No
 * bitmaps in flash.
 *
 * A shape has a kind (rectangle, ellipse, triangle, line, ring), an optional animation phase
 * and thickness, and an effect byte: translucency (blended over what is below it) and gradients
 * (vertical or horizontal, ordered-dithered to RGB565, or fading in alpha). Colours are numbers of the art
 * palette (Assets.h): 0..15 the base colours, 16..63 the extra shades named in `ac` below.
 */
#ifndef LUXEL_ART_H
#define LUXEL_ART_H

#include <stdint.h>

#include "LUXEL/Assets.h"

namespace luxel {

// Names of the extra art colours (indices 16..); the RGB table is in Assets.cpp in the same order.
namespace ac {
enum : uint8_t {
    // Room and window
    WallTop = 16, WallBottom, SkirtLight, SkirtDark, WoodFar, WoodNear, WoodLine, WoodLight,
    SkyDayTop, SkyDayLow, SkyNightTop, SkyNightLow, FrameShade, SunCore, SunEdge, CloudShade,
    // Icons
    RedLight, OrangeLight, YellowDark, BlueLight, BlueDark, BrownLight, BrownDark, GreenLight, GreenDark,
    PinkLight, PinkDark, Gray, GrayLight, Cream, CreamShade, Steel, SteelDark, SteelLight, Straw, StrawDark,
    Bubble, PurpleLight, WoodHandle, Gold, Moon, MoonShade, NightBlack, LampGlow, Rug, RugLight,
    // Rooms
    Tile, TileLine,
    End
};
}  // namespace ac

// Effect byte of a shape: alpha in the low nibble (0 = opaque, n = n/15 covering), mode in the high nibble.
namespace afx {
constexpr uint8_t Solid = 0;
constexpr uint8_t GradV = 1 << 4;      // colour at the top -> color2 at the bottom of the shape's box
constexpr uint8_t GradH = 2 << 4;      // colour at the left -> color2 at the right
constexpr uint8_t FadeDown = 3 << 4;   // opaque (at the alpha of the low nibble) at the top, transparent at the bottom
constexpr uint8_t FadeUp = 4 << 4;     // transparent at the top, opaque at the bottom
constexpr uint8_t FadeRight = 5 << 4;  // opaque on the left, transparent on the right
constexpr uint8_t FadeLeft = 6 << 4;   // transparent on the left, opaque on the right
constexpr uint8_t Alpha(int n) { return static_cast<uint8_t>(n); }
}  // namespace afx

enum class ShapeKind : uint8_t {
    Rect = 0,
    Ellipse,
    TriUp,  // apex at the top (in the box x, y, w, h)
    TriDown,
    TriLeft,
    TriRight,
    Line,  // from (x, y) to (w, h), thickness thick()
    Ring,  // ellipse border, thickness thick()
};

struct ArtShape {
    uint8_t op;  // bits 0..2 kind, 3..4 phase (0: always, n: only phase n-1), 5..6 thickness-1
    uint8_t color;
    uint8_t x, y, w, h;  // grid coordinates
    uint8_t fx = 0;      // afx: bits 0..3 alpha (0 opaque, n: n/15), bits 4..7 mode
    uint8_t color2 = 0;  // gradient end colour

    ShapeKind kind() const { return static_cast<ShapeKind>(op & 7); }
    int phase() const { return ((op >> 3) & 3) - 1; }
    int thick() const { return ((op >> 5) & 3) + 1; }
    int alpha() const { return (fx & 15) == 0 ? 255 : (fx & 15) * 17; }
    int mode() const { return fx >> 4; }
};

struct ArtDef {
    const ArtShape* shapes;
    uint8_t count;
    uint8_t gridW, gridH;
};

const ArtDef& imageArt(ImageId id);

}  // namespace luxel

#endif /* LUXEL_ART_H */
