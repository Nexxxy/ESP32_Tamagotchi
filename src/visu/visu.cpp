#include "src/visu/visu.h"

#include <LUXEL/Particles.h>
#include <LUXEL/Scene.h>

#include "src/hal/panel.h"

// Layout of the room on the 280 x 240 screen (drawing order = covering order):
//
//   room background    (0, 0): the home room or, while the pet is on an errand, the kitchen, bathroom, sickroom, playroom or utility room
//                      (setRoom); lamp, window, sunlight, stars and heaps belong to the home room only
//   lamp  32 x 64      top center, (124, 0)
//   window 64 x 64     left, upper half, (24, 56); stars inside at night
//   (night: a dimming shade and the lamp glow lie over the room, the window is redrawn on top of the shade)
//   heaps of poo 40x40 bottom left, (8, 192) and (56, 192)
//   pet box            (96, 40) 176 x 160 = right of the window and the heaps, 2/3 of the screen height
//
// The box does not overlap the window (x 24..87) or the heaps (x 8..95); only the lamp
// (y 0..63) reaches into its upper edge, but the pet fills the box from the bottom and only
// covers the part it really needs.
//
// Symbol of a refusal (showSymbol), room only, drawn after the pet:
//   symbol 32 x 32     top right of the pet box, (236, 44); the pet fills the box from the bottom and does not reach it, lamp (x 124..155),
//                      window, heaps and debug text are outside. The placeholder label (unused so far) may lie under it.
//
// On top of both screens (drawn last):
//   placeholder label  scale 2, top of the pet box, right of the lamp (x 160..271, y 44); only in the room
//   debug text         scale 1 on black, bottom, right of the heaps, below the pet box (x 100, y 206)
//
// Egg selection screen (solid background, no room):
//   "<" and ">"        scale 4, left (22, 100) and right (234, 100)
//   egg                in a box (70, 36) 140 x 120, the largest integer scale that fits
//   name               scale 2, centered below the egg (y 168)
//
// Action menu (same background as the egg selection):
//   icon 144 x 144     LUXEL menu icon on a blue plate, centered, (68, 32), with the corner brackets of MenuSelect on top
//   "<" and ">"        as in the egg selection, vertically centered on the box (y 88)
//   name               scale 2, centered below the box (y 184)
//
// Status view (same background):
//   4 rows of 48 px    from y 8: stat icon 48 x 48 at x 28, bar 160 x 20 at x 84 (percent label inside)
//   thermometer 32x32  bottom right (220, 200), only while the pet is sick
//   debug text         as everywhere (y 206); "STATUS" is short enough not to reach the thermometer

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

// Light and mood (all alpha values 0..255): at night the room is dimmed, the lamp throws a light pool, by day a
// patch of sunlight lies below the window.
constexpr int kNightDimLampOn = 90;
constexpr int kNightDimLampOff = 140;
constexpr int kLampGlowRx = 96;
constexpr int kLampGlowRy = 80;
constexpr int kLampGlowAlpha = 96;
constexpr int kSunPatchY = 176;  // on the floor, below the window
constexpr int kSunPatchRx = 44;
constexpr int kSunPatchRy = 14;
constexpr int kSunPatchAlpha = 56;

// Display profile of the panel (gamma and saturation, see luxel::DisplayProfile). Neutral until somebody tunes it
// on the real panel: a negative midtone value darkens the mids, saturation 128 is unchanged. The ST7789 gamma
// registers (panel HAL) are a second, independent knob.
constexpr int kProfileMidtone = 0;       // -64..64
constexpr int kProfileSaturation = 128;  // 0..255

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

// Placeholder label (scale 2) inside the top of the pet box, right of the lamp (x 160..271).
constexpr int kLabelScale = 2;
constexpr int kLabelAreaX = 160;
constexpr int kLabelAreaW = 112;
constexpr int kLabelY = kBoxY + 4;

// Symbol of a refusal: 32 x 32 (the LUXEL symbols), in the top right corner of the pet box.
constexpr int kSymbolSize = 32;
constexpr int kSymbolX = kBoxX + kBoxW - kSymbolSize - 4;
constexpr int kSymbolY = kBoxY + 4;

// Debug text (scale 1), padded by 2 pixels on a black rectangle.
constexpr int kDebugMaxChars = 24;
constexpr int kDebugBytes = kDebugMaxChars * 4 + 1;  // UTF-8: up to 4 bytes per character
constexpr int kDebugX = 100;
constexpr int kDebugY = 206;
constexpr int kDebugPad = 2;
constexpr int kDebugH = 8 + 2 * kDebugPad;
constexpr int kDebugMaxW = kDebugMaxChars * 6 + 2 * kDebugPad;

// Egg selection screen.
constexpr int kEggBoxX = 70;
constexpr int kEggBoxY = 36;
constexpr int kEggBoxW = 140;
constexpr int kEggBoxH = 120;
constexpr int kArrowScale = 4;
constexpr int kArrowW = 6 * kArrowScale;
constexpr int kArrowH = 8 * kArrowScale;
constexpr int kArrowY = 100;
constexpr int kArrowLeftX = 22;
constexpr int kArrowRightX = panel::kWidth - 22 - kArrowW;
constexpr int kEggNameY = 168;
constexpr int kEggNameScale = 2;

// Action menu: the icon of the entry (144 px, LUXEL draws it at that size) on a plate of the same size.
// Vertical layout: box 32..175, name 184..199 (scale 2, 8 px gap), arrows centered on the box (y 88).
constexpr int kMenuIconSize = 144;
constexpr int kMenuBoxSize = kMenuIconSize;
constexpr int kMenuBoxX = (panel::kWidth - kMenuBoxSize) / 2;
constexpr int kMenuBoxY = 32;
constexpr int kMenuIconX = kMenuBoxX + (kMenuBoxSize - kMenuIconSize) / 2;
constexpr int kMenuIconY = kMenuBoxY + (kMenuBoxSize - kMenuIconSize) / 2;
constexpr int kMenuArrowY = kMenuBoxY + (kMenuBoxSize - 8 * kArrowScale) / 2;
constexpr int kMenuNameY = kMenuBoxY + kMenuBoxSize + 8;

