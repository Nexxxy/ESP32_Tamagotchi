// Tests of the button debouncer (src/core/input/debounce.h): one event per press, noise and
// bounces are filtered, no events on release or while held, initial state without an event.
// And of the hold detector (src/core/input/hold.h): fires once per grip of an exact button
// combination, restart after interruption, again only after release. And of the virtual buttons
// (src/core/input/virtual_buttons.h): the serial button commands and their hold timing. And of the single press
// counted on release (src/core/input/single_press.h) fed by debouncers like src/hal/buttons.cpp does. And of the fast
// sampling of the minigames (src/core/input/fast_buttons.h): press at once, release after 20 ms, virtual buttons in real
// time, the swallowing of what is still held at the end.

#include <cstdint>
#include <string>
#include <vector>

#include "src/core/input/debounce.h"
#include "src/core/input/fast_buttons.h"
#include "src/core/input/hold.h"
#include "src/core/input/single_press.h"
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

// Three debouncers and the single-press logic like src/hal/buttons.cpp. A step is one poll; the raw state of the buttons is a
// digit '0'..'7' (mask bits L = 1, M = 2, R = 4). run() returns the single presses as a string of the returned masks of the
// polls that reported one, e.g. "1" or "14" (L, then R).
struct Pad {
    input::Debouncer d[3];
    input::SinglePress sp;

    uint8_t step(uint8_t raw) {
        uint8_t held = 0;
        bool anyDown = false;
        for (int i = 0; i < 3; ++i) {
            const bool low = (raw >> i & 1) != 0;
            d[i].update(low);
            if (d[i].pressed()) held |= static_cast<uint8_t>(1u << i);
            if (low || d[i].pressed()) anyDown = true;
        }
        return sp.update(held, anyDown);
    }

    std::string run(const std::string& raws) {
        std::string out;
        for (char c : raws) {
            const uint8_t p = step(static_cast<uint8_t>(c - '0'));
            if (p != 0) out += static_cast<char>('0' + p);
        }
        return out;
    }
};

std::string rep(char c, int n) { return std::string(static_cast<size_t>(n), c); }

// Feeds raw states ('0'..'7', one per sample) into the fast sampling; returns the presses of each sample that had one.
std::string fastRun(input::FastButtons& f, const std::string& raws) {
    std::string out;
    for (char c : raws) {
        f.sample(static_cast<uint8_t>(c - '0'));
        const uint8_t p = f.takePressed();
        if (p != 0) out += static_cast<char>('0' + p);
    }
    return out;
}

// The hand-over to the normal path and its polls: debouncers, single press, blocked buttons, as src/hal/buttons.cpp.
struct AfterFast {
    input::Debouncer d[3];
    input::SinglePress single;
    input::BlockedKeys blocked;
    uint8_t held = 0;

    std::string run(const std::string& raws) {
        std::string out;
        for (char c : raws) {
            const uint8_t raw = static_cast<uint8_t>(c - '0');
            uint8_t debounced = 0;
            bool anyDown = false;
            for (int i = 0; i < 3; ++i) {
                const bool low = (raw >> i & 1) != 0;
                d[i].update(low);
                if (d[i].pressed()) debounced |= static_cast<uint8_t>(1u << i);
                if (low || d[i].pressed()) anyDown = true;
            }
            held = blocked.filter(debounced);
            const uint8_t p = single.update(held, anyDown);
            if (p != 0) out += static_cast<char>('0' + p);
        }
        return out;
    }
};

// A whole driver poll (input::pollButtons) with no real debouncing: the real buttons are given as a held mask. run() does n polls and
// returns the single presses reported, as Pad::run().
struct Driver {
    input::SinglePress single;
    input::VirtualButtons virt{10};
    uint8_t virtualHeld = 0;

