#include "src/commands.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <Log/Log.h>

#include "src/app.h"
#include "src/core/cmdline/cmdline.h"
#include "src/core/gametime/gametime.h"
#include "src/core/input/virtual_buttons.h"
#include "src/gameplay.h"
#include "src/hal/buttons.h"
#include "src/hal/system.h"
#include "src/platform/platform.h"
#include "src/timekeeping.h"

namespace commands {

namespace {

using tama::console::Console;

cmdline::LineReader g_reader;

// After a wake by the serial port the first characters of the line that woke the chip are lost, so the line that
// follows may be cut ("wake" arrives as "ke"). For this long after the wake an unknown line gets an extra debug line.
constexpr uint32_t kUartWakeGraceMs = 200;
bool g_graceActive = false;
uint32_t g_graceStartMs = 0;

// B_L ... [ms]: up to this long a press, longer a hold.
constexpr uint32_t kShortPressMaxMs = 500;
constexpr uint32_t kSpeedMax = gametime::kMaxFactor;

bool inGrace() { return g_graceActive && static_cast<uint32_t>(platform::nowMs() - g_graceStartMs) < kUartWakeGraceMs; }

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

// Presses or holds buttons virtually (same path as the real ones: buttons::poll() / held()).
void inject(uint8_t mask, bool isHold, uint32_t holdMs) {
    char keys[8];
    maskText(mask, keys, sizeof(keys));
    if (isHold) {
        Log::info << "command: hold " << keys << " " << static_cast<unsigned long>(holdMs) << " ms" << Log::endd;
        buttons::injectHold(mask, holdMs);
    } else {
        Log::info << "command: press " << keys << Log::endd;
        buttons::injectPress(mask);
    }
}

// Length of the typed line as the console cut it up (words joined by one blank each): for the reply to an unknown command.
unsigned long lineLength(int argc, char** argv) {
    size_t n = 0;
    for (int i = 0; i < argc; ++i) n += strlen(argv[i]) + (i > 0 ? 1 : 0);
    return static_cast<unsigned long>(n);
}

// ">R", ">L+R 5s": the console cut the line into words; put it together again for the parser of the button commands.
void buttonCommand(int argc, char** argv, Console& c) {
    char line[48];
    size_t n = 0;
    for (int i = 0; i < argc; ++i) {
        const size_t len = strlen(argv[i]);
        if (n + len + 2 > sizeof(line)) {
            n = sizeof(line);  // too long for any button command
            break;
        }
        if (i > 0) line[n++] = ' ';
        memcpy(line + n, argv[i], len);
        n += len;
    }
    input::ButtonCommand cmd;
    if (n >= sizeof(line)) {
        line[0] = '\0';
    } else {
        line[n] = '\0';
    }
    if (line[0] == '\0' || !input::parseButtonCommand(line, cmd)) {
        if (inGrace()) Log::debug << "command: unreadable button command right after a serial wake" << Log::endd;
        c.replyErr("button", "Aufruf >L | >M | >R | >L+R 5s");
        return;
    }
    inject(cmd.mask, cmd.isHold, cmd.holdMs);
    c.replyOk();
}

void timeCommand(int argc, char** argv, Console& c) {
    const char* sub = argv[1];
    if (cmdline::equals(sub, "world") && argc == 2) {
        timekeeping::logStatus();
        c.replyOk("world");
    } else if (cmdline::equals(sub, "ntp") && argc == 2) {
        timekeeping::setRtcFromNtp();
        c.replyOk("ntp");
    } else if (cmdline::equals(sub, "speed") && argc <= 3) {
        if (argc == 3) {
            uint32_t factor = 0;
            if (!tama::console::parseU32(argv[2], factor) || factor > kSpeedMax) {
                c.replyErr("time", "speed 0-1440 erwartet (0 = Pause, 1 = Echtzeit)");
                return;
            }
            gameplay::setSpeed(factor);
        }
        char text[24];
        snprintf(text, sizeof(text), "speed=%lu", static_cast<unsigned long>(gameplay::speed()));
        c.replyOk(text);
    } else {
        c.replyErr("time", "Unterbefehl unbekannt (world, ntp, speed, run, warp)");
    }
}

// The firmware's part of the serial interface: what the game console does not know.
class FirmwareHost : public tama::console::Host {
public:
    bool command(int argc, char** argv, Console& c) override {
        const char* word = argv[0];
        if (word[0] == '>') {
            buttonCommand(argc, argv, c);  // before anything else: the line starts with '>'
        } else if (cmdline::equals(word, "time")) {
            timeCommand(argc, argv, c);
        } else if (cmdline::equals(word, "reboot")) {
            Log::info << "command: reboot (esp_restart)" << Log::endd;
            c.replyOk("reboot");
            platform::serialFlush();
            platform::delayMs(50);
            sys::restart();
        } else if (cmdline::equals(word, "panic")) {
            Log::warn << "command: panic, calling abort() on purpose" << Log::endd;
            c.replyOk("panic");
            platform::serialFlush();
            platform::delayMs(50);
            abort();
        } else if (cmdline::equals(word, "wake")) {
            Log::debug << "command: wake (no action: the serial line itself wakes the device from light sleep)" << Log::endd;
            c.replyOk("wake");
        } else {
            // Never echo the content: a password typed by mistake must not end up in the log.
            const unsigned long len = lineLength(argc, argv);
            if (inGrace()) {
                Log::debug << "command: unknown line (" << len << " chars) right after a serial wake, probably cut" << Log::endd;
            }
            char msg[32];
            snprintf(msg, sizeof(msg), "unbekannt (%lu Zeichen)", len);
            c.replyErr("command", msg);
        }
        return true;
    }

