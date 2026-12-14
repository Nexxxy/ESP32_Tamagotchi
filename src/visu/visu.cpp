#include "src/visu/visu.h"

#include <NexPetVM/Creature.h>
#include <pet_blit.h>  // libs/NexPetVM/examples

#include <cstddef>

#include "src/gfx/screen.h"

namespace visu {

namespace {

constexpr int kScale = petvm::kPetDefaultScale;
constexpr int kPetW = petvm::PetCanvas::kWidth * kScale;
constexpr int kPetH = petvm::PetCanvas::kHeight * kScale;
constexpr int kPetX = (gfx::kScreenW - kPetW) / 2;
constexpr int kPetY = 40;
constexpr int kPetStripRows = static_cast<int>(gfx::kStripPixels) / kPetW;  // output rows per strip of the pet rectangle
static_assert(kPetX >= 0 && kPetY + kPetH <= gfx::kScreenH, "the scaled pet must fit on the screen");
static_assert(kPetStripRows > 0, "a strip must hold at least one row of the pet");

// Plain background and the matching ground shadow below the pet (RGB565, CPU byte order).
constexpr uint16_t kBackground = petvm::toRgb565(petvm::Rgb{196, 214, 232});
constexpr uint16_t kGroundShadow = petvm::toRgb565(petvm::Rgb{146, 164, 186});

// The sink takes byte-swapped RGB565.
constexpr uint16_t swapBytes(uint16_t v) { return static_cast<uint16_t>((v >> 8) | (v << 8)); }

struct State {
    gfx::PixelSink* sink = nullptr;
    petvm::Creature pet;       // ~3 KB, therefore static and never on the stack
    petvm::PetCanvas canvas;
    uint16_t line[kPetW];      // one scaled output row
    Species species = Species::Cat;
    uint32_t seed = 0;
    bool hasPet = false;       // setPet() was called
    bool walking = false;
    bool screenDirty = true;   // the whole screen must be filled with the background
    bool petDirty = true;      // the pet rectangle must be sent even if the canvas is unchanged
    uint32_t shownHash = 0;    // canvas hash of what is on the screen
};

State g_state;

petvm::SpeciesId toLibrary(Species species) {
    switch (species) {
        case Species::Cat: return petvm::SpeciesId::Cat;
        case Species::Dog: return petvm::SpeciesId::Dog;
        case Species::Owl: return petvm::SpeciesId::Owl;
    }
    return petvm::SpeciesId::Cat;
}

bool fillScreen(gfx::PixelSink& sink) {
    const uint16_t color = swapBytes(kBackground);
    for (int y = 0; y < gfx::kScreenH; y += gfx::kStripRows) {
        const int rows = (gfx::kScreenH - y < gfx::kStripRows) ? gfx::kScreenH - y : gfx::kStripRows;
        const size_t count = static_cast<size_t>(gfx::kScreenW) * rows;
        uint16_t* buffer = sink.acquireBuffer();
        if (buffer == nullptr) return false;
        for (size_t i = 0; i < count; ++i) buffer[i] = color;
        sink.setWindow(0, y, gfx::kScreenW, rows);
        sink.push(buffer, count);
    }
    return true;
}

// Sends the scaled canvas, collecting the rows of pet_blit into strips.
bool sendPet(State& s) {
    uint16_t* strip = nullptr;
    int rows = 0;     // rows collected in the current strip
    int sent = 0;     // rows collected in total
    bool failed = false;
    const petvm::PetRect full{0, 0, petvm::PetCanvas::kWidth, petvm::PetCanvas::kHeight};
    petblit::blit(
        s.canvas, full, kScale, s.line, [](int, int) -> uint16_t { return kBackground; },
        [&](uint16_t* line, int n) {
            if (failed) return;
            if (rows == 0) {
                strip = s.sink->acquireBuffer();
                if (strip == nullptr) {
                    failed = true;
                    return;
                }
            }
            uint16_t* out = strip + static_cast<size_t>(rows) * kPetW;
            for (int i = 0; i < n; ++i) out[i] = swapBytes(line[i]);
            ++rows;
            ++sent;
            if (rows == kPetStripRows || sent == kPetH) {
                s.sink->setWindow(kPetX, kPetY + sent - rows, kPetW, rows);
                s.sink->push(strip, static_cast<size_t>(rows) * kPetW);
                rows = 0;
            }
        });
    return !failed;
}

}  // namespace

void init(gfx::PixelSink& sink) {
    g_state.sink = &sink;
    invalidate();
}

void invalidate() { g_state.screenDirty = true; }

bool tick(uint32_t dtMs) {
    State& s = g_state;
    if (s.sink == nullptr) return false;
    bool sent = false;
    if (s.screenDirty) {
        if (!fillScreen(*s.sink)) return false;
        s.screenDirty = false;
        s.petDirty = true;
        sent = true;
    }
    if (!s.hasPet) return sent;

    s.pet.update(dtMs);
    s.pet.render(s.canvas);
    s.canvas.palette[petvm::kPalGroundShadow] = kGroundShadow;
    const uint32_t hash = petvm::canvasHash(s.canvas);
    if (!s.petDirty && hash == s.shownHash) return sent;
    if (!sendPet(s)) {
        s.petDirty = true;
        return sent;
    }
    s.shownHash = hash;
    s.petDirty = false;
    return true;
}

bool setPet(Species species, uint32_t seed) {
    State& s = g_state;
    if (s.hasPet && s.species == species && s.seed == seed) return true;
    s.pet.generate(toLibrary(species), seed);
    // Restart the animation so that the new pet uses its own walking speed.
    s.pet.setAnimation(petvm::AnimationId::Idle, 0);
    if (s.walking) s.pet.setAnimation(petvm::AnimationId::Walk, 0);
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
        s.pet.setAnimation(walking ? petvm::AnimationId::Walk : petvm::AnimationId::Idle);
    }
    return true;
}

bool setFacing(Facing facing) {
    g_state.pet.setFacing(facing == Facing::Left ? petvm::Facing::Left : petvm::Facing::Right);
    return true;
}

// ---- Not supported by the library yet ------------------------------------------------------

bool setStage(Stage) { return false; }
bool showEgg(Species, EggPhase) { return false; }
bool showAngel(Species, AngelPhase) { return false; }
bool setSky(Sky, uint16_t) { return false; }
bool setLamp(bool) { return false; }
bool setPoo(uint8_t) { return false; }
bool setDoorNote(bool) { return false; }
bool setStatusBars(const StatusValues&) { return false; }
bool showSymbol(Symbol) { return false; }
bool showMenu(Menu, uint8_t) { return false; }
bool showScreen(Screen) { return false; }
bool showText(const char*) { return false; }

}  // namespace visu
