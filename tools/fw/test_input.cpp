// Tests of the button debouncer (src/core/input/debounce.h): one event per press, noise and
// bounces are filtered, no events on release or while held, initial state without an event.

#include <string>
#include <vector>

#include "src/core/input/debounce.h"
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
}

}  // namespace fwtest
