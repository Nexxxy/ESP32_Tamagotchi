#include "src/commands.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <Log/Log.h>

#include "src/app.h"
#include "src/core/cmdline/cmdline.h"
#include "src/core/gametime/gametime.h"
#include "src/core/input/virtual_buttons.h"
#include "src/core/minigame/registry.h"
#include "src/gameplay.h"
#include "src/hal/buttons.h"
#include "src/hal/display.h"
#include "src/hal/system.h"
#include "src/minigame_bench.h"
#include "src/minigame_run.h"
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

// Diagnostics of the display for the dark-screen hunt: the pins, the pad registers and the SPI3 state as log lines "disp: ...".
// Returns the pin levels as text for the reply (static buffer, valid until the next call).
const char* logDisplayState(const char* what) {
    static char pins[64];
    char regs[288];
    char spi[96];
    display::formatPins(pins, sizeof(pins));
    display::formatRegs(regs, sizeof(regs));
    display::formatSpi(spi, sizeof(spi));
    Log::info << "disp: " << what << " pins " << pins << Log::endd;
    Log::info << "disp: " << what << " regs " << regs << Log::endd;
    Log::info << "disp: " << what << " " << spi << Log::endd;
    return pins;
}

// Solid colors of "disp fill" as pixel words of the panel (byte-swapped RGB565, see display::Display::diagFill()); false for an unknown name.
bool fillColor(const char* name, uint16_t& word) {
    const struct { const char* name; uint16_t word; } kColors[] = {
        {"w", 0xFFFF}, {"k", 0x0000}, {"r", 0x00F8}, {"g", 0xE007}, {"b", 0x1F00},
    };
    for (const auto& color : kColors) {
        if (!cmdline::equals(name, color.name)) continue;
        word = color.word;
        return true;
    }
    return false;
}

// "disp ...": diagnostics of the dark display after a light sleep. Does not wake the device (a line that arrives in the sleep wakes it
// by the UART, the display wakes like for any serial line); works with the display awake, "fill" and "reinit" need it awake.
//   disp                  pins, pad registers and SPI3 state as log lines; reply: ready and asleep
//   disp bl 0|1           backlight off/on, reply with the pin levels
//   disp fill w|k|r|g|b   whole screen in one color through the raw strip path (without LUXEL)
//   disp reinit           hardware reset and full panel setup, black screen, backlight on, then the whole picture again
//   disp oe               backlight pad as a plainly driven output again (pad registers logged)
//   disp spi              SCK/MOSI pads back to the registers of init() (pad registers logged), reply: number of pads that had changed
void displayCommand(int argc, char** argv, Console& c) {
    constexpr const char* kUsage = "Aufruf disp | bl 0|1 | fill w|k|r|g|b | reinit | oe | spi";
    display::Display& disp = app::displayDevice();
    if (!disp.ready()) {
        c.replyErr("disp", "Display nicht bereit");
        return;
    }
    char reply[96];
    const char* sub = argc >= 2 ? argv[1] : "";
    if (argc == 1) {
        logDisplayState("state");
        snprintf(reply, sizeof(reply), "disp ready=%d asleep=%d", disp.ready() ? 1 : 0, disp.asleep() ? 1 : 0);
        c.replyOk(reply);
    } else if (cmdline::equals(sub, "bl") && argc == 3 && (cmdline::equals(argv[2], "0") || cmdline::equals(argv[2], "1"))) {
        const bool on = cmdline::equals(argv[2], "1");
        disp.setBacklight(on);
        snprintf(reply, sizeof(reply), "disp bl=%d pins %s", on ? 1 : 0, logDisplayState("bl"));
        c.replyOk(reply);
    } else if (cmdline::equals(sub, "fill") && argc == 3) {
        uint16_t word = 0;
        if (!fillColor(argv[2], word)) {
            c.replyErr("disp", kUsage);
        } else if (!disp.diagFill(word)) {
            c.replyErr("disp", "fill nicht moeglich (Display schlaeft oder Fehler)");
        } else {
            snprintf(reply, sizeof(reply), "disp fill=%s word=0x%04x", argv[2], static_cast<unsigned>(word));
            Log::info << "disp: " << reply << Log::endd;
            c.replyOk(reply);
        }
    } else if (cmdline::equals(sub, "reinit") && argc == 2) {
        if (!disp.diagReinit()) {
            c.replyErr("disp", "reinit nicht moeglich (Display schlaeft oder Fehler)");
            return;
        }
        app::redrawAll();
        logDisplayState("reinit");
        c.replyOk("disp reinit");
    } else if (cmdline::equals(sub, "oe") && argc == 2) {
        disp.diagBacklightDrive();
        snprintf(reply, sizeof(reply), "disp oe pins %s", logDisplayState("oe"));
        c.replyOk(reply);
    } else if (cmdline::equals(sub, "spi") && argc == 2) {
        const int changed = disp.diagRestoreSpiPads();
        logDisplayState("spi");
        snprintf(reply, sizeof(reply), "disp spi changed=%d", changed);
        c.replyOk(reply);
    } else {
        c.replyErr("disp", kUsage);
    }
}