    std::string run(int n, uint8_t real = 0) {
        std::string out;
        for (int i = 0; i < n; ++i) {
            const uint8_t p = input::pollButtons(single, virt, real, real != 0, virtualHeld);
            if (p != 0) out += static_cast<char>('0' + p);
        }
        return out;
    }
};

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

    runCase("hold: elapsedMs counts the time held for a progress display, fired() tells the grip is done", [] {
        input::HoldDetector h(L | R, 6000);
        check(h.elapsedMs() == 0 && h.holdMs() == 6000 && !h.fired(), "fresh: nothing held");
        h.update(L | R, 500);
        check(h.elapsedMs() == 500 && !h.fired(), "0.5 s held");
        h.update(L | R, 1500);
        check(h.elapsedMs() == 2000, "2 s held");
        h.update(L, 10);
        check(h.elapsedMs() == 0 && !h.fired(), "another button state: back to 0");
        h.update(L | R, 5999);
        check(h.elapsedMs() == 5999 && !h.fired(), "5.999 s: not done");
        check(h.update(L | R, 1) && h.elapsedMs() == 6000 && h.fired(), "6 s: fires, saturated at the hold time");
        h.update(L | R, 60000);
        check(h.elapsedMs() == 6000 && h.fired(), "stays saturated and fired while held");
        h.update(0, 10);
        check(h.elapsedMs() == 0 && !h.fired(), "released: 0 again");
        h.update(L | R, 1000);
        h.reset();
        check(h.elapsedMs() == 0, "reset: 0");
        input::HoldDetector off(0, 100);
        off.update(0, 500);
        check(off.elapsedMs() == 0, "an empty mask never counts");
    });

    runCase("hold: M held 6 s with the swallow of the app gives no single press on release", [] {
        // The reset: M held for 6 s fires the hold; the app swallows the grip, so releasing M (a single press of M, however long it was
        // held) does not count as a press (it would pick the cat egg on the egg selection the reset leads to).
        Pad p;
        input::HoldDetector h(M, 6000);
        p.run("000");
        std::string singles;
        int fired = 0;
        auto feedStep = [&](uint8_t raw) {
            const uint8_t s = p.step(raw);
            if (s != 0) singles += static_cast<char>('0' + s);
            const uint8_t held = p.d[1].pressed() ? M : 0;
            if (h.update(held, 10)) {
                ++fired;
                p.sp.swallow();
            }
        };
        for (int i = 0; i < 650; ++i) feedStep(M);  // 6.5 s: the hold fires at 6 s
        for (int i = 0; i < 6; ++i) feedStep(0);
        check(fired == 1, "the hold fires once");
        check(singles.empty(), "the release after the hold is no single press");
        for (int i = 0; i < 4; ++i) feedStep(M);
        for (int i = 0; i < 4; ++i) feedStep(0);
        check(singles == "2", "the next short press of M counts again");
        // A release before the 6 s is a single press (the app cancels the question with it).
        Pad q;
        input::HoldDetector hq(M, 6000);
        q.run("000");
        std::string early;
        for (int i = 0; i < 300; ++i) {
            const uint8_t s = q.step(M);
            hq.update(q.d[1].pressed() ? M : 0, 10);
            if (s != 0) early += static_cast<char>('0' + s);
        }
        check(hq.elapsedMs() > 2900 && !hq.fired(), "3 s held: progress, not done");
        for (int i = 0; i < 6; ++i) {
            const uint8_t s = q.step(0);
            hq.update(q.d[1].pressed() ? M : 0, 10);
            if (s != 0) early += static_cast<char>('0' + s);
        }
        check(early == "2" && hq.elapsedMs() == 0, "early release: a single press of M, the progress is back to 0");
    });

    // ---- single press on release (single_press.h) ----

    runCase("single: a press counts on release, not on press, whatever the length", [] {
        Pad p;
        check(p.run("0000") == "", "released at start");
        check(p.run("1111") == "", "pressed (debounced): nothing yet");
        check(p.run("11") == "", "still held: nothing");
        check(p.run("000") == "1", "released: L counts once");
        check(p.run("0000") == "", "and not again");
        Pad q;
        q.run("000");
        check(q.run(rep('2', 1000)) == "", "10 s held: nothing while down");
        check(q.run("000") == "2", "released after a long hold: M counts (any length)");
        Pad r;
        r.run("000");
        check(r.run("4444") == "" && r.run("000") == "4", "R, short press");
        check(r.run("0000") == "", "nothing more");
    });

    runCase("single: a tap shorter than the debounce time and bounces give no press", [] {
        Pad p;
        p.run("000");
        check(p.run("0110100110000") == "", "short pulses: nothing");
        check(p.run("1111") == "" && p.run("000") == "1", "a real press after the noise still counts");
    });

    runCase("single: bounces on release give exactly one press", [] {
        Pad p;
        p.run("000");
        check(p.run("111111") == "", "pressed");
        check(p.run("1101101") == "", "dropouts while held: nothing");
        check(p.run("0010001") == "1", "release with bounce: one press");
        check(p.run("000") == "", "and no second one");
    });

    runCase("single: L+R in one grip gives no single press (and the hold detector fires)", [] {
        Pad p;
        input::HoldDetector h(L | R, 5000);
        p.run("000");
        int fired = 0;
        std::string singles;
        auto feedStep = [&](uint8_t raw) {
            const uint8_t s = p.step(raw);
            if (s != 0) singles += static_cast<char>('0' + s);
            uint8_t held = 0;
            for (int i = 0; i < 3; ++i) {
                if (p.d[i].pressed()) held |= static_cast<uint8_t>(1u << i);
            }
            if (h.update(held, 10)) ++fired;
        };
        for (int i = 0; i < 3; ++i) feedStep(L);  // L first, 30 ms before R
        for (int i = 0; i < 600; ++i) feedStep(L | R);
        for (int i = 0; i < 3; ++i) feedStep(R);  // L released first
        for (int i = 0; i < 6; ++i) feedStep(0);
        check(singles.empty(), "no single press from either button");
        check(fired == 1, "the hold fires once at 5 s");
    });

    runCase("single: overlapping grips of two buttons give none, later presses count again", [] {
        Pad p;
        p.run("000");
        check(p.run("1111" "3333" "2222" "000") == "", "L down, M down, L up, M up: none");
        check(p.run("2222" "6666" "4444" "000") == "", "M, then R while M down: none");
        check(p.run("7777" "000") == "", "all three at once: none");
        check(p.run("1111" "000") == "1", "a clean press afterwards counts");
    });

    runCase("single: presses one after the other are separate grips", [] {
        Pad p;
        p.run("000");
        check(p.run("1111" "000" "2222" "000" "4444" "000") == "124", "L, M, R in turn");
        check(p.run("1111" "000" "1111" "000") == "11", "the same button twice");
    });

    runCase("single: the press that woke the device is swallowed, also on release", [] {
        Pad p;
        p.run("000");
        p.sp.swallow();                            // the wake: the button is still down, not yet debounced
        check(p.run("1111111") == "", "the waking press: nothing while down");
        check(p.run("000") == "", "release of the waking press: nothing");
        check(p.run("1111" "000") == "1", "the next press counts");
    });

    runCase("single: swallow before the button is debounced, or after it was released", [] {
        Pad p;
        p.run("000");
        p.sp.swallow();
        check(p.run("11" "0000") == "", "released before it was debounced: nothing");
        check(p.run("1111" "000") == "1", "the swallow is spent, the next press counts");
        Pad q;
        q.run("000");
        q.sp.swallow();
        check(q.run("000") == "", "no button down at the next poll: no effect");
        check(q.run("1111" "000") == "1", "the next press counts");
    });

    runCase("single: a button held while booting does not count", [] {
        Pad p;
        check(p.run("1111111") == "", "held from the start");
        check(p.run("000") == "", "release: nothing");
        check(p.run("1111" "000") == "1", "next press counts");
        Pad q;
        check(q.run("3333333" "000") == "", "two buttons held at boot: nothing");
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

    runCase("virtual: the end of a hold of one button counts as one press (F10), whatever the length", [] {
        for (const uint8_t key : {L, M, R}) {
            Driver d;
            d.run(1);
            d.virt.hold(key, 3500);
            check(d.run(350) == "" && d.virtualHeld == key, "held: no press yet");
            check(d.run(1) == std::string(1, static_cast<char>('0' + key)) && d.virtualHeld == 0, "released: the key counts");
            check(d.run(100) == "", "and only once");
        }
        Driver e;
        e.run(1);
        e.virt.hold(M, 60000);
        check(e.run(6000) == "" && e.run(5) == "2", "also after a very long hold");
        e.virt.hold(M, 3000);
        e.run(100);
        e.virt.hold(0, 0);
        check(e.run(5) == "2", "ending a hold early is a release too");
    });

    runCase("virtual: a press without a duration counts at once, a hold of a combination gives none", [] {
        Driver d;
        d.run(1);
        d.virt.press(R);
        check(d.run(1) == "4", "at once");
        check(d.run(10) == "", "once");
        d.virt.hold(L | R, 5000);
        check(d.run(600) == "", "L+R: no press, also not on release");
    });

    runCase("virtual: a second button during a hold, as with real buttons: no press at all", [] {
        Driver d;
        d.run(1);
        d.virt.hold(M, 1000);
        d.run(10);
        d.virt.press(R);
        check(d.run(200) == "", "virtual press of R during the hold of M");
        d.virt.hold(M, 1000);
        d.run(10);
        check(d.run(10, L) == "" && d.run(200) == "", "a real L during the hold of M");
        d.virt.hold(M, 1000);
        d.run(10);
        d.virt.hold(L, 500);
        check(d.run(200) == "", "a second hold takes over before the first is released");
        d.virt.press(R);
        check(d.run(1) == "4", "a press afterwards counts");
    });

    runCase("virtual: swallow drops the press of a hold, also after its last poll (the 6 s reset)", [] {
        Driver d;
        input::HoldDetector h(M, 6000);
        d.run(1);
        d.virt.hold(M, 6000);
        std::string singles;
        int fired = 0;
        for (int i = 0; i < 700; ++i) {
            singles += d.run(1);
            if (h.update(d.virtualHeld, 10)) {
                ++fired;
                d.single.swallow();
            }
        }
        check(fired == 1, "the hold fires once, on the last poll");
        check(singles.empty(), "no press afterwards");
        d.virt.hold(M, 100);
        check(d.run(20) == "2", "the next hold counts again");
    });

    runCase("virtual: swallow (the wake) keeps virtual presses and has no effect without a button down", [] {
        Driver d;
        d.run(1);
        d.single.swallow();
        d.virt.press(L);
        check(d.run(1) == "1", "a virtual press still counts");
        d.virt.hold(M, 100);
        check(d.run(20) == "2", "a hold started later counts");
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

    // ---- fast sampling of the minigames (fast_buttons.h) ----

    runCase("fast: the first low sample is a press and held at once", [] {
        input::FastButtons f;
        f.reset(0);
        check(fastRun(f, "000") == "" && f.held() == 0, "nothing");
        f.sample(M);
        check(f.held() == M && f.takePressed() == M, "one sample: pressed and held");
        check(f.takePressed() == 0 && f.held() == M, "a press is taken once");
        check(fastRun(f, rep('2', 100)) == "", "held: no repeat");
    });

    runCase("fast: released only after 20 ms high, bounces give no second press", [] {
        static_assert(input::FastButtons::kReleaseSamples == 4, "4 samples of 5 ms");
        input::FastButtons f;
        f.reset(0);
        check(fastRun(f, "2") == "2", "press");
        fastRun(f, "000");
        check(f.held() == M, "15 ms high: still held");
        fastRun(f, "0");
        check(f.held() == 0, "20 ms high: released");
        check(fastRun(f, "2020002000220") == "2", "bouncing press: one press");
        check(f.held() == M, "a short dropout does not release");
        fastRun(f, "0020002000");
        check(f.held() == M, "bouncing release: still held");
        check(fastRun(f, "0000") == "" && f.held() == 0, "then released without a second press");
        check(fastRun(f, "2") == "2", "the next press counts");
    });

    runCase("fast: several buttons are independent", [] {
        input::FastButtons f;
        f.reset(0);
        check(fastRun(f, "1") == "1" && f.held() == L, "L");
        check(fastRun(f, "5") == "4" && f.held() == (L | R), "R while L is held");
        check(fastRun(f, "7777") == "2" && f.held() == (L | M | R), "M, too");
        check(fastRun(f, "2222") == "" && f.held() == M, "L and R released, M stays");
        check(fastRun(f, "0000") == "" && f.held() == 0, "all up");
        check(fastRun(f, "7") == "7", "all three at once");
    });

    runCase("fast: a button held at the start is held, but no press; presses add up until taken", [] {
        input::FastButtons f;
        f.reset(M);
        check(f.held() == M && f.takePressed() == 0, "held without a press");
        check(fastRun(f, "222") == "", "still none");
        fastRun(f, "0000");
        check(f.held() == 0, "released");
        f.sample(L);
        f.sample(R | L);
        check(f.takePressed() == (L | R), "two presses before they are taken");
        f.reset(0);
        check(f.held() == 0 && f.takePressed() == 0, "reset forgets everything");
    });

    runCase("fast: virtual press is pressed once and held for at least one game step", [] {
        input::FastVirtual v;
        uint8_t held = 0, pressed = 0;
        auto take = [&](uint64_t us) {
            held = 0;
            pressed = 0;
            v.take(us, held, pressed);
        };
        v.press(M, 1000);
        take(1000);
        check(held == M && pressed == M, "at once");
        take(2000);
        check(held == M && pressed == 0, "held on, not pressed again");
        take(20999);
        check(held == M, "just under 20 ms");
        take(60000);
        check(held == M, "the first call after its time still sees it");
        take(61000);
        check(held == 0 && pressed == 0, "then it is over");
    });

    runCase("fast: virtual hold lasts its time in real time, its begin is a press", [] {
        input::FastVirtual v;
        uint8_t held = 0, pressed = 0;
        auto take = [&](uint64_t us) {
            held = 0;
            pressed = 0;
            v.take(us, held, pressed);
        };
        v.hold(M, 2000, 0, true);
        take(0);
        check(held == M && pressed == M, "begin: pressed");
        take(1999999);
        check(held == M && pressed == 0, "1.999999 s: held, however few the calls");
        take(2000000);
        check(held == M, "at the end once more");
        take(2000001);
        check(held == 0, "over");
        v.hold(L | R, 1000, 0, true);
        take(0);
        check(held == (L | R) && pressed == (L | R), "two buttons");
        v.hold(L, 1000, 0, true);
        take(0);
        check(held == L && pressed == 0, "a new hold replaces it; L was held already");
        v.hold(M, 1000, 0, false);
        take(0);
        check(held == M && pressed == 0, "a hold from before the start: no press");
        v.hold(0, 0, 0, true);
        take(0);
        check(held == 0 && pressed == 0, "mask 0 ends it");
        v.press(R, 0);
        v.clear();
        take(0);
        check(held == 0 && pressed == 0, "clear drops everything");
    });

    runCase("fast: the console buttons are taken over, a running hold with its time left", [] {
        input::VirtualButtons source(10);
        input::FastVirtual v;
        uint8_t held = 0, pressed = 0;
        source.hold(M, 100);
        for (int i = 0; i < 3; ++i) source.step();  // 30 ms used up by the normal path
        source.press(L);
        input::feedVirtual(source, v, 0);
        check(!source.holding() && source.takePresses() == 0, "both are gone from the source");
        v.take(0, held, pressed);
        check(held == (L | M) && pressed == (L | M), "taken over");
        uint8_t mask = 0;
        uint32_t ms = 0;
        check(!source.takeHold(mask, ms), "no hold left");
        source.hold(R, 100);
        for (int i = 0; i < 3; ++i) source.step();
        check(source.takeHold(mask, ms) && mask == R && ms == 70, "70 ms left");
    });

    runCase("fast: sample clock: one sample per 5 ms, a long gap is cut short", [] {
        input::SampleClock c;
        c.reset(1000);
        check(c.due(1000) == 0 && c.due(5999) == 0, "not yet");
        check(c.due(6000) == 1 && c.due(6000) == 0, "5 ms: one");
        check(c.due(21000) == 3, "15 ms later: three");
        check(c.due(1000000) == input::SampleClock::kMaxSamples, "a long gap");
        check(c.due(1004999) == 0 && c.due(1005000) == 1, "and counts on from there");
    });

    runCase("fast: a button held at the end of the fast mode is swallowed until let go", [] {
        AfterFast a;
        a.run("000");
        check(a.run("2222") == "" && a.held == M, "M pressed before the fast mode (grip going on)");
        input::blockKeys(a.d, a.single, a.blocked, M);
        check(a.run(rep('2', 900)) == "" && a.held == 0, "still down afterwards: neither press nor hold");
        check(a.run("000") == "" && a.held == 0, "release: no press");
        check(a.run("2222") == "" && a.held == M, "the next press is held again");
        check(a.run("000") == "2", "and counts");
    });

    runCase("fast: the end drops the grip of before, and a second button with a blocked one gives no press", [] {
        AfterFast a;
        a.run("000");
        a.run("2222");  // M down, the fast mode begins and M is let go meanwhile
        input::blockKeys(a.d, a.single, a.blocked, 0);
        check(a.run("000") == "" && a.held == 0, "no press from the grip of before");
        check(a.run("1111" "000") == "1", "the next press counts");
        input::blockKeys(a.d, a.single, a.blocked, L);  // L still down at the end
        check(a.run("5555") == "" && a.held == R, "R next to the blocked L: only R is held (no L+R)");
        check(a.run("1111" "000") == "", "no press of either");
        check(a.run("4444" "000") == "4", "free again");
    });

    runCase("fast: a blocked button never reaches the hold detector", [] {
        AfterFast a;
        input::HoldDetector h(L | R, 1000);
        input::blockKeys(a.d, a.single, a.blocked, L);
        int fired = 0;
        for (int i = 0; i < 300; ++i) {
            a.run("5");
            if (h.update(a.held, 10)) ++fired;
        }
        check(fired == 0, "L blocked + R: no L+R");
    });
}

}  // namespace fwtest
