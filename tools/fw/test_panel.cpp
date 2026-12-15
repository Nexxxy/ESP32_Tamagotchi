// Tests of the panel geometry (src/hal/panel.h): rounded corners, panel::isVisible.
// Pixel centers against the circle around (26, 26): (x + 0.5 - 26)^2 + (y + 0.5 - 26)^2 <= 26^2.
// Row 0: (21.5 - 26)^2 + 25.5^2 = 670.5 <= 676 visible, x = 20: 680.5 > 676 invisible.
// A pixel center can never lie exactly on the circle (odd^2 + odd^2 = 2 mod 8, 4 r^2 = 0 mod 8),
// so the "<=" has no tie case; the nearest cases are the neighbours checked here.

#include "src/hal/panel.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

void cornerVisibility() {
    using panel::isVisible;
    check(panel::kCornerRadius == 26, "test assumes radius 26");
    // Top-left corner.
    check(!isVisible(0, 0), "(0,0) hidden");
    check(!isVisible(20, 0) && isVisible(21, 0), "row 0: first visible pixel is x = 21");
    check(!isVisible(0, 20) && isVisible(0, 21), "column 0: first visible pixel is y = 21");
    check(!isVisible(7, 7) && isVisible(8, 8) && isVisible(8, 7) && isVisible(7, 8) && !isVisible(7, 6),
          "diagonal: (7,7) and (7,6) hidden, (8,8), (8,7), (7,8) visible");
    check(isVisible(25, 25) && isVisible(26, 0) && isVisible(0, 26), "corner square borders visible");
    // The other three corners mirror it.
    const int W = panel::kWidth, H = panel::kHeight;
    check(!isVisible(W - 1, 0) && !isVisible(W - 21, 0) && isVisible(W - 22, 0), "top-right");
    check(!isVisible(0, H - 1) && !isVisible(0, H - 21) && isVisible(0, H - 22), "bottom-left");
    check(!isVisible(W - 1, H - 1) && !isVisible(W - 21, H - 1) && isVisible(W - 22, H - 1) && !isVisible(W - 1, H - 21) &&
              isVisible(W - 1, H - 22),
          "bottom-right");
    // Edges, center, outside the screen.
    check(isVisible(W / 2, 0) && isVisible(W / 2, H - 1) && isVisible(0, H / 2) && isVisible(W - 1, H / 2) && isVisible(W / 2, H / 2),
          "edge middles and center visible");
    check(!isVisible(-1, 100) && !isVisible(100, -1) && !isVisible(W, 100) && !isVisible(100, H), "outside the screen hidden");
    // Whole screen against an independent floating point check (center distance from the corner circle center).
    long hidden = 0;
    bool same = true;
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            const double cx = x < 26 ? 26.0 : (x >= W - 26 ? W - 26.0 : x + 0.5);
            const double cy = y < 26 ? 26.0 : (y >= H - 26 ? H - 26.0 : y + 0.5);
            const double ddx = x + 0.5 - cx, ddy = y + 0.5 - cy;
            const bool expected = ddx * ddx + ddy * ddy <= 26.0 * 26.0;
            if (expected != isVisible(x, y)) same = false;
            if (!isVisible(x, y)) ++hidden;
        }
    }
    check(same, "matches the floating point circle test on every pixel");
    check(hidden > 0 && hidden % 4 == 0, "hidden pixel count is a multiple of 4 (symmetric corners)");
}

}  // namespace

void panelCases() { runCase("panel rounded corner visibility (isVisible)", cornerVisibility); }

}  // namespace fwtest
