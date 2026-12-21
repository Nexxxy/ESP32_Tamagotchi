// PC simulator of the Tamagotchi firmware (tamasim): runs the application wiring of the firmware (src/app.cpp with the game core
// src/core, the visualization src/visu and the library libs/LUXEL) on the PC, on the PC versions of the hardware layer (src/hal/pc) and
// of the platform seam (src/platform). The display shows what the 280x240 panel would show. NOT emulated: CPU speed and the SPI/DMA
// timing of the ESP32 (the game runs much faster here), RAM limits and the chip's light sleep; time is simulated (see --speed).
//
//   bz run //tools/pcsim:tamasim                                          window, keys Left/Down/Right or A/S/D = L/M/R
//   bz run //tools/pcsim:tamasim '--' --headless --script tools/pcsim/scripts/smoke.txt   no window, virtual time, script (exit code)
//
// Options (bz run needs a quoted '--' before them in PowerShell):
//   --scale N          window scale factor 1..8 (default 3)
//   --speed X          simulated time runs X times faster than real time (default 1; window mode only)
//   --utc "YYYY-MM-DD HH:MM:SS"   world time (UTC) at start (default: the PC clock); the room window follows Europe/Berlin local time
//   --headless         no window; time is virtual (moves only while the application waits), so runs are fast and repeatable
//   --script FILE      run a script (see tools/pcsim/script.h); the program ends with the script, exit code 0 = all expects held
//   --shot FILE        write a screenshot after --shot-after seconds (default 1) of simulated time and end
//   --run SEC          end after SEC seconds of simulated time
//   --out DIR          folder for relative screenshot names (default _build/pcsim/shots)
//   --state-dir DIR    folder of the emulated NVS (default _build/pcsim)
//   --save FILE        file of the save data of the game (a relative name is relative to the workspace): the life is written to it at the
//                      save points and found again by the next start with the same file ("game: load ok ..."); without the option the save
//                      data live in memory only and a new start begins at the egg selection. The off time is the world time (--utc, else
//                      the PC clock) of this start minus the one of the save: give a later --utc to simulate a pause, or use the console
//                      command "time off <duration>"
//   --no-console       do not read commands from stdin (window mode reads lines like ">R", ">L+R 5s", "time" from the console)
// Keys in the window: P pause, . (period) single step of 50 ms while paused, F12 screenshot (--out folder).
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include <WorldTime/Civil.h>

#include "src/app.h"
#include "src/platform/pchost.h"
#include "tools/pcsim/script.h"
#include "tools/pcsim/shot.h"
#include "tools/pcsim/window.h"

