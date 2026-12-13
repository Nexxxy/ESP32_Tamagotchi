// Tests of the graphics engine (src/gfx) and the demo scenes (src/ui), pixel exact against
// the memory sink. Expected pixels are written down by hand (not derived from the code under
// test); only the placeholder tests read glyph rows from the font table, which the
// umlaut/'A' cases pin to the hard-coded BDF values first.

#include <cstdint>
#include <cstring>
#include <string>

#include "src/gfx/font.h"
#include "src/gfx/gfx.h"
#include "src/gfx/palette.h"
#include "src/gfx/raster.h"
#include "src/ui/demo.h"
#include "tools/fw/mem_sink.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

using gfx::Anim2d;
using gfx::Bar2d;
using gfx::Box2d;
using gfx::Color;
using gfx::Sprite2d;
using gfx::SpriteId;
using gfx::Text2d;
using gfx::Vec2;

uint64_t g_nowUs = 0;
uint64_t clockNow() { return g_nowUs; }

// Engine plus memory sink (about 30 KB, kept on the stack of the test case).
struct Rig {
    fw::MemorySink sink;
    gfx::Engine engine;
    Rig() : engine(sink, &clockNow) { g_nowUs = 0; }

    Color at(int x, int y) const { return sink.colorAt(x, y); }
};

std::string coord(int x, int y) { return "(" + std::to_string(x) + "," + std::to_string(y) + ")"; }

// All pixels of a rectangle have the color; reports the first deviation.
void expectRect(const Rig& r, int x, int y, int w, int h, Color c, const std::string& what) {
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx)
            if (r.at(xx, yy) != c) {
                check(false, what + ": pixel " + coord(xx, yy) + " is " +
                                 std::to_string(static_cast<int>(r.at(xx, yy))) + ", expected " +
                                 std::to_string(static_cast<int>(c)));
                return;
            }
    check(true, what);
}

// A 5x7 glyph (row bytes, bit 7 = leftmost) at (x, y) with an integer scale: set pixels have
// fg; unset pixels of the 5x7 area have bg (bg == None: not checked). The spacing column/row
// of the cell is not checked.
void expectGlyph(const Rig& r, const uint8_t rows[7], int x, int y, int size, Color fg, Color bg,
                 const std::string& what) {
    for (int row = 0; row < 7; ++row)
        for (int col = 0; col < 5; ++col) {
            const bool set = (rows[row] & (0x80 >> col)) != 0;
            const Color want = set ? fg : bg;
            if (want == Color::None) continue;
            for (int dy = 0; dy < size; ++dy)
                for (int dx = 0; dx < size; ++dx) {
                    const int px = x + col * size + dx, py = y + row * size + dy;
                    if (r.at(px, py) != want) {
                        check(false, what + ": pixel " + coord(px, py) + " (glyph col " +
                                         std::to_string(col) + ", row " + std::to_string(row) +
                                         ") is " +
                                         std::to_string(static_cast<int>(r.at(px, py))) +
                                         ", expected " + std::to_string(static_cast<int>(want)));
                        return;
                    }
                }
        }
    check(true, what);
}

// Number of pixels that are not the background color.
int countNot(const Rig& r, Color bg) {
    int n = 0;
    for (int y = 0; y < gfx::kScreenH; ++y)
        for (int x = 0; x < gfx::kScreenW; ++x)
            if (r.at(x, y) != bg) ++n;
    return n;
}

// Row bytes straight from the BDF (X11 misc-fixed 5x7), independent of the font table.
const uint8_t kRowsA[7] = {0x60, 0x90, 0x90, 0xF0, 0x90, 0x90, 0x00};          // 'A'
const uint8_t kRowsAUml[7] = {0x90, 0x60, 0x90, 0xF0, 0x90, 0x90, 0x00};       // U+00C4
const uint8_t kRowsaUml[7] = {0x50, 0x00, 0x70, 0x90, 0xB0, 0x50, 0x00};       // U+00E4
const uint8_t kRowsSharpS[7] = {0x60, 0x90, 0xA0, 0x90, 0x90, 0xA0, 0x00};     // U+00DF
const uint8_t kRowsH[7] = {0x90, 0x90, 0xF0, 0x90, 0x90, 0x90, 0x00};        // 'H'
const uint8_t kRowsOne[7] = {0x20, 0x60, 0x20, 0x20, 0x20, 0x70, 0x00};        // '1'

void drawOrder() {
    Rig r;
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.box({{0, 0}, {40, 40}, Color::None, Color::Red});
    r.engine.box({{20, 20}, {40, 40}, Color::None, Color::Green});
    r.engine.endScene();
    check(r.at(10, 10) == Color::Red, "red alone");
    check(r.at(30, 30) == Color::Green, "overlap: later box (green) on top");
    check(r.at(50, 50) == Color::Green, "green alone");
    check(r.at(50, 10) == Color::Black, "background");
    check(r.at(70, 70) == Color::Black, "background beyond both");

    r.engine.beginScene();
    r.engine.box({{20, 20}, {40, 40}, Color::None, Color::Green});
    r.engine.box({{0, 0}, {40, 40}, Color::None, Color::Red});
    r.engine.endScene();
    check(r.at(30, 30) == Color::Red, "reversed order: red on top");
    check(r.at(50, 50) == Color::Green, "reversed order: green alone");

    // Text over a box, and a box over text.
    r.engine.beginScene();
    r.engine.box({{0, 0}, {20, 20}, Color::None, Color::Blue});
    r.engine.text({{2, 2}, 1, "A", Color::White, Color::None});
    r.engine.box({{0, 0}, {3, 20}, Color::None, Color::Purple});
    r.engine.endScene();
    check(r.at(0, 10) == Color::Purple, "box drawn after the text covers it");
    check(r.at(10, 10) == Color::Blue, "blue box background");
    // 'A' at (2,2): row 3 (0xF0) sets x = 2..5, so (5,5) lies right of the covering box.
    check(r.at(5, 5) == Color::White, "text pixel outside the covering box stays");
    check(r.at(2, 5) == Color::Purple, "text pixel under the covering box is hidden");
}

