#include "src/ui/demo.h"

#include <cstring>

namespace ui {

namespace {

using gfx::Color;
using gfx::SpriteId;

// Room: the lamp, the cat sleeps, a poo lies in front of the lamp (drawn later = on top).
void room(gfx::Engine& engine) {
    engine.clear(Color::Black);
    engine.beginScene();
    engine.sprite({{0, 80}, SpriteId::ROOM_LAMP_ON});
    engine.anim({{100, 100}, SpriteId::CAT_BABY_SLEEPING});
    engine.anim({{0, 100}, SpriteId::ROOM_POO_FRESH});
    engine.endScene();
}

struct SceneEntry {
    const char* name;
    void (*build)(gfx::Engine&);
};

const SceneEntry kScenes[] = {
    {"room", room},
};

constexpr size_t kSceneCount = sizeof(kScenes) / sizeof(kScenes[0]);

}  // namespace

size_t sceneCount() { return kSceneCount; }

const char* sceneName(size_t i) { return i < kSceneCount ? kScenes[i].name : nullptr; }

bool buildScene(const char* name, gfx::Engine& engine) {
    if (!name) return false;
    for (const SceneEntry& s : kScenes) {
        if (std::strcmp(s.name, name) == 0) {
            s.build(engine);
            return true;
        }
    }
    return false;
}

}  // namespace ui