// Status view: four rows (icon, bar), the thermometer below them.
constexpr int kStatRows = 4;
constexpr int kStatIconSize = 48;
constexpr int kStatIconX = 28;
constexpr int kStatRowY = 8;
constexpr int kStatRowPitch = 48;
constexpr int kStatBarX = kStatIconX + kStatIconSize + 8;
constexpr int kStatBarW = 160;
constexpr int kStatBarH = 20;
constexpr int kStatBarDy = (kStatIconSize - kStatBarH) / 2;
constexpr int kThermoSize = 32;
constexpr int kThermoX = panel::kWidth - 28 - kThermoSize;
constexpr int kThermoY = kStatRowY + kStatRows * kStatRowPitch;
constexpr int kStatusDebugChars = 6;  // "STATUS"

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
static_assert(rectVisible(kLabelAreaX, kLabelY, kLabelAreaW, 8 * kLabelScale), "placeholder label in a display corner");
static_assert(kLabelAreaX >= kLampX + kLampW, "placeholder label must not cover the lamp");
static_assert(rectVisible(kSymbolX, kSymbolY, kSymbolSize, kSymbolSize), "symbol in a display corner");
static_assert(kSymbolX >= kLampX + kLampW && kSymbolX >= kBoxX && kSymbolX + kSymbolSize <= kBoxX + kBoxW &&
                  kSymbolY + kSymbolSize <= kBoxY + kBoxH,
              "symbol must lie inside the pet box and not cover the lamp");
static_assert(kSymbolY + kSymbolSize <= kDebugY - kDebugPad, "symbol must not cover the debug text");
static_assert(rectVisible(kDebugX - kDebugPad, kDebugY - kDebugPad, kDebugMaxW, kDebugH), "debug text in a display corner");
static_assert(kDebugX - kDebugPad >= kPooX[1] + kPooSize && kDebugY - kDebugPad >= kBoxY + kBoxH, "debug text must not cover heaps or pet box");
static_assert(rectVisible(kArrowLeftX, kArrowY, kArrowW, kArrowH) && rectVisible(kArrowRightX, kArrowY, kArrowW, kArrowH), "arrow in a display corner");
static_assert(rectVisible(kEggBoxX, kEggBoxY, kEggBoxW, kEggBoxH), "egg box in a display corner");
static_assert(rectVisible(kMenuBoxX, kMenuBoxY, kMenuBoxSize, kMenuBoxSize), "menu box in a display corner");
static_assert(kMenuBoxX >= kArrowLeftX + kArrowW && kMenuBoxX + kMenuBoxSize <= kArrowRightX, "menu box must not cover the arrows");
static_assert(kMenuBoxY + kMenuBoxSize <= kMenuNameY, "menu box must not cover the name");
static_assert(rectVisible(kArrowLeftX, kMenuArrowY, kArrowW, kArrowH) && rectVisible(kArrowRightX, kMenuArrowY, kArrowW, kArrowH),
              "menu arrow in a display corner");
// Longest menu name "Sauber machen" (13 characters) at scale 2 is 156 px wide; the name must end above the debug text (y 204).
static_assert(13 * 6 * kEggNameScale <= panel::kWidth && kMenuNameY + 8 * kEggNameScale <= kDebugY - kDebugPad, "menu name must fit");
static_assert(rectVisible((panel::kWidth - 13 * 6 * kEggNameScale) / 2, kMenuNameY, 13 * 6 * kEggNameScale, 8 * kEggNameScale),
              "menu name in a display corner");
static_assert(rectVisible(kStatIconX, kStatRowY, kStatIconSize, (kStatRows - 1) * kStatRowPitch + kStatIconSize),
              "status icons in a display corner");
static_assert(rectVisible(kStatBarX, kStatRowY + kStatBarDy, kStatBarW, kStatBarH) &&
                  rectVisible(kStatBarX, kStatRowY + (kStatRows - 1) * kStatRowPitch + kStatBarDy, kStatBarW, kStatBarH),
              "status bars in a display corner");
static_assert(kStatBarX >= kStatIconX + kStatIconSize, "status bar must not cover its icon");
static_assert(rectVisible(kThermoX, kThermoY, kThermoSize, kThermoSize), "thermometer in a display corner");
static_assert(kThermoY >= kStatRowY + (kStatRows - 1) * kStatRowPitch + kStatIconSize, "thermometer must not cover the last row");
static_assert(kThermoX >= kDebugX + kStatusDebugChars * 6 + 2 * kDebugPad && kThermoY + kThermoSize <= panel::kHeight,
              "thermometer must not be covered by the debug text of the status view");

// Longest wait between two ticks: the creature animation wants steps of at most 256 ms (luxel::Creature::update).
constexpr uint32_t kMaxTickGapMs = 250;

// Walks between the rooms: the pet leaves the screen at one edge and enters the next room at the other. The speed is what is asked of the
// pet; a slow species or a baby stays below it. While it walks the picture is built every kTripTickMs.
constexpr int kTripSpeedPx = 150;                // screen pixels per second
constexpr uint32_t kTripTickMs = 50;
constexpr int kDefaultAccelPx = 40;              // distance to speed up or to stop until the real one has been measured
constexpr uint32_t kTripTimeoutMs = 12000;       // a walk that takes longer is cut short (the pet cannot walk, speed 0)
constexpr int kBrakeMarginPercent = 115;         // brake a little earlier than the measured way, the pet stops slightly later

enum class View : uint8_t { Room, EggSelect, ActionMenu, Status };
enum class Trip : uint8_t { None, Leave, Enter };  // walk between two rooms: out of the old one, then into the new one

