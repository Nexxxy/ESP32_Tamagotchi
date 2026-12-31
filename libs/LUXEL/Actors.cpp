// LUXEL - actors (see LUXEL/Actors.h): the catalog, the fallbacks for what is missing and the state per actor.

#include "LUXEL/Actors.h"

#include "LUXEL/ActorArt.h"

#include <string.h>

#include "LUXEL/Font.h"

namespace luxel {

namespace {

// An action of a thing with the size of its hit box (for the gallery; in the game the size comes with the actor).
struct ActionDef {
    const char* name;
    uint8_t w, h;
};

struct ThingDef {
    const char* name;
    void (*draw)(Scene& scene, const Actor& actor, const ActorStage& stage);
    void (*shadow)(Scene& scene, const Actor& actor, const ActorStage& stage);  // on the ground, below all things
    const ActionDef* actions;
    uint8_t actionCount;
};

struct BackdropDef {
    const char* name;
    void (*draw)(Scene& scene, const ActorStage& stage);  // covers the whole screen
};

struct SplashDef {
    const char* name;
    void (*draw)(Scene& scene);  // covers the whole screen
};

// ------------------------------------------------------------------------------------------------------------------
// The catalog. To add a graphic, write its drawing function (ActorArt.cpp) and put one line in front of the end entry
// {nullptr}, with the name the game uses. From then on the box of that name is gone.
// ------------------------------------------------------------------------------------------------------------------

constexpr ActionDef kRunnerActions[] = {{"Run", 28, 48},   {"Jump", 28, 48}, {"Land", 28, 48}, {"Duck", 40, 24}, {"Brake", 28, 48},
                                        {"CatchUp", 28, 48}, {"Hit", 28, 48},  {"Win", 28, 48},  {"Lose", 28, 48}};
constexpr ActionDef kCrateActions[] = {{"Idle", 24, 28}};
constexpr ActionDef kBirdActions[] = {{"Fly", 36, 24}};
constexpr ActionDef kStoneActions[] = {{"Announce", 22, 22}, {"Fall", 22, 22}, {"Shatter", 22, 22}};

constexpr ActionDef kShipActions[] = {{"Fly", 32, 20}, {"Hit", 32, 20}, {"Win", 32, 20}, {"Lose", 32, 20}};
constexpr ActionDef kFlyerActions[] = {{"Fly", 26, 20}, {"Burst", 26, 20}};
constexpr ActionDef kWobblerActions[] = {{"Fly", 28, 22}, {"Burst", 28, 22}};
constexpr ActionDef kGunnerActions[] = {{"Fly", 32, 24}, {"Shoot", 32, 24}, {"Burst", 32, 24}};
constexpr ActionDef kRockActions[] = {{"Fly", 28, 28}, {"Burst", 28, 28}};
constexpr ActionDef kExtraActions[] = {{"Fly", 24, 24}};
constexpr ActionDef kBossActions[] = {{"Fly", 48, 42}, {"Announce", 48, 42}, {"Shoot", 48, 42}, {"Hit", 48, 42}, {"Burst", 48, 42}};  // gallery: smaller
constexpr ActionDef kBlastActions[] = {{"Fly", 16, 56}};                                                                               // gallery: shorter

constexpr ThingDef kThings[] = {
    {"Runner", art::drawRunner, art::shadowRunner, kRunnerActions, 9},
    {"Crate", art::drawCrate, art::shadowCrate, kCrateActions, 1},
    {"Bird", art::drawBird, art::shadowBird, kBirdActions, 1},
    {"Stone", art::drawStone, art::shadowStone, kStoneActions, 3},
    {"Ship", art::drawShip, art::noShadow, kShipActions, 4},
    {"Flyer", art::drawFlyer, art::noShadow, kFlyerActions, 2},
    {"Wobbler", art::drawWobbler, art::noShadow, kWobblerActions, 2},
    {"Gunner", art::drawGunner, art::noShadow, kGunnerActions, 3},
    {"Rock", art::drawRock, art::noShadow, kRockActions, 2},
    {"ExtraShot", art::drawExtraShot, art::noShadow, kExtraActions, 1},
    {"ExtraBomb", art::drawExtraBomb, art::noShadow, kExtraActions, 1},
    {"ExtraHeart", art::drawExtraHeart, art::noShadow, kExtraActions, 1},
    {"Boss", art::drawBoss, art::noShadow, kBossActions, 5},
    {"Blast", art::drawBlast, art::noShadow, kBlastActions, 1},
    {nullptr, nullptr, nullptr, nullptr, 0},
};

constexpr BackdropDef kBackdrops[] = {
    {"Meadow", art::drawMeadow},
    {"Space", art::drawSpace},
    {nullptr, nullptr},
};

constexpr SplashDef kSplashes[] = {
    {"ObstacleRun", art::drawObstacleRunSplash},
    {"SpaceShooter", art::drawSpaceShooterSplash},
    {nullptr, nullptr},
};

bool sameName(const char* a, const char* b) {
    return a == b || (a != nullptr && b != nullptr && strcmp(a, b) == 0);
}

// Position in the table + 1; 0: not there.
template <class Def>
uint8_t findDef(const Def* table, const char* name) {
    if (name == nullptr) return 0;
    for (int i = 0; table[i].name != nullptr; ++i) {
        if (strcmp(table[i].name, name) == 0) return static_cast<uint8_t>(i + 1);
    }
    return 0;
}

// ---- What is drawn while a graphic is missing --------------------------------------------------------------------

constexpr int kBackdropNameY = 28;    // below hearts and time bar (y 10..22), clear of the round corners
constexpr int kSplashNameWidth = 240;
constexpr int kSplashNameScale = 3;
constexpr uint32_t kBlinkMs = 100;

const char* shownName(const char* name) {
    return name != nullptr && name[0] != '\0' ? name : "?";
}

void centeredText(Scene& scene, int cx, int y, const char* text, int scale, Color fg, Color bg = Color::None) {
    scene.text(cx - Scene::textWidth(text, scale) / 2, y, text, scale, fg, bg);
}

// A box of the size of the hit box with the name in the middle; a long name overhangs on both sides.
void drawMissing(Scene& scene, const Actor& actor, const ActorStage& stage) {
    const SceneRect& b = actor.box;
    if (b.w <= 0 || b.h <= 0 || b.x >= scene.width() || b.x + b.w <= 0 || b.y >= scene.height() || b.y + b.h <= 0) return;
    const bool blink = (actor.flags & kActorInvulnerable) != 0 && (stage.ms / kBlinkMs) % 2 != 0;
    scene.rect(b.x, b.y, b.w, b.h, blink ? Color::Red : Color::White, blink ? Color::LightGray : Color::DarkGray);
    centeredText(scene, b.x + b.w / 2, b.y + (b.h - kFontCellH) / 2, shownName(actor.thing), 1, Color::White, Color::Black);
}

// Plain sky and ground.
void drawMissingBackdrop(Scene& scene, const char* name, const ActorStage& stage) {
    const int w = scene.width(), h = scene.height();
    const int ground = stage.groundY < 0 ? 0 : (stage.groundY > h ? h : stage.groundY);
    scene.rect(0, 0, w, ground, Color::None, Color::LightBlue);
    scene.rect(0, ground, w, h - ground, Color::None, Color::Brown);
    centeredText(scene, w / 2, kBackdropNameY, shownName(name), 1, Color::DarkBlue);
}

}  // namespace

bool hasThing(const char* name) {
    return findDef(kThings, name) != 0;
}

bool hasBackdrop(const char* name) {
    return findDef(kBackdrops, name) != 0;
}

bool hasSplash(const char* name) {
    return findDef(kSplashes, name) != 0;
}

void buildSplash(Scene& scene, const char* name) {
    const uint8_t def = findDef(kSplashes, name);
    if (def != 0) {
        kSplashes[def - 1].draw(scene);
        return;
    }
    const char* text = shownName(name);
    int scale = kSplashNameScale;
    while (scale > 1 && Scene::textWidth(text, scale) > kSplashNameWidth) --scale;
    scene.rect(0, 0, scene.width(), scene.height(), Color::None, Color::DarkBlue);
    centeredText(scene, scene.width() / 2, (scene.height() - kFontCellH * scale) / 2, text, scale, Color::White);
}

void ActorSet::clear() {
    *this = ActorSet();
}

void ActorSet::begin(const char* backdrop, uint32_t scroll, int groundY) {
    backdrop_ = backdrop;
    scroll_ = scroll;
    groundY_ = static_cast<int16_t>(groundY < -16000 ? -16000 : (groundY > 16000 ? 16000 : groundY));
    count_ = 0;
    dropped_ = 0;
    matched_ = false;
}

void ActorSet::set(uint8_t id, const char* thing, const char* action, uint8_t progress, uint8_t flags, const SceneRect& box) {
    int i = 0;
    while (i < count_ && entries_[i].id != id) ++i;
    if (i == kMax) {
        ++dropped_;
        return;
    }
    if (i == count_) ++count_;
    entries_[i] = Entry{thing != nullptr ? thing : "", action != nullptr ? action : "", box, id, progress, flags, 0};
    matched_ = false;
}

// The states are assigned only here, when the whole frame is known: until then nobody can tell which id is gone,
// and with all places taken a new thing would push out one that is still to be set.
void ActorSet::update(uint32_t dtMs) {
    ms_ += dtMs;
    if (matched_) {  // a second update() of the same frame only advances the clocks
        for (int i = 0; i < count_; ++i) states_[entries_[i].state].actionMs += dtMs;
        return;
    }
    matched_ = true;

    constexpr uint8_t kNone = kMax;
    uint32_t kept = 0;  // states whose id is still there, one bit each
    for (int i = 0; i < count_; ++i) {
        Entry& e = entries_[i];
        e.state = kNone;
        for (int s = 0; s < kMax; ++s) {
            if (states_[s].used && states_[s].id == e.id) {
                e.state = static_cast<uint8_t>(s);
                kept |= 1u << s;
                break;
            }
        }
    }
    for (int s = 0; s < kMax; ++s) {
        if ((kept & (1u << s)) == 0) states_[s].used = false;
    }
    for (int i = 0; i < count_; ++i) {
        Entry& e = entries_[i];
        const bool isNew = e.state == kNone;
        if (isNew) {  // there is a free one: the ids of a frame are unique and at most kMax
            uint8_t s = 0;
            while (states_[s].used) ++s;
            e.state = s;
        }
        State& st = states_[e.state];
        const bool newThing = isNew || !sameName(st.thing, e.thing);
        const bool newAction = newThing || !sameName(st.action, e.action);
        if (newThing) st.def = findDef(kThings, e.thing);
        st.actionMs = newAction ? 0 : st.actionMs + dtMs;
        st.thing = e.thing;
        st.action = e.action;
        st.id = e.id;
        st.used = true;
    }
}

void ActorSet::build(Scene& scene) {
    if (!matched_) update(0);
    const ActorStage stage{scroll_, ms_, groundY_};
    if (backdrop_ != nullptr) {
        const uint8_t def = findDef(kBackdrops, backdrop_);
        if (def != 0) {
            kBackdrops[def - 1].draw(scene, stage);
        } else {
            drawMissingBackdrop(scene, backdrop_, stage);
        }
    }
    // The shadows first: they lie on the ground, below every thing.
    for (int i = 0; i < count_; ++i) {
        const Entry& e = entries_[i];
        const State& st = states_[e.state];
        if (st.def != 0) kThings[st.def - 1].shadow(scene, Actor{e.id, e.thing, e.action, e.progress, e.flags, e.box, st.actionMs}, stage);
    }
    for (int i = 0; i < count_; ++i) {
        const Entry& e = entries_[i];
        const State& st = states_[e.state];
        const Actor actor{e.id, e.thing, e.action, e.progress, e.flags, e.box, st.actionMs};
        if (st.def != 0) {
            kThings[st.def - 1].draw(scene, actor, stage);
        } else {
            drawMissing(scene, actor, stage);
        }
    }
    if (showBoxes_) {
        for (int i = 0; i < count_; ++i) {
            const SceneRect& b = entries_[i].box;
            scene.rect(b.x, b.y, b.w, b.h, Color::Red, Color::None);
        }
    }
}

// ---- Gallery: every thing with every action, without a game ------------------------------------------------------

namespace {

constexpr int kGalleryColumns = 5;
constexpr int kGalleryCells = 2 * kGalleryColumns;
constexpr int kGalleryCellW = 52, kGalleryCellH = 100, kGalleryX = 10, kGalleryY = 26;

int galleryCellCount() {
    int n = 0;
    for (int i = 0; kThings[i].name != nullptr; ++i) n += kThings[i].actionCount;
    return n;
}

}  // namespace

int actorGalleryPageCount() {
    return (galleryCellCount() + kGalleryCells - 1) / kGalleryCells;
}

void buildActorGallery(Scene& scene, int page, uint32_t nowMs) {
    scene.begin(Color::LightBlue, nowMs);
    int cell = 0;
    for (int i = 0; kThings[i].name != nullptr; ++i) {
        const ThingDef& thing = kThings[i];
        for (int k = 0; k < thing.actionCount; ++k, ++cell) {
            if (cell / kGalleryCells != page) continue;
            const ActionDef& a = thing.actions[k];
            const int n = cell % kGalleryCells;
            const int cx = kGalleryX + (n % kGalleryColumns) * kGalleryCellW + kGalleryCellW / 2;
            const int top = kGalleryY + (n / kGalleryColumns) * kGalleryCellH;
            const SceneRect box{static_cast<int16_t>(cx - a.w / 2), static_cast<int16_t>(top + 60 - a.h), a.w, a.h};
            const Actor actor{static_cast<uint8_t>(k), thing.name, a.name, static_cast<uint8_t>(nowMs / 4), 0, box, nowMs};
            const ActorStage stage{nowMs / 8, nowMs, -1};  // groundY < 0: a preview, nothing is placed relative to the ground
            thing.draw(scene, actor, stage);
            centeredText(scene, cx, top + 70, thing.name, 1, Color::Black);
            centeredText(scene, cx, top + 80, a.name, 1, Color::DarkBlue);
        }
    }
}

}  // namespace luxel