namespace {

struct Options {
    int scale = 3;
    double speed = 1.0;
    bool utcGiven = false;
    int64_t utc = 0;
    bool headless = false;
    std::string script;
    std::string shot;
    double shotAfterS = 1.0;
    double runS = 0;
    std::string outDir = "_build/pcsim/shots";
    std::string stateDir;
    std::string saveFile;
    bool noConsole = false;
};

void usage() {
    std::fprintf(stderr,
                 "usage: tamasim [--scale N] [--speed X] [--utc \"YYYY-MM-DD HH:MM:SS\"] [--headless] [--script FILE]\n"
                 "               [--shot FILE [--shot-after SEC]]\n"
                 "               [--run SEC] [--out DIR] [--state-dir DIR] [--save FILE] [--no-console]\n"
                 "  --save FILE: the game's save data (the life) are kept in that file; a new start with the same file goes on with the life\n"
                 "  window: keys Left/Down/Right or A/S/D = buttons L/M/R, P pause, . step, F12 screenshot; console lines act like the serial port\n"
                 "  headless: needs --script, --shot or --run (virtual time, no window)\n");
}

bool parseUtc(const char* text, int64_t& out) {
    int y, mo, d, h, mi, s;
    if (std::sscanf(text, "%d-%d-%d%*[ T]%d:%d:%d", &y, &mo, &d, &h, &mi, &s) != 6) return false;
    worldtime::DateTime dt;
    dt.year = y;
    dt.month = static_cast<uint8_t>(mo);
    dt.day = static_cast<uint8_t>(d);
    dt.hour = static_cast<uint8_t>(h);
    dt.minute = static_cast<uint8_t>(mi);
    dt.second = static_cast<uint8_t>(s);
    if (!worldtime::isValid(dt)) return false;
    out = worldtime::toSeconds(dt);
    return true;
}

bool parseArgs(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&](const char* name) -> const char* {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "tamasim: %s needs a value\n", name);
                return nullptr;
            }
            return argv[++i];
        };
        const char* v = nullptr;
        if (a == "--help" || a == "-h") {
            usage();
            std::exit(0);
        } else if (a == "--headless") {
            o.headless = true;
        } else if (a == "--no-console") {
            o.noConsole = true;
        } else if (a == "--scale") {
            if ((v = next("--scale")) == nullptr) return false;
            o.scale = std::atoi(v);
        } else if (a == "--speed") {
            if ((v = next("--speed")) == nullptr) return false;
            o.speed = std::atof(v);
            if (o.speed <= 0) {
                std::fprintf(stderr, "tamasim: --speed must be greater than 0\n");
                return false;
            }
        } else if (a == "--utc") {
            if ((v = next("--utc")) == nullptr) return false;
            if (!parseUtc(v, o.utc)) {
                std::fprintf(stderr, "tamasim: --utc wants \"YYYY-MM-DD HH:MM:SS\"\n");
                return false;
            }
            o.utcGiven = true;
        } else if (a == "--script") {
            if ((v = next("--script")) == nullptr) return false;
            o.script = v;
        } else if (a == "--shot") {
            if ((v = next("--shot")) == nullptr) return false;
            o.shot = v;
        } else if (a == "--shot-after") {
            if ((v = next("--shot-after")) == nullptr) return false;
            o.shotAfterS = std::atof(v);
        } else if (a == "--run") {
            if ((v = next("--run")) == nullptr) return false;
            o.runS = std::atof(v);
        } else if (a == "--out") {
            if ((v = next("--out")) == nullptr) return false;
            o.outDir = v;
        } else if (a == "--state-dir") {
            if ((v = next("--state-dir")) == nullptr) return false;
            o.stateDir = v;
        } else if (a == "--save") {
            if ((v = next("--save")) == nullptr) return false;
            o.saveFile = v;
        } else {
            std::fprintf(stderr, "tamasim: unknown option %s\n", a.c_str());
            return false;
        }
    }
    if (o.headless && o.script.empty() && o.shot.empty() && o.runS <= 0) {
        std::fprintf(stderr, "tamasim: --headless needs --script, --shot or --run (it has no window to close)\n");
        return false;
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Options o;
    if (!parseArgs(argc, argv, o)) {
        usage();
        return 2;
    }
    const std::string outDir = pchost::resolveOutputPath(o.outDir);
    if (!o.stateDir.empty()) pchost::setStateDir(pchost::resolveOutputPath(o.stateDir));
    if (!o.saveFile.empty()) pchost::setSaveFile(pchost::resolveOutputPath(o.saveFile));

    pchost::initOutput();
    pchost::setHeadless(o.headless);
    pchost::setLineTap(&pcsim::recordLogLine);
    pchost::configureTime(o.headless, o.headless ? 1.0 : o.speed, o.utcGiven ? o.utc : static_cast<int64_t>(std::time(nullptr)));

    pcsim::Script script;
    const bool haveScript = !o.script.empty();
    if (haveScript) {
        std::string err;
        if (!script.load(o.script, err)) {
            std::fprintf(stderr, "tamasim: %s\n", err.c_str());
            return 2;
        }
        script.setShotDir(outDir);
    }

    if (!o.headless) {
        pcsim::WindowOptions wo;
        wo.scale = o.scale;
        wo.shotDir = outDir;
        if (!pcsim::openWindow(wo)) return 3;
        if (!o.noConsole) pchost::startConsoleReader();
    }

    // Targets in simulated time for --shot and --run (virtual time must not run past them).
    const uint64_t shotAtUs = o.shot.empty() ? 0 : static_cast<uint64_t>(o.shotAfterS * 1e6);
    const uint64_t runUs = o.runS > 0 ? static_cast<uint64_t>(o.runS * 1e6) : 0;
    uint64_t firstTarget = 0;
    for (uint64_t t : {shotAtUs, runUs}) {
        if (t != 0 && (firstTarget == 0 || t < firstTarget)) firstTarget = t;
    }
    if (o.headless && firstTarget != 0 && !haveScript) pchost::setDeadlineUs(firstTarget);

    app::boot();

    bool shotDone = false;
    for (;;) {
        app::run();
        if (haveScript && script.step()) {
            std::fflush(stdout);
            std::fprintf(stderr, "script: %s\n", script.failed() ? "FAILED" : "ok");
            return script.failed() ? 1 : 0;
        }
        const uint64_t now = pchost::nowUs();
        if (!o.shot.empty() && !shotDone && now >= shotAtUs) {
            shotDone = true;
            const bool absolute = o.shot.size() >= 2 && (o.shot[1] == ':' || o.shot[0] == '/' || o.shot[0] == '\\');
            const std::string path = absolute ? o.shot : outDir + "/" + o.shot;
            if (!pcsim::saveScreenshot(path)) return 1;
            std::fprintf(stderr, "tamasim: screenshot %s\n", path.c_str());
            if (runUs == 0) return 0;
            if (o.headless) pchost::setDeadlineUs(runUs);
        }
        if (runUs != 0 && now >= runUs) return 0;
    }
}