struct State {
    luxel::Scene scene;        // ~4 KB, therefore static and never on the stack
    luxel::Creature pet;       // ~3 KB
    luxel::PetCanvas canvas;
    luxel::ParticleSystem fx;  // hearts, sparkles, bubbles, dust: see refreshEffects()
    luxel::SceneOutput* output = nullptr;  // set by init(), the strips go there
    uint32_t nowMs = 0;        // own clock: sum of all dtMs, drives the image animations
    bool changed = true;       // something was set since the last tick(): the next picture must be built now
    Species species = Species::Cat;
    uint32_t seed = 0;
    bool hasPet = false;       // setPet() was called
    bool walking = false;
    Facing facing = Facing::Right;             // wanted facing (not applied while the pet walks between rooms)
    ImageId lastImage = ImageId::Count;        // last picture of the pet asked for (applied when the pet has arrived)
    bool hasImage = false;
    Room room = Room::Home;                    // the room that is drawn
    Room destRoom = Room::Home;                // the room the pet is to be in (setRoom)
    Trip trip = Trip::None;
    int8_t tripDir = 1;                        // +1: the pet walks to the right (leaves at the right edge, enters at the left), -1: to the left
    bool tripBraking = false;
    int tripAccelPx = -1;                      // way to speed up from standstill, measured on the way out (-1: not yet)
    int tripOffset = 0;                        // horizontal offset of the pet from its place in the room, in pixels
    int tripOffset0 = 0;                       // ... at the start of the phase
    uint32_t tripGround0 = 0;                  // ground distance of the pet at the start of the phase (Creature::groundOffset)
    uint32_t tripMs = 0;                       // time since the start of the walk
    bool lampOn = true;
    uint8_t poo = 0;           // heaps shown, 0..kMaxPooShown
    Sky sky = Sky::Day;
    uint16_t stars = 0;        // stars shown at night, 0..kMaxStars
    View view = View::Room;
    Symbol symbol = Symbol::None;               // symbol of a refusal in the room (showSymbol)
    const char* label = nullptr;                // placeholder label in the room (string literal), nullptr: none
    luxel::Color labelBg = luxel::Color::Black;
    const char* eggName = "";                   // egg selection: name below the egg (string literal)
    ImageId menuEntry = ImageId::MENU_PLAY;     // action menu: the entry shown
    StatusView status = {};                     // status view: what is shown
    bool hasDebug = false;
    char debug[kDebugBytes] = {};               // debug text (UTF-8, at most kDebugMaxChars characters)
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

// The LUXEL picture of a symbol; false for None and for what LUXEL has no picture for (Cross: placeholder, see buildSymbol()).
bool symbolImage(Symbol symbol, luxel::ImageId& out) {
    switch (symbol) {
        case Symbol::Hunger: out = luxel::ImageId::SymHunger; return true;
        case Symbol::Boredom: out = luxel::ImageId::SymBored; return true;
        case Symbol::Dirt: out = luxel::ImageId::SymDirty; return true;
        case Symbol::Full: out = luxel::ImageId::SymFull; return true;
        case Symbol::Tired: out = luxel::ImageId::SymTired; return true;
        case Symbol::Weak: out = luxel::ImageId::SymWeak; return true;
        case Symbol::Clean: out = luxel::ImageId::SymAlreadyClean; return true;
        case Symbol::NoPoo: out = luxel::ImageId::SymNoPoop; return true;
        case Symbol::StillDay: out = luxel::ImageId::SymStillDay; return true;
        case Symbol::Clock: out = luxel::ImageId::SymClock; return true;
        case Symbol::Disease: out = luxel::ImageId::SymIllnessDeath; return true;
        case Symbol::Sick: out = luxel::ImageId::SymSick; return true;
        case Symbol::Zzz: out = luxel::ImageId::SymZzz; return true;
        case Symbol::None:
        case Symbol::Cross: break;
    }
    return false;
}

// The symbol of a refusal on top of the room: the LUXEL picture, or for the cross a placeholder.
void buildSymbol(State& s) {
    using luxel::Color;
    if (s.symbol == Symbol::None) return;
    luxel::ImageId lib;
    if (symbolImage(s.symbol, lib)) {
        s.scene.image(lib, kSymbolX, kSymbolY);
        return;
    }
    // PLACEHOLDER: LUXEL has no cross yet (ordered from the graphics developer, docs/plan/todo.md): a red square with a big "X".
    s.scene.rect(kSymbolX, kSymbolY, kSymbolSize, kSymbolSize, Color::White, Color::Red);
    constexpr int kCrossScale = 3;
    s.scene.text(kSymbolX + (kSymbolSize - 6 * kCrossScale) / 2, kSymbolY + (kSymbolSize - 8 * kCrossScale) / 2, "X", kCrossScale, Color::White);
}

// The picture of a room.
luxel::ImageId roomImage(Room room) {
    switch (room) {
        case Room::Playroom: return luxel::ImageId::RoomPlayroom;
        case Room::Kitchen: return luxel::ImageId::RoomKitchen;
        case Room::Home: return luxel::ImageId::RoomBackground;
        case Room::Utility: return luxel::ImageId::RoomUtility;
        case Room::Bathroom: return luxel::ImageId::RoomBathroom;
        case Room::Sickroom: return luxel::ImageId::RoomSickroom;
    }
    return luxel::ImageId::RoomBackground;
}

// Where the pet stands in its room: the largest integer scale that fits the pet box, centred, flush with the bottom (the same as
// Scene::petInBox). x and y are the corner of the canvas on the screen, b the envelope of the pet in the canvas. scale 0: no pet shape.
struct Placement {
    int scale = 0;
    int x = 0;
    int y = 0;
    luxel::PetRect b = {0, 0, 0, 0};
};

Placement placementOf(const luxel::Creature& pet) {
    Placement p;
    p.b = pet.getBounds();
    if (p.b.w <= 0 || p.b.h <= 0) return p;
    const int fitW = kBoxW / p.b.w;
    const int fitH = kBoxH / p.b.h;
    const int fit = fitW < fitH ? fitW : fitH;
    p.scale = fit > 1 ? fit : 1;
    p.x = kBoxX + (kBoxW - p.b.w * p.scale) / 2 - p.b.x * p.scale;
    p.y = kBoxY + kBoxH - (p.b.y + p.b.h) * p.scale;
    return p;
}

// Describes the whole room anew (the scene compares it with the last picture itself).
void buildRoom(State& s) {
    using luxel::Color;
    using luxel::ImageId;
    s.scene.begin(Color::Black, s.nowMs);
    const bool home = s.room == Room::Home;
    s.scene.image(roomImage(s.room), 0, 0);
    if (home) s.scene.image(s.lampOn ? ImageId::LampOn : ImageId::LampOff, kLampX, kLampY);
    const bool night = s.sky == Sky::Night;
    if (night) {
        // Night: the room is dimmed, the window (moon, stars) stays bright; the lamp, if on, throws a light pool. The other rooms
        // have their own lamp, which is on.
        s.scene.shade(0, 0, panel::kWidth, panel::kHeight, Color::DarkBlue, home && !s.lampOn ? kNightDimLampOff : kNightDimLampOn);
        if (home) {
            s.scene.image(ImageId::WindowMoon, kWindowX, kWindowY);
            for (int i = 0; i < s.stars; ++i) {
                s.scene.image(ImageId::Star, kWindowX + kStarOffsets[i][0], kWindowY + kStarOffsets[i][1]);
            }
            if (s.lampOn) s.scene.glow(kLampX + kLampW / 2, kLampY + kLampH, kLampGlowRx, kLampGlowRy, Color::Yellow, kLampGlowAlpha);
        }
    } else if (home) {
        s.scene.image(ImageId::WindowSun, kWindowX, kWindowY);
        // A soft patch of sunlight on the floor below the window.
        s.scene.glow(kWindowX + kWindowSize / 2 + 8, kSunPatchY, kSunPatchRx, kSunPatchRy, Color::Yellow, kSunPatchAlpha);
    }
    if (home) {
        for (int i = 0; i < s.poo; ++i) s.scene.image(ImageId::Poop, kPooX[i], kPooY);
    }
    if (s.hasPet) {
        if (s.trip == Trip::None) {
            s.scene.petInBox(s.pet, s.canvas, kBoxX, kBoxY, kBoxW, kBoxH);
        } else {
            // On the way between two rooms: the same place and size, shifted sideways; nothing while the pet is off the screen.
            const Placement p = placementOf(s.pet);
            const int left = p.x + p.b.x * p.scale + s.tripOffset;
            if (p.scale > 0 && left < panel::kWidth && left + p.b.w * p.scale > 0) {
                s.scene.pet(s.pet, s.canvas, p.x + s.tripOffset, p.y, p.scale);
            }
        }
    }
    s.scene.particles(s.fx);  // over the pet, under label and symbol
    if (s.label != nullptr) {  // on top of the pet: the label must stay readable
        const int w = luxel::Scene::textWidth(s.label, kLabelScale);
        s.scene.text(kLabelAreaX + (kLabelAreaW - w) / 2, kLabelY, s.label, kLabelScale, Color::White, s.labelBg);
    }
    buildSymbol(s);
}

// ---- Particle effects ------------------------------------------------------------------------

constexpr int kPetCenterX = kBoxX + kBoxW / 2;
constexpr int kPetCenterY = kBoxY + kBoxH / 2;

// Ambient effects for the pet state shown (one continuous emitter): soap bubbles in the bath, sparkles for
// angel, ghost and evolution, dust motes in the day light of the room. Called whenever state or sky change.
void refreshEmitter(State& s) {
    using luxel::ParticleKind;
    if (s.view != View::Room) {  // nothing floats around the menus
        s.fx.clear();
        return;
    }
    const bool petShown = s.hasPet;
    const luxel::PetState state = s.pet.state();
    if (petShown && state == luxel::PetState::Bathing) {
        s.fx.emit(ParticleKind::Bubble, kBoxX + 32, kBoxY + 60, kBoxW - 64, 90, 6);
    } else if (petShown && (state == luxel::PetState::Angel || state == luxel::PetState::Ghost)) {
        s.fx.emit(ParticleKind::Sparkle, kBoxX + 24, kBoxY + 16, kBoxW - 48, kBoxH - 40, 3);
    } else if (petShown && state == luxel::PetState::Evolving) {
        s.fx.emit(ParticleKind::Sparkle, kBoxX + 16, kBoxY + 8, kBoxW - 32, kBoxH - 24, 10);
    } else if (s.sky == Sky::Day && s.room == Room::Home) {
        s.fx.emit(ParticleKind::Dust, kWindowX + 8, kWindowY + 40, 150, 90, 1);
    } else {
        s.fx.emit(ParticleKind::Dust, 0, 0, 0, 0, 0);  // no emitter; particles still alive fade out by themselves
    }
}

// One-shot effects on a change of the pet state: a happy burst of hearts after eating, bathing or the medicine,
// sparkles when the pill is taken.
void burstOnChange(State& s, luxel::PetState from, luxel::PetState to) {
    using luxel::ParticleKind;
    using luxel::PetState;
    if (from == to) return;
    if (to == PetState::TakingPill) s.fx.burst(ParticleKind::Sparkle, kPetCenterX, kPetCenterY, 6);
    if (to == PetState::Normal && (from == PetState::Eating || from == PetState::Bathing || from == PetState::TakingPill)) {
        s.fx.burst(ParticleKind::Heart, kPetCenterX, kPetCenterY - 8, 4);
    }
}

// THE ASSIGNMENT of the code names of the pictures that are no pet pictures (image_id.h, the list of names is
// leading) to the LUXEL pictures, with the German name shown under a menu entry (nullptr: none). LUXEL keeps
// its own names; what LUXEL has no motive for yet is a placeholder here (see the table). One row per ID in
// the order of the enum (checked below).
struct OtherImage {
    ImageId id;
    luxel::ImageId lib;
    const char* name;
};

constexpr OtherImage kOtherImages[] = {
    // Stat icons of the status view. Placeholders: the motives of the order (heart, meat bone, battery, note) are not
    // delivered yet; LUXEL's own StatHp (heart), StatSatiety (bowl), StatFitness (dumbbell), StatFun (face).
    {ImageId::ICON_STAT_HP, luxel::ImageId::StatHp, nullptr},
    {ImageId::ICON_STAT_SATIETY, luxel::ImageId::StatSatiety, nullptr},
    {ImageId::ICON_STAT_FITNESS, luxel::ImageId::StatFitness, nullptr},
    {ImageId::ICON_STAT_FUN, luxel::ImageId::StatFun, nullptr},
    // Thermometer (only while sick): placeholder, LUXEL's symbol for "sick".
    {ImageId::ICON_SICK, luxel::ImageId::SymSick, nullptr},
    // Entries of the action menu.
    {ImageId::MENU_PLAY, luxel::ImageId::MenuPlay, "Spielen"},
    {ImageId::MENU_FEED, luxel::ImageId::MenuFeed, "Füttern"},
    {ImageId::MENU_CLEAN, luxel::ImageId::MenuClean, "Sauber machen"},
    {ImageId::MENU_BATH, luxel::ImageId::MenuBathe, "Baden"},
    {ImageId::MENU_MEDICINE, luxel::ImageId::MenuMedicine, "Medizin"},
    {ImageId::MENU_BACK, luxel::ImageId::MenuBack, "Zurück"},
};
constexpr int kOtherImageCount = static_cast<int>(sizeof(kOtherImages) / sizeof(kOtherImages[0]));
static_assert(kOtherImageCount == kImageCount - kPetImageCount, "one row per picture that is no pet picture");

constexpr bool otherImagesInOrder() {
    for (int i = 0; i < kOtherImageCount; ++i) {
        if (kOtherImages[i].id != static_cast<ImageId>(kPetImageCount + i)) return false;
    }
    return true;
}
static_assert(otherImagesInOrder(), "the rows of kOtherImages must follow the order of the IDs in image_id.h");

// The row of an ID (an icon or menu entry), nullptr for anything else.
const OtherImage* otherImageOf(ImageId id) {
    for (const OtherImage& row : kOtherImages) {
        if (row.id == id) return &row;
    }
    return nullptr;
}

const char* eggNameOf(Species species) {
    switch (species) {
        case Species::Cat: return "Kätzchen-Ei";
        case Species::Dog: return "Hunde-Ei";
        case Species::Owl: return "Eulen-Ei";
    }
    return "";
}

// Egg selection: solid background, the egg of the species in the middle, its name below, "<" and ">"
// as a hint for the buttons L and R.
void buildEggSelect(State& s) {
    using luxel::Color;
    s.scene.begin(Color::DarkBlue, s.nowMs);
    s.scene.text(kArrowLeftX, kArrowY, "<", kArrowScale, Color::White);
    s.scene.text(kArrowRightX, kArrowY, ">", kArrowScale, Color::White);
    s.scene.petInBox(s.pet, s.canvas, kEggBoxX, kEggBoxY, kEggBoxW, kEggBoxH);
    const int w = luxel::Scene::textWidth(s.eggName, kEggNameScale);
    s.scene.text((panel::kWidth - w) / 2, kEggNameY, s.eggName, kEggNameScale, Color::White);
}

// Action menu: same background as the egg selection, the entry (big icon on a plate, selection brackets) in the middle, its name below.
void buildActionMenu(State& s) {
    using luxel::Color;
    s.scene.begin(Color::DarkBlue, s.nowMs);
    s.scene.text(kArrowLeftX, kMenuArrowY, "<", kArrowScale, Color::White);
    s.scene.text(kArrowRightX, kMenuArrowY, ">", kArrowScale, Color::White);
    const OtherImage* entry = otherImageOf(s.menuEntry);
    if (entry == nullptr) return;
    s.scene.rect(kMenuBoxX, kMenuBoxY, kMenuBoxSize, kMenuBoxSize, Color::None, Color::Blue);
    s.scene.image(entry->lib, kMenuIconX, kMenuIconY);
    s.scene.image(luxel::ImageId::MenuSelect, kMenuBoxX, kMenuBoxY);
    if (entry->name != nullptr) {
        const int w = luxel::Scene::textWidth(entry->name, kEggNameScale);
        s.scene.text((panel::kWidth - w) / 2, kMenuNameY, entry->name, kEggNameScale, Color::White);
    }
}

// Color of a status bar by its zone: below the first mark red, below the second orange, else green.
luxel::Color zoneColor(const StatusBar& bar) {
    if (bar.mark1 >= 0 && bar.percent < bar.mark1) return luxel::Color::Red;
    if (bar.mark2 >= 0 && bar.percent < bar.mark2) return luxel::Color::Orange;
    return luxel::Color::Green;
}

// Status view: one row per value (icon left, bar with marks and percent label), the thermometer when sick.
void buildStatus(State& s) {
    using luxel::Color;
    s.scene.begin(Color::DarkBlue, s.nowMs);
    const struct {
        ImageId icon;
        const StatusBar* bar;
    } rows[kStatRows] = {
        {ImageId::ICON_STAT_HP, &s.status.hp},
        {ImageId::ICON_STAT_SATIETY, &s.status.satiety},
        {ImageId::ICON_STAT_FITNESS, &s.status.fitness},
        {ImageId::ICON_STAT_FUN, &s.status.fun},
    };
    for (int i = 0; i < kStatRows; ++i) {
        const int y = kStatRowY + i * kStatRowPitch;
        if (const OtherImage* icon = otherImageOf(rows[i].icon)) s.scene.image(icon->lib, kStatIconX, y);
        const StatusBar& bar = *rows[i].bar;
        s.scene.bar(kStatBarX, y + kStatBarDy, kStatBarW, kStatBarH, bar.percent, zoneColor(bar), Color::DarkGray, Color::White, bar.mark1,
                    bar.mark2, true);
    }
    if (s.status.sick) {
        if (const OtherImage* sick = otherImageOf(ImageId::ICON_SICK)) s.scene.image(sick->lib, kThermoX, kThermoY);
    }
}

// Debug text on top of everything: black rectangle with a small white line.
void addDebugText(State& s) {
    if (!s.hasDebug) return;
    using luxel::Color;
    const int w = luxel::Scene::textWidth(s.debug, 1);
    s.scene.rect(kDebugX - kDebugPad, kDebugY - kDebugPad, w + 2 * kDebugPad, kDebugH, Color::None, Color::Black);
    s.scene.text(kDebugX, kDebugY, s.debug, 1, Color::White);
}

void buildScene(State& s) {
    switch (s.view) {
        case View::EggSelect: buildEggSelect(s); break;
        case View::ActionMenu: buildActionMenu(s); break;
        case View::Status: buildStatus(s); break;
        case View::Room: buildRoom(s); break;
    }
    addDebugText(s);
}

// What a flat picture ID looks like in the library: life stage, state, and, for pictures the library has
// no counterpart for, a placeholder label (text near the pet, shown until the graphics developer
// delivers the real picture).
struct Look {
    luxel::LifeStage stage;
    luxel::PetState state;
    const char* label;
    luxel::Color labelBg;
};

luxel::LifeStage toLibrary(ImageStage stage) {
    switch (stage) {
        case ImageStage::Baby: return luxel::LifeStage::Baby;
        case ImageStage::Child: return luxel::LifeStage::Child;
        case ImageStage::Teen: return luxel::LifeStage::Teen;
        case ImageStage::Adult: return luxel::LifeStage::Adult;
        case ImageStage::Grand: return luxel::LifeStage::Senior;
    }
    return luxel::LifeStage::Adult;
}

Species toSpecies(ImageSpecies species) {
    switch (species) {
        case ImageSpecies::Cat: return Species::Cat;
        case ImageSpecies::Dog: return Species::Dog;
        case ImageSpecies::Owl: return Species::Owl;
    }
    return Species::Cat;
}

Look lookOf(ImageId id) {
    using luxel::Color;
    using luxel::LifeStage;
    using luxel::PetState;
    switch (imageKind(id)) {
        case ImageKind::Egg: return {LifeStage::Egg, PetState::Lying, nullptr, Color::Black};  // lies and wobbles
        // The hatching animation (3 phases, once): it starts from the beginning when the state changes to it.
        case ImageKind::EggHatch: return {LifeStage::Egg, PetState::Hatching, nullptr, Color::Black};
        case ImageKind::Icon:  // not pet pictures: showPetImage() rejects them before this point
        case ImageKind::Menu: break;
        case ImageKind::Angel: return {LifeStage::Senior, PetState::Angel, nullptr, Color::Black};
        case ImageKind::Ghost: return {LifeStage::Senior, PetState::Ghost, nullptr, Color::Black};
        case ImageKind::Living: break;
    }
    Look look{toLibrary(imageStage(id)), PetState::Normal, nullptr, Color::Black};
    switch (imageState(id)) {
        case ImageState::Normal: break;
        case ImageState::Tired: look.state = PetState::Tired; break;
        case ImageState::Hungry: look.state = PetState::Hungry; break;
        case ImageState::Sick: look.state = PetState::Sick; break;
        case ImageState::Bored: look.state = PetState::Bored; break;
        case ImageState::Dirty: look.state = PetState::Dirty; break;
        case ImageState::Sleeping: look.state = PetState::Sleeping; break;
        case ImageState::Eating: look.state = PetState::Eating; break;
        case ImageState::Bath: look.state = PetState::Bathing; break;
        case ImageState::Medicine: look.state = PetState::TakingPill; break;
        case ImageState::Refuse: look.state = PetState::HeadShake; break;
        case ImageState::Evolution: look.state = PetState::Evolving; break;
    }
    return look;
}

// ---- Rooms and the walks between them ----------------------------------------------------------

luxel::Facing toLibrary(Facing facing) { return facing == Facing::Left ? luxel::Facing::Left : luxel::Facing::Right; }

// Whether a picture of the pet is one in which it can walk (not an egg, no hatching, evolution, angel, ghost).
bool lookWalks(const Look& look) {
    if (look.stage == luxel::LifeStage::Egg) return false;
    switch (look.state) {
        case luxel::PetState::Hatching:
        case luxel::PetState::Evolving:
        case luxel::PetState::Dead:
        case luxel::PetState::Ascending:
        case luxel::PetState::Angel:
        case luxel::PetState::Ghost: return false;
        default: return true;
    }
}

bool canWalk(const State& s) {
    if (!s.hasPet) return false;
    return lookWalks(Look{s.pet.stage(), s.pet.state(), nullptr, luxel::Color::Black});
}

// Takes on a picture of the pet: stage and state (an unchanged value is not restarted), label, effects.
void applyLook(State& s, ImageId id) {
    const Look look = lookOf(id);
    s.label = look.label;
    s.labelBg = look.labelBg;
    // Stage first (it rebuilds the pet), then the state.
    const luxel::PetState before = s.pet.state();
    s.pet.setStage(look.stage);
    if (s.pet.state() != look.state) s.pet.setState(look.state);
    refreshEmitter(s);
    burstOnChange(s, before, look.state);
}

// The pet stands in its room: facing and animation as asked for, and the picture it was asked to show.
void endWalk(State& s) {
    s.trip = Trip::None;
    s.tripBraking = false;
    s.tripOffset = 0;
    s.pet.setFacing(toLibrary(s.facing));
    s.pet.setAnimation(s.walking ? luxel::AnimationId::Walk : luxel::AnimationId::Idle);
    if (s.hasImage) {
        applyLook(s, s.lastImage);
    } else {
        refreshEmitter(s);
    }
}

// The pet is in the wanted room at once, without a walk.
void snapRoom(State& s) {
    const bool walking = s.trip != Trip::None;
    s.room = s.destRoom;
    if (walking) {
        endWalk(s);
    } else {
        refreshEmitter(s);
    }
}

// Brings the pet and the room back to the home room (a new pet, the egg screen).
void resetRoom(State& s) {
    s.destRoom = Room::Home;
    s.room = Room::Home;
    s.trip = Trip::None;
    s.tripBraking = false;
    s.tripOffset = 0;
}

void startLeave(State& s) {
    const Placement p = placementOf(s.pet);
    if (p.scale <= 0) {
        snapRoom(s);
        return;
    }
    s.tripDir = static_cast<int>(s.destRoom) > static_cast<int>(s.room) ? 1 : -1;
    s.trip = Trip::Leave;
    s.tripBraking = false;
    s.tripAccelPx = -1;
    s.tripMs = 0;
    s.tripOffset = 0;
    s.tripOffset0 = 0;
    s.pet.setFacing(s.tripDir > 0 ? luxel::Facing::Right : luxel::Facing::Left);
    // The speed is in grid pixels of the pet (a pixel of the 25 x 20 grid is kDetail * scale screen pixels).
    s.pet.setMovementSpeed(static_cast<luxel::fx>(kTripSpeedPx * 256 / (luxel::PetCanvas::kDetail * p.scale)));
    s.tripGround0 = static_cast<uint32_t>(s.pet.groundOffset());
}

void startEnter(State& s, const Placement& p) {
    s.room = s.destRoom;
    s.trip = Trip::Enter;
    s.tripBraking = false;
    // The pet starts just outside the edge it comes in at.
    s.tripOffset0 = s.tripDir > 0 ? -(p.x + (p.b.x + p.b.w) * p.scale) : panel::kWidth - (p.x + p.b.x * p.scale);
    s.tripOffset = s.tripOffset0;
    s.tripGround0 = static_cast<uint32_t>(s.pet.groundOffset());
    refreshEmitter(s);
}

// Moves the pet along: its place follows the distance the legs have covered, so the paws do not slide.
void advanceTrip(State& s, uint32_t dtMs) {
    const Placement p = placementOf(s.pet);
    s.tripMs += dtMs;
    if (p.scale <= 0 || s.tripMs > kTripTimeoutMs) {
        snapRoom(s);
        return;
    }
    const int32_t covered = static_cast<int32_t>(static_cast<uint32_t>(s.pet.groundOffset()) - s.tripGround0);  // Q8.8 grid pixels, signed
    s.tripOffset = s.tripOffset0 + covered * (luxel::PetCanvas::kDetail * p.scale) / 256;
    const int left = p.x + p.b.x * p.scale + s.tripOffset;
    const int right = left + p.b.w * p.scale;
    if (s.trip == Trip::Leave) {
        if (s.tripAccelPx < 0 && static_cast<int64_t>(s.pet.movementSpeed()) * 100 >= static_cast<int64_t>(s.pet.animator().targetSpeed()) * 95) {
            s.tripAccelPx = s.tripOffset < 0 ? -s.tripOffset : s.tripOffset;
        }
        if (s.tripDir > 0 ? left >= panel::kWidth : right <= 0) startEnter(s, p);
        return;
    }
    // Enter: brake so that the pet comes to rest at its place.
    const int remaining = s.tripDir > 0 ? -s.tripOffset : s.tripOffset;  // pixels still to go (negative: past its place)
    const int accel = s.tripAccelPx >= 0 ? s.tripAccelPx : kDefaultAccelPx;
    if (!s.tripBraking && remaining <= accel * kBrakeMarginPercent / 100) {
        s.pet.setMovementSpeed(0);
        s.tripBraking = true;
    }
    if (remaining < 0) s.tripOffset = 0;
    if (s.tripBraking && s.pet.movementSpeed() == 0) endWalk(s);
}

}  // namespace

