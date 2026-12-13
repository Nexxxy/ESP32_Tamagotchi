// Scene: ordered element list (draw order) plus the arena holding copied texts.
// Fixed capacity, no heap: kMaxElements elements, kTextArenaBytes bytes of text. Overflow
// truncates (element dropped / text cut) and counts an error.
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/gfx/screen.h"
#include "src/gfx/types.h"

namespace gfx {

enum class Op : uint8_t { Sprite, Anim, Box, Text, Bar };

// Stored form of a Text2d: the characters live in the scene's text arena.
struct TextEl {
    Vec2 pos;
    uint16_t offset;  // start in the text arena
    uint16_t length;  // bytes
    uint16_t glyphs;  // decoded characters (cached for bounding boxes)
    uint8_t size;
    Color color, bg;
};

struct Element {
    Op op;
    union {
        Sprite2d sprite;  // Op::Sprite, Op::Anim
        Box2d box;        // Op::Box
        TextEl text;      // Op::Text
        Bar2d bar;        // Op::Bar
    };
};

class Scene {
public:
    void reset();

    // Each returns false (and counts an error) if the element does not fit. Text that does
    // not fit the arena completely is cut and counts an error; the element is still added.
    bool addSprite(const Sprite2d& s);
    bool addAnim(const Anim2d& a);
    bool addBox(const Box2d& b);
    bool addText(const Text2d& t);
    bool addBar(const Bar2d& b);

    size_t count() const { return count_; }
    const Element& element(size_t i) const { return elements_[i]; }
    const char* textOf(const TextEl& t) const { return arena_ + t.offset; }

    size_t textBytesUsed() const { return textUsed_; }
    uint32_t errors() const { return errors_; }  // overflows since reset()
    void countError() { ++errors_; }

private:
    Element* next();

    Element elements_[kMaxElements];
    char arena_[kTextArenaBytes];
    size_t count_ = 0;
    size_t textUsed_ = 0;
    uint32_t errors_ = 0;
};

}  // namespace gfx
