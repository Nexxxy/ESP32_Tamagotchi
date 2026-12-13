// Demo scenes for the graphics engine (platform neutral: run on the device and in the PC
// preview, tools/fw:gfx_preview).
//
// All scenes are laid out for the landscape screen (gfx::kScreenW x gfx::kScreenH = 280 x 240).
// The scenes, in the order of sceneName():
//   testpattern  16 base colors as swatches (index and name), 1 px screen frame, frame at the
//                safe-area inset, label
//   status       two columns: an idle pet animation on the left, five labelled bars (Hunger,
//                Durst, Energie, Laune, Hygiene) on the right whose values move with `step`
//   room         window, lamp, sleeping pet and poo as placeholders (positions from the
//                sprite sizes, drawn in this order)
//   gallery      one page of sprite placeholders, all sprite ids page by page
//
// A scene may depend on a demo step counter (`step` of buildScene()). The caller advances it
// every sceneStepMs() milliseconds and builds the scene again; scenes without a step
// (interval 0) look the same for every value.
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/gfx/gfx.h"

namespace ui {

// Number of demo scenes and the name of scene i (nullptr if i is out of range).
size_t sceneCount();
const char* sceneName(size_t i);

// Defines the named scene on the engine (clear, beginScene ... endScene). Returns false for
// an unknown name and leaves the engine untouched. step = demo progress counter: the status
// values move with it, the gallery shows page (step mod galleryPageCount()).
bool buildScene(const char* name, gfx::Engine& engine, uint32_t step = 0);

// How often (milliseconds) the caller should advance `step` and rebuild the scene: 0 = never
// (static scene or unknown name). Note that every build restarts the animation phases
// (Engine::endScene()); the status interval is therefore a multiple of the 500 ms phase
// time of its animation.
uint32_t sceneStepMs(const char* name);

// Status scene: number of bars and the value (0..100 percent) of bar `index` at `step`
// (triangle wave, one step = one sceneStepMs() interval; each bar has its own period and
// start). 0 for an index out of range.
constexpr size_t kStatusBars = 5;
uint8_t statusValue(size_t index, uint32_t step);

// Gallery scene: number of pages (>= 1) that together show every sprite id once.
uint32_t galleryPageCount();

}  // namespace ui