void init(luxel::SceneOutput& output) {
    g_state.output = &output;
    luxel::DisplayProfile profile;
    profile.midtone = static_cast<int8_t>(kProfileMidtone);
    profile.saturation = static_cast<uint8_t>(kProfileSaturation);
    g_state.scene.setDisplayProfile(profile);
    invalidate();
}

void invalidate() {
    g_state.scene.invalidate();
    g_state.changed = true;
}

bool tick(uint32_t dtMs) {
    State& s = g_state;
    if (s.output == nullptr) return false;
    s.nowMs += dtMs;
    if (s.trip == Trip::None && s.room != s.destRoom) {  // setRoom(): the pet walks to the new room, if it can
        if (canWalk(s)) {
            startLeave(s);
        } else {
            snapRoom(s);
        }
    }
    if (s.hasPet) s.pet.update(dtMs);
    s.fx.update(dtMs);
    if (s.trip != Trip::None) advanceTrip(s, dtMs);
    buildScene(s);
    s.changed = false;
    return s.scene.draw(*s.output);
}

// Right after tick(): the scene knows when its animations change next; a set/show call since then means "now".
uint32_t nextTickMs() {
    const State& s = g_state;
    if (s.output == nullptr || s.changed) return 0;
    uint32_t ms = s.scene.nextChangeMs();
    if (ms > kMaxTickGapMs) ms = kMaxTickGapMs;
    if ((s.trip != Trip::None || s.room != s.destRoom) && ms > kTripTickMs) ms = kTripTickMs;  // the pet moves across the screen
    return ms;
}

