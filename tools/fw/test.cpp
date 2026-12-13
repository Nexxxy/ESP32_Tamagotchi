// Tests of the firmware-side platform-neutral code (PC only): bz run //tools/fw:test
//
// Areas:
//   test_gfx.cpp  graphics engine (src/gfx): draw order, clipping, boxes, text, bars,
//                 placeholders, strips, animation phases, scene limits, palette
//   test_gfx_tick.cpp  graphics engine partial redraw: tick(), nextDueUs(), rectangle
//                 merging, full-redraw fallback, counters, scheduler timer
//   test_sched.cpp  scheduler (src/core/sched) with a fake clock: ordering, fixed rate,
//                 toggle timers, changes inside callbacks, handles, pool, wake time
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
    fwtest::gfxCases();
    fwtest::gfxTickCases();
    fwtest::schedCases();

    long passed = 0, failed = 0;
    int cases = 0, failedCases = 0;
    fwtest::totals(passed, failed, cases, failedCases);
    std::printf("\n%d cases, %d failed; %ld checks, %ld failed\n", cases, failedCases,
                passed + failed, failed);
    return failed == 0 ? 0 : 1;
}
