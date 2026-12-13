// Screen and renderer constants (one place).
#pragma once

#include <cstddef>

namespace gfx {

constexpr int kScreenW = 240;
constexpr int kScreenH = 280;
constexpr int kStripRows = 20;           // rows per render strip
constexpr int kCornerRadius = 26;        // rounded display corners (safe-area hint only)
constexpr size_t kStripPixels = static_cast<size_t>(kScreenW) * kStripRows;

constexpr size_t kMaxElements = 128;     // elements per scene
constexpr size_t kTextArenaBytes = 1024; // copied text of all text elements of a scene

}  // namespace gfx