bool setPet(Species species, uint32_t seed) {
    g_state.changed = true;
    State& s = g_state;
    if (s.hasPet && s.species == species && s.seed == seed) return true;
    s.pet.generate(toLibrary(species), seed);
    // Restart the animation so that the new pet uses its own walking speed.
    s.pet.setAnimation(luxel::AnimationId::Idle, 0);
    if (s.walking) s.pet.setAnimation(luxel::AnimationId::Walk, 0);
    s.species = species;
    s.seed = seed;
    s.hasPet = true;
    resetRoom(s);
    refreshEmitter(s);
    return true;
}

bool setPetState(PetState state) {
    g_state.changed = true;
    if (state != PetState::Idle && state != PetState::Walking) return false;
    State& s = g_state;
    const bool walking = state == PetState::Walking;
    if (walking != s.walking) {
        s.walking = walking;
        if (s.trip == Trip::None) s.pet.setAnimation(walking ? luxel::AnimationId::Walk : luxel::AnimationId::Idle);  // a walk between rooms goes on
    }
    return true;
}

bool setFacing(Facing facing) {
    g_state.changed = true;
    g_state.facing = facing;
    if (g_state.trip == Trip::None) g_state.pet.setFacing(toLibrary(facing));  // a walk between rooms has its own direction
    return true;
}

