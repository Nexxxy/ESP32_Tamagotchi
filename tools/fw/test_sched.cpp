// Tests of the scheduler (src/core/sched) with a fake clock. All times in the comments are
// milliseconds since clock start unless noted; the clock itself counts microseconds.

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/sched/sched.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

using sched::Callback;
using sched::Handle;
using sched::Kind;
using sched::Options;
using sched::Scheduler;
using sched::TimerInfo;

uint64_t g_nowUs = 0;
uint64_t fakeNow() { return g_nowUs; }
void setMs(uint64_t ms) { g_nowUs = ms * 1000; }

// Records which timer ran and when (clock value in ms, truncated).
struct Journal {
    std::vector<int> ids;
    std::vector<uint64_t> atMs;
    std::vector<bool> states;   // toggle timers
};

struct Probe {
    Journal* journal = nullptr;
    int id = 0;
    uint64_t costUs = 0;        // the callback advances the clock by this much
};

void probeCb(void* ctx) {
    Probe* p = static_cast<Probe*>(ctx);
    p->journal->ids.push_back(p->id);
    p->journal->atMs.push_back(g_nowUs / 1000);
    g_nowUs += p->costUs;
}

void probeToggleCb(void* ctx, bool state) {
    Probe* p = static_cast<Probe*>(ctx);
    p->journal->ids.push_back(p->id);
    p->journal->atMs.push_back(g_nowUs / 1000);
    p->journal->states.push_back(state);
}

void noopCb(void*) {}

std::string str(uint64_t v) { return std::to_string(v); }

template <typename T>
std::string list(const std::vector<T>& v) {
    std::string s = "{";
    for (size_t i = 0; i < v.size(); ++i) s += (i ? "," : "") + str(static_cast<uint64_t>(v[i]));
    return s + "}";
}

void expectIds(const Journal& j, const std::vector<int>& want, const std::string& what) {
    check(j.ids == want, what + ": ran " + list(j.ids) + ", expected " + list(want));
}

void expectTimes(const Journal& j, const std::vector<uint64_t>& want, const std::string& what) {
    check(j.atMs == want, what + ": at ms " + list(j.atMs) + ", expected " + list(want));
}

void expectEq(uint64_t got, uint64_t want, const std::string& what) {
    check(got == want, what + ": got " + str(got) + ", expected " + str(want));
}

// ---- ordering ---------------------------------------------------------------------------

void testEqualDueOrder() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe a{&j, 1}, b{&j, 2}, c{&j, 3}, d{&j, 4};
    Options high, mid;
    high.priority = 9;
    mid.priority = 5;
    s.after(100, &probeCb, &a);
    s.after(100, &probeCb, &b, high);
    s.after(100, &probeCb, &c, mid);
    s.after(100, &probeCb, &d);
    setMs(100);
    expectEq(s.run(), 4, "executed count");
    // priority first (9, 5), then equal priority in creation order (a before d)
    expectIds(j, {2, 3, 1, 4}, "equal due time");
}

void testDueTimeBeforePriority() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe early{&j, 1}, late{&j, 2};
    Options high;
    high.priority = 200;
    s.after(100, &probeCb, &late, high);
    s.after(50, &probeCb, &early);
    setMs(150);
    s.run();
    expectIds(j, {1, 2}, "earlier due time runs first even with lower priority");
}

void testRunOnlyDue() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe a{&j, 1}, b{&j, 2};
    s.after(100, &probeCb, &a);
    s.after(300, &probeCb, &b);
    setMs(99);
    expectEq(s.run(), 0, "nothing due at 99");
    setMs(100);
    expectEq(s.run(), 1, "one due at 100");
    setMs(299);
    expectEq(s.run(), 0, "second not yet due at 299");
    setMs(300);
    expectEq(s.run(), 1, "second due at 300");
    expectIds(j, {1, 2}, "order");
    expectEq(s.activeCount(), 0, "one-shots are freed after running");
}

// ---- fixed rate -------------------------------------------------------------------------

