#include "src/visu/visu.h"

#include <LUXEL/Scene.h>

#include "src/hal/panel.h"

// Layout of the room on the 280 x 240 screen (drawing order = covering order):
//
//   room background    (0, 0)
//   lamp  32 x 64      top center, (124, 0)
//   window 64 x 64     left, upper half, (24, 56); stars inside at night
//   heaps of poo 40x40 bottom left, (8, 192) and (56, 192)
//   pet box            (96, 40) 176 x 160 = right of the window and the heaps, 2/3 of the screen height
//
// The box does not overlap the window (x 24..87) or the heaps (x 8..95); only the lamp
// (y 0..63) reaches into its upper edge, but the pet fills the box from the bottom and only
// covers the part it really needs.
//
// Layout of the status view (replaces the room, setStatusBars() .. showScreen(Screen::Room)):
//
//   five rows of 48 px (HP, Satt, Fitness, Spaß, Hygiene): icon 48 x 48 at x 28, bar right of it
//   thermometer 32 x 32 right of the bars, vertically centered, only when sick

namespace visu {

namespace {

static_assert(luxel::kStripPixels == panel::kWidth * luxel::kStripRows, "strip size of the library and the panel width differ");
static_assert(panel::kHeight % luxel::kStripRows == 0, "panel height must be a multiple of the strip rows of the library");

constexpr int kLampW = 32;
constexpr int kLampH = 64;
constexpr int kLampX = (panel::kWidth - kLampW) / 2;
constexpr int kLampY = 0;

constexpr int kWindowX = 24;
constexpr int kWindowY = 56;
constexpr int kWindowSize = 64;

constexpr int kStarSize = 8;
constexpr int kMaxStars = 4;
// Star positions relative to the window, one per pane; the moon sits in the top right pane.
constexpr int16_t kStarOffsets[kMaxStars][2] = {{6, 8}, {10, 44}, {46, 46}, {22, 16}};

constexpr int kPooSize = 40;
constexpr int kPooY = 192;
constexpr int kMaxPooShown = 2;
constexpr int kPooX[kMaxPooShown] = {8, 56};

constexpr int kBoxX = 96;
constexpr int kBoxY = 40;
constexpr int kBoxW = 176;
constexpr int kBoxH = 160;

// Everything stays on the visible part of the display (rounded corners, panel::isVisible).
constexpr bool rectVisible(int x, int y, int w, int h) {
    return panel::isVisible(x, y) && panel::isVisible(x + w - 1, y) && panel::isVisible(x, y + h - 1) &&
           panel::isVisible(x + w - 1, y + h - 1);
}
static_assert(rectVisible(kLampX, kLampY, kLampW, kLampH), "lamp in a display corner");
static_assert(rectVisible(kWindowX, kWindowY, kWindowSize, kWindowSize), "window in a display corner");
static_assert(rectVisible(kPooX[0], kPooY, kPooSize, kPooSize), "first heap in a display corner");
static_assert(rectVisible(kPooX[1], kPooY, kPooSize, kPooSize), "second heap in a display corner");
static_assert(rectVisible(kBoxX, kBoxY, kBoxW, kBoxH), "pet box in a display corner");
static_assert(kPooX[1] + kPooSize <= kBoxX && kWindowX + kWindowSize <= kBoxX, "the pet box must not overlap window and heaps");

constexpr int kStatCount = 5;
constexpr int kStatRowH = 48;
constexpr int kStatIconSize = 48;
constexpr int kStatIconX = 28;
constexpr int kStatBarX = 84;
constexpr int kStatBarW = 136;
constexpr int kStatBarH = 20;
constexpr int kStatBarYOffset = (kStatRowH - kStatBarH) / 2;
constexpr int kSickSize = 32;
constexpr int kSickX = 232;
constexpr int kSickY = (panel::kHeight - kSickSize) / 2;

constexpr bool statRowsVisible() {
    for (int i = 0; i < kStatCount; ++i) {
        const int y = i * kStatRowH;
        if (!rectVisible(kStatIconX, y, kStatIconSize, kStatIconSize)) return false;
        if (!rectVisible(kStatBarX, y + kStatBarYOffset, kStatBarW, kStatBarH)) return false;
    }
    return true;
}
static_assert(kStatCount * kStatRowH <= panel::kHeight, "status rows do not fit on the panel");
static_assert(statRowsVisible(), "status row in a display corner");
static_assert(rectVisible(kSickX, kSickY, kSickSize, kSickSize), "thermometer in a display corner");
static_assert(kStatIconX + kStatIconSize <= kStatBarX && kStatBarX + kStatBarW <= kSickX, "status elements must not overlap");

struct State {
    luxel::Scene scene;        // ~4 KB, therefore static and never on the stack
    luxel::Creature pet;       // ~3 KB
    luxel::PetCanvas canvas;
    luxel::SceneOutput* output = nullptr;  // set by init(), the strips go there
    uint32_t nowMs = 0;        // own clock: sum of all dtMs, drives the image animations
    Species species = Species::Cat;
    uint32_t seed = 0;
    bool hasPet = false;       // setPet() was called
    bool walking = false;
    bool lampOn = true;
    uint8_t poo = 0;           // heaps shown, 0..kMaxPooShown
    Sky sky = Sky::Day;
    uint16_t stars = 0;        // stars shown at night, 0..kMaxStars
    bool statusView = false;   // the status view replaces the room
    StatusValues status = {};
};

State g_state;

luxel::SpeciesId toLibrary(Species species) {
    switch (species) {
        case Species::Cat: return luxel::SpeciesId::Cat;
        case Species::Dog: return luxel::SpeciesId::Dog;
        case Species::Owl: return luxel::SpeciesId::Owl;
    }
    return luxel::SpeciesId::Cat;
}

// Describes the whole room anew (the scene compares it with the last picture itself).
void buildRoom(State& s) {
    using luxel::Color;
    using luxel::ImageId;
    s.scene.begin(Color::Black, s.nowMs);
    s.scene.image(ImageId::RoomBackground, 0, 0);
    s.scene.image(s.lampOn ? ImageId::LampOn : ImageId::LampOff, kLampX, kLampY);
    if (s.sky == Sky::Night) {
        s.scene.image(ImageId::WindowMoon, kWindowX, kWindowY);
        for (int i = 0; i < s.stars; ++i) {
            s.scene.image(ImageId::Star, kWindowX + kStarOffsets[i][0], kWindowY + kStarOffsets[i][1]);
        }
    } else {
        s.scene.image(ImageId::WindowSun, kWindowX, kWindowY);
    }
    for (int i = 0; i < s.poo; ++i) s.scene.image(ImageId::Poop, kPooX[i], kPooY);
    if (s.hasPet) s.scene.petInBox(s.pet, s.canvas, kBoxX, kBoxY, kBoxW, kBoxH);
}

// Describes the status view: one icon and bar per value (the library clamps the percentage).
void buildStatus(State& s) {
    using luxel::Color;
    using luxel::ImageId;
    struct Row {
        ImageId icon;
        uint8_t percent;
        Color color;
    };
    const Row rows[kStatCount] = {
        {ImageId::StatHp, s.status.hp, Color::Red},
        {ImageId::StatSatiety, s.status.satiety, Color::Orange},
        {ImageId::StatFitness, s.status.fitness, Color::Yellow},
        {ImageId::StatFun, s.status.fun, Color::Pink},
        {ImageId::StatHygiene, s.status.hygiene, Color::LightBlue},
    };
    s.scene.begin(Color::Black, s.nowMs);
    for (int i = 0; i < kStatCount; ++i) {
        const int y = i * kStatRowH;
        s.scene.image(rows[i].icon, kStatIconX, y);
        s.scene.bar(kStatBarX, y + kStatBarYOffset, kStatBarW, kStatBarH, rows[i].percent, rows[i].color, Color::DarkGray, Color::LightGray);
    }
    if (s.status.sick) s.scene.image(ImageId::SymSick, kSickX, kSickY);
}

}  // namespace

void init(luxel::SceneOutput& output) {
    g_state.output = &output;
    invalidate();
}

void invalidate() { g_state.scene.invalidate(); }

bool tick(uint32_t dtMs) {
    State& s = g_state;
    if (s.output == nullptr) return false;
    s.nowMs += dtMs;
    if (s.hasPet) s.pet.update(dtMs);
    if (s.statusView) {
        buildStatus(s);
    } else {
        buildRoom(s);
    }
    return s.scene.draw(*s.output);
}

bool setPet(Species species, uint32_t seed) {
    State& s = g_state;
    if (s.hasPet && s.species == species && s.seed == seed) return true;
    s.pet.generate(toLibrary(species), seed);
    // Restart the animation so that the new pet uses its own walking speed.
    s.pet.setAnimation(luxel::AnimationId::Idle, 0);
    if (s.walking) s.pet.setAnimation(luxel::AnimationId::Walk, 0);
    s.species = species;
    s.seed = seed;
    s.hasPet = true;
    return true;
}

bool setPetState(PetState state) {
    if (state != PetState::Idle && state != PetState::Walking) return false;
    State& s = g_state;
    const bool walking = state == PetState::Walking;
    if (walking != s.walking) {
        s.walking = walking;
        s.pet.setAnimation(walking ? luxel::AnimationId::Walk : luxel::AnimationId::Idle);
    }
    return true;
}

bool setFacing(Facing facing) {
    g_state.pet.setFacing(facing == Facing::Left ? luxel::Facing::Left : luxel::Facing::Right);
    return true;
}

bool setLamp(bool on) {
    g_state.lampOn = on;
    return true;
}

// The room has space for two heaps. With more, two are shown and the request is reported as
// not (fully) shown (false).
bool setPoo(uint8_t count) {
    g_state.poo = count < kMaxPooShown ? count : kMaxPooShown;
    return count <= kMaxPooShown;
}

// At night the window shows the moon and up to kMaxStars stars; more stars are not shown (the
// request still counts as shown).
bool setSky(Sky sky, uint16_t stars) {
    g_state.sky = sky;
    g_state.stars = stars < kMaxStars ? stars : kMaxStars;
    return true;
}

// ---- Status view ---------------------------------------------------------------------------

// The room state (and the pet) stays untouched, showScreen(Screen::Room) brings it back.
bool setStatusBars(const StatusValues& values) {
    g_state.status = values;
    g_state.statusView = true;
    return true;
}

bool showScreen(Screen screen) {
    if (screen != Screen::Room) return false;
    g_state.statusView = false;
    return true;
}

// ---- Not supported by the library yet ------------------------------------------------------

bool setStage(Stage) { return false; }
bool showEgg(Species, EggPhase) { return false; }
bool showAngel(Species, AngelPhase) { return false; }
bool setDoorNote(bool) { return false; }
bool showSymbol(Symbol) { return false; }
bool showMenu(Menu, uint8_t) { return false; }
bool showText(const char*) { return false; }

}  // namespace visu
