#include "src/commands.h"

#include <stdlib.h>
#include <string.h>
#include <Log/Log.h>

#include "src/core/cmdline/cmdline.h"
#include "src/core/input/virtual_buttons.h"
#include "src/hal/buttons.h"
#include "src/hal/system.h"
#include "src/platform/platform.h"
#include "src/timekeeping.h"

namespace commands {

namespace {

cmdline::LineReader g_reader;

// After a wake by the serial port the first characters of the line that woke the chip are lost, so the line that
// follows may be cut ("wake" arrives as "ke"). For this long after the wake an unknown line is no warning.
constexpr uint32_t kUartWakeGraceMs = 200;
bool g_graceActive = false;
uint32_t g_graceStartMs = 0;

bool inGrace() { return g_graceActive && static_cast<uint32_t>(platform::nowMs() - g_graceStartMs) < kUartWakeGraceMs; }

void help() {
    Log::info << "commands: time | time ntp | reboot | panic | wake | >L >M >R | >L+R 5s | help" << Log::endd;
}

// Buttons of a mask as text ("L", "L+R", "L+M+R").
void maskText(uint8_t mask, char* out, size_t size) {
    size_t n = 0;
    const struct { uint8_t bit; char name; } kKeys[] = {{input::kBtnL, 'L'}, {input::kBtnM, 'M'}, {input::kBtnR, 'R'}};
    for (const auto& key : kKeys) {
        if ((mask & key.bit) == 0) continue;
        if (n > 0 && n + 1 < size) out[n++] = '+';
        if (n + 1 < size) out[n++] = key.name;
    }
    out[n] = '\0';
}

// ">R", ">L+R 5s": virtual buttons (same path as the real ones: buttons::poll() / held()).
void buttonCommand(const char* line) {
    input::ButtonCommand cmd;
    if (!input::parseButtonCommand(line, cmd)) {
        if (inGrace()) {
            Log::debug << "command: unreadable button command right after a serial wake, ignored" << Log::endd;
        } else {
            Log::warn << "command: usage: >L | >M | >R | >L+R 5s" << Log::endd;
        }
        return;
    }
    char keys[8];
    maskText(cmd.mask, keys, sizeof(keys));
    if (cmd.isHold) {
        Log::info << "command: hold " << keys << " " << static_cast<unsigned long>(cmd.holdMs) << " ms" << Log::endd;
        buttons::injectHold(cmd.mask, cmd.holdMs);
    } else {
        Log::info << "command: press " << keys << Log::endd;
        buttons::injectPress(cmd.mask);
    }
}

void dispatch(char* line) {
    if (line[0] == '>') {   // before splitWords(), which cuts the line into words
        buttonCommand(line);
        return;
    }
    const size_t lineLen = strlen(line);   // splitWords() shortens the string
    const char* w[cmdline::kMaxWords];
    const int n = cmdline::splitWords(line, w, cmdline::kMaxWords);
    if (n == 0) return;

    if (cmdline::equals(w[0], "time")) {
        if (n == 1) {
            timekeeping::logStatus();
        } else if (n == 2 && cmdline::equals(w[1], "ntp")) {
            timekeeping::setRtcFromNtp();
        } else {
            Log::warn << "command: usage: time | time ntp" << Log::endd;
        }
    } else if (cmdline::equals(w[0], "reboot")) {
        Log::info << "command: reboot (esp_restart)" << Log::endd;
        platform::serialFlush();
        platform::delayMs(50);
        sys::restart();
    } else if (cmdline::equals(w[0], "panic")) {
        Log::warn << "command: panic, calling abort() on purpose" << Log::endd;
        platform::serialFlush();
        platform::delayMs(50);
        abort();
    } else if (cmdline::equals(w[0], "wake")) {
        Log::debug << "command: wake (no action: the serial line itself wakes the device from light sleep)" << Log::endd;
    } else if (cmdline::equals(w[0], "help")) {
        help();
    } else if (inGrace()) {
        Log::debug << "command: unknown line (" << static_cast<unsigned long>(lineLen) << " chars) right after a serial wake, ignored" << Log::endd;
    } else {
        // Never echo the content: a password typed by mistake must not end up in the log.
        Log::warn << "command: unknown (" << static_cast<unsigned long>(lineLen) << " chars)" << Log::endd;
        help();
    }
}

void poll(void*) {
    while (platform::serialAvailable() > 0) {
        const int c = platform::serialRead();
        if (c < 0) break;
        if (g_reader.feed(static_cast<char>(c))) {
            // The reader's buffer stays valid until the next feed(); dispatch() splits it in place.
            char line[cmdline::kMaxLine];
            const char* src = g_reader.line();
            size_t i = 0;
            for (; src[i] != '\0' && i + 1 < sizeof(line); ++i) line[i] = src[i];
            line[i] = '\0';
            if (g_reader.truncated()) Log::warn << "command: line too long, cut" << Log::endd;
            dispatch(line);
            memset(line, 0, sizeof(line));   // a password typed by mistake must not linger in memory
            g_reader.wipe();
        }
    }
}

}  // namespace

void noteUartWake() {
    g_graceActive = true;
    g_graceStartMs = platform::nowMs();
    g_reader.wipe();  // whatever half line was there
}

void init(sched::Scheduler& scheduler) {
    sched::Options opt;
    opt.name = "serial";
    opt.wakes = false;  // does not wake the device from light sleep: the UART wakeup does that (src/hal/power)
    scheduler.every(kPollMs, &poll, nullptr, opt);
}

}  // namespace commands