void testFixedRateNoDrift() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe p{&j, 1};
    s.every(100, &probeCb, &p);
    const uint64_t polls[] = {105, 200, 290, 340, 400};
    for (uint64_t t : polls) {
        setMs(t);
        s.run();
    }
    // Runs happen late (105, 340) but the grid stays 100, 200, 300, 400: no drift.
    expectTimes(j, {105, 200, 340, 400}, "run times");
    expectEq(s.nextWakeMs(), 100, "next due after the run at 400 is 500");

    // A late run (340 instead of 300) leaves the next due time on the grid (400).
    g_nowUs = 0;
    Scheduler s2(&fakeNow);
    Journal j2;
    Probe p2{&j2, 1};
    s2.every(100, &probeCb, &p2);
    setMs(340);
    s2.run();  // runs once (collapse of 100, 200, 300), next due 400
    expectEq(s2.nextWakeMs(), 60, "grid kept after a late run");
}

void testMissedRunsCollapsed() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe p{&j, 1};
    s.every(100, &probeCb, &p);
    setMs(1050);
    expectEq(s.run(), 1, "ten missed runs collapse into one");
    expectEq(s.nextWakeMs(), 50, "next due is 1100");
    setMs(1100);
    expectEq(s.run(), 1, "back on the grid");
    expectEq(j.ids.size(), 2, "total runs");
}

void testHugeJump() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe p{&j, 1};
    s.every(1, &probeCb, &p);
    setMs(30ull * 60 * 1000);   // 30 minutes at 1 ms period: must not loop 1.8 million times
    expectEq(s.run(), 1, "one run after a 30 minute jump");
    expectEq(s.nextWakeMs(), 1, "next due within 1 ms");
}

void testZeroPeriodClamped() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe p{&j, 1}, q{&j, 2};
    s.every(0, &probeCb, &p);
    s.toggle(0, 0, &probeToggleCb, &q);
    setMs(10);
    expectEq(s.run(), 2, "zero intervals count as 1 ms, one collapsed run each");
}

void test64BitTime() {
    g_nowUs = (1ull << 40) + 123;   // far beyond 2^32 microseconds and milliseconds
    Scheduler s(&fakeNow);
    Journal j;
    Probe p{&j, 1};
    s.every(1000, &probeCb, &p);
    g_nowUs += 999 * 1000;
    expectEq(s.run(), 0, "not due 1 ms early");
    g_nowUs += 1000;
    expectEq(s.run(), 1, "due");
    expectEq(s.nextWakeMs(), 1000, "next period");
    g_nowUs = 0x3FFFFFFFFFFFull;
    s.run();
    check(s.nextWakeMs() <= 1000, "still scheduled after a huge jump");
}

// ---- toggle timers ----------------------------------------------------------------------

void testToggleIntervals() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe p{&j, 1};
    Handle h = s.toggle(300, 700, &probeToggleCb, &p);
    TimerInfo info;
    check(s.info(h, info) && info.kind == Kind::Toggle && !info.state, "starts in the first interval");
    const uint64_t polls[] = {299, 300, 999, 1000, 1299, 1300, 1999, 2000};
    for (uint64_t t : polls) {
        setMs(t);
        s.run();
    }
    // first interval 300 ms, second 700 ms, repeating; each run gets the state just entered
    expectTimes(j, {300, 1000, 1300, 2000}, "toggle times");
    check(j.states == std::vector<bool>({true, false, true, false}), "toggle states alternate");
}

void testToggleCollapseKeepsPhase() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe p{&j, 1};
    s.toggle(300, 700, &probeToggleCb, &p);
    setMs(2450);   // grid: [0,300) A, [300,1000) B, ... [2000,2300) A, [2300,3000) B
    expectEq(s.run(), 1, "missed transitions collapse into one run");
    check(j.states.size() == 1 && j.states[0] == true, "state belongs to the current time (second interval)");
    expectEq(s.nextWakeMs(), 550, "next transition at 3000");
}

// ---- changes inside callbacks -----------------------------------------------------------

struct SelfCtx {
    Scheduler* s = nullptr;
    Handle h = sched::kInvalidHandle;
    int n = 0;
    int limit = 3;
    uint32_t restartMs = 10;
};

void restartSelfCb(void* ctx) {
    SelfCtx* c = static_cast<SelfCtx*>(ctx);
    if (++c->n < c->limit) c->s->restart(c->h, c->restartMs);
}

