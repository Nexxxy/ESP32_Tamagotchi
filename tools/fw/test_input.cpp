// Tests of the button debouncer (src/core/input/debounce.h): one event per press, noise and
// bounces are filtered, no events on release or while held, initial state without an event.
// And of the hold detector (src/core/input/hold.h): fires once per grip of an exact button
// combination, restart after interruption, again only after release. And of the virtual buttons
// (src/core/input/virtual_buttons.h): the serial button commands and their hold timing.

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/input/debounce.h"
#include "src/core/input/hold.h"
#include "src/core/input/virtual_buttons.h"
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

    // ---- virtual buttons (virtual_buttons.h) ----

    runCase("virtual: a press is returned once", [] {
        input::VirtualButtons v(10);
        check(v.takePresses() == 0, "nothing at start");
        v.press(R);
        check(v.takePresses() == R, "press returned");
        check(v.takePresses() == 0, "and only once");
        v.press(L);
        v.press(M);
        check(v.takePresses() == (L | M), "two presses before a poll are merged");
        check(v.step() == 0, "a press is no hold");
    });

    runCase("virtual: a hold lasts exactly ceil(ms / pollMs) polls and gives no presses", [] {
        input::VirtualButtons v(10);
        v.hold(L | R, 100);
        check(v.takePresses() == 0, "no press events from a hold");
        int polls = 0;
        while (v.step() == (L | R)) ++polls;
        check(polls == 10, "100 ms at 10 ms = 10 polls");
        check(!v.holding(), "over");
        v.hold(M, 101);
        polls = 0;
        while (v.step() == M) ++polls;
        check(polls == 11, "101 ms rounds up to 11 polls");
        v.hold(M, 1);
        check(v.step() == M && v.step() == 0, "1 ms is one poll");
        v.hold(M, 0);
        check(v.step() == 0, "0 ms holds nothing");
        v.hold(0, 1000);
        check(v.step() == 0, "an empty mask holds nothing");
        v.hold(L, 1000);
        v.hold(0, 0);
        check(v.step() == 0, "a hold of nothing ends a running hold");
    });

    runCase("virtual: with the hold detector L+R 5 s fires once, 4.99 s does not", [] {
        input::VirtualButtons v(10);
        input::HoldDetector h(L | R, 5000);
        v.hold(L | R, 5000);
        int fired = 0, polls = 0;
        for (int i = 0; i < 700; ++i) {
            const uint8_t held = v.step();
            if (held != 0) ++polls;
            if (h.update(held, 10)) ++fired;
        }
        check(polls == 500, "exactly 500 polls with the buttons set");
        check(fired == 1, "fires once");

        input::VirtualButtons v2(10);
        input::HoldDetector h2(L | R, 5000);
        v2.hold(L | R, 4990);
        fired = 0;
        for (int i = 0; i < 700; ++i) {
            if (h2.update(v2.step(), 10)) ++fired;
        }
        check(fired == 0, "4.99 s does not fire");

        v2.hold(L | R, 5000);
        for (int i = 0; i < 700; ++i) {
            if (h2.update(v2.step(), 10)) ++fired;
        }
        check(fired == 1, "a second 5 s hold fires again (the release in between re-arms)");
    });

    runCase("virtual: parser, presses", [] {
        input::ButtonCommand c;
        check(input::parseButtonCommand(">L", c) && !c.isHold && c.mask == L, ">L");
        check(input::parseButtonCommand(">M", c) && !c.isHold && c.mask == M, ">M");
        check(input::parseButtonCommand(">R", c) && !c.isHold && c.mask == R, ">R");
        check(input::parseButtonCommand(">r", c) && !c.isHold && c.mask == R, "lower case");
        check(input::parseButtonCommand(">R  ", c) && !c.isHold && c.mask == R, "trailing blanks");
    });

    runCase("virtual: parser, holds", [] {
        input::ButtonCommand c;
        check(input::parseButtonCommand(">L+R 5s", c) && c.isHold && c.mask == (L | R) && c.holdMs == 5000, ">L+R 5s");
        check(input::parseButtonCommand(">R+L 5s", c) && c.isHold && c.mask == (L | R) && c.holdMs == 5000, "order does not matter");
        check(input::parseButtonCommand(">l+r 5S", c) && c.isHold && c.mask == (L | R) && c.holdMs == 5000, "case insensitive");
        check(input::parseButtonCommand(">L+R", c) && c.isHold && c.mask == (L | R) && c.holdMs == 5000, "combination without duration = 5 s");
        check(input::parseButtonCommand(">L+M+R", c) && c.isHold && c.mask == (L | M | R) && c.holdMs == 5000, "three keys");
        check(input::parseButtonCommand(">M 6s", c) && c.isHold && c.mask == M && c.holdMs == 6000, ">M 6s");
        check(input::parseButtonCommand(">M 6", c) && c.isHold && c.holdMs == 6000, "unit is optional");
        check(input::parseButtonCommand(">R 0.5s", c) && c.isHold && c.mask == R && c.holdMs == 500, "decimal point");
        check(input::parseButtonCommand(">R 4.99s", c) && c.holdMs == 4990, "4.99 s");
        check(input::parseButtonCommand(">R 0.001s", c) && c.holdMs == 1, "3 decimals");
        check(input::parseButtonCommand(">R 600s", c) && c.holdMs == 600000, "600 s is the maximum");
        check(input::parseButtonCommand(">R 12.5", c) && c.holdMs == 12500, "12.5");
    });

    runCase("virtual: parser, errors leave the result untouched", [] {
        input::ButtonCommand c;
        c.mask = 7;
        c.holdMs = 123;
        const char* bad[] = {"", ">", "L", "R", ">X", ">LL", ">L+L", ">L+", ">+L", ">L++R", ">L R", "> L", ">L+X", ">L,R", ">LR",
                             ">L 0s", ">L 0", ">L -1s", ">L 601s", ">L 600.001s", ">L 1.2345s", ">L 1.s", ">L .5s", ">L abc", ">L 5ss",
                             ">L 5 s", ">L 5s 6s", ">L 999999999999s", ">L 5m"};
        for (const char* text : bad) {
            check(!input::parseButtonCommand(text, c), std::string("rejected: '") + text + "'");
        }
        check(!input::parseButtonCommand(nullptr, c), "null");
        check(c.mask == 7 && c.holdMs == 123, "untouched after errors");
    });
}

}  // namespace fwtest
