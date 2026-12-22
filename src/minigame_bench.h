// Frame rate measurement of the minigame picture (command "minigame bench", src/commands): a fixed, deterministic scene without
// game rules, run exclusively by app::run() instead of the scheduler. Preliminary: it goes away with the real obstacle run.
//
// Three detail levels of the background one after the other (visu::MinigameView::detail), each for the same time, then one log
// line per level and a closing line:
//   minigame bench: detail=0 frames=.. ms=.. fps_x10=.. avg_us=.. p95_us=.. max_us=.. rects_per_frame_x10=.. pixels_per_frame=..
//   minigame bench: done min_heap=..
// A time is that of visu::showMinigame() + visu::tick() of one frame. The scene advances in fixed steps of 20 ms; a slow frame is
// followed by several steps, and a frame is only drawn after at least one step (so at most 50 frames per second).
#pragma once

#include <cstdint>

namespace minigame_bench {

constexpr uint32_t kDefaultSeconds = 6;  // per detail level
constexpr uint32_t kMaxSeconds = 20;

// Requests a run; it begins with the first step().
void request(uint32_t secondsPerStage);
// A run is requested or going on.
bool active();
// One pass: advances the scene by the steps that are due and draws a frame if there was one. False when the run is over
// (the closing line has been written; active() is false then).
bool step();

}  // namespace minigame_bench
