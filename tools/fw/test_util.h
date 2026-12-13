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
void gfxCases();    // test_gfx.cpp: graphics engine
void gfxTickCases();  // test_gfx_tick.cpp: graphics engine, partial redraw and clock
void schedCases();  // test_sched.cpp: scheduler

}  // namespace fwtest