void clipping() {
    Rig r;
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.box({{-10, 50}, {20, 20}, Color::None, Color::Red});     // left edge
    r.engine.box({{270, 100}, {20, 20}, Color::None, Color::Green});  // right edge
    r.engine.box({{50, -10}, {20, 20}, Color::None, Color::Blue});    // top edge
    r.engine.box({{100, 230}, {20, 20}, Color::None, Color::Yellow}); // bottom edge
    // Completely outside: must draw nothing.
    r.engine.box({{-50, -50}, {10, 10}, Color::Pink, Color::Pink});
    r.engine.box({{280, 0}, {10, 10}, Color::Pink, Color::Pink});
    r.engine.box({{0, 240}, {10, 10}, Color::Pink, Color::Pink});
    r.engine.box({{300, 300}, {10, 10}, Color::Pink, Color::Pink});
    r.engine.endScene();
    expectRect(r, 0, 50, 10, 20, Color::Red, "left: x 0..9 visible");
    check(r.at(10, 50) == Color::Black && r.at(0, 49) == Color::Black && r.at(0, 70) == Color::Black,
          "left: nothing outside the box");
    expectRect(r, 270, 100, 10, 20, Color::Green, "right: x 270..279 visible");
    check(r.at(269, 100) == Color::Black, "right: nothing left of the box");
    expectRect(r, 50, 0, 20, 10, Color::Blue, "top: y 0..9 visible");
    check(r.at(50, 10) == Color::Black, "top: nothing below the box");
    expectRect(r, 100, 230, 20, 10, Color::Yellow, "bottom: y 230..239 visible");
    check(r.at(100, 229) == Color::Black, "bottom: nothing above the box");
    check(countNot(r, Color::Black) == 10 * 20 * 4, "no other pixels drawn (800)");

    // A border outside the screen is not drawn, the visible part of the fill is.
    r.engine.beginScene();
    r.engine.box({{-1, 150}, {10, 10}, Color::Red, Color::Green});
    r.engine.endScene();
    check(r.at(0, 150) == Color::Red, "top border visible at x=0");
    check(r.at(0, 155) == Color::Green, "left border (x=-1) clipped, fill visible");
    check(r.at(8, 155) == Color::Red, "right border at x=8");
    check(r.at(9, 155) == Color::Black, "right of the box");

    // Text clipped at the right and bottom edges.
    r.engine.beginScene();
    r.engine.text({{277, 236}, 2, "A", Color::White, Color::Blue});
    r.engine.endScene();
    check(r.at(279, 239) == Color::Blue || r.at(279, 239) == Color::White, "text reaches the corner");
    check(countNot(r, Color::Black) == 3 * 4, "text cell clipped to 3 x 4 pixels");
}

void fromCorners() {
    const Box2d b = Box2d::fromCorners({10, 0}, {50, 10}, Color::Red, Color::Green);
    check(b.pos.x == 10 && b.pos.y == 0, "position is the top left corner");
    check(b.size.x == 40 && b.size.y == 10, "size 40 x 10 (bottom right exclusive)");
    Rig r;
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.box(b);
    r.engine.endScene();
    check(r.at(10, 0) == Color::Red, "top left pixel is border");
    check(r.at(49, 9) == Color::Red, "last pixel (49,9) is border");
    check(r.at(50, 5) == Color::Black, "x = 50 is outside");
    check(r.at(30, 10) == Color::Black, "y = 10 is outside");
    check(r.at(11, 1) == Color::Green && r.at(48, 8) == Color::Green, "interior is fill");
}

void colorNone() {
    Rig r;
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.box({{0, 0}, {30, 30}, Color::None, Color::Green});
    r.engine.box({{5, 5}, {20, 20}, Color::Red, Color::None});    // border only
    r.engine.box({{40, 0}, {20, 20}, Color::None, Color::Blue});  // fill only
    r.engine.text({{100, 100}, 1, "A", Color::White, Color::None});
    r.engine.text({{120, 100}, 1, "A", Color::White, Color::Blue});
    r.engine.endScene();
    check(r.at(5, 5) == Color::Red && r.at(24, 24) == Color::Red, "border-only box: border");
    check(r.at(10, 10) == Color::Green, "border-only box: interior untouched");
    expectRect(r, 40, 0, 20, 20, Color::Blue, "fill-only box covers its whole area");

    // Text without background: the cell keeps what was drawn before (here black screen).
    expectGlyph(r, kRowsA, 100, 100, 1, Color::White, Color::Black, "text, bg None");
    check(r.at(105, 100) == Color::Black && r.at(100, 107) == Color::Black,
          "text, bg None: spacing column/row untouched");
    // Text with background: the whole 6 x 8 cell, spacing included.
    expectGlyph(r, kRowsA, 120, 100, 1, Color::White, Color::Blue, "text, bg Blue");
    check(r.at(125, 100) == Color::Blue && r.at(120, 107) == Color::Blue,
          "text, bg Blue: spacing column/row filled");
    check(r.at(126, 100) == Color::Black && r.at(120, 108) == Color::Black,
          "text, bg Blue: nothing beyond the cell");

    // Text with bg None over a filled box keeps the box color around the glyph.
    r.engine.beginScene();
    r.engine.box({{100, 100}, {20, 20}, Color::None, Color::Green});
    r.engine.text({{101, 101}, 1, "A", Color::White, Color::None});
    r.engine.endScene();
    expectGlyph(r, kRowsA, 101, 101, 1, Color::White, Color::Green, "text over green box");
}

// Expected interior row of the 102-wide bar at (10,10): green up to the percent, then
// dark gray; marks at percent 20 and 50 are white one pixel right of the position.
void checkBar(int percent, bool marks) {
    Rig r;
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    Bar2d b{{{10, 10}, {102, 12}, Color::White, Color::None},
            static_cast<uint8_t>(percent),
            Color::Green,
            Color::DarkGray,
            {static_cast<uint8_t>(marks ? 20 : 0), static_cast<uint8_t>(marks ? 50 : 0)},
            false};
    r.engine.bar(b);
    r.engine.endScene();
    const std::string tag = "bar " + std::to_string(percent) + "%" + (marks ? " marks" : "");
    for (int y : {11, 15, 20}) {
        bool ok = true;
        std::string bad;
        for (int x = 11; x < 111 && ok; ++x) {
            Color want = (x < 11 + percent) ? Color::Green : Color::DarkGray;
            if (marks && (x == 31 || x == 61)) want = Color::White;
            if (r.at(x, y) != want) {
                ok = false;
                bad = coord(x, y) + " is " + std::to_string(static_cast<int>(r.at(x, y))) +
                      ", expected " + std::to_string(static_cast<int>(want));
            }
        }
        check(ok, tag + ": interior row y=" + std::to_string(y) + " " + bad);
    }
    expectRect(r, 10, 10, 102, 1, Color::White, tag + ": top border");
    expectRect(r, 10, 21, 102, 1, Color::White, tag + ": bottom border");
    expectRect(r, 10, 10, 1, 12, Color::White, tag + ": left border");
    expectRect(r, 111, 10, 1, 12, Color::White, tag + ": right border");
    check(r.at(9, 15) == Color::Black && r.at(112, 15) == Color::Black &&
              r.at(50, 9) == Color::Black && r.at(50, 22) == Color::Black,
          tag + ": nothing outside");
}

