#include "src/core/sched/sched.h"

namespace sched {

namespace {

constexpr uint32_t kGenMask = 0x00FFFFFFu;
constexpr uint64_t kUsPerMs = 1000;

}  // namespace

// ---- creation ---------------------------------------------------------------------------

Handle Scheduler::after(uint32_t delayMs, Callback cb, void* ctx, const Options& o) {
    return create(Kind::OneShot, delayMs, 0, cb, nullptr, ctx, o);
}

Handle Scheduler::every(uint32_t periodMs, Callback cb, void* ctx, const Options& o) {
    return create(Kind::Periodic, periodMs, periodMs, cb, nullptr, ctx, o);
}

Handle Scheduler::toggle(uint32_t firstMs, uint32_t secondMs, ToggleCallback tcb, void* ctx,
                         const Options& o) {
    return create(Kind::Toggle, firstMs, secondMs, nullptr, tcb, ctx, o);
}

Handle Scheduler::create(Kind kind, uint32_t firstMs, uint32_t secondMs, Callback cb,
                         ToggleCallback tcb, void* ctx, const Options& o) {
    if (cb == nullptr && tcb == nullptr) {
        errors_++;
        return kInvalidHandle;
    }
    int slot = -1;
    for (int i = 0; i < kMaxTimers; ++i) {
        if (!slots_[i].used) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        errors_++;
        return kInvalidHandle;
    }

    if (kind != Kind::OneShot) {   // a zero interval would never leave the past
        if (firstMs == 0) firstMs = 1;
        if (secondMs == 0) secondMs = 1;
    }
    Slot& s = slots_[slot];
    const uint32_t gen = s.gen;
    s = Slot();
    s.gen = gen;
    s.cb = cb;
    s.tcb = tcb;
    s.ctx = ctx;
    s.name = o.name != nullptr ? o.name : "";
    s.kind = kind;
    s.priority = o.priority;
    s.group = o.group;
    s.wakes = o.wakes;
    s.used = true;
    s.seq = seq_++;
    s.intervalUs[0] = static_cast<uint64_t>(firstMs) * kUsPerMs;
    s.intervalUs[1] = static_cast<uint64_t>(secondMs) * kUsPerMs;
    s.due = now_() + static_cast<uint64_t>(o.offsetMs) * kUsPerMs + s.intervalUs[0];
    s.pending = true;
    s.armedRun = runId_;

    active_++;
    if (active_ > highWater_) highWater_ = active_;
    return handleOf(slot);
}

// ---- handles ----------------------------------------------------------------------------

Handle Scheduler::handleOf(int slot) const {
    return (slots_[slot].gen << 8) | static_cast<uint32_t>(slot);
}

int Scheduler::find(Handle h) const {
    if (h == kInvalidHandle) return -1;
    const uint32_t slot = h & 0xFFu;
    if (slot >= static_cast<uint32_t>(kMaxTimers)) return -1;
    const Slot& s = slots_[slot];
    if (!s.used || s.gen != (h >> 8)) return -1;
    return static_cast<int>(slot);
}

void Scheduler::release(int slot) {
    Slot& s = slots_[slot];
    s.used = false;
    s.pending = false;
    s.gen = (s.gen + 1) & kGenMask;
    if (s.gen == 0) s.gen = 1;   // 0 would make slot 0 look like kInvalidHandle
    active_--;
}

bool Scheduler::cancel(Handle h) {
    const int slot = find(h);
    if (slot < 0) return false;
    release(slot);
    return true;
}

int Scheduler::cancelGroup(uint8_t group) {
    if (group == 0) return 0;
    int n = 0;
    for (int i = 0; i < kMaxTimers; ++i) {
        if (slots_[i].used && slots_[i].group == group) {
            release(i);
            n++;
        }
    }
    return n;
}

// ---- re-arming --------------------------------------------------------------------------

void Scheduler::arm(Slot& s, uint64_t now) {
    s.state = false;
    s.due = now + s.intervalUs[0];
    s.pending = true;
    s.armedRun = runId_;   // does not fire again inside the current run()
}

bool Scheduler::restart(Handle h) {
    const int slot = find(h);
    if (slot < 0) return false;
    arm(slots_[slot], now_());
    return true;
}

bool Scheduler::restart(Handle h, uint32_t intervalMs) {
    const int slot = find(h);
    if (slot < 0) return false;
    Slot& s = slots_[slot];
    if (s.kind == Kind::Toggle) return false;
    if (s.kind == Kind::Periodic && intervalMs == 0) intervalMs = 1;
    s.intervalUs[0] = s.intervalUs[1] = static_cast<uint64_t>(intervalMs) * kUsPerMs;
    arm(s, now_());
    return true;
}

// Fixed rate: next due = last due + interval. If that is still not in the future, whole
// cycles (both intervals) are skipped arithmetically and the rest is stepped, so missed runs
// collapse into one and the grid of due times is kept (no drift). A toggle timer ends up in
// the state that belongs to the current time.
void Scheduler::advance(Slot& s, uint64_t now) {
    const uint64_t cycle = s.intervalUs[0] + s.intervalUs[1];
    do {
        s.state = !s.state;
        s.due += s.intervalUs[s.state ? 1 : 0];
        if (s.due <= now) s.due += ((now - s.due) / cycle) * cycle;
    } while (s.due <= now);
}

// ---- running ----------------------------------------------------------------------------

bool Scheduler::before(const Slot& a, const Slot& b) {
    if (a.due != b.due) return a.due < b.due;
    if (a.priority != b.priority) return a.priority > b.priority;
    return a.seq < b.seq;
}

void Scheduler::fire(int slot, uint64_t now) {
    Slot& s = slots_[slot];
    const uint32_t gen = s.gen;
    const Callback cb = s.cb;
    const ToggleCallback tcb = s.tcb;
    void* const ctx = s.ctx;

    s.runCount++;
    if (s.kind == Kind::OneShot) {
        s.pending = false;   // stays alive during the callback so it can restart itself
    } else {
        advance(s, now);     // before the callback: it may restart or cancel this timer
    }
    const bool state = s.state;

    const uint64_t t0 = now_();
    if (tcb != nullptr) tcb(ctx, state);
    else cb(ctx);
    const uint64_t t1 = now_();

    if (s.gen != gen) return;   // cancelled inside the callback (the slot may be reused)
    const uint64_t dt = t1 > t0 ? t1 - t0 : 0;
    const uint32_t dtUs = dt > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<uint32_t>(dt);
    if (dtUs > s.maxRunUs) s.maxRunUs = dtUs;
    if (s.kind == Kind::OneShot && !s.pending) release(slot);
}

uint32_t Scheduler::run() {
    if (running_) return 0;
    running_ = true;
    ++runId_;
    const uint64_t now = now_();
    uint32_t executed = 0;
    for (;;) {
        int best = -1;
        for (int i = 0; i < kMaxTimers; ++i) {
            const Slot& s = slots_[i];
            if (!s.used || !s.pending || s.armedRun == runId_ || s.due > now) continue;
            if (best < 0 || before(s, slots_[best])) best = i;
        }
        if (best < 0) break;
        fire(best, now);
        executed++;
    }
    running_ = false;
    return executed;
}

uint32_t Scheduler::remainingMs(uint64_t due, uint64_t now) {
    if (due <= now) return 0;
    const uint64_t ms = (due - now + kUsPerMs - 1) / kUsPerMs;
    return ms >= kNever ? kNever - 1 : static_cast<uint32_t>(ms);
}

uint32_t Scheduler::nextWakeMs(bool wakingOnly) const {
    bool found = false;
    uint64_t due = 0;
    for (int i = 0; i < kMaxTimers; ++i) {
        const Slot& s = slots_[i];
        if (!s.used || !s.pending || (wakingOnly && !s.wakes)) continue;
        if (!found || s.due < due) {
            due = s.due;
            found = true;
        }
    }
    return found ? remainingMs(due, now_()) : kNever;
}

// ---- diagnostics ------------------------------------------------------------------------

void Scheduler::fillInfo(int slot, TimerInfo& out) const {
    const Slot& s = slots_[slot];
    out.handle = handleOf(slot);
    out.name = s.name;
    out.kind = s.kind;
    out.priority = s.priority;
    out.group = s.group;
    out.wakes = s.wakes;
    out.state = s.kind == Kind::Toggle && s.state;
    out.pending = s.pending;
    out.remainingMs = s.pending ? remainingMs(s.due, now_()) : 0;
    out.runCount = s.runCount;
    out.maxRunUs = s.maxRunUs;
}

bool Scheduler::info(Handle h, TimerInfo& out) const {
    const int slot = find(h);
    if (slot < 0) return false;
    fillInfo(slot, out);
    return true;
}

bool Scheduler::infoAtSlot(int slot, TimerInfo& out) const {
    if (slot < 0 || slot >= kMaxTimers || !slots_[slot].used) return false;
    fillInfo(slot, out);
    return true;
}

}  // namespace sched
