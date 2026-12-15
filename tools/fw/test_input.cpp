// Tests of the button debouncer (src/core/input/debounce.h): one event per press, noise and
// bounces are filtered, no events on release or while held, initial state without an event.
// And of the hold detector (src/core/input/hold.h): fires once per grip of an exact button
// combination, restart after interruption, again only after release.

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/input/debounce.h"
#include "src/core/input/hold.h"
#include "tools/fw/test_util.h"

namespace fwtest {

namespace {

// Feeds a sample sequence ('1' = pressed, '0' = released); returns the number of events.
int feed(input::Debouncer& d, const std::string& samples) {
    int events = 0;
    for (char c : samples) {
        if (d.update(c == '1')) ++events;
    }
    return events;
}

}  // namespace

void inputCases() {
    runCase("input: a clean press gives one event after 3 samples", [] {
        input::Debouncer d;
        check(feed(d, "000") == 0, "released at start");
        check(!d.update(true), "1st pressed sample: no event yet");
        check(!d.update(true), "2nd pressed sample: no event yet");
        check(!d.pressed(), "not stable yet");
        check(d.update(true), "3rd pressed sample: event");
        check(d.pressed(), "stable pressed");
        check(feed(d, "1111111") == 0, "held: no further event (no auto repeat)");
    });

    runCase("input: release gives no event and a second press gives a second one", [] {
        input::Debouncer d;
        check(feed(d, "00111") == 1, "first press");
        check(feed(d, "000") == 0, "release: no event");
        check(!d.pressed(), "released again");
        check(feed(d, "111") == 1, "second press");
    });

    runCase("input: bounces shorter than 3 samples are filtered", [] {
        input::Debouncer d;
        check(feed(d, "0000") == 0, "released");
        check(feed(d, "1100110100") == 0, "short pulses give no event");
        check(!d.pressed(), "still released");
        check(feed(d, "1011011") == 0, "interrupted presses give no event");
        check(feed(d, "0101010101") == 0, "chatter gives no event");
    });

    runCase("input: bounces while pressing and releasing give exactly one event", [] {
        input::Debouncer d;
        feed(d, "000");
        check(feed(d, "1010111111") == 1, "press with bounce: one event");
        check(feed(d, "1101101111") == 0, "pressed state survives short dropouts");
        check(d.pressed(), "still pressed");
        check(feed(d, "0010001") == 0, "release with bounce: no event");
        check(!d.pressed(), "released");
    });

    runCase("input: held at boot does not count as a press", [] {
        input::Debouncer d;
        check(feed(d, "1111111") == 0, "no event while held from the start");
        check(d.pressed(), "state is pressed");
        check(feed(d, "000") == 0, "release: no event");
        check(feed(d, "111") == 1, "next press: event");
    });

    // ---- hold detector (hold.h): mask bits as buttons::mask(): L = 1, M = 2, R = 4 ----

    constexpr uint8_t L = 1, M = 2, R = 4;

    runCase("hold: fires exactly once when the hold time is reached", [] {
        input::HoldDetector h(L | R, 5000);
        check(!h.update(0, 10), "nothing held");
        check(!h.update(L | R, 10), "grip starts: no event");
        check(!h.update(L | R, 2000), "2.01 s: no event");
        check(!h.update(L | R, 2989), "4.999 s: no event");
        check(h.update(L | R, 1), "5.000 s: event");
        check(!h.update(L | R, 10), "still held: no second event");
        check(!h.update(L | R, 60000), "much longer: no second event");
    });

    runCase("hold: one long step reaches the hold time, no overflow on very long holds", [] {
        input::HoldDetector h(L | R, 5000);
        check(h.update(L | R, 5000), "one step of exactly the hold time fires");
        check(!h.update(L | R, 0xFFFFFFFFu), "huge step afterwards: silent");
        h.update(0, 10);
        check(h.update(L | R, 0xFFFFFFFFu), "huge step fires once");
        check(!h.update(L | R, 0xFFFFFFFFu), "and not again");
        h.update(0, 10);
        check(!h.update(L | R, 4000), "after release counts from zero (4 s)");
        check(h.update(L | R, 1000), "5 s");
    });

    runCase("hold: only the exact combination counts", [] {
        input::HoldDetector h(L | R, 5000);
        check(!h.update(L, 6000), "L alone does not fire");
        check(!h.update(R, 6000), "R alone does not fire");
        check(!h.update(M, 6000), "M alone does not fire");
        check(!h.update(L | M | R, 6000), "an extra button prevents the event");
        check(!h.update(L | M, 6000), "L+M does not fire");
        check(h.update(L | R, 5000), "exactly L+R fires");
    });

    runCase("hold: an interruption restarts the count", [] {
        input::HoldDetector h(L | R, 5000);
        check(!h.update(L | R, 4000), "4 s");
        check(!h.update(L, 10), "R released");
        check(!h.update(L | R, 4000), "4 s again: not fired (count restarted)");
        check(!h.update(L | R, 900), "4.9 s");
        check(h.update(L | R, 100), "5 s since the new grip");
        check(!h.update(L | R | M, 6000), "extra button after firing: silent");
        check(!h.update(L | R, 4000), "regrip: counts from zero");
        check(h.update(L | R, 1000), "fires again after a release in between");
    });

    runCase("hold: fires again only after release", [] {
        input::HoldDetector h(L | R, 1000);
        check(h.update(L | R, 1000), "first grip");
        check(!h.update(L | R, 1000), "held on: silent");
        check(!h.update(0, 1000), "released");
        check(h.update(L | R, 1000), "second grip fires");
    });

    runCase("hold: other masks, empty mask and reset", [] {
        input::HoldDetector m(M, 6000);
        check(!m.update(M, 5999), "M alone, 5.999 s");
        check(m.update(M, 1), "M alone, 6 s");
        input::HoldDetector none(0, 100);
        check(!none.update(0, 1000), "empty mask never fires");
        input::HoldDetector h(L | R, 1000);
        check(!h.update(L | R, 900), "0.9 s");
        h.reset();
        check(!h.update(L | R, 900), "after reset: 0.9 s again");
        check(h.update(L | R, 100), "1 s");
        h.reset();
        check(h.update(L | R, 1000), "reset also re-arms a fired grip");
    });
}

}  // namespace fwtest