void testOneShotRestartsItself() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    SelfCtx c;
    c.s = &s;
    c.restartMs = 0;   // due immediately: must still fire only in the NEXT run() call
    c.h = s.after(10, &restartSelfCb, &c);
    setMs(10);
    expectEq(s.run(), 1, "first run() executes the timer once even though it re-armed itself as due");
    expectEq(s.run(), 1, "second run() call executes it again");
    expectEq(s.run(), 1, "third run() call");
    expectEq(c.n, 3, "ran three times");
    expectEq(s.activeCount(), 0, "freed after the last run (no restart)");
    check(!s.valid(c.h), "handle stale afterwards");
}

void testOneShotRestartWithDelay() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    SelfCtx c;
    c.s = &s;
    c.restartMs = 25;
    c.h = s.after(10, &restartSelfCb, &c);
    setMs(10);
    s.run();
    expectEq(s.nextWakeMs(), 25, "restarted from now with the new delay");
    setMs(35);
    s.run();
    setMs(60);
    s.run();
    expectEq(c.n, 3, "three runs");
    expectEq(s.activeCount(), 0, "freed");
}

void cancelSelfCb(void* ctx) {
    SelfCtx* c = static_cast<SelfCtx*>(ctx);
    if (++c->n >= c->limit) c->s->cancel(c->h);
}

void testPeriodicCancelsItself() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    SelfCtx c;
    c.s = &s;
    c.limit = 3;
    c.h = s.every(10, &cancelSelfCb, &c);
    for (int t = 10; t <= 100; t += 10) {
        setMs(t);
        s.run();
    }
    expectEq(c.n, 3, "stopped after three runs");
    expectEq(s.activeCount(), 0, "freed");
    check(!s.cancel(c.h), "second cancel of the same handle is a no-op");
}

void testPeriodicRestartsItself() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    SelfCtx c;
    c.s = &s;
    c.limit = 2;
    c.restartMs = 500;
    c.h = s.every(100, &restartSelfCb, &c);
    setMs(100);
    s.run();
    expectEq(s.nextWakeMs(), 500, "restart(h, 500) inside the callback wins over the fixed rate");
    TimerInfo info;
    check(s.info(c.h, info) && info.kind == Kind::Periodic, "still a periodic timer");
}

struct CancelOtherCtx {
    Scheduler* s;
    Handle other;
    Journal* j;
    int id;
};

void cancelOtherCb(void* ctx) {
    CancelOtherCtx* c = static_cast<CancelOtherCtx*>(ctx);
    c->j->ids.push_back(c->id);
    c->s->cancel(c->other);
}

void testCancelOtherTimerInCallback() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe victim{&j, 2};
    Options low, high;
    high.priority = 9;
    CancelOtherCtx c{&s, sched::kInvalidHandle, &j, 1};
    s.after(100, &cancelOtherCb, &c, high);        // runs first (priority) and cancels the other
    c.other = s.after(100, &probeCb, &victim, low);
    setMs(100);
    s.run();
    expectIds(j, {1}, "cancelled timer does not run");
    expectEq(s.activeCount(), 0, "pool empty");
}

struct SpawnCtx {
    Scheduler* s = nullptr;
    Journal* j = nullptr;
    int runCalls = 0;
    uint32_t nestedRun = 99;
    Probe child;
};

void spawnCb(void* ctx) {
    SpawnCtx* c = static_cast<SpawnCtx*>(ctx);
    c->runCalls++;
    c->nestedRun = c->s->run();   // run() does not nest
    c->s->after(0, &probeCb, &c->child);
}

void testCreateInCallbackFiresNextRun() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    SpawnCtx c;
    c.s = &s;
    c.j = &j;
    c.child.journal = &j;
    c.child.id = 7;
    s.after(10, &spawnCb, &c);
    setMs(10);
    expectEq(s.run(), 1, "only the parent runs in this run() call");
    expectEq(c.nestedRun, 0, "run() inside a callback does nothing");
    expectIds(j, {}, "child has not run yet");
    expectEq(s.run(), 1, "child runs in the next run() call");
    expectIds(j, {7}, "child ran");
}

struct ReuseCtx {
    Scheduler* s;
    Handle self = sched::kInvalidHandle;
    Handle created = sched::kInvalidHandle;
};

void reuseSlotCb(void* ctx) {
    ReuseCtx* c = static_cast<ReuseCtx*>(ctx);
    c->s->cancel(c->self);                          // frees this slot ...
    c->created = c->s->after(1000, &noopCb, ctx);   // ... and the new timer reuses it
}

