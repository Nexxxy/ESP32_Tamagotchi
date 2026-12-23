/*
 * LUXEL - scene: composes the whole image from elements and hands it to an output in
 * strips (no framebuffer); on changes only the affected rectangles.
 *
 *   static luxel::Scene scene;                      // ~4 KB, allocate statically
 *   scene.begin(luxel::Color::Black, millis());     // rebuild the element list
 *   scene.text(8, 8, "Status", 2, luxel::Color::White);
 *   scene.petInBox(pet, petCanvas, 16, 80, 96, 96);
 *   scene.draw(output);                             // only what changed
 *   // wait: scene.nextChangeMs()
 *
 * Later elements cover earlier ones. The list is written completely for each frame;
 * the scene compares it with the last frame itself, of the creature and the particles only what differs. Rectangles are
 * merged when they overlap or lie close together; above kMaxDirty the two that cost the least are merged. No heap.
 *
 * Besides the opaque elements there are translucent ones that are blended over what is below them:
 * shade() (a tinted rectangle, optionally fading), glow() (a soft light or shadow spot) and the particle
 * effects (Particles.h). All blending is integer arithmetic on RGB565.
 */
#ifndef LUXEL_SCENE_H
#define LUXEL_SCENE_H

#include <stdint.h>

#include "LUXEL/Art.h"
#include "LUXEL/Assets.h"
#include "LUXEL/Blend.h"
#include "LUXEL/Creature.h"
#include "LUXEL/Particles.h"

namespace luxel {

constexpr int kStripRows = 20;                  // rows per send buffer
constexpr int kStripPixels = 280 * kStripRows;  // pixels per send buffer

// Output: per strip acquire(), window(), send(). The colors in the buffer are RGB565
// byte-swapped (high byte first in memory, as the display expects them).
class SceneOutput {
public:
    // Buffer for at least kStripPixels pixels (e.g. DMA-capable); nullptr aborts,
    // the next draw() then sends everything.
    virtual uint16_t* acquire() = 0;
    virtual void window(int x, int y, int w, int h) = 0;
    virtual void send(uint16_t* buffer, int pixels) = 0;

protected:
    ~SceneOutput() = default;
};

struct SceneRect {
    int16_t x, y, w, h;
};

// Shapes of a figure (Scene::figure()): writes at most max shapes (Art.h) to out and returns how many. Their coordinates are
// relative to the top left corner of the element, in units of its scale. It has to be pure: the same parameters give the same
// shapes, because the scene compares only the parameters and calls the function again for every strip it draws.
constexpr int kFigureShapes = 48;
using FigureFn = int (*)(uint32_t p0, uint32_t p1, ArtShape* out, int max);

struct SceneStats {
    uint32_t frames = 0;  // draw() calls with output
    uint32_t rects = 0;   // rectangles drawn (total)
    uint32_t pixels = 0;  // pixels sent (total)
    uint32_t lastUs = 0;  // duration of the last frame build (with setClock)
    uint32_t maxUs = 0;   // longest frame build
};

class Scene {
public:
    static constexpr int kMaxItems = 64;
    static constexpr int kTextBytes = 768;
    static constexpr int kMaxDirty = 32;
    static constexpr int kNoClip = 32767;

    explicit Scene(int width = 280, int height = 240);

    int width() const { return width_; }
    int height() const { return height_; }

    // Starts the element list; nowMs determines the phase of animated images.
    void begin(Color background, uint32_t nowMs);

    // Rectangle with 1-px border and fill, both can be turned off with Color::None.
    void rect(int x, int y, int w, int h, Color border, Color fill);
    // Translucent rectangle: color over what is below it, alpha 0..255 (255 = opaque). With alphaBottom >= 0 the
    // alpha changes linearly from alpha at the top edge to alphaBottom at the bottom edge (a fade).
    void shade(int x, int y, int w, int h, Color color, int alpha, int alphaBottom = -1);
    // Soft spot: an ellipse around (cx, cy) with the radii rx, ry whose colour fades out towards the rim; alpha is the
    // covering in the centre. A light colour makes a lamp light, a dark one a soft shadow.
    void glow(int cx, int cy, int rx, int ry, Color color, int alpha);
    // UTF-8 text (see Font.h), cell 6x8 times scale; bg = Color::None: transparent.
    void text(int x, int y, const char* utf8, int scale, Color fg, Color bg = Color::None);
    static int textWidth(const char* utf8, int scale);
    // Bar: border, filled and empty part, percent 0..100, up to two vertical marks
    // (percent, < 0 = none), optionally "NN%" centered.
    void bar(int x, int y, int w, int h, int percent, Color fill, Color empty, Color border, int mark1 = -1, int mark2 = -1, bool label = false);
    // Image from the table (Assets.h) at its own size; phase from nowMs.
    void image(ImageId id, int x, int y);
    // Like image(), but with a fixed phase (e.g. controlled by the game).
    void imagePhase(ImageId id, int x, int y, int phase);

    // A drawing built from shapes at the time of drawing (no bitmap, no buffer): the element covers (x, y, w, h), one shape unit is
    // scale pixels (so w and h up to 255 * scale). fn must stay valid until draw().
    void figure(int x, int y, int w, int h, FigureFn fn, uint32_t p0 = 0, uint32_t p1 = 0, int scale = 1);

