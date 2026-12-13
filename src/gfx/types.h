// Drawing data objects (DTOs) of the graphics engine. Coordinates are pixels, origin top
// left, x to the right, y down.
#pragma once

#include <cstdint>

#include "src/gfx/sprites.h"

namespace gfx {

struct Vec2 {
    int16_t x, y;
};

// Index into the 256-entry palette. 0..15 are the named base colors, 16..254 are reserved
// for assets, None (255) means "do not draw this part".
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
    None = 0xFF
};

// Rectangle with a 1 px border. pos = top left, size = width/height in pixels. A border or
// fill of Color::None is not drawn (fill None = border only).
struct Box2d {
    Vec2 pos, size;
    Color border, fill;

    // botRight is exclusive: fromCorners({10,0},{50,10}) is 40 x 10 pixels.
    static Box2d fromCorners(Vec2 topLeft, Vec2 botRight, Color border, Color fill) {
        return Box2d{topLeft,
                     {static_cast<int16_t>(botRight.x - topLeft.x),
                      static_cast<int16_t>(botRight.y - topLeft.y)},
                     border,
                     fill};
    }
};

// Text in the 5x7 font; size = integer scale (1 = 6x8 px per character cell). bg None =
// no background. The text is copied into the scene (no lifetime requirement for the caller).
struct Text2d {
    Vec2 pos;
    uint8_t size;
    const char* text;
    Color color, bg;
};

// Horizontal bar. box.border is the outline color; box.fill is not used (the interior is
// drawn with full/empty). The filled part grows from the left, its width rounded to whole
// pixels; percent is clamped to 0..100. marks: up to two 1 px vertical lines at the given
// percent values (0 = unused). showValue draws "NN%" centered.
struct Bar2d {
    Box2d box;
    uint8_t percent;
    Color full, empty;
    uint8_t marks[2];
    bool showValue;
};

// Static sprite (first phase); size from the sprite table.
struct Sprite2d {
    Vec2 pos;
    SpriteId sprite;
};

// Animated sprite; size, phases and fps from the sprite table.
struct Anim2d {
    Vec2 pos;
    SpriteId sprite;
};

}  // namespace gfx