void bars() {
    for (int p : {0, 19, 20, 50, 100}) {
        checkBar(p, false);
        checkBar(p, true);
    }

    // Rounding to whole pixels: interior 51 px wide.
    {
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.bar({{{0, 0}, {53, 6}, Color::White, Color::None}, 50, Color::Green,
                      Color::Red, {0, 0}, false});
        r.engine.bar({{{0, 10}, {53, 6}, Color::White, Color::None}, 33, Color::Green,
                      Color::Red, {0, 0}, false});
        r.engine.bar({{{0, 20}, {53, 6}, Color::White, Color::None}, 200, Color::Green,
                      Color::Red, {0, 0}, false});
        r.engine.endScene();
        expectRect(r, 1, 1, 26, 4, Color::Green, "50% of 51 px = 26 px (rounded up)");
        check(r.at(27, 2) == Color::Red, "50% of 51 px: pixel 27 is empty");
        expectRect(r, 1, 11, 17, 4, Color::Green, "33% of 51 px = 17 px");
        check(r.at(18, 12) == Color::Red, "33% of 51 px: pixel 18 is empty");
        expectRect(r, 1, 21, 51, 4, Color::Green, "percent 200 is clamped to 100");
    }

    // Without a border the bar fills its whole box; showValue draws "50%" centered.
    {
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        // Both bar colors green, so the text background is the same everywhere.
        r.engine.bar({{{10, 10}, {102, 12}, Color::White, Color::None}, 50, Color::Green,
                      Color::Green, {0, 0}, true});
        r.engine.endScene();
        // "50%" is 3 cells (17 px visible) -> x = 10 + (102 - 17) / 2 = 52, y = 10 + (12 - 7) / 2 = 12.
        expectGlyph(r, gfx::glyphRows('5'), 52, 12, 1, Color::White, Color::Green, "value digit 5");
        expectGlyph(r, gfx::glyphRows('0'), 58, 12, 1, Color::White, Color::Green, "value digit 0");
        expectGlyph(r, gfx::glyphRows('%'), 64, 12, 1, Color::White, Color::Green, "value percent sign");
    }
    {
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.bar({{{0, 0}, {100, 10}, Color::None, Color::None}, 100, Color::Green,
                      Color::Red, {0, 0}, false});
        r.engine.endScene();
        expectRect(r, 0, 0, 100, 10, Color::Green, "bar without border fills the whole box");
    }
    {
        // Value text is "50%" for 50 and "100%" for 100.
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.bar({{{0, 0}, {102, 12}, Color::White, Color::None}, 100, Color::Green,
                      Color::Red, {0, 0}, true});
        r.engine.endScene();
        // 4 cells = 23 px visible -> x = (102 - 23) / 2 = 39
        expectGlyph(r, gfx::glyphRows('1'), 39, 2, 1, Color::White, Color::Green, "100% first digit");
        expectGlyph(r, gfx::glyphRows('%'), 39 + 18, 2, 1, Color::White, Color::Green, "100% sign");
    }
}

void umlaut() {
    Rig r;
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.text({{10, 10}, 1, "\xC3\xA4", Color::White, Color::None});            // a-umlaut
    r.engine.text({{50, 50}, 2, "\xC3\xA4", Color::Yellow, Color::None});           // scale 2
    r.engine.text({{100, 10}, 1, "\xC3\x84\xC3\x9F", Color::White, Color::None});   // A-umlaut, sharp s
    r.engine.text({{100, 30}, 1, "a\xC3\xA4", Color::White, Color::None});
    r.engine.text({{100, 50}, 1, "\xE2\x82\xAC" "A", Color::White, Color::None});    // euro sign -> '?'
    r.engine.text({{100, 70}, 1, "\x80" "A", Color::White, Color::None});           // stray byte -> '?'
    r.engine.text({{100, 90}, 1, "\xC3", Color::White, Color::None});               // truncated -> '?'
    r.engine.endScene();
    expectGlyph(r, kRowsaUml, 10, 10, 1, Color::White, Color::Black, "a-umlaut size 1");
    expectGlyph(r, kRowsaUml, 50, 50, 2, Color::Yellow, Color::Black, "a-umlaut size 2");
    expectGlyph(r, kRowsAUml, 100, 10, 1, Color::White, Color::Black, "A-umlaut");
    expectGlyph(r, kRowsSharpS, 106, 10, 1, Color::White, Color::Black, "sharp s follows after 6 px");
    expectGlyph(r, gfx::glyphRows('a'), 100, 30, 1, Color::White, Color::Black, "plain a");
    expectGlyph(r, kRowsaUml, 106, 30, 1, Color::White, Color::Black, "a-umlaut after a");
    expectGlyph(r, gfx::glyphRows('?'), 100, 50, 1, Color::White, Color::Black, "unknown code point shows '?'");
    expectGlyph(r, kRowsA, 106, 50, 1, Color::White, Color::Black, "...and is one glyph wide (A follows)");
    expectGlyph(r, gfx::glyphRows('?'), 100, 70, 1, Color::White, Color::Black, "stray continuation byte shows '?'");
    expectGlyph(r, kRowsA, 106, 70, 1, Color::White, Color::Black, "A after the stray byte");
    expectGlyph(r, gfx::glyphRows('?'), 100, 90, 1, Color::White, Color::Black, "truncated sequence shows '?'");
}