    // Creature: renders it into canvas and draws the buffer with factor scale, top-left
    // corner (x, y). canvas must stay valid until draw() and be separate for each creature.
    // shadow: color of the ground shadow (blended over the floor, softer at the rim), None = none.
    // clipRight: screen pixels from this x on are not drawn (the creature passes a door jamb), in steps of whole canvas pixels.
    void pet(Creature& c, PetCanvas& canvas, int x, int y, int scale, Color shadow = Color::Black, int clipRight = kNoClip);
    // Like pet(), with the largest integer factor at which the creature (getBounds())
    // fits into the box; horizontally centered, flush with the bottom. Accessories (Zzz etc.)
    // may extend beyond the box.
    void petInBox(Creature& c, PetCanvas& canvas, int x, int y, int w, int h, Color shadow = Color::Black);

    // The particles (Particles.h) as they are now; nothing is added when none is visible. The system must stay valid
    // until draw(). While particles live the scene asks for the next frame after Creature::kAnimFrameMs.
    void particles(const ParticleSystem& system);

    // Display profile (gamma and saturation of the panel, Blend.h). The default does not change any colour.
    void setDisplayProfile(const DisplayProfile& profile);
    const DisplayProfile& displayProfile() const { return profile_; }

    // Edge smoothing of the creature (on by default): where the outline of the creature has a corner, the corner pixels
    // are drawn translucent over the background, which rounds off the staircases of a diagonal edge. It only applies
    // when one canvas pixel is at most 2 screen pixels (large blocks would just look blurred), so in practice with
    // the fine pet details 4 to 6.
    void setPetAntialiasing(bool on);
    bool petAntialiasing() const { return petAa_; }

    // Clock for the duration statistics (e.g. micros).
    void setClock(uint32_t (*micros)()) { clock_ = micros; }

    // Draws what has changed since the last draw(). false: nothing sent.
    bool draw(SceneOutput& out);
    // The next draw() sends the whole image.
    void invalidate() { full_ = true; }

    // Milliseconds (from nowMs) until the next change caused by animations in this scene
    // (images and creatures); Creature::kNeverMs: none.
    uint32_t nextChangeMs() const { return nextMs_; }

    // Elements missing because the list or the text buffer is full (0 = everything fits).
    int dropped() const { return dropped_; }
    const SceneStats& stats() const { return stats_; }

private:
    enum class Kind : uint8_t { Rect, Text, Bar, Image, Pet, Shade, Glow, Particles, Figure };

    struct Item {
        Kind kind;
        uint8_t a, b, c;  // colors or image number
        int16_t x, y, w, h;
        int16_t v0, v1, v2;  // scale, percent, marks, phase, text offset
        const PetCanvas* canvas;
        union {
            const ParticleSystem* particles;
            FigureFn fn;  // Figure: p0 = v0, v1; p1 = v2, oy; scale = ox
        };
        int16_t ox, oy;  // Pet: origin of the buffer
    };
    struct Shown {
        uint32_t hash;
        SceneRect rect;
        Kind kind;
    };
    struct Strip {
        uint16_t* p;
        int x, y, w, h;
        void fill(int fx, int fy, int fw, int fh, uint16_t color);
        // Blends the colour (swapped RGB565) over the strip: alpha 0..255.
        void fillAlpha(int fx, int fy, int fw, int fh, uint16_t color, int alpha);
    };

    Item* add(Kind kind, int x, int y, int w, int h);
    uint32_t hashOf(const Item& it) const;
    void drawItem(const Item& it, Strip& s) const;
    void drawArt(Strip& s, ImageId id, int x, int y, int phase) const;
    void drawShapes(Strip& s, const ArtDef& art, int x, int y, int w, int h, int phase) const;
    void drawFigure(const Item& it, Strip& s) const;
    void drawText(Strip& s, int x, int y, const char* t, int scale, uint16_t fg) const;
    void drawPet(const Item& it, Strip& s) const;
    void drawGlow(const Item& it, Strip& s) const;
    void drawParticles(const Item& it, Strip& s) const;
    void addDirty(SceneRect r);
    bool petMovedOnly(const Item& it) const;
    void addPetChanges(const Item& it);
    void rememberPet(const Item& it);
    void wake(uint32_t ms) { nextMs_ = ms < nextMs_ ? ms : nextMs_; }
    // Colour -> strip colour (profile applied, byte-swapped).
    uint16_t wire(Color c) const { return wireRgb(colorRgb(c)); }
    uint16_t wireRgb(Rgb c) const { return swap16(toRgb565(applyProfile(c, profile_))); }
    uint16_t wire565(uint16_t c) const { return profile_.neutral() ? swap16(c) : wireRgb(expand565(c)); }

    Item items_[kMaxItems];
    Shown shown_[kMaxItems];
    SceneRect dirty_[kMaxDirty + 1];
    // The pet and the particles as they were drawn last: only what differs is drawn again.
    uint8_t petPixels_[PetCanvas::kPixels];
    uint16_t petPalette_[PetCanvas::kPaletteSize];
    Item petItem_{};
    bool petValid_ = false;
    SceneRect fxRects_[ParticleSystem::kMax];
    int fxCount_ = 0;
    bool fxValid_ = false;
    char text_[kTextBytes];
    uint32_t (*clock_)() = nullptr;
    SceneStats stats_;
    DisplayProfile profile_;
    bool petAa_ = true;
    uint32_t now_ = 0;
    uint32_t nextMs_ = Creature::kNeverMs;
    int width_, height_;
    int count_ = 0;
    int shownCount_ = 0;
    int textUsed_ = 0;
    int dirtyCount_ = 0;
    int dropped_ = 0;
    Color background_ = Color::Black;
    Color shownBackground_ = Color::None;
    bool full_ = true;
};

}  // namespace luxel

#endif /* LUXEL_SCENE_H */