void testSlotReuseInsideOwnCallback() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    ReuseCtx c{&s};
    c.self = s.after(10, &reuseSlotCb, &c);
    setMs(10);
    s.run();
    check(c.created != sched::kInvalidHandle, "new timer created");
    check(!s.valid(c.self), "old handle is stale");
    check(s.valid(c.created), "new timer survives the end of the old callback");
    expectEq(s.activeCount(), 1, "exactly the new timer is alive");
}

struct GroupCtx {
    Scheduler* s;
    Journal* j;
};

void cancelGroupCb(void* ctx) {
    GroupCtx* c = static_cast<GroupCtx*>(ctx);
    c->j->ids.push_back(1);
    c->s->cancelGroup(7);
}

void testCancelGroupInsideCallback() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe other{&j, 2};
    GroupCtx gc{&s, &j};
    Options g7, g7high;
    g7.group = 7;
    g7high.group = 7;
    g7high.priority = 5;
    s.every(10, &cancelGroupCb, &gc, g7high);   // runs first, cancels itself and its group
    s.every(10, &probeCb, &other, g7);
    setMs(10);
    s.run();
    expectIds(j, {1}, "group member does not run after cancelGroup");
    expectEq(s.activeCount(), 0, "whole group gone, including the running timer");
    setMs(100);
    expectEq(s.run(), 0, "nothing left");
}

// ---- handles and pool -------------------------------------------------------------------

void testStaleHandleIsNoop() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe a{&j, 1}, b{&j, 2};
    Handle h1 = s.after(100, &probeCb, &a);
    check(h1 != sched::kInvalidHandle, "valid handle is not the invalid constant");
    check(s.cancel(h1), "cancel works once");
    Handle h2 = s.after(100, &probeCb, &b);   // reuses the slot with a new generation
    check(h2 != h1, "reused slot gives a different handle");
    check(!s.cancel(h1), "stale cancel is a no-op");
    check(!s.restart(h1), "stale restart is a no-op");
    check(!s.restart(h1, 5), "stale restart with interval is a no-op");
    TimerInfo info;
    check(!s.info(h1, info), "stale info fails");
    check(s.valid(h2), "new timer untouched");
    setMs(100);
    s.run();
    expectIds(j, {2}, "only the new timer ran");
    check(!s.cancel(h2), "handle of a finished one-shot is stale");
    check(!s.cancel(sched::kInvalidHandle), "invalid handle is a no-op");
    check(!s.restart(sched::kInvalidHandle), "invalid handle restart is a no-op");
    check(!s.cancel(0xFFFFFFFFu), "garbage handle (slot out of range) is a no-op");
}

void testHandleGenerationWrap() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    // 2^24 generations: slot 0 wraps around; no handle may ever equal kInvalidHandle.
    bool allValid = true, allStale = true;
    Handle prev = sched::kInvalidHandle;
    for (uint32_t i = 0; i < (1u << 24) + 4; ++i) {
        Handle h = s.after(1, &noopCb, nullptr);
        if (h == sched::kInvalidHandle) allValid = false;
        if (prev != sched::kInvalidHandle && s.valid(prev)) allStale = false;
        s.cancel(h);
        prev = h;
    }
    check(allValid, "no handle equals kInvalidHandle across the generation wrap");
    check(allStale, "cancelled handles are never valid");
}

void testPoolFull() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Handle hs[sched::kMaxTimers];
    bool allValid = true;
    for (int i = 0; i < sched::kMaxTimers; ++i) {
        hs[i] = s.after(1000, &noopCb, nullptr);
        if (hs[i] == sched::kInvalidHandle) allValid = false;
    }
    check(allValid, "32 timers fit");
    expectEq(s.errors(), 0, "no error yet");
    expectEq(s.activeCount(), sched::kMaxTimers, "active count");
    Handle extra = s.after(1000, &noopCb, nullptr);
    check(extra == sched::kInvalidHandle, "33rd timer returns the invalid handle");
    expectEq(s.errors(), 1, "error counted");
    Handle extra2 = s.every(10, &noopCb, nullptr);
    check(extra2 == sched::kInvalidHandle, "still full");
    expectEq(s.errors(), 2, "second error counted");
    expectEq(s.highWater(), sched::kMaxTimers, "high-water mark");
    check(!s.cancel(extra), "cancelling the invalid handle does nothing");
    check(s.cancel(hs[5]), "free one slot");
    check(s.after(10, &noopCb, nullptr) != sched::kInvalidHandle, "slot usable again");
    expectEq(s.errors(), 2, "no further error");
    expectEq(s.highWater(), sched::kMaxTimers, "high-water mark stays");
    setMs(2000);
    s.run();   // everything runs and is freed without a crash
    expectEq(s.activeCount(), 0, "all one-shots done");
    expectEq(s.highWater(), sched::kMaxTimers, "high-water mark is kept");
}

