// Screen and renderer constants (one place).
#pragma once

#include <cstddef>

namespace gfx {

constexpr int kScreenW = 280;            // landscape, display rotated 90 degrees to the left
constexpr int kScreenH = 240;
constexpr int kStripRows = 20;           // rows per render strip
constexpr int kCornerRadius = 26;        // rounded display corners (pixels inside are not visible)
constexpr size_t kStripPixels = static_cast<size_t>(kScreenW) * kStripRows;

// True if the pixel (x, y) lies inside the rounded rectangle of the visible panel area
// (false outside the screen). The corner circles have radius kCornerRadius and their centers
// lie at (r, r), (W - r, r), (r, H - r), (W - r, H - r) in pixel-edge coordinates. A pixel in
// a corner square is judged by its center: visible if (dx + 0.5)^2 + (dy + 0.5)^2 <= r^2,
// dx/dy being the whole-pixel distance from the circle center to the pixel. Integer form with
// u = 2 dx + 1, v = 2 dy + 1: u^2 + v^2 <= 4 r^2.
constexpr bool isVisible(int x, int y) {
    if (x < 0 || y < 0 || x >= kScreenW || y >= kScreenH) return false;
    const bool left = x < kCornerRadius, right = x >= kScreenW - kCornerRadius;
    const bool top = y < kCornerRadius, bottom = y >= kScreenH - kCornerRadius;
    if (!((left || right) && (top || bottom))) return true;  // straight edges and center
    const int dx = left ? kCornerRadius - 1 - x : x - (kScreenW - kCornerRadius);
    const int dy = top ? kCornerRadius - 1 - y : y - (kScreenH - kCornerRadius);
    const long u = 2L * dx + 1, v = 2L * dy + 1;
    return u * u + v * v <= 4L * kCornerRadius * kCornerRadius;
}

constexpr size_t kMaxElements = 128;     // elements per scene
constexpr size_t kTextArenaBytes = 1024; // copied text of all text elements of a scene

}  // namespace gfx