bool setLamp(bool on) {
    g_state.changed = true;
    g_state.lampOn = on;
    return true;
}

// The room has space for two heaps. With more, two are shown and the request is reported as
// not (fully) shown (false).
bool setPoo(uint8_t count) {
    g_state.changed = true;
    g_state.poo = count < kMaxPooShown ? count : kMaxPooShown;
    return count <= kMaxPooShown;
}

// At night the window shows the moon and up to kMaxStars stars; more stars are not shown (the
// request still counts as shown).
bool setSky(Sky sky, uint16_t stars) {
    g_state.changed = true;
    g_state.sky = sky;
    g_state.stars = stars < kMaxStars ? stars : kMaxStars;
    refreshEmitter(g_state);
    return true;
}

bool setRoom(Room room) {
    State& s = g_state;
    s.changed = true;
    if (static_cast<uint8_t>(room) > static_cast<uint8_t>(Room::Sickroom)) return false;
    s.destRoom = room;
    if (!s.hasPet && s.trip == Trip::None) snapRoom(s);  // nobody to walk
    return true;
}

Room room() { return g_state.room; }

bool inTransit() { return g_state.trip != Trip::None || g_state.room != g_state.destRoom; }

bool showEgg(Species species, EggPhase phase) {
    g_state.changed = true;
    State& s = g_state;
    if (phase != EggPhase::Select || !s.hasPet || s.species != species) return false;
    s.view = View::EggSelect;
    s.label = nullptr;
    s.eggName = eggNameOf(species);
    resetRoom(s);
    refreshEmitter(s);
    s.pet.setStage(luxel::LifeStage::Egg);
    if (s.pet.state() != luxel::PetState::Normal) s.pet.setState(luxel::PetState::Normal);  // the egg stands
    return true;
}