// "room [<name>|auto]": shows the pet in a room regardless of the game (debug: test the walks between the rooms without playing). The room
// overrides current_room of the game until "room auto"; a result of the game then needs no walk (its time starts at once).
//   room                  the state: reply "room=<name|auto> current_room=<game> shown=<room visu draws> in_transit=<0|1>"
//   room <name>           playroom | kitchen | home | utility | bathroom | sickroom; visu walks the pet there
//   room auto             the game decides again (the pet goes home when no result runs)
void roomCommand(int argc, char** argv, Console& c) {
    constexpr const char* kUsage = "Aufruf room [playroom|kitchen|home|utility|bathroom|sickroom|auto]";
    if (argc > 2) {
        c.replyErr("room", kUsage);
        return;
    }
    if (argc == 2) {
        pet::Room room = pet::Room::Home;
        if (cmdline::equals(argv[1], "auto")) {
            app::clearDebugRoom();
        } else if (gameplay::roomFromName(argv[1], room)) {
            app::setDebugRoom(room);
        } else {
            c.replyErr("room", kUsage);
            return;
        }
    }
    pet::Room set = pet::Room::Home;
    char reply[112];
    snprintf(reply, sizeof(reply), "room=%s current_room=%s shown=%s in_transit=%d", app::debugRoom(set) ? gameplay::roomName(set) : "auto",
             gameplay::roomName(gameplay::currentRoom()), gameplay::roomName(app::shownRoom()), app::shownInTransit() ? 1 : 0);
    c.replyOk(reply);
}

// "alive on|off": the line "alive" of every second (src/app.cpp), until the restart.
void aliveCommand(int argc, char** argv, Console& c) {
    constexpr const char* kUsage = "Aufruf alive on | off";
    if (argc == 2 && cmdline::equals(argv[1], "on")) {
        app::setAliveLog(true);
        c.replyOk("alive on");
    } else if (argc == 2 && cmdline::equals(argv[1], "off")) {
        app::setAliveLog(false);
        c.replyOk("alive off");
    } else {
        c.replyErr("alive", kUsage);
    }
}

// "health": the line "health: ..." of the running window at once (src/app.cpp).
void healthCommand(int argc, Console& c) {
    if (argc != 1) {
        c.replyErr("health", "Aufruf health");
        return;
    }
    app::writeHealth();
    c.replyOk("health");
}

constexpr const char* kMinigameUsage = "Aufruf minigame run|demo [spiel] [seed=n] | stop | boxes on|off | bench [1-20] | result [0-100|real]";

