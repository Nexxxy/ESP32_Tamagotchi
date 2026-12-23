/*
 * LUXEL - actors: the things of a mini game and their backdrop. The game says by name what is there, where it
 * is and what it is doing; LUXEL looks up the graphic. A name without a graphic is drawn as a box with the
 * name in it, so a game can be played before anything is painted.
 *
 *   static luxel::ActorSet actors;                       // under 512 bytes on the ESP32, no heap
 *   scene.begin(luxel::Color::Black, millis());          // still the caller's job
 *   actors.begin("Meadow", scroll, 192);                 // backdrop, pixels scrolled, ground line
 *   actors.set(1, "Stone", "Fall", progress, 0, box);    // every thing of this frame, in drawing order
 *   actors.update(dtMs);
 *   actors.build(scene);
 *   scene.text(8, 16, "2", 1, luxel::Color::White);      // HUD on top
 *   scene.draw(output);
 *
 *   luxel::buildSplash(scene, "ObstacleRun");            // title picture of a game, instead of the actors
 *
 * The box is the hit box of the game in screen pixels; it may lie partly or entirely outside the screen. The
 * picture may overhang it a little but has to fit it. Movement comes from the caller: a graphic never moves
 * what counts for a hit. Which names have a graphic is written in the catalog in Actors.cpp.
 *
 * Rules for a drawing function:
 *  - A thing that is in the catalog but does not know an action draws its basic pose: never nothing, never a box.
 *  - progress (0..255) counts for one-shot actions; loops use actionMs, or stage.scroll so that feet do not slide.
 *  - There are no events: "landed" and "hit" are actions, and actionMs starts at 0 when the action changes.
 *  - Drawings do not wake Scene::nextChangeMs(): whoever uses actors draws every frame.
 *  - A drawing is a pure function of actor and stage (Scene::figure): no state, dust and splinters included.
 */
#ifndef LUXEL_ACTORS_H
#define LUXEL_ACTORS_H

#include <stdint.h>

#include "LUXEL/Scene.h"

namespace luxel {

// Flags of an actor.
constexpr uint8_t kActorInvulnerable = 1;  // cannot be hit for the moment

// What a graphic gets to draw one thing.
struct Actor {
    uint8_t id;          // stays the same while the thing exists
    const char* thing;   // "Runner", "Stone" ... (never nullptr)
    const char* action;  // "Run", "Fall" ... (never nullptr)
    uint8_t progress;    // 0..255: how far the action is
    uint8_t flags;       // kActor...
    SceneRect box;       // hit box in screen pixels
    uint32_t actionMs;   // time since the thing or its action last changed: the animation clock of this actor
};

// The stage all actors of a frame stand on.
struct ActorStage {
    uint32_t scroll;  // pixels the ground has moved to the left so far
    uint32_t ms;      // time since ActorSet::clear(), for what goes on independently of an action
    int16_t groundY;  // y of the ground line
};

// Whether the catalog has a graphic of this name; false: the box (or the plain fallback) is drawn instead.
bool hasThing(const char* name);
bool hasBackdrop(const char* name);
bool hasSplash(const char* name);

// Title picture of a game over the whole screen (after Scene::begin()).
void buildSplash(Scene& scene, const char* name);

// Display of a running game, to be added after the actors: up to 5 hearts (hearts of maxHearts are full) at the top left, the
// remaining time as a bar at the top right (timePercent < 0: no bar).
void buildHud(Scene& scene, int hearts, int maxHearts, int timePercent);

// The result of a round over the whole screen (after Scene::begin()): stars 0..3 of three, without text. ms = time since the
// result appeared: the stars pop in one after the other (the last one is complete after about 1.4 s).
void buildResult(Scene& scene, int stars, uint32_t ms);

// Catalog gallery: every thing with every action. The functions call scene.begin() themselves.
int actorGalleryPageCount();
void buildActorGallery(Scene& scene, int page, uint32_t nowMs);

// The actors of the running game, with their state per id from frame to frame.
class ActorSet {
public:
    static constexpr int kMax = 12;

    // Forgets every actor and restarts the clock.
    void clear();

    // Starts the list of a frame. backdrop = nullptr: no backdrop. scroll: pixels moved to the left so far.
    void begin(const char* backdrop, uint32_t scroll, int groundY);

    // One thing of this frame; the order of the calls is the drawing order. thing, action (case-sensitive) and the
    // backdrop name point to static texts: they are not copied and are compared with those of the next frame.
    // A second call with the same id in a frame replaces the data of the first.
    void set(uint8_t id, const char* thing, const char* action, uint8_t progress, uint8_t flags, const SceneRect& box);

    // Advances the clocks by the time since the last frame. Ids that were not set in this frame are released; a new
    // id, another thing or another action starts at actionMs = 0.
    void update(uint32_t dtMs);

    // Appends the backdrop, the shadows and then the things to the scene (after Scene::begin()).
    void build(Scene& scene);

    // Draws the hit boxes as red frames over the things (to check that picture and box fit).
    void setShowBoxes(bool on) { showBoxes_ = on; }

    // Things of this frame that did not fit (more than kMax).
    int dropped() const { return dropped_; }

private:
    // What survives from frame to frame.
    struct State {
        const char* thing;
        const char* action;
        uint32_t actionMs;
        uint8_t id;
        uint8_t def;  // catalog entry + 1, 0 = no graphic yet; looked up when the thing is new
        bool used;
    };
    // What set() delivered for this frame, in drawing order.
    struct Entry {
        const char* thing;
        const char* action;
        SceneRect box;
        uint8_t id, progress, flags;
        uint8_t state;  // index into states_, valid after update()
    };

    // All zero, so that a static ActorSet costs no flash.
    State states_[kMax] = {};
    Entry entries_[kMax] = {};
    const char* backdrop_ = nullptr;
    uint32_t scroll_ = 0;
    uint32_t ms_ = 0;
    int16_t groundY_ = 0;
    uint16_t dropped_ = 0;
    uint8_t count_ = 0;
    bool matched_ = false;  // entries_ are assigned to states_
    bool showBoxes_ = false;
};

// The firmware (32-bit) has little RAM left.
static_assert(sizeof(void*) > 4 || sizeof(ActorSet) <= 512, "ActorSet has to stay below 512 bytes");

}  // namespace luxel

#endif /* LUXEL_ACTORS_H */