void placeholder() {
    {
        // Static sprite: white frame, dark gray fill, name wrapped onto lines of 4 characters
        // (32 px box), the '_' that does not fit is left out, no phase number.
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.sprite({{20, 20}, SpriteId::ICON_HUNGER});          // 32 x 32
        r.engine.sprite({{0, 80}, SpriteId::ROOM_LAMP_ON});          // 32 x 64
        r.engine.endScene();
        check(r.at(20, 20) == Color::White && r.at(51, 51) == Color::White, "frame corners (white)");
        check(r.at(52, 20) == Color::Black && r.at(20, 52) == Color::Black, "nothing beyond 32 x 32");
        check(r.at(30, 45) == Color::DarkGray, "fill is dark gray");
        expectGlyph(r, gfx::glyphRows('I'), 22, 22, 1, Color::White, Color::DarkGray, "line 1 'ICON': I");
        expectGlyph(r, gfx::glyphRows('C'), 28, 22, 1, Color::White, Color::DarkGray, "line 1: C");
        expectGlyph(r, gfx::glyphRows('N'), 40, 22, 1, Color::White, Color::DarkGray, "line 1: N (4th character)");
        expectRect(r, 46, 22, 5, 8, Color::DarkGray, "line 1: the '_' that does not fit is not drawn");
        expectGlyph(r, kRowsH, 22, 30, 1, Color::White, Color::DarkGray, "line 2 'HUNG': H");
        expectGlyph(r, gfx::glyphRows('G'), 40, 30, 1, Color::White, Color::DarkGray, "line 2: G (4th character)");
        expectGlyph(r, gfx::glyphRows('E'), 22, 38, 1, Color::White, Color::DarkGray, "line 3 'ER': E");
        expectGlyph(r, gfx::glyphRows('R'), 28, 38, 1, Color::White, Color::DarkGray, "line 3: R");
        expectRect(r, 22, 46, 28, 4, Color::DarkGray, "no fourth line (box height allows 3)");
        // Static sprites show no phase number.
        expectRect(r, 12, 118, 18, 24, Color::DarkGray, "static sprite: no phase number area");
    }
    {
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.anim({{100, 100}, SpriteId::CAT_BABY_SLEEPING});    // 96 x 96, 2 phases, 2 fps
        r.engine.endScene();
        check(r.at(100, 100) == Color::Yellow && r.at(195, 195) == Color::Yellow,
              "animation frame in phase 1 is yellow");
        // 15 characters per line: "CAT_BABY_" (9) and "SLEEPING" (8) do not fit together.
        expectGlyph(r, gfx::glyphRows('C'), 102, 102, 1, Color::White, Color::DarkGray, "line 1 'CAT_BABY_': C");
        expectGlyph(r, gfx::glyphRows('B'), 126, 102, 1, Color::White, Color::DarkGray, "line 1: B of BABY");
        expectGlyph(r, gfx::glyphRows('_'), 150, 102, 1, Color::White, Color::DarkGray, "line 1 keeps the closing '_'");
        expectGlyph(r, gfx::glyphRows('S'), 102, 110, 1, Color::White, Color::DarkGray, "line 2 'SLEEPING': S");
        expectGlyph(r, gfx::glyphRows('G'), 144, 110, 1, Color::White, Color::DarkGray, "line 2: last letter G");
        expectRect(r, 102, 118, 60, 8, Color::DarkGray, "no third line");
        // Phase number: size 3, bottom right, 2 px from the box edge: x = 100+96-2-18, y = 100+96-2-24.
        expectGlyph(r, kRowsOne, 176, 170, 3, Color::White, Color::DarkGray, "phase number 1 (size 3)");

        r.engine.renderFull(500000);  // 0.5 s: phase 2
        check(r.at(100, 100) == Color::Orange, "phase 2 frame is orange");
        expectGlyph(r, gfx::glyphRows('2'), 176, 170, 3, Color::White, Color::DarkGray, "phase number 2");
    }
    {
        // Three phases at 2 fps: 1.0 s is the third phase, 1.5 s wraps to the first.
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.anim({{0, 0}, SpriteId::CAT_BABY_EVOLVING});
        r.engine.endScene();
        r.engine.renderFull(1000000);
        expectGlyph(r, gfx::glyphRows('3'), 76, 70, 3, Color::White, Color::DarkGray, "3-phase: number 3 at 1.0 s");
        check(r.at(0, 0) == Color::LightBlue, "3-phase: frame light blue");
        r.engine.renderFull(1500000);
        expectGlyph(r, kRowsOne, 76, 70, 3, Color::White, Color::DarkGray, "3-phase: wraps to 1 at 1.5 s");
    }
    {
        // Small animations (height < 64): phase number in size 1, bottom right; the name wraps
        // at '_' and stays clear of the number.
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.anim({{20, 20}, SpriteId::ROOM_POO_FRESH});   // 40 x 40
        r.engine.anim({{100, 20}, SpriteId::ROOM_STINK});      // 40 x 24
        r.engine.endScene();
        // ROOM_POO_FRESH: lines "ROOM_", "POO_", "FRESH" at y = 22, 30, 38.
        expectGlyph(r, gfx::glyphRows('R'), 22, 22, 1, Color::White, Color::DarkGray, "POO line 1 'ROOM_': R");
        expectGlyph(r, gfx::glyphRows('_'), 46, 22, 1, Color::White, Color::DarkGray, "POO line 1 keeps '_'");
        expectGlyph(r, gfx::glyphRows('P'), 22, 30, 1, Color::White, Color::DarkGray, "POO line 2 'POO_': P");
        expectGlyph(r, gfx::glyphRows('F'), 22, 38, 1, Color::White, Color::DarkGray, "POO line 3 'FRESH': F");
        expectGlyph(r, gfx::glyphRows('H'), 46, 38, 1, Color::White, Color::DarkGray, "POO line 3: H (name complete)");
        // Number: right edge 2 px inside the frame: x = 20+40-2-6, y = 20+40-2-8.
        expectGlyph(r, kRowsOne, 52, 50, 1, Color::White, Color::DarkGray, "POO phase number 1 (size 1)");
        check(r.at(20, 20) == Color::Yellow && r.at(59, 59) == Color::Yellow, "POO frame yellow");
        // ROOM_STINK: lines "ROOM_" and "STINK"; the second line ends before the number.
        expectGlyph(r, gfx::glyphRows('R'), 102, 22, 1, Color::White, Color::DarkGray, "STINK line 1: R");
        expectGlyph(r, gfx::glyphRows('S'), 102, 30, 1, Color::White, Color::DarkGray, "STINK line 2: S");
        expectGlyph(r, gfx::glyphRows('K'), 126, 30, 1, Color::White, Color::DarkGray, "STINK line 2: K (name complete)");
        expectGlyph(r, kRowsOne, 132, 34, 1, Color::White, Color::DarkGray, "STINK phase number 1");
    }
}

// Splits the label into lines and joins them with '|' for comparison.
std::string wrapped(const char* text, int chars, int narrow, size_t firstNarrow, size_t maxLines) {
    gfx::LabelLine lines[16];
    const size_t n = gfx::wrapLabel(text, std::strlen(text), chars, narrow, firstNarrow, lines,
                                    maxLines < 16 ? maxLines : 16);
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        if (i) out += '|';
        out.append(text + lines[i].start, lines[i].len);
    }
    return out;
}

void wrapLabelCases() {
    check(wrapped("ROOM_POO_FRESH", 6, 6, 99, 8) == "ROOM_|POO_|FRESH", "pieces at '_' packed per line");
    check(wrapped("CAT_BABY_SLEEPING", 15, 15, 99, 8) == "CAT_BABY_|SLEEPING", "whole pieces that fit share a line");
    check(wrapped("A_B_C", 5, 5, 99, 8) == "A_B_C", "everything fits: one line");
    check(wrapped("ICON_HUNGER", 4, 4, 99, 8) == "ICON|HUNG|ER", "'_' that does not fit is left out, long piece split hard");
    check(wrapped("ICON_HUNGER", 5, 5, 99, 8) == "ICON_|HUNGE|R", "'_' that fits stays");
    check(wrapped("ABCDEFGHIJ", 4, 4, 99, 8) == "ABCD|EFGH|IJ", "no '_': hard split at the width");
    check(wrapped("ROOM_POO_FRESH", 6, 6, 99, 2) == "ROOM_|POO_", "at most maxLines lines");
    check(wrapped("ROOM_POO_FRESH", 6, 3, 2, 8) == "ROOM_|POO_|FRE|SH", "narrow lines from index 2 on");
    check(wrapped("ROOM_POO_FRESH", 6, 0, 2, 8) == "ROOM_|POO_", "no room on a narrow line: the rest is dropped");
    check(wrapped("ROOM_POO_FRESH", 0, 0, 99, 8).empty(), "capacity 0: no lines");
    check(wrapped("", 6, 6, 99, 8).empty(), "empty text: no lines");
    check(wrapped("ROOM_POO_FRESH", 6, 6, 99, 0).empty(), "maxLines 0: no lines");
}

void stripBoundary() {
    Rig r;
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.box({{5, 15}, {20, 12}, Color::Red, Color::Green});  // rows 15..26, strip edge at 20
    r.engine.text({{100, 16}, 2, "H", Color::White, Color::None});  // rows 16..29
    r.engine.endScene();

    bool ok = true;
    std::string bad;
    for (int y = 0; y < gfx::kScreenH && ok; ++y)
        for (int x = 0; x < 100 && ok; ++x) {
            Color want = Color::Black;
            if (x >= 5 && x < 25 && y >= 15 && y < 27) {
                const bool edge = (x == 5 || x == 24 || y == 15 || y == 26);
                want = edge ? Color::Red : Color::Green;
            }
            if (r.at(x, y) != want) {
                ok = false;
                bad = coord(x, y) + " is " + std::to_string(static_cast<int>(r.at(x, y))) +
                      ", expected " + std::to_string(static_cast<int>(want));
            }
        }
    check(ok, "box across the strip edge (rows 15..26): every pixel as expected " + bad);
    expectGlyph(r, kRowsH, 100, 16, 2, Color::White, Color::Black, "scaled glyph across the strip edge");

    check(r.sink.errors() == 0, "sink received consistent windows and counts");
    check(r.sink.coveredExactlyOnce(), "every pixel was written exactly once");
    const auto& w = r.sink.windows();
    check(w.size() == 12, "12 strips for 240 rows");
    bool windowsOk = w.size() == 12;
    for (size_t i = 0; i < w.size() && windowsOk; ++i)
        windowsOk = w[i].x == 0 && w[i].y == static_cast<int>(i) * 20 && w[i].w == 280 && w[i].h == 20;
    check(windowsOk, "windows are full-width strips of 20 rows from y = 0, 20, ... 220");
}

