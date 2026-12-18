// PC simulator version of the power module: "waiting" serves the window and the console (pchost::pump). Light sleep is a wait that ends
// at a key press (cause Button), a console line (cause Uart) or when the time is up (cause Timer); the chip's sleep itself is not
// emulated. In virtual time (headless scripts) a wait does not take real time: it moves the simulated time on.
#include "src/hal/power.h"

#include <algorithm>
#include <cmath>

#include "src/platform/pchost.h"

namespace power {

namespace {

constexpr uint32_t kSleepSliceRealMs = 50;  // longest real wait while sleeping, so that events and the pause key are seen

// Real milliseconds that a wait of ms simulated milliseconds takes (at least 1 while something is to wait for).
uint32_t realMsFor(uint32_t simMs) {
    if (simMs == 0) return 0;
    const double real = std::ceil(static_cast<double>(simMs) / pchost::speed());
    return real < 1.0 ? 1u : static_cast<uint32_t>(real);
}

}  // namespace

void idle(uint32_t ms) {
    if (ms > kMaxIdleMs) ms = kMaxIdleMs;
    if (pchost::isVirtual()) {
        pchost::advanceVirtual(static_cast<uint64_t>(ms) * 1000);
        return;
    }
    pchost::pump(pchost::paused() ? 10u : realMsFor(ms));
}

const char* wakeCauseName(WakeCause cause) {
    switch (cause) {
        case WakeCause::Button: return "button";
        case WakeCause::Uart: return "uart";
        case WakeCause::Timer: return "timer";
        case WakeCause::Other: return "other";
    }
    return "other";
}

WakeCause lightSleep(uint32_t maxMs) {
    if (maxMs == 0) return WakeCause::Timer;  // a waking timer is due already
    pchost::clearWake();
    if (pchost::keyMask() != 0) return WakeCause::Button;  // a key that is down wakes at once (level wakeup)
    if (pchost::consoleAvailable() > 0) return WakeCause::Uart;

    if (pchost::isVirtual()) {
        // Nothing can arrive while we wait: move the time on (by the timer, at most 1 s when there is none).
        pchost::advanceVirtual(maxMs == kNoTimer ? 1000ULL * 1000 : static_cast<uint64_t>(maxMs) * 1000);
        return WakeCause::Timer;
    }

    const uint64_t target = maxMs == kNoTimer ? UINT64_MAX : pchost::nowUs() + static_cast<uint64_t>(maxMs) * 1000;
    for (;;) {
        if (pchost::wakeByKey()) {
            pchost::clearWake();
            return WakeCause::Button;
        }
        if (pchost::wakeByConsole() || pchost::consoleAvailable() > 0) {
            pchost::clearWake();
            return WakeCause::Uart;
        }
        const uint64_t now = pchost::nowUs();
        if (now >= target) return WakeCause::Timer;
        uint32_t wait = kSleepSliceRealMs;
        if (!pchost::paused() && target != UINT64_MAX) {
            const uint32_t need = realMsFor(static_cast<uint32_t>(std::min<uint64_t>((target - now + 999) / 1000, 0xFFFFFFFEu)));
            if (need < wait) wait = need;
        }
        pchost::pump(wait);
    }
}

}  // namespace power