    // B_L, B_M, B_R, B_LR [ms] of the console: up to kShortPressMaxMs a press, longer a hold.
    bool button(tama::console::Button b, uint32_t ms) override {
        uint8_t mask = 0;
        switch (b) {
            case tama::console::Button::kL: mask = input::kBtnL; break;
            case tama::console::Button::kM: mask = input::kBtnM; break;
            case tama::console::Button::kR: mask = input::kBtnR; break;
            case tama::console::Button::kLR: mask = static_cast<uint8_t>(input::kBtnL | input::kBtnR); break;
        }
        inject(mask, ms > kShortPressMaxMs, ms);
        return true;
    }

    void help(Console& c) override {
        c.line("time world                   world_time (UTC), Ortszeit, Qualitaet, RTC (Firmware)");
        c.line("time ntp                     RTC aus NTP stellen, kann blockieren: WLAN-Abfrage (Firmware)");
        c.line("time speed [n]               Spielgeschwindigkeit 0-1440 (0 = Pause, 1 = Echtzeit), ohne n anzeigen (Firmware)");
        c.line("reboot | panic | wake        Neustart | absichtlicher abort() | keine Wirkung (die Zeile weckt aus dem Schlaf)");
        c.line(">L >M >R | >L+R 5s           Tasten virtuell druecken | halten (n Sekunden), wie die echten Tasten");
    }
};

void poll(void*) {
    while (platform::serialAvailable() > 0) {
        const int c = platform::serialRead();
        if (c < 0) break;
        if (g_reader.feed(static_cast<char>(c))) {
            // The reader's buffer stays valid until the next feed(); the console copies the line.
            char line[cmdline::kMaxLine];
            const char* src = g_reader.line();
            size_t i = 0;
            for (; src[i] != '\0' && i + 1 < sizeof(line); ++i) line[i] = src[i];
            line[i] = '\0';
            if (g_reader.truncated()) Log::warn << "command: line too long, cut" << Log::endd;
            app::noteActivity();  // a person typing is active: the idle time starts anew
            gameplay::execute(line);
            memset(line, 0, sizeof(line));   // a password typed by mistake must not linger in memory
            g_reader.wipe();
        }
    }
}

}  // namespace

tama::console::Host& host() {
    static FirmwareHost instance;
    return instance;
}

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