void animationPhase() {
    // CAT_BABY_IDLE: 96 x 96, 2 phases, 2 fps; the phase number sits at x = 96-2-18 = 76,
    // y = 96-2-24 = 70 (clear of the name lines at the top left).
    Rig r;
    r.engine.clear(Color::Black);
    r.engine.beginScene();
    r.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
    r.engine.endScene();
    auto digit = [&](uint64_t us, const uint8_t* rows, const std::string& what) {
        r.engine.renderFull(us);
        expectGlyph(r, rows, 76, 70, 3, Color::White, Color::DarkGray, what);
    };
    digit(0, kRowsOne, "t = 0: phase 1");
    digit(499999, kRowsOne, "t = 0.4999 s: still phase 1");
    digit(500000, gfx::glyphRows('2'), "t = 0.5 s: phase 2");
    digit(1000000, kRowsOne, "t = 1.0 s: back to phase 1");
    digit(1500000, gfx::glyphRows('2'), "t = 1.5 s: phase 2");

    // The start of the phases is the end of the scene definition (time source at that moment).
    g_nowUs = 5000000;
    r.engine.beginScene();
    r.engine.anim({{0, 0}, SpriteId::CAT_BABY_IDLE});
    r.engine.endScene();
    check(r.engine.sceneStartUs() == 5000000, "scene start = time at endScene()");
    digit(5000000, kRowsOne, "start 5 s, t = 5.0 s: phase 1");
    digit(5500000, gfx::glyphRows('2'), "start 5 s, t = 5.5 s: phase 2");
    digit(1000000, kRowsOne, "time before the scene start counts as phase 1");
}

void sceneLimits() {
    {
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        for (int i = 0; i < 129; ++i)
            r.engine.box({{static_cast<int16_t>(i), 0}, {1, 1}, Color::None, Color::Red});
        r.engine.endScene();
        check(r.engine.scene().count() == 128, "129th element is dropped (128 stored)");
        check(r.engine.sceneErrors() == 1, "one error counted for the dropped element");
        check(r.at(127, 0) == Color::Red, "element 128 is drawn");
        check(r.at(128, 0) == Color::Black, "element 129 is not drawn");
        r.engine.beginScene();
        check(r.engine.sceneErrors() == 0, "a new scene starts with 0 errors");
        check(r.engine.totalErrors() == 1, "total error count keeps the old error");
    }
    {
        // Text arena of 1024 bytes: ten 100-character texts fit, the 11th is cut to 24 bytes.
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        const std::string hundred(100, 'A');
        for (int i = 0; i < 10; ++i)
            r.engine.text({{0, static_cast<int16_t>(i * 8)}, 1, hundred.c_str(), Color::White, Color::None});
        check(r.engine.sceneErrors() == 0 && r.engine.scene().textBytesUsed() == 1000, "10 texts fit (1000 bytes)");
        r.engine.text({{0, 100}, 1, hundred.c_str(), Color::White, Color::None});
        check(r.engine.scene().textBytesUsed() == 1024, "11th text is cut at the arena end");
        check(r.engine.sceneErrors() == 1, "cut text counts one error");
        r.engine.text({{0, 120}, 1, "x", Color::White, Color::None});
        check(r.engine.sceneErrors() == 2, "text with no room counts another error");
        check(r.engine.scene().count() == 12, "elements of cut texts are still stored");
        r.engine.endScene();
        // The 11th text shows its first 24 characters (24 * 6 = 144 px), nothing more.
        expectGlyph(r, kRowsA, 23 * 6, 100, 1, Color::White, Color::Black, "11th text: 24th character");
        check(r.at(24 * 6, 100 + 3) == Color::Black, "11th text: 25th character not drawn");
        check(r.at(0, 120 + 3) == Color::Black, "text without room draws nothing");
    }
    {
        // Text is copied: changing the caller's buffer afterwards has no effect.
        Rig r;
        char buf[4] = "A";
        r.engine.clear(Color::Black);
        r.engine.beginScene();
        r.engine.text({{0, 0}, 1, buf, Color::White, Color::None});
        buf[0] = 'H';
        r.engine.endScene();
        expectGlyph(r, kRowsA, 0, 0, 1, Color::White, Color::Black, "text copied at the call");
    }
    {
        // Drawing outside beginScene()/endScene() is ignored and counted.
        Rig r;
        r.engine.clear(Color::Black);
        r.engine.box({{0, 0}, {10, 10}, Color::None, Color::Red});
        check(r.engine.scene().count() == 0 && r.engine.sceneErrors() == 1, "box outside a scene is rejected");
    }
}

void palette() {
    check(gfx::paletteSwapped(Color::White) == 0xFFFF, "white = 0xFFFF");
    check(gfx::paletteSwapped(Color::Black) == 0x0000, "black = 0x0000");
    // Red (230, 57, 70): r5 = 28, g6 = 14, b5 = 8 -> RGB565 0xE1C8, swapped 0xC8E1.
    check(gfx::paletteRgb565(static_cast<uint8_t>(Color::Red)) == 0xE1C8, "red RGB565 = 0xE1C8");
    check(gfx::paletteSwapped(Color::Red) == 0xC8E1, "red swapped = 0xC8E1");
    {
        // In memory (little-endian host) the high byte of RGB565 comes first.
        const uint16_t v = gfx::paletteSwapped(Color::Red);
        uint8_t bytes[2];
        std::memcpy(bytes, &v, 2);
        check(bytes[0] == 0xE1 && bytes[1] == 0xC8, "bytes in memory: E1 C8 (high byte first)");
    }
    bool distinct = true;
    for (int i = 0; i < 16; ++i)
        for (int j = i + 1; j < 16; ++j)
            if (gfx::paletteSwapped(static_cast<uint8_t>(i)) == gfx::paletteSwapped(static_cast<uint8_t>(j)))
                distinct = false;
    check(distinct, "the 16 base colors are distinct");
    check(gfx::paletteSwapped(static_cast<uint8_t>(16)) == 0x1FF8, "reserved index 16 is magenta (swapped 0x1FF8)");
    check(gfx::paletteSwapped(static_cast<uint8_t>(254)) == 0x1FF8, "reserved index 254 is magenta");
    check(gfx::paletteSwapped(Color::None) == 0, "None maps to 0");

    // Through the whole pipeline: a red box arrives in the sink as the swapped value.
    Rig r;
    r.engine.clear(Color::Blue);
    r.engine.beginScene();
    r.engine.box({{10, 10}, {5, 5}, Color::None, Color::Red});
    r.engine.endScene();
    check(r.sink.raw(12, 12) == 0xC8E1, "sink pixel of a red box = 0xC8E1");
    check(r.sink.raw(0, 0) == gfx::paletteSwapped(Color::Blue), "background pixel = swapped blue");
    uint8_t cr = 0, cg = 0, cb = 0;
    r.sink.rgb(12, 12, cr, cg, cb);
    check(cr == 0xE7 && cg == 0x38 && cb == 0x42, "RGB888 round trip of red (231, 56, 66)");
    r.engine.clear(Color::None);  // None background falls back to black
    r.engine.beginScene();
    r.engine.endScene();
    check(r.at(0, 0) == Color::Black, "background None = black");
}