// "minigame bench [s]": the frame rate measurement of the minigame stage (src/minigame_bench), s = seconds per load (1-20,
// default 6). The reply comes at once, the measurement then has the device to itself and logs "minigame bench: ..." lines.
void minigameBenchCommand(int argc, char** argv, Console& c) {
    uint32_t seconds = minigame_bench::kDefaultSeconds;
    if (argc > 3 || (argc == 3 && (!tama::console::parseU32(argv[2], seconds) || seconds < 1 || seconds > minigame_bench::kMaxSeconds))) {
        c.replyErr("minigame", kMinigameUsage);
        return;
    }
    switch (app::startMinigameBench(seconds)) {
        case app::BenchStart::Ok: {
            char reply[40];
            snprintf(reply, sizeof(reply), "minigame bench s=%lu", static_cast<unsigned long>(seconds));
            c.replyOk(reply);
            break;
        }
        case app::BenchStart::NoDisplay: c.replyErr("minigame", "Display nicht bereit"); break;
        case app::BenchStart::DisplayOff: c.replyErr("minigame", "Display ist aus"); break;
        case app::BenchStart::Busy: c.replyErr("minigame", "Messung laeuft schon"); break;
        case app::BenchStart::RoundRunning: c.replyErr("minigame", "Minispiel laeuft"); break;
        case app::BenchStart::Playing: c.replyErr("minigame", "Spielen laeuft"); break;
    }
}

// "minigame run|demo [game] [seed=n]": a round (src/minigame_run); without a game one of the registry, without seed a random one.
void minigameRoundCommand(int argc, char** argv, bool demo, Console& c) {
    const char* game = nullptr;
    bool haveSeed = false;
    uint32_t seed = 0;
    for (int i = 2; i < argc; ++i) {
        if (strncmp(argv[i], "seed=", 5) == 0) {
            if (haveSeed || !tama::console::parseU32(argv[i] + 5, seed)) {
                c.replyErr("minigame", kMinigameUsage);
                return;
            }
            haveSeed = true;
        } else if (game == nullptr) {
            game = argv[i];
        } else {
            c.replyErr("minigame", kMinigameUsage);
            return;
        }
    }
    if (!haveSeed) seed = platform::random32();
    const minigame::Entry* entry = game != nullptr ? minigame::find(game) : &minigame::pick(platform::random32());
    if (entry == nullptr) {
        c.replyErr("minigame", "unbekanntes Spiel");  // the typed word is not echoed
        return;
    }
    switch (app::startMinigame(*entry, seed, demo)) {
        case app::RoundStart::Ok: {
            char reply[80];
            snprintf(reply, sizeof(reply), "minigame %s game=%s seed=%lu", demo ? "demo" : "run", entry->id, static_cast<unsigned long>(seed));
            c.replyOk(reply);
            break;
        }
        case app::RoundStart::NoDisplay: c.replyErr("minigame", "Display nicht bereit"); break;
        case app::RoundStart::DisplayOff: c.replyErr("minigame", "Display ist aus"); break;
        case app::RoundStart::RoundRunning: c.replyErr("minigame", "Minispiel laeuft"); break;
        case app::RoundStart::BenchRunning: c.replyErr("minigame", "Messung laeuft"); break;
        case app::RoundStart::Playing: c.replyErr("minigame", "Spielen laeuft"); break;
    }
}

// "minigame result [<0-100>|real]": a fixed result for the menu entry Play (no round then) resp. the round again; without an argument the
// state is only shown.
void minigameResultCommand(int argc, char** argv, Console& c) {
    if (argc == 3) {
        uint32_t percent = 0;
        if (cmdline::equals(argv[2], "real")) {
            app::setFixedPlayResult(-1);
        } else if (tama::console::parseU32(argv[2], percent) && percent <= 100) {
            app::setFixedPlayResult(static_cast<int>(percent));
        } else {
            c.replyErr("minigame", kMinigameUsage);
            return;
        }
    } else if (argc != 2) {
        c.replyErr("minigame", kMinigameUsage);
        return;
    }
    char reply[32];
    if (app::fixedPlayResult() < 0) {
        snprintf(reply, sizeof(reply), "minigame result=real");
    } else {
        snprintf(reply, sizeof(reply), "minigame result=%d", app::fixedPlayResult());
    }
    c.replyOk(reply);
}

