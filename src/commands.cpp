#include "src/commands.h"

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>
#include <Log/Log.h>

#include "src/core/cmdline/cmdline.h"
#include "src/hal/system.h"
#include "src/timekeeping.h"

namespace commands {

namespace {

cmdline::LineReader g_reader;

void help() {
    Log::info << "commands: time | time ntp | reboot | panic | help" << Log::endd;
}

void dispatch(char* line) {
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
        Serial.flush();
        delay(50);
        sys::restart();
    } else if (cmdline::equals(w[0], "panic")) {
        Log::warn << "command: panic, calling abort() on purpose" << Log::endd;
        Serial.flush();
        delay(50);
        abort();
    } else if (cmdline::equals(w[0], "help")) {
        help();
    } else {
        // Never echo the content: a password typed by mistake must not end up in the log.
        Log::warn << "command: unknown (" << static_cast<unsigned long>(lineLen) << " chars)" << Log::endd;
        help();
    }
}

void poll(void*) {
    while (Serial.available() > 0) {
        const int c = Serial.read();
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

void init(sched::Scheduler& scheduler) {
    sched::Options opt;
    opt.name = "serial";
    opt.wakes = true;
    scheduler.every(kPollMs, &poll, nullptr, opt);
}

}  // namespace commands