void spriteTable() {
    check(gfx::kSpriteCount == 307, "307 sprite entries");
    bool ok = true;
    for (uint16_t i = 0; i < gfx::kSpriteCount; ++i) {
        const gfx::SpriteInfo& s = gfx::spriteInfo(static_cast<SpriteId>(i));
        if (!s.name || !s.name[0] || s.width == 0 || s.height == 0 || s.phases < 1 || s.fps < 1)
            ok = false;
        for (uint16_t j = i + 1; j < gfx::kSpriteCount && ok; ++j)
            if (std::strcmp(s.name, gfx::spriteInfo(static_cast<SpriteId>(j)).name) == 0) ok = false;
    }
    check(ok, "all entries have a unique name, size, phases >= 1, fps >= 1");

    auto is = [](SpriteId id, const char* name, int w, int h, int phases) {
        const gfx::SpriteInfo& s = gfx::spriteInfo(id);
        return std::strcmp(s.name, name) == 0 && s.width == w && s.height == h && s.phases == phases;
    };
    check(is(SpriteId::CAT_BABY_IDLE, "CAT_BABY_IDLE", 96, 96, 2), "CAT_BABY_IDLE");
    check(is(SpriteId::DOG_SENIOR_DEAD, "DOG_SENIOR_DEAD", 96, 96, 1), "DOG_SENIOR_DEAD static");
    check(is(SpriteId::OWL_ADULT_EVOLVING, "OWL_ADULT_EVOLVING", 96, 96, 3), "OWL_ADULT_EVOLVING 3 phases");
    check(is(SpriteId::OWL_TEEN_FALLING_ASLEEP, "OWL_TEEN_FALLING_ASLEEP", 96, 96, 2), "OWL_TEEN_FALLING_ASLEEP");
    check(is(SpriteId::CAT_CHILD_SLEEPING, "CAT_CHILD_SLEEPING", 96, 96, 2), "CAT_CHILD_SLEEPING");
    check(is(SpriteId::EGG_CAT_SELECT, "EGG_CAT_SELECT", 96, 96, 1), "EGG_CAT_SELECT static");
    check(is(SpriteId::EGG_DOG_HATCHING, "EGG_DOG_HATCHING", 96, 96, 3), "EGG_DOG_HATCHING");
    check(is(SpriteId::ANGEL_OWL_FLYING, "ANGEL_OWL_FLYING", 96, 96, 3), "ANGEL_OWL_FLYING");
    check(is(SpriteId::ANGEL_CAT_FLOATING, "ANGEL_CAT_FLOATING", 96, 96, 2), "ANGEL_CAT_FLOATING");
    check(is(SpriteId::ROOM_BACKGROUND, "ROOM_BACKGROUND", 280, 240, 1), "ROOM_BACKGROUND");
    check(is(SpriteId::ROOM_WINDOW_SUN, "ROOM_WINDOW_SUN", 64, 64, 1), "ROOM_WINDOW_SUN");
    check(is(SpriteId::ROOM_STAR, "ROOM_STAR", 8, 8, 1), "ROOM_STAR");
    check(is(SpriteId::ROOM_LAMP_ON, "ROOM_LAMP_ON", 32, 64, 1), "ROOM_LAMP_ON");
    check(is(SpriteId::ROOM_DOOR_NOTE, "ROOM_DOOR_NOTE", 48, 96, 1), "ROOM_DOOR_NOTE");
    check(is(SpriteId::ROOM_POO_FRESH, "ROOM_POO_FRESH", 40, 40, 2), "ROOM_POO_FRESH");
    check(is(SpriteId::ROOM_STINK, "ROOM_STINK", 40, 24, 2), "ROOM_STINK");
    check(is(SpriteId::ROOM_FLIES, "ROOM_FLIES", 40, 24, 2), "ROOM_FLIES");
    check(is(SpriteId::ICON_ZZZ, "ICON_ZZZ", 32, 32, 2), "ICON_ZZZ");
    check(is(SpriteId::ICON_SICK, "ICON_SICK", 32, 32, 1), "ICON_SICK");
    check(is(SpriteId::MENU_BACK, "MENU_BACK", 48, 48, 1), "MENU_BACK");
    check(is(SpriteId::MENU_LOCK_DOT, "MENU_LOCK_DOT", 16, 16, 1), "MENU_LOCK_DOT 16 x 16");
    check(is(SpriteId::SCREEN_START, "SCREEN_START", 280, 240, 1), "SCREEN_START");
    check(std::strcmp(gfx::spriteInfo(static_cast<SpriteId>(60000)).name, "?") == 0, "invalid id gives the '?' entry");
}

void demoList() {
    const char* const kExpected[] = {"testpattern", "status", "room", "gallery"};
    check(ui::sceneCount() == 4, "four demo scenes");
    for (size_t i = 0; i < 4 && i < ui::sceneCount(); ++i)
        check(std::strcmp(ui::sceneName(i), kExpected[i]) == 0, std::string("scene ") + std::to_string(i) + " is " + kExpected[i]);
    check(ui::sceneName(ui::sceneCount()) == nullptr, "name beyond the list is null");
    check(ui::sceneStepMs("testpattern") == 0 && ui::sceneStepMs("room") == 0, "static scenes have no step");
    check(ui::sceneStepMs("status") == 1000, "status steps every second");
    check(ui::sceneStepMs("gallery") == 2000, "gallery steps every 2 s");
    check(ui::sceneStepMs("nope") == 0 && ui::sceneStepMs(nullptr) == 0, "unknown scene: no step");

    Rig r;
    check(!ui::buildScene("nope", r.engine), "unknown scene name is rejected");
    check(!ui::buildScene(nullptr, r.engine), "null scene name is rejected");
    check(r.engine.scene().count() == 0, "...and leaves the engine untouched");

    // Every scene (and a few steps of the stepped ones): builds without errors, covers the
    // screen exactly once and uses only the base colors.
    for (size_t i = 0; i < ui::sceneCount(); ++i) {
        for (uint32_t step : {0u, 1u, 7u, 1000u}) {
            const std::string what = std::string(ui::sceneName(i)) + " step " + std::to_string(step);
            r.sink.reset();
            check(ui::buildScene(ui::sceneName(i), r.engine, step), what + " builds");
            check(r.engine.sceneErrors() == 0, what + ": no scene errors");
            check(r.sink.coveredExactlyOnce() && r.sink.errors() == 0, what + ": screen written once");
            bool unknown = false;
            for (int y = 0; y < gfx::kScreenH && !unknown; ++y)
                for (int x = 0; x < gfx::kScreenW; ++x)
                    if (r.at(x, y) == fw::kUnknownColor) {
                        unknown = true;
                        break;
                    }
            check(!unknown, what + ": only base colors");
        }
    }
}

