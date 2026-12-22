// Tests of the minute summary (src/core/health) with made-up times: window length, sleep, minimum heap, frames.

#include <cstdint>
#include <string>

#include "src/core/health/health.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

constexpr uint64_t kSec = 1000000;

void expectEq(uint64_t got, uint64_t want, const std::string& what) {
    check(got == want, what + ": got " + std::to_string(got) + ", expected " + std::to_string(want));
}

// Samples once a second from second `from` to `to` (inclusive); returns the number of summaries, the last one in out.
int runSeconds(health::MinuteStats& stats, uint64_t from, uint64_t to, uint32_t heap, health::Summary& out) {
    int lines = 0;
    for (uint64_t t = from; t <= to; ++t) {
        if (stats.sample(t * kSec, heap, out)) ++lines;
    }
    return lines;
}

void testOneLinePerMinute() {
    health::MinuteStats stats;
    stats.start(0);
    health::Summary s;
    stats.frame(true, 5000);
    stats.frame(false, 9000);
    stats.frame(true, 7000);
    expectEq(runSeconds(stats, 1, 59, 1000, s), 0, "nothing before the minute is over");
    check(stats.sample(60 * kSec, 1000, s), "line at 60 s");
    expectEq(s.spanS, 60, "span");
    expectEq(s.awakeS, 60, "awake");
    expectEq(s.frames, 2, "only sent frames count");
    expectEq(s.maxFrameUs, 9000, "the longest step, sent or not");
    expectEq(s.minHeap, 1000, "min heap");
    // the next window starts empty
    expectEq(runSeconds(stats, 61, 119, 2000, s), 0, "second window not full yet");
    check(stats.sample(120 * kSec, 2000, s), "line at 120 s");
    expectEq(s.frames, 0, "frames reset");
    expectEq(s.maxFrameUs, 0, "max reset");
    expectEq(s.minHeap, 2000, "min heap reset");
}

void testMinHeap() {
    health::MinuteStats stats;
    stats.start(0);
    health::Summary s;
    stats.sample(1 * kSec, 500, s);
    stats.sample(2 * kSec, 300, s);
    runSeconds(stats, 3, 59, 800, s);
    check(stats.sample(60 * kSec, 900, s), "line");
    expectEq(s.minHeap, 300, "smallest sample of the window");
}

void testEarlyTick() {
    health::MinuteStats stats;
    stats.start(0);
    health::Summary s;
    check(!stats.sample(59 * kSec, 1, s), "59 s is not enough");
    check(stats.sample(60 * kSec - 2000, 1, s), "a tick a little early closes the window");
    expectEq(s.spanS, 60, "span is rounded");
}

void testSleep() {
    health::MinuteStats stats;
    stats.start(0);
    health::Summary s;
    stats.frame(true, 4000);
    runSeconds(stats, 1, 19, 1000, s);
    stats.pause(20 * kSec);
    stats.pause(25 * kSec);  // no effect: already paused
    expectEq(runSeconds(stats, 3600, 3700, 10, s), 0, "no line while asleep");
    stats.resume(7200 * kSec);
    stats.resume(7210 * kSec);  // no effect: awake
    expectEq(runSeconds(stats, 7201, 7239, 2000, s), 0, "40 s left after the 20 s before the sleep, not one more line");
    check(stats.sample(7240 * kSec, 2000, s), "line after 60 s awake");
    expectEq(s.awakeS, 60, "awake without the sleep");
    expectEq(s.spanS, 7240, "span with the sleep");
    expectEq(s.frames, 1, "the frame before the sleep is in the line");
    expectEq(s.minHeap, 1000, "samples while asleep are not recorded");
    expectEq(runSeconds(stats, 7241, 7299, 2000, s), 0, "no caught-up lines");
}

void testFlush() {
    health::MinuteStats stats;
    stats.start(0);
    health::Summary s;
    stats.frame(true, 8000);
    stats.sample(1 * kSec, 700, s);
    stats.pause(2 * kSec);
    check(!stats.flush(5 * kSec, 100, s), "nothing while asleep");
    stats.resume(10 * kSec);
    check(stats.flush(13 * kSec, 900, s), "line at any time");
    expectEq(s.spanS, 13, "span so far");
    expectEq(s.awakeS, 5, "awake so far");
    expectEq(s.frames, 1, "frames so far");
    expectEq(s.maxFrameUs, 8000, "longest step so far");
    expectEq(s.minHeap, 700, "min of the samples, the flush one included");
    check(stats.flush(13 * kSec, 650, s), "again at once");
    expectEq(s.spanS, 0, "a new window started");
    expectEq(s.frames, 0, "frames reset");
    expectEq(s.minHeap, 650, "only the flush sample");
    expectEq(runSeconds(stats, 14, 72, 1000, s), 0, "the next minute counts from the flush");
    check(stats.sample(73 * kSec, 1000, s), "a full minute after the flush");
}

}  // namespace

void healthCases() {
    runCase("health: flush writes the running window and starts a new one", testFlush);
    runCase("health: one line per minute, then a new window", testOneLinePerMinute);
    runCase("health: smallest free heap", testMinHeap);
    runCase("health: tick slightly early", testEarlyTick);
    runCase("health: sleep does not count as awake", testSleep);
}

}  // namespace fwtest