void testNullCallback() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Handle h = s.after(10, nullptr, nullptr);
    check(h == sched::kInvalidHandle, "null callback is rejected");
    expectEq(s.errors(), 1, "counted as an error");
    expectEq(s.activeCount(), 0, "nothing allocated");
}

void testCancelGroup() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe a{&j, 1}, b{&j, 2}, c{&j, 3}, d{&j, 4};
    Options g1, g2;
    g1.group = 1;
    g2.group = 2;
    Handle h1 = s.after(10, &probeCb, &a, g1);
    Handle h2 = s.every(10, &probeCb, &b, g1);
    Handle h3 = s.after(10, &probeCb, &c, g2);
    Handle h4 = s.after(10, &probeCb, &d);   // no group
    expectEq(s.cancelGroup(0), 0, "group 0 means no group: nothing cancelled");
    expectEq(s.activeCount(), 4, "still four timers");
    expectEq(s.cancelGroup(1), 2, "two timers in group 1");
    check(!s.valid(h1) && !s.valid(h2), "group 1 handles are stale");
    check(s.valid(h3) && s.valid(h4), "others untouched");
    expectEq(s.cancelGroup(1), 0, "second call cancels nothing");
    setMs(10);
    s.run();
    expectIds(j, {3, 4}, "only group 2 and the ungrouped timer ran (creation order)");
}

// ---- wake time --------------------------------------------------------------------------

void testNextWakeMs() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    expectEq(s.nextWakeMs(), sched::kNever, "empty scheduler");
    expectEq(s.nextWakeMs(true), sched::kNever, "empty scheduler, waking only");

    Options wake;
    wake.wakes = true;
    s.after(250, &noopCb, nullptr);                   // does not wake
    s.every(1000, &noopCb, nullptr, wake);            // wakes
    expectEq(s.nextWakeMs(), 250, "nearest timer");
    expectEq(s.nextWakeMs(true), 1000, "nearest waking timer");
    setMs(100);
    expectEq(s.nextWakeMs(), 150, "after 100 ms");
    expectEq(s.nextWakeMs(true), 900, "waking, after 100 ms");
    setMs(250);
    expectEq(s.nextWakeMs(), 0, "overdue timer gives 0");
    expectEq(s.nextWakeMs(true), 750, "waking timer not affected by the overdue one");
    setMs(400);
    expectEq(s.nextWakeMs(), 0, "still overdue");
    s.run();
    expectEq(s.nextWakeMs(), 600, "one-shot gone, only the periodic one left");
}

void testNextWakeRoundsUp() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    s.after(10, &noopCb, nullptr);   // due at 10000 us
    g_nowUs = 9500;
    expectEq(s.nextWakeMs(), 1, "500 us left rounds up to 1 ms");
    g_nowUs = 9000;
    expectEq(s.nextWakeMs(), 1, "1000 us left is 1 ms");
    g_nowUs = 8999;
    expectEq(s.nextWakeMs(), 2, "1001 us left rounds up to 2 ms");
    g_nowUs = 10000;
    expectEq(s.nextWakeMs(), 0, "due now is 0");
}

void testNextWakeOnlyNonWaking() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    s.every(100, &noopCb, nullptr);
    expectEq(s.nextWakeMs(true), sched::kNever, "no waking timer");
    expectEq(s.nextWakeMs(), 100, "any timer");
}

void testStartOffset() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe p{&j, 1};
    Options off;
    off.offsetMs = 50;
    s.every(100, &probeCb, &p, off);
    setMs(149);
    s.run();
    setMs(150);
    s.run();
    setMs(249);
    s.run();
    setMs(250);
    s.run();
    expectTimes(j, {150, 250}, "first run after offset + period, then every period");
}

