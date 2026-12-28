// Tests of the firmware-side platform-neutral code (PC only): bz run //tools/fw:test
//
// Areas:
//   test_panel.cpp  panel geometry (src/hal/panel.h): rounded corners, isVisible
//   test_sched.cpp  scheduler (src/core/sched) with a fake clock: ordering, fixed rate,
//                 toggle timers, changes inside callbacks, handles, pool, wake time
//   test_input.cpp  button debouncer (src/core/input): one event per press, bounces filtered;
//                 hold detector: once per grip of an exact button combination; virtual buttons and the
//                 serial button command (>L, >M, >R, >L+R 5s)
//   test_worldtime.cpp  WorldTime lib (libs/WorldTime): calendar, time zones with DST, clock with fake sources
//   test_cmdline.cpp  command line reader and word splitter (src/core/cmdline)
//   test_pet.cpp    picture ID incl. icons and menu entries (src/visu/image_id.h) and pet model (src/core/pet):
//                 start, reset, set, translator to the picture ID
//   test_lookof.cpp  mapping of the game core to the picture state (src/core/pet/from_game.h): egg, hatching, deficits,
//                 sickness, sleep, death, angel, priority order, overlays
//   test_gametime.cpp  game clock (src/core/gametime): real time x factor -> whole game minutes, pause, large values
//   test_ui.cpp    ring menu and table-driven screen machine (src/core/ui): egg selection, room, status view,
//                 action menu, display off and wake, reset; expectation matrix against the diagram
//   test_health.cpp  minute summary (src/core/health): window of awake time, sleep, smallest free heap, frames
//   test_minigame.cpp  minigame session (src/core/minigame) with a test game: phases, fixed step, presses, limits, stars,
//                 list of games
//   test_obstacle_run.cpp  obstacle run (src/minigames/obstacle_run): deterministic, buttons, automatic player over many
//                 seeds (also 100 ms late), stages, action times, boxes, time windows to press
//   test_space_shooter.cpp  space shooter (src/minigames/space_shooter): deterministic, buttons, automatic player over many seeds (also
//                 100 ms late), losing without a press, schedule, extras, super bomb, boss and salvos, hits, limits of actors and shots,
//                 action times
// Exit code 0 = all green, 1 = at least one failure.

#include <cstdio>
#include <cstdlib>

#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

long g_passed = 0, g_failed = 0;
int g_cases = 0, g_failedCases = 0;
int g_caseFailed = 0;
constexpr int kMaxReport = 20;  // failure lines shown per case

}  // namespace

void check(bool ok, const std::string& what) {
    if (ok) {
        g_passed++;
        return;
    }
    g_failed++;
    g_caseFailed++;
    if (g_caseFailed <= kMaxReport) std::printf("     FAIL %s\n", what.c_str());
    else if (g_caseFailed == kMaxReport + 1) std::printf("     ... (further failures not shown)\n");
}

void runCase(const std::string& name, const std::function<void()>& fn) {
    g_caseFailed = 0;
    g_cases++;
    fn();
    if (g_caseFailed) g_failedCases++;
    std::printf("%s %s\n", g_caseFailed ? "FAIL" : "ok  ", name.c_str());
    std::fflush(stdout);
}

void totals(long& passed, long& failed, int& cases, int& failedCases) {
    passed = g_passed;
    failed = g_failed;
    cases = g_cases;
    failedCases = g_failedCases;
}

}  // namespace fwtest

int main() {
    fwtest::panelCases();
    fwtest::schedCases();
    fwtest::inputCases();
    fwtest::worldtimeCases();
    fwtest::cmdlineCases();
    fwtest::petCases();
    fwtest::lookofCases();
    fwtest::gametimeCases();
    fwtest::uiCases();
    fwtest::healthCases();
    fwtest::minigameCases();
    fwtest::obstacleRunCases();
    fwtest::spaceShooterCases();

    long passed = 0, failed = 0;
    int cases = 0, failedCases = 0;
    fwtest::totals(passed, failed, cases, failedCases);
    std::printf("\n%d cases, %d failed; %ld checks, %ld failed\n", cases, failedCases,
                passed + failed, failed);
    return failed == 0 ? 0 : 1;
}
