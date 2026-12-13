// Sprite identifiers and the sprite table (generated from sprites.def by X-macros).
#pragma once

#include <cstdint>

namespace gfx {

enum class SpriteId : uint16_t {
#define X(name, width, height, phases, fps) name,
#include "src/gfx/sprites.def"
#undef X
    kCount
};

constexpr uint16_t kSpriteCount = static_cast<uint16_t>(SpriteId::kCount);

struct SpriteInfo {
    const char* name;  // identifier as text, e.g. "CAT_BABY_SLEEPING"
    uint16_t width;    // on-screen pixels
    uint16_t height;
    uint8_t phases;    // 1 = static
    uint8_t fps;       // phase rate (>= 1)
};

// Table entry of an id; an invalid id gives a small "?" placeholder entry.
const SpriteInfo& spriteInfo(SpriteId id);

}  // namespace gfx