// ---- diagnostics ------------------------------------------------------------------------

void testDiagnostics() {
    g_nowUs = 0;
    Scheduler s(&fakeNow);
    Journal j;
    Probe p{&j, 1};
    p.costUs = 700;
    Options o;
    o.name = "heartbeat";
    o.group = 3;
    o.priority = 4;
    o.wakes = true;
    Handle h = s.every(100, &probeCb, &p, o);
    TimerInfo info;
    check(s.info(h, info), "info for a live timer");
    check(std::string(info.name) == "heartbeat", "name");
    check(info.kind == Kind::Periodic && info.group == 3 && info.priority == 4 && info.wakes, "fields");
    expectEq(info.remainingMs, 100, "remaining before the first run");
    expectEq(info.runCount, 0, "no runs yet");

    setMs(100);
    s.run();   // callback advances the clock by 700 us
    p.costUs = 300;
    setMs(200);
    s.run();
    check(s.info(h, info), "info after runs");
    expectEq(info.runCount, 2, "run count");
    expectEq(info.maxRunUs, 700, "longest callback runtime is kept");
    expectEq(info.remainingMs, 100, "remaining until the next run");

    setMs(250);
    check(s.info(h, info), "info later");
    expectEq(info.remainingMs, 50, "remaining at 250");

    // walk over all slots
    Handle h2 = s.after(10, &noopCb, nullptr);
    int found = 0;
    TimerInfo slotInfo;
    for (int i = 0; i < sched::kMaxTimers; ++i)
        if (s.infoAtSlot(i, slotInfo)) found++;
    expectEq(found, 2, "slots in use");
    check(!s.infoAtSlot(-1, slotInfo) && !s.infoAtSlot(sched::kMaxTimers, slotInfo), "slot range");
    check(s.info(h2, info) && std::string(info.name) == "", "default name is empty");
}

}  // namespace

void schedCases() {
    runCase("sched: equal due time ordered by priority, then creation", testEqualDueOrder);
    runCase("sched: earlier due time beats priority", testDueTimeBeforePriority);
    runCase("sched: run executes only due timers, one-shots are freed", testRunOnlyDue);
    runCase("sched: fixed rate without drift", testFixedRateNoDrift);
    runCase("sched: missed runs collapse into one", testMissedRunsCollapsed);
    runCase("sched: huge time jump is O(1)", testHugeJump);
    runCase("sched: zero intervals are clamped", testZeroPeriodClamped);
    runCase("sched: 64 bit time", test64BitTime);
    runCase("sched: toggle timer alternates two intervals", testToggleIntervals);
    runCase("sched: toggle timer keeps its phase after missed runs", testToggleCollapseKeepsPhase);
    runCase("sched: start offset", testStartOffset);
    runCase("sched: one-shot restarts itself (due now fires next run)", testOneShotRestartsItself);
    runCase("sched: one-shot restarts itself with a delay", testOneShotRestartWithDelay);
    runCase("sched: periodic cancels itself", testPeriodicCancelsItself);
    runCase("sched: periodic restarts itself", testPeriodicRestartsItself);
    runCase("sched: callback cancels another due timer", testCancelOtherTimerInCallback);
    runCase("sched: timer created in a callback fires next run, run() does not nest",
            testCreateInCallbackFiresNextRun);
    runCase("sched: slot reused inside the own callback", testSlotReuseInsideOwnCallback);
    runCase("sched: cancelGroup inside a callback", testCancelGroupInsideCallback);
    runCase("sched: stale and invalid handles are no-ops", testStaleHandleIsNoop);
    runCase("sched: generation wrap never yields the invalid handle", testHandleGenerationWrap);
    runCase("sched: full pool returns the invalid handle and counts errors", testPoolFull);
    runCase("sched: null callback is rejected", testNullCallback);
    runCase("sched: cancelGroup", testCancelGroup);
    runCase("sched: nextWakeMs (empty, overdue, waking only)", testNextWakeMs);
    runCase("sched: nextWakeMs rounds up", testNextWakeRoundsUp);
    runCase("sched: nextWakeMs without waking timers", testNextWakeOnlyNonWaking);
    runCase("sched: diagnostics (name, remaining, count, max runtime)", testDiagnostics);
}

}  // namespace fwtest