void demoTestpattern() {
    Rig r;
    check(ui::buildScene("testpattern", r.engine), "testpattern builds");
    // Swatch i: 62 x 40 at x = 10 + 66 * (i % 4), y = 34 + 44 * (i / 4); probe its bottom right inside.
    for (int i = 0; i < 16; ++i) {
        const int x = 10 + 66 * (i % 4), y = 34 + 44 * (i / 4);
        check(r.at(x + 58, y + 36) == static_cast<Color>(i), "swatch " + std::to_string(i) + " has base color " + std::to_string(i));
    }
    check(r.at(140, 0) == Color::White && r.at(0, 120) == Color::White && r.at(279, 120) == Color::White &&
              r.at(140, 239) == Color::White,
          "screen frame (white) at the four edges");
    check(r.at(140, 8) == Color::Yellow && r.at(8, 120) == Color::Yellow && r.at(271, 120) == Color::Yellow &&
              r.at(140, 231) == Color::Yellow,
          "safe-area frame (yellow) 8 px inside");
    check(r.at(140, 1) == Color::Black, "background between the frames");
    // Index text "5" of swatch 5 (DarkRed): size 2, white, 4 px right and 5 px below the corner.
    expectGlyph(r, gfx::glyphRows('5'), 10 + 66 + 4, 34 + 44 + 5, 2, Color::White, Color::DarkRed, "swatch 5: index text");
    // Info line "280x240 corner R26" (18 characters, centered, y = 214), light gray.
    expectGlyph(r, gfx::glyphRows('2'), (280 - 18 * 6) / 2, 214, 1, Color::LightGray, Color::Black, "info line starts with '2'");
}

void demoStatus() {
    // Values: triangle wave, 0 at the start of the period, 100 at half of it.
    check(ui::statusValue(0, 0) == 0 && ui::statusValue(0, 15) == 100 && ui::statusValue(0, 30) == 0, "Hunger: 0 .. 100 .. 0 in 30 steps");
    check(ui::statusValue(1, 0) == 50, "Durst starts at 50");
    check(ui::statusValue(2, 0) == 86 && ui::statusValue(3, 0) == 38 && ui::statusValue(4, 0) == 85, "start values of Energie, Laune, Hygiene");
    check(ui::statusValue(ui::kStatusBars, 0) == 0, "index out of range gives 0");
    bool inRange = true, moves = false;
    for (size_t b = 0; b < ui::kStatusBars; ++b) {
        for (uint32_t s = 0; s < 400; ++s) {
            if (ui::statusValue(b, s) > 100) inRange = false;
            const uint32_t d = ui::statusValue(b, s + 1) > ui::statusValue(b, s) ? ui::statusValue(b, s + 1) - ui::statusValue(b, s)
                                                                                 : ui::statusValue(b, s) - ui::statusValue(b, s + 1);
            if (d > 10) inRange = false;  // slow: at most 10 % per step
            if (ui::statusValue(b, s) != ui::statusValue(b, 0)) moves = true;
        }
    }
    check(inRange, "values stay within 0..100 and change by at most 10 per step");
    check(moves, "values change over time");

    Rig r;
    check(ui::buildScene("status", r.engine, 0), "status builds");
    // Bars: x 190..271, 20 high, pitch 30 from y = 52 (Hunger y 52, Durst y 82).
    check(r.at(192, 53) == Color::DarkGray, "step 0: Hunger bar (0 %) is empty");
    check(r.at(192, 83) == Color::LightBlue, "step 0: Durst bar (50 %) is filled at the left");
    check(r.at(268, 83) == Color::DarkGray, "step 0: Durst bar is empty at the right");
    check(r.at(60, 74) == Color::Yellow, "idle pet frame (animation, phase 1) in the left column");
    check(r.at(60, 74) != Color::Black && r.at(139, 120) == Color::Black, "pet left, gap before the labels");
    expectGlyph(r, gfx::glyphRows('H'), 140, 52 + (20 - 7) / 2, 1, Color::White, Color::Black, "Hunger label left of its bar");
    check(ui::buildScene("status", r.engine, 15), "status builds at step 15");
    check(r.at(192, 53) == Color::Orange, "step 15: Hunger bar (100 %) is full");
}

void demoRoom() {
    Rig r;
    check(ui::buildScene("room", r.engine), "scene 'room' builds");
    check(r.engine.scene().count() == 5, "room has 5 elements (window, lamp, cat, poo, poo)");
    // Draw order and positions (margin 8): window 64x64 at x 50 (y 88), lamp 32x64 at (124,0),
    // sleeping cat 96x96 at the right middle (176,72), poo 40x40 at the bottom left: the first
    // at (52,192) right next to the second at (8,192).
    struct Want {
        gfx::Op op;
        SpriteId id;
        int x, y;
    };
    const Want want[] = {{gfx::Op::Sprite, SpriteId::ROOM_WINDOW_SUN, 50, 88},
                         {gfx::Op::Sprite, SpriteId::ROOM_LAMP_ON, 124, 0},
                         {gfx::Op::Anim, SpriteId::CAT_BABY_SLEEPING, 176, 72},
                         {gfx::Op::Anim, SpriteId::ROOM_POO_FRESH, 52, 192},
                         {gfx::Op::Anim, SpriteId::ROOM_POO_FRESH, 8, 192}};
    for (size_t i = 0; i < 5; ++i) {
        const gfx::Element& el = r.engine.scene().element(i);
        check(el.op == want[i].op && el.sprite.sprite == want[i].id && el.sprite.pos.x == want[i].x &&
                  el.sprite.pos.y == want[i].y,
              "room element " + std::to_string(i) + ": order and position");
    }
    check(r.at(124, 0) == Color::White && r.at(155, 63) == Color::White, "lamp frame (static: white) at (124,0)");
    check(r.at(124, 30) == Color::White, "lamp left frame");
    check(r.at(176, 72) == Color::Yellow && r.at(271, 167) == Color::Yellow, "cat frame (phase 1) at (176,72), 96 x 96");
    check(r.at(50, 88) == Color::White && r.at(113, 151) == Color::White,
          "window (50,88) is not covered: the cat is clear of it");
    check(r.at(52, 192) == Color::Yellow && r.at(91, 231) == Color::Yellow, "poo 1 frame (40 x 40) at (52,192)");
    check(r.at(8, 192) == Color::Yellow && r.at(47, 231) == Color::Yellow, "poo 2 frame (40 x 40) at (8,192)");
    check(r.at(82, 228) == Color::DarkGray && r.at(38, 228) == Color::DarkGray, "poo fill");
    // No overlaps: the poo boxes lie side by side (gap 4) and every pixel of both is visible
    // (clear of the rounded corners).
    bool pooVisible = true;
    for (int y = 192; y < 232; ++y)
        for (int x = 8; x < 92; ++x)
            if ((x < 48 || x >= 52) && !gfx::isVisible(x, y)) pooVisible = false;
    check(pooVisible, "every pixel of both poo boxes is visible (clear of the rounded corners)");
    check(r.sink.coveredExactlyOnce(), "full screen written once");
    r.engine.renderFull(500000);
    check(r.at(52, 192) == Color::Orange && r.at(8, 192) == Color::Orange && r.at(176, 72) == Color::Orange,
          "0.5 s: all animations in phase 2");
}