bool showPetImage(ImageId id) {
    g_state.changed = true;
    State& s = g_state;
    if (!isPetImage(id) || !s.hasPet || toSpecies(imageSpecies(id)) != s.species) return false;
    s.view = View::Room;
    s.lastImage = id;
    s.hasImage = true;
    if (s.trip == Trip::None) {
        applyLook(s, id);
    } else if (!lookWalks(lookOf(id))) {
        snapRoom(s);  // an egg, ghost, ... does not walk: the room changes at once and the picture is shown
    }  // else: the pet walks on and takes on the picture when it has arrived (endWalk)
    return true;
}

bool showActionMenu(ImageId entry) {
    g_state.changed = true;
    State& s = g_state;
    const OtherImage* row = otherImageOf(entry);
    if (row == nullptr || imageKind(entry) != ImageKind::Menu) return false;
    s.view = View::ActionMenu;
    refreshEmitter(s);
    s.menuEntry = entry;
    return true;
}

bool showStatus(const StatusView& view) {
    g_state.changed = true;
    State& s = g_state;
    s.view = View::Status;
    refreshEmitter(s);
    s.status = view;
    return true;
}

// The symbol belongs to the room: it is drawn there only, and it stays until showSymbol(Symbol::None).
bool showSymbol(Symbol symbol) {
    g_state.changed = true;
    g_state.symbol = symbol;
    return true;
}

