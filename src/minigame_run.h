// A round of a minigame on the device (namespace minigame_run): joins the fast buttons (src/hal/buttons), the round itself
// (src/core/minigame/session) and the picture (src/visu) and takes the figures of the frames. While a round runs, app::run() calls step()
// instead of the scheduler, like for the frame rate measurement; the serial commands of the round (src/commands) reach it through stop()
// and setBoxes(). The round itself books nothing: the pet and the game core are not touched. A round of the menu entry Play (mode play) is
// booked by the app from lastResult() (src/gameplay: finishPlay() / cancelPlay()).
//
// Splash: the title picture. Play: the stage of the game, drawn only when something moved (at most one frame per 20 ms step). Stars: the
// result. Then the round is over. Before every frame the buttons are read anew, so a press is as fresh as the last frame allows.
//
// Log lines (info):
//   minigame: start game=<id> seed=<n> mode=run|demo|play
//   minigame: play                                        the splash is over
//   minigame: result game=<id> seed=<n> score=<0-100> survived_ms=<ms> hits=<n> stars=<1-3>     with the change to the stars
//   minigame: end reason=done|stop frames=<n> fps_x10=<n> avg_us=<n> max_us=<n> min_heap=<n>
// frames, fps_x10, avg_us and max_us are those of the play phase (a time is that of visu::showStage() + visu::tick() of one frame;
// 0 without a play phase, fps_x10 also 0 for one shorter than 1 s), min_heap the smallest free heap seen at a frame of the whole round
// (0 in the simulator).
// Debug: "minigame: hit hits=<n>".
#pragma once

#include <cstdint>

#include "src/core/minigame/minigame.h"

namespace minigame_run {

enum class Mode : uint8_t {
    Run,   // the command "minigame run"
    Demo,  // the command "minigame demo": the game plays itself
    Play   // the menu entry Play
};

// The last round that is over.
struct Result {
    Mode mode = Mode::Run;
    bool done = false;  // it ran to its end (reason=done); false: stopped, or it could not begin
    uint8_t score = 0;  // 0-100, only with done
};

// Requests a round (entry must stay valid: an entry of the registry); it begins with the first step().
void request(const minigame::Entry& entry, uint32_t seed, Mode mode);
// The last round, valid after step() has returned false.
Result lastResult();
// A round is requested or going on.
bool active();
// One pass: buttons, game, picture. False when the round is over (the line "end" has been written; active() is false then).
bool step();
// Ends the round at the next step(), with reason=stop.
void stop();
// Hit boxes of the actors over the stage (also outside of a round; stays until changed).
void setBoxes(bool on);

}  // namespace minigame_run