// "minigame ...": see commands.h.
void minigameCommand(int argc, char** argv, Console& c) {
    const char* sub = argc >= 2 ? argv[1] : "";
    if (cmdline::equals(sub, "run") || cmdline::equals(sub, "demo")) {
        minigameRoundCommand(argc, argv, cmdline::equals(sub, "demo"), c);
    } else if (cmdline::equals(sub, "bench")) {
        minigameBenchCommand(argc, argv, c);
    } else if (cmdline::equals(sub, "result")) {
        minigameResultCommand(argc, argv, c);
    } else if (cmdline::equals(sub, "stop") && argc == 2) {
        if (!minigame_run::active()) {
            c.replyErr("minigame", "kein Minispiel laeuft");
            return;
        }
        minigame_run::stop();
        c.replyOk("minigame stop");
    } else if (cmdline::equals(sub, "boxes") && argc == 3 && (cmdline::equals(argv[2], "on") || cmdline::equals(argv[2], "off"))) {
        if (!app::displayReady()) {
            c.replyErr("minigame", "Display nicht bereit");
            return;
        }
        const bool on = cmdline::equals(argv[2], "on");
        minigame_run::setBoxes(on);
        c.replyOk(on ? "minigame boxes on" : "minigame boxes off");
    } else {
        c.replyErr("minigame", kMinigameUsage);
    }
}

// "save now|erase|erase all": the save data of the game (src/gameplay.h). The reply says what happened.
void saveCommand(int argc, char** argv, Console& c) {
    constexpr const char* kUsage = "Aufruf save now | erase | erase all";
    if (argc == 3 && cmdline::equals(argv[1], "erase") && cmdline::equals(argv[2], "all")) {
        const bool saveOk = gameplay::eraseSave("command save");
        const bool levelOk = gameplay::eraseStoredLevel("command save");
        if (saveOk && levelOk) {
            c.replyOk("save erase all");
        } else {
            c.replyErr("save", "Speicherfehler");
        }
    } else if (argc != 2) {
        c.replyErr("save", kUsage);
    } else if (cmdline::equals(argv[1], "now")) {
        if (gameplay::save("command save")) {
            c.replyOk("save now");
        } else {
            c.replyErr("save", "nichts gespeichert (kein Leben oder Speicherfehler)");
        }
    } else if (cmdline::equals(argv[1], "erase")) {
        if (gameplay::eraseSave("command save")) {
            c.replyOk("save erase");
        } else {
            c.replyErr("save", "Speicherfehler");
        }
    } else {
        c.replyErr("save", kUsage);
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
        } else if (cmdline::equals(word, "disp")) {
            displayCommand(argc, argv, c);
        } else if (cmdline::equals(word, "room")) {
            roomCommand(argc, argv, c);
        } else if (cmdline::equals(word, "save")) {
            saveCommand(argc, argv, c);
        } else if (cmdline::equals(word, "alive")) {
            aliveCommand(argc, argv, c);
        } else if (cmdline::equals(word, "minigame")) {
            minigameCommand(argc, argv, c);
        } else if (cmdline::equals(word, "health")) {
            healthCommand(argc, c);
        } else if (cmdline::equals(word, "reboot")) {
            Log::info << "command: reboot (esp_restart)" << Log::endd;
            gameplay::save("reboot");  // a controlled restart: the game goes on where it was (the power cut: only the save points count)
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
        c.line("disp [bl 0|1|fill w|k|r|g|b|reinit|oe|spi]  Display-Diagnose: Pins/Register, Licht, Farbflaeche, Neuaufbau, Pads (Firmware)");
        c.line("room [playroom|kitchen|home|utility|bathroom|sickroom|auto]  Tier ins Zimmer schicken, auto = Spiel entscheidet (Firmware)");
        c.line("save now | erase [all]       Spielstand jetzt speichern | loeschen, mit all auch den Grad (das Leben geht weiter) (Firmware)");
        c.line("alive on | off               Sekundenzeile \"alive #n\" ein | aus, bis zum Neustart (Firmware)");
        c.line("health                       Zeile \"health: ...\" des laufenden Fensters sofort schreiben, neues Fenster beginnt (Firmware)");
        c.line("minigame run|demo [spiel] [seed=n]  Runde eines Minispiels (demo: spielt selbst), Ende mit minigame stop (Firmware)");
        c.line("minigame stop | boxes on|off Runde abbrechen | Trefferflaechen zeigen (Firmware)");
        c.line("minigame bench [s]           Bildraten-Messung des Minispiel-Bildes, s Sekunden je Laststufe (1-20, sonst 6) (Firmware)");
        c.line("minigame result [n|real]     Spielen ohne Runde mit festem Ergebnis 0-100 | real: Runde spielen; bis zum Neustart (Firmware)");
        c.line("reboot | panic | wake        Neustart | absichtlicher abort() | keine Wirkung (die Zeile weckt aus dem Schlaf)");
        c.line(">L >M >R | >L+R 5s           Tasten virtuell druecken | halten (n Sekunden), wie die echten Tasten");
    }
};