bool showScreen(Screen screen) {
    g_state.changed = true;
    if (screen != Screen::Room) return false;  // New, ComingSoon, Reset: not supported yet
    g_state.view = View::Room;
    refreshEmitter(g_state);
    return true;
}

// Copies at most kDebugMaxChars characters (UTF-8 aware: a character starts at every byte that is not a continuation byte).
bool showText(const char* utf8) {
    g_state.changed = true;
    State& s = g_state;
    int bytes = 0;
    if (utf8 != nullptr) {
        int chars = 0;
        for (; utf8[bytes] != '\0'; ++bytes) {
            if ((static_cast<uint8_t>(utf8[bytes]) & 0xC0) != 0x80 && ++chars > kDebugMaxChars) break;
        }
        if (bytes > kDebugBytes - 1) bytes = kDebugBytes - 1;
        for (int i = 0; i < bytes; ++i) s.debug[i] = utf8[i];
    }
    s.debug[bytes] = '\0';
    s.hasDebug = bytes > 0;
    return true;
}

// ---- Not supported by the library yet ------------------------------------------------------

bool setStage(Stage) { return false; }
bool showAngel(Species, AngelPhase) { return false; }
bool setDoorNote(bool) { return false; }
bool showMenu(Menu, uint8_t) { return false; }

}  // namespace visu
