// Graphics engine: a scene is an ordered list of draw commands; the engine renders it in
// horizontal strips into a PixelSink. Platform neutral (no Arduino/IDF, no heap).
//
//   engine.clear(Color::Black);
//   engine.beginScene();
//   engine.sprite({{0, 80},    SpriteId::ROOM_LAMP_ON});
//   engine.anim  ({{100, 100}, SpriteId::CAT_BABY_SLEEPING});
//   engine.endScene();            // full redraw; animation phases start at 1 now
//
// Later elements overwrite earlier pixels (no alpha). Color::None skips that part. Time comes
// from an injected source (microseconds), like the planned scheduler.
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/gfx/palette.h"
#include "src/gfx/raster.h"
#include "src/gfx/scene.h"
#include "src/gfx/screen.h"
#include "src/gfx/sink.h"
#include "src/gfx/types.h"

namespace gfx {

class Engine {
public:
    using TimeSource = uint64_t (*)();  // microseconds, monotonic

    Engine(PixelSink& sink, TimeSource now) : sink_(sink), now_(now) {}

    // Sets the background color and discards the current scene. Nothing is sent to the
    // sink here; the screen is filled by the full redraw at endScene().
    void clear(Color background);

    // Starts defining a new scene (discards the current one, keeps the background).
    void beginScene();

    void sprite(const Sprite2d& s);
    void anim(const Anim2d& a);
    void box(const Box2d& b);
    void text(const Text2d& t);
    void bar(const Bar2d& b);

    // Scene complete: remembers the start time (animations show phase 1 now) and redraws
    // the whole screen into the sink.
    void endScene();

    // Full redraw of the current scene as it looks nowUs (same clock as the time source).
    // For previews and tests; does not change the scene start.
    void renderFull(uint64_t nowUs);

    const Scene& scene() const { return scene_; }
    uint64_t sceneStartUs() const { return sceneStartUs_; }

    // Overflow/misuse errors of the current scene (see Scene) and since construction.
    uint32_t sceneErrors() const { return scene_.errors(); }
    uint32_t totalErrors() const { return pastErrors_ + scene_.errors(); }

private:
    void renderRect(int x, int y, int w, int h, uint64_t nowUs);
    bool defining();  // false (and an error) if called outside beginScene()/endScene()

    PixelSink& sink_;
    TimeSource now_;
    Scene scene_;
    Color background_ = Color::Black;
    bool defining_ = false;
    uint64_t sceneStartUs_ = 0;
    uint32_t pastErrors_ = 0;  // errors of discarded scenes
    uint8_t strip_[kStripPixels];
};

}  // namespace gfx
