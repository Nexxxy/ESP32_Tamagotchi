// Scheduler "MicroTimerLib 2": software timers in a fixed pool, run from the main loop.
// Platform neutral (no Arduino/IDF, no heap, no exceptions); the time source is injected.
//
//   sched::Scheduler s(&nowUs);                    // nowUs(): uint64_t microseconds
//   s.every(1000, &tick, ctx);                     // every second, fixed rate
//   while (true) { s.run(); wait(s.nextWakeMs()); }
//
// Real time only: there is no time-base parameter. Jumps in time (tests, "time warp") are
// done by the caller through the injected clock.
//
// Rules:
//  - Pool of kMaxTimers slots. A Handle is slot + generation; a stale or invalid handle is
//    a harmless no-op. A full pool returns kInvalidHandle and counts an error.
//  - Equal due time: the higher priority runs first, then the older timer (creation order).
//  - Periodic timers run at a fixed rate: next due = last due + period. Missed runs are
//    collapsed into one run (the next due lies in the future again).
//  - All calls are allowed inside callbacks, including on the running timer itself. A timer
//    created or restarted during run() first fires in the NEXT run() call.
//  - A one-shot timer stays valid (and restartable) during its callback and is freed
//    afterwards unless the callback restarted it.
//  - Durations are milliseconds (uint32_t); internally everything is 64 bit microseconds.
#pragma once

#include <cstddef>
#include <cstdint>

namespace sched {

constexpr int kMaxTimers = 32;

using TimeSource = uint64_t (*)();         // monotonic, microseconds
using Callback = void (*)(void* ctx);
// Toggle timers: state is the state just entered (false = first interval running,
// true = second interval running).
using ToggleCallback = void (*)(void* ctx, bool state);

using Handle = uint32_t;                   // slot (8 bit) + generation (24 bit)
constexpr Handle kInvalidHandle = 0;

constexpr uint32_t kNever = 0xFFFFFFFFu;   // nextWakeMs() result when nothing is due

enum class Kind : uint8_t { OneShot, Periodic, Toggle };

struct Options {
    const char* name = "";   // for diagnostics only (must outlive the timer; use literals)
    uint8_t priority = 0;    // higher value runs first at equal due time
    uint8_t group = 0;       // 0 = no group; see cancelGroup()
    bool wakes = false;      // only waking timers count for nextWakeMs(true)
    uint32_t offsetMs = 0;   // added to the first due time
};

struct TimerInfo {
    Handle handle = kInvalidHandle;
    const char* name = "";
    Kind kind = Kind::OneShot;
    uint8_t priority = 0;
    uint8_t group = 0;
    bool wakes = false;
    bool state = false;         // toggle timers: current interval (false = first)
    bool pending = false;       // false: one-shot currently inside its own callback
    uint32_t remainingMs = 0;   // until due, 0 if overdue or not pending
    uint32_t runCount = 0;
    uint32_t maxRunUs = 0;      // longest callback runtime
};

class Scheduler {
public:
    explicit Scheduler(TimeSource now) : now_(now) {}

    // Runs once after delayMs (+ options.offsetMs).
    Handle after(uint32_t delayMs, Callback cb, void* ctx, const Options& o = Options());
    // Runs every periodMs; first run at now + offsetMs + periodMs. periodMs 0 counts as 1.
    Handle every(uint32_t periodMs, Callback cb, void* ctx, const Options& o = Options());
    // Alternates two intervals (blinking): first run after firstMs, then secondMs, then
    // firstMs again, ... Each run gets the state just entered.
    Handle toggle(uint32_t firstMs, uint32_t secondMs, ToggleCallback cb, void* ctx,
                  const Options& o = Options());

    // Stops and frees the timer. False for an invalid/stale handle.
    bool cancel(Handle h);
    // Cancels all timers of a group (group 0 = none, does nothing). Returns the count.
    int cancelGroup(uint8_t group);
    // Re-arms from now with the stored interval(s); a toggle timer starts in state false.
    bool restart(Handle h);
    // Re-arms from now with a new interval (one-shot and periodic only).
    bool restart(Handle h, uint32_t intervalMs);

    // Runs all timers that are due now, in order (due time, priority, creation).
    // Returns the number of callbacks executed.
    uint32_t run();

    // Milliseconds until the next due timer, rounded up; 0 if one is overdue; kNever if
    // there is none. With wakingOnly only timers with options.wakes count.
    uint32_t nextWakeMs(bool wakingOnly = false) const;

    // Diagnostics
    bool valid(Handle h) const { return find(h) >= 0; }
    bool info(Handle h, TimerInfo& out) const;
    bool infoAtSlot(int slot, TimerInfo& out) const;   // false if the slot is free
    int activeCount() const { return active_; }
    int highWater() const { return highWater_; }       // most timers alive at once
    uint32_t errors() const { return errors_; }        // pool full, missing callback
    uint64_t nowUs() const { return now_(); }

private:
    struct Slot {
        Callback cb = nullptr;
        ToggleCallback tcb = nullptr;
        void* ctx = nullptr;
        const char* name = "";
        uint64_t due = 0;           // end of the running interval
        uint64_t intervalUs[2] = {0, 0};
        uint32_t seq = 0;           // creation order, tie-breaker
        uint32_t armedRun = 0;      // run() id in which the timer was (re)armed
        uint32_t runCount = 0;
        uint32_t maxRunUs = 0;
        uint32_t gen = 1;           // 24 bit, never 0
        Kind kind = Kind::OneShot;
        uint8_t priority = 0;
        uint8_t group = 0;
        bool used = false;
        bool pending = false;       // has a due time
        bool wakes = false;
        bool state = false;
    };

    Handle create(Kind kind, uint32_t firstMs, uint32_t secondMs, Callback cb, ToggleCallback tcb,
                  void* ctx, const Options& o);
    int find(Handle h) const;
    Handle handleOf(int slot) const;
    void release(int slot);
    void arm(Slot& s, uint64_t now);
    void advance(Slot& s, uint64_t now);
    void fire(int slot, uint64_t now);
    static uint32_t remainingMs(uint64_t due, uint64_t now);
    static bool before(const Slot& a, const Slot& b);
    void fillInfo(int slot, TimerInfo& out) const;

    TimeSource now_;
    Slot slots_[kMaxTimers];
    int active_ = 0;
    int highWater_ = 0;
    uint32_t errors_ = 0;
    uint32_t seq_ = 0;
    uint32_t runId_ = 0;
    bool running_ = false;      // run() is active (it does not nest)
};

}  // namespace sched
