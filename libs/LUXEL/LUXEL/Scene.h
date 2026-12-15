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
 * the scene compares it with the last frame itself. Overlapping or touching rectangles
 * are merged; if there are more than kMaxDirty, the whole image is sent. No heap.
 */
#ifndef LUXEL_SCENE_H
#define LUXEL_SCENE_H

#include <stdint.h>

#include "LUXEL/Assets.h"
#include "LUXEL/Creature.h"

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
    static constexpr int kMaxDirty = 8;

    explicit Scene(int width = 280, int height = 240);

    int width() const { return width_; }
    int height() const { return height_; }

    // Starts the element list; nowMs determines the phase of animated images.
    void begin(Color background, uint32_t nowMs);

    // Rectangle with 1-px border and fill, both can be turned off with Color::None.
    void rect(int x, int y, int w, int h, Color border, Color fill);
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

    // Creature: renders it into canvas and draws the buffer with factor scale, top-left
    // corner (x, y). canvas must stay valid until draw() and be separate for each creature.
    // shadow: color of the ground shadow, None = none.
    void pet(Creature& c, PetCanvas& canvas, int x, int y, int scale, Color shadow = Color::DarkGray);
    // Like pet(), with the largest integer factor at which the creature (getBounds())
    // fits into the box; horizontally centered, flush with the bottom. Accessories (Zzz etc.)
    // may extend beyond the box.
    void petInBox(Creature& c, PetCanvas& canvas, int x, int y, int w, int h, Color shadow = Color::DarkGray);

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
    enum class Kind : uint8_t { Rect, Text, Bar, Image, Pet };

    struct Item {
        Kind kind;
        uint8_t a, b, c;  // colors or image number
        int16_t x, y, w, h;
        int16_t v0, v1, v2;  // scale, percent, marks, phase, text offset
        const PetCanvas* canvas;
        int16_t ox, oy;  // Pet: origin of the buffer
    };
    struct Shown {
        uint32_t hash;
        SceneRect rect;
    };
    struct Strip {
        uint16_t* p;
        int x, y, w, h;
        void fill(int fx, int fy, int fw, int fh, uint16_t color);
    };

    Item* add(Kind kind, int x, int y, int w, int h);
    uint32_t hashOf(const Item& it) const;
    void drawItem(const Item& it, Strip& s) const;
    void drawArt(Strip& s, ImageId id, int x, int y, int phase) const;
    void drawText(Strip& s, int x, int y, const char* t, int scale, uint16_t fg) const;
    void addDirty(SceneRect r);
    void wake(uint32_t ms) { nextMs_ = ms < nextMs_ ? ms : nextMs_; }

    Item items_[kMaxItems];
    Shown shown_[kMaxItems];
    SceneRect dirty_[kMaxDirty + 1];
    char text_[kTextBytes];
    uint32_t (*clock_)() = nullptr;
    SceneStats stats_;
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