void demoGallery() {
    const uint32_t pages = ui::galleryPageCount();
    check(pages > 1 && pages < 307, "gallery has several pages");

    // All pages in order show every sprite id exactly once, in table order, without overlaps.
    Rig r;
    uint32_t next = 0;
    bool order = true, overlap = false, errors = false, fits = true;
    for (uint32_t page = 0; page < pages; ++page) {
        ui::buildScene("gallery", r.engine, page);
        const gfx::Scene& scene = r.engine.scene();
        if (r.engine.sceneErrors() != 0) errors = true;
        for (size_t i = 0; i < scene.count(); ++i) {
            const gfx::Element& e = scene.element(i);
            if (e.op != gfx::Op::Sprite && e.op != gfx::Op::Anim) continue;
            if (static_cast<uint32_t>(e.sprite.sprite) != next++) order = false;
            const gfx::SpriteInfo& a = gfx::spriteInfo(e.sprite.sprite);
            if (e.sprite.pos.x < 0 || e.sprite.pos.y < 0 || e.sprite.pos.x + a.width > gfx::kScreenW ||
                e.sprite.pos.y + a.height > gfx::kScreenH)
                fits = false;
            for (size_t j = 0; j < i; ++j) {
                const gfx::Element& o = scene.element(j);
                if (o.op != gfx::Op::Sprite && o.op != gfx::Op::Anim) continue;
                const gfx::SpriteInfo& b = gfx::spriteInfo(o.sprite.sprite);
                if (e.sprite.pos.x < o.sprite.pos.x + b.width && o.sprite.pos.x < e.sprite.pos.x + a.width &&
                    e.sprite.pos.y < o.sprite.pos.y + b.height && o.sprite.pos.y < e.sprite.pos.y + a.height)
                    overlap = true;
            }
        }
    }
    check(order && next == gfx::kSpriteCount, "pages list all sprite ids once, in order");
    check(!overlap, "sprites on a page do not overlap");
    check(fits, "sprites stay on the screen");
    check(!errors, "no scene errors on any page");

    // Page 0: the first sprites side by side, 2 px apart; animations get the yellow phase frame.
    ui::buildScene("gallery", r.engine, 0);
    check(r.at(0, 0) == Color::Yellow && r.at(95, 0) == Color::Yellow, "page 0: CAT_BABY_IDLE at (0,0), 96 wide");
    check(r.at(96, 0) == Color::Black && r.at(98, 0) == Color::Yellow, "page 0: second sprite 2 px further right");
    expectGlyph(r, gfx::glyphRows('C'), 2, 2, 1, Color::White, Color::DarkGray, "page 0: name of the first sprite");
    // The step selects the page; it wraps around.
    ui::buildScene("gallery", r.engine, pages);
    check(r.engine.scene().element(0).sprite.sprite == SpriteId::CAT_BABY_IDLE, "step = page count wraps to page 0");
    ui::buildScene("gallery", r.engine, 1);
    check(r.engine.scene().element(0).sprite.sprite != SpriteId::CAT_BABY_IDLE, "step 1 shows another page");
    // Footer label "page 2/<n>" at the bottom, drawn on top of everything.
    expectGlyph(r, gfx::glyphRows('p'), 30, 231, 1, Color::LightGray, Color::Black, "footer starts with 'p' at (30,231)");
}

// gfx::isVisible: rounded corners, radius 26 (hand-computed expectations).
// Pixel centers against the circle around (26, 26): (x + 0.5 - 26)^2 + (y + 0.5 - 26)^2 <= 26^2.
// Row 0: (21.5 - 26)^2 + 25.5^2 = 670.5 <= 676 visible, x = 20: 680.5 > 676 invisible.
// A pixel center can never lie exactly on the circle (odd^2 + odd^2 = 2 mod 8, 4 r^2 = 0 mod 8),
// so the "<=" has no tie case; the nearest cases are the neighbours checked here.
void cornerVisibility() {
    check(gfx::kCornerRadius == 26, "test assumes radius 26");
    // Top-left corner.
    check(!gfx::isVisible(0, 0), "(0,0) hidden");
    check(!gfx::isVisible(20, 0) && gfx::isVisible(21, 0), "row 0: first visible pixel is x = 21");
    check(!gfx::isVisible(0, 20) && gfx::isVisible(0, 21), "column 0: first visible pixel is y = 21");
    check(!gfx::isVisible(7, 7) && gfx::isVisible(8, 8) && gfx::isVisible(8, 7) && gfx::isVisible(7, 8) &&
              !gfx::isVisible(7, 6),
          "diagonal: (7,7) and (7,6) hidden, (8,8), (8,7), (7,8) visible");
    check(gfx::isVisible(25, 25) && gfx::isVisible(26, 0) && gfx::isVisible(0, 26), "corner square borders visible");
    // The other three corners mirror it.
    const int W = gfx::kScreenW, H = gfx::kScreenH;
    check(!gfx::isVisible(W - 1, 0) && !gfx::isVisible(W - 21, 0) && gfx::isVisible(W - 22, 0), "top-right");
    check(!gfx::isVisible(0, H - 1) && !gfx::isVisible(0, H - 21) && gfx::isVisible(0, H - 22), "bottom-left");
    check(!gfx::isVisible(W - 1, H - 1) && !gfx::isVisible(W - 21, H - 1) && gfx::isVisible(W - 22, H - 1) &&
              !gfx::isVisible(W - 1, H - 21) && gfx::isVisible(W - 1, H - 22),
          "bottom-right");
    // Edges, center, outside the screen.
    check(gfx::isVisible(W / 2, 0) && gfx::isVisible(W / 2, H - 1) && gfx::isVisible(0, H / 2) &&
              gfx::isVisible(W - 1, H / 2) && gfx::isVisible(W / 2, H / 2),
          "edge middles and center visible");
    check(!gfx::isVisible(-1, 100) && !gfx::isVisible(100, -1) && !gfx::isVisible(W, 100) && !gfx::isVisible(100, H),
          "outside the screen hidden");
    // Whole screen against an independent floating point check (center distance from the corner circle center).
    long hidden = 0;
    bool same = true;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const double cx = x < 26 ? 26.0 : (x >= W - 26 ? W - 26.0 : x + 0.5);
            const double cy = y < 26 ? 26.0 : (y >= H - 26 ? H - 26.0 : y + 0.5);
            const double ddx = x + 0.5 - cx, ddy = y + 0.5 - cy;
            const bool expected = ddx * ddx + ddy * ddy <= 26.0 * 26.0;
            if (expected != gfx::isVisible(x, y)) same = false;
            if (!gfx::isVisible(x, y)) ++hidden;
        }
    check(same, "matches the floating point circle test on every pixel");
    check(hidden > 0 && hidden % 4 == 0, "hidden pixel count is a multiple of 4 (symmetric corners)");
}

}  // namespace

void gfxCases() {
    runCase("gfx rounded corner visibility (isVisible)", cornerVisibility);
    runCase("gfx draw order", drawOrder);
    runCase("gfx clipping at the four screen edges", clipping);
    runCase("gfx Box2d::fromCorners (exclusive corner)", fromCorners);
    runCase("gfx Color::None skips parts", colorNone);
    runCase("gfx bars: 0/19/20/50/100 %, marks, rounding, value", bars);
    runCase("gfx umlauts and unknown characters", umlaut);
    runCase("gfx placeholders: name lines, frame, phase number", placeholder);
    runCase("gfx label wrapping (wrapLabel)", wrapLabelCases);
    runCase("gfx strip boundary through box and text", stripBoundary);
    runCase("gfx animation phase over time", animationPhase);
    runCase("gfx scene limits (128 elements, 1 KB text)", sceneLimits);
    runCase("gfx palette and byte swap", palette);
    runCase("gfx sprite table", spriteTable);
    runCase("demo scene list and all scenes build", demoList);
    runCase("demo scene testpattern", demoTestpattern);
    runCase("demo scene status", demoStatus);
    runCase("demo scene room", demoRoom);
    runCase("demo scene gallery", demoGallery);
}

}  // namespace fwtest