// The words of the commands, for the refusal during a round: a typed word is only repeated if it is one of these.
constexpr const char* kKnownCommands[] = {"help", "info", "start", "reset", "state", "get", "set", "fmt", "act", "time", "evt", "btn",
                                          "B_L", "B_M", "B_R", "B_LR", "disp", "room", "save", "alive", "health", "reboot", "panic",
                                          "wake", "minigame"};

// The words of a line (separated by blanks or tabs): the first three, each cut to fit.
int splitWords(const char* line, char (&words)[3][12], int& total) {
    int n = 0;
    total = 0;
    while (*line != '\0') {
        while (*line == ' ' || *line == '\t') ++line;
        if (*line == '\0') break;
        size_t len = 0;
        while (line[len] != '\0' && line[len] != ' ' && line[len] != '\t') ++len;
        if (n < 3) {
            const size_t copy = len < sizeof(words[0]) - 1 ? len : sizeof(words[0]) - 1;
            memcpy(words[n], line, copy);
            words[n][copy] = '\0';
            ++n;
        }
        ++total;
        line += len;
    }
    return n;
}

// While a round runs, only the commands of the round are executed: true = the line goes to the game console as usual; false = it was
// answered here and is dropped. Nothing typed is written to the log.
bool allowedInRound(const char* line) {
    char words[3][12] = {};
    int total = 0;
    const int n = splitWords(line, words, total);
    if (n == 0 || words[0][0] == '#' || words[0][0] == '>') return true;
    const char* first = words[0];
    for (const char* button : {"B_L", "B_M", "B_R", "B_LR"}) {
        if (cmdline::equals(first, button)) return true;
    }
    if (cmdline::equals(first, "minigame") &&
        ((total == 2 && cmdline::equals(words[1], "stop")) || (total == 3 && cmdline::equals(words[1], "boxes")))) {
        return true;
    }
    const char* name = "command";
    for (const char* known : kKnownCommands) {
        if (cmdline::equals(first, known)) name = known;
    }
    Log::info << "> err " << name << ": Minispiel laeuft" << Log::endd;
    memset(words, 0, sizeof(words));
    return false;
}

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
            if (!minigame_run::active() || allowedInRound(line)) gameplay::execute(line);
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

void pollSerial() { poll(nullptr); }

void init(sched::Scheduler& scheduler) {
    sched::Options opt;
    opt.name = "serial";
    opt.wakes = false;  // does not wake the device from light sleep: the UART wakeup does that (src/hal/power)
    scheduler.every(kPollMs, &poll, nullptr, opt);
}

}  // namespace commands
