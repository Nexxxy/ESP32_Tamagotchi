#include "src/gfx/sprites.h"

namespace gfx {

namespace {

const SpriteInfo kSprites[] = {
#define X(name, width, height, phases, fps) {#name, width, height, phases, fps},
#include "src/gfx/sprites.def"
#undef X
};

static_assert(sizeof(kSprites) / sizeof(kSprites[0]) == kSpriteCount,
              "sprite table and SpriteId enum out of sync");

const SpriteInfo kInvalid = {"?", 16, 16, 1, 1};

}  // namespace

const SpriteInfo& spriteInfo(SpriteId id) {
    const uint16_t i = static_cast<uint16_t>(id);
    return i < kSpriteCount ? kSprites[i] : kInvalid;
}

}  // namespace gfx
