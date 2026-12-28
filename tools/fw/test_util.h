// Helpers for the firmware-side tests (PC only, //tools/fw:test).
//
// A test case is a function that calls check(); runCase() runs it and prints "ok   <name>"
// or "FAIL <name>" with the first failed checks. Same style as tools/sim/test_util.h.
#pragma once

#include <functional>
#include <string>

namespace fwtest {

// One check; a failure counts toward the running case.
void check(bool ok, const std::string& what);
// Run a case and print its result.
void runCase(const std::string& name, const std::function<void()>& fn);
// Totals: checks passed/failed, cases run/failed.
void totals(long& passed, long& failed, int& cases, int& failedCases);

// Test cases per area
void panelCases();  // test_panel.cpp: panel geometry
void schedCases();  // test_sched.cpp: scheduler
void inputCases();  // test_input.cpp: button debouncer, hold detector, virtual buttons
void worldtimeCases();  // test_worldtime.cpp: WorldTime lib (calendar, time zones, clock)
void cmdlineCases();    // test_cmdline.cpp: command line reader
void petCases();        // test_pet.cpp: picture ID (pet, icon, menu), pet model, translator
void lookofCases();     // test_lookof.cpp: mapping game core -> picture state (lookOf)
void gametimeCases();   // test_gametime.cpp: game clock (real time x factor -> game minutes)
void uiCases();         // test_ui.cpp: ring menu, table-driven screen machine
void healthCases();     // test_health.cpp: minute summary (window of awake time)
void minigameCases();     // test_minigame.cpp: minigame session (phases, fixed step, presses), list of games
void obstacleRunCases();  // test_obstacle_run.cpp: the obstacle run (buttons, feasibility, action times)
void spaceShooterCases();  // test_space_shooter.cpp: the space shooter (buttons, feasibility, limits, action times)

}  // namespace fwtest
